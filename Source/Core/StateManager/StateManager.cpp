#include "StateManager.h"

juce::ValueTree StateManager::memoryToTree (const rh::ResonanceMemory& m)
{
    juce::ValueTree t (kMemory);
    t.setProperty ("version", 1, nullptr);
    for (const auto& e : m.copy())
    {
        juce::ValueTree c (kEntry);
        auto s = [&c] (const char* k, const juce::var& v)
        {
            c.setProperty (k, v, nullptr);
        };
        s ("id", (int)e.id);
        s ("freq", e.freq);
        s ("avgDb", e.avgDb);
        s ("maxDb", e.maxDb);
        s ("count", e.occurrences);
        s ("duration", e.avgDuration);
        s ("total", e.totalTime);
        s ("stability", e.stabilityCents);
        s ("confidence", e.confidence);
        s ("class", (int)e.cls);
        s ("q", e.suggestedQ);
        s ("reduction", e.suggestedReduction);
        s ("approval", (int)e.approval);
        juce::StringArray notes;
        for (size_t i = 0; i < e.notes.size(); ++i)
            if (e.notes[i])
                notes.add (juce::String (i) + ":" + juce::String (e.notes[i]));
        if (! notes.isEmpty())
            s ("notes", notes.joinIntoString (" "));
        t.appendChild (c, nullptr);
    }
    return t;
}

void StateManager::treeToMemory (const juce::ValueTree& t, rh::ResonanceMemory& m)
{
    std::vector<rh::MemoryEntry> v;
    for (const auto& c : t)
    {
        if (! c.hasType (kEntry))
            continue;
        rh::MemoryEntry e;
        e.id = (uint32_t)(int)c["id"];
        e.freq = c["freq"];
        e.avgDb = c["avgDb"];
        e.maxDb = c["maxDb"];
        e.occurrences = c["count"];
        e.avgDuration = c["duration"];
        e.totalTime = c["total"];
        e.stabilityCents = c["stability"];
        e.confidence = c["confidence"];
        e.suggestedQ = c["q"];
        e.suggestedReduction = c["reduction"];
        if (! (e.freq >= rh::kMinFreq && e.freq <= rh::kMaxFreq))
            continue;
        e.cls = (rh::ResonanceClass)juce::jlimit (0, 3, (int)c["class"]);
        e.approval = (rh::Approval)juce::jlimit (0, 2, (int)c["approval"]);
        e.suggestedQ = juce::jlimit (1.0, 100.0, e.suggestedQ);
        e.suggestedReduction = juce::jlimit (0.0, 18.0, e.suggestedReduction);
        for (auto& n : juce::StringArray::fromTokens (c["notes"].toString(), " ", ""))
            if (const int k = n.upToFirstOccurrenceOf (":", false, false).getIntValue(); n.contains (":") && k >= 0 && k < 128)
                e.notes[(size_t)k] = (uint16_t)juce::jlimit (0, 65535, n.fromFirstOccurrenceOf (":", false, false).getIntValue());
        v.push_back (e);
    }
    m.replaceAll (std::move (v));
}

ProfileLibrary::ProfileLibrary()
{
    folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
                 .getChildFile ("Application Support")
#endif
                 .getChildFile ("ResonanceHunter")
                 .getChildFile ("Profiles");
}

juce::StringArray ProfileLibrary::names() const
{
    juce::StringArray n;
    for (auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.rhprofile"))
        n.add (f.getFileNameWithoutExtension());
    n.sortNatural();
    return n;
}

juce::Result ProfileLibrary::save (const juce::String& name, const rh::ResonanceMemory& m) const
{
    if (juce::File::createLegalFileName (name).trim().isEmpty())
        return juce::Result::fail ("Enter a profile name.");
    if (const auto r = folder.createDirectory(); r.failed())
        return r;
    const auto xml = StateManager::memoryToTree (m).createXml();
    return xml && xml->writeTo (file (name)) ? juce::Result::ok() : juce::Result::fail ("Could not write the profile.");
}

juce::Result ProfileLibrary::load (const juce::String& name, rh::ResonanceMemory& m) const
{
    const auto xml = juce::parseXMLIfTagMatches (file (name), StateManager::kMemory);
    if (! xml)
        return juce::Result::fail ("This is not a valid profile.");
    StateManager::treeToMemory (juce::ValueTree::fromXml (*xml), m);
    return juce::Result::ok();
}

juce::Result ProfileLibrary::rename (const juce::String& a, const juce::String& b) const
{
    if (juce::File::createLegalFileName (b).trim().isEmpty())
        return juce::Result::fail ("Enter a profile name.");
    if (file (b).exists())
        return juce::Result::fail ("A profile with this name already exists.");
    return file (a).moveFileTo (file (b)) ? juce::Result::ok() : juce::Result::fail ("Could not rename the profile.");
}

juce::Result ProfileLibrary::remove (const juce::String& n) const
{
    return file (n).deleteFile() ? juce::Result::ok() : juce::Result::fail ("Could not delete the profile.");
}
