#include "core/Presets.h"

namespace strata
{
namespace
{
constexpr const char* names[ProgramCount] = {
    "Zero Offset", "Drop F#  /  Precision", "Polymeter", "Dead String Rescue",
    "Velvet Lead", "Clean Harmonics", "DI  /  Tracking",
};
} // namespace

const char* programName (int index)
{
    return (index >= 0 && index < ProgramCount) ? names[index] : "";
}

Values preset (int index)
{
    Values p = defaults();
    switch (index)
    {
        case 1:
            p[Tight] = 85; p[Pickup] = 2; p[Drive] = 7; p[Gain] = 49; p[Threshold] = -49;
            p[Release] = 16; p[LowCut] = 53; p[Presence] = 2; p[Attack] = 76; p[Band3] = -4;
            break;
        case 2:
            p[Cabinet] = 1; p[Model] = 1; p[PedalType] = 1; p[Level] = 1; p[Mid] = 3;
            p[Tight] = 74; p[Gain] = 56; p[Reverb] = 0;
            break;
        case 3:
            p[Neural] = 88; p[Blend] = 92; p[Comp] = 44; p[Attack] = 69; p[Resonance] = 4100;
            p[Tone] = 71; p[Presence] = 0; p[Gain] = 44;
            break;
        case 4:
            p[Model] = 1; p[Cabinet] = 2; p[Pickup] = 1; p[Comp] = 65; p[Threshold] = -67;
            p[Release] = 86; p[Drive] = 20; p[Delay] = 22; p[Reverb] = 19; p[Gain] = 64;
            p[Tight] = 28; p[HighCut] = 7200;
            break;
        case 5:
            p[Model] = 2; p[Cabinet] = 2; p[Pickup] = 1; p[Boost] = 0; p[Threshold] = -73;
            p[Release] = 110; p[Gain] = 35; p[Master] = 2; p[Chorus] = 28; p[Delay] = 18;
            p[Reverb] = 26; p[Decay] = 2.7f; p[Tight] = 18; p[Blend] = 52;
            break;
        case 6:
            p[Solo] = 1; p[Output] = 0;
            break;
        default:
            break;
    }
    return p;
}
} // namespace strata
