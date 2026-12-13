#include "ui/SectionTabs.h"

#include "ui/StrataLookAndFeel.h"
#include "ui/Theme.h"

namespace strata
{
namespace
{
constexpr const char* tabNames[] = { "FX 1", "FX 2", "AMP", "CAB", "EQ", "FX 3" };
constexpr float tabWidth = (float) theme::width / 6.0f;
const juce::Rectangle<int> soloBadge { 105, 41, 64, 23 }; // 117 on the canvas
} // namespace

void drawSectionIcon (juce::Graphics& g, int id, juce::Point<float> c, juce::Colour colour)
{
    g.setColour (colour);
    auto l = [&] (float a, float b, float d, float e) { g.drawLine (c.x + a, c.y + b, c.x + d, c.y + e, 1.6f); };
    auto disc = [&] (float dx, float dy, float r) { g.fillEllipse (c.x + dx - r, c.y + dy - r, 2 * r, 2 * r); };
    auto ring = [&] (float r) { g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.5f); };
    switch (id)
    {
        case 0:
            for (int i = -2; i <= 2; i++)
            {
                const float k = i == 0 ? 10.0f : std::abs (i) == 1 ? 5.0f : 3.0f;
                l ((float) i * 4, -k, (float) i * 4, k);
            }
            break;
        case 1:
            l (-7, -10, 7, -10); l (-7, 10, 7, 10); l (-7, -10, -7, 10); l (7, -10, 7, 10);
            disc (0, 5, 2);
            for (int i = -1; i <= 1; i++) disc ((float) i * 4, -5, 1.2f);
            break;
        case 2:
            l (-11, -7, 11, -7); l (-11, -7, -11, 8); l (11, -7, 11, 8); l (-11, 8, 11, 8); l (-11, 1, 11, 1); l (-5, -10, 5, -10);
            for (int i = -1; i <= 1; i++) disc ((float) i * 5, 4.5f, 1);
            break;
        case 3:
            ring (10); ring (5); disc (0, 0, 2);
            break;
        case 4:
            for (int i = -1; i <= 1; i++)
            {
                l ((float) i * 7, -9, (float) i * 7, 9);
                disc ((float) i * 7, i == 0 ? -4.0f : 3.0f, 2.6f);
            }
            break;
        case 5:
            for (int i = 0; i < 3; i++)
            {
                juce::Path p;
                const float cx = c.x + (float) i * 6 - 7;
                p.addCentredArc (cx, c.y, 6, 6, 0, juce::degreesToRadians (15.0f), juce::degreesToRadians (165.0f), true);
                g.strokePath (p, juce::PathStrokeType (1.6f));
            }
            l (-10, -5, -10, 5);
            break;
        default:
            break;
    }
}

SectionTabs::SectionTabs (Bindings& b) : bindings (b)
{
    setTitle ("Sections");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
}

bool SectionTabs::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        const int next = juce::jlimit (0, 5, current + (key == juce::KeyPress::leftKey ? -1 : 1));
        if (onSelect) onSelect (next);
        return true;
    }
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        if (onToggle) onToggle (current); // keyboard counterpart of the right-click
        return true;
    }
    return false;
}

void SectionTabs::setActive (int index)
{
    current = index;
    repaint();
}

int SectionTabs::indexAt (juce::Point<int> p) const
{
    return juce::jlimit (0, 5, (int) ((float) p.x / tabWidth));
}

bool SectionTabs::soloBadgeAt (juce::Point<int> p) const
{
    return bindings.value (Solo) > 0.5f && current != 0 && soloBadge.contains (p);
}

void SectionTabs::paint (juce::Graphics& g)
{
    g.fillAll (theme::tabRow);
    g.setColour (theme::line);
    g.drawLine (0, 0.5f, (float) getWidth(), 0.5f, 1.0f);
    for (int i = 0; i < 6; ++i)
    {
        const float x = (float) i * tabWidth;
        const bool isActive = i == current;
        const bool on = bindings.value (sectionSwitch ((Section) (i + 1))) > 0.5f;
        if (isActive)
        {
            g.setGradientFill (juce::ColourGradient (theme::tabActiveTop, x, 1, theme::tabActiveBottom, x, 68, false));
            g.fillRect (x, 1.0f, tabWidth, 67.0f);
            g.setColour (theme::ember);
            g.fillRect (x, 66.0f, tabWidth, 3.0f);
        }
        else if (i == hover)
        {
            g.setColour (theme::tabHover);
            g.fillRect (x, 1.0f, tabWidth, 67.0f);
        }
        const auto colour = isActive ? theme::ember : on ? theme::pale : theme::tabOff;
        drawSectionIcon (g, i, { x + 56, 34 }, colour);
        g.setColour (colour);
        g.setFont (theme::font (theme::tabSize, true));
        g.drawText (tabNames[i], (int) (x + 78), 0, 62, 69, juce::Justification::centredLeft);
        if (! on)
        {
            g.setColour (theme::dim);
            g.drawLine (x + 48, 46, x + 68, 22, 1.8f);
        }
        if (i < 5)
            StrataLookAndFeel::drawArrow (g, { x + tabWidth - 4, 34 }, 1, theme::tabArrow);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (theme::ember.withAlpha (0.7f));
        g.drawRect (juce::Rectangle<float> ((float) current * tabWidth + 1, 2, tabWidth - 2, 63), 1.2f);
    }
    if (bindings.value (Solo) > 0.5f && current != 0)
    {
        StrataLookAndFeel::drawBox (g, soloBadge.toFloat(), theme::buttonFaceOn, theme::buttonEdgeOn);
        g.setColour (theme::ember);
        g.setFont (theme::font (theme::buttonSize, true));
        g.drawText ("DI SOLO", soloBadge, juce::Justification::centred);
    }
}

void SectionTabs::mouseMove (const juce::MouseEvent& e)
{
    const int h = indexAt (e.getPosition());
    if (h != hover)
    {
        hover = h;
        repaint();
    }
}

void SectionTabs::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    repaint();
}

void SectionTabs::mouseDown (const juce::MouseEvent& e)
{
    if (soloBadgeAt (e.getPosition()))
    {
        if (auto* p = bindings.parameters().getParameter (defs[Solo].id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (0.0f);
            p->endChangeGesture();
        }
        repaint();
        return;
    }
    const int index = indexAt (e.getPosition());
    if (e.mods.isPopupMenu())
    {
        if (onToggle) onToggle (index);
    }
    else if (onSelect)
    {
        onSelect (index);
    }
}
} // namespace strata
