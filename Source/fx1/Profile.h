#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace strata
{
// Electrical model of a pickup: second-order resonant lowpass (passive) or a damped high resonance (active).
struct PickupModel
{
    bool active = false;
    float resonanceHz = 3000.0f;
    float q = 1.0f;
    float levelDb = 0.0f;
};

struct Band
{
    enum class Type { Peak, LowShelf, HighShelf };
    Type type = Type::Peak;
    float hz = 1000.0f, q = 1.0f, db = 0.0f;
};

// A pickup profile as written by tools/dimatch (same JSON format, see tools/dimatch/profile.py).
struct Profile
{
    std::string id, name, reference, status;
    bool target = true;
    PickupModel pickup;
    std::vector<Band> eq;
    float comp = 0.0f, pick = 0.0f, refresh = 0.0f;

    bool draft() const { return status == "draft"; }
};

inline constexpr int maxBands = 6;

// Parses and range-checks a profile; returns nullopt with a message when anything is off.
std::optional<Profile> parseProfile (std::string_view json, std::string& error);

// The shipped profiles, parsed once. Call first from a non-audio thread (Engine::prepare does).
const std::vector<Profile>& factorySources();
const std::vector<Profile>& factoryTargets();
} // namespace strata
