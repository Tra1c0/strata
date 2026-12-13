#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace strata
{
// Host parameters built from the core parameter table (core/Params.h), version hint 1.
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace strata
