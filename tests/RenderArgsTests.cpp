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

TEST_CASE ("measuring options are parsed", "[render]")
{
    std::string error;
    auto a = parse ({ "in.wav", "out.wav", "--taps", "--input", "2", "--log", "render.json" }, error);
    REQUIRE (a.has_value());
    REQUIRE (a->taps);
    REQUIRE (a->inputChannel == 1);
    REQUIRE (a->log == "render.json");
    auto plain = parse ({ "in.wav", "out.wav" }, error);
    REQUIRE_FALSE (plain->taps);
    REQUIRE (plain->inputChannel == 0);
    REQUIRE (plain->log.empty());
}

TEST_CASE ("invalid render arguments are rejected with a message", "[render]")
{
    const std::vector<std::vector<const char*>> bad = {
        { "in.wav", "out.wav", "--set", "nope=1" },
        { "in.wav", "out.wav", "--preset", "10" },
        { "in.wav", "out.wav", "--block", "0" },
        { "in.wav" },
        { "in.wav", "out.wav", "--set", "amp_gain" },
        { "in.wav", "out.wav", "--set", "amp_gain=abc" },
        { "in.wav", "out.wav", "--frobnicate" },
        { "in.wav", "out.wav", "--preset" },
        { "in.wav", "out.wav", "--input", "3" },
        { "in.wav", "out.wav", "--log" },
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

TEST_CASE ("strata-render writes measuring points and a log that repeat exactly", "[render]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("strata-render-taps");
    dir.deleteRecursively();
    dir.createDirectory();
    const auto in = dir.getChildFile ("phrase.wav");
    auto phrase = loadPhrase();
    phrase.resize (48000);
    {
        juce::AudioBuffer<float> buffer (1, (int) phrase.size());
        buffer.copyFrom (0, 0, phrase.data(), (int) phrase.size());
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream (in.createOutputStream().release());
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()));
    }

    auto render = [&] (const juce::String& name)
    {
        const auto out = dir.getChildFile (name + ".wav");
        juce::ChildProcess process;
        REQUIRE (process.start (juce::StringArray { STRATA_RENDER_EXE, in.getFullPathName(), out.getFullPathName(), "--preset", "1",
                                                    "--block", "100", "--taps", "--log", dir.getChildFile (name + ".json").getFullPathName() }));
        process.waitForProcessToFinish (60000);
        REQUIRE (process.getExitCode() == 0);
        return juce::JSON::parse (dir.getChildFile (name + ".json"));
    };
    const auto first = render ("a"), second = render ("b");

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto read = [&] (const char* file)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (dir.getChildFile (file)));
        REQUIRE (reader != nullptr);
        REQUIRE (reader->numChannels == 2);
        REQUIRE (reader->lengthInSamples == 48000);
        juce::AudioBuffer<float> b (2, 48000);
        reader->read (&b, 0, 48000, 0, true, true);
        return b;
    };
    auto differs = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y)
    {
        for (int i = 0; i < x.getNumSamples(); ++i)
            if (x.getSample (0, i) != y.getSample (0, i)) return true;
        return false;
    };
    const auto di = read ("a-di.wav"), fx2 = read ("a-fx2.wav"), amp = read ("a-amp.wav"), cab = read ("a-cab.wav"), out = read ("a.wav");
    REQUIRE (di.getMagnitude (0, 48000) > 0.0f);
    REQUIRE (differs (di, amp));
    REQUIRE (differs (amp, cab));
    REQUIRE (differs (cab, out));
    (void) fx2;

    REQUIRE (first["input"]["sha256"].toString().length() == 64);
    REQUIRE (first["input"]["sample_rate"] == juce::var (48000.0));
    REQUIRE (first["preset"] == juce::var (1));
    REQUIRE (first["parameters"].getDynamicObject()->getProperties().size() == Count);
    REQUIRE (first["trims"]["input_db"] == second["trims"]["input_db"]);
    // The same input and settings give bit-identical audio at every point.
    REQUIRE (first["output"]["sha256"] == second["output"]["sha256"]);
    for (const char* point : { "di", "fx2", "amp", "cab" })
        REQUIRE (first["taps"][point]["sha256"] == second["taps"][point]["sha256"]);
}
