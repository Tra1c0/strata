#pragma once

#include "ui/Bindings.h"

namespace strata
{
// Slider that redraws when keyboard focus arrives or leaves, so the focus ring shows.
// Ctrl-click resets to the default value, as in the prototype.
class FocusSlider final : public juce::Slider
{
public:
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isCtrlDown() && isDoubleClickReturnEnabled())
        {
            setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
            return;
        }
        juce::Slider::mouseDown (e);
    }
    // The slider lays itself out with the look-and-feel it has when sized; redo it once it has a parent.
    void parentHierarchyChanged() override { resized(); }
};

// Rotary control with the parameter name and value under it (or a bare small knob).
class Knob final : public juce::Component
{
public:
    Knob (Bindings& bindings, int param, bool small = false);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    // Centre of the knob in parent coordinates.
    void placeAt (juce::Point<int> centre);

    FocusSlider slider;

private:
    int param;
    bool small;
};

// Vertical EQ fader with band name above and value below.
class Fader final : public juce::Component
{
public:
    Fader (Bindings& bindings, int param);

    void paint (juce::Graphics&) override;
    void resized() override;

    FocusSlider slider;

private:
    int param;
};

// Horizontal mix slider with a caption on the left and the value on the right.
class MixSlider final : public juce::Component
{
public:
    MixSlider (Bindings& bindings, int param, juce::String caption);

    void paint (juce::Graphics&) override;
    void resized() override;

    FocusSlider slider;

private:
    int param;
    juce::String caption;
};

// Plain push or toggle button with the prototype's face.
class FaceButton final : public juce::TextButton
{
public:
    explicit FaceButton (const juce::String& text) : juce::TextButton (text) {}
};
} // namespace strata
