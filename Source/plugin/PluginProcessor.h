#pragma once

#include "core/Engine.h"
#include "plugin/DemoLoop.h"

#include <juce_audio_processors/juce_audio_processors.h>

class StrataProcessor final : public juce::AudioProcessor
{
public:
    StrataProcessor();
    ~StrataProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Strata"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 35.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioParameterBool* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorValueTreeState& parameters() { return state; }

    // Loads a WAV impulse for the "User IR" cabinet. Message thread only.
    bool loadImpulse (const juce::File& file, juce::String& error);
    juce::String impulseName() const;
    const strata::Impulse& impulse() const { return impulses.current(); }

    strata::Tuner& tuner() { return tunerState; }
    float inputPeak() const { return engine.inputPeak(); }
    float outputPeak() const { return engine.outputPeak(); }

    // Last editor scale, kept while the plugin instance lives.
    float editorScale = 1.0f;

    // A/B compare: two complete sounds, switched as a whole. Message thread only.
    void selectSlot (int slot);
    int activeSlot() const { return slotIndex; }
    void copyToOtherSlot();

    // Standalone only: replaces the guitar input with the built-in demo phrase.
    void setDemoLoop (bool on) { demoActive.store (on); }
    bool demoLoop() const { return demoActive.load(); }

private:
    strata::Values currentValues() const;
    bool restoreState (const void* data, int sizeInBytes);

    juce::AudioProcessorValueTreeState state;
    std::array<std::atomic<float>*, strata::Count> raw {};
    juce::AudioParameterBool* bypass = nullptr;

    strata::IrExchange impulses;
    juce::CriticalSection impulseWriteLock; // hosts may save or load state off the message thread
    strata::Tuner tunerState;
    strata::Engine engine { impulses, tunerState };
    strata::DemoLoop demo;
    std::atomic<bool> demoActive { false };
    std::atomic<int> program { 0 };
    std::array<juce::MemoryBlock, 2> slots;
    int slotIndex = 0;
    double rate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrataProcessor)
};
