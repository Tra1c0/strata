#include "cab/Impulse.h"

#include <TwoStageFFTConvolver.h>

#include <algorithm>
#include <cmath>

namespace strata::cab
{
namespace
{
constexpr double Pi = 3.14159265358979323846;

// Windowed-sinc resampler for short, offline signals. Low-passes at the lower of both Nyquist rates.
std::vector<float> resample (const std::vector<float>& x, double from, double to)
{
    if (std::abs (from - to) < 0.5)
        return x;
    const double ratio = to / from;
    const double cutoff = std::min (1.0, ratio); // relative to the input Nyquist rate
    const int half = 32;                         // taps on each side, in input samples at cutoff 1
    const double reach = half / cutoff;
    const size_t outLen = (size_t) std::ceil ((double) x.size() * ratio);
    std::vector<float> y (outLen);
    for (size_t i = 0; i < outLen; ++i)
    {
        const double t = (double) i / ratio;
        const long first = (long) std::ceil (t - reach), last = (long) std::floor (t + reach);
        double sum = 0;
        for (long k = std::max (0L, first); k <= std::min ((long) x.size() - 1, last); ++k)
        {
            const double d = (double) k - t;
            const double arg = Pi * d * cutoff;
            const double sinc = std::abs (arg) < 1e-9 ? 1.0 : std::sin (arg) / arg;
            const double w = 0.5 + 0.5 * std::cos (Pi * d / reach); // Hann window
            sum += x[(size_t) k] * sinc * w * cutoff;
        }
        y[i] = (float) sum;
    }
    return y;
}
} // namespace

std::vector<float> prepareImpulse (const std::vector<float>& mono, double fileRate, double hostRate, std::string& error)
{
    if (mono.empty() || ! (fileRate >= 8000 && fileRate <= 768000) || ! (hostRate >= 8000 && hostRate <= 768000))
    {
        error = "The impulse is empty or has an unusual sample rate.";
        return {};
    }
    for (float v : mono)
        if (! std::isfinite (v))
        {
            error = "The impulse contains invalid samples.";
            return {};
        }

    // Cut in the file's own rate first, so a long file is not resampled in full.
    std::vector<float> x (mono.begin(), mono.begin() + (long) std::min (mono.size(), (size_t) std::ceil (fileRate * MaxImpulseSeconds) + 64));
    auto y = resample (x, fileRate, hostRate);
    const size_t maxLen = (size_t) std::llround (hostRate * MaxImpulseSeconds);
    if (y.size() > maxLen)
    {
        y.resize (maxLen);
        const size_t fade = (size_t) std::llround (hostRate * FadeSeconds);
        for (size_t i = 0; i < fade; ++i)
            y[maxLen - 1 - i] *= (float) i / (float) fade;
    }

    double power = 0;
    for (float v : y)
        power += (double) v * v;
    // decodeIR() normalises a 48 kHz impulse to an energy of 0.45²; the same loudness at another rate
    // needs the energy scaled with 48000 / rate.
    power *= hostRate / 48000.0;
    if (power < 1.e-10)
    {
        error = "The impulse is silent.";
        return {};
    }
    const float gain = (float) (0.45 / std::sqrt (power));
    for (auto& v : y)
        v *= gain;
    return y;
}

std::unique_ptr<Convolver> Convolver::build (const std::vector<float>& impulse, double hostRate, std::string& error)
{
    try
    {
        std::unique_ptr<Convolver> c (new Convolver());
        c->rate = hostRate;
        c->taps = impulse.size();
        for (auto& channel : c->conv)
        {
            channel = std::make_unique<fftconvolver::TwoStageFFTConvolver>();
            if (! channel->init (64, 1024, impulse.data(), impulse.size()))
            {
                error = "The impulse could not be prepared.";
                return nullptr;
            }
        }
        return c;
    }
    catch (...)
    {
        error = "Not enough memory for the impulse.";
        return nullptr;
    }
}

Convolver::~Convolver() = default;

void Convolver::process (int channel, const float* in, float* out, int n)
{
    conv[channel & 1]->process (in, out, (size_t) n);
}
} // namespace strata::cab
