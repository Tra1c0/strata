// Offline renderer: runs a WAV file through the Strata engine, for tests, A/B and analysis.
#include "Args.h"

#include "amp/AmpSlot.h"
#include "core/Engine.h"
#include "core/Presets.h"
#include "legacy/IrDecode.h"

#include <iostream>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_cryptography/juce_cryptography.h>

namespace
{
juce::String sha256 (const juce::File& file)
{
    juce::FileInputStream stream (file);
    return stream.openedOk() ? juce::SHA256 (stream).toHexString() : juce::String();
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double rate)
{
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr)
        return false;
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (rate)
                             .withNumChannels (buffer.getNumChannels())
                             .withBitsPerSample (32)
                             .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    std::unique_ptr<juce::OutputStream> out (stream.release());
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (out, options);
    return writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

// Collects the engine's measuring points into whole-file buffers.
struct Taps
{
    static constexpr const char* names[] = { "di", "fx2", "amp", "cab" };
    std::array<juce::AudioBuffer<float>, 4> buffers;
    std::array<int, 4> written {};

    static void collect (void* context, strata::Engine::Tap point, const float* l, const float* r, int n)
    {
        auto& self = *static_cast<Taps*> (context);
        const auto k = (size_t) point;
        if (k >= self.buffers.size())
            return; // the output is the rendered file itself
        auto& b = self.buffers[k];
        const int at = self.written[k];
        const int count = std::min (n, b.getNumSamples() - at);
        if (count <= 0)
            return;
        b.copyFrom (0, at, l, count);
        b.copyFrom (1, at, r, count);
        self.written[k] = at + count;
    }
};

juce::File tapFile (const juce::File& out, const char* name)
{
    return out.getSiblingFile (out.getFileNameWithoutExtension() + "-" + name + ".wav");
}
} // namespace

int main (int argc, char* argv[])
{
    std::string error;
    const auto args = strata::parseArgs (argc, argv, error);
    if (! args)
    {
        std::cerr << "strata-render: " << error << "\n" << strata::usage << "\n";
        return 2;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (args->in)));
    if (reader == nullptr || reader->numChannels < 1 || reader->lengthInSamples <= 0)
    {
        std::cerr << "strata-render: cannot read " << args->in << "\n";
        return 2;
    }

    strata::IrExchange irs;
    if (! args->ir.empty())
    {
        juce::MemoryBlock data;
        strata::Impulse ir;
        const bool read = juce::File (args->ir).loadFileAsData (data);
        const auto* bytes = static_cast<const uint8_t*> (data.getData());
        if (! read || ! strata::decodeIR (std::vector<uint8_t> (bytes, bytes + data.getSize()), ir))
        {
            std::cerr << "strata-render: unusable impulse " << args->ir << "\n";
            return 2;
        }
        irs.publish (ir);
    }

    auto values = strata::preset (args->preset);
    for (auto [index, value] : args->sets)
        values[(size_t) index] = value;

    const int frames = (int) reader->lengthInSamples;
    const int channels = (int) std::min (2u, reader->numChannels);
    juce::AudioBuffer<float> input (channels, frames);
    reader->read (&input, 0, frames, 0, true, channels > 1);

    strata::Tuner tuner;
    strata::Engine engine (irs, tuner);
    engine.prepare ((float) reader->sampleRate);

    // A capture replaces the amp: the model switches to "Capture" unless --set amp_model says otherwise.
    if (! args->capture.empty())
    {
        const juce::File file (args->capture);
        std::string message;
        auto capture = file.existsAsFile()
                           ? strata::amp::Capture::load (file.loadFileAsString().toStdString(), reader->sampleRate,
                                                         strata::amp::Quality::Full, 0.0, message)
                           : nullptr;
        if (capture == nullptr)
        {
            std::cerr << "strata-render: unusable capture " << args->capture << (message.empty() ? "" : ": ")
                      << message << "\n";
            return 2;
        }
        bool modelSet = false;
        for (auto [index, value] : args->sets)
            modelSet = modelSet || index == strata::Model;
        if (! modelSet)
            values[(size_t) strata::Model] = (float) strata::amp::CaptureModel;
        engine.amp().captures().post (std::move (capture));
    }
    engine.setInputChannel (args->inputChannel);
    Taps taps;
    if (args->taps)
    {
        for (auto& b : taps.buffers)
            b.setSize (2, frames);
        engine.setTap (&Taps::collect, &taps);
    }
    juce::AudioBuffer<float> output (2, frames);
    for (int pos = 0; pos < frames; pos += args->block)
    {
        const int n = std::min (args->block, frames - pos);
        engine.process (values, input.getReadPointer (0) + pos, channels > 1 ? input.getReadPointer (1) + pos : nullptr,
                        output.getWritePointer (0) + pos, output.getWritePointer (1) + pos, n);
    }

    const juce::File outFile (args->out);
    if (! writeWav (outFile, output, reader->sampleRate))
    {
        std::cerr << "strata-render: cannot write " << args->out << "\n";
        return 2;
    }
    if (args->taps)
        for (size_t k = 0; k < taps.buffers.size(); ++k)
            if (! writeWav (tapFile (outFile, Taps::names[k]), taps.buffers[k], reader->sampleRate))
            {
                std::cerr << "strata-render: cannot write " << tapFile (outFile, Taps::names[k]).getFullPathName() << "\n";
                return 2;
            }

    if (! args->log.empty())
    {
        auto fileEntry = [] (const juce::File& file)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("path", file.getFullPathName());
            o->setProperty ("sha256", sha256 (file));
            return juce::var (o);
        };
        auto* root = new juce::DynamicObject();
        root->setProperty ("renderer", "strata-render " STRATA_VERSION);
        auto inEntry = fileEntry (juce::File (args->in));
        inEntry.getDynamicObject()->setProperty ("sample_rate", reader->sampleRate);
        inEntry.getDynamicObject()->setProperty ("channels", (int) reader->numChannels);
        inEntry.getDynamicObject()->setProperty ("frames", frames);
        root->setProperty ("input", inEntry);
        root->setProperty ("input_channel", args->inputChannel + 1);
        root->setProperty ("preset", args->preset);
        root->setProperty ("block", args->block);
        if (! args->capture.empty())
        {
            auto entry = fileEntry (juce::File (args->capture));
            auto* o = entry.getDynamicObject();
            if (const auto* playing = engine.amp().playing())
            {
                const auto& info = playing->info();
                o->setProperty ("name", juce::String (info.name));
                o->setProperty ("model_rate", info.modelRate);
                o->setProperty ("gear_known", info.gearKnown);
                o->setProperty ("cab_included", info.cabIncluded);
                o->setProperty ("input_level_dbu", info.hasInputLevel ? juce::var (info.inputLevelDbu) : juce::var());
                o->setProperty ("loudness_db", info.hasLoudness ? juce::var (info.loudness) : juce::var());
                o->setProperty ("latency_samples", playing->latency());
                o->setProperty ("input_gain_db", juce::Decibels::gainToDecibels (playing->inputGain(), -200.0f));
                o->setProperty ("output_match_db", juce::Decibels::gainToDecibels (playing->outputGain(), -200.0f));
            }
            root->setProperty ("capture", entry);
        }
        if (! args->ir.empty())
            root->setProperty ("ir", fileEntry (juce::File (args->ir)));
        auto* parameters = new juce::DynamicObject();
        for (int p = 0; p < strata::Count; ++p)
            parameters->setProperty (strata::defs[(size_t) p].id, values[(size_t) p]);
        root->setProperty ("parameters", juce::var (parameters));
        auto* trims = new juce::DynamicObject();
        trims->setProperty ("input_db", values[(size_t) strata::Input]);
        trims->setProperty ("amp_gain", values[(size_t) strata::Gain]);
        trims->setProperty ("amp_master", values[(size_t) strata::Master]);
        trims->setProperty ("output_db", values[(size_t) strata::Output]);
        root->setProperty ("trims", juce::var (trims));
        auto outEntry = fileEntry (outFile);
        outEntry.getDynamicObject()->setProperty ("peak_dbfs",
            juce::Decibels::gainToDecibels (output.getMagnitude (0, frames), -200.0f));
        root->setProperty ("output", outEntry);
        if (args->taps)
        {
            auto* t = new juce::DynamicObject();
            for (size_t k = 0; k < taps.buffers.size(); ++k)
                t->setProperty (Taps::names[k], fileEntry (tapFile (outFile, Taps::names[k])));
            root->setProperty ("taps", juce::var (t));
        }
        if (! juce::File (args->log).replaceWithText (juce::JSON::toString (juce::var (root))))
        {
            std::cerr << "strata-render: cannot write " << args->log << "\n";
            return 2;
        }
    }
    std::cout << "rendered " << frames << " frames at " << reader->sampleRate << " Hz to " << args->out << "\n";
    return 0;
}
