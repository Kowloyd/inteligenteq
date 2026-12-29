#include "PluginProcessor.h"
#include "PluginEditor.h"

ResonanceHunterProcessor::ResonanceHunterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, &undo, "ResonanceHunter", ParameterManager::createLayout()), params (state), presets (params)
{
}

ResonanceHunterProcessor::~ResonanceHunterProcessor()
{
    engine.stop();
}

bool ResonanceHunterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ResonanceHunterProcessor::prepareToPlay (double, int block)
{
    preparedBlock = juce::jmax (16, block);
    scratch.setSize (2, preparedBlock);
    startEngine();
    setLatencySamples (rh::Engine::latencySamples()); // minimum-phase filters, no look-ahead
}

void ResonanceHunterProcessor::startEngine()
{
    // While rendering offline the host runs faster than real time, so the analysis is done inside
    // the callback to keep detection in step with the audio.
    engine.prepare (
        getSampleRate(), preparedBlock, juce::jmax (1, getTotalNumOutputChannels()), [this] (rh::EngineParams& p) { params.read (p); },
        isNonRealtime());
}

void ResonanceHunterProcessor::setNonRealtime (bool offline) noexcept
{
    if (offline == isNonRealtime())
        return;
    const juce::ScopedLock l (getCallbackLock()); // hosts call this outside the audio callback
    AudioProcessor::setNonRealtime (offline);
    if (preparedBlock > 0 && getSampleRate() > 0)
        startEngine();
}

void ResonanceHunterProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals nd;
    const int n = b.getNumSamples(), ch = juce::jmin (2, getTotalNumInputChannels(), b.getNumChannels());
    if (n == 0 || ch == 0)
        return;
    params.read (audioParams);
    engine.process (b.getArrayOfWritePointers(), ch, n, audioParams);
    clearExtra (b);
}

void ResonanceHunterProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals nd;
    const int total = b.getNumSamples(), ch = juce::jmin (2, getTotalNumInputChannels(), b.getNumChannels()), cap = scratch.getNumSamples();
    if (total == 0 || ch == 0 || cap == 0)
        return;
    params.read (audioParams);
    for (int pos = 0; pos < total; pos += cap) // tolerate hosts that exceed the announced block size
    {
        const int n = juce::jmin (cap, total - pos);
        for (int c = 0; c < ch; ++c)
        {
            auto* d = scratch.getWritePointer (c);
            const auto* s = b.getReadPointer (c, pos);
            for (int i = 0; i < n; ++i)
                d[i] = s[i];
        }
        engine.process (scratch.getArrayOfWritePointers(), ch, n, audioParams);
        for (int c = 0; c < ch; ++c)
        {
            const auto* s = scratch.getReadPointer (c);
            auto* d = b.getWritePointer (c, pos);
            for (int i = 0; i < n; ++i)
                d[i] = (float)s[i];
        }
    }
    clearExtra (b);
}

void ResonanceHunterProcessor::setCurrentProgram (int i)
{
    if (i != program && presets.loadFactory (i).wasOk())
        program = i;
}

void ResonanceHunterProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto t = state.copyState();
    t.setProperty ("stateVersion", 1, nullptr);
    t.setProperty ("preset", presets.current, nullptr);
    t.setProperty ("presetFactory", presets.currentIsFactory, nullptr);
    t.setProperty ("program", program, nullptr);
    t.setProperty ("editorScale", editorScale.load(), nullptr);
    t.removeChild (t.getChildWithName (StateManager::kMemory), nullptr);
    t.appendChild (StateManager::memoryToTree (engine.analysis.memory), nullptr);
    if (const auto xml = t.createXml())
        copyXmlToBinary (*xml, out);
}

void ResonanceHunterProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (state.state.getType()))
        return;
    auto t = juce::ValueTree::fromXml (*xml);
    if (const auto m = t.getChildWithName (StateManager::kMemory); m.isValid())
    {
        StateManager::treeToMemory (m, engine.analysis.memory);
        t.removeChild (m, nullptr);
    }
    presets.current = t.getProperty ("preset", "Default").toString();
    presets.currentIsFactory = t.getProperty ("presetFactory", true);
    program = juce::jlimit (0, getNumPrograms() - 1, (int)t.getProperty ("program", 0));
    editorScale = juce::jlimit (0.5f, 1.5f, (float)t.getProperty ("editorScale", 1.0f));
    state.replaceState (t);
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* ResonanceHunterProcessor::createEditor()
{
    return new ResonanceHunterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter ()
{
    return new ResonanceHunterProcessor();
}
