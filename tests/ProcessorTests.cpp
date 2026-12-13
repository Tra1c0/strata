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
    REQUIRE (b.impulse().length == 2);
    REQUIRE (b.impulse().data == a.impulse().data);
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
    REQUIRE (p.impulse().length == 2);
    REQUIRE_FALSE (p.loadImpulse (juce::File ("C:/does/not/exist.wav"), error));
}
