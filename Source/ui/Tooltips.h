#pragma once

#include "core/Params.h"

namespace strata
{
// One-line help shown when the pointer rests on a control.
inline const char* tooltipFor (int param)
{
    switch (param)
    {
        case Input: return "Input trim before the chain. Aim for peaks around -12 to -6 dBFS on hard palm mutes.";
        case Output: return "Output level after the chain.";
        case Source: return "The pickup in your guitar. The enhancer removes its character before adding the target's.";
        case Target: return "The pickup sound to aim for.";
        case Match: return "How far to go from your pickup towards the target. 0 % = your pickup.";
        case Tight: return "Cuts low end before distortion. Higher = tighter palm mutes.";
        case Body: return "Lower mids of the DI signal.";
        case Pick: return "Pick attack above 1.5 kHz. 50 % = as the target profile suggests.";
        case Comp: return "Evens out level differences between notes. 50 % = as the target profile suggests.";
        case Refresh: return "Old strings lose their treble quickly. This holds the treble of each note up for longer.";
        case Neural: return "Adds the prototype's learned treble detail (trained on synthetic data). Lower it if pick noise or hiss gets too strong.";
        case Touch: return "Opens up the difference between light and hard picking before the amp. Start at 50% with DI compression low. Set input trim first."; 
        case Blend: return "Mix between the original DI and the enhanced DI.";
        case Solo: return "Hear the enhanced DI alone, before gate, pedal and amp.";
        case Threshold: return "Gate opening level. Raise until the pauses are quiet.";
        case Release: return "How fast the gate closes. Raise if held notes are cut off.";
        case Drive: return "Pedal drive.";
        case Tone: return "Pedal brightness.";
        case Level: return "Pedal output into the amp.";
        case PedalType: return "Pedal in front of the amp. Jade drive: mid hump and soft clipping, tightens the low end before high gain.";
        case Gate: return "Noise gate on or off.";
        case Boost: return "Pedal on or off.";
        case Model: return "Amp voicing, or the loaded capture.";
        case Gain: return "Preamp drive.";
        case Bass: case Mid: case Treble: return "Tone stack.";
        case Presence: return "Upper treble of the power stage.";
        case AmpResonance: return "Adjust the power-stage resonance in Gen 2. With other amps, shape 96 Hz before the cabinet.";
        case CabGen2: return "Use the modelled G2 cabinet responses and cone-to-edge microphone path for factory slots. User IRs keep their own response.";
        case AmpGen2: return "Switch the built-in amp to the second generation. Capture uses the selected NAM model.";
        case AmpDamping: return "Reduces sustained low end before distortion. Raise for tighter palm mutes, lower for more weight.";
        case AmpImpact: return "Accents pick attacks after distortion. Leave output headroom. Reduce if the pick gets too sharp.";
        case Master: return "Drives the power stage in Gen 2. Sets amp level on the original models and captures.";
        case Cabinet: return "Speaker cabinet, or your own impulse (User IR).";
        case LowCut: return "Removes rumble below this frequency.";
        case HighCut: return "Removes fizz above this frequency.";
        case Focus: return "Darker tone, like moving the microphone to the speaker edge.";
        case Room: return "Early reflections of the room.";
        case CabLevel: return "Cabinet output level.";
        case CabMix: return "Mix between amp without and with cabinet.";
        case CabWithCapture: return "Run this cabinet even when the loaded capture already contains one.";
        case CabAOn: case CabBOn: return "Impulse slot on or off. Both slots are added together.";
        case CabALevel: case CabBLevel: return "Level of this impulse slot.";
        case CabAPan: case CabBPan: return "Balance of this impulse slot between left and right.";
        case CabADelay: case CabBDelay: return "Delays this slot, like moving its microphone back. Small values change the tone when both slots play.";
        case CabAPhase: case CabBPhase: return "Inverts this slot. Use it when two microphones cancel each other.";
        case CabBModel: return "Second cabinet, or your own impulse (User IR).";
        case GateKey: return "What opens the gate: the guitar input, or the enhanced DI after FX 1 (follows its tightness and compression).";
        case CompOn: return "Compressor before the drive pedal.";
        case CompThreshold: return "Level above which the compressor works.";
        case CompRatio: return "How strongly levels above the threshold are reduced.";
        case CompAttack: return "How fast the compressor reacts. Longer lets the pick attack through.";
        case CompRelease: return "How fast the compressor lets go.";
        case CompLevel: return "Compressor output level.";
        case Chug: return "Dynamic low band: cuts the boom of palm mutes only while they hit. 0 dB = off.";
        case ChugFreq: return "Centre of the dynamic low band.";
        case Doubler: return "Adds a second, slightly different take on the right side, like a double-tracked guitar.";
        case DoublerSpread: return "Delay between the two takes. Longer sounds wider and looser.";
        case Transpose: return "Shifts the guitar up or down in semitones before the whole chain. Adds about 20 ms of delay while it is not 0.";
        case Chorus: return "Chorus amount. 0 % = off.";
        case Rate: return "Chorus speed.";
        case Delay: return "Delay amount. 0 % = off.";
        case TimeMs: return "Delay time.";
        case Feedback: return "Number of repeats.";
        case Reverb: return "Reverb amount. 0 % = off.";
        case Decay: return "Reverb time.";
        default: break;
    }
    if (param >= FineFirst && param <= FineLast)
        return "Third-octave level. Shift for fine changes, arrows for 0.1 dB, double-click for 0 dB.";
    if (param >= Band1 && param <= Band8)
        return "Boost or cut this octave band.";
    return "";
}
} // namespace strata
