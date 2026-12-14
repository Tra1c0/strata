#include "ui/StrataLookAndFeel.h"

#include "ui/Theme.h"
#include "ui/Hardware.h"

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
    const float r = small ? 19.f : std::min ((float) width, (float) height) * .354f;
    if (! small)
    {
        const auto scale = r / 37.f;
        g.addTransform (juce::AffineTransform::scale (scale, scale, c.x, c.y));
    }
    const float radius = small ? r : 37.f;
    const float angle = 137.0f + 266.0f * sliderPos;

    for (int i = 0; i < 5; ++i)
        disc (g, c.translated (1, 5), radius + (float) i + 2, juce::Colours::black.withAlpha (.12f));
    disc (g, c.translated (0, 3), radius + 2, theme::knobShadowNear);
    if (! small)
        for (int i = 0; i <= 30; ++i)
        {
            const float a = 137.0f + 266.0f * (float) i / 30.0f;
            const bool major = i % 5 == 0;
            g.setColour (major ? theme::pale.withAlpha (.84f) : theme::pale.withAlpha (.42f));
            g.drawLine (juce::Line<float> (onCircle (c, 47, a), onCircle (c, major ? 53.0f : 49.0f, a)), major ? 1.55f : 1.0f);
        }
    const float trackWidth = small ? 2.0f : 4.0f;
    arc (g, c, radius + 5, 137, 266, theme::knobTrack, trackWidth);
    if (sliderPos > 0)
        arc (g, c, radius + 5, 137, sliderPos * 266, hot ? theme::emberHot : theme::ember, trackWidth);
    hardware::chrome (g, c.x, c.y, radius);
    disc (g, c, radius - 1, theme::knobFace);
    if (! small)
    {
        g.setColour (hardware::hex (0x68696a));
        for (int j = 0; j < 68; ++j)
        {
            const float a = 360.0f * (float) j / 68.0f;
            g.drawLine (juce::Line<float> (onCircle (c, radius - 6, a), onCircle (c, radius - 1, a)), 1.0f);
        }
    }
    hardware::chrome (g, c.x, c.y, radius - 5, true);
    bevel (g, c, radius - 6, hardware::hex (0x505257), hardware::hex (0x111215), 68);
    if (! small)
    {
        for (int j = 0; j < 11; ++j)
        {
            const float size = 8.f + (float) j * 2;
            g.setColour (juce::Colours::white.withAlpha (.055f));
            g.drawEllipse (c.x - size, c.y - size, 2 * size, 2 * size, .7f);
        }
    }
    g.setColour (theme::pale);
    g.drawLine (juce::Line<float> (onCircle (c, radius * 0.37f, angle), onCircle (c, radius - 6, angle)), small ? 2.0f : 4.0f);

    if (slider.hasKeyboardFocus (false)) // keyboard focus: thin ember ring outside the scale
    {
        g.setColour (theme::ember.withAlpha (0.7f));
        const float fr = small ? radius + 8 : 55.0f;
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
        using namespace hardware;
        const float cx = bounds.getCentreX(), mid = bounds.getCentreY();
        const auto accent = slider.getProperties().getWithDefault ("linked", false) ? theme::live : theme::ember;
        const float w = std::min (21.f, (float) width - 3);
        for (int j = 0; j <= 12; ++j)
        {
            const float y0 = bounds.getY() + bounds.getHeight() * (float) j / 12;
            g.setColour (j == 6 ? theme::faderCentre : theme::line);
            g.drawLine (cx - w * .5f, y0, cx + w * .5f, y0, 1.0f);
        }
        drawBox (g, { cx - 3, bounds.getY() - 3, 6, bounds.getHeight() + 6 }, theme::faderSlot, theme::faderSlotEdge, 3);
        g.setColour (accent);
        g.drawLine (cx, mid, cx, sliderPos, 2.4f);
        const Rect cap { cx - w * .5f, sliderPos - 8, w, 16 };
        fill (g, cap.translated (0, 2), hex (0x060607), 3);
        fade (g, cap, hex (0x67696d), hex (0x212329), 2);
        fill (g, cap.withHeight (1), hot ? theme::pale : hex (0x85878a));
        fill (g, cap.reduced (1, 7), accent);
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

void StrataLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    if (b.getProperties().getWithDefault ("stomp", false))
    {
        using namespace hardware;
        const auto cx = (float) b.getWidth() * .5f, cy = 44.f;
        const bool active = b.getToggleState();
        lamp (g, cx, 8, active, theme::ember);
        circle (g, cx, cy + 5, 23, juce::Colours::black.withAlpha (.34f));
        circle (g, cx, cy, 22, hex (0x151617));
        chrome (g, cx, cy, 21);
        circle (g, cx, cy, 18, hex (0x33363a));
        chrome (g, cx, cy, 16, true);
        circle (g, cx, cy + 1, 13, hex (0x1c1c1d));
        chrome (g, cx, cy + (down ? 2.f : -1.f), 12);
        chrome (g, cx, cy + (down ? 2.f : -2.f), 10, true);
        if (highlighted || b.hasKeyboardFocus (false))
        {
            g.setColour (theme::emberHot); g.drawEllipse (cx - 23, cy - 23, 46, 46, 1.5f);
        }
        return;
    }
    const bool on = b.getToggleState();
    const bool focused = b.hasKeyboardFocus (false);
    drawBox (g, b.getLocalBounds().toFloat(),
             on ? theme::buttonFaceOn : highlighted ? theme::buttonFaceHot : theme::buttonFace,
             focused ? theme::ember : on ? theme::buttonEdgeOn : highlighted ? theme::buttonEdgeHot : theme::buttonEdge);
}

void StrataLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    if (b.getProperties().getWithDefault ("stomp", false)) return;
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
    if (b.getProperties().getWithDefault ("rocker", false))
    {
        using namespace hardware;
        const bool on = b.getToggleState();
        const auto r = b.getLocalBounds().toFloat().reduced (3);
        drawBox (g, r, hex (0x050607), highlighted || b.hasKeyboardFocus (false) ? theme::pale : hex (0x767678));
        fade (g, r.reduced (5), on ? hex (0xa9200a) : hex (0x5d2218), on ? hex (0xff6935) : hex (0x2d0b08), 3);
        text (g, "I", r.withHeight (r.getHeight() * .5f), 13, theme::pale);
        text (g, "O", r.withTrimmedTop (r.getHeight() * .5f), 10, theme::pale);
        return;
    }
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
