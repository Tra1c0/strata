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
    explicit StageBackdrop (juce::Image art);
    void paint (juce::Graphics&) override;

private:
    juce::Image art;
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
    void paintEqCurve (juce::Graphics&);
    juce::String noteText() const;

    int index;
    StrataProcessor& processor;
    Bindings& bindings;
    StageBackdrop backdrop;
    juce::ToggleButton power;
    juce::ComboBox selector;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Fader>> faders;
    std::unique_ptr<MixSlider> mixSlider;
    FaceButton solo { "DI SOLO" }, gate { "GATE ON" }, boost { "BOOST ON" }, loadIr { "LOAD IR" }, flatten { "FLATTEN EQ" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastNote;
    float dimmedAlpha = 1.0f;
};
} // namespace strata
