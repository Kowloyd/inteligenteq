#pragma once
#include "../ResonanceTracking/Track.h"
#include <mutex>
#include <string>
#include <vector>

namespace rh
{
enum class Approval : int
{
    Pending,
    Approved,
    Ignored
};

struct MemoryEntry
{
    uint32_t id = 0;
    double freq = 0, avgDb = kSilenceDb, maxDb = kSilenceDb, avgDuration = 0, stabilityCents = 0, confidence = 0;
    double suggestedQ = 8, suggestedReduction = 0;
    int occurrences = 0;
    ResonanceClass cls = ResonanceClass::Static;
    Approval approval = Approval::Pending;
    std::array<uint16_t, 128> notes{}; // how often each note sounded while the resonance was excited
    int topNote () const;
    double totalTime = 0;
    uint32_t lastTrack = 0; // bookkeeping while learning
};

/** ENGINE 07: resonance history and learn session. Shared by the analysis thread and the message
    thread under a mutex; the audio thread never touches this class. */
class ResonanceMemory
{
public:
    static constexpr int kMaxEntries = 256;
    static constexpr double kMatchCents = 45;

    ResonanceMemory() { entries.reserve (kMaxEntries); }

    void startLearning (double seconds);
    void stopLearning ();
    bool isLearning () const;
    double learnProgress () const; // 0..1

    /** Analysis thread: one frame of tracks. noteHz = 0 when no confident pitch is present. */
    void observe (const std::array<Track, kMaxTracks>&, double noteHz, double minConfidence, double dt, bool advanceClock = true);

    std::vector<MemoryEntry> copy () const;
    void replaceAll (std::vector<MemoryEntry>);
    void clear ();
    void setApproval (uint32_t id, Approval);
    void remove (uint32_t id);
    /** Adds (or updates) an entry for a resonance the user decided on. */
    void remember (double freq, double db, double q, double reduction, double confidence, ResonanceClass, Approval);

    struct Hint
    {
        bool ignored = false, approved = false;
    };

    /** Lock-light lookup for the analysis thread: refreshes its private index only after changes. */
    Hint lookup (double freq);

    std::string toCsv () const;
    std::string toJson () const;

private:
    MemoryEntry* find (double freq);
    mutable std::mutex mutex;
    std::vector<MemoryEntry> entries;
    uint32_t nextId = 1;
    double learnTotal = 0, learnLeft = 0;

    struct Key
    {
        double logF;
        Approval a;
    };

    std::array<Key, kMaxEntries> index{};
    int indexSize = 0;
    bool dirty = true;
};
}
