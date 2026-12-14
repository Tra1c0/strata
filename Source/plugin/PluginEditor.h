#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/Bindings.h"
#include "ui/Footer.h"
#include "ui/Header.h"
#include "ui/Pages.h"
#include "ui/PresetBrowser.h"
#include "ui/SectionTabs.h"
#include "ui/StrataLookAndFeel.h"

class StrataEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StrataEditor (StrataProcessor&);
    ~StrataEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override; // Ctrl+Z undo, Ctrl+Y / Ctrl+Shift+Z redo
    // Right-click on any control of a parameter: MIDI learn menu (events from all children).
    void mouseDown (const juce::MouseEvent&) override;
    void showMidiMenu (int param, juce::Component* target);

    void showSection (strata::Section);
    // Preset explorer over the page area (the preset name opens it).
    void showPresetBrowser (bool shown);
    bool presetBrowserShown() const { return browser->isVisible(); }
    strata::PresetBrowser& presetBrowser() { return *browser; }
    strata::Section currentSection() const;

    // Switches a section on or off as one host gesture (right-click on its tab).
    void toggleSection (strata::Section);

    int attachedParameterCount() const { return bindings.count(); }

    // Updates everything that follows parameter values, meters and the tuner (runs at 30 Hz).
    void refreshFromState();

private:
    void timerCallback() override;
    int switchState() const;

    StrataProcessor& processor;
    strata::StrataLookAndFeel lookAndFeel;
    strata::Bindings bindings;
    juce::Component content;
    std::unique_ptr<strata::Header> header;
    std::unique_ptr<strata::SectionTabs> tabs;
    std::array<std::unique_ptr<strata::Page>, 6> pages;
    std::unique_ptr<strata::Footer> footer;
    std::unique_ptr<strata::PresetBrowser> browser;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    int lastSwitches = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrataEditor)
};
