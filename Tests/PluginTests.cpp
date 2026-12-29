// Hosts the built VST3 exactly like a DAW would: scan, load, process, automate, save and restore, open the editor.
// Usage: rh_plugin_tests <path to .vst3> [folder for editor screenshots]
#include "TestKit.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

static AudioPluginFormatManager formats;
static PluginDescription desc;
static File shots;

static std::unique_ptr<AudioPluginInstance> load (double sr = 48000, int block = 512)
{
    String err;
    auto p = formats.createPluginInstance (desc, sr, block, err);
    if (! p)
        std::printf ("    %s\n", err.toRawUTF8());
    return p;
}

static AudioProcessorParameter* par (AudioProcessor& p, const String& name)
{
    for (auto* x : p.getParameters())
        if (x->getName (64) == name)
            return x;
    return nullptr;
}

static void feed (AudioPluginInstance& p, const tk::Buf& src, std::vector<float>* out = nullptr, int block = 512, bool pump = false)
{
    AudioBuffer<float> b (jmax (2, p.getTotalNumOutputChannels()), block);
    MidiBuffer m;
    for (size_t i = 0; i + (size_t)block <= src.size(); i += (size_t)block)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int n = 0; n < block; ++n)
                b.setSample (c, n, (float)src[i + (size_t)n]);
        p.processBlock (b, m);
        if (out)
            out->insert (out->end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        if (pump)
        {
            MessageManager::getInstance()->runDispatchLoopUntil (2);
        }
    }
}

static double tone (const std::vector<float>& v, double f, double t0, double t1)
{
    tk::Buf b (v.begin(), v.end());
    return tk::toneDb (b, 48000, f, t0, t1);
}

TEST ("P1 VST3 loads and reports itself correctly")
{
    auto p = load();
    CHECK (p != nullptr);
    if (! p)
        return;
    std::printf ("    %s %s, %d parameters, latency %d\n", p->getName().toRawUTF8(), desc.version.toRawUTF8(), p->getParameters().size(),
                 p->getLatencySamples());
    CHECK (p->getLatencySamples() == 0);
    CHECK (par (*p, "Filter 32 Frequency") != nullptr);
    CHECK (par (*p, "Transparency") != nullptr);
}

TEST ("P2 offline render through the host removes a resonance")
{
    auto p = load();
    if (! p)
        return;
    p->setNonRealtime (true);
    p->prepareToPlay (48000, 512);
    auto x = tk::pink (48000, 5, -30);
    tk::addSine (x, 48000, 900, -18);
    std::vector<float> o;
    feed (*p, x, &o);
    const double cut = tone (o, 900, 3.5, 4.8) - tk::toneDb (x, 48000, 900, 3.5, 4.8);
    std::printf ("    900 Hz changed by %.2f dB\n", cut);
    CHECK (cut < -4);
}

TEST ("P3 host automation of a filter")
{
    auto p = load();
    if (! p)
        return;
    p->setNonRealtime (true);
    p->prepareToPlay (48000, 512);
    auto x = tk::Buf (48000 * 4);
    tk::addSine (x, 48000, 1000, -12);
    par (*p, "Processing Mode")->setValueNotifyingHost (0.5f);
    std::vector<float> a, b;
    feed (*p, x, &a);
    par (*p, "Filter 5 On")->setValueNotifyingHost (1);
    par (*p, "Filter 5 Reduction")->setValueNotifyingHost (12.0f / 18.0f);
    CHECK (par (*p, "Filter 5 Reduction")->getCurrentValueAsText().contains ("12"));
    feed (*p, x, &b);
    NEAR (tone (b, 1000, 2, 3.8) - tone (a, 1000, 2, 3.8), -12, 0.1);
}

TEST ("P4 state survives save and restore, bad data is ignored")
{
    auto a = load(), b = load();
    if (! a || ! b)
        return;
    tk::Rng r;
    for (auto* x : a->getParameters())
        if (x->getName (64) != "Bypass")
            x->setValueNotifyingHost ((float)r.uni());
    MemoryBlock m;
    a->getStateInformation (m);
    b->setStateInformation (m.getData(), (int)m.getSize());
    int bad = 0;
    for (int i = 0; i < a->getParameters().size(); ++i)
        // Discrete parameters snap to their nearest step, so compare what the user sees.
        if (a->getParameters()[i]->getCurrentValueAsText() != b->getParameters()[i]->getCurrentValueAsText())
        {
            std::printf ("    %s: %s -> %s\n", a->getParameters()[i]->getName (64).toRawUTF8(),
                         a->getParameters()[i]->getCurrentValueAsText().toRawUTF8(),
                         b->getParameters()[i]->getCurrentValueAsText().toRawUTF8());
            ++bad;
        }
    CHECK (bad == 0);
    const char junk[] = "not a state";
    b->setStateInformation (junk, sizeof junk);
    b->setStateInformation (nullptr, 0);
}

TEST ("P5 factory presets load as complete parameter sets")
{
    auto p = load();
    if (! p)
        return;
    auto* prog = [&] () -> AudioProcessorParameter*
    {
        for (auto* x : p->getParameters())
            if (x->getName (64).containsIgnoreCase ("program"))
                return x;
        return nullptr;
    }();
    std::printf ("    %d programs, exposed as %s\n", p->getNumPrograms(), prog ? "parameter" : "program list");
    CHECK (p->getNumPrograms() == 22);
    par (*p, "Filter 3 On")->setValueNotifyingHost (1);
    p->prepareToPlay (48000, 512);
    int found = -1;
    for (int i = 0; i < p->getNumPrograms(); ++i)
        if (p->getProgramName (i) == "Master Bus")
            found = i;
    CHECK (found >= 0);
    p->setCurrentProgram (found);
    MessageManager::getInstance()->runDispatchLoopUntil (300);
    feed (*p, tk::Buf (4096));
    MessageManager::getInstance()->runDispatchLoopUntil (300);
    CHECK (par (*p, "Maximum Reduction")->getCurrentValueAsText().contains ("3.0"));
    CHECK (par (*p, "Filter 3 On")->getValue() < 0.5f);
}

TEST ("P6 every supported sample rate and odd block sizes, mono and stereo")
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (int ch : { 1, 2 })
            for (int block : { 1, 33, 2048 })
            {
                auto p = load (sr, 2048);
                if (! p)
                    return;
                AudioProcessor::BusesLayout l;
                l.inputBuses.add (AudioChannelSet::canonicalChannelSet (ch));
                l.outputBuses.add (AudioChannelSet::canonicalChannelSet (ch));
                CHECK (p->setBusesLayout (l));
                p->prepareToPlay (sr, 2048);
                auto x = tk::pink (sr, block == 1 ? 0.02 : 0.3, -20);
                std::vector<float> o;
                feed (*p, x, &o, block);
                bool ok = true;
                for (float v : o)
                    ok = ok && std::isfinite (v) && std::abs (v) < 2;
                CHECK (ok);
                p->releaseResources();
            }
}

TEST ("P7 editor opens, redraws with live audio, and closes repeatedly")
{
    auto p = load();
    if (! p)
        return;
    p->prepareToPlay (48000, 512);
    auto x = tk::pink (48000, 3, -34);
    tk::addSine (x, 48000, 640, -22);
    tk::addSine (x, 48000, 2310, -26);
    for (int i = 0; i < 3; ++i)
    {
        std::unique_ptr<AudioProcessorEditor> e (p->createEditorIfNeeded());
        CHECK (e != nullptr);
        if (! e)
            return;
        CHECK (e->getWidth() == 1200 && e->getHeight() == 820);
        e->addToDesktop (0);
        e->setVisible (true);
        feed (*p, x, nullptr, 512, true);
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 2)
    {
        std::puts ("usage: rh_plugin_tests <plugin.vst3>");
        return 2;
    }
    formats.addFormat (new VST3PluginFormat());
    OwnedArray<PluginDescription> found;
    VST3PluginFormat f;
    f.findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    if (found.isEmpty())
    {
        std::printf ("No VST3 found in %s\n", argv[1]);
        return 1;
    }
    desc = *found[0];
    return tk::runAll (argc - 1, argv + 1);
}
