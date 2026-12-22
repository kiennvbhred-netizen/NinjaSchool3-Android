#pragma once

#include "unified_save_types.hpp"
#include <string>

namespace ns3unified {

struct MumutaroCompletionOutcome {
    bool handledByUnifiedJourney = false;
    bool blockEndFlowDeletes = false;
    bool commitVerified = false;
    bool preservedExistingBackup = false;
    bool preventRespawn = false;
    bool preventEndingReplay = false;
    bool preventDuplicateReward = false;
    bool reusedExistingRecord = false;
    uint64_t committedGeneration = 0;
    PostMumutaroEvidence evidence;
    std::string errorMessage;
};

struct PostMumutaroLoadState {
    bool found = false;
    bool baseGameCompleted = false;
    bool mumutaroDefeated = false;
    bool endingSeen = false;
    bool creditsCompleted = false;
    bool rewardClaimed = false;
    bool shouldBlockMumutaroRespawn = false;
    bool shouldBlockEndingReplay = false;
    bool shouldBlockDuplicateReward = false;
    bool shouldBlockQuestRollback = false;
    bool rejectedDifferentJourney = false;
    std::string journeyId;
    int32_t spawnMapId = 13;
    int32_t spawnX = 120;
    int32_t spawnY = 528;
    PostMumutaroEvidence evidence;
};

class PostMumutaroCompletionHandler {
public:
    static constexpr const char* STATE_FILENAME = "post_mumutaro_state.json";
    static constexpr const char* DELETE_SAVED_NAME = "saved";
    static constexpr const char* DELETE_NINJASAVE_NAME = "ninjasave";
    static constexpr int32_t UNSAFE_SPIKE_X = 96;
    static constexpr int32_t UNSAFE_SPIKE_Y = 408;
    static constexpr int32_t CANDIDATE_CENTER_X = 360;
    static constexpr int32_t CANDIDATE_CENTER_Y = 408;
    static constexpr int32_t BACKUP_CENTER_X = 384;
    static constexpr int32_t BACKUP_CENTER_Y = 408;
    static constexpr int32_t VERIFIED_FALLBACK_MAP_ID = 13;
    static constexpr int32_t VERIFIED_FALLBACK_X = 120;
    static constexpr int32_t VERIFIED_FALLBACK_Y = 528;

    static bool shouldBlockMumutaroDelete(const std::string& recordStoreName,
                                          bool inMumutaroEndFlow);

    static MumutaroCompletionOutcome handleVictory(const std::string& saveRootDir,
                                                   const std::string& journeyId,
                                                   const std::string& txId,
                                                   bool map14CenterVerifiedOnDevice,
                                                   const PostMumutaroEvidence* existingEvidence = nullptr,
                                                   FaultInjectionPoint fault = FaultInjectionPoint::NONE,
                                                   bool explicitEndingSeen = false,
                                                   bool explicitCreditsCompleted = false,
                                                   bool explicitRewardClaimed = false);

    static PostMumutaroLoadState loadPostMumutaroState(const std::string& saveRootDir,
                                                       bool map14CenterVerifiedOnDevice = false,
                                                       const std::string& expectedJourneyId = "");

    static MumutaroCompletionOutcome onNativeMumutaroVictory(const std::string& saveRootDir,
                                                             bool map14CenterVerifiedOnDevice = false);

    // Strictly uses the Android app files dir bound via bindAndroidSaveRootDir().
    // Never falls back to "." or any relative/external working directory.
    static MumutaroCompletionOutcome onNativeMumutaroVictoryBound(bool map14CenterVerifiedOnDevice = false);
};

} // namespace ns3unified
