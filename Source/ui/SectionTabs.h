#pragma once

#include "ui/Bindings.h"

namespace strata
{
// The row of six section tabs. Click selects a page, right-click switches the section on or off.
class SectionTabs final : public juce::Component
{
public:
    explicit SectionTabs (Bindings&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    void setActive (int index);
    int active() const { return current; }

    std::function<void (int index)> onSelect;
    std::function<void (int index)> onToggle;

private:
    int indexAt (juce::Point<int>) const;
    bool soloBadgeAt (juce::Point<int>) const;

    Bindings& bindings;
    int current = 0, hover = -1;
};

// Draws one of the six section symbols centred on `c`.
void drawSectionIcon (juce::Graphics&, int index, juce::Point<float> c, juce::Colour);
} // namespace strata
