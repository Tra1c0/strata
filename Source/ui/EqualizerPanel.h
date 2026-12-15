#pragma once

#include "ui/Controls.h"
#include "ui/Hardware.h"
#include "ui/Tooltips.h"
#include "eq/GraphicBank.h"

namespace strata
{
class EqualizerPanel final : public juce::Component
{
    class Strip final : public FocusSlider
    {
    public:
        std::function<void (float)> nudge;
        std::function<void()> select;
        void focusGained (FocusChangeType type) override { FocusSlider::focusGained (type); select(); }
        void mouseDown (const juce::MouseEvent& e) override { select(); FocusSlider::mouseDown (e); }
        bool keyPressed (const juce::KeyPress& key) override
        {
            const bool more = key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey;
            if (more || key == juce::KeyPress::leftKey || key == juce::KeyPress::downKey)
            {
                nudge (more ? 0.1f : -0.1f);
                return true;
            }
            return FocusSlider::keyPressed (key);
        }
    };
    Bindings& bindings;
    std::array<Strip, 39> strips;
    FaceButton fine { "31 FINE" }, broad { "8 BROAD" }, flat { "FLAT BANK" }, all { "RESET EQ" };
    FaceButton groups[5] { FaceButton ("SUB"), FaceButton ("CHUG / THUMP"), FaceButton ("BOX / MUD"),
                           FaceButton ("DJENT BITE / ATTACK"), FaceButton ("AIR / EDGE") };
    FaceButton steps[4] { FaceButton ("-1"), FaceButton ("-0.1"), FaceButton ("+0.1"), FaceButton ("+1") };
    FaceButton clear { "UNLINK" };
    Knob chug, frequency;
    bool precision = true;
    int selected = 18, moving = -1;
    double rate = 48000;
    std::array<bool, 39> linked {}, editing {};
    std::array<float, 39> origin {};
    float graphY = 0;
    bool tracking = false;
    static constexpr int x0 = 65, span = 990;
    static constexpr int pid (int i) { return i < 31 ? FineFirst + i : Band1 + i - 31; }
    static double hz (int i) { return i < 31 ? thirdOctaves[(size_t) i] : broadCentres[(size_t) (i - 31)]; }
    static int xp (int i) { return i < 31 ? x0 + i * 33 : x0 + 61 + (i - 31) * 124; }
    int first() const { return precision ? 0 : 31; }
    int end() const { return precision ? 31 : 39; }
    bool usable (int i) const { return hz (i) < rate * .5; }
    auto* param (int i) { return bindings.parameters().getParameter (defs[(size_t) pid (i)].id); }
    static int group (int i)
    {
        const auto f = hz (i);
        return f < 63 ? 0 : f < 200 ? 1 : f < 1000 ? 2 : f < 5000 ? 3 : 4;
    }
    static juce::String label (double f)
    {
        if (f < 1000) return juce::String (f, f == 31.5 ? 1 : 0);
        return juce::String (f / 1000.0, std::fmod (f, 1000.) == 0 ? 0 : std::fmod (f, 100.) == 0 ? 1 : 2) + "k";
    }
    void select (int i)
    {
        if (selected != i) { selected = i; repaint(); }
    }
    void updateLinks()
    {
        for (int i = 0; i < 39; ++i)
        {
            linked[(size_t) i] = i >= first() && i < end() && usable (i) && groups[group (i)].getToggleState();
            auto& s = strips[(size_t) i];
            s.getProperties().set ("linked", linked[(size_t) i]);
            s.repaint();
        }
        repaint();
    }
    void unlink()
    {
        for (auto& b : groups) b.setToggleState (false, juce::dontSendNotification);
        updateLinks();
    }
    void bank (bool isFine)
    {
        precision = isFine;
        selected = isFine ? 18 : 35;
        fine.setToggleState (precision, juce::dontSendNotification);
        broad.setToggleState (! precision, juce::dontSendNotification);
        for (int i = 0; i < 39; ++i)
            strips[(size_t) i].setVisible (i >= first() && i < end());
        for (int k = 0; k < 5; ++k)
        {
            int left = -1, right = 0;
            for (int i = first(); i < end(); ++i)
                if (group (i) == k)
                {
                    if (left < 0) left = xp (i);
                    right = xp (i);
                }
            const int pad = isFine ? 15 : 60;
            groups[k].setVisible (left >= 0);
            groups[k].setBounds (left - pad, 198, right - left + 2 * pad, 23);
        }
        unlink();
    }
    void reset (bool both)
    {
        for (int i = both ? 0 : first(); i < (both ? 39 : end()); ++i)
        {
            auto* p = param (i);
            if (p->getValue() == .5f) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost (.5f);
            p->endChangeGesture();
        }
        if (both)
        {
            auto* p = bindings.parameters().getParameter (defs[Chug].id);
            p->beginChangeGesture(); p->setValueNotifyingHost (0.f); p->endChangeGesture();
        }
        unlink();
    }

    // One gesture per affected host parameter. The initiating JUCE slider
    // already owns its own gesture; a graph or button edit owns every target.
    void begin (int i, bool slider)
    {
        finish();
        select (i);
        moving = i;
        editing.fill (false);
        for (int k = first(); k < end(); ++k)
        {
            origin[(size_t) k] = bindings.value (pid (k));
            if (k == i ? ! slider : (linked[(size_t) i] && linked[(size_t) k]))
            {
                editing[(size_t) k] = true;
                param (k)->beginChangeGesture();
            }
        }
    }
    void apply (float delta)
    {
        for (int i = first(); i < end(); ++i)
            if (editing[(size_t) i])
            {
                auto* p = param (i);
                const auto db = juce::jlimit (-12.f, 12.f, origin[(size_t) i] + delta);
                p->setValueNotifyingHost (p->convertTo0to1 (db));
            }
    }
    void finish()
    {
        if (moving < 0) return;
        moving = -1;
        tracking = false;
        for (int i = 0; i < 39; ++i)
            if (editing[(size_t) i]) param (i)->endChangeGesture();
        editing.fill (false);
    }
    void nudge (int i, float amount)
    {
        if (moving >= 0 || ! usable (i)) return;
        begin (i, false);
        apply (amount);
        finish();
    }
public:
    explicit EqualizerPanel (Bindings& b)
        : bindings (b), chug (b, Chug), frequency (b, ChugFreq)
    {
        auto setup = [this] (FaceButton& button, int x, int w, const char* tip, auto fn)
        {
            button.setBounds (x, 21, w, 34);
            button.setTooltip (tip);
            button.onClick = fn;
            addAndMakeVisible (button);
        };
        setup (fine, 241, 95, "31 third-octave bands. Both banks stay in the signal path.", [this] { bank (true); });
        setup (broad, 340, 97, "Eight broad bands in series with the 31 fine bands.", [this] { bank (false); });
        setup (flat, 453, 105, "Zero just the visible bank.", [this] { reset (false); });
        setup (all, 564, 98, "Zero both banks and the dynamic CHUG depth.", [this] { reset (true); });
        fine.setComponentID ("eqView0"); broad.setComponentID ("eqView1");
        fine.setClickingTogglesState (true); broad.setClickingTogglesState (true);
        flat.setComponentID ("eqFlat"); all.setComponentID ("eqReset");
        chug.panel (931, 27, 47, 94, "Chug");
        frequency.panel (1030, 27, 47, 94, "Centre");
        addAndMakeVisible (chug); addAndMakeVisible (frequency);
        for (int i = 0; i < 39; ++i)
        {
            auto& s = strips[(size_t) i];
            s.setComponentID (defs[(size_t) pid (i)].id);
            s.setTitle (defs[(size_t) pid (i)].name);
            s.setSliderStyle (juce::Slider::LinearVertical);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setWantsKeyboardFocus (true);
            s.setVelocityModeParameters (.25, 1, 0, true, juce::ModifierKeys::shiftModifier);
            s.setTooltip (tooltipFor (pid (i)));
            s.getProperties().set ("fader", true);
            s.setBounds (xp (i) - 16, 249, 32, 113);
            s.select = [this, i] { select (i); };
            s.nudge = [this, i] (float value) { nudge (i, value); };
            addChildComponent (s);
            bindings.slider (pid (i), s);
            s.setDoubleClickReturnValue (true, 0.);
            // A reset (double-click, Ctrl-click) sets this band alone, even when it is linked.
            s.onDragStart = [this, i] { if (! strips[(size_t) i].isResetting()) begin (i, true); };
            s.onDragEnd = [this] { finish(); };
            s.onValueChange = [this, i]
            {
                if (i == moving && ! editing[(size_t) i])
                    apply ((float) strips[(size_t) i].getValue() - origin[(size_t) i]);
                repaint();
            };
        }
        for (int k = 0; k < 5; ++k)
        {
            auto& button = groups[k];
            button.setClickingTogglesState (true);
            button.setComponentID ("eqGroup" + juce::String (k));
            button.setTooltip ("Link this range. Drag any linked band or use the level buttons. Select several ranges to combine them.");
            button.onClick = [this, k]
            {
                updateLinks();
                if (groups[k].getToggleState())
                    for (int j = first(); j < end(); ++j)
                        if (group (j) == k && usable (j)) { select (j); break; }
            };
            addAndMakeVisible (button);
        }
        for (int k = 0; k < 4; ++k)
        {
            auto& button = steps[k];
            button.setBounds (322 + k * 58, 405, 53, 32);
            button.setComponentID ("eqStep" + juce::String (k));
            button.onClick = [this, k]
            {
                constexpr float d[] = { -1.f, -.1f, .1f, 1.f };
                nudge (selected, d[k]);
            };
            addAndMakeVisible (button);
        }
        clear.onClick = [this] { unlink(); };
        clear.setBounds (568, 405, 90, 32);
        addAndMakeVisible (clear);
        bank (true);
    }
    ~EqualizerPanel() override { finish(); }

    void updateRate (double sr)
    {
        const auto next = sr > 0 ? juce::jlimit (32000., 192000., sr) : 48000.;
        if (next == rate) return;
        rate = next;
        for (int i = 0; i < 39; ++i)
        {
            strips[(size_t) i].setEnabled (usable (i));
            strips[(size_t) i].setAlpha (usable (i) ? 1.f : .32f);
        }
        if (! usable (selected)) select (first());
        updateLinks();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.y < 87 || e.y > 192 || e.x < 46 || e.x > 1073) return;
        const double f = 20.0 * std::pow (1000.0, (e.position.x - x0) / span);
        int best = first();
        for (int i = first(); i < end(); ++i)
            if (usable (i) && std::abs (std::log (hz (i) / f)) < std::abs (std::log (hz (best) / f))) best = i;
        begin (best, false);
        tracking = true;
        graphY = e.position.y;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (tracking) apply ((graphY - e.position.y) / (e.mods.isShiftDown() ? 40.f : 5.f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (tracking) finish(); }
    void paint (juce::Graphics& g) override;
};
} // namespace strata
