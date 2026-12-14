#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/Bindings.h"
#include "ui/Controls.h"

namespace strata
{
// Static left-hand backdrop of a page: gradient, field lines and the hardware picture.
class StageBackdrop final : public juce::Component
{
public:
    StageBackdrop (juce::Image art, juce::Rectangle<float> artBounds);
    void paint (juce::Graphics&) override;

private:
    juce::Image art;
    juce::Rectangle<float> artBounds;
};

// One section page: stage on the left (title, power switch, picture, selector),
// controls on the right, page-specific bottom row. Coordinates follow the base canvas.
class Page final : public juce::Component
{
public:
    Page (int index, StrataProcessor&, Bindings&);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;

    // Polled by the editor timer (texts that depend on values).
    void refresh();

private:
    void addKnobs (Bindings&, std::initializer_list<int> params);
    void addKnobsAt (Bindings&, std::initializer_list<std::pair<int, juce::Point<int>>> placed);
    void paintEqCurve (juce::Graphics&);
    juce::String noteText() const;
    void showCaptureMenu();
    void showCabView (int view);     // 0 = filters, 1 = slot A, 2 = slot B
    void chooseImpulse (int slot);
    // FX2, EQ and FX3 pages: buttons in the bottom row switch the right-hand grid between views.
    void addView (const juce::String& name, int width, std::vector<juce::Component*> members);
    void showView (int view);

    int index;
    StrataProcessor& processor;
    Bindings& bindings;
    StageBackdrop backdrop;
    juce::ToggleButton power;
    juce::ComboBox selector, targetSelector;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Fader>> faders;
    std::unique_ptr<MixSlider> mixSlider;
    FaceButton solo { "DI SOLO" }, gate { "GATE ON" }, boost { "BOOST ON" }, loadIr { "LOAD IR" }, flatten { "FLATTEN EQ" },
               useCab { "USE CAB" }, captureMenu { "LOAD CAPTURE" };
    // Cab page: the right-hand grid shows the filters or one impulse slot.
    struct CabSlotControls
    {
        std::vector<Knob*> knobs;
        FaceButton on { "SLOT ON" }, phase { "PHASE NORMAL" }, load { "LOAD IR" }, remove { "REMOVE IR" };
    };
    CabSlotControls cabSlots[2];
    std::vector<Knob*> filterKnobs;
    FaceButton viewButtons[3] { FaceButton ("FILTERS"), FaceButton ("SLOT A"), FaceButton ("SLOT B") };
    juce::ComboBox sourceB;
    int cabView = 0;
    struct PageView
    {
        explicit PageView (const juce::String& name) : button (name) {}
        FaceButton button;
        std::vector<juce::Component*> members;
    };
    std::vector<std::unique_ptr<PageView>> views;
    int view = 0;
    FaceButton compOn { "COMP ON" }, gateKey { "KEY GUITAR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastNote;
    float dimmedAlpha = 1.0f;
    int lastTarget = -1;
};
} // namespace strata
