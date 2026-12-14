#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/Bindings.h"
#include "ui/Controls.h"

namespace strata
{
// Program selector: previous / next arrows, number, name with change marker, list.
class PresetBar final : public juce::Component
{
public:
    explicit PresetBar (StrataProcessor&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    std::function<void()> onBrowse; // the name opens the preset explorer

private:
    void step (int direction); // previous / next entry of the preset list
    enum class Zone { None, Previous, Name, Next };
    Zone zoneAt (juce::Point<int>) const;

    StrataProcessor& processor;
    Zone hover = Zone::None;
};

// Folder (load), disk (save) or curved-arrow (undo, redo) symbol button.
class IconButton final : public juce::Button
{
public:
    enum class Symbol { Folder, Disk, Undo, Redo };
    IconButton (const juce::String& name, Symbol);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Symbol symbol;
};

// Top bar: logo, programs, load/save, tuner, audio settings (standalone), bypass.
class Header final : public juce::Component
{
public:
    Header (StrataProcessor&, Bindings&);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // Polled by the editor timer.
    void refresh();

    std::function<void (bool)> onTunerChanged;
    std::function<void()> onBrowse;

    void mouseDown (const juce::MouseEvent&) override; // right-click on CLICK

private:
    void showClickMenu();
    void loadPreset();
    void savePreset();
    bool audioRunning() const;

    StrataProcessor& processor;
    PresetBar presets;
    IconButton load { "Load preset", IconButton::Symbol::Folder }, save { "Save preset", IconButton::Symbol::Disk },
               undo { "Undo (Ctrl+Z)", IconButton::Symbol::Undo }, redo { "Redo (Ctrl+Y)", IconButton::Symbol::Redo };
    FaceButton tuner { "TUNER" }, click { "CLICK" }, audio { "   AUDIO SET" }, bypass { "BYPASS" };
    std::unique_ptr<juce::FileChooser> chooser;
    bool standalone = false;
};
} // namespace strata
