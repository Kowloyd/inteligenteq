// In-process tests of presets, profiles, plugin state with resonance memory, and the hybrid workflow.
#include "../Source/PluginEditor.h"
#include "TestKit.h"

static juce::File tempFolder()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("rh_tests", "", false);
}

static void randomise (ResonanceHunterProcessor& p, uint64_t seed)
{
    tk::Rng r;
    r.s ^= seed * 7919;
    for (auto* x : p.getParameters()) x->setValueNotifyingHost ((float) r.uni());
}

static juce::StringArray values (ResonanceHunterProcessor& p)
{
    juce::StringArray v;
    for (auto* x : p.getParameters()) v.add (x->getCurrentValueAsText());
    return v;
}

TEST ("M1 user presets: save, load, rename, duplicate, delete")
{
    ResonanceHunterProcessor p;
    auto& ps = p.presets;
    ps.folder = tempFolder();
    randomise (p, 1);
    const auto saved = values (p);
    CHECK (ps.save ("Session A", false).wasOk());
    CHECK (ps.save ("Session A", false).failed()); // never overwrites silently
    CHECK (ps.save ("   ", false).failed());
    randomise (p, 2);
    CHECK (values (p) != saved);
    CHECK (ps.load ("Session A", false).wasOk());
    CHECK (values (p) == saved);
    CHECK (ps.rename ("Session A", "Session B").wasOk() && ps.current == "Session B");
    CHECK (ps.duplicate ("Session B", false, "Session C").wasOk());
    CHECK (ps.duplicate ("Cello", true, "My Cello").wasOk());
    CHECK ((int) ps.list().size() == PresetManager::numFactory() + 3);
    CHECK (ps.remove ("Session C").wasOk() && ps.load ("Session C", false).failed());
    ps.folder.getChildFile ("broken.rhpreset").replaceWithText ("<not xml");
    CHECK (ps.load ("broken", false).failed());
    ps.folder.deleteRecursively();
}

TEST ("M2 every factory preset loads and is distinct")
{
    ResonanceHunterProcessor p;
    juce::StringArray seen;
    for (int i = 0; i < PresetManager::numFactory(); ++i)
    {
        CHECK (p.presets.loadFactory (i).wasOk());
        seen.addIfNotAlreadyThere (values (p).joinIntoString ("|"));
    }
    CHECK (seen.size() >= PresetManager::numFactory() - 1); // "Standard" equals the defaults
}

TEST ("M3 profile library and plugin state keep the resonance memory")
{
    ResonanceHunterProcessor p, q;
    p.profiles.folder = q.profiles.folder = tempFolder();
    auto& mem = p.engine.analysis.memory;
    mem.remember (187.5, -20, 12, 5, 0.9, rh::ResonanceClass::Static, rh::Approval::Approved);
    mem.remember (912, -25, 9, 4, 0.7, rh::ResonanceClass::Moving, rh::Approval::Ignored);
    CHECK (p.profiles.save ("Hall", mem).wasOk() && p.profiles.rename ("Hall", "Hall 2").wasOk());
    CHECK (q.profiles.load ("Hall 2", q.engine.analysis.memory).wasOk());
    auto check = [] (std::vector<rh::MemoryEntry> v)
    {
        CHECK (v.size() == 2);
        if (v.size() != 2) return;
        NEAR (v[0].freq, 187.5, 1e-6);
        CHECK (v[0].approval == rh::Approval::Approved && v[1].approval == rh::Approval::Ignored);
        CHECK (v[1].cls == rh::ResonanceClass::Moving);
    };
    check (q.engine.analysis.memory.copy());
    juce::MemoryBlock b;
    p.getStateInformation (b);
    ResonanceHunterProcessor r;
    r.setStateInformation (b.getData(), (int) b.getSize());
    check (r.engine.analysis.memory.copy());
    CHECK (p.profiles.remove ("Hall 2").wasOk() && p.profiles.names().isEmpty());
    p.profiles.folder.deleteRecursively();
}

TEST ("M4 hybrid: accept, lock, protect, 32-filter limit")
{
    ResonanceHunterProcessor p;
    EditorContext c (p);
    rh::ResonanceInfo r;
    r.freq = 640; r.reduction = 5; r.suggestedQ = 11; r.threshold = -33;
    r.cls = rh::ResonanceClass::Static;
    const int i = c.accept (r, true);
    CHECK (i == 0);
    NEAR (p.params.filterValue (i, FilterField::Freq), 640, 0.1);
    NEAR (p.params.filterValue (i, FilterField::Threshold), -33, 0.06);
    CHECK (p.params.filterValue (i, FilterField::Lock) > 0.5f);
    r.reduction = 9;
    CHECK (c.accept (r, false) == i); // the same resonance does not overwrite the locked filter
    NEAR (p.params.filterValue (i, FilterField::Reduction), 5, 0.02);
    CHECK (! p.params.removeFilter (i));
    for (int k = 1; k < rh::kMaxFilters; ++k) CHECK (p.params.createFilter (1000 + 200 * k, 8, 3, rh::FilterMode::Static, -30) == k);
    CHECK (p.params.createFilter (50, 8, 3, rh::FilterMode::Static, -30) == -1);
}

TEST ("M5 every page builds, resizes and closes")
{
    ResonanceHunterProcessor p;
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    for (int i = 0; i < 2; ++i)
    {
        ResonanceHunterEditor e (p);
        for (int k = 0; k < 5; ++k)
        {
            e.showPage (k);
            for (float s : { 0.5f, 1.5f, 1.0f })
            {
                e.setSize ((int) (1200 * s), (int) (820 * s));
                CHECK (e.createComponentSnapshot (e.getLocalBounds()).isValid());
            }
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    return tk::runAll (argc, argv);
}
