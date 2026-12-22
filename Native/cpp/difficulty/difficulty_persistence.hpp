#pragma once
#include "difficulty_types.hpp"
#include <map>
#include <string>

namespace ns3 {
namespace difficulty {

// Per-journey atomic difficulty persistence bound to B3 Fix5 Codex saveRootDir & journeyId.
// NEVER alters 2,000-byte original RMS files and NEVER competes with B3 SaveCoordinator.
class DifficultyPersistence {
public:
    explicit DifficultyPersistence(const std::string& saveRootDir = "");

    void bindSaveRootDir(const std::string& saveRootDir);
    const std::string& saveRootDir() const { return saveRootDir_; }

    // Startup recovery: cleans orphaned .tmp files and restores .bak if primary is corrupt.
    bool recoverOnStartup(std::string* outNote = nullptr);

    // Load difficulty state for a specific journeyId.
    // - Legacy save (missing entry): defaults to NORMAL with userExplicitlySelected=false.
    // - Corrupt/invalid field: safely falls back to NORMAL with recoveredFromFallback=true.
    // - Never leaks journey A into journey B.
    DifficultyStateRecord loadForJourney(const std::string& journeyId) const;

    // Register a brand-new journey (New Game): marks selection pending with default NORMAL.
    bool registerNewJourney(const std::string& newJourneyId,
                            PersistenceFaultPoint fault = PersistenceFaultPoint::NONE);

    // Atomically save difficulty for a specific journeyId (tmp -> fsync -> bak -> rename).
    bool saveForJourney(const DifficultyStateRecord& rec,
                        PersistenceFaultPoint fault = PersistenceFaultPoint::NONE,
                        std::string* outError = nullptr);

    // Returns true ONLY if journey was registered as a New Game and has not confirmed difficulty yet.
    bool needsNewGameSelection(const std::string& journeyId) const;

    // Verify per-journey file path isolation
    std::string recordFilePath(const std::string& journeyId) const;

private:
    static std::string sanitizeJourneyId(const std::string& journeyId);
    static bool writeAtomicFile(const std::string& finalPath,
                                const std::string& content,
                                PersistenceFaultPoint fault,
                                std::string* outError);
    static bool parseRecordJson(const std::string& jsonText,
                                const std::string& expectedJourneyId,
                                DifficultyStateRecord& outRec);
    static std::string serializeRecordJson(const DifficultyStateRecord& rec);

    std::string saveRootDir_;
};

} // namespace difficulty
} // namespace ns3
