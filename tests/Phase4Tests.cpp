#include "core/History.h"
#include "core/PitchShifter.h"

#include <cmath>
#include <vector>
#include "plugin/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

using namespace strata;

namespace
{
void edit (StrataProcessor& p, int param, float value)
{
    auto* parameter = p.parameters().getParameter (defs[(size_t) param].id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    parameter->endChangeGesture();
    p.handleUpdateNowIfNeeded();
}

float valueOf (StrataProcessor& p, int param)
{
    return p.parameters().getRawParameterValue (defs[(size_t) param].id)->load();
}
} // namespace

TEST_CASE ("history steps back and forth", "[phase4][undo]")
{
    History h (3);
    auto v = defaults();
    h.reset (v);
    REQUIRE_FALSE (h.canUndo());
    REQUIRE_FALSE (h.record (v)); // unchanged values are no step
    for (float gain : { 10.0f, 20.0f, 30.0f, 40.0f })
    {
        v[Gain] = gain;
        REQUIRE (h.record (v));
    }
    // The limit keeps the three most recent steps.
    REQUIRE ((*h.undo())[Gain] == 30.0f);
    REQUIRE ((*h.undo())[Gain] == 20.0f);
    REQUIRE ((*h.undo())[Gain] == 10.0f);
    REQUIRE_FALSE (h.undo().has_value());
    REQUIRE ((*h.redo())[Gain] == 20.0f);
    v[Gain] = 99.0f;
    h.record (v);
    REQUIRE_FALSE (h.canRedo()); // a new edit drops the redo steps
}

TEST_CASE ("processor undoes knob edits and program changes", "[phase4][undo]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    REQUIRE_FALSE (p.canUndo());
    edit (p, Gain, 80.0f);
    edit (p, Bass, 4.0f);
    REQUIRE (p.canUndo());
    p.undo();
    REQUIRE (valueOf (p, Bass) == defs[Bass].def);
    REQUIRE (valueOf (p, Gain) == 80.0f);
    p.redo();
    REQUIRE (valueOf (p, Bass) == 4.0f);

    p.setCurrentProgram (3);
    const float programGain = valueOf (p, Gain);
    p.undo();
    REQUIRE (valueOf (p, Gain) == 80.0f);
    p.redo();
    REQUIRE (valueOf (p, Gain) == programGain);
}

TEST_CASE ("a loaded project starts without undo steps", "[phase4][undo]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    StrataProcessor p;
    edit (p, Gain, 80.0f);
    juce::MemoryBlock data;
    p.getStateInformation (data);
    StrataProcessor q;
    q.setStateInformation (data.getData(), (int) data.getSize());
    REQUIRE_FALSE (q.canUndo());
    REQUIRE (valueOf (q, Gain) == 80.0f);
}

namespace
{
// Strongest frequency (60 ... 600 Hz, 0.5 Hz steps) of the second half, Hann-windowed.
double measuredHz (const std::vector<float>& x, double rate)
{
    const size_t start = x.size() / 2, n = x.size() - start;
    double best = 0, bestHz = 0;
    for (double hz = 60; hz <= 600; hz += 0.5)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * 3.141592653589793 * (double) i / (double) n);
            const double ph = 2 * 3.141592653589793 * hz * (double) i / rate;
            re += w * x[start + i] * std::cos (ph);
            im += w * x[start + i] * std::sin (ph);
        }
        if (re * re + im * im > best)
        {
            best = re * re + im * im;
            bestHz = hz;
        }
    }
    return bestHz;
}
} // namespace

TEST_CASE ("transpose shifts the pitch by semitones", "[phase4][transpose]")
{
    for (float st : { -12.0f, -5.0f, 0.0f, 7.0f })
    {
        PitchShifter shifter;
        shifter.prepare (48000);
        shifter.setSemitones (st);
        std::vector<float> out (48000);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float l = 0.5f * std::sin (2.0f * 3.14159265f * 220.0f * (float) i / 48000.0f), r = l;
            shifter.process (l, r);
            out[i] = l;
        }
        const double expected = 220.0 * std::pow (2.0, st / 12.0);
        INFO ("semitones " << st);
        CHECK (std::abs (measuredHz (out, 48000) / expected - 1.0) < 0.01);
    }
}

TEST_CASE ("transpose at 0 leaves the signal untouched", "[phase4][transpose]")
{
    PitchShifter shifter;
    shifter.prepare (48000);
    for (int i = 0; i < 1000; ++i)
    {
        const float x = std::sin ((float) i * 0.1f);
        float l = x, r = -x;
        shifter.process (l, r);
        REQUIRE (l == x);
        REQUIRE (r == -x);
    }
}
