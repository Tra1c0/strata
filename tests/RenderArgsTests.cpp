#include "../tools/strata-render/Args.h"

#include "core/Params.h"

#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace strata;

namespace
{
std::optional<RenderArgs> parse (std::vector<const char*> argv, std::string& error)
{
    argv.insert (argv.begin(), "strata-render");
    return parseArgs ((int) argv.size(), argv.data(), error);
}
} // namespace

TEST_CASE ("valid render arguments are parsed", "[render]")
{
    std::string error;
    auto a = parse ({ "in.wav", "out.wav", "--preset", "3", "--set", "amp_gain=70", "--block", "64", "--ir", "cab.wav",
                     "--capture", "amp.nam" }, error);
    REQUIRE (a.has_value());
    REQUIRE (a->in == "in.wav");
    REQUIRE (a->out == "out.wav");
    REQUIRE (a->preset == 3);
    REQUIRE (a->block == 64);
    REQUIRE (a->ir == "cab.wav");
    REQUIRE (a->capture == "amp.nam");
    REQUIRE (a->sets.size() == 1);
    REQUIRE (a->sets[0].first == Gain);
    REQUIRE (a->sets[0].second == 70.0f);
}

TEST_CASE ("invalid render arguments are rejected with a message", "[render]")
{
    const std::vector<std::vector<const char*>> bad = {
        { "in.wav", "out.wav", "--set", "nope=1" },
        { "in.wav", "out.wav", "--preset", "9" },
        { "in.wav", "out.wav", "--block", "0" },
        { "in.wav" },
        { "in.wav", "out.wav", "--set", "amp_gain" },
        { "in.wav", "out.wav", "--set", "amp_gain=abc" },
        { "in.wav", "out.wav", "--frobnicate" },
        { "in.wav", "out.wav", "--preset" },
    };
    for (const auto& argv : bad)
    {
        std::string error;
        REQUIRE_FALSE (parse (argv, error).has_value());
        REQUIRE_FALSE (error.empty());
    }
}

#include "EngineHarness.h"
#include "TestAudio.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

TEST_CASE ("strata-render renders the demo phrase end to end", "[render]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("strata-render-test");
    dir.createDirectory();
    const auto in = dir.getChildFile ("phrase.wav");
    const auto out = dir.getChildFile ("phrase-out.wav");
    in.deleteFile();
    out.deleteFile();

    auto phrase = loadPhrase();
    phrase.resize (96000);
    {
        juce::AudioBuffer<float> buffer (1, (int) phrase.size());
        buffer.copyFrom (0, 0, phrase.data(), (int) phrase.size());
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream (in.createOutputStream().release());
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()));
    }

    juce::ChildProcess process;
    REQUIRE (process.start (juce::StringArray { STRATA_RENDER_EXE, in.getFullPathName(), out.getFullPathName(), "--preset", "1" }));
    process.waitForProcessToFinish (60000);
    REQUIRE (process.getExitCode() == 0);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (out));
    REQUIRE (reader != nullptr);
    REQUIRE (reader->numChannels == 2);
    REQUIRE (reader->lengthInSamples == 96000);

    juce::ChildProcess failing;
    REQUIRE (failing.start (juce::StringArray { STRATA_RENDER_EXE, in.getFullPathName() }));
    failing.waitForProcessToFinish (60000);
    REQUIRE (failing.getExitCode() == 2);
}
