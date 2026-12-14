#pragma once

#include "ui/Bindings.h"

namespace strata
{
// Slider that redraws when keyboard focus arrives or leaves, so the focus ring shows.
// Ctrl-click resets to the default value, as in the prototype.
class FocusSlider : public juce::Slider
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
        if (e.mods.isPopupMenu()) // right-click opens the editor's MIDI menu instead
            return;
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            juce::Slider::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            juce::Slider::mouseUp (e);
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
    void panel (int x, int y, int diameter, int w, juce::String name);
    int parameter() const { return param; }

    FocusSlider slider;

private:
    int param;
    bool small;
    int dial = 0;
    juce::String legend;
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

// Right-clicks do not press the button: the editor shows the MIDI menu for bound controls.
template <typename Base>
class LeftClickOnly : public Base
{
public:
    using Base::Base;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            Base::mouseDown (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            Base::mouseUp (e);
    }
};

// Plain push or toggle button with the prototype's face.
class FaceButton final : public LeftClickOnly<juce::TextButton>
{
public:
    explicit FaceButton (const juce::String& text) : LeftClickOnly<juce::TextButton> (text) {}
};

// Section power switch.
class PowerSwitch final : public LeftClickOnly<juce::ToggleButton>
{
};
} // namespace strata
