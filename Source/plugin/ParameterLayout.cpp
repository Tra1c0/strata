#include "plugin/ParameterLayout.h"

#include "core/Params.h"

namespace strata
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < Count; ++i)
    {
        const auto& d = defs[(size_t) i];
        const juce::ParameterID id { d.id, 1 };
        if (d.steps == 1)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
        }
        else if (d.steps > 1)
        {
            juce::StringArray options;
            for (int k = 0; k <= d.steps; ++k)
                options.add (option (i, k));
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, options, (int) d.def));
        }
        else
        {
            auto attributes = juce::AudioParameterFloatAttributes()
                                  .withLabel (d.unit)
                                  .withStringFromValueFunction ([i] (float value, int) { return juce::String (format (i, value)); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, juce::NormalisableRange<float> (d.min, d.max),
                                                                     d.def, attributes));
        }
    }
    return layout;
}
} // namespace strata
