#include "core/Params.h"
#include "core/Presets.h"
#include "fx1/Profile.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>

using namespace strata;

TEST_CASE ("parameter table has 118 entries", "[params]")
{
    REQUIRE (Count == 118);
    REQUIRE (defs.size() == 118);
    REQUIRE (FineFirst == 81);
    REQUIRE (Touch == 112);
    REQUIRE (AmpDamping == 113);
    REQUIRE (AmpImpact == 114);
    REQUIRE (AmpGen2 == 115);
    REQUIRE (AmpResonance == 116);
    REQUIRE (CabGen2 == 117);
    REQUIRE (sectionOf (CabGen2) == Section::Cab);
    for (int id : { AmpDamping, AmpImpact, AmpGen2, AmpResonance })
    {
        REQUIRE (sectionOf (id) == Section::Amp);
        REQUIRE (defaults()[id] == 0);
    }
    REQUIRE (sectionOf (Touch) == Section::FX1);
    REQUIRE (defaults()[Touch] == 0);
    REQUIRE (sectionOf (FineLast) == Section::EQ);
    REQUIRE (std::string (defs[Input].id) == "input");
    REQUIRE (std::string (defs[Decay].id) == "reverb_decay");
    REQUIRE (std::string (defs[Band6].id) == "eq_2k5");
}

TEST_CASE ("defaults lie inside their ranges", "[params]")
{
    for (const auto& d : defs)
    {
        INFO (d.id);
        REQUIRE (d.def >= d.min);
        REQUIRE (d.def <= d.max);
        REQUIRE (d.limit (d.def) == d.def);
    }
}

TEST_CASE ("normalised and plain values round-trip", "[params]")
{
    for (const auto& d : defs)
        for (int k = 0; k <= 10; ++k)
        {
            const float x = d.plain ((float) k / 10.0f);
            INFO (d.id << " k=" << k);
            REQUIRE (d.plain (d.norm (x)) == Catch::Approx (x).margin (1.0e-4));
        }
}

TEST_CASE ("parameter ids are unique", "[params]")
{
    std::set<std::string> ids;
    for (const auto& d : defs)
        ids.insert (d.id);
    REQUIRE (ids.size() == defs.size());
}

TEST_CASE ("values are formatted like the prototype", "[params]")
{
    REQUIRE (format (HighCut, 8600.0f) == "8.60 kHz");
    REQUIRE (format (Body, 1.2f) == "+1.2 dB");
    REQUIRE (format (Target, 0.0f) == "Modern Active C");
    REQUIRE (format (Source, 0.0f) == "Passive ceramic (generic)");
    REQUIRE (format (Cabinet, 3.0f) == "User IR");
    REQUIRE (format (Gate, 1.0f) == "On");
    REQUIRE (format (Rate, 0.65f) == "0.65 Hz");
    REQUIRE (format (Decay, 1.2f) == "1.2 s");
    REQUIRE (format (Tight, 62.0f) == "62 %");
}

TEST_CASE ("factory presets match the prototype", "[params]")
{
    REQUIRE (ProgramCount == 10);
    REQUIRE (std::string (programName (0)) == "Zero Offset");
    REQUIRE (preset (0) == defaults());
    REQUIRE (preset (1)[Tight] == 85.0f);
    REQUIRE (preset (1)[Target] == 2.0f);
    REQUIRE (preset (6)[Solo] == 1.0f);
    REQUIRE (preset (5)[Decay] == 2.7f);
}

TEST_CASE ("pickup choices match the shipped profiles", "[params]")
{
    REQUIRE (defs[Source].steps + 1 == (int) factorySources().size());
    REQUIRE (defs[Target].steps + 1 == (int) factoryTargets().size());
}

TEST_CASE ("parameters belong to sections", "[params]")
{
    REQUIRE (sectionOf (Gain) == Section::Amp);
    REQUIRE (sectionOf (Threshold) == Section::FX2);
    REQUIRE (sectionOf (Neural) == Section::FX1);
    REQUIRE (sectionOf (Band1) == Section::EQ);
    REQUIRE (sectionOf (Room) == Section::Cab);
    REQUIRE (sectionOf (Reverb) == Section::FX3);
    REQUIRE (sectionOf (Input) == Section::Global);
    REQUIRE (sectionOf (Solo) == Section::Global);
    REQUIRE (sectionSwitch (Section::FX1) == Enhance);
    REQUIRE (sectionSwitch (Section::FX3) == Post);
}
