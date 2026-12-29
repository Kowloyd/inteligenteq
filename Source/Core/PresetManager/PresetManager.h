#pragma once
#include "../ParameterManager/ParameterManager.h"

/** Factory presets (built in, read only) and user presets (*.rhpreset, complete parameter state). */
class PresetManager
{
public:
    explicit PresetManager (ParameterManager&);

    struct Info
    {
        juce::String name, category;
        bool factory = false;
    };

    std::vector<Info> list () const;
    juce::Result load (const juce::String& name, bool factory);
    juce::Result save (const juce::String& name, bool overwrite);
    juce::Result rename (const juce::String& from, const juce::String& to);
    juce::Result duplicate (const juce::String& name, bool factory, const juce::String& newName);
    juce::Result remove (const juce::String& name);

    static int numFactory ();
    static Info factoryInfo (int);
    juce::Result loadFactory (int index);

    juce::String current{ "Default" };
    bool currentIsFactory = true;
    juce::File folder;

private:
    juce::File file (const juce::String& n) const { return folder.getChildFile (juce::File::createLegalFileName (n) + ".rhpreset"); }

    void apply (const std::function<float (juce::RangedAudioParameter&, float defaultValue)>&);
    std::unique_ptr<juce::XmlElement> capture () const;
    ParameterManager& params;
};
