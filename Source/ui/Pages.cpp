#include "ui/Pages.h"

#include "ui/StrataLookAndFeel.h"
#include "ui/Theme.h"
#include "ui/Tooltips.h"

#include "cab/CabSlot.h"
#include "fx1/Profile.h"

#include <BinaryData.h>

namespace strata
{
namespace
{
// Page geometry on the base canvas, relative to the page's top (y 145).
constexpr int stageWidth = theme::stageWidth;
constexpr int pageHeight = theme::footerTop - theme::stageTop;
constexpr int rowY = 413;       // centre of the bottom control row (558 on the canvas)
constexpr int dividerY = 369;   // line above the bottom row

constexpr const char* titles[] = { "DI Enhancer", "Drive & Gate", "Amplifier", "Cabinet", "Graphic EQ", "Post FX" };
constexpr const char* categories[] = { "YOUR PICKUP", "DRIVE PEDAL", "AMP MODEL", "SPEAKER MODEL", "", "" };
constexpr int selectors[] = { Source, PedalType, Model, Cabinet, -1, -1 };

// FX1 stacks two selectors under a smaller picture; the other pages show one large picture.
const juce::Rectangle<float> fullArt { 13, 76, 435, 276 };
const juce::Rectangle<float> fx1Art { 88, 64, 287, 182 };
constexpr int fx1SourceY = 274, fx1TargetY = 362;
constexpr const char* targetCategory = "TARGET PICKUP";

juce::Image artFor (int index)
{
    switch (index)
    {
        case 0: return juce::ImageCache::getFromMemory (BinaryData::pickup_png, BinaryData::pickup_pngSize);
        case 1: return juce::ImageCache::getFromMemory (BinaryData::drive_png, BinaryData::drive_pngSize);
        case 2: return juce::ImageCache::getFromMemory (BinaryData::amp_png, BinaryData::amp_pngSize);
        case 3: return juce::ImageCache::getFromMemory (BinaryData::speaker_png, BinaryData::speaker_pngSize);
        case 5: return juce::ImageCache::getFromMemory (BinaryData::post_png, BinaryData::post_pngSize);
        default: return {};
    }
}

void setParam (Bindings& b, int param, float value)
{
    if (auto* p = b.parameters().getParameter (defs[(size_t) param].id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}
} // namespace

// -------------------------------------------------------------------------- StageBackdrop
StageBackdrop::StageBackdrop (juce::Image image, juce::Rectangle<float> bounds)
    : art (std::move (image)), artBounds (bounds)
{
    setInterceptsMouseClicks (false, false);
    setBufferedToImage (true);
}

void StageBackdrop::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme::stageShadeTop, 0, 0, theme::stageShadeBottom, 30, (float) getHeight(), false));
    g.fillAll();
    // Fine magnetic field lines around the instrument.
    for (int j = 0; j < 43; ++j)
    {
        juce::Path p;
        for (int k = 0; k < 94; ++k)
        {
            const float x = (float) k * 4.97f, phase = x * 0.0134f;
            const float y = 350.0f + (float) (j - 21) * 4.5f + 41.0f * std::sin (phase + 0.037f * (float) j)
                            + 24.0f * std::cos (0.020f * x - 0.045f * (float) j) - 0.13f * (x - 230.0f) - (float) theme::stageTop;
            if (k == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        g.setColour (j % 6 ? theme::fieldLine.withAlpha (32 / 255.0f) : theme::fieldAccent.withAlpha (55 / 255.0f));
        g.strokePath (p, juce::PathStrokeType (1.0f)); // GDI+ drew 0.68 px pens at full 1 px strength
    }
    if (art.isValid())
    {
        g.setOpacity (1.0f); // drawImage uses the current colour's opacity
        g.drawImage (art, artBounds, juce::RectanglePlacement::centred);
    }
}

// ----------------------------------------------------------------------------------- Page
Page::Page (int i, StrataProcessor& p, Bindings& b)
    : index (i), processor (p), bindings (b), backdrop (artFor (i), i == 0 ? fx1Art : fullArt)
{
    setSize (theme::width, pageHeight);
    addAndMakeVisible (backdrop);
    backdrop.setBounds (0, 0, stageWidth, pageHeight);

    const int switchParam = sectionSwitch ((Section) (index + 1));
    power.setTitle (juce::String (titles[index]) + " on/off");
    power.setTooltip ("Switch this section on or off (right-click its tab does the same)");
    bindings.button (switchParam, power);
    addAndMakeVisible (power);
    power.setBounds (382, 32, 47, 44);

    if (selectors[index] >= 0)
    {
        const int param = selectors[index];
        for (int k = 0; k <= defs[(size_t) param].steps; ++k)
            selector.addItem (option (param, k), k + 1);
        selector.setTitle (categories[index]);
        selector.setTooltip (tooltipFor (param));
        bindings.combo (param, selector);
        addAndMakeVisible (selector);
        selector.setBounds (66, index == 0 ? fx1SourceY : 379, 331, 47);
    }

    switch (index)
    {
        case 0:
            for (int k = 0; k <= defs[Target].steps; ++k)
                targetSelector.addItem (option (Target, k), k + 1);
            targetSelector.setTitle (targetCategory);
            bindings.combo (Target, targetSelector);
            addAndMakeVisible (targetSelector);
            targetSelector.setBounds (66, fx1TargetY, 331, 47);
            addKnobsAt (bindings, { { Match, { 576, 91 } }, { Tight, { 720, 91 } }, { Body, { 864, 91 } }, { Pick, { 1008, 91 } },
                                    { Comp, { 648, 260 } }, { Refresh, { 792, 260 } }, { Neural, { 936, 260 } } });
            mixSlider = std::make_unique<MixSlider> (bindings, Blend, "DI MIX");
            solo.setClickingTogglesState (true);
            solo.setTooltip ("Hear the enhanced DI alone, before gate, pedal and amp");
            bindings.button (Solo, solo);
            addAndMakeVisible (solo);
            solo.setBounds (951, 393, 124, 39);
            break;
        case 1:
        {
            addKnobs (bindings, { Threshold, Release, Drive, Tone, Level });
            std::vector<juce::Component*> gateView;
            for (auto& k : knobs)
                gateView.push_back (k.get());
            for (auto* b2 : { &gate, &gateKey, &boost })
            {
                b2->setClickingTogglesState (true);
                addAndMakeVisible (*b2);
                gateView.push_back (b2);
            }
            bindings.button (Gate, gate);
            bindings.button (GateKey, gateKey);
            bindings.button (Boost, boost);
            gate.setTooltip (tooltipFor (Gate));
            gateKey.setTooltip (tooltipFor (GateKey));
            boost.setTooltip (tooltipFor (Boost));
            gate.onStateChange = [this] { gate.setButtonText (gate.getToggleState() ? "GATE ON" : "GATE OFF"); };
            gateKey.onStateChange = [this] { gateKey.setButtonText (gateKey.getToggleState() ? "KEY DI" : "KEY GUITAR"); };
            boost.onStateChange = [this] { boost.setButtonText (boost.getToggleState() ? "BOOST ON" : "BOOST OFF"); };
            gate.onStateChange();
            gateKey.onStateChange();
            boost.onStateChange();
            gate.setBounds (937, 205, 116, 40);
            gateKey.setBounds (937, 253, 116, 40);
            boost.setBounds (937, 301, 116, 40);

            const size_t first = knobs.size();
            addKnobsAt (bindings, { { CompThreshold, { 590, 91 } }, { CompRatio, { 792, 91 } }, { CompAttack, { 994, 91 } },
                                    { CompRelease, { 590, 260 } }, { CompLevel, { 792, 260 } } });
            std::vector<juce::Component*> compView;
            for (size_t j = first; j < knobs.size(); ++j)
                compView.push_back (knobs[j].get());
            compOn.setClickingTogglesState (true);
            compOn.setTooltip (tooltipFor (CompOn));
            bindings.button (CompOn, compOn);
            compOn.onStateChange = [this] { compOn.setButtonText (compOn.getToggleState() ? "COMP ON" : "COMP OFF"); };
            compOn.onStateChange();
            addAndMakeVisible (compOn);
            compOn.setBounds (937, 235, 116, 40);
            compView.push_back (&compOn);

            addView ("GATE & DRIVE", 132, gateView);
            addView ("COMPRESSOR", 132, compView);
            showView (0);
            break;
        }
        case 2:
            addKnobs (bindings, { Gain, Bass, Mid, Treble, Presence, Master });
            captureMenu.setComponentID ("captureMenu");
            captureMenu.setTooltip ("Load a Neural Amp Modeler capture (.nam), choose its quality and input calibration");
            captureMenu.onClick = [this] { showCaptureMenu(); };
            addAndMakeVisible (captureMenu);
            captureMenu.setBounds (505, 393, 135, 39);
            break;
        case 3:
        {
            addKnobs (bindings, { LowCut, HighCut, Focus, Room, CabLevel, CabMix });
            for (auto& k : knobs)
                filterKnobs.push_back (k.get());
            // Two impulse slots, each on its own view of the knob grid.
            const int slotParams[2][5] = { { CabALevel, CabAPan, CabADelay, CabAOn, CabAPhase },
                                           { CabBLevel, CabBPan, CabBDelay, CabBOn, CabBPhase } };
            for (int k = 0; k < 2; ++k)
            {
                auto& c = cabSlots[k];
                const size_t first = knobs.size();
                addKnobsAt (bindings, { { slotParams[k][0], { 590, 91 } }, { slotParams[k][1], { 792, 91 } },
                                        { slotParams[k][2], { 994, 91 } } });
                for (size_t j = first; j < knobs.size(); ++j)
                    c.knobs.push_back (knobs[j].get());
                const char* slotName = k == 0 ? "A" : "B";
                c.on.setClickingTogglesState (true);
                c.on.setTooltip (tooltipFor (slotParams[k][3]));
                bindings.button (slotParams[k][3], c.on);
                c.on.onStateChange = [&c, slotName]
                { c.on.setButtonText (juce::String ("SLOT ") + slotName + (c.on.getToggleState() ? " ON" : " OFF")); };
                c.phase.setClickingTogglesState (true);
                c.phase.setTooltip (tooltipFor (slotParams[k][4]));
                bindings.button (slotParams[k][4], c.phase);
                c.phase.onStateChange = [&c] { c.phase.setButtonText (c.phase.getToggleState() ? "PHASE INVERTED" : "PHASE NORMAL"); };
                c.load.setTooltip ("Load your own impulse into this slot (WAV, AIFF or FLAC, any sample rate, up to 1 s)");
                c.load.onClick = [this, k] { chooseImpulse (k); };
                c.remove.setTooltip ("Remove this slot's own impulse");
                c.remove.onClick = [this, k] { processor.unloadImpulse (k); refresh(); repaint(); };
                c.on.onStateChange();
                c.phase.onStateChange();
                for (auto* b2 : { &c.on, &c.phase, &c.load, &c.remove })
                    addChildComponent (*b2);
                c.on.setBounds (505, 215, 135, 40);
                c.phase.setBounds (655, 215, 160, 40);
                c.load.setBounds (505, 275, 135, 40);
                c.remove.setBounds (655, 275, 135, 40);
            }
            for (int m = 0; m <= defs[CabBModel].steps; ++m)
                sourceB.addItem (option (CabBModel, m), m + 1);
            sourceB.setTitle ("Slot B cabinet");
            sourceB.setTooltip (tooltipFor (CabBModel));
            bindings.combo (CabBModel, sourceB);
            addChildComponent (sourceB);
            sourceB.setBounds (830, 215, 250, 40);

            for (int v = 0; v < 3; ++v)
            {
                auto& b2 = viewButtons[v];
                b2.setClickingTogglesState (true);
                b2.setRadioGroupId (7301);
                b2.setComponentID (juce::String ("cabView") + juce::String (v));
                b2.setTooltip (v == 0 ? "Filters and room after both slots" : v == 1 ? "Impulse slot A" : "Impulse slot B");
                b2.onClick = [this, v] { showCabView (v); };
                addAndMakeVisible (b2);
                b2.setBounds (505 + v * 98, 393, 92, 39);
            }
            useCab.setClickingTogglesState (true);
            useCab.setTooltip (tooltipFor (CabWithCapture));
            bindings.button (CabWithCapture, useCab);
            useCab.onStateChange = [this] { useCab.setButtonText (useCab.getToggleState() ? "EXTRA CAB ON" : "EXTRA CAB OFF"); };
            useCab.onStateChange();
            addChildComponent (useCab); // only shown when the capture already contains a cab
            useCab.setBounds (945, 393, 135, 39);
            showCabView (0);
            break;
        }
        case 4:
            for (int k = 0; k < 8; ++k)
            {
                auto f = std::make_unique<Fader> (bindings, Band1 + k);
                f->setTopLeftPosition (536 + k * 73 - 37, 196 - theme::stageTop);
                f->slider.onValueChange = [this, raw = f.get()] { raw->repaint(); repaint (0, 0, stageWidth, pageHeight); };
                addAndMakeVisible (*f);
                faders.push_back (std::move (f));
            }
            flatten.setTooltip ("Set all bands to 0 dB");
            flatten.onClick = [this]
            {
                for (int k = 0; k < 8; ++k)
                    setParam (bindings, Band1 + k, 0.0f);
            };
            addAndMakeVisible (flatten);
            flatten.setBounds (139, 378, 184, 43);
            {
                std::vector<juce::Component*> bands, chug;
                for (auto& f : faders)
                    bands.push_back (f.get());
                addKnobsAt (bindings, { { Chug, { 590, 91 } }, { ChugFreq, { 792, 91 } } });
                for (auto& k : knobs)
                    chug.push_back (k.get());
                addView ("BANDS", 92, bands);
                addView ("CHUG", 92, chug);
                showView (0);
            }
            break;
        case 5:
        {
            addKnobs (bindings, { Chorus, Rate, Delay, TimeMs, Feedback, Reverb });
            mixSlider = std::make_unique<MixSlider> (bindings, Decay, "DECAY");
            std::vector<juce::Component*> effects { mixSlider.get() }, doubler;
            for (auto& k : knobs)
                effects.push_back (k.get());
            addKnobsAt (bindings, { { Doubler, { 590, 91 } }, { DoublerSpread, { 792, 91 } } });
            for (size_t j = 6; j < knobs.size(); ++j)
                doubler.push_back (knobs[j].get());
            addView ("EFFECTS", 92, effects);
            addView ("DOUBLER", 92, doubler);
            break;
        }
        default:
            break;
    }
    if (mixSlider != nullptr)
    {
        addAndMakeVisible (*mixSlider);
        mixSlider->setTopLeftPosition (508, rowY - 21);
        if (index == 5) // the view buttons take the start of the row
            mixSlider->setBounds (705, rowY - 21, 375, 42);
    }
    if (index == 5)
        showView (0);
    lastNote = noteText();
}

void Page::addKnobsAt (Bindings& b, std::initializer_list<std::pair<int, juce::Point<int>>> placed)
{
    for (const auto& [param, centre] : placed)
    {
        auto knob = std::make_unique<Knob> (b, param);
        knob->placeAt (centre);
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }
}

void Page::addKnobs (Bindings& b, std::initializer_list<int> params)
{
    int i = 0;
    for (int param : params)
    {
        auto knob = std::make_unique<Knob> (b, param);
        knob->placeAt ({ 590 + 202 * (i % 3), 91 + (i / 3) * 169 });
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
        ++i;
    }
}

void Page::showCabView (int view)
{
    cabView = view;
    viewButtons[view].setToggleState (true, juce::dontSendNotification);
    for (auto* k : filterKnobs)
        k->setVisible (view == 0);
    for (int k = 0; k < 2; ++k)
    {
        auto& c = cabSlots[k];
        const bool shown = view == k + 1;
        for (auto* knob : c.knobs)
            knob->setVisible (shown);
        c.on.setVisible (shown);
        c.phase.setVisible (shown);
        c.load.setVisible (shown);
        c.remove.setVisible (shown && processor.hasImpulse (k) && (k == 1 || processor.impulseName (0).isNotEmpty()));
    }
    sourceB.setVisible (view == 2);
    lastNote = noteText();
    repaint();
}

void Page::addView (const juce::String& name, int width, std::vector<juce::Component*> members)
{
    const int v = (int) views.size();
    int x = 505;
    for (auto& existing : views)
        x = existing->button.getRight() + 6;
    auto entry = std::make_unique<PageView> (name);
    entry->members = std::move (members);
    auto& b = entry->button;
    b.setClickingTogglesState (true);
    b.setRadioGroupId (7400 + index);
    static constexpr const char* prefixes[] = { "", "fx2View", "", "", "eqView", "postView" };
    b.setComponentID (juce::String (prefixes[index]) + juce::String (v));
    b.setTooltip ("Show the " + name.toLowerCase() + " controls");
    b.onClick = [this, v] { showView (v); };
    addAndMakeVisible (b);
    b.setBounds (x, 393, width, 39);
    views.push_back (std::move (entry));
}

void Page::showView (int v)
{
    view = v;
    for (int k = 0; k < (int) views.size(); ++k)
    {
        views[(size_t) k]->button.setToggleState (k == v, juce::dontSendNotification);
        for (auto* c : views[(size_t) k]->members)
            c->setVisible (k == v);
    }
    lastNote = noteText();
    repaint();
}

void Page::chooseImpulse (int slot)
{
    chooser = std::make_unique<juce::FileChooser> ("Load a cabinet impulse", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    juce::Component::SafePointer<Page> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self, slot] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr || fc.getResult() == juce::File())
                                  return;
                              juce::String error;
                              if (! self->processor.loadImpulse (slot, fc.getResult(), error))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
                              self->showCabView (slot + 1);
                          });
}

void Page::showCaptureMenu()
{
    enum { load = 1, unload, full, lite, calibrate, levelBase = 100 };
    const auto info = processor.captureInfo();
    const bool loaded = processor.hasCapture();
    const bool isLite = processor.captureQuality() == amp::Quality::Lite;
    const double dbu = processor.interfaceLevelDbu();

    juce::PopupMenu levels;
    for (int v = 0; v <= 24; v += 2)
        levels.addItem (levelBase + v, juce::String (v) + " dBu", true, std::abs (dbu - v) < 0.01);

    juce::PopupMenu menu;
    menu.addItem (load, "Load capture...");
    menu.addItem (unload, "Remove capture", loaded);
    menu.addSeparator();
    menu.addSectionHeader ("Quality (only some captures offer it)");
    menu.addItem (full, "Full", loaded && info.slimmable, ! isLite);
    menu.addItem (lite, "Lite   /   Less CPU", loaded && info.slimmable, isLite);
    menu.addSeparator();
    menu.addItem (calibrate, "Calibrate input to the capture", true, processor.calibrationEnabled());
    menu.addSubMenu ("Interface level at 0 dBFS", levels);

    juce::Component::SafePointer<Page> self (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&captureMenu).withMinimumWidth (260),
                        [self] (int result)
                        {
                            if (self == nullptr || result <= 0)
                                return;
                            auto& p = self->processor;
                            if (result == load)
                            {
                                self->chooser = std::make_unique<juce::FileChooser> ("Load a capture (NAM)", juce::File(), "*.nam");
                                self->chooser->launchAsync (
                                    juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                    [self] (const juce::FileChooser& fc)
                                    {
                                        if (self == nullptr || fc.getResult() == juce::File())
                                            return;
                                        self->processor.loadCaptureAsync (fc.getResult(), [self] (const juce::String& error)
                                        {
                                            if (error.isNotEmpty())
                                                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
                                            if (self != nullptr)
                                                self->repaint();
                                        });
                                    });
                            }
                            else if (result == unload)
                                p.unloadCapture();
                            else if (result == full || result == lite)
                                p.setCaptureQuality (result == lite ? amp::Quality::Lite : amp::Quality::Full);
                            else if (result == calibrate)
                                p.setCalibration (! p.calibrationEnabled(), p.interfaceLevelDbu());
                            else if (result >= levelBase)
                                p.setCalibration (p.calibrationEnabled(), result - levelBase);
                            self->repaint();
                        });
}

juce::String Page::noteText() const
{
    switch (index)
    {
        case 1: return view == 0 ? "Noise gate   /   Overdrive   /   Amp input" : "Before the gate   /   Stereo linked";
        case 2:
        {
            const int m = (int) bindings.value (Model);
            if (m == amp::CaptureModel)
            {
                if (! processor.hasCapture())
                    return "No capture loaded   /   CAPTURE to load a .nam file";
                const auto info = processor.captureInfo();
                // The name goes last: if it is long, only the name is cut.
                return juce::String (info.cabIncluded ? "Amp + cab" : "Amp") + "   /   Tone after the amp   /   "
                     + processor.captureName();
            }
            return m == 0 ? "Three gain stages    /    Tight low end"
                 : m == 1 ? "Two gain stages    /    Warm mids"
                          : "Single gain stage    /    Clean headroom";
        }
        case 3:
        {
            if (cabView == 0 && (int) bindings.value (Model) == amp::CaptureModel && processor.hasCapture()
                && processor.captureInfo().cabIncluded)
                return "Cab in capture"; // the EXTRA CAB toggle next to it says whether this one is added
            if (cabView == 0)
                return "After both slots";
            const int k = cabView - 1;
            const int source = (int) bindings.value (k == 0 ? Cabinet : CabBModel);
            if (source != cab::UserImpulse)
                return k == 0 ? "Speaker model on the left" : "Factory curve";
            const auto name = processor.impulseName (k);
            return name.isNotEmpty() ? name : "No impulse   /   LOAD IR";
        }
        case 4: return view == 0 ? "Octave bands     /     +/- 12 dB" : "Cuts lows only on loud notes";
        case 5: return view == 0 ? "" : "Right side   /   Second take";
        default: return {};
    }
}

void Page::refresh()
{
    if (index == 0)
    {
        // The target's description and whether it is still a draft follow the selection.
        const int t = juce::jlimit (0, (int) factoryTargets().size() - 1, (int) bindings.value (Target));
        if (t != lastTarget)
        {
            lastTarget = t;
            const auto& profile = factoryTargets()[(size_t) t];
            targetSelector.setTooltip (juce::String (tooltipFor (Target)) + " " + juce::String::fromUTF8 (profile.reference.c_str()));
            repaint();
        }
    }
    // Controls of a switched-off section are dimmed (the power switch stays bright).
    const bool on = bindings.value (sectionSwitch ((Section) (index + 1))) > 0.5f;
    const float alpha = on ? 1.0f : 0.4f;
    if (std::abs (dimmedAlpha - alpha) > 0.01f)
    {
        dimmedAlpha = alpha;
        for (auto* child : getChildren())
            if (child != &power && child != &backdrop)
                child->setAlpha (alpha);
        repaint();
    }
    if (index == 3)
    {
        const bool show = (int) bindings.value (Model) == amp::CaptureModel && processor.hasCapture()
                          && processor.captureInfo().cabIncluded;
        if (show != useCab.isVisible())
        {
            useCab.setVisible (show);
            repaint();
        }
        for (int k = 0; k < 2; ++k)
        {
            const bool removable = cabView == k + 1 && processor.hasImpulse (k)
                                   && (k == 1 || processor.impulseName (0).isNotEmpty());
            if (removable != cabSlots[k].remove.isVisible())
                cabSlots[k].remove.setVisible (removable);
        }
    }
    const auto note = noteText();
    if (note != lastNote)
    {
        lastNote = note;
        repaint();
    }
}

void Page::paintEqCurve (juce::Graphics& g)
{
    g.setColour (theme::line.withMultipliedAlpha (dimmedAlpha));
    for (int j = 0; j <= 4; ++j)
        g.drawLine (35, 151.0f + (float) j * 33, 428, 151.0f + (float) j * 33, 1.0f);
    juce::Point<float> pts[8];
    for (int j = 0; j < 8; ++j)
    {
        const float x = 42.0f + (float) j * 54.0f;
        pts[j] = { x, 217.0f - bindings.value (Band1 + j) * 5.0f };
        g.drawLine (x, 151, x, 283, 1.0f);
    }
    // Catmull-Rom through the band values (the prototype used a cardinal curve, tension 0.35).
    juce::Path curve;
    curve.startNewSubPath (pts[0]);
    constexpr float t = 0.35f / 3.0f;
    for (int j = 0; j < 7; ++j)
    {
        const auto p0 = pts[std::max (0, j - 1)], p1 = pts[j], p2 = pts[j + 1], p3 = pts[std::min (7, j + 2)];
        curve.cubicTo (p1 + (p2 - p0) * t, p2 - (p3 - p1) * t, p2);
    }
    g.setColour (theme::ember.withMultipliedAlpha (dimmedAlpha));
    g.strokePath (curve, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::pale.withMultipliedAlpha (dimmedAlpha));
    for (auto p : pts)
        g.fillEllipse (p.x - 4, p.y - 4, 8, 8);
}

void Page::paint (juce::Graphics& g)
{
    // Right-hand control panel and the divider between stage and panel.
    g.setGradientFill (juce::ColourGradient (theme::panelTop, (float) stageWidth + 1, 0, theme::panelBottom, (float) stageWidth + 40, (float) pageHeight, false));
    g.fillRect (stageWidth + 1, 0, theme::width - stageWidth - 1, pageHeight);
    g.setColour (theme::line);
    g.drawLine ((float) stageWidth, 0, (float) stageWidth, (float) pageHeight - 1, 1.0f);
    g.drawLine (504, (float) dividerY, 1080, (float) dividerY, 1.0f);
}

void Page::paintOverChildren (juce::Graphics& g)
{
    g.setColour (theme::pale);
    g.setFont (theme::font (theme::titleSize, true));
    g.drawText (titles[index], 33, 54 - 24, 342, 48, juce::Justification::centredLeft);

    // Everything below dims with the controls when the section is off; the title stays.
    if (categories[index][0] != 0)
    {
        g.setColour (theme::dim.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (theme::categorySize, true));
        const int labelY = index == 0 ? fx1SourceY - 20 : 359;
        g.drawText (categories[index], 42, labelY - 10, 379, 20, juce::Justification::centred);
        if (index == 0)
        {
            g.drawText (targetCategory, 42, fx1TargetY - 30, 379, 20, juce::Justification::centred);
            const int t = juce::jlimit (0, (int) factoryTargets().size() - 1, (int) bindings.value (Target));
            if (factoryTargets()[(size_t) t].draft())
            {
                g.setFont (theme::font (theme::noteSize));
                g.drawText ("Draft: from published data, not yet measured", 42, fx1TargetY + 55, 379, 22,
                            juce::Justification::centred);
            }
        }
    }
    if (index == 4)
        paintEqCurve (g);
    if (index == 5)
    {
        g.setColour (theme::dim.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (theme::readoutSize, true));
        g.drawText ("CHORUS  /  DELAY  /  REVERB  /  DOUBLER", 31, 372 - 12, 402, 24, juce::Justification::centred);
        g.setColour (theme::ember.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (theme::noteSize));
        g.drawText ("Stereo", 31, 400 - 12, 402, 24, juce::Justification::centred);
    }

    // Descriptive line in the bottom row.
    struct Note { int x, w; float size; juce::Justification just; };
    const Note notes[] = { { 0, 0, 0, juce::Justification::centred },
                           { 790, 287, theme::noteSize, juce::Justification::centred },
                           { 655, 420, theme::noteSize, juce::Justification::centredLeft },
                           { 811, 266, theme::noteSize, juce::Justification::centredLeft },
                           { 711, 366, theme::noteSize, juce::Justification::centred },
                           { 711, 366, theme::noteSize, juce::Justification::centred } };
    auto n = notes[index];
    if (index == 3 && useCab.isVisible()) // the cab toggle takes the end of the row
        n = { 811, 126, theme::noteSize, juce::Justification::centredLeft };
    if (n.w > 0)
    {
        g.setColour (theme::dim.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (n.size));
        g.drawText (lastNote, n.x, rowY - 12, n.w, 24, n.just, true);
    }
}

} // namespace strata
