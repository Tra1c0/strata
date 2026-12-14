#pragma once

#include "ui/Bindings.h"

namespace strata
{
// Slider that redraws when keyboard focus arrives or leaves, so the focus ring shows.
// Ctrl-click or Alt-click resets to the default value, as does a double-click.
// Every reset and arrow-key step is wrapped as a drag, so the host sees a gesture
// and the undo history records one step.
class FocusSlider : public juce::Slider
{
public:
    void focusGained (FocusChangeType) override { repaintWithFrame(); }
    void focusLost (FocusChangeType) override { repaintWithFrame(); }
    // True while a double-click or Ctrl-click sets the default value.
    bool isResetting() const { return resetting; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const juce::ScopedValueSetter<bool> scope (resetting, true);
        juce::Slider::mouseDoubleClick (e);
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        const bool arrow = key == juce::KeyPress::upKey || key == juce::KeyPress::downKey
                        || key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey;
        if (! arrow || key.getModifiers().isAnyModifierKeyDown() || isMouseButtonDown())
            return juce::Slider::keyPressed (key); // a mouse drag already owns the gesture
        const ScopedDragNotification drag (*this);
        return juce::Slider::keyPressed (key);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        // Ctrl-click (as in the prototype) and Alt-click (JUCE's own shortcut) reset through here,
        // so they count as a reset and form one gesture.
        if ((e.mods.isCtrlDown() || e.mods.isAltDown()) && isDoubleClickReturnEnabled())
        {
            const juce::ScopedValueSetter<bool> scope (resetting, true);
            const ScopedDragNotification drag (*this);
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

private:
    // A Knob or MixSlider draws its caption in the focus colour, so the parent repaints too.
    void repaintWithFrame()
    {
        repaint();
        if (auto* parent = getParentComponent()) parent->repaint();
    }
    bool resetting = false;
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
