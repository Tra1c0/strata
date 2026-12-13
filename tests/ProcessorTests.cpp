#include "EngineHarness.h"
#include "TestAudio.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace strata;

namespace
{
juce::File writeTempFile (const juce::String& name, const void* data, size_t size)
{
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    file.replaceWithData (data, size);
    return file;
}

const std::vector<uint8_t> twoSampleWav = { 'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
    1,0,1,0,128,187,0,0,0,119,1,0,2,0,16,0,'d','a','t','a',4,0,0,0,255,127,0,0 };

float valueOf (StrataProcessor& p, int param)
{
    return p.parameters().getRawParameterValue (defs[(size_t) param].id)->load();
}
} // namespace

TEST_CASE ("processor exposes the 55 chain parameters", "[processor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    REQUIRE (p.getParameters().size() == Count);
    for (int i = 0; i < Count; ++i)
    {
        auto* param = p.parameters().getParameter (defs[(size_t) i].id);
        REQUIRE (param != nullptr);
        // Host parameters store normalised values, so defaults come back within float rounding.
        REQUIRE (valueOf (p, i) == Catch::Approx (defs[(size_t) i].def).margin (1.0e-4));
    }
    REQUIRE (p.getBypassParameter() == p.parameters().getParameter ("bypass"));
}

TEST_CASE ("state round-trips parameters, program and impulse", "[processor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor a;
    a.setCurrentProgram (4);
    a.parameters().getParameter ("amp_gain")->setValueNotifyingHost (0.25f);
    juce::String error;
    REQUIRE (a.loadImpulse (writeTempFile ("strata-test-ir.wav", twoSampleWav.data(), twoSampleWav.size()), error));

    juce::MemoryBlock state;
    a.getStateInformation (state);

    StrataProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    for (int i = 0; i < Count; ++i)
        REQUIRE (valueOf (b, i) == valueOf (a, i));
    REQUIRE (b.getCurrentProgram() == 4);
    REQUIRE (b.impulseName() == "strata-test-ir.wav");
    REQUIRE (b.hasImpulse (0));
    REQUIRE_FALSE (b.hasImpulse (1));
}

TEST_CASE ("both impulse slots survive save and load", "[processor][cab]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor a;
    a.prepareToPlay (48000, 128);
    std::vector<float> longIr (66150); // 1.5 s at 44.1 kHz: only the first second is kept
    for (size_t i = 0; i < longIr.size(); ++i)
        longIr[i] = std::exp (-0.0005f * (float) i) * ((i * 7919) % 13 < 6 ? 0.3f : -0.3f);
    juce::String error;
    REQUIRE (a.loadImpulseSamples (1, longIr, 44100, "room.wav", error));
    REQUIRE (a.loadImpulse (writeTempFile ("strata-a.wav", twoSampleWav.data(), twoSampleWav.size()), error));
    REQUIRE (valueOf (a, CabBOn) == 1.0f);
    REQUIRE (valueOf (a, CabBModel) == 3.0f);
    REQUIRE (valueOf (a, Cabinet) == 3.0f);

    juce::MemoryBlock state;
    a.getStateInformation (state);
    StrataProcessor b;
    b.prepareToPlay (96000, 128);
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (b.impulseName (0) == "strata-a.wav");
    REQUIRE (b.impulseName (1) == "room.wav");

    REQUIRE (b.engineRate() == 96000);
    a.unloadImpulse (1);
    REQUIRE_FALSE (a.hasImpulse (1));
    REQUIRE (a.impulseName (1).isEmpty());
}

TEST_CASE ("broken state data changes nothing", "[processor][review]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor a;
    a.setCurrentProgram (2);
    juce::MemoryBlock good;
    a.getStateInformation (good);

    StrataProcessor b;
    b.setCurrentProgram (5);
    const auto before = [&] { Values v {}; for (int i = 0; i < Count; ++i) v[(size_t) i] = valueOf (b, i); return v; }();

    juce::Random random (17);
    juce::MemoryBlock noise (4096);
    for (size_t i = 0; i < noise.getSize(); ++i)
        noise[i] = (char) random.nextInt (256);
    b.setStateInformation (noise.getData(), (int) noise.getSize());
    b.setStateInformation (good.getData(), (int) good.getSize() / 2);
    b.setStateInformation (nullptr, 0);

    for (int i = 0; i < Count; ++i)
        REQUIRE (valueOf (b, i) == before[(size_t) i]);
    REQUIRE (b.getCurrentProgram() == 5);
}

TEST_CASE ("program change renders like the engine with that preset", "[processor][review]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto input = responseInput();
    input.resize (128 * 40);
    const auto expected = renderStereo (preset (1), input);

    StrataProcessor p;
    p.setCurrentProgram (1);
    p.prepareToPlay (48000.0, 128);
    const int n = (int) input.size();
    std::vector<float> outL ((size_t) n), outR ((size_t) n);
    juce::MidiBuffer midi;
    for (int j = 0; j < n; j += 128)
    {
        juce::AudioBuffer<float> buffer (2, 128);
        buffer.copyFrom (0, 0, input.data() + j, 128);
        buffer.copyFrom (1, 0, input.data() + j, 128);
        p.processBlock (buffer, midi);
        std::copy (buffer.getReadPointer (0), buffer.getReadPointer (0) + 128, outL.begin() + j);
        std::copy (buffer.getReadPointer (1), buffer.getReadPointer (1) + 128, outR.begin() + j);
    }
    std::vector<float> got (outL);
    got.insert (got.end(), outR.begin(), outR.end());
    REQUIRE (maxAbsDelta (got, expected) < 1.0e-6f);
}

TEST_CASE ("mono and stereo layouts are supported, surround is not", "[processor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    using Set = juce::AudioChannelSet;
    auto layout = [] (Set in, Set out) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); return l; };
    REQUIRE (p.checkBusesLayoutSupported (layout (Set::mono(), Set::stereo())));
    REQUIRE (p.checkBusesLayoutSupported (layout (Set::stereo(), Set::stereo())));
    REQUIRE (p.checkBusesLayoutSupported (layout (Set::mono(), Set::mono())));
    REQUIRE_FALSE (p.checkBusesLayoutSupported (layout (Set::create5point1(), Set::stereo())));
}

TEST_CASE ("a broken impulse file is rejected and the old one stays", "[processor][review]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    juce::String error;
    REQUIRE (p.loadImpulse (writeTempFile ("strata-good.wav", twoSampleWav.data(), twoSampleWav.size()), error));
    const char junk[] = "this is not a wave file at all, just text that is long enough";
    REQUIRE_FALSE (p.loadImpulse (writeTempFile ("strata-bad.wav", junk, sizeof junk), error));
    REQUIRE (error.isNotEmpty());
    REQUIRE (p.impulseName() == "strata-good.wav");
    REQUIRE (p.hasImpulse (0));
    REQUIRE_FALSE (p.loadImpulse (juce::File ("C:/does/not/exist.wav"), error));
}

// ------------------------------------------------------------------------------- captures
namespace
{
juce::File namExample (const char* name)
{
    return juce::File (juce::String (STRATA_NAM_EXAMPLES)).getChildFile (name);
}

// Renders `input` (mono) through the processor in 128-sample blocks; returns the left channel.
std::vector<float> renderProcessor (StrataProcessor& p, const std::vector<float>& input)
{
    std::vector<float> out (input.size());
    juce::MidiBuffer midi;
    for (size_t j = 0; j + 128 <= input.size(); j += 128)
    {
        juce::AudioBuffer<float> buffer (2, 128);
        buffer.copyFrom (0, 0, input.data() + j, 128);
        buffer.copyFrom (1, 0, input.data() + j, 128);
        p.processBlock (buffer, midi);
        std::copy (buffer.getReadPointer (0), buffer.getReadPointer (0) + 128, out.begin() + (long) j);
    }
    return out;
}
} // namespace

TEST_CASE ("processor loads a capture and switches to it", "[processor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.prepareToPlay (48000.0, 128);
    juce::String error;
    REQUIRE (p.loadCapture (namExample ("lstm.nam"), error));
    REQUIRE (p.hasCapture());
    REQUIRE (p.captureName() == "Test LSTM");
    REQUIRE ((int) valueOf (p, Model) == amp::CaptureModel);
    REQUIRE (p.getLatencySamples() == 0);
}

TEST_CASE ("processor reports resampling latency", "[processor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.prepareToPlay (44100.0, 128);
    juce::String error;
    REQUIRE (p.loadCapture (namExample ("lstm.nam"), error));
    REQUIRE (p.getLatencySamples() > 0);
    p.prepareToPlay (48000.0, 128);
    REQUIRE (p.getLatencySamples() == 0);
    p.unloadCapture();
    REQUIRE (p.getLatencySamples() == 0);
}

TEST_CASE ("processor rejects a broken capture and keeps the old one", "[processor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    juce::String error;
    REQUIRE (p.loadCapture (namExample ("wavenet.nam"), error));
    const auto name = p.captureName();
    REQUIRE_FALSE (p.loadCaptureText ("{\"architecture\":\"LSTM\"}", "bad.nam", error));
    REQUIRE (error.isNotEmpty());
    REQUIRE_FALSE (p.loadCapture (juce::File ("C:/does/not/exist.nam"), error));
    REQUIRE (p.captureName() == name);
}

TEST_CASE ("capture survives save and load", "[processor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto copy = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("strata-capture.nam");
    REQUIRE (namExample ("wavenet.nam").copyFileTo (copy));

    StrataProcessor a;
    a.prepareToPlay (48000.0, 128);
    juce::String error;
    REQUIRE (a.loadCapture (copy, error));
    a.setCalibration (true, 10.0);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    REQUIRE (copy.deleteFile());

    StrataProcessor b;
    b.prepareToPlay (48000.0, 128);
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (b.hasCapture());
    REQUIRE (b.captureName() == a.captureName());
    REQUIRE (b.calibrationEnabled());
    REQUIRE (b.interfaceLevelDbu() == 10.0);

    auto input = responseInput();
    input.resize (128 * 60);
    const auto x = renderProcessor (a, input), y = renderProcessor (b, input);
    REQUIRE (maxAbsDelta (x, y) < 1.0e-6f);
}

TEST_CASE ("version 1 state still loads", "[processor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor a;
    a.setCurrentProgram (3);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    xml->setAttribute ("version", 1);
    xml->deleteAllChildElementsWithTagName ("Capture");
    juce::MemoryBlock v1;
    juce::AudioProcessor::copyXmlToBinary (*xml, v1);

    StrataProcessor b;
    juce::String error;
    REQUIRE (b.loadCapture (namExample ("wavenet.nam"), error));
    b.setStateInformation (v1.getData(), (int) v1.getSize());
    REQUIRE (b.getCurrentProgram() == 3);
    REQUIRE_FALSE (b.hasCapture());
}

TEST_CASE ("captures play at rates the engine clamps", "[processor][capture][review]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    p.prepareToPlay (22050.0, 128);
    juce::String error;
    REQUIRE (p.loadCapture (namExample ("wavenet.nam"), error));
    auto input = responseInput();
    input.resize (128 * 40);
    const auto out = renderProcessor (p, input);
    // A dry pass-through would equal the legacy-free chain without the amp; the capture changes it.
    p.unloadCapture();
    const auto dry = renderProcessor (p, input);
    REQUIRE (maxAbsDelta (out, dry) > 1.0e-3f);
}
