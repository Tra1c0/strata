#pragma once

#include "plugin/PresetLibrary.h"
#include "ui/Controls.h"

namespace strata
{
// Preset explorer over the page area: search, factory programs and the user's preset files
// (folders are categories). A click loads a preset at once, so presets can be compared quickly.
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (StrataProcessor&);

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // Rescans the folder and selects the current sound. Call when the browser is shown.
    void refreshList();
    int visibleRows() const { return (int) shown.size(); }
    juce::String rowName (int row) const;

    std::function<void()> onClose;

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int) override;
    void selectedRowsChanged (int row) override;

    void applyFilter();
    void load (int row);
    void saveAs();
    void removeSelected();
    void updateButtons();

    StrataProcessor& processor;
    std::vector<PresetEntry> entries;
    std::vector<int> shown;
    juce::TextEditor search;
    juce::ListBox list { "Presets", this };
    FaceButton save { "SAVE AS" }, remove { "DELETE" }, folder { "OPEN FOLDER" }, close { "CLOSE" };
    bool selecting = false; // selection changes made by code do not load
};
} // namespace strata
