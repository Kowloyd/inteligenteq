// Renders every editor page to PNG while real audio runs through the processor.
// Usage: rh_screenshots <output folder> [scale]
#include "../Source/PluginEditor.h"
#include "../Tests/TestKit.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "screenshots");
    const float scale = argc > 2 ? (float)std::atof (argv[2]) : 1.0f;
    dir.createDirectory();

    ResonanceHunterProcessor p;
    p.editorScale = scale;
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    p.engine.analysis.memory.startLearning (10);

    // Three-voice material with a fixed, a pulsing and a gliding resonance
    const double seconds = 14;
    auto left = tk::pink (48000, seconds, -46), right = tk::pink (48000, seconds, -46, 9);
    const int notes[]{ 45, 48, 52, 50, 43, 47, 52, 55, 45, 48, 52, 50, 43, 47 };
    for (int i = 0; i < 14; ++i)
        for (auto* b : { &left, &right })
        {
            tk::addNote (*b, 48000, rh::noteHz (notes[i]), -26, i, i + 0.97, 6, 18, (uint64_t)i + 1);
            tk::addNote (*b, 48000, rh::noteHz (notes[i] + 12), -32, i, i + 0.97, 7, 12, (uint64_t)i + 40);
        }
    for (auto* b : { &left, &right })
    {
        tk::addSine (*b, 48000, 287, -20);
        for (int i = 0; i < 14; ++i)
            tk::addSine (*b, 48000, 1387, -27, i + 0.05, i + 0.7);
        tk::addSweep (*b, 48000, [] (double t) { return 3600 * std::exp2 (0.35 * std::sin (0.9 * t)); }, -34);
    }

    const int user = p.params.createFilter (5200, 4, 4, rh::FilterMode::Static, -30);
    const int locked = p.params.createFilter (82, 6, 3.5, rh::FilterMode::Dynamic, -36);
    p.params.setFilter (locked, FilterField::Lock, 1);

    ResonanceHunterEditor editor (p);
    editor.setVisible (true);
    juce::AudioBuffer<float> block (2, 512);
    juce::MidiBuffer midi;
    auto shot = [&] (const juce::String& name)
    {
        const auto img = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        const auto f = dir.getChildFile (name + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("%s\n", f.getFullPathName().toRawUTF8());
    };

    // One audio block per timer tick; pages change on the audio clock.
    struct Step
    {
        double until;
        int page;
        const char* name;
    };

    static constexpr Step steps[]{
        { 9, 1, "2-analysis" }, { 11.5, 0, "1-main" }, { 12, 2, "3-filter-matrix" }, { 12.5, 3, "4-memory" }, { 13.4, 4, "5-settings" }
    };
    size_t pos = 0, step = 0;
    editor.showPage (steps[0].page);

    struct Clock : juce::Timer
    {
        std::function<void()> tick;

        void timerCallback () override { tick(); }
    } clock;

    clock.tick = [&]
    {
        for (int n = 0; n < 512; ++n)
        {
            block.setSample (0, n, (float)left[pos + (size_t)n]);
            block.setSample (1, n, (float)right[pos + (size_t)n]);
        }
        p.processBlock (block, midi);
        pos += 512;
        if ((double)pos / 48000 < steps[step].until)
            return;
        shot (steps[step].name);
        if (++step < std::size (steps))
            editor.showPage (steps[step].page);
        else
        {
            clock.stopTimer();
            juce::MessageManager::getInstance()->stopDispatchLoop();
        }
    };
    clock.startTimer (6);
    juce::MessageManager::getInstance()->runDispatchLoop();
    juce::ignoreUnused (user);
    return 0;
}
