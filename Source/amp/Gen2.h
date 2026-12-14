#pragma once

#include "core/Module.h"
#include "legacy/LegacyDsp.h"

namespace strata::amp
{
// Three original behavioural circuits. All clipping, coupling and power-stage
// feedback run at 4x. One state per channel, no buffering on the host timeline.
class Gen2
{
    struct Voice
    {
        int stages;
        float gainMin, gainSpan, hp, bright, cut, sag, power, level;
        float drive[4], bias[4], coupling[4], rollOff[4];
    };

    static constexpr Voice voices[] = {
        // Tight interstage bass cuts, cold second stage and a stiff supply.
        { 4, 2, 34, 57, 4, 660, .15f, 1.12f, .29f,
          { 1.6f, 3.8f, 2.45f, 1.5f }, { .08f, -.58f, .14f, -.05f },
          { 77, 132, 75, 38 }, { 13800, 8950, 7700, 9400 } },
        // More mids through the preamp, earlier power compression and slower recovery.
        { 3, 0, 32, 42, 1.4f, 815, .39f, 1.55f, .32f,
          { 1.55f, 3.1f, 1.9f, 0 }, { .21f, -.31f, .18f, 0 },
          { 51, 77, 35, 0 }, { 10700, 6600, 7400, 0 } },
        // Low first-stage drive and a wide pass band for clean playing.
        { 2, -3, 24, 31, 1.8f, 470, .09f, .82f, .55f,
          { 1.15f, 1.24f, 0, 0 }, { .04f, -.07f, 0, 0 },
          { 32, 27, 0, 0 }, { 16200, 15100, 0, 0 } },
    };

    struct State
    {
        legacy::Biquad up[4], down[4], input, bright, bass, mid, treble, presence, resonance, dc;
        float coupling[4] {}, miller[4] {}, charge[4] {};
        float feedback = 0, rail = 0, cathode = 0;
    } state[2];

    // Smooth odd saturation with variable bias and exact zero at rest.
    static float bend (float x) { return x / std::sqrt (1.f + x * x); }

public:
    void prepare (float sampleRate)
    {
        rate = sampleRate;
        for (auto& s : state)
        {
            s = State {};
            constexpr float q[] = { .5097956f, .6013449f, .8999762f, 2.5629154f };
            for (int j = 0; j < 4; ++j)
            {
                s.up[j].low (rate * .438f, rate * 4, q[j]);
                s.down[j].low (rate * .438f, rate * 4, q[j]);
            }
            s.dc.high (23, rate);
        }
        chargeIn = pole (160);
        chargeOut = pole (9);
        railIn = pole (22);
        feedbackK = pole (8300);
        bypassK = pole (1580);
    }

    void configure (const Values& v)
    {
        voice = std::clamp ((int) v[Model], 0, 2);
        const auto& a = voices[voice];
        const float amount = v[Gain] * .01f;
        gain = db (a.gainMin + amount * a.gainSpan);
        master = db (v[Master]);
        railOut = pole (voice == 1 ? 2.1f : 4.8f);
        for (int j = 0; j < a.stages; ++j)
        {
            couplingK[j] = pole (a.coupling[j]);
            millerK[j] = pole (a.rollOff[j]);
        }
        for (auto& s : state)
        {
            s.input.high (a.hp, rate, .66f);
            s.bright.set (voice == 2 ? 3200.f : 1470.f, .61f, a.bright * (1.22f - .5f * amount), rate);
            s.bass.set (voice == 2 ? 145.f : 112.f, .77f, v[Bass] + (voice == 0 ? 3.f : 1.f), 4 * rate);
            s.mid.set (a.cut, .84f, v[Mid] + (voice == 1 ? 2.f : -3.4f), 4 * rate);
            s.treble.set (2570, .68f, v[Treble], 4 * rate);
            s.resonance.set (voice == 0 ? 94.f : 112.f, 1.27f, (voice == 0 ? 2.4f : 1.3f) + v[AmpResonance], 4 * rate);
            s.presence.set (4110, .77f, v[Presence], 4 * rate);
        }
    }

    float tick (int channel, float sample)
    {
        auto& s = state[channel];
        const auto& a = voices[voice];
        const float input = s.bright.tick (s.input.tick (sample)) * gain;
        float out = 0;
        for (int k = 0; k < 4; ++k)
        {
            float x = k == 0 ? 4 * input : 0;
            for (auto& f : s.up) x = f.tick (x);
            for (int j = 0; j < a.stages; ++j)
            {
                // Grid conduction on one half-cycle moves the operating point.
                // The coupling network removes the resulting DC between stages.
                const float drive = a.drive[j] * x;
                const float over = std::clamp (drive - .82f, 0.f, 1.8f);
                s.charge[j] += (over - s.charge[j]) * (over > s.charge[j] ? chargeIn : chargeOut);
                const float bias = a.bias[j] - .29f * s.charge[j];
                const float plate = bend (drive + bias) - bend (a.bias[j]);
                s.miller[j] += millerK[j] * (plate - s.miller[j]);
                s.coupling[j] += couplingK[j] * (s.miller[j] - s.coupling[j]);
                x = s.miller[j] - s.coupling[j];
                if (j == 0)
                {
                    // Partial cathode bypass drives the upper mids harder
                    // without raising the low strings into the next clipper.
                    s.cathode += bypassK * (x - s.cathode);
                    x += (voice == 0 ? 1.15f : voice == 1 ? .45f : .65f) * (x - s.cathode);
                }
            }

            // The tone stack and master drive a push-pull stage. Recent output
            // current sets the available swing. Feedback is local to this stage.
            const float stack = s.treble.tick (s.mid.tick (s.bass.tick (x)));
            const float feed = stack * master * a.power - .21f * s.feedback;
            const float swing = 1.f / (1.f + a.sag * s.rail);
            const float u = feed / swing;
            const float power = .5f * swing * (bend (u + .21f) - bend (.21f - u));
            const float load = std::abs (power);
            s.rail += (load - s.rail) * (load > s.rail ? railIn : railOut);
            const float secondary = s.resonance.tick (power);
            s.feedback += feedbackK * (secondary - s.feedback);
            out = s.presence.tick (secondary);
            for (auto& f : s.down) out = f.tick (out);
        }
        return s.dc.tick (out) * a.level;
    }

private:
    float pole (float hz) const { return 1.f - std::exp (-6.2831853f * hz / (4 * rate)); }
    int voice = 0;
    float rate = 48000, gain = 1, master = 1;
    float couplingK[4] {}, millerK[4] {};
    float chargeIn = 0, chargeOut = 0, railIn = 0, railOut = 0, feedbackK = 0, bypassK = 0;
};
} // namespace strata::amp
