#include "plugin/PluginProcessor.h"

#include "core/Presets.h"
#include "legacy/IrDecode.h"
#include "plugin/ParameterLayout.h"
#include "plugin/PluginEditor.h"

namespace
{
const juce::Identifier rootType { "STRATA" };
const juce::Identifier impulseType { "Impulse" };
constexpr int stateVersion = 1;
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
        demo.render (buffer.getWritePointer (0), n, rate);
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
    if (! root.hasType (rootType) || (int) root.getProperty ("version", 0) != stateVersion)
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
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StrataProcessor();
}
