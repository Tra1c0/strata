#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace strata
{
// Shared native hardware controls for all six sections.
// Component properties select variants: "small" (knob), "fader" (EQ fader), "power" (section switch).
class StrataLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    StrataLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    // Reserve enough room for both end stops on linear sliders.
    int getSliderThumbRadius (juce::Slider& s) override { return s.getSliderStyle() == juce::Slider::LinearHorizontal ? 8 : s.getSliderStyle() == juce::Slider::LinearVertical ? 10 : 0; }

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool down, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool mouseOver, bool dragging) override;

    // Shared drawing helpers, also used by the painted regions of the editor.
    static void drawPowerIcon (juce::Graphics&, juce::Point<float> centre, juce::Colour);
    static void drawChevron (juce::Graphics&, juce::Point<float> centre, juce::Colour);
    static void drawArrow (juce::Graphics&, juce::Point<float> centre, int direction, juce::Colour);
    static void drawBox (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill, juce::Colour edge, float radius = 5.0f);
};
} // namespace strata
