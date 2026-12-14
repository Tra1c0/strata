#include "plugin/PresetLibrary.h"

#include "core/Presets.h"

namespace strata
{
juce::File userPresetFolder()
{
    const auto custom = juce::SystemStats::getEnvironmentVariable ("STRATA_PRESET_DIR", {});
    if (custom.isNotEmpty() && juce::File::isAbsolutePath (custom))
        return juce::File (custom);
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Strata Presets");
}

std::vector<PresetEntry> scanPresets (const juce::File& folder)
{
    std::vector<PresetEntry> list;
    for (int i = 0; i < ProgramCount; ++i)
        list.push_back ({ programName (i), "Factory", {}, i });

    std::vector<PresetEntry> user;
    if (folder.isDirectory())
        for (const auto& item : juce::RangedDirectoryIterator (folder, true, "*.strata", juce::File::findFiles))
        {
            const auto file = item.getFile();
            auto category = file.getParentDirectory().getRelativePathFrom (folder).replaceCharacter ('\\', '/');
            if (category == ".")
                category = "My presets";
            user.push_back ({ file.getFileNameWithoutExtension(), category, file, -1 });
        }
    std::sort (user.begin(), user.end(), [] (const PresetEntry& a, const PresetEntry& b)
    {
        const int c = a.category.compareNatural (b.category);
        return c != 0 ? c < 0 : a.name.compareNatural (b.name) < 0;
    });
    list.insert (list.end(), user.begin(), user.end());
    return list;
}

std::vector<int> filterPresets (const std::vector<PresetEntry>& list, const juce::String& text)
{
    juce::StringArray words;
    words.addTokens (text.trim(), " ", "\"");
    words.removeEmptyStrings();
    std::vector<int> hits;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto haystack = list[(size_t) i].name + " " + list[(size_t) i].category;
        bool all = true;
        for (const auto& w : words)
            all = all && haystack.containsIgnoreCase (w);
        if (all)
            hits.push_back (i);
    }
    return hits;
}

int currentPreset (const std::vector<PresetEntry>& list, const StrataProcessor& p)
{
    const auto file = p.presetFile();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& e = list[(size_t) i];
        if (file != juce::File() ? e.file == file : (e.factory >= 0 && e.factory == const_cast<StrataProcessor&> (p).getCurrentProgram()))
            return i;
    }
    return -1;
}

bool loadPresetEntry (StrataProcessor& p, const PresetEntry& e, juce::String& error)
{
    if (e.factory >= 0)
    {
        p.setCurrentProgram (e.factory);
        return true;
    }
    return p.loadPresetFile (e.file, error);
}

juce::File presetFileFor (const juce::File& folder, const juce::String& typedName)
{
    juce::StringArray parts;
    parts.addTokens (typedName.replaceCharacter ('\\', '/'), "/", "");
    auto file = folder;
    int used = 0;
    for (int k = 0; k < parts.size(); ++k)
    {
        const auto part = juce::File::createLegalFileName (parts[k].trim()).trimCharactersAtStart (".").trim();
        if (part.isEmpty())
            continue;
        file = file.getChildFile (k == parts.size() - 1 ? part + ".strata" : part);
        ++used;
    }
    return used > 0 && file.hasFileExtension ("strata") ? file : juce::File();
}
} // namespace strata
