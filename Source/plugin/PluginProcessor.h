#pragma once

#include "amp/AmpSlot.h"
#include "core/Engine.h"
#include "core/History.h"
#include "plugin/DemoLoop.h"

#include <juce_audio_processors/juce_audio_processors.h>

class StrataProcessor final : public juce::AudioProcessor,
                              private juce::AudioProcessorParameter::Listener,
                              public juce::AsyncUpdater
{
public:
    StrataProcessor();
    ~StrataProcessor() override;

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

    // ---- Cabinet impulses. Message thread unless noted.

    // Loads an impulse file (WAV, AIFF or FLAC, any rate, mono or stereo; the first second is used)
    // into slot 0 (A) or 1 (B), selects "User IR" there and switches slot B on.
    bool loadImpulse (int slot, const juce::File& file, juce::String& error);
    bool loadImpulse (const juce::File& file, juce::String& error) { return loadImpulse (0, file, error); }
    // The same from samples already read (mono, any rate). Any thread.
    bool loadImpulseSamples (int slot, const std::vector<float>& mono, double fileRate, const juce::String& name,
                             juce::String& error, bool select = true);
    void unloadImpulse (int slot);
    bool hasImpulse (int slot) const;
    juce::String impulseName (int slot = 0) const;
    // The prototype's impulse (projects of version 1, played by slot A when it has no other impulse).
    const strata::Impulse& impulse() const { return impulses.current(); }

    // ---- Amp captures (.nam). Message thread unless noted.

    // A capture built for the current sample rate, not yet playing. Any thread.
    struct PreparedCapture
    {
        std::unique_ptr<strata::amp::Capture> capture;
        juce::String json, fileName;
        strata::amp::Quality quality = strata::amp::Quality::Full;
    };
    PreparedCapture prepareCapture (const juce::String& json, const juce::String& fileName,
                                    strata::amp::Quality quality, juce::String& error) const;
    // The same without touching the processor: safe on a worker thread that may outlive it.
    static PreparedCapture buildCapture (const juce::String& json, const juce::String& fileName,
                                         strata::amp::Quality quality, double sampleRate, bool calibrated,
                                         double interfaceDbu, juce::String& error);
    // The rate the engine runs at (the host rate, clamped like Engine::prepare).
    double engineRate() const;
    // Plays a prepared capture (crossfade), selects the "Capture" amp model and reports latency.
    void commitCapture (PreparedCapture prepared, bool selectModel = true);

    bool loadCaptureText (const juce::String& json, const juce::String& fileName, juce::String& error,
                          bool selectModel = true);
    bool loadCapture (const juce::File& file, juce::String& error);
    // Reads and builds on a worker thread, then commits on the message thread and calls `done`
    // with an empty string or an error message.
    void loadCaptureAsync (const juce::File& file, std::function<void (const juce::String&)> done);
    void unloadCapture();

    bool hasCapture() const;
    juce::String captureName() const;
    strata::amp::CaptureInfo captureInfo() const;
    strata::amp::Quality captureQuality() const;
    void setCaptureQuality (strata::amp::Quality quality);

    // Input calibration: trims the capture input by interfaceDbu - the capture's input level.
    void setCalibration (bool enabled, double interfaceDbu);
    bool calibrationEnabled() const;
    double interfaceLevelDbu() const;

    strata::Tuner& tuner() { return tunerState; }
    float inputPeak() const { return engine.inputPeak(); }
    float outputPeak() const { return engine.outputPeak(); }

    // Last editor scale, kept while the plugin instance lives.
    float editorScale = 1.0f;

    // A/B compare: two complete sounds, switched as a whole. Message thread only.
    void selectSlot (int slot);
    int activeSlot() const { return slotIndex; }
    void copyToOtherSlot();

    // Undo / redo of parameter values. Each finished edit (a knob drag, a click, a program or
    // preset change) is one step. Message thread only.
    void undo();
    void redo();
    bool canUndo() const { return history.canUndo(); }
    bool canRedo() const { return history.canRedo(); }
    // Records the current values as a step (called after edits without host gestures).
    void recordHistory();

    // Standalone only: replaces the guitar input with the built-in demo phrase.
    void setDemoLoop (bool on) { demoActive.store (on); }
    bool demoLoop() const { return demoActive.load(); }

private:
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override;
    void handleAsyncUpdate() override;
    void applyValues (const strata::Values&);

    strata::Values currentValues() const;
    void rebuildCapture();
    void rebuildImpulses();
    bool buildImpulse (int slot); // posts the stored impulse of `slot` for the engine rate
    void reportLatency (int samples);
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
    std::atomic<double> rate { 48000.0 };
    strata::History history;
    bool applyingHistory = false;

    struct StoredImpulse
    {
        std::vector<float> samples; // mono, as read from the file (at most one second plus a margin)
        double rate = 0;
        juce::String name;
    };
    std::array<StoredImpulse, 2> userImpulses; // guarded by impulseWriteLock

    juce::CriticalSection captureLock; // guards the fields below and serialises posts to the engine
    juce::String captureJson, captureFile;
    strata::amp::CaptureInfo captureMeta;
    strata::amp::Quality quality = strata::amp::Quality::Full;
    bool calibrate = false;
    double interfaceDbu = 12.0;
    double builtRate = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrataProcessor)
};
