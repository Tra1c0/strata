#pragma once

#include "amp/AmpSlot.h"
#include "core/Engine.h"
#include "core/History.h"
#include "core/Metronome.h"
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
    bool acceptsMidi() const override { return true; }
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

    // What the loaded capture contains: 0 = as its file says, 1 = amp only, 2 = full rig (amp and cab).
    // Stored with the capture; a newly loaded file starts at 0.
    void setCaptureCab (int mode);
    int captureCab() const;
    // The effective answer: the capture contains a cabinet.
    bool captureHasCab() const;

    // Which interface input carries the guitar (0 = input 1, 1 = input 2). Part of the project, not of presets.
    void setInputChannel (int channel);
    int inputChannel() const { return engine.inputChannel(); }

    strata::Tuner& tuner() { return tunerState; }
    strata::InputCheck& inputCheck() { return engine.inputCheck; }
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

    // MIDI learn: the next controller (CC) that arrives controls `param`. One CC per parameter,
    // one parameter per CC. Assignments belong to the project, not to presets or A/B.
    void startMidiLearn (int param) { learnTarget.store (param); }
    void cancelMidiLearn() { learnTarget.store (-1); }
    int midiLearnTarget() const { return learnTarget.load(); }
    int controllerFor (int param) const; // -1 if none
    void forgetMidi (int param);
    void forgetAllMidi();
    bool hasMidiAssignments() const;

    // Metronome (practice click after the chain). It follows the host's tempo and beats when the
    // host provides them, otherwise its own tempo. Tempo and level belong to the project. Any thread.
    void setMetronome (bool on) { clickOn.store (on); }
    bool metronomeOn() const { return clickOn.load(); }
    void setMetronomeTempo (double bpm) { clickBpm.store (juce::jlimit (30.0, 300.0, bpm)); }
    double metronomeTempo() const { return clickBpm.load(); }
    void setMetronomeLevel (float decibels) { clickDb.store (juce::jlimit (-40.0f, 0.0f, decibels)); }
    float metronomeLevel() const { return clickDb.load(); }
    double hostTempo() const { return lastHostBpm.load(); } // 0 if the host gives none

    // Loads a preset file's data: like a project, but keeps the MIDI assignments and adds an undo step.
    bool loadPreset (const void* data, int sizeInBytes);
    // The same from a file; the file name becomes the preset name. Message thread.
    bool loadPresetFile (const juce::File&, juce::String& error);
    // Saves the sound (with its capture and impulses) as a preset file and names the sound after it.
    bool savePresetFile (const juce::File&, juce::String& error);
    // Name of the loaded preset file, or of the factory program.
    juce::String presetName() const;
    juce::File presetFile() const;
    // True when the values differ from the loaded preset or program.
    bool presetModified() const;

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
    // `project`: also MIDI assignments and metronome settings (not for presets and A/B).
    bool restoreState (const void* data, int sizeInBytes, bool project = false);
    void handleMidi (const juce::MidiBuffer&);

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
    juce::CriticalSection presetLock; // guards the two fields below (hosts may load state off the message thread)
    juce::File userPreset;
    strata::Values reference = strata::defaults();
    std::array<std::atomic<int>, 128> controllers; // CC -> parameter, -1 = none
    std::atomic<int> learnTarget { -1 };
    strata::Metronome metronome;
    std::atomic<bool> clickOn { false };
    bool clickWasOn = false;
    std::atomic<double> clickBpm { 120.0 }, lastHostBpm { 0.0 };
    std::atomic<float> clickDb { -12.0f };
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
    int captureCabMode = 0;
    double builtRate = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrataProcessor)
};
