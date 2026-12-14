#include "ui/Pages.h"
#include "ui/Hardware.h"
#include "ui/EqualizerPanel.h"
#include "ui/Tooltips.h"
#include "cab/CabSlot.h"
#include "fx1/Profile.h"
#include <BinaryData.h>

namespace strata
{
using namespace hardware;
namespace
{
constexpr int mixParams[] = { Doubler, Chorus, Delay, Reverb };
constexpr const char* titles[] = { "DI ENHANCER", "PRE FX", "AMPLIFIER", "CABINET", "EQUALIZER", "POST FX" };
constexpr int selectors[] = { Source, PedalType, Model, Cabinet, -1, -1 };

void setParam (Bindings& b, int param, float value)
{
    if (auto* p = b.parameters().getParameter (defs[(size_t) param].id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}
}

void Page::dial (int param, int x, int y, int diameter, int w, juce::String label)
{
    auto k = std::make_unique<Knob> (bindings, param);
    k->panel (x, y, diameter, w, label);
    k->slider.setComponentID (defs[(size_t) param].id);
    addAndMakeVisible (*k);
    knobs.push_back (std::move (k));
}

void Page::stomp (FaceButton& b, int param, int x, int y)
{
    b.getProperties().set ("stomp", true);
    b.setTitle (b.getButtonText() + " on/off");
    b.setTooltip (tooltipFor (param));
    b.setComponentID (defs[(size_t) param].id + juce::String ("_switch"));
    b.setBounds (x - 37, y - 44, 74, 72);
    if (defs[(size_t) param].steps == 1)
    {
        b.setClickingTogglesState (true);
        bindings.button (param, b);
    }
    addAndMakeVisible (b);
}

Page::Page (int i, StrataProcessor& p, Bindings& b)
    : index (i), processor (p), bindings (b)
{
    setSize (theme::width, theme::footerTop - theme::stageTop);
    setOpaque (true);
    const int section = sectionSwitch ((Section) (index + 1));
    power.setTitle (juce::String (titles[index]) + " on/off");
    power.setTooltip ("Section power. Right-click the section tab to toggle it too.");
    power.setComponentID (defs[(size_t) section].id);
    bindings.button (section, power);
    power.setBounds (20, 12, 39, 38);
    if (index == 2)
    {
        power.getProperties().set ("rocker", true);
        power.setBounds (925, 273, 44, 69);
    }

    auto choice = [this] (juce::ComboBox& box, int param, int x, int y, int w)
    {
        for (int j = 0; j <= defs[(size_t) param].steps; ++j) box.addItem (option (param, j), j + 1);
        box.setTitle (defs[(size_t) param].name);
        box.setComponentID (defs[(size_t) param].id);
        box.setTooltip (tooltipFor (param));
        box.getProperties().set ("compact", true);
        box.setBounds (x, y, w, 34);
        bindings.combo (param, box);
        addAndMakeVisible (box);
    };
    auto button = [this] (FaceButton& key, int param, int x, int y, int w, int h = 32)
    {
        key.setClickingTogglesState (true);
        key.setComponentID (defs[(size_t) param].id);
        key.setTooltip (tooltipFor (param));
        key.setBounds (x, y, w, h);
        bindings.button (param, key);
        addAndMakeVisible (key);
    };

    if (selectors[index] >= 0)
        choice (selector, selectors[index], 223, 14, 244);
    switch (index)
    {
        case 0:
        {
            selector.setBounds (94, 271, 276, 34);
            choice (targetSelector, Target, 94, 344, 276);
            dial (Match, 472, 139, 80, 116);
            dial (Tight, 600, 139, 80, 116);
            dial (Body, 728, 139, 80, 116);
            dial (Pick, 856, 139, 80, 116);
            dial (Touch, 984, 139, 80, 116);
            dial (Comp, 500, 294, 86, 125);
            dial (Refresh, 661, 294, 86, 125, "Refresh");
            dial (Neural, 822, 294, 86, 125, "Neural");
            dial (Blend, 983, 294, 86, 125, "DI Mix");
            button (solo, Solo, 956, 14, 123, 34);
            break;
        }
        case 1:
        {
            // Signal order is the same as the processor's: compressor, gate, boost.
            dial (CompThreshold, 138, 171, 64, 95, "Threshold");
            dial (CompRatio, 235, 171, 64, 92);
            dial (CompLevel, 332, 171, 64, 92, "Level");
            dial (CompAttack, 185, 272, 64, 96);
            dial (CompRelease, 286, 272, 64, 96, "Release");
            stomp (compOn, CompOn, 235, 368);
            dial (Threshold, 498, 183, 85, 115);
            dial (Release, 622, 183, 85, 115);
            button (gateKey, GateKey, 486, 279, 148);
            gateKey.onStateChange = [this] { gateKey.setButtonText (gateKey.getToggleState() ? "KEY   /   DI" : "KEY   /   GUITAR"); };
            gateKey.onStateChange();
            stomp (gate, Gate, 560, 368);
            selector.setBounds (802, 88, 173, 34);
            dial (Drive, 806, 199, 80, 95);
            dial (Tone, 889, 260, 68, 71);
            dial (Level, 972, 199, 80, 95);
            stomp (boost, Boost, 889, 368);
            break;
        }
        case 2:
        {
            checkInput.setBounds (38, 14, 162, 34);
            checkInput.setComponentID ("checkInput");
            checkInput.setTooltip ("Play hard for four seconds. Click again to apply the suggested trim for -9 dBFS peaks. No audio is saved. Not a dBu calibration.");
            checkInput.onClick = [this]
            {
                const auto now = juce::Time::getMillisecondCounterHiRes();
                if (canApply && now < checkExpires && checkChannel == processor.inputChannel()
                    && checkProgram == processor.getCurrentProgram())
                {
                    setParam (bindings, Input, proposedTrim);
                    canApply = false;
                    checkInput.setButtonText ("SET INPUT");
                    return;
                }
                checkChannel = processor.inputChannel();
                checkProgram = processor.getCurrentProgram();
                measuring = true;
                canApply = false;
                processor.inputCheck().start();
                checkExpires = now + 12000;
                checkInput.setButtonText ("PLAY HARD   4 s");
            };
            addAndMakeVisible (checkInput);
            button (generation, AmpGen2, 482, 14, 102, 34);
            constexpr int controls[] = { Gain, AmpDamping, Bass, Mid, Treble, Presence, AmpResonance, AmpImpact, Master };
            for (int j = 0; j < 9; ++j)
                dial (controls[j], 233 + j * 78, 303, 64, 77, controls[j] == AmpResonance ? "Reso" : "");
            captureMenu.setComponentID ("captureMenu");
            captureMenu.setTooltip ("Load a Neural Amp Modeler capture, set quality and input calibration");
            captureMenu.onClick = [this] { showCaptureMenu(); };
            captureMenu.setBounds (918, 14, 153, 34);
            addAndMakeVisible (captureMenu);
            break;
        }
        case 3:
        {
            selector.setBounds (61, 110, 269, 34);
            choice (sourceB, CabBModel, 790, 110, 269);
            for (int k = 0; k < 2; ++k)
            {
                auto& slot = cabSlots[k];
                const int x = k == 0 ? 61 : 790;
                const int level = k == 0 ? CabALevel : CabBLevel;
                dial (level, x + 43, 196, 74, 88, "Level");
                dial (level + 1, x + 134, 196, 74, 88, "Pan");
                dial (level + 2, x + 225, 196, 74, 88, "Delay");
                button (slot.on, k == 0 ? CabAOn : CabBOn, x, 66, 116);
                slot.on.onStateChange = [&slot, k]
                {
                    slot.on.setButtonText (juce::String (k == 0 ? "A  /  " : "B  /  ") + (slot.on.getToggleState() ? "ON" : "OFF"));
                };
                button (slot.phase, k == 0 ? CabAPhase : CabBPhase, x + 128, 66, 141);
                slot.phase.onStateChange = [&slot] { slot.phase.setButtonText (slot.phase.getToggleState() ? "PHASE INV" : "PHASE +"); };
                slot.on.onStateChange();
                slot.phase.onStateChange();
                slot.load.setBounds (x, 273, 122, 33);
                slot.remove.setBounds (x + 133, 273, 136, 33);
                slot.load.setTooltip ("Choose a WAV, AIFF or FLAC impulse");
                slot.load.onClick = [this, k] { chooseImpulse (k); };
                slot.remove.onClick = [this, k] { processor.unloadImpulse (k); refresh(); repaint(); };
                addAndMakeVisible (slot.load);
                addChildComponent (slot.remove);
            }
            dial (LowCut, 135, 391, 58, 124);
            dial (HighCut, 305, 391, 58, 124);
            dial (Focus, 475, 391, 58, 124);
            dial (Room, 645, 391, 58, 124);
            dial (CabLevel, 815, 391, 58, 124);
            dial (CabMix, 985, 391, 58, 124);
            button (cabGeneration, CabGen2, 343, 9, 110);
            button (useCab, CabWithCapture, 900, 9, 167);
            useCab.onStateChange = [this] { useCab.setButtonText (useCab.getToggleState() ? "EXTRA CAB ON" : "EXTRA CAB OFF"); };
            useCab.onStateChange();
            for (int v = 0; v < 3; ++v)
            {
                auto& key = viewButtons[v];
                key.setBounds (481 + v * 55, 9, 49, 31);
                key.setComponentID ("cabView" + juce::String (v));
                key.setTooltip (v == 0 ? "Focus on the shared microphone" : "Highlight impulse source and controls");
                key.setClickingTogglesState (true);
                key.onClick = [this, v] { showCabView (v); };
                addAndMakeVisible (key);
            }
            showCabView (0);
            break;
        }
        case 4:
            equalizer = std::make_unique<EqualizerPanel> (bindings);
            equalizer->setBounds (getLocalBounds());
            addAndMakeVisible (*equalizer);
            break;
        case 5:
        {
            constexpr int x[] = { 161, 423, 692, 960 };
            dial (Doubler, x[0] - 50, 201, 77, 95, "Mix");
            dial (DoublerSpread, x[0] + 50, 201, 77, 95);
            dial (Chorus, x[1] - 50, 201, 77, 95, "Mix");
            dial (Rate, x[1] + 50, 201, 77, 95);
            dial (Delay, x[2] - 53, 170, 63, 94, "Mix");
            dial (TimeMs, x[2] + 53, 170, 63, 94);
            dial (Feedback, x[2], 266, 63, 96);
            dial (Reverb, x[3] - 50, 201, 77, 95, "Mix");
            dial (Decay, x[3] + 50, 201, 77, 95);
            for (int k = 0; k < 4; ++k)
            {
                stomp (effects[k], mixParams[k], x[k], 368);
                effects[k].setTooltip ("Bypass this effect, or bring back the mix it had when it was switched off");
                effects[k].onClick = [this, k]
                {
                    const auto amount = bindings.value (mixParams[k]);
                    if (amount > 0) savedMix[(size_t) k] = amount;
                    setParam (bindings, mixParams[k], amount > 0 ? 0.f : savedMix[(size_t) k]);
                    updateFootswitches();
                };
            }
            break;
        }
        default: break;
    }
    addAndMakeVisible (power);
    refresh();
}

Page::~Page() { endMic(); }

void Page::updateFootswitches()
{
    for (int k = 0; k < 4; ++k)
    {
        // The mix to restore is stored when the footswitch turns the effect off, not here:
        // a knob turned down to 0 would otherwise leave its last tiny value behind.
        const auto mixValue = bindings.value (mixParams[k]);
        effects[k].setToggleState (mixValue > 0.f, juce::dontSendNotification);
    }
}

void Page::showCabView (int v)
{
    cabView = v;
    for (int k = 0; k < 3; ++k) viewButtons[k].setToggleState (k == v, juce::dontSendNotification);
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
    enum { load = 1, unload, full, lite, calibrate, cabBase = 50, levelBase = 100 };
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
    menu.addItem (calibrate, "Calibrate input to the capture", info.hasInputLevel, processor.calibrationEnabled());
    menu.addSubMenu ("Interface level at 0 dBFS", levels);
    if (loaded && ! info.hasInputLevel)
        menu.addItem (-1, "The capture does not state its input level", false, false);
    menu.addSeparator();
    juce::PopupMenu contents;
    const int cab = processor.captureCab();
    contents.addItem (cabBase, juce::String ("As the file says (") + (info.cabIncluded ? "full rig" : "amp or not stated") + ")",
                      loaded, cab == 0);
    contents.addItem (cabBase + 1, "Amp only   /   use the cab stage", loaded, cab == 1);
    contents.addItem (cabBase + 2, "Full rig   /   skip the cab stage", loaded, cab == 2);
    menu.addSubMenu ("Capture contains", contents, loaded);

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
                            else if (result >= cabBase && result <= cabBase + 2)
                                p.setCaptureCab (result - cabBase);
                            else if (result == calibrate)
                                p.setCalibration (! p.calibrationEnabled(), p.interfaceLevelDbu());
                            else if (result >= levelBase)
                                p.setCalibration (p.calibrationEnabled(), result - levelBase);
                            self->repaint();
                        });
}

juce::String Page::noteText() const
{
    if (index == 2)
    {
        switch ((int) bindings.value (Model))
        {
            case 0: return bindings.value (AmpGen2) > .5f ? "G2    /    4 STAGES" : "HIGH GAIN    /    3 STAGES";
            case 1: return bindings.value (AmpGen2) > .5f ? "G2    /    3 STAGES" : "LEAD    /    2 STAGES";
            case 2: return bindings.value (AmpGen2) > .5f ? "G2    /    2 STAGES" : "CLEAN    /    1 STAGE";
            default:
                if (! processor.hasCapture()) return "SELECT A .NAM FILE";
                {
                    // Contents and calibration in plain words, so unknown levels are visible.
                    const auto info = processor.captureInfo();
                    const int cab = processor.captureCab();
                    juce::String text = processor.captureHasCab() ? "FULL RIG" : "AMP ONLY";
                    if (cab == 0 && ! info.gearKnown)
                        text << " ?"; // the file does not say; amp only is assumed
                    else if (cab != 0)
                        text << " (SET)";
                    text << "    /    ";
                    if (! info.hasInputLevel)
                        text << "INPUT LEVEL UNKNOWN";
                    else if (! processor.calibrationEnabled())
                        text << "NOT CALIBRATED";
                    else
                        text << "CALIBRATED " << juce::String (processor.interfaceLevelDbu(), 0) << " DBU";
                    return text + "    /    " + processor.captureName();
                }
        }
    }
    if (index == 3)
        return processor.impulseName (0) + "\n" + processor.impulseName (1)
             + juce::String ((int) bindings.value (Cabinet)) + juce::String ((int) bindings.value (CabBModel));
    return {};
}

void Page::refresh()
{
    const bool live = power.getToggleState();
    const bool previewB = cabView == 2 || (cabView == 0 && bindings.value (CabAOn) < .5f && bindings.value (CabBOn) > .5f);
    const int model = index == 3 ? (int) bindings.value (previewB ? CabBModel : Cabinet)
                    : index == 2 ? (int) bindings.value (Model) : index == 1 ? (int) bindings.value (PedalType) : 0;
    if (index == 2)
    {
        generation.setVisible (model != amp::CaptureModel);
        if (lastGen != generation.getToggleState())
        {
            lastGen = generation.getToggleState();
            surface = {};
            repaint();
        }
        if (checkExpires > 0)
        {
            const auto peak = processor.inputCheck().read();
            if (juce::Time::getMillisecondCounterHiRes() >= checkExpires || checkChannel != processor.inputChannel()
                || checkProgram != processor.getCurrentProgram())
            {
                checkExpires = 0;
                canApply = measuring = false;
                checkInput.setButtonText ("SET INPUT");
            }
            else if (measuring && peak >= 0)
            {
                measuring = false;
                if (peak < .01f) checkInput.setButtonText ("TOO QUIET");
                else if (peak >= .99f) checkInput.setButtonText ("CHECK CLIP");
                else
                {
                    proposedTrim = InputCheck::trim (peak);
                    canApply = true;
                    checkInput.setButtonText ("APPLY " + juce::String (proposedTrim, 1) + " dB");
                }
            }
        }
    }
    if (model != lastModel)
    {
        lastModel = model;
        surface = {};
        repaint();
    }
    if (enabledStage != live)
    {
        enabledStage = live;
        repaint();
    }
    if (index == 0)
    {
        int t = juce::jlimit (0, (int) factoryTargets().size() - 1, (int) bindings.value (Target));
        if (lastTarget != t)
        {
            lastTarget = t;
            targetSelector.setTooltip (juce::String::fromUTF8 (factoryTargets()[(size_t) t].reference.c_str()));
            repaint();
        }
    }
    if (index == 3)
    {
        if (cabGeneration.getToggleState() != lastCabGen) { lastCabGen = cabGeneration.getToggleState(); repaint(); }
        const bool extra = (int) bindings.value (Model) == amp::CaptureModel && processor.hasCapture()
                        && processor.captureHasCab();
        if (useCab.isVisible() != extra) { useCab.setVisible (extra); repaint(); }
        for (int k = 0; k < 2; ++k)
            cabSlots[k].remove.setVisible (processor.hasImpulse (k) && (k == 1 || processor.impulseName (0).isNotEmpty()));
        if (micValue != bindings.value (Focus))
        {
            micValue = bindings.value (Focus);
            repaint (393, 131, 334, 236); // microphone, its ring and the cable down to y 363
        }
    }
    if (index == 4) equalizer->updateRate (processor.getSampleRate());
    if (index == 5) updateFootswitches();
    const auto note = noteText();
    if (lastNote != note) { lastNote = note; repaint(); }
}

void Page::mouseDown (const juce::MouseEvent& e)
{
    if (index != 3 || draggingMic != nullptr || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu()
        || (lastModel == 2 && e.y < 155)
        || ! juce::Rectangle<int> (402, 61, 316, 281).contains (e.getPosition())) return;
    micStart = bindings.value (Focus);
    draggingMic = bindings.parameters().getParameter (defs[Focus].id);
    draggingMic->beginChangeGesture();
}

void Page::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingMic == nullptr) return;
    const auto delta = (float) e.getDistanceFromDragStartX() * (e.mods.isShiftDown() ? .18f : 1.65f);
    draggingMic->setValueNotifyingHost (draggingMic->convertTo0to1 (juce::jlimit (0.f, 100.f, micStart + delta)));
    refresh();
}

void Page::endMic()
{
    if (draggingMic != nullptr) draggingMic->endChangeGesture();
    draggingMic = nullptr;
}

void Page::mouseUp (const juce::MouseEvent&) { endMic(); }

void Page::paintFace (G& g)
{
    hardware::floor (g, index == 1 || index == 5);
    if (index != 2) text (g, titles[index], { 69.f, 12, 151, 38 }, 17, theme::pale, true, J::centredLeft, .085f);
    if (index == 0)
    {
        const Rect plate { 35, 67, 1050, 360 };
        shadow (g, plate, 9);
        fade (g, plate, hex (0x767a7b), hex (0x090b0d), 8);
        fade (g, plate.reduced (2), hex (0x3e444a), hex (0x171b1f), 7);
        grain (g, plate.reduced (2), .12f, 7, true);
        for (float x : { 53.f, 1067.f })
            for (float y : { 91.f, 403.f }) screw (g, x, y);
        for (float x : { 71.f, 396.f, 1049.f })
        {
            fill (g, { x, 69, 2, 356 }, hex (0x101214));
            fill (g, { x + 2, 69, 1, 356 }, hex (0x55595a));
        }
        const auto pickup = juce::ImageCache::getFromMemory (BinaryData::pickup_png, BinaryData::pickup_pngSize);
        g.setOpacity (1.f);
        g.drawImageWithin (pickup, 92, 75, 280, 164, juce::RectanglePlacement::centred);
        text (g, "YOUR PICKUP", { 94, 243, 276, 23 }, 12, theme::pale, true, J::centredLeft, .09f);
        text (g, "TARGET PICKUP", { 94, 316, 153, 23 }, 12, theme::pale, true, J::centredLeft, .09f);
        for (float x : { 500.f, 661.f, 822.f, 983.f })
            for (int j = -6; j <= 6; ++j)
            {
                const Rect vent { x + (float) j * 8 - 2, 384, 4, 22 };
                fill (g, vent.translated (0, 1), hex (0x4c5051), 2);
                fill (g, vent, hex (0x0b0d10), 2);
            }
    }
    else if (index == 1 || index == 5)
    {
        fade (g, { 0, 163, 1120, 11 }, hex (0x343539), hex (0x050608));
        if (index == 1)
        {
            constexpr unsigned finishes[] = { 0x226052, 0x704056, 0x555e72, 0x396232 };
            pedal (g, { 69, 65, 332, 353 }, hex (0x295174), "COMPRESSOR", "DYNAMICS");
            pedal (g, { 429, 65, 262, 353 }, hex (0x88392b), "GATE", "NOISE SUPPRESSION");
            pedal (g, { 719, 65, 340, 353 }, hex (finishes[juce::jlimit (0, 3, lastModel)]), {}, {});
        }
        else
        {
            pedal (g, { 50, 65, 222, 353 }, hex (0x544274), "DOUBLER", "STEREO WIDTH");
            pedal (g, { 312, 65, 222, 353 }, hex (0x285e63), "CHORUS", "MODULATION");
            pedal (g, { 572, 65, 240, 353 }, hex (0x835123), "DELAY", "ECHO");
            pedal (g, { 849, 65, 222, 353 }, hex (0x344c78), "REVERB", "SPACE");
        }
    }
    else if (index == 2)
        hardware::amp (g, juce::jlimit (0, 3, lastModel), lastGen);
    else if (index == 3)
    {
        hardware::cabinet (g, lastModel);
        if (lastModel == 2)
            text (g, "LEAD    /    2 x 12", { 392, 85, 336, 46 }, 19, theme::pale, true, J::centred, .15f);
        for (float x : { 40.f, 769.f })
        {
            const Rect face { x, 51, 310, 300 };
            shadow (g, face, 8);
            fade (g, face, hex (0x64676a), hex (0x090b0e), 7);
            fade (g, face.reduced (1.5f), hex (0x353941), hex (0x17191e), 6);
            grain (g, face.reduced (2), .085f, 6, true);
            for (auto y : { 62.f, 340.f })
                for (auto dx : { 11.f, 299.f }) screw (g, x + dx, y);
        }
        text (g, "Drag the mic left or right", { 657, 10, 222, 28 }, 13, theme::pale, false, J::centredLeft);
        fade (g, { 0, 357, 1120, 105 }, hex (0x373a3d), hex (0x151719));
        grain (g, { 0, 357, 1120, 105 }, .08f, 0, true);
        fill (g, { 0, 357, 1120, 1 }, hex (0x54565a));
        for (float x : { 27.f, 1093.f }) screw (g, x, 408);
    }
}

void Page::paint (G& g)
{
    // Keep textures off the repaint path while knobs are moving.
    const auto scale = juce::jlimit (1.f, 2.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int pixels = juce::roundToInt (1120 * scale);
    if (! surface.isValid() || cacheWidth != pixels)
    {
        cacheWidth = pixels;
        surface = juce::Image (juce::Image::RGB, pixels, juce::roundToInt (462 * scale), true);
        G layer (surface);
        layer.addTransform (juce::AffineTransform::scale (scale));
        paintFace (layer);
    }
    g.drawImage (surface, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    if (index == 0 && lastTarget >= 0 && factoryTargets()[(size_t) lastTarget].draft())
        text (g, "DRAFT", { 261, 316, 109, 23 }, 11, theme::emberHot, true, J::centredRight, .09f);
    if (index == 2)
        text (g, lastNote, lastModel == amp::CaptureModel ? Rect { 489, 13, 410, 36 } : Rect { 601, 13, 300, 36 }, 13, theme::dim, true, J::centredLeft, .05f);
    if (index == 3)
    {
        if (useCab.isVisible()) text (g, "FULL RIG", { 222, 10, 107, 28 }, 12, theme::emberHot);
        for (int k = 0; k < 2; ++k)
        {
            const float x = k == 0 ? 40.f : 769.f;
            const auto param = k == 0 ? Cabinet : CabBModel;
            const int type = (int) bindings.value (param);
            const auto name = type == cab::UserImpulse ? processor.impulseName (k) : juce::String (bindings.value (CabGen2) > .5f ? "G2   /   MODELLED IR" : "FACTORY IR");
            text (g, name.isEmpty() ? "NO IMPULSE LOADED" : name, { x + 16, 311, 278, 30 }, 12, theme::dim);
            if (cabView == k + 1)
            {
                g.setColour (theme::ember);
                g.drawRoundedRectangle (x, 51, 310, 300, 7, 1.5f);
            }
        }
        // The shared Focus parameter controls edge distance on both cabinet paths.
        const float x = 485.f + micValue * .6f;
        juce::Path cable;
        cable.startNewSubPath (x, 307);
        cable.cubicTo (x, 352, x + 92, 317, x + 100, 359);
        g.setColour (hex (0x050608)); g.strokePath (cable, juce::PathStrokeType (7));
        g.setColour (hex (0x333438)); g.strokePath (cable, juce::PathStrokeType (1.3f));
        circle (g, x, 266, 21, hex (0x080808).withAlpha (.55f));
        g.setColour (cabView == 0 ? theme::ember : theme::dim);
        g.drawEllipse (x - 19, 247, 38, 38, 1.4f);
        g.setGradientFill (juce::ColourGradient (hex (0x8e9295), x - 9, 280, hex (0x0b0b0c), x + 4, 280, false));
        g.fillRoundedRectangle (x - 9, 266, 18, 53, 5);
        for (float y : { 286.f, 311.f }) fill (g, { x - 9, y, 18, 3 }, hex (0xa5aaa8));
        chrome (g, x, 266, 14);
        circle (g, x, 266, 12, hex (0x242427));
        for (int j = -3; j <= 3; ++j)
        {
            const float dy = 3.f * (float) j, half = std::sqrt (122.f - dy * dy);
            g.setColour (hex (0x9c9b9b)); g.drawLine (x - half, 266 + dy, x + half, 266 + dy, 1.f);
        }
    }
}

void Page::paintOverChildren (G& g)
{
    if (! enabledStage)
    {
        G::ScopedSaveState save (g);
        g.excludeClipRegion (power.getBounds());
        g.fillAll (juce::Colours::black.withAlpha (.47f));
    }
}

void EqualizerPanel::paint (G& g)
{
    const auto mint = hex (0x8addc4);
    text (g, "STATIC RESPONSE", { 683, 14, 190, 23 }, 12, theme::pale, true, J::centredLeft, .10f);
    text (g, "31 + 8 bands combined", { 683, 34, 190, 21 }, 12, theme::dim, false, J::centredLeft);
    fill (g, { 48, 85, 1024, 106 }, hex (0x0d1215), 6);
    auto screenX = [] (double f) { return x0 + (float) (std::log10 (f / 20) * (span / 3)); };
    for (double f : thirdOctaves)
    {
        const auto x = screenX (f);
        g.setColour (hex (0x23282b));
        g.drawLine (x, 88, x, 188);
    }
    // Same coefficients as the two cascaded banks. CHUG depends on the input,
    // so the curve only represents the static stages.
    std::array<eq::Peak, 39> peaks;
    size_t count = 0;
    for (int i = 0; i < 39; ++i)
    {
        const double gain = bindings.value (pid (i));
        if (gain != 0 && usable (i)) peaks[count++] = eq::Peak::design (hz (i), rate, gain, i < 31);
    }
    auto responseDb = [&] (double f)
    {
        const double w = (2 * std::numbers::pi / rate) * f;
        const double c = std::cos (w), s = std::sin (w);
        double m = 1.0;
        for (size_t j = 0; j < count; ++j) m *= peaks[j].magnitudeSquared (c, s);
        return 10.f * (float) std::log10 (std::max (m, 1.e-30));
    };
    const auto right = std::min (x0 + span, (int) screenX (rate * .5));
    std::array<float, span + 1> levels {};
    int range = 12;
    for (int x = x0; x <= right; ++x)
    {
        auto& db = levels[(size_t) (x - x0)];
        db = responseDb (20. * std::pow (1000., (double) (x - x0) / span));
        while (range < 768 && std::abs (db) > (float) range + .05f) range *= 2;
    }
    const auto scaleY = [range] (float value) { return 138.f - 42.f * value / (float) range; };
    for (int j = -2; j <= 2; ++j)
    {
        const float y = 138.f - 21.f * (float) j;
        g.setColour (j == 0 ? hex (0x505c60) : hex (0x252b30));
        g.drawLine (x0, y, x0 + span, y);
        if (j % 2 == 0)
            text (g, juce::String (range * j / 2), { 6, y - 10, 36, 20 }, 11.f, theme::dim, true, J::centredRight);
    }
    juce::Path response;
    response.startNewSubPath (x0, scaleY (levels[0]));
    for (int x = x0 + 1; x <= right; ++x)
        response.lineTo ((float) x, scaleY (levels[(size_t) (x - x0)]));
    g.setColour (mint); g.strokePath (response, juce::PathStrokeType (1.9f));
    response.lineTo ((float) right, 188); response.lineTo (x0, 188); response.closeSubPath();
    g.setGradientFill (juce::ColourGradient (mint.withAlpha (.26f), 0, 100, mint.withAlpha (.01f), 0, 187, false));
    g.fillPath (response);
    const auto sx = screenX (hz (selected)), sy = scaleY (responseDb (hz (selected)));
    g.setColour (theme::ember.withAlpha (.75f)); g.drawLine (sx, 87, sx, 189);
    circle (g, sx, sy, 5, theme::ember); circle (g, sx, sy, 2.5f, theme::ink);
    for (int i = first(); i < end(); ++i)
    {
        const auto x = (float) xp (i);
        if (i == selected) fill (g, { x - 16.f, 226, 32, 159 }, theme::ember.withAlpha (.12f), 3);
        const auto tint = i == selected ? theme::emberHot : linked[(size_t) i] ? mint : theme::pale;
        const float w = precision ? 32.f : 90.f;
        text (g, label (hz (i)), { x - w / 2, 225, w, 20 }, precision ? 11.7f : 14.f, usable (i) ? tint : theme::dim);
        const auto db = bindings.value (pid (i));
        text (g, usable (i) ? juce::String (std::abs (db) < .05f ? 0.f : db, 1) : juce::String ("--"),
              { x - w / 2, 365, w, 20 }, precision ? 11.6f : 13.f, i == selected || linked[(size_t) i] ? tint : theme::dim);
    }
    text (g, "Hz", { 5, 225, 36, 20 }, 11, theme::dim, true, J::centredRight);
    text (g, "dB", { 5, 365, 36, 20 }, 11, theme::dim, true, J::centredRight);
    fill (g, { 48, 393, 1024, 1 }, theme::line);
    const auto selectedDb = bindings.value (pid (selected));
    const auto linkCount = std::count (linked.begin(), linked.end(), true);
    text (g, label (hz (selected)) + (hz (selected) < 1000 ? " Hz    " : "Hz    ") + juce::String (std::abs (selectedDb) < .05f ? 0.f : selectedDb, 1) + " dB",
          { 50, 403, 175, 36 }, 16, theme::emberHot, true, J::centredLeft);
    if (linkCount > 0) text (g, juce::String ((int) linkCount) + " LINKED", { 213, 405, 97, 32 }, 12, mint);
    text (g, "Link ranges above the faders. Hold Shift for fine control.", { 670, 403, 402, 36 },
          13.5f, theme::pale, false, J::centredRight);
}
} // namespace strata
