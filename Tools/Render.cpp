// Offline render through the complete plug-in processor.
// Usage: rh_render in.wav out.wav [preset=Cello] [learn=1] [parameterId=value ...]
// learn=1 plays the file twice: the first pass fills the resonance memory and approves what was found.
#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3)
    {
        std::puts ("usage: rh_render in.wav out.wav [preset=NAME] [learn=1] [parameterId=value ...]");
        return 2;
    }
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (cwd.getChildFile (argv[1])));
    if (in == nullptr)
    {
        std::puts ("cannot read input");
        return 1;
    }
    const int ch = juce::jmin (2, (int)in->numChannels), n = (int)in->lengthInSamples, block = 512;
    juce::AudioBuffer<float> audio (ch, n);
    in->read (&audio, 0, n, 0, true, true);

    ResonanceHunterProcessor p;
    bool learn = false;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String a (argv[i]), key = a.upToFirstOccurrenceOf ("=", false, false), v = a.fromFirstOccurrenceOf ("=", false, false);
        if (key == "preset")
        {
            if (p.presets.load (v, true).failed())
                return std::puts ("no such preset"), 1;
        }
        else if (key == "learn")
            learn = v.getIntValue() != 0;
        else if (p.state.getParameter (key) != nullptr)
            p.params.set (key, v.getFloatValue());
        else
            return std::printf ("no such parameter: %s\n", key.toRawUTF8()), 1;
    }
    p.setPlayConfigDetails (ch, ch, in->sampleRate, block);
    p.setNonRealtime (true);
    p.prepareToPlay (in->sampleRate, block);
    juce::MidiBuffer midi;
    auto& mem = p.engine.analysis.memory;
    auto pass = [&] (juce::AudioBuffer<float>& b)
    {
        for (int pos = 0; pos < n; pos += block)
        {
            juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), ch, pos, juce::jmin (block, n - pos));
            p.processBlock (view, midi);
        }
    };
    if (learn)
    {
        juce::AudioBuffer<float> first (audio);
        mem.startLearning (n / in->sampleRate);
        pass (first);
        mem.stopLearning();
        for (auto& e : mem.copy())
            mem.setApproval (e.id, rh::Approval::Approved);
        std::fputs (mem.toCsv().c_str(), stdout);
    }
    pass (audio);
    const auto f = cwd.getChildFile (argv[2]);
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (
        os, juce::AudioFormatWriterOptions().withSampleRate (in->sampleRate).withNumChannels (ch).withBitsPerSample (24)));
    return w != nullptr && w->writeFromAudioSampleBuffer (audio, 0, n) ? 0 : 1;
}
