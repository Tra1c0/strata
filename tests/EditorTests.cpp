#include "plugin/PluginEditor.h"
#include "plugin/PresetLibrary.h"
#include "TestEnv.h"
#include "core/Presets.h"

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

TEST_CASE ("editor opens at the remembered size", "[editor][review]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    {
        StrataEditor editor (p);
        REQUIRE (editor.getWidth() == 1120);
        REQUIRE (editor.getHeight() == 686);
        editor.setSize (1456, 892);
    }
    StrataEditor reopened (p);
    REQUIRE (reopened.getWidth() == 1456);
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
    auto shot = [&] (const juce::String& name)
    {
        juce::PNGImageFormat format;
        juce::FileOutputStream out (dir.getChildFile (name + ".png"));
        out.setPosition (0);
        out.truncate();
        editor.repaint();
        REQUIRE (format.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f), out));
    };
    auto set = [&] (int param, float value)
    {
        auto* prm = p.parameters().getParameter (defs[(size_t) param].id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    // States: solo badge on another page, a switched-off section, pedal off.
    set (Solo, 1);
    editor.showSection (Section::Amp);
    shot ("8-amp-solo");
    set (Solo, 0);
    set (Head, 0);
    editor.refreshFromState(); // normally the editor timer applies the dimming
    shot ("9-amp-off");
    set (Head, 1);
    set (Boost, 0);
    editor.showSection (Section::FX2);
    shot ("10-fx2-boost-off");

    editor.setSize (840, 515);
    juce::PNGImageFormat png;
    juce::FileOutputStream small (dir.getChildFile ("7-small-fx1.png"));
    small.setPosition (0);
    small.truncate();
    editor.showSection (Section::FX1);
    REQUIRE (png.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f), small));
}

TEST_CASE ("amp page offers capture loading", "[editor][capture]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.showSection (Section::Amp);
    std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component*
    {
        if (c.getComponentID() == "captureMenu")
            return &c;
        for (auto* child : c.getChildren())
            if (auto* hit = find (*child))
                return hit;
        return nullptr;
    };
    auto* button = find (editor);
    REQUIRE (button != nullptr);
    REQUIRE (button->isVisible());
    juce::String error;
    REQUIRE (p.loadCapture (juce::File (juce::String (STRATA_NAM_EXAMPLES)).getChildFile ("lstm.nam"), error));
    REQUIRE (p.captureName() == "Test LSTM");
}

// Writes page pictures for a visual check: StrataTests "[.snapshot]" (needs STRATA_SNAPSHOT_DIR).
TEST_CASE ("page snapshots", "[.snapshot]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::SystemStats::getEnvironmentVariable ("STRATA_SNAPSHOT_DIR", {});
    REQUIRE (dir.isNotEmpty());
    StrataProcessor p;
    StrataEditor editor (p);
    juce::String error;
    auto text = juce::File (juce::String (STRATA_NAM_EXAMPLES)).getChildFile ("lstm.nam").loadFileAsString();
    text = text.replace ("\"gear_type\": \"amp\"", "\"gear_type\": \"full-rig\"");
    REQUIRE (p.loadCaptureText (text, "lstm.nam", error));
    for (auto s : { Section::Amp, Section::Cab })
    {
        editor.showSection (s);
        editor.refreshFromState();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::FileOutputStream out (juce::File (dir).getChildFile (s == Section::Amp ? "amp.png" : "cab.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
    // Impulse slot views, slot B with a user impulse.
    std::vector<float> ir (2000);
    for (size_t i = 0; i < ir.size(); ++i)
        ir[i] = std::exp (-0.004f * (float) i) * ((i * 31) % 7 < 3 ? 0.5f : -0.4f);
    REQUIRE (p.loadImpulseSamples (1, ir, 48000, "My room mic, far.wav", error));
    for (int v = 0; v < 3; ++v)
    {
        std::function<juce::Button* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Button*
        {
            for (auto* d : c.getChildren())
            {
                if (auto* b = dynamic_cast<juce::Button*> (d); b != nullptr && b->getComponentID() == "cabView" + juce::String (v))
                    return b;
                if (auto* b = find (*d))
                    return b;
            }
            return nullptr;
        };
        auto* button = find (editor);
        REQUIRE (button != nullptr);
        button->onClick(); // triggerClick() is asynchronous
        editor.refreshFromState();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::FileOutputStream out (juce::File (dir).getChildFile ("cab-view" + juce::String (v) + ".png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
    // Preset explorer with two own presets.
    {
        const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("strata-snapshot-presets");
        presetDir.deleteRecursively();
        presetDir.createDirectory();
        setTestEnv ("STRATA_PRESET_DIR", presetDir.getFullPathName().toRawUTF8());
        juce::String saveError;
        REQUIRE (p.savePresetFile (presetFileFor (presetDir, "Djent/Tight Eight"), saveError));
        REQUIRE (p.savePresetFile (presetFileFor (presetDir, "Clean Room"), saveError));
        editor.showPresetBrowser (true);
        REQUIRE (editor.presetBrowser().visibleRows() == ProgramCount + 2);
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::FileOutputStream out (juce::File (dir).getChildFile ("presets.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        editor.showPresetBrowser (false);
        setTestEnv ("STRATA_PRESET_DIR", "");
        presetDir.deleteRecursively();
    }
    // Second views of FX2, EQ and FX3.
    const std::pair<Section, const char*> second[] = { { Section::FX2, "fx2View1" }, { Section::EQ, "eqView1" },
                                                       { Section::FX3, "postView1" } };
    for (const auto& [section, id] : second)
    {
        editor.showSection (section);
        std::function<juce::Button* (juce::Component&)> find = [&, id = juce::String (id)] (juce::Component& c) -> juce::Button*
        {
            for (auto* d : c.getChildren())
            {
                if (auto* b = dynamic_cast<juce::Button*> (d); b != nullptr && b->getComponentID() == id)
                    return b;
                if (auto* b = find (*d))
                    return b;
            }
            return nullptr;
        };
        auto* button = find (editor);
        REQUIRE (button != nullptr);
        button->onClick();
        editor.refreshFromState();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::FileOutputStream out (juce::File (dir).getChildFile (juce::String (id) + ".png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
}
