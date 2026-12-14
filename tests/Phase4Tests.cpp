#include "core/History.h"
#include "core/Metronome.h"
#include "core/PitchShifter.h"

#include <cmath>
#include <vector>
#include "core/Presets.h"
#include "plugin/PluginProcessor.h"
#include "plugin/PresetLibrary.h"
#include "TestEnv.h"

#include <catch2/catch_test_macros.hpp>

using namespace strata;

namespace
{
void edit (StrataProcessor& p, int param, float value)
{
    auto* parameter = p.parameters().getParameter (defs[(size_t) param].id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    parameter->endChangeGesture();
    p.handleUpdateNowIfNeeded();
}

float valueOf (StrataProcessor& p, int param)
{
    return p.parameters().getRawParameterValue (defs[(size_t) param].id)->load();
}
} // namespace

TEST_CASE ("history steps back and forth", "[phase4][undo]")
{
    History h (3);
    auto v = defaults();
    h.reset (v);
    REQUIRE_FALSE (h.canUndo());
    REQUIRE_FALSE (h.record (v)); // unchanged values are no step
    for (float gain : { 10.0f, 20.0f, 30.0f, 40.0f })
    {
        v[Gain] = gain;
        REQUIRE (h.record (v));
    }
    // The limit keeps the three most recent steps.
    REQUIRE ((*h.undo())[Gain] == 30.0f);
    REQUIRE ((*h.undo())[Gain] == 20.0f);
    REQUIRE ((*h.undo())[Gain] == 10.0f);
    REQUIRE_FALSE (h.undo().has_value());
    REQUIRE ((*h.redo())[Gain] == 20.0f);
    v[Gain] = 99.0f;
    h.record (v);
    REQUIRE_FALSE (h.canRedo()); // a new edit drops the redo steps
}

TEST_CASE ("processor undoes knob edits and program changes", "[phase4][undo]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    REQUIRE_FALSE (p.canUndo());
    edit (p, Gain, 80.0f);
    edit (p, Bass, 4.0f);
    REQUIRE (p.canUndo());
    p.undo();
    REQUIRE (valueOf (p, Bass) == defs[Bass].def);
    REQUIRE (valueOf (p, Gain) == 80.0f);
    p.redo();
    REQUIRE (valueOf (p, Bass) == 4.0f);

    p.setCurrentProgram (3);
    const float programGain = valueOf (p, Gain);
    p.undo();
    REQUIRE (valueOf (p, Gain) == 80.0f);
    p.redo();
    REQUIRE (valueOf (p, Gain) == programGain);
}

TEST_CASE ("a loaded project starts without undo steps", "[phase4][undo]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    edit (p, Gain, 80.0f);
    juce::MemoryBlock data;
    p.getStateInformation (data);
    StrataProcessor q;
    q.setStateInformation (data.getData(), (int) data.getSize());
    REQUIRE_FALSE (q.canUndo());
    REQUIRE (valueOf (q, Gain) == 80.0f);
}

namespace
{
// Strongest frequency (60 ... 600 Hz, 0.5 Hz steps) of the second half, Hann-windowed.
double measuredHz (const std::vector<float>& x, double rate)
{
    const size_t start = x.size() / 2, n = x.size() - start;
    double best = 0, bestHz = 0;
    for (double hz = 60; hz <= 600; hz += 0.5)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * 3.141592653589793 * (double) i / (double) n);
            const double ph = 2 * 3.141592653589793 * hz * (double) i / rate;
            re += w * x[start + i] * std::cos (ph);
            im += w * x[start + i] * std::sin (ph);
        }
        if (re * re + im * im > best)
        {
            best = re * re + im * im;
            bestHz = hz;
        }
    }
    return bestHz;
}
} // namespace

TEST_CASE ("transpose shifts the pitch by semitones", "[phase4][transpose]")
{
    for (float st : { -12.0f, -5.0f, 0.0f, 7.0f })
    {
        PitchShifter shifter;
        shifter.prepare (48000);
        shifter.setSemitones (st);
        std::vector<float> out (48000);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float l = 0.5f * std::sin (2.0f * 3.14159265f * 220.0f * (float) i / 48000.0f), r = l;
            shifter.process (l, r);
            out[i] = l;
        }
        const double expected = 220.0 * std::pow (2.0, st / 12.0);
        INFO ("semitones " << st);
        CHECK (std::abs (measuredHz (out, 48000) / expected - 1.0) < 0.01);
    }
}

TEST_CASE ("transpose at 0 leaves the signal untouched", "[phase4][transpose]")
{
    PitchShifter shifter;
    shifter.prepare (48000);
    for (int i = 0; i < 1000; ++i)
    {
        const float x = std::sin ((float) i * 0.1f);
        float l = x, r = -x;
        shifter.process (l, r);
        REQUIRE (l == x);
        REQUIRE (r == -x);
    }
}

namespace
{
void sendController (StrataProcessor& p, int cc, int value)
{
    juce::AudioBuffer<float> buffer (2, 64);
    buffer.clear();
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 3);
    p.processBlock (buffer, midi);
}
} // namespace

TEST_CASE ("MIDI learn assigns the next controller", "[phase4][midi]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.prepareToPlay (48000, 64);
    REQUIRE (p.acceptsMidi());
    sendController (p, 21, 127); // nothing assigned: no change
    REQUIRE (std::abs (valueOf (p, Gain) - defs[Gain].def) < 1.0e-3f);

    p.startMidiLearn (Gain);
    sendController (p, 21, 127);
    REQUIRE (p.midiLearnTarget() == -1);
    REQUIRE (p.controllerFor (Gain) == 21);
    REQUIRE (valueOf (p, Gain) == 100.0f);
    sendController (p, 21, 0);
    REQUIRE (valueOf (p, Gain) == 0.0f);

    // Switches follow the controller's upper and lower half.
    p.startMidiLearn (Boost);
    sendController (p, 64, 0);
    REQUIRE (valueOf (p, Boost) == 0.0f);
    sendController (p, 64, 127);
    REQUIRE (valueOf (p, Boost) == 1.0f);

    // One controller per parameter, one parameter per controller.
    p.startMidiLearn (Gain);
    sendController (p, 22, 64);
    REQUIRE (p.controllerFor (Gain) == 22);
    p.startMidiLearn (Bass);
    sendController (p, 22, 64);
    REQUIRE (p.controllerFor (Bass) == 22);
    REQUIRE (p.controllerFor (Gain) == -1);

    p.forgetMidi (Bass);
    REQUIRE (p.controllerFor (Bass) == -1);
    REQUIRE (p.hasMidiAssignments()); // Boost on CC 64 stays
    p.forgetAllMidi();
    REQUIRE_FALSE (p.hasMidiAssignments());
}

TEST_CASE ("MIDI assignments belong to the project, not to presets", "[phase4][midi]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.prepareToPlay (48000, 64);
    p.startMidiLearn (Gain);
    sendController (p, 21, 64);
    juce::MemoryBlock project;
    p.getStateInformation (project);

    StrataProcessor q;
    q.setStateInformation (project.getData(), (int) project.getSize());
    REQUIRE (q.controllerFor (Gain) == 21);

    // A preset saved elsewhere, without assignments, keeps this instance's assignments.
    StrataProcessor other;
    juce::MemoryBlock preset;
    other.getStateInformation (preset);
    REQUIRE (q.loadPreset (preset.getData(), (int) preset.getSize()));
    REQUIRE (q.controllerFor (Gain) == 21);
    REQUIRE (q.canUndo()); // a preset load is an undo step
}

namespace
{
std::vector<int> clickStarts (const std::vector<float>& x)
{
    std::vector<int> starts;
    for (size_t i = 0; i < x.size(); ++i)
        if (x[i] != 0.0f && (i == 0 || x[i - 1] == 0.0f) && (starts.empty() || (int) i - starts.back() > 1000))
            starts.push_back ((int) i);
    return starts;
}
} // namespace

TEST_CASE ("metronome clicks on the beat", "[phase4][metronome]")
{
    Metronome m;
    m.prepare (48000);
    std::vector<float> out (96000, 0.0f);
    for (int pos = 0; pos < 96000; pos += 500) // blocks of 500 samples, 120 bpm free-running
        m.render (out.data() + pos, nullptr, 500, 120, 0.5f, std::nullopt);
    const auto starts = clickStarts (out);
    REQUIRE (starts.size() == 4);
    for (size_t k = 0; k < starts.size(); ++k)
        REQUIRE (std::abs (starts[k] - (int) k * 24000) <= 1);

    // Following the host from beat 3.5 of a 4/4 bar: next downbeat (beat 4) after 12000 samples.
    Metronome h;
    h.prepare (48000);
    std::vector<float> synced (48000, 0.0f);
    Metronome::HostPosition host { 3.5, 0.0, 4 };
    for (int pos = 0; pos < 48000; pos += 480)
    {
        host.ppq = 3.5 + (double) pos / 24000.0;
        h.render (synced.data() + pos, nullptr, 480, 120, 0.5f, host);
    }
    const auto hostStarts = clickStarts (synced);
    REQUIRE (hostStarts.size() == 2);
    REQUIRE (std::abs (hostStarts[0] - 12000) <= 1);
    REQUIRE (std::abs (hostStarts[1] - 36000) <= 1);
}

namespace
{
// A fresh preset folder for one test, used through STRATA_PRESET_DIR.
struct TempPresetFolder
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("strata-presets-" + juce::String (juce::Random::getSystemRandom().nextInt64()));
    TempPresetFolder()
    {
        dir.createDirectory();
        setTestEnv ("STRATA_PRESET_DIR", dir.getFullPathName().toRawUTF8());
    }
    ~TempPresetFolder()
    {
        setTestEnv ("STRATA_PRESET_DIR", "");
        dir.deleteRecursively();
    }
};
} // namespace

TEST_CASE ("preset library lists factory and own presets", "[phase4][presets]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    TempPresetFolder folder;
    StrataProcessor p;
    juce::String error;
    edit (p, Gain, 77.0f);
    REQUIRE (p.presetModified());
    REQUIRE (p.savePresetFile (presetFileFor (userPresetFolder(), "Djent/Tight Eight"), error));
    REQUIRE (p.presetName() == "Tight Eight");
    REQUIRE_FALSE (p.presetModified());
    edit (p, Gain, 20.0f);
    REQUIRE (p.savePresetFile (presetFileFor (userPresetFolder(), "Clean Room"), error));

    const auto list = scanPresets (userPresetFolder());
    REQUIRE (list.size() == (size_t) ProgramCount + 2);
    REQUIRE (list[ProgramCount].category == "Djent");
    REQUIRE (list[ProgramCount + 1].category == "My presets");
    REQUIRE (filterPresets (list, "djent tight").size() == 1);
    REQUIRE (filterPresets (list, "").size() == list.size());
    REQUIRE (currentPreset (list, p) == ProgramCount + 1);

    REQUIRE (loadPresetEntry (p, list[ProgramCount], error));
    REQUIRE (p.presetName() == "Tight Eight");
    REQUIRE (std::abs (valueOf (p, Gain) - 77.0f) < 1.0e-3f);
    REQUIRE (p.canUndo());
    REQUIRE (loadPresetEntry (p, list[2], error));
    REQUIRE (p.presetName() == programName (2));
    REQUIRE (p.presetFile() == juce::File());

    // Names are made legal file names; empty names are refused.
    REQUIRE (presetFileFor (userPresetFolder(), "  ") == juce::File());
    REQUIRE (presetFileFor (userPresetFolder(), "a:b/c?d").getFileName() == "cd.strata");
}

TEST_CASE ("a broken preset file is refused and changes nothing", "[phase4][presets]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    TempPresetFolder folder;
    StrataProcessor p;
    edit (p, Gain, 66.0f);
    const auto file = userPresetFolder().getChildFile ("Broken.strata");
    file.replaceWithText ("not a preset");
    juce::String error;
    REQUIRE_FALSE (p.loadPresetFile (file, error));
    REQUIRE (error.isNotEmpty());
    REQUIRE (std::abs (valueOf (p, Gain) - 66.0f) < 1.0e-3f);
}

TEST_CASE ("an older preset without newer parameters loads them at their defaults", "[phase4][state]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    // A preset from before transpose and the third-octave bands existed.
    StrataProcessor old;
    juce::MemoryBlock data;
    old.getStateInformation (data);
    auto xml = juce::AudioProcessor::getXmlFromBinary (data.getData(), (int) data.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    auto params = tree.getChildWithName (old.parameters().state.getType());
    for (const char* id : { "transpose", "eq31_40", "comp_on" })
    {
        const auto child = params.getChildWithProperty ("id", id);
        REQUIRE (child.isValid());
        params.removeChild (child, nullptr);
    }
    juce::MemoryBlock preset;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), preset);

    // The sound playing before uses other values for all three.
    StrataProcessor p;
    edit (p, Transpose, 7);
    edit (p, FineFirst + 3, 6);
    edit (p, CompOn, 1);
    REQUIRE (p.loadPreset (preset.getData(), (int) preset.getSize()));
    REQUIRE (valueOf (p, Transpose) == defs[Transpose].def);
    REQUIRE (valueOf (p, FineFirst + 3) == 0.0f);
    REQUIRE (valueOf (p, CompOn) == defs[CompOn].def);
}

TEST_CASE ("the guitar input and what a capture contains are kept with the project", "[phase4][state]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.setInputChannel (1);
    juce::String error;
    REQUIRE (p.loadCapture (juce::File (juce::String (STRATA_NAM_EXAMPLES)).getChildFile ("lstm.nam"), error));
    p.setCaptureCab (2);
    REQUIRE (p.captureHasCab());
    juce::MemoryBlock project;
    p.getStateInformation (project);

    StrataProcessor q;
    q.setStateInformation (project.getData(), (int) project.getSize());
    REQUIRE (q.inputChannel() == 1);
    REQUIRE (q.captureCab() == 2);
    REQUIRE (q.captureHasCab());

    // A newly loaded file starts from what it says again.
    REQUIRE (q.loadCapture (juce::File (juce::String (STRATA_NAM_EXAMPLES)).getChildFile ("lstm.nam"), error));
    REQUIRE (q.captureCab() == 0);
    REQUIRE_FALSE (q.captureHasCab());

    // A preset never changes the interface input.
    StrataProcessor other;
    juce::MemoryBlock preset;
    other.getStateInformation (preset);
    REQUIRE (q.loadPreset (preset.getData(), (int) preset.getSize()));
    REQUIRE (q.inputChannel() == 1);
}
