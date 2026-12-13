// Offline renderer: runs a WAV file through the Strata engine, for tests, A/B and analysis.
#include "Args.h"

#include "amp/AmpSlot.h"
#include "core/Engine.h"
#include "core/Presets.h"
#include "legacy/IrDecode.h"

#include <iostream>
#include <juce_audio_formats/juce_audio_formats.h>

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
    juce::AudioBuffer<float> output (2, frames);
    for (int pos = 0; pos < frames; pos += args->block)
    {
        const int n = std::min (args->block, frames - pos);
        engine.process (values, input.getReadPointer (0) + pos, channels > 1 ? input.getReadPointer (1) + pos : nullptr,
                        output.getWritePointer (0) + pos, output.getWritePointer (1) + pos, n);
    }

    const juce::File outFile (args->out);
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    auto stream = outFile.createOutputStream();
    if (stream == nullptr)
    {
        std::cerr << "strata-render: cannot write " << args->out << "\n";
        return 2;
    }
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (reader->sampleRate)
                             .withNumChannels (2)
                             .withBitsPerSample (32)
                             .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    std::unique_ptr<juce::OutputStream> out (stream.release());
    auto writer = wav.createWriterFor (out, options);
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (output, 0, frames))
    {
        std::cerr << "strata-render: cannot write " << args->out << "\n";
        return 2;
    }
    std::cout << "rendered " << frames << " frames at " << reader->sampleRate << " Hz to " << args->out << "\n";
    return 0;
}
