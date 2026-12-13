#include "fx1/Profile.h"

#include "fx1/FactoryProfiles.h"

#include <nlohmann/json.hpp>
#include <stdexcept>

namespace strata
{
namespace
{
using json = nlohmann::json;

// Bounds are doubles: JSON 0.3 parses to the double closest to 0.3, which is below 0.3f.
float number (const json& obj, const char* key, double lo, double hi, const std::string& where)
{
    if (! obj.contains (key) || ! obj[key].is_number())
        throw std::runtime_error (where + "." + key + " missing or not a number");
    const auto v = obj[key].get<double>();
    if (! (v >= lo && v <= hi))
        throw std::runtime_error (where + "." + key + " outside " + std::to_string (lo) + " ... " + std::to_string (hi));
    return (float) v;
}

std::string field (const json& obj, const char* key)
{
    if (! obj.contains (key) || ! obj[key].is_string() || obj[key].get<std::string>().empty())
        throw std::runtime_error (std::string (key) + " missing");
    return obj[key].get<std::string>();
}

size_t codePoints (const std::string& utf8)
{
    size_t n = 0;
    for (unsigned char c : utf8)
        n += (c & 0xC0) != 0x80;
    return n;
}

// A shipped profile that fails to parse becomes a neutral placeholder, so the choice indices stay
// stable and the plugin still loads; the tests require every shipped profile to parse.
std::vector<Profile> parseAll (const std::vector<const char*>& texts, bool target)
{
    std::vector<Profile> out;
    for (const char* t : texts)
    {
        std::string error;
        auto p = parseProfile (t, error);
        if (! p)
        {
            Profile placeholder;
            placeholder.id = "invalid";
            placeholder.name = "(invalid profile)";
            placeholder.reference = error;
            placeholder.status = "draft";
            placeholder.target = target;
            p = placeholder;
        }
        out.push_back (std::move (*p));
    }
    return out;
}
} // namespace

std::optional<Profile> parseProfile (std::string_view source, std::string& error)
{
    try
    {
        const auto j = json::parse (source);
        if (! j.is_object()) throw std::runtime_error ("profile must be an object");
        if (! j.contains ("format") || j["format"] != 1) throw std::runtime_error ("format must be 1");
        Profile p;
        const auto kind = j.contains ("kind") && j["kind"].is_string() ? j["kind"].get<std::string>() : std::string();
        if (kind != "target" && kind != "source") throw std::runtime_error ("kind must be target or source");
        p.target = kind == "target";
        p.id = field (j, "id");
        p.name = field (j, "name");
        // the selector shows about 26 characters of Segoe UI bold 16 without squeezing
        if (codePoints (p.name) > 26) throw std::runtime_error ("name longer than 26 characters");
        p.reference = field (j, "reference");
        p.status = field (j, "status");
        if (p.status != "draft" && p.status != "matched" && p.status != "calibrated")
            throw std::runtime_error ("status must be draft, matched or calibrated");
        if (! j.contains ("pickup") || ! j["pickup"].is_object()) throw std::runtime_error ("pickup missing");
        const auto& pk = j["pickup"];
        const auto type = pk.contains ("type") && pk["type"].is_string() ? pk["type"].get<std::string>() : std::string();
        if (type != "passive" && type != "active") throw std::runtime_error ("pickup.type must be passive or active");
        p.pickup.active = type == "active";
        p.pickup.resonanceHz = number (pk, "resonanceHz", 1000, 20000, "pickup");
        p.pickup.q = number (pk, "q", 0.3, 6, "pickup");
        p.pickup.levelDb = number (pk, "levelDb", -24, 24, "pickup");
        if (! j.contains ("eq") || ! j["eq"].is_array() || j["eq"].size() > (size_t) maxBands)
            throw std::runtime_error ("eq must be a list of at most 6 bands");
        int i = 0;
        for (const auto& b : j["eq"])
        {
            const auto where = "eq[" + std::to_string (i++) + "]";
            if (! b.is_object() || ! b.contains ("type") || ! b["type"].is_string()) throw std::runtime_error (where + ".type missing");
            const auto t = b["type"].get<std::string>();
            Band band;
            if (t == "peak") band.type = Band::Type::Peak;
            else if (t == "lowshelf") band.type = Band::Type::LowShelf;
            else if (t == "highshelf") band.type = Band::Type::HighShelf;
            else throw std::runtime_error (where + ".type must be peak, lowshelf or highshelf");
            band.hz = number (b, "hz", 20, 20000, where);
            band.q = number (b, "q", 0.2, 8, where);
            band.db = number (b, "db", -12, 12, where);
            p.eq.push_back (band);
        }
        if (! j.contains ("dynamics") || ! j["dynamics"].is_object()) throw std::runtime_error ("dynamics missing");
        p.comp = number (j["dynamics"], "comp", 0, 1, "dynamics");
        p.pick = number (j["dynamics"], "pick", 0, 1, "dynamics");
        p.refresh = number (j, "refresh", 0, 1, "profile");
        return p;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return std::nullopt;
    }
}

const std::vector<Profile>& factorySources()
{
    static const std::vector<Profile> list = parseAll (factory::sourceJson(), false);
    return list;
}

const std::vector<Profile>& factoryTargets()
{
    static const std::vector<Profile> list = parseAll (factory::targetJson(), true);
    return list;
}
} // namespace strata
