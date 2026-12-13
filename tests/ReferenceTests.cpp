#include "TestAudio.h"

#include "../reference/strata-0.2/dsp.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>

TEST_CASE ("reference engine renders the phrase", "[reference]")
{
    const auto x = loadPhrase();
    const int n = (int) x.size();
    std::vector<float> l ((size_t) n), r ((size_t) n);

    strata_ref::Rig rig;
    strata_ref::Engine engine;
    engine.prepare (48000);
    rig.apply (strata_ref::preset (0), 0);
    for (int i = 0; i < n; i += 128)
        engine.process (rig, x.data() + i, nullptr, l.data() + i, r.data() + i, std::min (128, n - i));

    float peak = 0;
    for (float a : l)
    {
        REQUIRE (std::isfinite (a));
        peak = std::max (peak, std::abs (a));
    }
    REQUIRE (peak > 0.005f);
    REQUIRE (peak < 1.0f);
}
