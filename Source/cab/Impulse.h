#pragma once

#include <memory>
#include <string>
#include <vector>

namespace fftconvolver { class TwoStageFFTConvolver; }

namespace strata::cab
{
// Longest impulse a slot plays, in seconds. Longer files are cut with a short fade.
inline constexpr double MaxImpulseSeconds = 1.0;
inline constexpr double FadeSeconds = 0.010;

// Turns the samples of an impulse file (mono, any rate) into the form a slot plays:
// resampled to the host rate, at most one second long with a 10 ms fade at a cut, normalised so
// that its energy matches decodeIR() at any rate. Returns an empty vector and sets `error`
// if the samples are unusable (empty, silent, not finite).
std::vector<float> prepareImpulse (const std::vector<float>& mono, double fileRate, double hostRate,
                                   std::string& error);

// A zero-latency convolver for one impulse, for both channels. Built off the audio thread;
// process() never allocates.
class Convolver
{
public:
    // Builds a convolver for an impulse already prepared for `hostRate`. Never throws.
    static std::unique_ptr<Convolver> build (const std::vector<float>& impulse, double hostRate, std::string& error);

    ~Convolver();

    // Audio thread. Channel 0 or 1; any n.
    void process (int channel, const float* in, float* out, int n);

    double hostRate() const { return rate; }
    size_t length() const { return taps; }

private:
    Convolver() = default;

    std::unique_ptr<fftconvolver::TwoStageFFTConvolver> conv[2];
    double rate = 48000;
    size_t taps = 0;
};
} // namespace strata::cab
