#include "core/Params.h"

#include "fx1/Profile.h"

#include <cstdio>

namespace strata
{
namespace
{
constexpr const char* choices[4][4] = {
    { nullptr, nullptr, nullptr, nullptr }, // pickups come from the profiles
    { "Vector OD", "Hard clip", "Clean boost", "Jade drive" },
    { "Obsidian HG", "Copper Lead", "Glass Clean", "Capture" },
    { "Grind  /  4x12", "Fire  /  4x12", "Lead  /  2x12", "User IR" },
};
} // namespace

Values defaults()
{
    Values v {};
    for (int i = 0; i < Count; ++i)
        v[(size_t) i] = defs[(size_t) i].def;
    return v;
}

const char* option (int param, int index)
{
    if (param == Source || param == Target)
    {
        const auto& list = param == Source ? factorySources() : factoryTargets();
        return (index >= 0 && index < (int) list.size()) ? list[(size_t) index].name.c_str() : "";
    }
    const int row = param == PedalType ? 1 : param == Model ? 2 : (param == Cabinet || param == CabBModel) ? 3 : -1;
    if (row >= 0)
        return (index >= 0 && index < 4 && choices[row][index] != nullptr) ? choices[row][index] : "";
    if (param == CabAPhase || param == CabBPhase)
        return index ? "Inverted" : "Normal";
    if (param == GateKey)
        return index ? "Enhanced DI" : "Guitar input";
    if (param == Transpose)
    {
        static const auto labels = []
        {
            std::array<std::string, 25> l;
            for (int k = 0; k <= 24; ++k)
                l[(size_t) k] = k == 12 ? std::string ("0 st") : (k > 12 ? "+" : "") + std::to_string (k - 12) + " st";
            return l;
        }();
        return (index >= 0 && index <= 24) ? labels[(size_t) index].c_str() : "";
    }
    return index ? "On" : "Off";
}

std::string format (int param, float value)
{
    const auto& d = defs[(size_t) param];
    if (d.steps)
        return option (param, (int) d.limit (value));

    char text[48];
    if (param == Rate)
        std::snprintf (text, sizeof text, "%.2f Hz", value);
    else if (param == CabAPan || param == CabBPan)
    {
        if (std::abs (value) < 0.5f)
            return "Center";
        std::snprintf (text, sizeof text, "%s %.0f", value < 0 ? "L" : "R", std::abs (value));
    }
    else if (param == CabADelay || param == CabBDelay)
        std::snprintf (text, sizeof text, "%.2f ms", value);
    else if (param == CompRatio)
        std::snprintf (text, sizeof text, "%.1f:1", value);
    else if (param == CompAttack)
        std::snprintf (text, sizeof text, value < 10 ? "%.1f ms" : "%.0f ms", value);
    else if (param == Chug)
        std::snprintf (text, sizeof text, value < 0.05f ? "0.0 dB" : "-%.1f dB", value);
    else if (param == Decay)
        std::snprintf (text, sizeof text, "%.1f s", value);
    else if (d.min < 0)
        std::snprintf (text, sizeof text, "%+.1f dB", value);
    else if (param == HighCut)
        std::snprintf (text, sizeof text, "%.2f kHz", value * 0.001f);
    else
        std::snprintf (text, sizeof text, "%.0f %s", value, d.unit);
    return text;
}

Section sectionOf (int param)
{
    if (param <= Solo || param == Transpose)
        return Section::Global;
    switch (param)
    {
        case Enhance: return Section::FX1;
        case Pedals: return Section::FX2;
        case Head: return Section::Amp;
        case Speaker: return Section::Cab;
        case Equalizer: return Section::EQ;
        case Post: return Section::FX3;
        default: break;
    }
    if (param <= Blend || param == Touch) return Section::FX1;
    if (param <= CompLevel) return Section::FX2;
    if (param <= Master || param == AmpDamping || param == AmpImpact || param == AmpGen2 || param == AmpResonance) return Section::Amp;
    if (param <= CabBPhase || param == CabGen2) return Section::Cab;
    if (param <= ChugFreq || (param >= FineFirst && param <= FineLast)) return Section::EQ;
    return Section::FX3;
}

int sectionSwitch (Section section)
{
    switch (section)
    {
        case Section::FX1: return Enhance;
        case Section::FX2: return Pedals;
        case Section::Amp: return Head;
        case Section::Cab: return Speaker;
        case Section::EQ: return Equalizer;
        case Section::FX3: return Post;
        case Section::Global: break;
    }
    return -1;
}
} // namespace strata
