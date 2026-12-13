#include "fx1/Profile.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace strata;

namespace
{
const std::string valid = R"({ "format": 1, "kind": "target", "id": "t", "name": "Test", "reference": "r", "status": "draft",
  "pickup": { "type": "active", "resonanceHz": 9000, "q": 0.8, "levelDb": 1.5 },
  "eq": [ { "type": "peak", "hz": 700, "q": 1.0, "db": 2.0 }, { "type": "highshelf", "hz": 6000, "q": 0.7, "db": -1.0 } ],
  "dynamics": { "comp": 0.3, "pick": 0.2 }, "refresh": 0.1 })";

std::string with (const std::string& from, const std::string& to)
{
    auto s = valid;
    const auto pos = s.find (from);
    REQUIRE (pos != std::string::npos);
    return s.replace (pos, from.size(), to);
}
} // namespace

TEST_CASE ("a valid profile parses with all fields", "[profile]")
{
    std::string error;
    const auto p = parseProfile (valid, error);
    REQUIRE (p.has_value());
    REQUIRE (p->target);
    REQUIRE (p->pickup.active);
    REQUIRE (p->pickup.resonanceHz == 9000.0f);
    REQUIRE (p->eq.size() == 2);
    REQUIRE (p->eq[1].type == Band::Type::HighShelf);
    REQUIRE (p->refresh == 0.1f);
    REQUIRE (p->draft());
}

TEST_CASE ("values exactly on the limits are accepted, like the Python tool accepts them", "[profile]")
{
    std::string error;
    REQUIRE (parseProfile (with ("\"q\": 0.8", "\"q\": 0.3"), error).has_value());
    REQUIRE (parseProfile (with ("\"q\": 1.0", "\"q\": 0.2"), error).has_value());
    REQUIRE (parseProfile (with ("\"name\": \"Test\"", "\"name\": \"Ärgerlich Überlänge äöü 26\""), error).has_value());
}

TEST_CASE ("shipped profiles are all valid (no placeholders)", "[profile]")
{
    for (const auto& p : factoryTargets())
        REQUIRE (p.id != "invalid");
    for (const auto& p : factorySources())
        REQUIRE (p.id != "invalid");
}

TEST_CASE ("broken or out-of-range profiles are rejected with a message", "[profile]")
{
    const std::string broken[] = {
        "not json",
        with ("\"format\": 1", "\"format\": 2"),
        with ("\"kind\": \"target\"", "\"kind\": \"amp\""),
        with ("\"resonanceHz\": 9000", "\"resonanceHz\": 50"),
        with ("\"q\": 0.8", "\"q\": 9"),
        with ("\"db\": 2.0", "\"db\": 20"),
        with ("\"type\": \"peak\"", "\"type\": \"notch\""),
        with ("\"comp\": 0.3", "\"comp\": 1.5"),
        with ("\"status\": \"draft\"", "\"status\": \"perfect\""),
        with ("\"name\": \"Test\"", "\"name\": \"\""),
    };
    for (const auto& text : broken)
    {
        std::string error;
        INFO (text);
        REQUIRE_FALSE (parseProfile (text, error).has_value());
        REQUIRE_FALSE (error.empty());
    }
}

TEST_CASE ("all shipped profiles load", "[profile]")
{
    REQUIRE (factorySources().size() == 3);
    REQUIRE (factoryTargets().size() == 7);
    for (const auto& p : factorySources())
        REQUIRE_FALSE (p.target);
    for (const auto& p : factoryTargets())
        REQUIRE (p.target);
    REQUIRE (factoryTargets()[0].id == "modern-active-ceramic");
}
