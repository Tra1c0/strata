#include "plugin/PluginProcessor.h"

#include "core/Presets.h"
#include "legacy/IrDecode.h"
#include "plugin/ParameterLayout.h"
#include "plugin/PluginEditor.h"

namespace
{
const juce::Identifier rootType { "STRATA" };
const juce::Identifier impulseType { "Impulse" };
const juce::Identifier captureType { "Capture" };
constexpr int stateVersion = 2;          // 2: capture and calibration; 1 still loads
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
}

StrataProcessor::~StrataProcessor()
{
    alive->store (false); // pending async loads must not touch this instance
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
    demo.reset();
    rebuildCapture();
}

bool StrataProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto ok = [] (const juce::AudioChannelSet& set)
    { return set == juce::AudioChannelSet::mono() || set == juce::AudioChannelSet::stereo(); };
    return ok (layouts.getMainInputChannelSet()) && ok (layouts.getMainOutputChannelSet());
}

void StrataProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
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
}

bool StrataProcessor::loadImpulse (const juce::File& file, juce::String& error)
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
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        error = "The file could not be read.";
        return false;
    }
    const auto* bytes = static_cast<const uint8_t*> (data.getData());
    strata::Impulse ir;
    if (! strata::decodeIR (std::vector<uint8_t> (bytes, bytes + data.getSize()), ir))
    {
        error = "Not a usable impulse: uncompressed WAV, mono or stereo, 16/24/32-bit PCM or 32-bit float.";
        return false;
    }
    const auto name = file.getFileName().toStdString().substr (0, sizeof (ir.name) - 1);
    std::copy (name.begin(), name.end(), ir.name);
    const juce::ScopedLock lock (impulseWriteLock);
    impulses.publish (ir);
    return true;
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
}

void StrataProcessor::copyToOtherSlot()
{
    getStateInformation (slots[(size_t) (1 - slotIndex)]);
}

juce::String StrataProcessor::impulseName() const
{
    return juce::String::fromUTF8 (impulses.current().name);
}

void StrataProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root (rootType);
    root.setProperty ("version", stateVersion, nullptr);
    root.setProperty ("program", program.load(), nullptr);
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
        const juce::ScopedLock lock (captureLock);
        juce::ValueTree capture (captureType);
        capture.setProperty ("calibrate", calibrate, nullptr);
        capture.setProperty ("interfaceDbu", interfaceDbu, nullptr);
        capture.setProperty ("quality", quality == strata::amp::Quality::Lite ? "lite" : "full", nullptr);
        if (captureJson.isNotEmpty())
        {
            capture.setProperty ("file", captureFile, nullptr);
            capture.setProperty ("json", captureJson, nullptr);
        }
        root.appendChild (capture, nullptr);
    }

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void StrataProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    restoreState (data, sizeInBytes);
}

bool StrataProcessor::restoreState (const void* data, int sizeInBytes)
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
    const auto params = root.getChildWithName (state.state.getType());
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

    state.replaceState (params);
    {
        const juce::ScopedLock lock (impulseWriteLock);
        impulses.publish (ir);
    }
    program.store (index);

    // Capture: rebuilt from the embedded text, so projects never depend on the original file.
    const auto capture = root.getChildWithName (captureType);
    {
        const juce::ScopedLock lock (captureLock);
        calibrate = capture.isValid() && (bool) capture.getProperty ("calibrate", false);
        const double dbu = capture.isValid() ? (double) capture.getProperty ("interfaceDbu", 12.0) : 12.0;
        interfaceDbu = std::isfinite (dbu) ? juce::jlimit (-20.0, 30.0, dbu) : 12.0;
        quality = capture.isValid() && capture.getProperty ("quality").toString() == "lite" ? strata::amp::Quality::Lite
                                                                                             : strata::amp::Quality::Full;
    }
    const auto json = capture.isValid() ? capture.getProperty ("json").toString() : juce::String();
    juce::String error;
    if (json.isEmpty() || ! loadCaptureText (json, capture.getProperty ("file").toString(), error, false))
        unloadCapture();
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StrataProcessor();
}
