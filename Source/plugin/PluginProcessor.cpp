#include "plugin/PluginProcessor.h"

#include "cab/CabSlot.h"
#include "core/Presets.h"
#include "legacy/IrDecode.h"
#include "plugin/ParameterLayout.h"
#include "plugin/PluginEditor.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
const juce::Identifier rootType { "STRATA" };
const juce::Identifier impulseType { "Impulse" };
const juce::Identifier captureType { "Capture" };
const juce::Identifier impulsesType { "Impulses" };
const juce::Identifier slotType { "Slot" };
const juce::Identifier midiType { "Midi" };
const juce::Identifier controllerType { "Controller" };
const juce::Identifier metronomeType { "Metronome" };
constexpr int stateVersion = 3;          // 3: two impulse slots; 2: capture and calibration; 1 still loads
constexpr size_t maxCaptureFileBytes = 16u * 1024u * 1024u;
constexpr size_t maxImpulseFileBytes = 32u * 1024u * 1024u;
} // namespace

StrataProcessor::StrataProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Guitar", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "PARAMETERS", strata::createParameterLayout())
{
    for (int i = 0; i < strata::Count; ++i)
        raw[(size_t) i] = state.getRawParameterValue (strata::defs[(size_t) i].id);
    bypass = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0f); // safe defaults even if a host processes before prepareToPlay
    for (auto* parameter : getParameters())
        parameter->addListener (this);
    history.reset (currentValues());
    for (auto& c : controllers)
        c.store (-1);
}

StrataProcessor::~StrataProcessor()
{
    alive->store (false); // pending async loads must not touch this instance
    cancelPendingUpdate();
    for (auto* parameter : getParameters())
        parameter->removeListener (this);
}

strata::Values StrataProcessor::currentValues() const
{
    strata::Values v {};
    for (int i = 0; i < strata::Count; ++i)
        v[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    return v;
}

void StrataProcessor::prepareToPlay (double sampleRate, int)
{
    rate = sampleRate;
    engine.prepare ((float) sampleRate);
    metronome.prepare (sampleRate);
    demo.reset();
    rebuildCapture();
    rebuildImpulses();
}

bool StrataProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto ok = [] (const juce::AudioChannelSet& set)
    { return set == juce::AudioChannelSet::mono() || set == juce::AudioChannelSet::stereo(); };
    return ok (layouts.getMainInputChannelSet()) && ok (layouts.getMainOutputChannelSet());
}

void StrataProcessor::handleMidi (const juce::MidiBuffer& midi)
{
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (! message.isController())
            continue;
        const int cc = message.getControllerNumber();
        if (cc < 0 || cc > 127)
            continue;
        int learn = learnTarget.load();
        if (learn >= 0 && learn < strata::Count && learnTarget.compare_exchange_strong (learn, -1))
        {
            for (auto& c : controllers)
            {
                int expected = learn;
                c.compare_exchange_strong (expected, -1);
            }
            controllers[(size_t) cc].store (learn);
        }
        const int param = controllers[(size_t) cc].load();
        if (param < 0 || param >= strata::Count)
            continue;
        // Hosts accept parameter changes from the audio thread; the editor follows asynchronously.
        if (auto* p = state.getParameter (strata::defs[(size_t) param].id))
            p->setValueNotifyingHost ((float) message.getControllerValue() / 127.0f);
    }
}

void StrataProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    handleMidi (midi);
    midi.clear();
    const int n = buffer.getNumSamples();
    const int inputs = getTotalNumInputChannels();
    const int outputs = getTotalNumOutputChannels();
    if (n <= 0 || outputs <= 0)
        return;

    if (demoActive.load (std::memory_order_relaxed) && wrapperType == wrapperType_Standalone)
    {
        demo.render (buffer.getWritePointer (0), n, rate.load());
        if (buffer.getNumChannels() > 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, n);
    }
    else if (inputs == 0)
    {
        buffer.clear();
    }

    const float* inL = buffer.getReadPointer (0);
    const float* inR = (inputs > 1 && buffer.getNumChannels() > 1) ? buffer.getReadPointer (1) : nullptr;
    float* outL = buffer.getWritePointer (0);
    float* outR = outputs > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (currentValues(), inL, inR, outL, outR, n);

    const bool click = clickOn.load (std::memory_order_relaxed);
    if (click)
    {
        if (! clickWasOn)
            metronome.reset();
        double bpm = clickBpm.load();
        std::optional<strata::Metronome::HostPosition> host;
        if (auto* head = getPlayHead())
            if (const auto position = head->getPosition())
            {
                if (const auto hostBpm = position->getBpm(); hostBpm && *hostBpm > 0)
                {
                    bpm = *hostBpm;
                    lastHostBpm.store (*hostBpm);
                }
                if (const auto ppq = position->getPpqPosition(); ppq && position->getIsPlaying())
                {
                    strata::Metronome::HostPosition h;
                    h.ppq = *ppq;
                    h.barStart = position->getPpqPositionOfLastBarStart().orFallback (0.0);
                    if (const auto signature = position->getTimeSignature())
                        h.beatsPerBar = signature->numerator;
                    host = h;
                }
            }
        metronome.render (outL, outR, n, bpm, strata::db (clickDb.load()), host);
    }
    clickWasOn = click;
}

juce::AudioProcessorEditor* StrataProcessor::createEditor()
{
    return new StrataEditor (*this);
}

int StrataProcessor::getNumPrograms()
{
    return strata::ProgramCount;
}

const juce::String StrataProcessor::getProgramName (int index)
{
    return strata::programName (index);
}

void StrataProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= strata::ProgramCount)
        return;
    const auto values = strata::preset (index);
    for (int i = 0; i < strata::Count; ++i)
        if (auto* p = state.getParameter (strata::defs[(size_t) i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) i]));
    program.store (index);
    {
        const juce::ScopedLock lock (presetLock);
        userPreset = juce::File();
        reference = currentValues();
    }
    recordHistory();
}

void StrataProcessor::parameterGestureChanged (int, bool starting)
{
    // Recorded on the message thread once the edit is finished.
    if (! starting && ! applyingHistory)
        triggerAsyncUpdate();
}

void StrataProcessor::handleAsyncUpdate()
{
    history.record (currentValues());
}

void StrataProcessor::recordHistory()
{
    cancelPendingUpdate();
    history.record (currentValues());
}

int StrataProcessor::controllerFor (int param) const
{
    for (int cc = 0; cc < 128; ++cc)
        if (controllers[(size_t) cc].load() == param)
            return cc;
    return -1;
}

void StrataProcessor::forgetMidi (int param)
{
    for (auto& c : controllers)
    {
        int expected = param;
        c.compare_exchange_strong (expected, -1);
    }
}

void StrataProcessor::forgetAllMidi()
{
    learnTarget.store (-1);
    for (auto& c : controllers)
        c.store (-1);
}

bool StrataProcessor::hasMidiAssignments() const
{
    for (const auto& c : controllers)
        if (c.load() >= 0)
            return true;
    return false;
}

bool StrataProcessor::loadPreset (const void* data, int sizeInBytes)
{
    if (! restoreState (data, sizeInBytes, false))
        return false;
    recordHistory();
    return true;
}

bool StrataProcessor::loadPresetFile (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock data;
    if (file.getSize() <= 0 || file.getSize() > 96 * 1024 * 1024 || ! file.loadFileAsData (data))
    {
        error = "Cannot read " + file.getFileName();
        return false;
    }
    if (! restoreState (data.getData(), (int) data.getSize(), false))
    {
        error = file.getFileName() + " is not a Strata preset (or was made by a newer version)";
        return false;
    }
    {
        const juce::ScopedLock lock (presetLock);
        userPreset = file;
    }
    recordHistory();
    return true;
}

bool StrataProcessor::savePresetFile (const juce::File& file, juce::String& error)
{
    {
        const juce::ScopedLock lock (presetLock);
        userPreset = file;
        reference = currentValues();
    }
    juce::MemoryBlock data;
    getStateInformation (data);
    if (! file.getParentDirectory().createDirectory() || ! file.replaceWithData (data.getData(), data.getSize()))
    {
        error = "Cannot write " + file.getFullPathName();
        return false;
    }
    return true;
}

juce::String StrataProcessor::presetName() const
{
    const juce::ScopedLock lock (presetLock);
    return userPreset != juce::File() ? userPreset.getFileNameWithoutExtension()
                                      : juce::String (strata::programName (program.load()));
}

juce::File StrataProcessor::presetFile() const
{
    const juce::ScopedLock lock (presetLock);
    return userPreset;
}

bool StrataProcessor::presetModified() const
{
    const auto now = currentValues();
    const juce::ScopedLock lock (presetLock);
    for (int i = 0; i < strata::Count; ++i)
    {
        const auto& d = strata::defs[(size_t) i];
        if (std::abs (now[(size_t) i] - reference[(size_t) i]) > (d.max - d.min) * 1.0e-4f)
            return true;
    }
    return false;
}

void StrataProcessor::applyValues (const strata::Values& values)
{
    const juce::ScopedValueSetter<bool> guard (applyingHistory, true);
    for (int i = 0; i < strata::Count; ++i)
        if (auto* p = state.getParameter (strata::defs[(size_t) i].id))
            if (std::abs (p->getValue() - p->convertTo0to1 (values[(size_t) i])) > 1.0e-6f)
                p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) i]));
}

void StrataProcessor::undo()
{
    handleUpdateNowIfNeeded(); // a just finished edit counts before it is undone
    if (auto values = history.undo())
        applyValues (*values);
}

void StrataProcessor::redo()
{
    handleUpdateNowIfNeeded();
    if (auto values = history.redo())
        applyValues (*values);
}

bool StrataProcessor::loadImpulse (int slot, const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFullPathName();
        return false;
    }
    if ((size_t) file.getSize() > maxImpulseFileBytes)
    {
        error = "The file is larger than 32 MB.";
        return false;
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->numChannels < 1 || reader->lengthInSamples <= 0 || reader->sampleRate < 8000)
    {
        error = "Not a usable impulse: WAV, AIFF or FLAC, mono or stereo.";
        return false;
    }
    const auto frames = (int) std::min<juce::int64> (reader->lengthInSamples,
                                                     (juce::int64) std::ceil (reader->sampleRate * strata::cab::MaxImpulseSeconds) + 64);
    const int channels = (int) std::min (2u, reader->numChannels);
    juce::AudioBuffer<float> buffer (channels, frames);
    if (! reader->read (&buffer, 0, frames, 0, true, channels > 1))
    {
        error = "The file could not be read.";
        return false;
    }
    std::vector<float> mono ((size_t) frames);
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < frames; ++i)
            mono[(size_t) i] += buffer.getSample (c, i) / (float) channels;
    return loadImpulseSamples (slot, mono, reader->sampleRate, file.getFileName(), error);
}

bool StrataProcessor::loadImpulseSamples (int slot, const std::vector<float>& mono, double fileRate,
                                          const juce::String& name, juce::String& error, bool select)
{
    slot &= 1;
    std::string message;
    const auto prepared = strata::cab::prepareImpulse (mono, fileRate, engineRate(), message);
    auto conv = prepared.empty() ? nullptr : strata::cab::Convolver::build (prepared, engineRate(), message);
    if (conv == nullptr)
    {
        error = juce::String (message);
        return false;
    }
    {
        const juce::ScopedLock lock (impulseWriteLock);
        // Keep only what can play (one second plus the resampler's margin), so states stay small.
        const auto keep = std::min (mono.size(), (size_t) std::ceil (fileRate * strata::cab::MaxImpulseSeconds) + 64);
        userImpulses[(size_t) slot] = { std::vector<float> (mono.begin(), mono.begin() + (long) keep), fileRate, name };
        engine.cab().impulses (slot).post (std::move (conv));
    }
    if (select)
    {
        auto set = [this] (const char* id, float value)
        {
            if (auto* p = state.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
        };
        set (slot == 0 ? "cab_model" : "cab_b_model", (float) strata::cab::UserImpulse);
        set (slot == 0 ? "cab_a_on" : "cab_b_on", 1.0f);
    }
    return true;
}

bool StrataProcessor::buildImpulse (int slot)
{
    const juce::ScopedLock lock (impulseWriteLock);
    const auto& stored = userImpulses[(size_t) slot];
    if (stored.samples.empty())
        return false;
    std::string message;
    const auto prepared = strata::cab::prepareImpulse (stored.samples, stored.rate, engineRate(), message);
    auto conv = prepared.empty() ? nullptr : strata::cab::Convolver::build (prepared, engineRate(), message);
    if (conv == nullptr)
        return false;
    engine.cab().impulses (slot).post (std::move (conv));
    return true;
}

void StrataProcessor::rebuildImpulses()
{
    for (int slot = 0; slot < 2; ++slot)
    {
        const auto* playing = engine.cab().playing (slot);
        if (playing == nullptr || std::abs (playing->hostRate() - engineRate()) > 0.5)
            buildImpulse (slot);
    }
}

void StrataProcessor::unloadImpulse (int slot)
{
    slot &= 1;
    const juce::ScopedLock lock (impulseWriteLock);
    userImpulses[(size_t) slot] = {};
    engine.cab().impulses (slot).cancel();
    engine.cab().impulses (slot).collect();
    engine.cab().unload (slot);
}

bool StrataProcessor::hasImpulse (int slot) const
{
    const juce::ScopedLock lock (impulseWriteLock);
    return ! userImpulses[(size_t) (slot & 1)].samples.empty() || ((slot & 1) == 0 && impulses.current().length > 0);
}

// ------------------------------------------------------------------------------- captures
double StrataProcessor::engineRate() const
{
    return juce::jlimit (32000.0, 192000.0, rate.load());
}

StrataProcessor::PreparedCapture StrataProcessor::buildCapture (const juce::String& json, const juce::String& fileName,
                                                                 strata::amp::Quality q, double sampleRate, bool cal,
                                                                 double dbu, juce::String& error)
{
    PreparedCapture p;
    // Calibration needs the capture's own input level, so the model is read twice when it is on.
    std::string message;
    auto built = strata::amp::Capture::load (json.toStdString(), sampleRate, q, 0.0, message);
    if (built != nullptr && cal)
    {
        const double trim = strata::amp::calibrationDb (built->info(), true, dbu);
        if (trim != 0.0)
            built = strata::amp::Capture::load (json.toStdString(), sampleRate, q, trim, message);
    }
    if (built == nullptr)
    {
        error = juce::String (message);
        return p;
    }
    p.capture = std::move (built);
    p.json = json;
    p.fileName = fileName;
    p.quality = q;
    return p;
}

StrataProcessor::PreparedCapture StrataProcessor::prepareCapture (const juce::String& json, const juce::String& fileName,
                                                                   strata::amp::Quality q, juce::String& error) const
{
    bool cal;
    double dbu;
    {
        const juce::ScopedLock lock (captureLock);
        cal = calibrate;
        dbu = interfaceDbu;
    }
    return buildCapture (json, fileName, q, engineRate(), cal, dbu, error);
}

void StrataProcessor::commitCapture (PreparedCapture prepared, bool selectModel)
{
    if (prepared.capture == nullptr)
        return;
    {
        const juce::ScopedLock lock (captureLock);
        captureJson = prepared.json;
        captureFile = prepared.fileName;
        captureMeta = prepared.capture->info();
        quality = prepared.quality;
        if (selectModel)
            captureCabMode = 0; // a new file: trust what it says until the player overrides it
        // The override belongs to this capture: it changes when the capture is handed over, not while
        // the previous capture is still playing (a restore may take a while to build).
        engine.amp().setCabOverride (captureCabMode);
        if (std::abs (prepared.capture->hostRate() - engineRate()) > 0.5)
        {
            builtRate = 0; // the sample rate changed while it was being built
            rebuildCapture();
        }
        else
        {
            builtRate = prepared.capture->hostRate();
            reportLatency (prepared.capture->latency());
            engine.amp().captures().post (std::move (prepared.capture));
        }
    }
    if (selectModel)
        if (auto* p = state.getParameter (strata::defs[strata::Model].id))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) strata::amp::CaptureModel));
}

void StrataProcessor::rebuildCapture()
{
    const juce::ScopedLock lock (captureLock);
    engine.amp().captures().collect();
    if (captureJson.isEmpty() || builtRate == engineRate())
        return;
    juce::String error;
    auto prepared = prepareCapture (captureJson, captureFile, quality, error);
    if (prepared.capture == nullptr)
        return;
    builtRate = engineRate();
    reportLatency (prepared.capture->latency());
    engine.amp().captures().post (std::move (prepared.capture));
}

void StrataProcessor::reportLatency (int samples)
{
    if (samples == getLatencySamples())
        return;
    // Hosts expect latency changes on the message thread.
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread())
        setLatencySamples (samples);
    else
        juce::MessageManager::callAsync ([this, samples, guard = alive]
                                         {
                                             if (guard->load())
                                                 setLatencySamples (samples);
                                         });
}

bool StrataProcessor::loadCaptureText (const juce::String& json, const juce::String& fileName, juce::String& error,
                                       bool selectModel)
{
    auto prepared = prepareCapture (json, fileName, captureQuality(), error);
    if (prepared.capture == nullptr)
        return false;
    commitCapture (std::move (prepared), selectModel);
    return true;
}

namespace
{
bool readCaptureFile (const juce::File& file, juce::String& text, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "File not found: " + file.getFullPathName();
        return false;
    }
    if ((size_t) file.getSize() > maxCaptureFileBytes)
    {
        error = "The file is larger than 16 MB.";
        return false;
    }
    text = file.loadFileAsString();
    if (text.isEmpty())
    {
        error = "The file could not be read.";
        return false;
    }
    return true;
}
} // namespace

bool StrataProcessor::loadCapture (const juce::File& file, juce::String& error)
{
    juce::String text;
    return readCaptureFile (file, text, error) && loadCaptureText (text, file.getFileName(), error);
}

void StrataProcessor::loadCaptureAsync (const juce::File& file, std::function<void (const juce::String&)> done)
{
    // Everything the worker needs is copied now; it never touches the processor.
    const auto q = captureQuality();
    const double sampleRate = engineRate();
    const bool cal = calibrationEnabled();
    const double dbu = interfaceLevelDbu();
    juce::Thread::launch ([this, file, q, sampleRate, cal, dbu, done, guard = alive]
    {
        juce::String text, error;
        PreparedCapture prepared;
        if (guard->load() && readCaptureFile (file, text, error))
            prepared = buildCapture (text, file.getFileName(), q, sampleRate, cal, dbu, error);
        auto shared = std::make_shared<PreparedCapture> (std::move (prepared));
        juce::MessageManager::callAsync ([this, shared, error, done, guard]
        {
            if (! guard->load())
                return;
            if (shared->capture != nullptr)
                commitCapture (std::move (*shared));
            if (done)
                done (shared->capture == nullptr && error.isEmpty() ? juce::String ("The capture could not be loaded.") : error);
        });
    });
}

void StrataProcessor::unloadCapture()
{
    const juce::ScopedLock lock (captureLock);
    captureJson.clear();
    captureFile.clear();
    captureMeta = {};
    builtRate = 0;
    engine.amp().captures().cancel();
    engine.amp().captures().collect();
    engine.amp().unload();
    reportLatency (0);
}

bool StrataProcessor::hasCapture() const
{
    const juce::ScopedLock lock (captureLock);
    return captureJson.isNotEmpty();
}

juce::String StrataProcessor::captureName() const
{
    const juce::ScopedLock lock (captureLock);
    if (captureJson.isEmpty())
        return {};
    return captureMeta.name.empty() ? captureFile.upToLastOccurrenceOf (".", false, false)
                                    : juce::String::fromUTF8 (captureMeta.name.c_str());
}

strata::amp::CaptureInfo StrataProcessor::captureInfo() const
{
    const juce::ScopedLock lock (captureLock);
    return captureMeta;
}

strata::amp::Quality StrataProcessor::captureQuality() const
{
    const juce::ScopedLock lock (captureLock);
    return quality;
}

void StrataProcessor::setCaptureQuality (strata::amp::Quality q)
{
    const juce::ScopedLock lock (captureLock);
    if (q == quality)
        return;
    quality = q;
    builtRate = 0; // rebuild with the new quality
    rebuildCapture();
}

void StrataProcessor::setCalibration (bool enabled, double dbu)
{
    const juce::ScopedLock lock (captureLock);
    dbu = juce::jlimit (-20.0, 30.0, std::isfinite (dbu) ? dbu : 12.0);
    if (enabled == calibrate && dbu == interfaceDbu)
        return;
    calibrate = enabled;
    interfaceDbu = dbu;
    builtRate = 0;
    rebuildCapture();
}

void StrataProcessor::setCaptureCab (int mode)
{
    const juce::ScopedLock lock (captureLock);
    captureCabMode = juce::jlimit (0, 2, mode);
    engine.amp().setCabOverride (captureCabMode);
}

int StrataProcessor::captureCab() const
{
    const juce::ScopedLock lock (captureLock);
    return captureCabMode;
}

bool StrataProcessor::captureHasCab() const
{
    const juce::ScopedLock lock (captureLock);
    return captureCabMode == 0 ? captureMeta.cabIncluded : captureCabMode == 2;
}

void StrataProcessor::setInputChannel (int channel)
{
    engine.setInputChannel (channel);
}

bool StrataProcessor::calibrationEnabled() const
{
    const juce::ScopedLock lock (captureLock);
    return calibrate;
}

double StrataProcessor::interfaceLevelDbu() const
{
    const juce::ScopedLock lock (captureLock);
    return interfaceDbu;
}

void StrataProcessor::selectSlot (int slot)
{
    if (slot < 0 || slot > 1 || slot == slotIndex)
        return;
    getStateInformation (slots[(size_t) slotIndex]);
    if (slots[(size_t) slot].isEmpty())
        slots[(size_t) slot] = slots[(size_t) slotIndex];
    if (restoreState (slots[(size_t) slot].getData(), (int) slots[(size_t) slot].getSize()))
        slotIndex = slot;
    recordHistory();
}

void StrataProcessor::copyToOtherSlot()
{
    getStateInformation (slots[(size_t) (1 - slotIndex)]);
}

juce::String StrataProcessor::impulseName (int slot) const
{
    const juce::ScopedLock lock (impulseWriteLock);
    const auto& stored = userImpulses[(size_t) (slot & 1)];
    if (! stored.samples.empty())
        return stored.name;
    return (slot & 1) == 0 ? juce::String::fromUTF8 (impulses.current().name) : juce::String();
}

void StrataProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root (rootType);
    root.setProperty ("version", stateVersion, nullptr);
    root.setProperty ("program", program.load(), nullptr);
    {
        const juce::ScopedLock lock (presetLock);
        if (userPreset != juce::File())
            root.setProperty ("presetFile", userPreset.getFullPathName(), nullptr);
    }
    root.appendChild (state.copyState(), nullptr);

    strata::Impulse ir;
    {
        const juce::ScopedLock lock (impulseWriteLock);
        ir = impulses.current();
    }
    juce::ValueTree impulse (impulseType);
    impulse.setProperty ("name", juce::String::fromUTF8 (ir.name), nullptr);
    impulse.setProperty ("length", (int) ir.length, nullptr);
    juce::MemoryBlock samples (ir.data.data(), ir.length * sizeof (float));
    impulse.setProperty ("data", samples.toBase64Encoding(), nullptr);
    root.appendChild (impulse, nullptr);

    {
        const juce::ScopedLock lock (impulseWriteLock);
        juce::ValueTree slotsTree (impulsesType);
        for (int k = 0; k < 2; ++k)
        {
            const auto& stored = userImpulses[(size_t) k];
            if (stored.samples.empty())
                continue;
            juce::ValueTree node (slotType);
            node.setProperty ("index", k, nullptr);
            node.setProperty ("name", stored.name, nullptr);
            node.setProperty ("rate", stored.rate, nullptr);
            juce::MemoryBlock data (stored.samples.data(), stored.samples.size() * sizeof (float));
            node.setProperty ("data", data.toBase64Encoding(), nullptr);
            slotsTree.appendChild (node, nullptr);
        }
        root.appendChild (slotsTree, nullptr);
    }

    {
        const juce::ScopedLock lock (captureLock);
        juce::ValueTree capture (captureType);
        capture.setProperty ("calibrate", calibrate, nullptr);
        capture.setProperty ("interfaceDbu", interfaceDbu, nullptr);
        capture.setProperty ("quality", quality == strata::amp::Quality::Lite ? "lite" : "full", nullptr);
        capture.setProperty ("cab", captureCabMode, nullptr);
        if (captureJson.isNotEmpty())
        {
            capture.setProperty ("file", captureFile, nullptr);
            capture.setProperty ("json", captureJson, nullptr);
        }
        root.appendChild (capture, nullptr);
    }

    juce::ValueTree midi (midiType);
    for (int cc = 0; cc < 128; ++cc)
        if (const int param = controllers[(size_t) cc].load(); param >= 0 && param < strata::Count)
        {
            juce::ValueTree node (controllerType);
            node.setProperty ("cc", cc, nullptr);
            node.setProperty ("param", strata::defs[(size_t) param].id, nullptr);
            midi.appendChild (node, nullptr);
        }
    root.appendChild (midi, nullptr);

    juce::ValueTree click (metronomeType);
    click.setProperty ("bpm", clickBpm.load(), nullptr);
    click.setProperty ("level", clickDb.load(), nullptr);
    root.appendChild (click, nullptr);
    root.setProperty ("inputChannel", engine.inputChannel(), nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void StrataProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (restoreState (data, sizeInBytes, true))
    {
        cancelPendingUpdate();
        history.reset (currentValues()); // a loaded project starts without undo steps
    }
}

bool StrataProcessor::restoreState (const void* data, int sizeInBytes, bool project)
{
    if (data == nullptr || sizeInBytes <= 0)
        return false;
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return false;
    const auto root = juce::ValueTree::fromXml (*xml);
    const int version = (int) root.getProperty ("version", 0);
    if (! root.hasType (rootType) || version < 1 || version > stateVersion)
        return false;
    auto params = root.getChildWithName (state.state.getType());
    if (! params.isValid())
        return false;
    const int index = (int) root.getProperty ("program", 0);
    if (index < 0 || index >= strata::ProgramCount)
        return false;

    strata::Impulse ir;
    const auto impulse = root.getChildWithName (impulseType);
    if (impulse.isValid())
    {
        const int length = (int) impulse.getProperty ("length", 0);
        juce::MemoryBlock samples;
        if (length < 0 || length > (int) ir.data.size()
            || ! samples.fromBase64Encoding (impulse.getProperty ("data").toString())
            || samples.getSize() != (size_t) length * sizeof (float))
            return false;
        std::memcpy (ir.data.data(), samples.getData(), samples.getSize());
        for (int i = 0; i < length; ++i)
            if (! std::isfinite (ir.data[(size_t) i]) || std::abs (ir.data[(size_t) i]) > 4.0f)
                return false;
        ir.length = (uint32_t) length;
        const auto name = impulse.getProperty ("name").toString().toStdString().substr (0, sizeof (ir.name) - 1);
        std::copy (name.begin(), name.end(), ir.name);
    }

    // Long impulses (version 3): samples as read from the file, rebuilt for the current rate.
    std::array<StoredImpulse, 2> stored;
    for (const auto& node : root.getChildWithName (impulsesType))
    {
        const int k = (int) node.getProperty ("index", -1);
        const double fileRate = (double) node.getProperty ("rate", 0.0);
        juce::MemoryBlock samples;
        if (k < 0 || k > 1 || ! (fileRate >= 8000 && fileRate <= 768000)
            || ! samples.fromBase64Encoding (node.getProperty ("data").toString()) || samples.getSize() % sizeof (float) != 0
            || samples.getSize() / sizeof (float) > (size_t) std::ceil (fileRate * strata::cab::MaxImpulseSeconds) + 64)
            return false;
        auto& s = stored[(size_t) k];
        s.samples.resize (samples.getSize() / sizeof (float));
        std::memcpy (s.samples.data(), samples.getData(), samples.getSize());
        for (float x : s.samples)
            if (! std::isfinite (x) || std::abs (x) > 64.0f)
                return false;
        s.rate = fileRate;
        s.name = node.getProperty ("name").toString();
    }

    // MIDI assignments (projects only). Unknown parameter ids are skipped.
    std::array<int, 128> midiMap;
    midiMap.fill (-1);
    for (const auto& node : root.getChildWithName (midiType))
    {
        const int cc = (int) node.getProperty ("cc", -1);
        const auto id = node.getProperty ("param").toString();
        for (int i = 0; i < strata::Count && cc >= 0 && cc < 128; ++i)
            if (id == strata::defs[(size_t) i].id)
                midiMap[(size_t) cc] = i;
    }

    // Older states lack the parameters added since (transpose, the third-octave bands, ...). replaceState
    // would keep their current values, so the previous sound would leak in: give them their defaults.
    for (int i = 0; i < strata::Count; ++i)
    {
        const juce::String id (strata::defs[(size_t) i].id);
        if (! params.getChildWithProperty ("id", id).isValid())
        {
            juce::ValueTree missing ("PARAM");
            missing.setProperty ("id", id, nullptr);
            missing.setProperty ("value", strata::defs[(size_t) i].def, nullptr);
            params.appendChild (missing, nullptr);
        }
    }
    state.replaceState (params);
    if (project)
    {
        for (int cc = 0; cc < 128; ++cc)
            controllers[(size_t) cc].store (midiMap[(size_t) cc]);
        const auto click = root.getChildWithName (metronomeType);
        const double bpm = click.isValid() ? (double) click.getProperty ("bpm", 120.0) : 120.0;
        const float level = click.isValid() ? (float) click.getProperty ("level", -12.0) : -12.0f;
        setMetronomeTempo (std::isfinite (bpm) ? bpm : 120.0);
        setMetronomeLevel (std::isfinite (level) ? level : -12.0f);
        engine.setInputChannel ((int) root.getProperty ("inputChannel", 0));
    }
    {
        const juce::ScopedLock lock (impulseWriteLock);
        impulses.publish (ir);
    }
    for (int k = 0; k < 2; ++k)
    {
        juce::String error;
        if (stored[(size_t) k].samples.empty()
            || ! loadImpulseSamples (k, stored[(size_t) k].samples, stored[(size_t) k].rate, stored[(size_t) k].name, error, false))
            unloadImpulse (k);
    }
    program.store (index);
    {
        // The sound counts as unmodified right after loading; a preset file path names it.
        const juce::ScopedLock lock (presetLock);
        const auto path = root.getProperty ("presetFile").toString();
        userPreset = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
        reference = currentValues();
    }

    // Capture: rebuilt from the embedded text, so projects never depend on the original file.
    const auto capture = root.getChildWithName (captureType);
    {
        const juce::ScopedLock lock (captureLock);
        calibrate = capture.isValid() && (bool) capture.getProperty ("calibrate", false);
        const double dbu = capture.isValid() ? (double) capture.getProperty ("interfaceDbu", 12.0) : 12.0;
        interfaceDbu = std::isfinite (dbu) ? juce::jlimit (-20.0, 30.0, dbu) : 12.0;
        quality = capture.isValid() && capture.getProperty ("quality").toString() == "lite" ? strata::amp::Quality::Lite
                                                                                             : strata::amp::Quality::Full;
        // Applied to the engine with the capture in commitCapture().
        captureCabMode = capture.isValid() ? juce::jlimit (0, 2, (int) capture.getProperty ("cab", 0)) : 0;
    }
    const auto json = capture.isValid() ? capture.getProperty ("json").toString() : juce::String();
    juce::String error;
    if (json.isEmpty() || ! loadCaptureText (json, capture.getProperty ("file").toString(), error, false))
    {
        unloadCapture();
        const juce::ScopedLock lock (captureLock);
        engine.amp().setCabOverride (captureCabMode);
    }
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StrataProcessor();
}
