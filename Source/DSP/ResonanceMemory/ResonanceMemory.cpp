#include "ResonanceMemory.h"
#include <iomanip>
#include <sstream>

namespace rh
{
using Lock = std::lock_guard<std::mutex>;

static const char* clsName (ResonanceClass c)
{
    static const char* n[]{ "STATIC", "DYNAMIC", "MOVING", "TRANSIENT" };
    return n[(int)c];
}

static const char* appName (Approval a)
{
    static const char* n[]{ "PENDING", "APPROVED", "IGNORED" };
    return n[(int)a];
}

int MemoryEntry::topNote() const
{
    const auto it = std::max_element (notes.begin(), notes.end());
    return *it > 0 ? (int)(it - notes.begin()) : -1;
}

void ResonanceMemory::startLearning (double s)
{
    Lock l (mutex);
    learnTotal = learnLeft = std::max (1.0, s);
    for (auto& e : entries)
        e.lastTrack = 0;
}

void ResonanceMemory::stopLearning()
{
    Lock l (mutex);
    learnLeft = 0;
}

bool ResonanceMemory::isLearning() const
{
    Lock l (mutex);
    return learnLeft > 0;
}

double ResonanceMemory::learnProgress() const
{
    Lock l (mutex);
    return learnTotal > 0 ? 1.0 - learnLeft / learnTotal : 0.0;
}

MemoryEntry* ResonanceMemory::find (double f)
{
    MemoryEntry* best = nullptr;
    double d = kMatchCents;
    for (auto& e : entries)
        if (const double c = std::abs (centsBetween (e.freq, f)); c < d)
        {
            d = c;
            best = &e;
        }
    return best;
}

void ResonanceMemory::observe (const std::array<Track, kMaxTracks>& tracks, double noteHz, double minConf, double dt, bool advanceClock)
{
    Lock l (mutex);
    if (learnLeft <= 0)
        return;
    if (advanceClock)
        learnLeft = std::max (0.0, learnLeft - dt);
    const int note = noteHz > 0 ? noteFor (noteHz) : -1;
    for (const auto& t : tracks)
    {
        if (t.id == 0 || ! t.live || t.gap > 0 || t.cls == ResonanceClass::Transient || t.confidence < minConf)
            continue;
        const double f = t.freq();
        auto* e = find (f);
        if (e == nullptr)
        {
            // a moving resonance keeps one entry instead of leaving a trail
            for (auto& x : entries)
                if (x.lastTrack == t.id && t.cls == ResonanceClass::Moving)
                {
                    e = &x;
                    break;
                }
        }
        if (e == nullptr)
        {
            if (entries.size() >= kMaxEntries)
                continue;
            MemoryEntry n;
            n.id = nextId++;
            n.freq = f;
            n.avgDb = t.level;
            n.confidence = t.confidence;
            n.suggestedQ = t.suggestedQ;
            n.suggestedReduction = t.suggestedReduction;
            n.cls = t.cls;
            entries.push_back (n);
            e = &entries.back();
            dirty = true;
        }
        const double c = dt / (e->totalTime + dt), slow = std::max (c, onePole (dt, 3.0));
        const double dev = std::abs (centsBetween (f, e->freq));
        e->stabilityCents += (dev - e->stabilityCents) * slow;
        if (std::abs (centsBetween (f, e->freq)) > 0.1)
        {
            e->freq *= std::pow (f / e->freq, slow);
            dirty = true;
        }
        e->avgDb += (t.level - e->avgDb) * c;
        e->maxDb = std::max (e->maxDb, t.levelMax);
        e->confidence += (t.confidence - e->confidence) * slow;
        e->suggestedQ += (t.suggestedQ - e->suggestedQ) * slow;
        e->suggestedReduction += (t.suggestedReduction - e->suggestedReduction) * slow;
        e->cls = t.cls;
        if (e->lastTrack != t.id || t.runLength <= dt * 1.5)
        {
            ++e->occurrences;
            e->lastTrack = t.id;
        }
        e->totalTime += dt;
        e->avgDuration = e->totalTime / e->occurrences;
        if (note >= 0 && e->notes[(size_t)note] < 65535)
            ++e->notes[(size_t)note];
    }
}

std::vector<MemoryEntry> ResonanceMemory::copy() const
{
    Lock l (mutex);
    return entries;
}

void ResonanceMemory::replaceAll (std::vector<MemoryEntry> v)
{
    Lock l (mutex);
    if (v.size() > kMaxEntries)
        v.resize (kMaxEntries);
    entries = std::move (v);
    entries.reserve (kMaxEntries);
    nextId = 1;
    for (auto& e : entries)
        nextId = std::max (nextId, e.id + 1);
    dirty = true;
}

void ResonanceMemory::clear()
{
    Lock l (mutex);
    entries.clear();
    dirty = true;
}

void ResonanceMemory::setApproval (uint32_t id, Approval a)
{
    Lock l (mutex);
    for (auto& e : entries)
        if (e.id == id)
            e.approval = a;
    dirty = true;
}

void ResonanceMemory::remove (uint32_t id)
{
    Lock l (mutex);
    std::erase_if (entries, [id] (auto& e) { return e.id == id; });
    dirty = true;
}

void ResonanceMemory::remember (double f, double db, double q, double red, double conf, ResonanceClass c, Approval a)
{
    Lock l (mutex);
    auto* e = find (f);
    if (e == nullptr)
    {
        if (entries.size() >= kMaxEntries)
            return;
        MemoryEntry n;
        n.id = nextId++;
        n.occurrences = 1;
        n.avgDb = n.maxDb = db;
        entries.push_back (n);
        e = &entries.back();
    }
    e->freq = f;
    e->suggestedQ = q;
    e->suggestedReduction = red;
    e->confidence = conf;
    e->cls = c;
    e->approval = a;
    dirty = true;
}

ResonanceMemory::Hint ResonanceMemory::lookup (double f)
{
    if (std::unique_lock<std::mutex> l (mutex, std::try_to_lock); l.owns_lock() && dirty)
    {
        indexSize = 0;
        for (auto& e : entries)
            if (e.approval != Approval::Pending)
                index[(size_t)indexSize++] = { std::log2 (e.freq), e.approval };
        dirty = false;
    }
    Hint h;
    const double lf = std::log2 (f);
    for (int i = 0; i < indexSize; ++i)
        if (std::abs (index[(size_t)i].logF - lf) * 1200 < kMatchCents)
        {
            if (index[(size_t)i].a == Approval::Ignored)
                h.ignored = true;
            else
                h.approved = true;
        }
    return h;
}

// Numbers are always written with '.', whatever locale the host has set.
static std::ostringstream stream ()
{
    std::ostringstream o;
    o.imbue (std::locale::classic());
    o << std::fixed << std::setprecision (3);
    return o;
}

std::string ResonanceMemory::toCsv() const
{
    auto o = stream();
    o << "id,frequency_hz,midi_note,avg_db,max_db,occurrences,avg_duration_s,stability_cents,confidence,class,suggested_q,suggested_reduction_db,approval,excited_by_midi_note\n";
    for (auto& e : copy())
        o << e.id << ',' << e.freq << ',' << noteFor (e.freq) << ',' << e.avgDb << ',' << e.maxDb << ',' << e.occurrences << ','
          << e.avgDuration << ',' << e.stabilityCents << ',' << e.confidence << ',' << clsName (e.cls) << ',' << e.suggestedQ << ','
          << e.suggestedReduction << ',' << appName (e.approval) << ',' << e.topNote() << '\n';
    return o.str();
}

std::string ResonanceMemory::toJson() const
{
    auto o = stream();
    const char* sep = "";
    o << "{\n  \"format\": \"ResonanceHunterAnalysis\",\n  \"version\": 1,\n  \"resonances\": [";
    for (auto& e : copy())
    {
        o << sep << "\n    {\"id\": " << e.id << ", \"frequencyHz\": " << e.freq << ", \"averageDb\": " << e.avgDb
          << ", \"maximumDb\": " << e.maxDb << ", \"occurrences\": " << e.occurrences << ", \"averageDurationS\": " << e.avgDuration
          << ", \"stabilityCents\": " << e.stabilityCents << ", \"confidence\": " << e.confidence << ", \"classification\": \""
          << clsName (e.cls) << "\", \"suggestedQ\": " << e.suggestedQ << ", \"suggestedReductionDb\": " << e.suggestedReduction
          << ", \"approval\": \"" << appName (e.approval) << "\"}";
        sep = ",";
    }
    o << "\n  ]\n}\n";
    return o.str();
}
}
