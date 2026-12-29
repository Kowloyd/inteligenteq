#pragma once
#include "Core/ParameterManager/ParameterManager.h"
#include "Core/PresetManager/PresetManager.h"
#include "Core/StateManager/StateManager.h"
#include "DSP/Engine/Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>

class ResonanceHunterProcessor final : public juce::AudioProcessor
{
public:
    ResonanceHunterProcessor();
    ~ResonanceHunterProcessor() override;

    void prepareToPlay (double, int) override;

    void releaseResources () override { engine.stop(); }

    void reset () override { engine.reset(); }

    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { clearExtra (b); }

    void processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { clearExtra (b); }

    bool supportsDoublePrecisionProcessing () const override { return true; }

    void setNonRealtime (bool) noexcept override;

    juce::AudioProcessorParameter* getBypassParameter () const override { return state.getParameter (pid::bypass); }

    juce::AudioProcessorEditor* createEditor () override;

    bool hasEditor () const override { return true; }

    const juce::String getName () const override { return JucePlugin_Name; }

    bool acceptsMidi () const override { return false; }

    bool producesMidi () const override { return false; }

    double getTailLengthSeconds () const override { return 0.5; }

    // Host programs expose the factory presets
    int getNumPrograms () override { return PresetManager::numFactory(); }

    int getCurrentProgram () override { return program; }

    void setCurrentProgram (int) override;

    const juce::String getProgramName (int i) override
    {
        return juce::isPositiveAndBelow (i, getNumPrograms()) ? PresetManager::factoryInfo (i).name : juce::String();
    }

    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::UndoManager undo{ 60000, 60 };
    juce::AudioProcessorValueTreeState state;
    ParameterManager params;
    PresetManager presets;
    ProfileLibrary profiles;
    rh::Engine engine;
    std::atomic<float> editorScale{ 1.0f };

private:
    template <typename T>
    void clearExtra (juce::AudioBuffer<T>& b)
    {
        for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
            b.clear (c, 0, b.getNumSamples());
    }

    void startEngine ();
    juce::AudioBuffer<double> scratch;
    rh::EngineParams audioParams;
    int program = 0, preparedBlock = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceHunterProcessor)
};
