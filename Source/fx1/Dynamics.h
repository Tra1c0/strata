#pragma once

namespace strata::fx1
{
// Compression (evens out notes) and pick shaping (emphasises the attack above 1.5 kHz).
// comp and pick are 0 ... 4 (1 = the profile value at 50 %); both 0 leave the signal untouched.
class Dynamics
{
public:
    void prepare (double sampleRate);
    void set (float comp, float pick);
    float tick (float x);

private:
    double sr = 48000;
    float comp = 0, pick = 0;
    float ratio = 1, threshold = 0, makeup = 1;
    float envAttack = 0, envRelease = 0, env = 0;
    float lpCoeff = 0, lp = 0, fastCoeff = 0, slowCoeff = 0, fast = 0, slow = 0;
};
} // namespace strata::fx1
