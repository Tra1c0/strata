#include "amp/Capture.h"

#include "core/Module.h"

#include <NAM/dsp.h>
#include <NAM/get_dsp.h>
#include <NAM/slimmable.h>
// The resampler comes from iPlug2 and expects two of its constants.
namespace iplug
{
inline constexpr double PI = 3.14159265358979323846;
}
#ifndef DEFAULT_BLOCK_SIZE
    #define DEFAULT_BLOCK_SIZE 512
#endif
#include <dsp/ResamplingContainer/ResamplingContainer.h>

#include <cmath>

namespace strata::amp
{
bool isCabIncluded (const std::string& gearType)
{
    return gearType == "full-rig" || gearType == "amp-cab" || gearType == "amp_cab" || gearType == "amp_pedal_cab";
}

double calibrationDb (const CaptureInfo& info, bool enabled, double interfaceDbu)
{
    return enabled && info.hasInputLevel ? interfaceDbu - info.inputLevelDbu : 0.0;
}

namespace
{
// NAM core only asserts the LSTM weight count and would read past the end of a short list.
bool lstmWeightsMatch (const nlohmann::json& config)
{
    if (config.value ("architecture", "") != "LSTM")
        return true;
    const auto& c = config.at ("config");
    const long long layers = c.at ("num_layers").get<long long>();
    const long long in = c.at ("input_size").get<long long>();
    const long long h = c.at ("hidden_size").get<long long>();
    const long long out = c.value ("out_channels", 1LL);
    if (layers < 1 || layers > 64 || in < 1 || in > 4096 || h < 1 || h > 4096 || out < 1 || out > 64)
        return false;
    long long expected = 0;
    for (long long i = 0; i < layers; ++i)
        expected += 4 * h * ((i == 0 ? in : h) + h) + 4 * h + 2 * h;
    expected += out * h + out;
    return config.at ("weights").is_array() && (long long) config.at ("weights").size() == expected;
}
} // namespace

Capture::Capture() = default;
Capture::~Capture() = default;

std::unique_ptr<Capture> Capture::load (const std::string& json, double hostRate, Quality quality,
                                        double inputTrimDb, std::string& error)
{
    error.clear();
    if (! (hostRate >= 8000 && hostRate <= 768000))
    {
        error = "Invalid sample rate.";
        return nullptr;
    }
    try
    {
        const auto config = nlohmann::json::parse (json);
        if (! config.is_object() || ! config.contains ("architecture") || ! config.contains ("weights"))
        {
            error = "Not a Neural Amp Modeler capture.";
            return nullptr;
        }

        if (! lstmWeightsMatch (config))
        {
            error = "The capture's weights do not match its architecture.";
            return nullptr;
        }

        std::unique_ptr<Capture> c (new Capture());
        nam::dspData data;
        c->model = nam::get_dsp (config, data, nam::DspLoadOptions { false });
        if (c->model == nullptr)
        {
            error = "The capture could not be built.";
            return nullptr;
        }

        auto& m = c->meta;
        const auto& meta = data.metadata;
        if (meta.is_object())
        {
            if (meta.contains ("name") && meta["name"].is_string())
                m.name = meta["name"].get<std::string>();
            if (meta.contains ("gear_type") && meta["gear_type"].is_string())
            {
                m.gearKnown = true;
                m.cabIncluded = isCabIncluded (meta["gear_type"].get<std::string>());
            }
        }
        if (c->model->NumInputChannels() != 1 || c->model->NumOutputChannels() != 1)
        {
            error = "Only mono captures are supported.";
            return nullptr;
        }
        m.modelRate = c->model->GetExpectedSampleRate() > 0 ? c->model->GetExpectedSampleRate() : 48000.0;
        m.hasLoudness = c->model->HasLoudness();
        m.loudness = m.hasLoudness ? c->model->GetLoudness() : 0.0;
        m.hasInputLevel = c->model->HasInputLevel();
        m.inputLevelDbu = m.hasInputLevel ? c->model->GetInputLevel() : 0.0;

        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (c->model.get()))
        {
            m.slimmable = true;
            slim->SetSlimmableSize (quality == Quality::Lite ? 0.0 : 1.0);
        }

        c->rate = hostRate;
        c->mode = quality;
        c->outGain = m.hasLoudness ? (float) std::pow (10.0, (-18.0 - m.loudness) / 20.0) : 1.0f;
        c->inGain = (float) std::pow (10.0, inputTrimDb / 20.0);

        const bool resample = std::abs (m.modelRate - hostRate) > 0.5 && ! c->model->SupportsArbitrarySampleRate();
        if (resample)
        {
            c->resampler = std::make_unique<Resampler> (m.modelRate);
            c->resampler->Reset (hostRate, BlockSize);
            const int inner = (int) std::ceil (BlockSize * m.modelRate / hostRate) + 1;
            c->model->ResetAndPrewarm (m.modelRate, inner);
            c->delay = c->resampler->GetLatency();
            nam::DSP* dsp = c->model.get();
            c->run = [dsp] (float** in, float** out, int n) { dsp->process (in, out, n); };
        }
        else
        {
            c->model->ResetAndPrewarm (hostRate, BlockSize);
        }
        return c;
    }
    catch (const std::exception& e)
    {
        error = std::string ("The capture could not be read: ") + e.what();
    }
    catch (...)
    {
        error = "The capture could not be read.";
    }
    return nullptr;
}

void Capture::process (const float* in, float* out, int n)
{
    float x[BlockSize];
    for (int i = 0; i < n; ++i)
        x[i] = in[i] * inGain;
    float* ins[1] = { x };
    float* outs[1] = { out };
    if (resampler)
        resampler->ProcessBlock (ins, outs, n, run);
    else
        model->process (ins, outs, n);
    for (int i = 0; i < n; ++i)
        out[i] = std::isfinite (out[i]) ? out[i] * outGain : 0.0f;
}
} // namespace strata::amp
