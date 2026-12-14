#include "ui/StrataLookAndFeel.h"

#include "ui/Theme.h"

namespace strata
{
namespace
{
constexpr float degToRad = juce::MathConstants<float>::pi / 180.0f;

// Prototype angles: degrees clockwise from the positive x axis. JUCE arcs start at 12 o'clock.
juce::Point<float> onCircle (juce::Point<float> c, float radius, float degrees)
{
    return { c.x + radius * std::cos (degrees * degToRad), c.y + radius * std::sin (degrees * degToRad) };
}

void arc (juce::Graphics& g, juce::Point<float> c, float r, float startDeg, float sweepDeg, juce::Colour colour, float width)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, (startDeg + 90.0f) * degToRad, (startDeg + sweepDeg + 90.0f) * degToRad, true);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
}

void bevel (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour from, juce::Colour to, float angleDeg)
{
    const auto d = juce::Point<float> (std::cos (angleDeg * degToRad), std::sin (angleDeg * degToRad)) * r;
    g.setGradientFill (juce::ColourGradient (from, c - d, to, c + d, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
}

void disc (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour)
{
    g.setColour (colour);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
}
} // namespace

StrataLookAndFeel::StrataLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, theme::selectorFace);
    setColour (juce::PopupMenu::textColourId, theme::pale);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::buttonFaceOn);
    setColour (juce::PopupMenu::highlightedTextColourId, theme::ember);
    setColour (juce::ComboBox::textColourId, theme::pale);
    setColour (juce::TooltipWindow::backgroundColourId, theme::coal);
    setColour (juce::TooltipWindow::textColourId, theme::pale);
    setColour (juce::AlertWindow::backgroundColourId, theme::coal);
    setColour (juce::AlertWindow::textColourId, theme::pale);
    setColour (juce::ResizableWindow::backgroundColourId, theme::ink);
}

void StrataLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float, float, juce::Slider& slider)
{
    const bool small = slider.getProperties().getWithDefault ("small", false);
    const bool hot = slider.isMouseOverOrDragging() && slider.isEnabled();
    const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).getCentre();
    const float r = small ? 19.0f : 37.0f;
    const float angle = 137.0f + 266.0f * sliderPos;

    disc (g, c.translated (0, 6), r + 4, theme::knobShadowFar);
    disc (g, c.translated (0, 3), r + 2, theme::knobShadowNear);
    if (! small)
        for (int i = 0; i <= 30; ++i)
        {
            const float a = 137.0f + 266.0f * (float) i / 30.0f;
            const bool major = i % 5 == 0;
            g.setColour (major ? theme::knobTickMajor : theme::knobTickMinor);
            g.drawLine (juce::Line<float> (onCircle (c, 47, a), onCircle (c, major ? 53.0f : 49.0f, a)), major ? 1.55f : 1.0f);
        }
    const float trackWidth = small ? 2.0f : 3.0f;
    arc (g, c, r + 5, 137, 266, theme::knobTrack, trackWidth);
    if (sliderPos > 0)
        arc (g, c, r + 5, 137, sliderPos * 266, hot ? theme::emberHot : theme::ember, trackWidth);
    bevel (g, c, r, theme::knobRimLight, theme::knobRimDark, 67);
    disc (g, c, r - 1, theme::knobFace);
    if (! small)
    {
        g.setColour (theme::knobKnurl);
        for (int j = 0; j < 68; ++j)
        {
            const float a = 360.0f * (float) j / 68.0f;
            g.drawLine (juce::Line<float> (onCircle (c, r - 4, a), onCircle (c, r - 1, a)), 1.0f);
        }
    }
    bevel (g, c, r - 3, theme::knobCapLight, theme::knobCapDark, 59);
    bevel (g, c, r - 4, theme::knobTopLight, theme::knobTopDark, 75);
    g.setColour (theme::pale);
    g.drawLine (juce::Line<float> (onCircle (c, r * 0.48f, angle), onCircle (c, r - 4, angle)), small ? 2.0f : 3.0f);

    if (slider.hasKeyboardFocus (false)) // keyboard focus: thin ember ring outside the scale
    {
        g.setColour (theme::ember.withAlpha (0.7f));
        const float fr = small ? r + 8 : 55.0f;
        g.drawEllipse (c.x - fr, c.y - fr, 2 * fr, 2 * fr, 1.2f);
    }
}

void StrataLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float, float, juce::Slider::SliderStyle, juce::Slider& slider)
{
    const bool hot = slider.isMouseOverOrDragging() && slider.isEnabled();
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    if (slider.hasKeyboardFocus (false))
    {
        g.setColour (theme::ember.withAlpha (0.7f));
        g.drawRoundedRectangle (slider.getLocalBounds().toFloat().reduced (1.0f), 4.0f, 1.2f);
    }

    if (slider.getProperties().getWithDefault ("fader", false))
    {
        // EQ fader: scale ticks, slot, ember line from the centre, cap.
        const float cx = bounds.getCentreX();
        const float top = bounds.getY(), bottom = bounds.getBottom(), mid = bounds.getCentreY();
        for (int j = 0; j <= 12; ++j)
        {
            const float ty = top + (bottom - top) * (float) j / 12.0f;
            g.setColour (j == 6 ? theme::faderCentre : theme::line);
            g.drawLine (cx - 16, ty, cx + 16, ty, 1.0f);
        }
        drawBox (g, { cx - 4, top - 3, 8, bottom - top + 6 }, theme::faderSlot, theme::faderSlotEdge, 4);
        g.setColour (theme::ember);
        g.drawLine (cx, mid, cx, sliderPos, 3.0f);
        drawBox (g, { cx - 16, sliderPos - 13, 32, 26 }, theme::faderCap, hot ? theme::ember : theme::faderCapEdge);
        g.setColour (theme::ember);
        g.drawLine (cx - 15, sliderPos, cx + 15, sliderPos, 2.0f);
        return;
    }

    // Horizontal mix slider: grey track, ember fill, round thumb.
    const float cy = bounds.getCentreY();
    g.setColour (theme::sliderTrack);
    g.drawLine (bounds.getX(), cy, bounds.getRight(), cy, 4.0f);
    g.setColour (theme::ember);
    g.drawLine (bounds.getX(), cy, sliderPos, cy, 4.0f);
    disc (g, { sliderPos, cy }, 8, theme::ink);
    disc (g, { sliderPos, cy }, 6, hot ? theme::ember : theme::pale);
}

void StrataLookAndFeel::drawBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float radius)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void StrataLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool)
{
    const bool on = b.getToggleState();
    const bool focused = b.hasKeyboardFocus (false);
    drawBox (g, b.getLocalBounds().toFloat(),
             on ? theme::buttonFaceOn : highlighted ? theme::buttonFaceHot : theme::buttonFace,
             focused ? theme::ember : on ? theme::buttonEdgeOn : highlighted ? theme::buttonEdgeHot : theme::buttonEdge);
}

void StrataLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    auto area = b.getLocalBounds().reduced (2, 0);
    if (b.getProperties().getWithDefault ("power", false))
    {
        drawPowerIcon (g, { 18.0f, (float) b.getHeight() * 0.5f }, b.getToggleState() ? theme::ember : theme::dim);
        area.removeFromLeft (22);
    }
    g.setFont (theme::font (theme::buttonSize, true));
    g.setColour (b.getToggleState() ? theme::ember : theme::pale);
    g.drawFittedText (b.getButtonText(), area, juce::Justification::centred, 1);
}

void StrataLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    // Section power switch: square face with the power symbol.
    const bool on = b.getToggleState();
    drawBox (g, b.getLocalBounds().toFloat().reduced (2.0f), on ? theme::powerFaceOn : theme::coal,
             highlighted || b.hasKeyboardFocus (false) ? theme::ember : on ? theme::powerEdgeOn : theme::line);
    drawPowerIcon (g, b.getLocalBounds().toFloat().getCentre(), on ? theme::ember : theme::dim);
}

void StrataLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const bool hot = box.isMouseOver (true);
    drawBox (g, { 0, 0, (float) width, (float) height }, theme::selectorFace, hot ? theme::ember : theme::selectorEdge);
    if (box.getProperties().getWithDefault ("compact", false)) // small footer selector: no disc
    {
        drawChevron (g, { (float) width - 14.0f, (float) height * 0.5f }, theme::dim);
        return;
    }
    disc (g, { 21.0f, (float) height * 0.5f }, 3, theme::ember);
    drawChevron (g, { (float) width - 23.0f, (float) height * 0.5f }, theme::dim);
}

juce::Font StrataLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return theme::font (theme::selectorSize, true);
}

void StrataLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    if (box.getProperties().getWithDefault ("compact", false))
    {
        label.setBounds (6, 0, box.getWidth() - 28, box.getHeight());
        label.setFont (theme::font (theme::labelSize, true));
        return;
    }
    label.setBounds (34, 0, box.getWidth() - 70, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

juce::Font StrataLookAndFeel::getPopupMenuFont()
{
    return theme::font (theme::menuSize, true);
}

void StrataLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool mouseOver, bool dragging)
{
    g.setColour (mouseOver || dragging ? theme::ember : theme::line);
    for (int i = 1; i <= 3; ++i)
    {
        const float d = (float) i * 4.0f;
        g.drawLine ((float) w - d, (float) h - 2.0f, (float) w - 2.0f, (float) h - d, 1.0f);
    }
}

void StrataLookAndFeel::drawPowerIcon (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
{
    arc (g, c, 8, -53, 286, colour, 1.8f);
    g.setColour (colour);
    g.drawLine (c.x, c.y - 10, c.x, c.y, 2.0f);
}

void StrataLookAndFeel::drawChevron (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
{
    g.setColour (colour);
    g.drawLine (c.x - 5, c.y - 2, c.x, c.y + 3, 1.5f);
    g.drawLine (c.x, c.y + 3, c.x + 5, c.y - 2, 1.5f);
}

void StrataLookAndFeel::drawArrow (juce::Graphics& g, juce::Point<float> c, int d, juce::Colour colour)
{
    g.setColour (colour);
    g.drawLine (c.x - 3.0f * (float) d, c.y - 5, c.x + 2.0f * (float) d, c.y, 1.7f);
    g.drawLine (c.x + 2.0f * (float) d, c.y, c.x - 3.0f * (float) d, c.y + 5, 1.7f);
}
} // namespace strata
