#include "core/Presets.h"

namespace strata
{
namespace
{
constexpr const char* names[ProgramCount] = {
    "Zero Offset", "Drop F#  /  Precision", "Polymeter", "Dead String Rescue",
    "Velvet Lead", "Clean Harmonics", "DI  /  Tracking",
    "G2  /  Obsidian II", "G2  /  Copper II", "G2  /  Glass II",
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
            p[Tight] = 85; p[Target] = 2; p[Drive] = 7; p[Gain] = 49; p[Threshold] = -49;
            p[Release] = 16; p[LowCut] = 53; p[Presence] = 2; p[Pick] = 70; p[Band3] = -4;
            break;
        case 2:
            p[Cabinet] = 1; p[Model] = 1; p[PedalType] = 1; p[Level] = 1; p[Mid] = 3;
            p[Tight] = 74; p[Gain] = 56; p[Reverb] = 0; p[Target] = 4;
            break;
        case 3:
            p[Refresh] = 70; p[Neural] = 40; p[Target] = 6; p[Pick] = 65;
            p[Tone] = 71; p[Presence] = 0; p[Gain] = 44;
            break;
        case 4:
            p[Model] = 1; p[Cabinet] = 2; p[Target] = 1; p[Comp] = 70; p[Threshold] = -67;
            p[Release] = 86; p[Drive] = 20; p[Delay] = 22; p[Reverb] = 19; p[Gain] = 64;
            p[Tight] = 28; p[HighCut] = 7200;
            break;
        case 5:
            p[Model] = 2; p[Cabinet] = 2; p[Target] = 3; p[Boost] = 0; p[Threshold] = -73;
            p[Release] = 110; p[Gain] = 35; p[Master] = 2; p[Chorus] = 28; p[Delay] = 18;
            p[Reverb] = 26; p[Decay] = 2.7f; p[Tight] = 18; p[Blend] = 80;
            break;
        case 6:
            p[Solo] = 1; p[Output] = 0;
            break;
        case 7:
        case 8:
        case 9:
            p[CabGen2] = p[AmpGen2] = 1; p[Model] = (float) (index - 7);
            p[Match] = 18; p[Comp] = 0; p[Pick] = 50; p[Tight] = 30;
            p[Boost] = p[Post] = 0; p[Threshold] = -65; p[Release] = 38;
            p[Bass] = p[Mid] = p[Treble] = p[Presence] = p[Master] = 0;
            for (int i = Band1; i <= Band8; ++i) p[(size_t) i] = 0;
            p[Chug] = p[Room] = 0; p[Focus] = 30; p[HighCut] = 10000;
            if (index == 7)
            {
                p[Gain] = 45; p[AmpDamping] = 78; p[AmpImpact] = 85;
                p[Bass] = -2; p[Treble] = 3.5f; p[Touch] = 35; p[AmpResonance] = -1;
                p[LowCut] = 69; p[Presence] = 3; p[Output] = -2;
            }
            else if (index == 8)
            {
                p[Gain] = 61; p[AmpDamping] = 24; p[AmpImpact] = 31;
                p[Cabinet] = 1; p[LowCut] = 56; p[Output] = -5; p[Treble] = 3; p[Presence] = 2;
            }
            else
            {
                p[Gain] = 42; p[AmpImpact] = 13; p[Gate] = 0; p[Tight] = 12;
                p[Cabinet] = 2; p[LowCut] = 48; p[Output] = 5.5f; p[Treble] = 3; p[Presence] = 3;
            }
            break;
        default:
            break;
    }
    return p;
}
} // namespace strata
