#include "plugin/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>

TEST_CASE ("bypassed processor passes audio through", "[smoke]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor processor;
    processor.getBypassParameter()->setValueNotifyingHost (1.0f);
    processor.prepareToPlay (48000.0, 128);

    juce::AudioBuffer<float> buffer (2, 128);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 128; ++i)
            buffer.setSample (ch, i, 0.25f * std::sin (0.05f * (float) i + (float) ch));

    juce::AudioBuffer<float> original (buffer);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 128; ++i)
            REQUIRE (buffer.getSample (ch, i) == original.getSample (ch, i));
}
