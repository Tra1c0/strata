// The legacy port must render like the 0.2 prototype it was taken from. Since phase 1, FX1 is the
// new DI enhancer, so these comparisons run with FX1 switched off in both.
#include "EngineHarness.h"
#include "TestAudio.h"

#include "../reference/strata-0.2/dsp.h"
#include "../reference/strata-0.2/wave.h"
#include "legacy/IrDecode.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>

namespace
{
// Parameters shared by the prototype and the current table (everything outside FX1).
strata::Values fromPrototype (const strata_ref::Values& r)
{
    using namespace strata;
    namespace R = strata_ref;
    auto v = defaults();
#define STRATA_SHARED(name) v[name] = r[R::name];
    STRATA_SHARED (Input) STRATA_SHARED (Output) STRATA_SHARED (Bypass) STRATA_SHARED (Solo)
    STRATA_SHARED (Enhance) STRATA_SHARED (Pedals) STRATA_SHARED (Head) STRATA_SHARED (Speaker)
    STRATA_SHARED (Equalizer) STRATA_SHARED (Post) STRATA_SHARED (Gate) STRATA_SHARED (Threshold)
    STRATA_SHARED (Release) STRATA_SHARED (Boost) STRATA_SHARED (Drive) STRATA_SHARED (Tone)
    STRATA_SHARED (Level) STRATA_SHARED (PedalType) STRATA_SHARED (Model) STRATA_SHARED (Gain)
    STRATA_SHARED (Bass) STRATA_SHARED (Mid) STRATA_SHARED (Treble) STRATA_SHARED (Presence)
    STRATA_SHARED (Master) STRATA_SHARED (Cabinet) STRATA_SHARED (LowCut) STRATA_SHARED (HighCut)
    STRATA_SHARED (Focus) STRATA_SHARED (Room) STRATA_SHARED (CabLevel) STRATA_SHARED (CabMix)
    STRATA_SHARED (Band1) STRATA_SHARED (Band2) STRATA_SHARED (Band3) STRATA_SHARED (Band4)
    STRATA_SHARED (Band5) STRATA_SHARED (Band6) STRATA_SHARED (Band7) STRATA_SHARED (Band8)
    STRATA_SHARED (Chorus) STRATA_SHARED (Rate) STRATA_SHARED (Delay) STRATA_SHARED (TimeMs)
    STRATA_SHARED (Feedback) STRATA_SHARED (Reverb) STRATA_SHARED (Decay)
#undef STRATA_SHARED
    return v;
}

std::vector<float> renderReference (const strata_ref::Values& rv, const std::vector<float>& x,
                                    const strata_ref::Impulse* ir = nullptr)
{
    strata_ref::Rig rig;
    strata_ref::Engine engine;
    engine.prepare (48000);
    if (ir != nullptr)
        rig.publish (*ir);
    rig.apply (rv, 0, false);
    const int n = (int) x.size();
    std::vector<float> out ((size_t) n * 2);
    for (int i = 0; i < n; i += 128)
        engine.process (rig, x.data() + i, nullptr, out.data() + i, out.data() + n + i, std::min (128, n - i));
    return out;
}

const std::vector<uint8_t> twoSampleWav = { 'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
    1,0,1,0,128,187,0,0,0,119,1,0,2,0,16,0,'d','a','t','a',4,0,0,0,255,127,0,0 };
} // namespace

TEST_CASE ("legacy port renders like the 0.2 prototype", "[golden]")
{
    const auto phrase = loadPhrase();
    for (int k = -2; k < 7; ++k)
    {
        auto r = strata_ref::preset (std::max (0, k));
        r[strata_ref::Enhance] = 0;
        if (k == -2) r[strata_ref::Bypass] = 1;
        INFO ("render " << k);
        REQUIRE (maxAbsDelta (renderStereo (fromPrototype (r), phrase), renderReference (r, phrase)) < 1.0e-5f);
    }
}

TEST_CASE ("legacy port matches the prototype with a user impulse", "[golden]")
{
    std::vector<float> phrase = loadPhrase();
    phrase.resize (48000);

    strata_ref::Impulse refIr;
    REQUIRE (strata_ref::decodeIR (twoSampleWav, refIr));
    strata::Impulse ir;
    REQUIRE (strata::decodeIR (twoSampleWav, ir));
    REQUIRE (ir.length == 2);

    auto r = strata_ref::preset (0);
    r[strata_ref::Enhance] = 0;
    r[strata_ref::Cabinet] = 3;
    const auto v = fromPrototype (r);

    TestRig rig;
    rig.irs.publish (ir);
    rig.engine.prepare (48000);
    const int n = (int) phrase.size();
    std::vector<float> ours ((size_t) n * 2);
    for (int i = 0; i < n; i += 128)
        rig.engine.process (v, phrase.data() + i, nullptr, ours.data() + i, ours.data() + n + i, std::min (128, n - i));

    REQUIRE (maxAbsDelta (ours, renderReference (r, phrase, &refIr)) < 1.0e-5f);
}
