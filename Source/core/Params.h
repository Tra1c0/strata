#pragma once

// Parameter table of the Strata signal chain. Order, ranges and defaults are taken
// unchanged from the 0.2 prototype (reference/strata-0.2/rig.h) so the legacy port
// renders identically. New modules will extend this table in later phases.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace strata
{
enum Param : int
{
    Input, Output, Bypass, Solo,
    Enhance, Pedals, Head, Speaker, Equalizer, Post,
    Source, Target, Match, Tight, Body, Pick, Comp, Refresh, Neural, Blend,
    Gate, Threshold, Release, Boost, Drive, Tone, Level, PedalType,
    GateKey, CompOn, CompThreshold, CompRatio, CompAttack, CompRelease, CompLevel,
    Model, Gain, Bass, Mid, Treble, Presence, Master,
    Cabinet, LowCut, HighCut, Focus, Room, CabLevel, CabMix, CabWithCapture,
    CabAOn, CabALevel, CabAPan, CabADelay, CabAPhase,
    CabBOn, CabBModel, CabBLevel, CabBPan, CabBDelay, CabBPhase,
    Band1, Band2, Band3, Band4, Band5, Band6, Band7, Band8, Chug, ChugFreq,
    Chorus, Rate, Delay, TimeMs, Feedback, Reverb, Decay, Doubler, DoublerSpread,
    Transpose,
    // Append only. Existing host and MIDI indices stay fixed.
    FineFirst, FineLast = FineFirst + 30,
    Touch, AmpDamping, AmpImpact, AmpGen2, AmpResonance, CabGen2, Count
};

struct Definition
{
    const char* id;   // stable host-facing identifier
    const char* name; // display name
    const char* unit;
    float min, max, def;
    int steps = 0;    // 0 = continuous, 1 = switch, >1 = choice with steps+1 entries

    float limit (float v) const
    {
        v = std::isfinite (v) ? std::clamp (v, min, max) : def;
        return steps ? std::round (v) : v;
    }
    float norm (float v) const { return (limit (v) - min) / (max - min); }
    float plain (float v) const { return limit (min + v * (max - min)); }
};

inline constexpr std::array<Definition, Count> defs {{
    { "input", "Input", "dB", -24, 24, 0 },
    { "output", "Output", "dB", -36, 12, -6 },
    { "bypass", "Bypass", "", 0, 1, 0, 1 },
    { "di_solo", "DI solo", "", 0, 1, 0, 1 },
    { "fx1_on", "DI enhancer", "", 0, 1, 1, 1 },
    { "fx2_on", "Pedals", "", 0, 1, 1, 1 },
    { "amp_on", "Amp", "", 0, 1, 1, 1 },
    { "cab_on", "Cab", "", 0, 1, 1, 1 },
    { "eq_on", "EQ", "", 0, 1, 1, 1 },
    { "fx3_on", "Post FX", "", 0, 1, 1, 1 },
    { "di_source", "Your pickup", "", 0, 2, 0, 2 },      // steps = factory source profiles - 1
    { "di_target", "Target pickup", "", 0, 6, 0, 6 },    // steps = factory target profiles - 1
    { "di_match", "Match", "%", 0, 100, 100 },
    { "di_tight", "Tightness", "%", 0, 100, 30 },
    { "di_body", "Body", "dB", -6, 6, 0 },
    { "di_pick", "Pick", "%", 0, 100, 50 },              // 50 % = the target profile's value
    { "di_comp", "Compression", "%", 0, 100, 50 },       // 50 % = the target profile's value
    { "di_refresh", "String refresh", "%", 0, 100, 0 },
    { "di_neural", "Neural layer", "%", 0, 100, 0 },
    { "di_mix", "DI mix", "%", 0, 100, 100 },
    { "gate_on", "Gate", "", 0, 1, 1, 1 },
    { "gate_threshold", "Threshold", "dB", -85, -20, -54 },
    { "gate_release", "Release", "ms", 5, 160, 29 },
    { "pedal_on", "Boost", "", 0, 1, 1, 1 },
    { "pedal_drive", "Drive", "%", 0, 100, 12 },
    { "pedal_tone", "Tone", "%", 0, 100, 62 },
    { "pedal_level", "Level", "dB", -12, 15, 4 },
    { "pedal_type", "Pedal", "", 0, 3, 0, 3 },
    // Phase 3. Defaults leave the prototype sound unchanged.
    { "gate_key", "Gate key", "", 0, 1, 0, 1 },          // 0 = guitar input, 1 = enhanced DI
    { "comp_on", "Compressor", "", 0, 1, 0, 1 },
    { "comp_threshold", "Comp threshold", "dB", -50, 0, -24 },
    { "comp_ratio", "Ratio", ":1", 1, 20, 4 },
    { "comp_attack", "Attack", "ms", 0.1f, 50, 8 },
    { "comp_release", "Comp release", "ms", 20, 800, 120 },
    { "comp_level", "Comp level", "dB", -12, 18, 0 },
    { "amp_model", "Amp model", "", 0, 3, 0, 3 },        // 3 = the loaded capture
    { "amp_gain", "Gain", "%", 0, 100, 53 },
    { "amp_bass", "Bass", "dB", -10, 10, -1 },
    { "amp_mid", "Mid", "dB", -10, 10, 1.5f },
    { "amp_treble", "Treble", "dB", -10, 10, 1 },
    { "amp_presence", "Presence", "dB", -8, 8, 1.4f },
    { "amp_master", "Master", "dB", -24, 6, -3 },
    { "cab_model", "Cabinet", "", 0, 3, 0, 3 },
    { "cab_lowcut", "Low cut", "Hz", 25, 200, 65 },
    { "cab_highcut", "High cut", "Hz", 3500, 15000, 8600 },
    { "cab_micedge", "Mic edge", "%", 0, 100, 32 },
    { "cab_room", "Room", "%", 0, 100, 6 },
    { "cab_level", "Cab level", "dB", -18, 12, 0 },
    { "cab_mix", "Cab mix", "%", 0, 100, 100 },
    { "cab_with_capture", "Use cab anyway", "", 0, 1, 0, 1 }, // cab after a capture that has one
    // Two impulse slots. Slot A takes its source from cab_model; the defaults leave the prototype sound unchanged.
    { "cab_a_on", "Slot A", "", 0, 1, 1, 1 },
    { "cab_a_level", "A level", "dB", -18, 12, 0 },
    { "cab_a_pan", "A pan", "%", -100, 100, 0 },
    { "cab_a_delay", "A delay", "ms", 0, 1, 0 },
    { "cab_a_phase", "A phase", "", 0, 1, 0, 1 },
    { "cab_b_on", "Slot B", "", 0, 1, 0, 1 },
    { "cab_b_model", "B cabinet", "", 0, 3, 0, 3 },
    { "cab_b_level", "B level", "dB", -18, 12, 0 },
    { "cab_b_pan", "B pan", "%", -100, 100, 0 },
    { "cab_b_delay", "B delay", "ms", 0, 1, 0 },
    { "cab_b_phase", "B phase", "", 0, 1, 0, 1 },
    { "eq_80", "80 Hz", "dB", -12, 12, 1 },
    { "eq_160", "160 Hz", "dB", -12, 12, 0 },
    { "eq_320", "320 Hz", "dB", -12, 12, -2.5f },
    { "eq_640", "640 Hz", "dB", -12, 12, 0 },
    { "eq_1k25", "1.25 kHz", "dB", -12, 12, 1 },
    { "eq_2k5", "2.5 kHz", "dB", -12, 12, 1.5f },
    { "eq_5k", "5 kHz", "dB", -12, 12, -1 },
    { "eq_10k", "10 kHz", "dB", -12, 12, -1 },
    { "eq_chug", "Chug", "dB", 0, 12, 0 },               // largest cut of the dynamic low band
    { "eq_chug_freq", "Chug frequency", "Hz", 60, 250, 120 },
    { "chorus_mix", "Chorus", "%", 0, 100, 0 },
    { "chorus_rate", "Rate", "Hz", 0.1f, 5, 0.65f },
    { "delay_mix", "Delay", "%", 0, 100, 0 },
    { "delay_time", "Time", "ms", 30, 950, 375 },
    { "delay_feedback", "Feedback", "%", 0, 82, 28 },
    { "reverb_mix", "Reverb", "%", 0, 100, 5 },
    { "reverb_decay", "Decay", "s", 0.3f, 6, 1.2f },
    { "doubler", "Doubler", "%", 0, 100, 0 },           // before the post effects
    { "doubler_spread", "Spread", "ms", 5, 30, 14 },
    // Phase 4. A choice so hosts show semitones: entry 12 is no change, 0 is -12, 24 is +12.
    { "transpose", "Transpose", "", 0, 24, 12, 24 },
    { "eq31_20", "Fine 20 Hz", "dB", -12, 12, 0 },
    { "eq31_25", "Fine 25 Hz", "dB", -12, 12, 0 },
    { "eq31_31p5", "Fine 31.5 Hz", "dB", -12, 12, 0 },
    { "eq31_40", "Fine 40 Hz", "dB", -12, 12, 0 },
    { "eq31_50", "Fine 50 Hz", "dB", -12, 12, 0 },
    { "eq31_63", "Fine 63 Hz", "dB", -12, 12, 0 },
    { "eq31_80", "Fine 80 Hz", "dB", -12, 12, 0 },
    { "eq31_100", "Fine 100 Hz", "dB", -12, 12, 0 },
    { "eq31_125", "Fine 125 Hz", "dB", -12, 12, 0 },
    { "eq31_160", "Fine 160 Hz", "dB", -12, 12, 0 },
    { "eq31_200", "Fine 200 Hz", "dB", -12, 12, 0 },
    { "eq31_250", "Fine 250 Hz", "dB", -12, 12, 0 },
    { "eq31_315", "Fine 315 Hz", "dB", -12, 12, 0 },
    { "eq31_400", "Fine 400 Hz", "dB", -12, 12, 0 },
    { "eq31_500", "Fine 500 Hz", "dB", -12, 12, 0 },
    { "eq31_630", "Fine 630 Hz", "dB", -12, 12, 0 },
    { "eq31_800", "Fine 800 Hz", "dB", -12, 12, 0 },
    { "eq31_1000", "Fine 1 kHz", "dB", -12, 12, 0 },
    { "eq31_1250", "Fine 1.25 kHz", "dB", -12, 12, 0 },
    { "eq31_1600", "Fine 1.6 kHz", "dB", -12, 12, 0 },
    { "eq31_2000", "Fine 2 kHz", "dB", -12, 12, 0 },
    { "eq31_2500", "Fine 2.5 kHz", "dB", -12, 12, 0 },
    { "eq31_3150", "Fine 3.15 kHz", "dB", -12, 12, 0 },
    { "eq31_4000", "Fine 4 kHz", "dB", -12, 12, 0 },
    { "eq31_5000", "Fine 5 kHz", "dB", -12, 12, 0 },
    { "eq31_6300", "Fine 6.3 kHz", "dB", -12, 12, 0 },
    { "eq31_8000", "Fine 8 kHz", "dB", -12, 12, 0 },
    { "eq31_10000", "Fine 10 kHz", "dB", -12, 12, 0 },
    { "eq31_12500", "Fine 12.5 kHz", "dB", -12, 12, 0 },
    { "eq31_16000", "Fine 16 kHz", "dB", -12, 12, 0 },
    { "eq31_20000", "Fine 20 kHz", "dB", -12, 12, 0 },
    { "di_touch", "Touch", "%", 0, 100, 0 },
    { "amp_damping", "Damping", "%", 0, 100, 0 },
    { "amp_impact", "Impact", "%", 0, 100, 0 },
    { "amp_gen2", "Gen 2", "", 0, 1, 0, 1 },
    { "amp_resonance", "Resonance", "dB", -8, 8, 0 },
    { "cab_gen2", "G2 cabinet", "", 0, 1, 0, 1 },
}};

inline constexpr std::array<double, 31> thirdOctaves {
    20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630,
    800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000
};
inline constexpr std::array<double, 8> broadCentres { 80, 160, 320, 640, 1250, 2500, 5000, 10000 };
static_assert (FineLast - FineFirst + 1 == (int) thirdOctaves.size());

// Semitones of the Transpose entry.
inline float semitones (float transposeIndex) { return transposeIndex - 12.0f; }

using Values = std::array<float, Count>;

Values defaults();

// Label of entry `index` of a choice or switch parameter.
const char* option (int param, int index);

// Display text of a value, e.g. "3.45 kHz", "+1.2 dB", "Ceramic 8".
std::string format (int param, float value);

enum class Section { Global, FX1, FX2, Amp, Cab, EQ, FX3 };

Section sectionOf (int param);

// The on/off parameter of a section (Enhance ... Post). Global has none and returns -1.
int sectionSwitch (Section section);

inline float db (float x) { return std::pow (10.0f, x * 0.05f); }
inline float mix (float x, float y, float a) { return x + (y - x) * a; }
inline float sanitize (float v) { return std::isfinite (v) ? std::clamp (v, -16.0f, 16.0f) : 0.0f; }
} // namespace strata
