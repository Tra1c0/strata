#pragma once

// One loaded Neural Amp Modeler capture (.nam), ready for the audio thread.

#include <functional>
#include <memory>
#include <string>

namespace nam { class DSP; }
namespace dsp { template <typename T, int NCHANS, size_t A> class ResamplingContainer; }

namespace strata::amp
{
enum class Quality { Full, Lite };

struct CaptureInfo
{
    std::string name;         // metadata "name", may be empty
    double modelRate = 48000; // training sample rate
    bool cabIncluded = false; // gear_type says the capture contains a cabinet
    bool gearKnown = false;   // the file names a gear_type at all
    bool hasLoudness = false;
    double loudness = 0;      // dB
    bool hasInputLevel = false;
    double inputLevelDbu = 0; // interface level that gave 0 dBFS when capturing
    bool slimmable = false;   // offers Full / Lite
};

// True for the gear types whose capture already contains a cabinet.
bool isCabIncluded (const std::string& gearType);

// Input trim that makes the capture see the level it was trained with:
// interfaceDbu - inputLevelDbu, or 0 when disabled or unknown.
double calibrationDb (const CaptureInfo& info, bool enabled, double interfaceDbu);

class Capture
{
public:
    ~Capture();

    // Parses, builds, resets and prewarms a model for `hostRate`. Allocates; never call on the
    // audio thread. Returns nullptr and a message in `error` if the text is no usable capture.
    static std::unique_ptr<Capture> load (const std::string& json, double hostRate, Quality quality,
                                          double inputTrimDb, std::string& error);

    // Audio thread. n <= BlockSize.
    void process (const float* in, float* out, int n);

    int latency() const { return delay; }
    double hostRate() const { return rate; }
    Quality quality() const { return mode; }
    const CaptureInfo& info() const { return meta; }

    // Linear gain that brings the output to -18 dB loudness (1 without loudness data).
    float outputGain() const { return outGain; }
    float inputGain() const { return inGain; }

private:
    Capture();

    using Resampler = dsp::ResamplingContainer<float, 1, 12>;

    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<Resampler> resampler;
    std::function<void (float**, float**, int)> run;
    CaptureInfo meta;
    double rate = 48000;
    Quality mode = Quality::Full;
    float outGain = 1, inGain = 1;
    int delay = 0;
};
} // namespace strata::amp
