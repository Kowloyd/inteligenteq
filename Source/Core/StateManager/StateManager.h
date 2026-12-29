#pragma once
#include "DSP/ResonanceMemory/ResonanceMemory.h"
#include <juce_data_structures/juce_data_structures.h>

/** Conversion between the resonance memory and ValueTree/XML, used by plugin state and profile files. */
namespace StateManager
{
inline const juce::Identifier kMemory{ "ResonanceMemory" }, kEntry{ "Resonance" };
juce::ValueTree memoryToTree (const rh::ResonanceMemory&);
/** Invalid or out-of-range entries are skipped. */
void treeToMemory (const juce::ValueTree&, rh::ResonanceMemory&);
}

/** Resonance Profile Library: *.rhprofile files in the user's application data folder. */
class ProfileLibrary
{
public:
    ProfileLibrary();
    juce::StringArray names () const;
    juce::Result save (const juce::String& name, const rh::ResonanceMemory&) const;
    juce::Result load (const juce::String& name, rh::ResonanceMemory&) const;
    juce::Result rename (const juce::String& from, const juce::String& to) const;
    juce::Result remove (const juce::String& name) const;
    juce::File folder;

private:
    juce::File file (const juce::String& name) const { return folder.getChildFile (juce::File::createLegalFileName (name) + ".rhprofile"); }
};
