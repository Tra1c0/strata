#include "ui/Controls.h"

#include "ui/Theme.h"
#include "ui/Tooltips.h"

namespace strata
{
namespace
{
void setupRotary (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (227.0f), juce::degreesToRadians (493.0f), true);
    s.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    s.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    s.setMouseDragSensitivity (185); // pixels for the full range, as in the prototype
}
} // namespace

Knob::Knob (Bindings& bindings, int p, bool isSmall)
    : param (p), small (isSmall)
{
    setupRotary (slider);
    slider.getProperties().set ("small", small);
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
    slider.setWantsKeyboardFocus (true);
    slider.setTitle (defs[(size_t) param].name);
    slider.setTooltip (tooltipFor (param));
    addAndMakeVisible (slider);
    bindings.slider (param, slider);
    setSize (small ? 56 : 150, small ? 56 : 145);
}

void Knob::placeAt (juce::Point<int> centre)
{
    setTopLeftPosition (centre.x - getWidth() / 2, centre.y - (small ? 28 : 56));
}

void Knob::resized()
{
    if (small)
        slider.setBounds (getLocalBounds());
    else
        slider.setBounds (19, 0, 112, 112);
}

void Knob::paint (juce::Graphics& g)
{
    if (small)
        return;
    const bool hot = slider.isMouseOverOrDragging();
    g.setFont (theme::font (theme::captionSize, true));
    g.setColour (hot ? theme::ember : theme::pale);
    g.drawFittedText (defs[(size_t) param].name, 0, 100, getWidth(), 22, juce::Justification::centred, 1);
    g.setFont (theme::font (theme::valueSize));
    g.setColour (theme::dim);
    g.drawFittedText (format (param, (float) slider.getValue()), 0, 122, getWidth(), 20, juce::Justification::centred, 1);
}

Fader::Fader (Bindings& bindings, int p)
    : param (p)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("fader", true);
    slider.setWantsKeyboardFocus (true);
    slider.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    slider.onValueChange = [this] { repaint(); };
    slider.setTitle (defs[(size_t) param].name);
    slider.setTooltip (tooltipFor (param));
    addAndMakeVisible (slider);
    bindings.slider (param, slider);
    setSize (74, 316);
}

void Fader::resized()
{
    // Band name 206, track 237 ... 465, value 499 (base canvas); this component starts at y 196.
    slider.setBounds (5, 41, 64, 228);
}

void Fader::paint (juce::Graphics& g)
{
    g.setFont (theme::font (theme::labelSize, true));
    g.setColour (theme::pale);
    g.drawFittedText (defs[(size_t) param].name, 0, 0, getWidth(), 20, juce::Justification::centred, 1);
    g.setFont (theme::font (theme::labelSize));
    g.setColour (theme::dim);
    g.drawFittedText (format (param, (float) slider.getValue()), 0, 293, getWidth(), 20, juce::Justification::centred, 1);
}

MixSlider::MixSlider (Bindings& bindings, int p, juce::String text)
    : param (p), caption (std::move (text))
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    slider.onValueChange = [this] { repaint(); };
    slider.setTitle (defs[(size_t) param].name);
    slider.setTooltip (tooltipFor (param));
    slider.setWantsKeyboardFocus (true);
    addAndMakeVisible (slider);
    bindings.slider (param, slider);
    setSize (430, 42);
}

void MixSlider::resized()
{
    // Caption 0 ... 86, track 86 ... 334, value 345 ... 422 (relative to x 508 on the canvas);
    // the slider is 8 px wider on each side so the thumb is not clipped at 0 % and 100 %.
    // Narrower sliders keep the caption and value columns and shorten the track.
    slider.setBounds (78, 0, getWidth() - 166, getHeight());
}

void MixSlider::paint (juce::Graphics& g)
{
    g.setFont (theme::font (theme::readoutSize, true));
    g.setColour (theme::pale);
    g.drawFittedText (caption, 0, 0, 86, getHeight(), juce::Justification::centredLeft, 1);
    g.setFont (theme::font (theme::mixValueSize, true));
    g.drawFittedText (format (param, (float) slider.getValue()), getWidth() - 85, 0, 77, getHeight(), juce::Justification::centred, 1);
}
} // namespace strata
