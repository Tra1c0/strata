#pragma once
// Factory programs and the user's preset files (Documents\Strata Presets, subfolders = categories)
// as one list for the preset explorer and the arrows next to the preset name.
#include "plugin/PluginProcessor.h"

namespace strata
{
struct PresetEntry
{
    juce::String name, category;
    juce::File file;  // user presets
    int factory = -1; // factory programs
};

// Documents\Strata Presets, or the folder in STRATA_PRESET_DIR (tests, portable setups).
juce::File userPresetFolder();

// Factory programs first, then the user's .strata files sorted by category and name.
std::vector<PresetEntry> scanPresets (const juce::File& folder);

// Indices of the entries whose name or category contains every word of `text` (case ignored).
std::vector<int> filterPresets (const std::vector<PresetEntry>&, const juce::String& text);

// Index of the sound the processor plays now, or -1.
int currentPreset (const std::vector<PresetEntry>&, const StrataProcessor&);

bool loadPresetEntry (StrataProcessor&, const PresetEntry&, juce::String& error);

// "Djent/Tight 8" -> <folder>/Djent/Tight 8.strata with legal file names; invalid if nothing is left.
juce::File presetFileFor (const juce::File& folder, const juce::String& typedName);
} // namespace strata
