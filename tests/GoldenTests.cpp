// The legacy port must render like the 0.2 prototype it was taken from.
#include "EngineHarness.h"
#include "TestAudio.h"

#include "../reference/strata-0.2/dsp.h"
#include "../reference/strata-0.2/wave.h"
#include "legacy/IrDecode.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>

namespace
{
std::vector<float> renderReference (const strata::Values& v, const std::vector<float>& x,
                                    const strata_ref::Impulse* ir = nullptr)
{
    strata_ref::Rig rig;
    strata_ref::Engine engine;
    engine.prepare (48000);
    if (ir != nullptr)
        rig.publish (*ir);
    strata_ref::Values rv {};
    std::copy (v.begin(), v.end(), rv.begin());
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
        auto v = strata::preset (std::max (0, k));
        if (k == -2) v[strata::Bypass] = 1;
        if (k == -1) v[strata::Enhance] = 0;
        INFO ("render " << k);
        REQUIRE (maxAbsDelta (renderStereo (v, phrase), renderReference (v, phrase)) < 1.0e-5f);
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

    auto v = strata::preset (0);
    v[strata::Cabinet] = 3;

    TestRig rig;
    rig.irs.publish (ir);
    rig.engine.prepare (48000);
    const int n = (int) phrase.size();
    std::vector<float> ours ((size_t) n * 2);
    for (int i = 0; i < n; i += 128)
        rig.engine.process (v, phrase.data() + i, nullptr, ours.data() + i, ours.data() + n + i, std::min (128, n - i));

    REQUIRE (maxAbsDelta (ours, renderReference (v, phrase, &refIr)) < 1.0e-5f);
}
