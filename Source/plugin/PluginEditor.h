#pragma once

#include "plugin/PluginProcessor.h"

class StrataEditor final : public juce::AudioProcessorEditor
{
public:
    explicit StrataEditor (StrataProcessor&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrataEditor)
};
