#include "plugin/PluginEditor.h"

#include "ui/Theme.h"

using namespace strata;

StrataEditor::StrataEditor (StrataProcessor& p)
    : AudioProcessorEditor (p), processor (p), bindings (p.parameters())
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.setBounds (0, 0, theme::width, theme::height);

    header = std::make_unique<Header> (processor, bindings);
    header->setBounds (0, 0, theme::width, theme::headerHeight);
    header->onTunerChanged = [this] (bool on) { footer->setTunerVisible (on); };
    content.addAndMakeVisible (*header);

    tabs = std::make_unique<SectionTabs> (bindings);
    tabs->setBounds (0, theme::tabsTop, theme::width, theme::tabsHeight);
    tabs->onSelect = [this] (int i) { showSection ((Section) (i + 1)); };
    tabs->onToggle = [this] (int i) { toggleSection ((Section) (i + 1)); };
    content.addAndMakeVisible (*tabs);

    for (int i = 0; i < 6; ++i)
    {
        pages[(size_t) i] = std::make_unique<Page> (i, processor, bindings);
        pages[(size_t) i]->setTopLeftPosition (0, theme::stageTop);
        content.addChildComponent (*pages[(size_t) i]);
    }

    browser = std::make_unique<PresetBrowser> (processor);
    browser->setBounds (0, theme::stageTop, theme::width, theme::footerTop - theme::stageTop);
    browser->onClose = [this] { showPresetBrowser (false); };
    content.addChildComponent (*browser);
    header->onBrowse = [this] { showPresetBrowser (! browser->isVisible()); };

    footer = std::make_unique<Footer> (processor, bindings);
    footer->setBounds (0, theme::footerTop, theme::width, theme::height - theme::footerTop);
    content.addAndMakeVisible (*footer);

    tooltips = std::make_unique<juce::TooltipWindow> (this, 700);
    content.addMouseListener (this, true);
    showSection (Section::FX1);

    // Read the remembered scale first: setting the limits resizes the still empty editor
    // to the minimum, and resized() would overwrite the remembered value.
    const float scale = juce::jlimit (0.75f, 2.0f, processor.editorScale);
    setResizable (true, true);
    setResizeLimits (840, 515, 2240, 1372);
    getConstrainer()->setFixedAspectRatio ((double) theme::width / (double) theme::height);
    setSize (juce::roundToInt ((float) theme::width * scale), juce::roundToInt ((float) theme::height * scale));
    startTimerHz (30);
}

StrataEditor::~StrataEditor()
{
    stopTimer();
    content.removeMouseListener (this);
    processor.tuner().enabled.store (false);
    bindings.clear();
    setLookAndFeel (nullptr);
}

void StrataEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::ink);
}

void StrataEditor::resized()
{
    const float scale = (float) getWidth() / (float) theme::width;
    content.setTransform (juce::AffineTransform::scale (scale));
    processor.editorScale = scale;
}

bool StrataEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (! mods.isCommandDown())
        return false;
    const int code = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    if (code == 'Z' && ! mods.isShiftDown())
        processor.undo();
    else if (code == 'Y' || (code == 'Z' && mods.isShiftDown()))
        processor.redo();
    else
        return false;
    refreshFromState();
    return true;
}

void StrataEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    if (const int param = bindings.paramOf (e.eventComponent); param >= 0)
        showMidiMenu (param, e.eventComponent);
}

void StrataEditor::showMidiMenu (int param, juce::Component* target)
{
    enum { learn = 1, forget, forgetAll };
    const bool learning = processor.midiLearnTarget() == param;
    const int cc = processor.controllerFor (param);
    juce::PopupMenu menu;
    menu.addSectionHeader (defs[(size_t) param].name);
    menu.addItem (learn, learning ? "Cancel MIDI learn" : "MIDI learn");
    menu.addItem (forget, cc >= 0 ? "Forget MIDI CC " + juce::String (cc) : juce::String ("No MIDI controller"), cc >= 0);
    menu.addSeparator();
    menu.addItem (forgetAll, "Forget all MIDI assignments", processor.hasMidiAssignments());
    juce::Component::SafePointer<StrataEditor> self (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [self, param, learning] (int result)
                        {
                            if (self == nullptr)
                                return;
                            auto& p = self->processor;
                            if (result == learn)
                            {
                                if (learning)
                                    p.cancelMidiLearn();
                                else
                                    p.startMidiLearn (param);
                            }
                            else if (result == forget)
                                p.forgetMidi (param);
                            else if (result == forgetAll)
                                p.forgetAllMidi();
                            self->refreshFromState();
                        });
}

void StrataEditor::showPresetBrowser (bool shown)
{
    if (shown)
    {
        browser->refreshList();
        browser->toFront (false);
    }
    browser->setVisible (shown);
}

void StrataEditor::showSection (Section s)
{
    showPresetBrowser (false);
    const int index = juce::jlimit (0, 5, (int) s - 1);
    for (int i = 0; i < 6; ++i)
        pages[(size_t) i]->setVisible (i == index);
    tabs->setActive (index);
}

Section StrataEditor::currentSection() const
{
    return (Section) (tabs->active() + 1);
}

void StrataEditor::toggleSection (Section s)
{
    const int param = sectionSwitch (s);
    if (param < 0)
        return;
    if (auto* p = processor.parameters().getParameter (defs[(size_t) param].id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
    tabs->repaint();
}

int StrataEditor::switchState() const
{
    int mask = 0;
    for (int param : { (int) Enhance, (int) Pedals, (int) Head, (int) Speaker, (int) Equalizer, (int) Post, (int) Solo })
        mask = (mask << 1) | (bindings.value (param) > 0.5f ? 1 : 0);
    return mask;
}

void StrataEditor::timerCallback()
{
    refreshFromState();
}

void StrataEditor::refreshFromState()
{
    const int switches = switchState();
    if (switches != lastSwitches)
    {
        lastSwitches = switches;
        tabs->repaint();
    }
    header->refresh();
    pages[(size_t) tabs->active()]->refresh();
    footer->refresh();
}
