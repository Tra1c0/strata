#include "ui/PresetBrowser.h"

#include "core/Presets.h"
#include "ui/Theme.h"

namespace strata
{
namespace
{
constexpr int listX = 33, listY = 92, listW = 827, listH = 330, rowH = 34;
constexpr int buttonX = 880, buttonW = 207;
} // namespace

PresetBrowser::PresetBrowser (StrataProcessor& p) : processor (p)
{
    setWantsKeyboardFocus (false);
    search.setTextToShowWhenEmpty ("Search presets", theme::dim);
    search.setTitle ("Search presets");
    search.setFont (theme::font (theme::selectorSize));
    search.setColour (juce::TextEditor::backgroundColourId, theme::selectorFace);
    search.setColour (juce::TextEditor::outlineColourId, theme::selectorEdge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, theme::ember);
    search.setColour (juce::TextEditor::textColourId, theme::pale);
    search.setIndents (12, 10);
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { if (onClose) onClose(); };
    search.onReturnKey = [this] { if (! shown.empty()) load (std::max (0, list.getSelectedRow())); };
    addAndMakeVisible (search);
    search.setBounds (505, 30, buttonX + buttonW - 505, 40);

    list.setRowHeight (rowH);
    list.setColour (juce::ListBox::backgroundColourId, theme::presetFace);
    list.setColour (juce::ListBox::outlineColourId, theme::presetEdge);
    list.setOutlineThickness (1);
    list.setTitle ("Preset list");
    addAndMakeVisible (list);
    list.setBounds (listX, listY, listW, listH);

    save.setTooltip ("Save the current sound as a preset. Use Folder/Name to put it in a category.");
    remove.setTooltip ("Move the selected preset file to the recycle bin");
    folder.setTooltip ("Open the preset folder (" + userPresetFolder().getFullPathName() + ")");
    close.setTooltip ("Back to the controls (Esc)");
    save.onClick = [this] { saveAs(); };
    remove.onClick = [this] { removeSelected(); };
    folder.onClick = [] { userPresetFolder().createDirectory(); userPresetFolder().startAsProcess(); };
    close.onClick = [this] { if (onClose) onClose(); };
    int y = listY;
    for (auto* b : { &save, &remove, &folder })
    {
        addAndMakeVisible (*b);
        b->setBounds (buttonX, y, buttonW, 40);
        y += 50;
    }
    addAndMakeVisible (close);
    close.setBounds (buttonX, listY + listH - 40, buttonW, 40);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme::panelTop, 0, 0, theme::panelBottom, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (theme::pale);
    g.setFont (theme::font (theme::titleSize, true));
    g.drawText ("Presets", 33, 54 - 24, 400, 48, juce::Justification::centredLeft);
    g.setColour (theme::dim);
    g.setFont (theme::font (theme::noteSize));
    const int user = (int) entries.size() - ProgramCount;
    g.drawText (juce::String (ProgramCount) + " factory   /   " + juce::String (user) + (user == 1 ? " own preset" : " own presets"),
                listX, listY + listH + 6, listW, 24, juce::Justification::centredLeft);
}

void PresetBrowser::refreshList()
{
    entries = scanPresets (userPresetFolder());
    applyFilter();
    repaint();
}

void PresetBrowser::applyFilter()
{
    shown = filterPresets (entries, search.getText());
    list.updateContent();
    const int current = currentPreset (entries, processor);
    const auto it = std::find (shown.begin(), shown.end(), current);
    const juce::ScopedValueSetter<bool> guard (selecting, true);
    if (it != shown.end())
    {
        list.selectRow ((int) (it - shown.begin()));
        list.scrollToEnsureRowIsOnscreen ((int) (it - shown.begin()));
    }
    else
        list.deselectAllRows();
    list.repaint();
    updateButtons();
}

juce::String PresetBrowser::rowName (int row) const
{
    return row >= 0 && row < (int) shown.size() ? entries[(size_t) shown[(size_t) row]].name : juce::String();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) shown.size())
        return;
    const auto& e = entries[(size_t) shown[(size_t) row]];
    if (selected)
    {
        g.setColour (theme::buttonFaceOn);
        g.fillRect (0, 0, width, height);
    }
    g.setColour (theme::line);
    g.drawLine (12, (float) height - 0.5f, (float) width - 12, (float) height - 0.5f, 1.0f);
    g.setColour (selected ? theme::ember : theme::pale);
    g.setFont (theme::font (theme::selectorSize, true));
    const auto number = e.factory >= 0 ? juce::String (e.factory + 1).paddedLeft ('0', 2) : juce::String ("--");
    g.drawText (number, 16, 0, 30, height, juce::Justification::centredLeft);
    g.drawText (e.name, 56, 0, width - 300, height, juce::Justification::centredLeft, true);
    g.setColour (theme::dim);
    g.setFont (theme::font (theme::valueSize));
    g.drawText (e.category, width - 236, 0, 220, height, juce::Justification::centredRight, true);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    load (row);
}

void PresetBrowser::returnKeyPressed (int)
{
    if (onClose)
        onClose();
}

void PresetBrowser::selectedRowsChanged (int row)
{
    updateButtons();
    if (! selecting && row >= 0 && list.hasKeyboardFocus (true))
        load (row); // arrow keys audition presets
}

bool PresetBrowser::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();
        return true;
    }
    return false;
}

void PresetBrowser::load (int row)
{
    if (row < 0 || row >= (int) shown.size())
        return;
    juce::String error;
    if (! loadPresetEntry (processor, entries[(size_t) shown[(size_t) row]], error))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
    const juce::ScopedValueSetter<bool> guard (selecting, true);
    list.selectRow (row);
    updateButtons();
}

void PresetBrowser::updateButtons()
{
    const int row = list.getSelectedRow();
    remove.setEnabled (row >= 0 && row < (int) shown.size() && entries[(size_t) shown[(size_t) row]].factory < 0);
}

void PresetBrowser::saveAs()
{
    auto window = std::make_shared<juce::AlertWindow> ("Save preset", "Name (Folder/Name puts it in a category):",
                                                       juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", processor.presetModified() || processor.presetFile() == juce::File()
                                       ? juce::String() : processor.presetName());
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> self (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([self, window] (int result)
    {
        if (self == nullptr || result != 1)
            return;
        const auto file = presetFileFor (userPresetFolder(), window->getTextEditorContents ("name"));
        if (file == juce::File())
            return;
        auto write = [self, file]
        {
            if (self == nullptr)
                return;
            juce::String error;
            if (! self->processor.savePresetFile (file, error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
            self->refreshList();
        };
        if (! file.existsAsFile())
            write();
        else
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Save preset",
                                                file.getFileNameWithoutExtension() + " exists. Replace it?", "Replace", "Cancel",
                                                self.getComponent(),
                                                juce::ModalCallbackFunction::create ([write] (int ok) { if (ok) write(); }));
    }), false);
}

void PresetBrowser::removeSelected()
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= (int) shown.size() || entries[(size_t) shown[(size_t) row]].factory >= 0)
        return;
    const auto file = entries[(size_t) shown[(size_t) row]].file;
    juce::Component::SafePointer<PresetBrowser> self (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset",
                                        "Move " + file.getFileNameWithoutExtension() + " to the recycle bin?", "Delete", "Cancel", this,
                                        juce::ModalCallbackFunction::create ([self, file] (int ok)
                                        {
                                            if (self == nullptr || ! ok)
                                                return;
                                            if (! file.moveToTrash())
                                                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata",
                                                                                        "Cannot delete " + file.getFullPathName());
                                            self->refreshList();
                                        }));
}
} // namespace strata
