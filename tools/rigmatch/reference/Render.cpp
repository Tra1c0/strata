// Development helper for the R1 bank. Reads and writes mono, 48 kHz, little-endian float32.
// Use the actual processor for long dual IRs, preset migration and capture routing.
#include "plugin/PluginProcessor.h"
#include <cmath>
#include <fstream>
#include <iostream>

int main (int argc, char** argv)
{
    if (argc != 4)
    {
        std::cerr << "usage: strata-reference preset.strata input.f32 output.f32\n";
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000, 128);
    processor.prepareToPlay (48000, 128);
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    juce::String error;
    if (! processor.loadPresetFile (file, error))
    {
        std::cerr << error << "\n";
        return 3;
    }
    auto value = [&] (const char* id) { return processor.parameters().getRawParameterValue (id)->load(); };
    if ((value ("amp_model") == 3) != processor.hasCapture()
        || (value ("cab_model") == 3) != processor.hasImpulse (0)
        || (value ("cab_b_model") == 3) != processor.hasImpulse (1)
        || (processor.hasCapture() && processor.captureHasCab() && value ("cab_on") > .5f))
    {
        std::cerr << "R1 preset routing mismatch\n";
        return 4;
    }

    std::ifstream in (argv[2], std::ios::binary);
    if (! in || in.peek() == std::char_traits<char>::eof() || std::ifstream (argv[3]).good())
    {
        std::cerr << "Missing input or output already exists\n";
        return 5;
    }
    std::ofstream out (argv[3], std::ios::binary);
    if (! out) return 6;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio (2, 128);
    for (int k = 0; k < 200; ++k)
    {
        audio.clear();
        processor.processBlock (audio, midi);
    }
    for (;;)
    {
        audio.clear();
        in.read (reinterpret_cast<char*> (audio.getWritePointer (0)), 128 * sizeof (float));
        if (in.bad() || in.gcount() % 4 != 0) return 7;
        const int n = (int) (in.gcount() / 4);
        if (! n) break;
        audio.setSize (2, n, true, false, true);
        processor.processBlock (audio, midi);
        for (int i = 0; i < n; ++i)
        {
            const float l = audio.getSample (0, i), r = audio.getSample (1, i);
            if (! std::isfinite (l) || ! std::isfinite (r) || std::abs (l - r) > 1.e-6f)
                return 8;
        }
        out.write (reinterpret_cast<const char*> (audio.getReadPointer (0)), n * 4);
        if (n != 128) break;
    }
    return out.flush().good() ? 0 : 9;
}
