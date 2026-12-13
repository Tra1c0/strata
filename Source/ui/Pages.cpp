#include "ui/Pages.h"

#include "ui/StrataLookAndFeel.h"
#include "ui/Theme.h"
#include "ui/Tooltips.h"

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
constexpr const char* categories[] = { "PICKUP PROFILE", "DRIVE PEDAL", "AMP MODEL", "SPEAKER MODEL", "", "" };
constexpr int selectors[] = { Pickup, PedalType, Model, Cabinet, -1, -1 };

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
StageBackdrop::StageBackdrop (juce::Image image) : art (std::move (image))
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
        g.drawImage (art, juce::Rectangle<float> (13, 76, 435, 276), juce::RectanglePlacement::centred);
    }
}

// ----------------------------------------------------------------------------------- Page
Page::Page (int i, StrataProcessor& p, Bindings& b)
    : index (i), processor (p), bindings (b), backdrop (artFor (i))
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
        selector.setBounds (66, 379, 331, 47);
    }

    switch (index)
    {
        case 0:
            addKnobs (bindings, { Tight, Body, Resonance, Attack, Comp, Neural });
            mixSlider = std::make_unique<MixSlider> (bindings, Blend, "DI MIX");
            solo.setClickingTogglesState (true);
            solo.setTooltip ("Hear the enhanced DI alone, before gate, pedal and amp");
            bindings.button (Solo, solo);
            addAndMakeVisible (solo);
            solo.setBounds (951, 393, 124, 39);
            break;
        case 1:
            addKnobs (bindings, { Threshold, Release, Drive, Tone, Level });
            for (auto* b2 : { &gate, &boost })
            {
                b2->setClickingTogglesState (true);
                addAndMakeVisible (*b2);
            }
            bindings.button (Gate, gate);
            bindings.button (Boost, boost);
            gate.setTooltip (tooltipFor (Gate));
            boost.setTooltip (tooltipFor (Boost));
            gate.onStateChange = [this] { gate.setButtonText (gate.getToggleState() ? "GATE ON" : "GATE OFF"); };
            boost.onStateChange = [this] { boost.setButtonText (boost.getToggleState() ? "BOOST ON" : "BOOST OFF"); };
            gate.onStateChange();
            boost.onStateChange();
            gate.setBounds (937, 235, 116, 40);
            boost.setBounds (937, 291, 116, 40);
            break;
        case 2:
            addKnobs (bindings, { Gain, Bass, Mid, Treble, Presence, Master });
            break;
        case 3:
            addKnobs (bindings, { LowCut, HighCut, Focus, Room, CabLevel, CabMix });
            loadIr.setTooltip ("Load a cabinet impulse response (WAV)");
            loadIr.onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser> ("Load a cabinet impulse (WAV)", juce::File(), "*.wav");
                juce::Component::SafePointer<Page> self (this);
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [self] (const juce::FileChooser& fc)
                                      {
                                          if (self == nullptr || fc.getResult() == juce::File())
                                              return;
                                          juce::String error;
                                          if (self->processor.loadImpulse (fc.getResult(), error))
                                              setParam (self->bindings, Cabinet, 3.0f);
                                          else
                                              juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Strata", error);
                                          self->repaint();
                                      });
            };
            addAndMakeVisible (loadIr);
            loadIr.setBounds (505, 393, 135, 39);
            break;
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
            break;
        case 5:
            addKnobs (bindings, { Chorus, Rate, Delay, TimeMs, Feedback, Reverb });
            mixSlider = std::make_unique<MixSlider> (bindings, Decay, "DECAY");
            break;
        default:
            break;
    }
    if (mixSlider != nullptr)
    {
        addAndMakeVisible (*mixSlider);
        mixSlider->setTopLeftPosition (508, rowY - 21);
    }
    lastNote = noteText();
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

juce::String Page::noteText() const
{
    switch (index)
    {
        case 1: return "Noise gate     /     Overdrive     /     Amp input";
        case 2:
        {
            const int m = (int) bindings.value (Model);
            return m == 0 ? "Three gain stages    /    Tight low end"
                 : m == 1 ? "Two gain stages    /    Warm mids"
                          : "Single gain stage    /    Clean headroom";
        }
        case 3:
        {
            const auto name = processor.impulseName();
            return processor.impulse().length > 0 && name.isNotEmpty() ? name : "WAV   /   Mono or stereo   /   16, 24 or 32 bit";
        }
        case 4: return "Octave bands     /     +/- 12 dB";
        case 5: return "Reverb time";
        default: return {};
    }
}

void Page::refresh()
{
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
        g.drawText (categories[index], 42, 359 - 10, 379, 20, juce::Justification::centred);
    }
    if (index == 4)
        paintEqCurve (g);
    if (index == 5)
    {
        g.setColour (theme::dim.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (theme::readoutSize, true));
        g.drawText ("CHORUS    /    DELAY    /    REVERB", 31, 372 - 12, 402, 24, juce::Justification::centred);
        g.setColour (theme::ember.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (theme::noteSize));
        g.drawText ("Stereo", 31, 400 - 12, 402, 24, juce::Justification::centred);
    }

    // Descriptive line in the bottom row.
    struct Note { int x, w; float size; juce::Justification just; };
    const Note notes[] = { { 0, 0, 0, juce::Justification::centred },
                           { 505, 572, theme::noteLargeSize, juce::Justification::centred },
                           { 509, 566, theme::noteLargeSize, juce::Justification::centred },
                           { 658, 420, theme::noteSize, juce::Justification::centredLeft },
                           { 505, 572, theme::noteSize, juce::Justification::centred },
                           { 936, 146, theme::noteSize, juce::Justification::centred } };
    const auto& n = notes[index];
    if (n.w > 0)
    {
        g.setColour (theme::dim.withMultipliedAlpha (dimmedAlpha));
        g.setFont (theme::font (n.size));
        g.drawText (lastNote, n.x, rowY - 12, n.w, 24, n.just, true);
    }
}

} // namespace strata
