#pragma once

#include "core/Params.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <map>

namespace strata
{
// Owns every control-to-parameter attachment of the editor, so they can be counted
// and released before the controls they point at.
class Bindings
{
public:
    explicit Bindings (juce::AudioProcessorValueTreeState& s) : state (s) {}

    void slider (int param, juce::Slider& control)
    {
        const auto& d = defs[(size_t) param];
        sliders.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, d.id, control));
        control.setDoubleClickReturnValue (true, d.def);
        owners[&control] = param;
    }

    void button (int param, juce::Button& control)
    {
        buttons.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, defs[(size_t) param].id, control));
        owners[&control] = param;
    }

    void combo (int param, juce::ComboBox& control)
    {
        combos.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, defs[(size_t) param].id, control));
        owners[&control] = param;
    }

    int count() const { return (int) (sliders.size() + buttons.size() + combos.size()); }

    // The parameter of a bound control, or of the bound control that contains `c`; -1 if none.
    int paramOf (const juce::Component* c) const
    {
        for (; c != nullptr; c = c->getParentComponent())
            if (auto it = owners.find (c); it != owners.end())
                return it->second;
        return -1;
    }

    void clear()
    {
        owners.clear();
        sliders.clear();
        buttons.clear();
        combos.clear();
    }

    juce::AudioProcessorValueTreeState& parameters() { return state; }

    float value (int param) const { return state.getRawParameterValue (defs[(size_t) param].id)->load(); }

private:
    juce::AudioProcessorValueTreeState& state;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> combos;
    std::map<const juce::Component*, int> owners;
};
} // namespace strata
