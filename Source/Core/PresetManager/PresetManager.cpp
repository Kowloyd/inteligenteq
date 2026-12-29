#include "PresetManager.h"

namespace
{
struct V
{
    const char* id;
    float v;
};

struct Factory
{
    const char* category;
    const char* name;
    std::vector<V> values;
};

// Starting points: detection range and time behaviour suited to the register and envelope of the source.
// They deliberately contain no fixed corrective frequencies, because resonances belong to the individual
// instrument, room and microphone position. Everything not listed is at its default value.
const std::vector<Factory>& factory ()
{
    using namespace pid;
    static const std::vector<Factory> f{
        { "PROCESSING", "Default", {} },
        { "PROCESSING",
          "Transparent",
          { { transparency, 85 }, { maxReduction, 4 }, { sensitivity, 40 }, { maxResonances, 8 }, { budget, 24 } } },
        { "PROCESSING",
          "Gentle",
          { { transparency, 70 }, { maxReduction, 6 }, { sensitivity, 45 }, { maxResonances, 10 }, { budget, 36 } } },
        { "PROCESSING", "Standard", { { transparency, 50 }, { maxReduction, 9 }, { sensitivity, 50 }, { maxResonances, 12 } } },
        { "PROCESSING",
          "Surgical",
          { { transparency, 35 }, { maxReduction, 14 }, { sensitivity, 65 }, { confidence, 65 }, { maxResonances, 20 }, { budget, 80 } } },
        { "PROCESSING",
          "Extreme",
          { { transparency, 5 },
            { maxReduction, 18 },
            { sensitivity, 85 },
            { confidence, 50 },
            { maxResonances, 32 },
            { budget, 120 },
            { harmonicProtection, 40 } } },
        { "INSTRUMENTS",
          "Double Bass",
          { { detectLow, 35 },
            { detectHigh, 5000 },
            { minPersistence, 300 },
            { autoAttack, 30 },
            { autoRelease, 300 },
            { fundamentalProtection, 90 },
            { transparency, 60 } } },
        { "INSTRUMENTS",
          "Electric Bass",
          { { detectLow, 35 },
            { detectHigh, 6000 },
            { minPersistence, 250 },
            { autoAttack, 25 },
            { autoRelease, 220 },
            { fundamentalProtection, 90 } } },
        { "INSTRUMENTS",
          "Cello",
          { { detectLow, 55 },
            { detectHigh, 8000 },
            { minPersistence, 260 },
            { autoAttack, 25 },
            { autoRelease, 250 },
            { fundamentalProtection, 90 },
            { transparency, 60 } } },
        { "INSTRUMENTS",
          "Viola",
          { { detectLow, 110 },
            { detectHigh, 10000 },
            { minPersistence, 220 },
            { autoAttack, 20 },
            { autoRelease, 200 },
            { fundamentalProtection, 85 },
            { transparency, 60 } } },
        { "INSTRUMENTS",
          "Violin",
          { { detectLow, 170 },
            { detectHigh, 14000 },
            { minPersistence, 200 },
            { autoAttack, 15 },
            { autoRelease, 180 },
            { fundamentalProtection, 85 },
            { transparency, 60 } } },
        { "INSTRUMENTS",
          "Piano",
          { { detectLow, 30 },
            { detectHigh, 12000 },
            { minPersistence, 350 },
            { autoAttack, 30 },
            { autoRelease, 350 },
            { fundamentalProtection, 95 },
            { harmonicProtection, 85 },
            { transientProtection, 80 },
            { transparency, 70 } } },
        { "INSTRUMENTS",
          "Acoustic Guitar",
          { { detectLow, 70 }, { detectHigh, 12000 }, { autoAttack, 15 }, { autoRelease, 180 }, { transientProtection, 75 } } },
        { "INSTRUMENTS",
          "Electric Guitar",
          { { detectLow, 70 },
            { detectHigh, 9000 },
            { sensitivity, 60 },
            { autoAttack, 10 },
            { autoRelease, 120 },
            { maxResonances, 16 } } },
        { "INSTRUMENTS",
          "Woodwinds",
          { { detectLow, 120 },
            { detectHigh, 14000 },
            { minPersistence, 250 },
            { fundamentalProtection, 100 },
            { harmonicProtection, 80 },
            { transparency, 65 } } },
        { "INSTRUMENTS",
          "Brass",
          { { detectLow, 50 },
            { detectHigh, 12000 },
            { minPersistence, 220 },
            { fundamentalProtection, 95 },
            { harmonicProtection, 80 },
            { transparency, 55 } } },
        { "MIXING", "Mono Mix", { { transparency, 65 }, { maxReduction, 6 }, { stereoMode, 0 } } },
        { "MIXING", "Stereo Mix", { { transparency, 70 }, { maxReduction, 5 }, { stereoMode, 3 }, { channelLink, 60 } } },
        { "MIXING",
          "Orchestral Mix",
          { { transparency, 80 },
            { maxReduction, 4 },
            { minPersistence, 450 },
            { autoAttack, 50 },
            { autoRelease, 500 },
            { harmonicProtection, 90 },
            { fundamentalProtection, 95 },
            { stereoMode, 3 },
            { channelLink, 75 } } },
        { "MIXING",
          "Chamber Recording",
          { { transparency, 75 },
            { maxReduction, 5 },
            { minPersistence, 350 },
            { autoAttack, 35 },
            { autoRelease, 350 },
            { harmonicProtection, 85 },
            { fundamentalProtection, 95 },
            { stereoMode, 3 },
            { channelLink, 70 } } },
        { "MIXING", "Instrument Bus", { { transparency, 60 }, { maxReduction, 7 }, { maxResonances, 14 } } },
        { "MIXING",
          "Master Bus",
          { { transparency, 90 },
            { maxReduction, 3 },
            { sensitivity, 35 },
            { confidence, 70 },
            { maxResonances, 6 },
            { budget, 14 },
            { minPersistence, 500 },
            { autoAttack, 60 },
            { autoRelease, 600 },
            { stereoMode, 0 },
            { harmonicProtection, 90 },
            { fundamentalProtection, 95 } } }
    };
    return f;
}
}

PresetManager::PresetManager (ParameterManager& p) : params (p)
{
    folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
                 .getChildFile ("Application Support")
#endif
                 .getChildFile ("ResonanceHunter")
                 .getChildFile ("Presets");
}

int PresetManager::numFactory()
{
    return (int)factory().size();
}

PresetManager::Info PresetManager::factoryInfo (int i)
{
    auto& f = factory()[(size_t)i];
    return { f.name, f.category, true };
}

std::vector<PresetManager::Info> PresetManager::list() const
{
    std::vector<Info> v;
    for (int i = 0; i < numFactory(); ++i)
        v.push_back (factoryInfo (i));
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.rhpreset");
    files.sort();
    for (auto& f : files)
        v.push_back ({ f.getFileNameWithoutExtension(), "USER", false });
    return v;
}

void PresetManager::apply (const std::function<float (juce::RangedAudioParameter&, float)>& valueFor)
{
    if (auto* u = params.state.undoManager)
        u->beginNewTransaction ("Load preset");
    for (auto* p : params.state.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const float n = r->convertTo0to1 (valueFor (*r, r->convertFrom0to1 (r->getDefaultValue())));
            if (std::abs (n - r->getValue()) > 1e-7f)
                r->setValueNotifyingHost (n);
        }
}

juce::Result PresetManager::loadFactory (int i)
{
    if (! juce::isPositiveAndBelow (i, numFactory()))
        return juce::Result::fail ("No such preset.");
    const auto& f = factory()[(size_t)i];
    apply (
        [&f] (auto& p, float def)
        {
            for (auto& v : f.values)
                if (p.paramID == v.id)
                    return v.v;
            return def;
        });
    current = f.name;
    currentIsFactory = true;
    return juce::Result::ok();
}

juce::Result PresetManager::load (const juce::String& name, bool isFactory)
{
    if (isFactory)
    {
        for (int i = 0; i < numFactory(); ++i)
            if (name == factory()[(size_t)i].name)
                return loadFactory (i);
        return juce::Result::fail ("No such preset.");
    }
    const auto xml = juce::parseXMLIfTagMatches (file (name), "ResonanceHunterPreset");
    if (! xml)
        return juce::Result::fail ("This is not a valid preset.");
    std::map<juce::String, float> values;
    for (auto* e : xml->getChildWithTagNameIterator ("P"))
        values[e->getStringAttribute ("id")] = (float)e->getDoubleAttribute ("v");
    apply (
        [&values] (auto& p, float def)
        {
            const auto it = values.find (p.paramID);
            return it == values.end() || ! std::isfinite (it->second) ? def : it->second;
        });
    current = name;
    currentIsFactory = false;
    return juce::Result::ok();
}

std::unique_ptr<juce::XmlElement> PresetManager::capture() const
{
    auto xml = std::make_unique<juce::XmlElement> ("ResonanceHunterPreset");
    xml->setAttribute ("version", 1);
    for (auto* p : params.state.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* e = xml->createNewChildElement ("P");
            e->setAttribute ("id", r->paramID);
            e->setAttribute ("v", (double)r->convertFrom0to1 (r->getValue()));
        }
    return xml;
}

juce::Result PresetManager::save (const juce::String& name, bool overwrite)
{
    if (juce::File::createLegalFileName (name).trim().isEmpty())
        return juce::Result::fail ("Enter a preset name.");
    if (file (name).exists() && ! overwrite)
        return juce::Result::fail ("A preset with this name already exists.");
    if (const auto r = folder.createDirectory(); r.failed())
        return r;
    if (! capture()->writeTo (file (name)))
        return juce::Result::fail ("Could not write the preset.");
    current = name;
    currentIsFactory = false;
    return juce::Result::ok();
}

juce::Result PresetManager::rename (const juce::String& a, const juce::String& b)
{
    if (juce::File::createLegalFileName (b).trim().isEmpty())
        return juce::Result::fail ("Enter a preset name.");
    if (file (b).exists())
        return juce::Result::fail ("A preset with this name already exists.");
    if (! file (a).moveFileTo (file (b)))
        return juce::Result::fail ("Could not rename the preset.");
    if (! currentIsFactory && current == a)
        current = b;
    return juce::Result::ok();
}

juce::Result PresetManager::duplicate (const juce::String& name, bool isFactory, const juce::String& newName)
{
    if (file (newName).exists())
        return juce::Result::fail ("A preset with this name already exists.");
    if (! isFactory)
    {
        folder.createDirectory();
        return file (name).copyFileTo (file (newName)) ? juce::Result::ok() : juce::Result::fail ("Could not copy the preset.");
    }
    if (const auto r = load (name, true); r.failed())
        return r;
    return save (newName, false);
}

juce::Result PresetManager::remove (const juce::String& n)
{
    if (! file (n).deleteFile())
        return juce::Result::fail ("Could not delete the preset.");
    if (! currentIsFactory && current == n)
        current = n + " (deleted)";
    return juce::Result::ok();
}
