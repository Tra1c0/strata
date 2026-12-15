#include "plugin/PluginEditor.h"
#include "plugin/PresetLibrary.h"
#include "TestEnv.h"
#include "core/Presets.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace strata;

namespace
{
juce::Component* locate (juce::Component& parent, const juce::String& id)
{
    if (parent.getComponentID() == id) return &parent;
    for (auto* child : parent.getChildren())
        if (auto* found = locate (*child, id)) return found;
    return nullptr;
}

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
        editor.refreshFromState();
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

    editor.showSection (Section::EQ);
    const float example[] { -5, -4, -3, -2, 0, 1, 2, 2, 1, 0, -.5f, -1.5f, -2.5f, -2, -1, 0,
                            .5f, 1, 2, 2.5f, 2, 1.5f, 1, 0, -1, -2, -2.5f, -2, -1, -2, -4 };
    for (int i = FineFirst; i <= FineLast; ++i) set (i, example[i - FineFirst]);
    set (Chug, 3.5f);
    for (auto id : { "eqGroup1", "eqGroup3" })
    {
        auto* hit = dynamic_cast<juce::Button*> (locate (editor, id));
        REQUIRE (hit != nullptr);
        hit->setToggleState (true, juce::sendNotificationSync);
    }
    shot ("11-eq-linked");
    for (int i = 0; i < 3; ++i)
    {
        p.setCurrentProgram (7 + i);
        editor.showSection (Section::Amp);
        editor.refreshFromState();
        shot ("12-head-" + juce::String (i));
    }
    editor.showSection (Section::Cab);
    auto* slot = dynamic_cast<juce::Button*> (locate (editor, "cabView1"));
    REQUIRE (slot != nullptr);
    slot->onClick();
    editor.refreshFromState();
    shot ("13-ir-mixer");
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
    // Both pedalboards now show every pedal together. Also exercise the mix switch and the broad EQ.
    const std::pair<Section, const char*> second[] = { { Section::EQ, "eqView1" },
                                                       { Section::FX3, "doubler_switch" } };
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

namespace
{
void dragControl (juce::Component& control, juce::Point<float> start, juce::Point<float> end)
{
    const auto now = juce::Time::getCurrentTime();
    auto event = [&] (juce::Point<float> p, bool down, bool moved)
    {
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p,
                                 juce::ModifierKeys (down ? juce::ModifierKeys::leftButtonModifier : 0),
                                 0, 0, 0, 0, 0, &control, &control, now, start, now, 1, moved);
    };
    control.mouseDown (event (start, true, false));
    control.mouseDrag (event (end, true, true));
    control.mouseUp (event (end, false, true));
}
}

TEST_CASE ("EQ groups, keyboard, fader and graph write to real host parameters", "[editor][eq31]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.showSection (Section::EQ);
    auto button = [&] (const char* id)
    {
        auto* b = dynamic_cast<juce::Button*> (locate (editor, id));
        REQUIRE (b != nullptr);
        return b;
    };
    for (auto id : { "eqGroup1", "eqGroup3" })
        button (id)->setToggleState (true, juce::sendNotificationSync);
    button ("eqStep2")->onClick();
    p.handleUpdateNowIfNeeded();
    for (size_t i = 0; i < thirdOctaves.size(); ++i)
    {
        const double f = thirdOctaves[i];
        const bool linked = (f >= 63 && f < 200) || (f >= 1000 && f < 5000);
        REQUIRE (valueOf (p, FineFirst + (int) i) == Catch::Approx (linked ? .1 : .0).margin (1.e-4));
    }
    p.undo();
    REQUIRE (std::abs (valueOf (p, FineFirst + 6)) < 1.e-5f);
    REQUIRE (std::abs (valueOf (p, FineFirst + 18)) < 1.e-5f);
    p.redo();
    auto* fader = locate (editor, "eq31_80");
    REQUIRE (fader != nullptr);
    REQUIRE (fader->keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    REQUIRE (valueOf (p, FineFirst + 18) == Catch::Approx (.2).margin (1.e-4));
    dragControl (*fader, { 16, 56 }, { 16, 40 });
    REQUIRE (valueOf (p, FineFirst + 6) > 2.f);
    REQUIRE (valueOf (p, FineFirst + 18) == Catch::Approx (valueOf (p, FineFirst + 6)).margin (1.e-4));
    dragControl (*fader->getParentComponent(), { 65, 138 }, { 65, 118 });
    REQUIRE (valueOf (p, FineFirst) == Catch::Approx (4.0).margin (1.e-4));
    button ("eqFlat")->onClick();
    for (int i = FineFirst; i <= FineLast; ++i) REQUIRE (std::abs (valueOf (p, i)) < 1.e-5f);
    REQUIRE (valueOf (p, Band1) == Catch::Approx (defs[Band1].def));
    button ("eqView1")->onClick();
    REQUIRE_FALSE (fader->isVisible());
    REQUIRE (locate (editor, "eq_80")->isVisible());
    p.parameters().getParameter ("eq_chug")->setValueNotifyingHost (.5f);
    button ("eqReset")->onClick();
    for (int i = Band1; i <= Chug; ++i) REQUIRE (std::abs (valueOf (p, i)) < 1.e-5f);
}

TEST_CASE ("hardware controls change attached parameters and recall a post mix", "[editor][hardware]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.showSection (Section::FX2);
    auto* comp = dynamic_cast<juce::Button*> (locate (editor, "comp_on_switch"));
    REQUIRE (comp != nullptr);
    comp->setToggleState (true, juce::sendNotificationSync);
    REQUIRE (valueOf (p, CompOn) > .5f);
    for (auto id : { Drive, Gain, CabALevel, Body, TimeMs })
    {
        editor.showSection (sectionOf (id));
        if (id == CabALevel)
        {
            auto* open = dynamic_cast<juce::Button*> (locate (editor, "cabView1"));
            REQUIRE (open != nullptr);
            open->onClick();
        }
        const auto initial = valueOf (p, id);
        auto* knob = locate (editor, defs[id].id);
        REQUIRE (knob != nullptr);
        const auto centre = knob->getLocalBounds().toFloat().getCentre();
        dragControl (*knob, centre, centre.translated (0, -23));
        REQUIRE (valueOf (p, id) > initial);
    }
    editor.showSection (Section::Cab);
    auto* key = dynamic_cast<juce::Button*> (locate (editor, "cabView0"));
    REQUIRE (key != nullptr);
    key->onClick();
    const auto initial = valueOf (p, Focus);
    dragControl (*key->getParentComponent(), { 504, 266 }, { 524, 266 });
    REQUIRE (valueOf (p, Focus) == Catch::Approx (initial + 33).margin (.001));
    editor.showSection (Section::FX3);
    auto* sw = dynamic_cast<juce::Button*> (locate (editor, "doubler_switch"));
    REQUIRE (sw != nullptr);
    p.parameters().getParameter ("doubler")->setValueNotifyingHost (.39f);
    sw->onClick();
    REQUIRE (std::abs (valueOf (p, Doubler)) < 1.e-5f);
    sw->onClick();
    REQUIRE (valueOf (p, Doubler) == Catch::Approx (39.0).margin (1.e-4));
}

TEST_CASE ("fine EQ survives project reload and old projects start flat", "[processor][eq31]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    for (int i = FineFirst; i <= FineLast; ++i)
        p.parameters().getParameter (defs[(size_t) i].id)->setValueNotifyingHost (.75f);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setCurrentProgram (1);
    p.setStateInformation (state.getData(), (int) state.getSize());
    for (int i = FineFirst; i <= FineLast; ++i)
        REQUIRE (valueOf (p, i) == Catch::Approx (6.0).margin (1.e-4));
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto root = juce::ValueTree::fromXml (*xml);
    auto params = root.getChildWithName (p.parameters().state.getType());
    for (int i = FineFirst; i <= FineLast; ++i)
        params.removeChild (params.getChildWithProperty ("id", defs[(size_t) i].id), nullptr);
    for (auto id : { "cab_gen2", "amp_resonance", "amp_gen2", "amp_impact", "amp_damping", "di_touch" })
        params.removeChild (params.getChildWithProperty ("id", id), nullptr);
    REQUIRE (params.getNumChildren() == FineFirst);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*root.createXml(), old);
    p.setStateInformation (old.getData(), (int) old.getSize());
    REQUIRE (valueOf (p, Band1) == Catch::Approx (defs[Band1].def));
    for (int i = FineFirst; i <= FineLast; ++i) REQUIRE (std::abs (valueOf (p, i)) < 1.e-5f);
}

TEST_CASE ("Touch is bound to the FX1 knob and resets on pre-Touch presets", "[editor][touch]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.showSection (Section::FX1);
    auto* slider = dynamic_cast<juce::Slider*> (locate (editor, "di_touch"));
    REQUIRE (slider != nullptr);
    slider->setValue (72.0, juce::sendNotificationSync);
    REQUIRE (valueOf (p, Touch) == Catch::Approx (72.0));
    juce::MemoryBlock state;
    p.getStateInformation (state);
    slider->setValue (10.0, juce::sendNotificationSync);
    p.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (valueOf (p, Touch) == Catch::Approx (72.0));
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto root = juce::ValueTree::fromXml (*xml);
    auto params = root.getChildWithName (p.parameters().state.getType());
    for (auto id : { "cab_gen2", "amp_resonance", "amp_gen2", "amp_impact", "amp_damping", "di_touch" })
        params.removeChild (params.getChildWithProperty ("id", id), nullptr);
    REQUIRE (params.getNumChildren() == 112);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*root.createXml(), old);
    REQUIRE (p.loadPreset (old.getData(), (int) old.getSize()));
    REQUIRE (valueOf (p, Touch) == 0.0f);
}

TEST_CASE ("Gen 2 knobs round-trip and are off when loading a 0.4.3 state", "[editor][gen2]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    p.setCurrentProgram (7);
    editor.showSection (Section::Amp);
    editor.refreshFromState();
    REQUIRE (locate (editor, "checkInput") != nullptr);
    for (int id : { AmpGen2, AmpDamping, AmpImpact, AmpResonance, CabGen2 })
        REQUIRE (locate (editor, defs[(size_t) id].id) != nullptr);
    p.parameters().getParameter ("amp_resonance")->setValueNotifyingHost (.875f);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setCurrentProgram (0);
    REQUIRE (valueOf (p, AmpGen2) == 0);
    p.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (valueOf (p, AmpGen2) == 1);
    REQUIRE (valueOf (p, AmpResonance) == Catch::Approx (6.0));
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto root = juce::ValueTree::fromXml (*xml);
    root.setProperty ("program", 0, nullptr);
    auto params = root.getChildWithName (p.parameters().state.getType());
    for (int i = AmpDamping; i < Count; ++i)
        params.removeChild (params.getChildWithProperty ("id", defs[(size_t) i].id), nullptr);
    REQUIRE (params.getNumChildren() == 113);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*root.createXml(), old);
    REQUIRE (p.loadPreset (old.getData(), (int) old.getSize()));
    for (int i = AmpDamping; i < Count; ++i) REQUIRE (valueOf (p, i) == 0.f);
}

TEST_CASE ("Head shortcuts and both cabinet views use the original controls", "[editor][hardware]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    p.setCurrentProgram (7);
    editor.showSection (Section::Amp);
    editor.refreshFromState();
    auto key = [&] (const juce::String& id)
    {
        auto* button = dynamic_cast<juce::Button*> (locate (editor, id));
        REQUIRE (button != nullptr);
        return button;
    };
    for (int j : { 1, 2, 0 })
    {
        auto* hit = key ("headChoice" + juce::String (j));
        hit->onClick();
        REQUIRE (hit->getToggleState());
        REQUIRE (valueOf (p, Model) == Catch::Approx (j));
        REQUIRE (valueOf (p, AmpGen2) > .5f);
        REQUIRE (valueOf (p, Gain) == Catch::Approx (45).margin (.01));
    }
    editor.showSection (Section::Cab);
    auto* mic = key ("cabView0");
    for (int id : { CabALevel, CabBLevel })
    {
        mic->onClick();
        auto* dial = locate (editor, defs[(size_t) id].id);
        REQUIRE (dial != nullptr);
        REQUIRE_FALSE (dial->getParentComponent()->isVisible());
        const float x = id == CabALevel ? 190.f : 910.f;
        dragControl (*mic->getParentComponent(), {x,155}, {x,155});
        REQUIRE (key (id == CabALevel ? "cabView1" : "cabView2")->getToggleState());
        REQUIRE (dial->getParentComponent()->isVisible());
        const auto before = valueOf (p, id);
        auto c = dial->getLocalBounds().toFloat().getCentre();
        dragControl (*dial,c,c.translated (0,-21));
        REQUIRE (valueOf (p, id) > before);
    }
    REQUIRE (editor.attachedParameterCount() == Count);
}

TEST_CASE ("Active panel controls can be hit at their centre at three scales", "[editor][hardware]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    StrataEditor editor (p);
    editor.setVisible (true);
    for (int w : {840,1120,2240})
    {
        editor.setSize (w, juce::roundToInt (686.f * (float) w / 1120.f));
        for (int page = 1; page <= 6; ++page)
        {
            editor.showSection ((Section) page);
            editor.refreshFromState();
            for (int mode : { 0,1 })
            {
                if (mode && page != 4 && page != 5) continue;
                if (page == 4 || page == 5)
                {
                    auto* view = dynamic_cast<juce::Button*> (locate (editor,
                        juce::String (page == 4 ? "cabView" : "eqView") + juce::String (mode)));
                    REQUIRE (view != nullptr);
                    view->onClick();
                }
                int hits = 0;
                std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
                {
                    if (! c.isVisible()) return;
                    if (dynamic_cast<juce::Slider*> (&c) || dynamic_cast<juce::ComboBox*> (&c) || dynamic_cast<juce::Button*> (&c))
                    {
                        const auto pt = editor.getLocalPoint (&c, c.getLocalBounds().getCentre());
                        if (pt.y < w*145/1120 || pt.y >= w*607/1120) return;
                        auto* hit = editor.getComponentAt (pt);
                        INFO (w << " page " << page << " at " << pt.x << " / " << pt.y);
                        REQUIRE ((hit == &c || c.isParentOf (hit)));
                        ++hits;
                        return;
                    }
                    for (auto* child : c.getChildren()) visit (*child);
                };
                for (auto* child : editor.getChildren()) visit (*child);
                REQUIRE (hits >= 7);
            }
        }
    }
}
