#include "ui/Header.h"

#include "core/Presets.h"
#include "plugin/PresetLibrary.h"
#include "ui/StrataLookAndFeel.h"
#include "ui/Theme.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace strata
{
namespace
{
juce::File presetFolder() { return userPresetFolder(); }
} // namespace

// ------------------------------------------------------------------------------- PresetBar
PresetBar::PresetBar (StrataProcessor& p) : processor (p)
{
    setTitle ("Program");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
}

bool PresetBar::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        step (key == juce::KeyPress::leftKey ? -1 : 1);
        return true;
    }
    if (key == juce::KeyPress::returnKey && onBrowse)
    {
        onBrowse();
        return true;
    }
    return false;
}

void PresetBar::step (int direction)
{
    const auto list = scanPresets (userPresetFolder());
    const int count = (int) list.size();
    const int current = currentPreset (list, processor);
    const int next = current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count;
    juce::String error;
    if (! loadPresetEntry (processor, list[(size_t) next], error))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
    repaint();
}

PresetBar::Zone PresetBar::zoneAt (juce::Point<int> pos) const
{
    if (pos.x < 42) return Zone::Previous;
    if (pos.x >= getWidth() - 42) return Zone::Next;
    return Zone::Name;
}

void PresetBar::paint (juce::Graphics& g)
{
    StrataLookAndFeel::drawBox (g, getLocalBounds().toFloat(), theme::presetFace,
                                hasKeyboardFocus (false) ? theme::ember : theme::presetEdge);
    StrataLookAndFeel::drawArrow (g, { 21, 21 }, -1, hover == Zone::Previous ? theme::ember : theme::pale);
    const float w = (float) getWidth();
    StrataLookAndFeel::drawArrow (g, { w - 21, 21 }, 1, hover == Zone::Next ? theme::ember : theme::pale);
    g.setColour (theme::line);
    g.drawLine (42, 8, 42, 34, 1.0f);
    g.drawLine (w - 42, 8, w - 42, 34, 1.0f);

    const bool factory = processor.presetFile() == juce::File();
    g.setFont (theme::font (theme::labelSize, true));
    g.setColour (theme::ember);
    g.drawText (factory ? juce::String (processor.getCurrentProgram() + 1).paddedLeft ('0', 2) : juce::String ("--"),
                55, 0, 28, 42, juce::Justification::centredLeft);
    g.setFont (theme::font (theme::presetSize, true));
    g.setColour (hover == Zone::Name ? theme::ember : theme::pale);
    const auto name = processor.presetName() + (processor.presetModified() ? "  *" : "");
    g.drawText (name, 95, 0, getWidth() - 169, 42, juce::Justification::centredLeft, true);
    StrataLookAndFeel::drawChevron (g, { w - 66, 21 }, theme::dim);
}

void PresetBar::mouseMove (const juce::MouseEvent& e)
{
    const auto z = zoneAt (e.getPosition());
    if (z != hover)
    {
        hover = z;
        repaint();
    }
}

void PresetBar::mouseExit (const juce::MouseEvent&)
{
    hover = Zone::None;
    repaint();
}

void PresetBar::mouseUp (const juce::MouseEvent& e)
{
    switch (zoneAt (e.getPosition()))
    {
        case Zone::Previous: step (-1); break;
        case Zone::Next: step (1); break;
        case Zone::Name:
            if (onBrowse)
                onBrowse();
            break;
        case Zone::None: break;
    }
    repaint();
}

// ------------------------------------------------------------------------------ IconButton
IconButton::IconButton (const juce::String& name, Symbol s)
    : juce::Button (name), symbol (s)
{
    setTitle (name);
    setTooltip (name);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto colour = highlighted ? theme::ember : theme::dim;
    g.setColour (isEnabled() ? colour : colour.withMultipliedAlpha (0.35f));
    const float y = (float) getHeight() * 0.5f;
    auto l = [&] (float a, float b, float d, float e) { g.drawLine (a, y + b, d, y + e, 1.55f); };
    if (symbol == Symbol::Undo || symbol == Symbol::Redo)
    {
        // A hook-shaped arrow pointing left (undo) or right (redo).
        const float cx = (float) getWidth() * 0.5f, dir = symbol == Symbol::Undo ? 1.0f : -1.0f;
        juce::Path hook;
        hook.startNewSubPath (cx - dir * 5, y - 6);
        hook.addCentredArc (cx, y + 1, 7, 7, 0, 0, dir * juce::MathConstants<float>::pi);
        hook.lineTo (cx - dir * 5, y + 8);
        g.strokePath (hook, juce::PathStrokeType (1.55f));
        l (cx - dir * 5, -6, cx - dir * 1, -9.5f);
        l (cx - dir * 5, -6, cx - dir * 1, -2.5f);
        return;
    }
    if (symbol == Symbol::Folder)
    {
        l (10, 8, 10, -8); l (10, -8, 17, -8); l (17, -8, 20, -5); l (20, -5, 29, -5);
        l (29, -5, 29, 8); l (10, 8, 29, 8); l (10, -2, 29, -2);
    }
    else
    {
        l (11, 8, 11, -8); l (11, -8, 25, -8); l (25, -8, 29, -4); l (29, -4, 29, 8);
        l (11, 8, 29, 8); l (15, 8, 15, 1); l (15, 1, 25, 1); l (25, 1, 25, 8); l (16, -5, 22, -5);
    }
}

// ---------------------------------------------------------------------------------- Header
Header::Header (StrataProcessor& p, Bindings& bindings)
    : processor (p), presets (p),
      standalone (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
{
    addAndMakeVisible (presets);
    presets.onBrowse = [this] { if (onBrowse) onBrowse(); };
    addAndMakeVisible (load);
    addAndMakeVisible (save);
    load.onClick = [this] { loadPreset(); };
    save.onClick = [this] { savePreset(); };
    for (auto* b : { &undo, &redo })
        addAndMakeVisible (*b);
    undo.onClick = [this] { processor.undo(); refresh(); };
    redo.onClick = [this] { processor.redo(); refresh(); };

    tuner.setClickingTogglesState (true);
    tuner.setTooltip ("Tuner. Play one string at a time.");
    tuner.onClick = [this]
    {
        processor.tuner().enabled.store (tuner.getToggleState());
        if (onTunerChanged)
            onTunerChanged (tuner.getToggleState());
    };
    addAndMakeVisible (tuner);

    click.setClickingTogglesState (true);
    click.setTooltip ("Metronome on/off. Right-click: tempo and volume. In a DAW it follows the song tempo.");
    click.setToggleState (processor.metronomeOn(), juce::dontSendNotification);
    click.onClick = [this] { processor.setMetronome (click.getToggleState()); refresh(); };
    click.addMouseListener (this, false);
    addAndMakeVisible (click);

    if (standalone)
    {
        audio.setTooltip ("Audio and MIDI settings");
        audio.onClick = []
        {
#if JucePlugin_Build_Standalone
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
#endif
        };
        addAndMakeVisible (audio);
    }

    bypass.setClickingTogglesState (true);
    bypass.getProperties().set ("power", true);
    bypass.setTooltip ("Sends the input straight to the output");
    bindings.button (Bypass, bypass);
    addAndMakeVisible (bypass);
}

void Header::resized()
{
    undo.setBounds (222, 20, 34, 36);
    redo.setBounds (258, 20, 34, 36);
    presets.setBounds (301, 17, 360, 42);
    load.setBounds (670, 17, 39, 42);
    save.setBounds (712, 17, 39, 42);
    tuner.setBounds (757, 20, 62, 36);
    click.setBounds (825, 20, 76, 36);
    audio.setBounds (907, 20, 84, 36);
    bypass.setBounds (997, 20, 98, 36);
}

void Header::paint (juce::Graphics& g)
{
    g.fillAll (theme::ink);
    for (int i = 0; i < 3; ++i)
    {
        const float x = 26.0f + (float) i * 10.0f, y = 52.0f - (float) i * 3.0f;
        juce::Path p;
        p.startNewSubPath (x, y);
        p.lineTo (x + 14, 23.0f - (float) i * 3.0f);
        p.lineTo (x + 21, 23.0f - (float) i * 3.0f);
        p.lineTo (x + 7, y);
        p.closeSubPath();
        g.setColour (theme::ember);
        g.fillPath (p);
    }
    g.setColour (theme::pale);
    g.setFont (theme::font (theme::logoSize, true));
    g.drawText ("S T R A T A", 78, 12, 180, 48, juce::Justification::centredLeft);
    if (! standalone)
    {
        g.setFont (theme::font (theme::labelSize, true));
        g.setColour (theme::dim);
        g.drawText ("V S T 3", 907, 20, 84, 36, juce::Justification::centred);
    }
}

void Header::paintOverChildren (juce::Graphics& g)
{
    if (standalone)
    {
        g.setColour (audioRunning() ? theme::live : theme::ember);
        g.fillEllipse (918.0f - 3.2f, 38.0f - 3.2f, 6.4f, 6.4f);
    }
}

bool Header::audioRunning() const
{
#if JucePlugin_Build_Standalone
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        return holder->deviceManager.getCurrentAudioDevice() != nullptr;
#endif
    return false;
}

void Header::refresh()
{
    if (standalone)
    {
        juce::String text = "   AUDIO SET";
#if JucePlugin_Build_Standalone
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            if (auto* device = holder->deviceManager.getCurrentAudioDevice())
                text = device->getTypeName() == "ASIO" ? "   ASIO ON" : "   AUDIO ON";
#endif
        if (audio.getButtonText() != text)
        {
            audio.setButtonText (text);
            repaint();
        }
    }
    const juce::String clickText = click.getToggleState()
        ? juce::String (juce::roundToInt (processor.hostTempo() > 0 ? processor.hostTempo() : processor.metronomeTempo())) + " BPM"
        : juce::String ("CLICK");
    if (click.getButtonText() != clickText)
        click.setButtonText (clickText);
    undo.setEnabled (processor.canUndo());
    redo.setEnabled (processor.canRedo());
    presets.repaint();
}

void Header::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &click && e.mods.isPopupMenu())
        showClickMenu();
}

void Header::showClickMenu()
{
    enum { tempoBase = 1000, levelBase = 2000 };
    const int bpm = juce::roundToInt (processor.metronomeTempo());
    const bool hostTempo = processor.hostTempo() > 0;
    juce::PopupMenu menu;
    menu.addSectionHeader (hostTempo ? "Tempo: from the DAW (" + juce::String (juce::roundToInt (processor.hostTempo())) + " BPM)"
                                     : "Tempo: " + juce::String (bpm) + " BPM");
    for (const auto& [from, to] : { std::pair { 40, 95 }, std::pair { 100, 155 }, std::pair { 160, 240 } })
    {
        juce::PopupMenu range;
        for (int t = from; t <= to; t += 5)
            range.addItem (tempoBase + t, juce::String (t) + " BPM", ! hostTempo, t == bpm);
        menu.addSubMenu (juce::String (from) + " - " + juce::String (to) + " BPM", range, ! hostTempo);
    }
    juce::PopupMenu levels;
    const int level = juce::roundToInt (processor.metronomeLevel());
    for (int db = 0; db >= -30; db -= 6)
        levels.addItem (levelBase - db, juce::String (db) + " dB", true, db == level);
    menu.addSubMenu ("Volume", levels);
    juce::Component::SafePointer<Header> self (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&click),
                        [self] (int result)
                        {
                            if (self == nullptr || result <= 0)
                                return;
                            if (result >= levelBase)
                                self->processor.setMetronomeLevel ((float) -(result - levelBase));
                            else if (result >= tempoBase)
                                self->processor.setMetronomeTempo (result - tempoBase);
                            self->refresh();
                        });
}

void Header::loadPreset()
{
    presetFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Load a Strata preset", presetFolder(), "*.strata");
    juce::Component::SafePointer<Header> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr || fc.getResult() == juce::File())
                                  return;
                              juce::String error;
                              if (! self->processor.loadPresetFile (fc.getResult(), error))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
                              self->repaint();
                          });
}

void Header::savePreset()
{
    presetFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save the sound as a Strata preset", presetFolder(), "*.strata");
    juce::Component::SafePointer<Header> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr || fc.getResult() == juce::File())
                                  return;
                              juce::String error;
                              if (! self->processor.savePresetFile (fc.getResult().withFileExtension ("strata"), error))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
                          });
}
} // namespace strata
