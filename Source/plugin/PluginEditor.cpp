#include "plugin/PluginEditor.h"

StrataEditor::StrataEditor (StrataProcessor& p)
    : AudioProcessorEditor (p)
{
    setSize (1120, 686);
}

void StrataEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff101215));
}
