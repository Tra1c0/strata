#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/Bindings.h"
#include "ui/Controls.h"

namespace strata
{
// Bottom bar: input and output trim with meters, A/B compare (or the tuner read-out),
// demo loop switch in the standalone app.
class Footer final : public juce::Component
{
public:
    Footer (StrataProcessor&, Bindings&);

    void paint (juce::Graphics&) override;

    // Polled by the editor timer: meters, tuner, A/B state.
    void refresh();
    void setTunerVisible (bool);

private:
    void updateCompareButtons();
    void updateGroupVisibility();

    StrataProcessor& processor;
    Bindings& bindings;
    Knob input, output;
    FaceButton a { "A" }, b { "B" }, copy { "COPY A > B" }, demo { "DEMO" };
    juce::ComboBox transpose, inputChannel;
    float meterIn = 0, meterOut = 0, lastInput = 0, lastOutput = 0;
    bool tunerShown = false;
    int learning = -1; // parameter waiting for a MIDI controller
    juce::String note;
    int cents = 0;
};
} // namespace strata
