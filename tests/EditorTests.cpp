#include "plugin/PluginEditor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace strata;

namespace
{
float valueOf (StrataProcessor& p, int param)
{
    return p.parameters().getRawParameterValue (defs[(size_t) param].id)->load();
}
} // namespace

TEST_CASE ("every parameter has exactly one control in the editor", "[editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    REQUIRE (editor.attachedParameterCount() == Count);
}

TEST_CASE ("sections can be shown and switched off from the tabs", "[editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.showSection (Section::Cab);
    REQUIRE (editor.currentSection() == Section::Cab);
    REQUIRE (valueOf (p, Head) == 1.0f);
    editor.toggleSection (Section::Amp);
    REQUIRE (valueOf (p, Head) == 0.0f);
    editor.toggleSection (Section::Amp);
    REQUIRE (valueOf (p, Head) == 1.0f);
}

TEST_CASE ("A/B compare keeps two separate sounds", "[editor][processor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    auto* gain = p.parameters().getParameter ("amp_gain");
    gain->setValueNotifyingHost (gain->convertTo0to1 (20.0f));
    p.selectSlot (1);
    REQUIRE (p.activeSlot() == 1);
    REQUIRE (valueOf (p, Gain) == Catch::Approx (20.0f).margin (1.0e-3));
    gain->setValueNotifyingHost (gain->convertTo0to1 (80.0f));
    p.selectSlot (0);
    REQUIRE (valueOf (p, Gain) == Catch::Approx (20.0f).margin (1.0e-3));
    p.selectSlot (1);
    REQUIRE (valueOf (p, Gain) == Catch::Approx (80.0f).margin (1.0e-3));
    p.copyToOtherSlot();
    p.selectSlot (0);
    REQUIRE (valueOf (p, Gain) == Catch::Approx (80.0f).margin (1.0e-3));
}

// Not run by default: renders every page to PNG for visual review.
// Run: StrataTests "[.snapshot]"  →  %TEMP%/strata-snapshots/
TEST_CASE ("render editor pages to images", "[.snapshot]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("strata-snapshots");
    dir.createDirectory();
    const char* names[] = { "1-fx1", "2-fx2", "3-amp", "4-cab", "5-eq", "6-fx3" };
    for (int i = 0; i < 6; ++i)
    {
        editor.showSection ((Section) (i + 1));
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (juce::String (names[i]) + ".png"));
        out.setPosition (0);
        out.truncate();
        REQUIRE (png.writeImageToStream (image, out));
    }
    editor.setSize (840, 515);
    juce::PNGImageFormat png;
    juce::FileOutputStream small (dir.getChildFile ("7-small-fx1.png"));
    small.setPosition (0);
    small.truncate();
    editor.showSection (Section::FX1);
    REQUIRE (png.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f), small));
}
