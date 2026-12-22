#pragma once

#include "progress_reward_ledger.hpp"
#include "progress_types.hpp"
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace ns3unified {

// Feature flag for controlled rollout.
// MUST remain false by default in production until Android 17 ARM64 QA passes.
extern bool g_unified_journey_enabled;

enum class SaveClassification {
    CASE_A_NO_SAVES,
    CASE_B_ORIG_ONLY,
    CASE_C_HD_ONLY,
    CASE_D_BOTH_UNVERIFIED_IDENTITY,
    CASE_E_BOTH_VERIFIED_SAME_JOURNEY,
    CASE_F_BOTH_DIFFERENT_JOURNEYS,
    CASE_G_LEGACY_HD_V1_V3,
    CASE_H_CORRUPT_OR_TRUNCATED,
    CASE_I_POST_MUMUTARO_VERIFIED,
    CASE_J_ORIG_RMS_LOST_UNVERIFIED,
    CASE_K_HD_COMPLETED_93_OR_MQ045,
    CASE_L_NEW_GAME_ISOLATED
};

inline const char* saveClassificationToString(SaveClassification c) {
    switch (c) {
        case SaveClassification::CASE_A_NO_SAVES: return "CASE_A_NO_SAVES";
        case SaveClassification::CASE_B_ORIG_ONLY: return "CASE_B_ORIG_ONLY";
        case SaveClassification::CASE_C_HD_ONLY: return "CASE_C_HD_ONLY";
        case SaveClassification::CASE_D_BOTH_UNVERIFIED_IDENTITY: return "CASE_D_BOTH_UNVERIFIED_IDENTITY";
        case SaveClassification::CASE_E_BOTH_VERIFIED_SAME_JOURNEY: return "CASE_E_BOTH_VERIFIED_SAME_JOURNEY";
        case SaveClassification::CASE_F_BOTH_DIFFERENT_JOURNEYS: return "CASE_F_BOTH_DIFFERENT_JOURNEYS";
        case SaveClassification::CASE_G_LEGACY_HD_V1_V3: return "CASE_G_LEGACY_HD_V1_V3";
        case SaveClassification::CASE_H_CORRUPT_OR_TRUNCATED: return "CASE_H_CORRUPT_OR_TRUNCATED";
        case SaveClassification::CASE_I_POST_MUMUTARO_VERIFIED: return "CASE_I_POST_MUMUTARO_VERIFIED";
        case SaveClassification::CASE_J_ORIG_RMS_LOST_UNVERIFIED: return "CASE_J_ORIG_RMS_LOST_UNVERIFIED";
        case SaveClassification::CASE_K_HD_COMPLETED_93_OR_MQ045: return "CASE_K_HD_COMPLETED_93_OR_MQ045";
        case SaveClassification::CASE_L_NEW_GAME_ISOLATED: return "CASE_L_NEW_GAME_ISOLATED";
    }
    return "CASE_UNKNOWN";
}

enum class IdentityVerificationState {
    UNVERIFIED,
    PENDING_USER_REVIEW,
    EXTERNALLY_VERIFIED_SAME,
    EXTERNALLY_VERIFIED_DIFFERENT,
    NEW_GAME_ISOLATED
};

inline const char* identityVerificationStateToString(IdentityVerificationState s) {
    switch (s) {
        case IdentityVerificationState::UNVERIFIED: return "UNVERIFIED";
        case IdentityVerificationState::PENDING_USER_REVIEW: return "PENDING_USER_REVIEW";
        case IdentityVerificationState::EXTERNALLY_VERIFIED_SAME: return "EXTERNALLY_VERIFIED_SAME";
        case IdentityVerificationState::EXTERNALLY_VERIFIED_DIFFERENT: return "EXTERNALLY_VERIFIED_DIFFERENT";
        case IdentityVerificationState::NEW_GAME_ISOLATED: return "NEW_GAME_ISOLATED";
    }
    return "UNVERIFIED";
}

enum class TransactionPhase {
    IDLE,
    PREPARE,
    SNAPSHOT,
    WRITE_TEMP,
    VALIDATE,
    COMMIT,
    COMMITTED,
    READ_BACK_VERIFY,
    FINALIZE,
    ROLLED_BACK,
    FAILED
};

inline const char* transactionPhaseToString(TransactionPhase p) {
    switch (p) {
        case TransactionPhase::IDLE: return "IDLE";
        case TransactionPhase::PREPARE: return "PREPARE";
        case TransactionPhase::SNAPSHOT: return "SNAPSHOT";
        case TransactionPhase::WRITE_TEMP: return "WRITE_TEMP";
        case TransactionPhase::VALIDATE: return "VALIDATE";
        case TransactionPhase::COMMIT: return "COMMIT";
        case TransactionPhase::COMMITTED: return "COMMITTED";
        case TransactionPhase::READ_BACK_VERIFY: return "READ_BACK_VERIFY";
        case TransactionPhase::FINALIZE: return "FINALIZE";
        case TransactionPhase::ROLLED_BACK: return "ROLLED_BACK";
        case TransactionPhase::FAILED: return "FAILED";
    }
    return "UNKNOWN";
}

enum class FaultInjectionPoint {
    NONE,
    OUT_OF_SPACE,
    WRITE_FAILURE,
    TRUNCATED_TEMP,
    CORRUPT_JSON,
    BAD_RMS_SIZE,
    CHECKSUM_MISMATCH,
    CORRUPT_BACKUP,
    MISSING_GEN_FILE,
    KILL_BEFORE_WRITE,
    KILL_AFTER_TEMP_WRITE,
    KILL_MID_COMMIT_REPLACE,
    KILL_AFTER_COMMIT,
    KILL_BEFORE_JOURNAL_CLEAR,
    CONCURRENT_AUTOSAVE,
    KILL_BEFORE_SNAPSHOT,
    KILL_MID_WRITE_TEMP,
    KILL_BEFORE_COMMIT,
    KILL_AFTER_COMMIT_BEFORE_VERIFY,
    KILL_AFTER_VERIFY_BEFORE_FINALIZE,
    PARTIAL_DISK_FULL,
    CORRUPT_TEMP_READBACK,
    KILL_MID_RECOVERY,
    JOURNAL_WRITE_FAIL,
    FSYNC_DIR_FAIL,
    RENAME_FAIL
};

struct SaveFilePayload {
    std::string logicalName;   // Relative filename only, e.g., "rms_bmluamFzYXZl"
    std::vector<uint8_t> data;
    uint64_t fnv1a64 = 0;
    size_t byteSize = 0;
};

struct ResourceSyncEntry {
    std::string txId;
    std::string resourceKey;   // e.g. "exp", "money", "hp_potion", "mp_potion", "blood_stone", "item:<id>", "seal:<id>", "skill:<id>"
    std::string sourceWorld;   // "ORIGINAL_NS3" or "EXPANSION_HD"
    int64_t deltaOrValue = 0;
    bool isAbsoluteSnapshot = false;
    bool verified = false;
};

struct PostMumutaroEvidence {
    bool baseGameCompleted = false;
    bool mumutaroDefeated = false;
    std::string completionTransactionId;
    std::string completionRewardState = "UNVERIFIED"; // NOT_CLAIMED, CLAIMED, UNVERIFIED
    int32_t safeRespawnMapId = 13;                    // Safe fallback until Map 14 (360,408) is Android-verified
    int32_t safeRespawnX = 120;
    int32_t safeRespawnY = 528;
    bool map14PositionVerifiedOnDevice = false;
    bool creditsCompleted = false;
};

struct UnifiedJourneyLinkV2 {
    static constexpr int32_t LINK_SCHEMA_VERSION_B3 = 2;
    int32_t linkSchemaVersion = LINK_SCHEMA_VERSION_B3;
    std::string sourceContractVersion = "4.0B2-Fix2";
    bool isDryRunOnly = false;
    std::string journeyId;
    std::string originalSaveId;
    std::string expansionSaveId;
    std::string activeWorld = "UNKNOWN";
    std::string lastStableWorld = "UNKNOWN";
    int32_t lastStableMap = -1;
    bool baseGameCompleted = false;
    bool expansionCompleted = false;
    IdentityVerificationState identityVerificationState = IdentityVerificationState::UNVERIFIED;
    std::string transactionId;
    uint64_t generation = 0;
    uint64_t lastCommittedGeneration = 0;
    std::string migrationState = "NONE";
    bool originalSourcePresent = false;
    bool originalSourceValid = false;
    bool expansionSourcePresent = false;
    bool expansionSourceValid = false;
    std::string integrityChecksumHex;
    PostMumutaroEvidence postMumutaro;
    std::vector<ResourceSyncEntry> resourceSyncEntries;
    ProgressRewardLedger rewardLedger;
    std::string serializeJson() const;
};

struct PolicyCVitalsInput {
    bool valid = false;
    int32_t level = 1;
    int32_t hp = -1;          // -1 = missing/invalid; 0 = dead (MUST stay 0)
    int32_t maxHp = 0;
    int32_t mp = -1;          // -1 = missing/invalid; 0 = empty (MUST stay 0)
    int32_t maxMp = 0;
    int32_t baseHpCap = 0;    // 0 if legacy save missing base cap
    int32_t baseMpCap = 0;    // 0 if legacy save missing base cap
    int32_t targetEquipHpBonus = 0;
    int32_t targetEquipMpBonus = 0;
};

struct PolicyCVitalsOutput {
    int32_t hp = 0;
    int32_t maxHp = 120;
    int32_t mp = 0;
    int32_t maxMp = 80;
    bool baseCapMissingLegacy = false;
    bool preservedDeadState = false;
    bool preservedZeroMp = false;
};

// Shared utility helpers
uint64_t computeBytesFnv1a64(const std::vector<uint8_t>& bytes);
uint64_t computeBytesFnv1a64(const std::string& text);
std::string toHex64(uint64_t v);
bool isSafeRelativeSaveFilename(const std::string& name);
bool writeFileFullyWithSync(const std::string& path, const std::vector<uint8_t>& data, FaultInjectionPoint fault);
bool readFileFully(const std::string& path, std::vector<uint8_t>& out);
PolicyCVitalsOutput applyPolicyCSharedBaseRecomputeEquip(const PolicyCVitalsInput& in);


// 4.0B3 Fix1 durable save, locking & strict content validation helpers
bool loadFeatureFlagFromConfigFile(const std::string& configPath, bool& outEnabled);
std::string canonicalizeSaveDir(const std::string& dirPath);
bool fsyncDirectory(const std::string& dirPath, FaultInjectionPoint fault = FaultInjectionPoint::NONE);
bool isValidJsonObject(const std::string& text, std::string& err);
bool validateSavePayloadContent(const SaveFilePayload& payload, std::string& err);
bool jsonExtractString(const std::string& json, const std::string& key, std::string& out);
bool jsonExtractUint64(const std::string& json, const std::string& key, uint64_t& out);
bool jsonExtractInt64(const std::string& json, const std::string& key, int64_t& out);
bool jsonExtractBool(const std::string& json, const std::string& key, bool& out);
std::string jsonEscape(const std::string& s);
inline const char* toString(TransactionPhase p) { return transactionPhaseToString(p); }
inline const char* toString(SaveClassification c) { return saveClassificationToString(c); }
inline const char* toString(IdentityVerificationState s) { return identityVerificationStateToString(s); }


// 4.0B3 Fix2 runtime binding & build-mode helpers
const char* unifiedJourneyBuildMode();
bool bindAndroidSaveRootDir(const std::string& absDir);
std::string getBoundAndroidSaveRootDir();
bool hasValidBoundSaveRootDir();
void clearBoundAndroidSaveRootDirForTest();

// 4.0B3 Fix3 recovery-blocked write gate (per canonical save root dir)
void setRecoveryWritesBlockedForDir(const std::string& saveRootDir, bool blocked, const std::string& reason = "");
bool isRecoveryWritesBlockedForDir(const std::string& saveRootDir);
std::string getRecoveryBlockReasonForDir(const std::string& saveRootDir);
bool isBoundSaveRootRecoveryBlocked();
void clearRecoveryBlocksForTest();

// 4.0B3 Fix3/Fix4/Fix5 verified active journey identity persistence, ownership & archive/restore
static constexpr const char* ACTIVE_JOURNEY_FILENAME = "active_journey_identity.json";
static constexpr const char* JOURNEY_ARCHIVES_DIR = "unified_journeys";

struct ActiveJourneyRecord {
    int32_t schemaVersion = 2;
    std::string journeyId;
    std::string previousJourneyId;
    std::string previousArchiveDir;
    bool legacyUnverifiedOrigin = false;
    bool rmsInitialized = false;
    bool hdInitialized = false;
};

bool isActiveJourneyFileCorruptForDir(const std::string& saveRootDir);
bool readActiveJourneyRecordForDir(const std::string& saveRootDir, ActiveJourneyRecord& outRec);
bool bindActiveJourneyIdForDir(const std::string& saveRootDir,
                               const std::string& journeyId,
                               FaultInjectionPoint fault = FaultInjectionPoint::NONE);
std::string getBoundActiveJourneyIdForDir(const std::string& saveRootDir);
std::string resolveOrCreateActiveJourneyId(const std::string& saveRootDir);
std::string startNewJourneyIsolated(const std::string& saveRootDir,
                                    const std::string& entropyTag = "NEW_GAME",
                                    FaultInjectionPoint fault = FaultInjectionPoint::NONE);
bool markActiveJourneyHdInitialized(const std::string& saveRootDir, const std::string& journeyId);
bool markActiveJourneyRmsInitialized(const std::string& saveRootDir, const std::string& journeyId);
bool isActiveJourneyHdInitializedForDir(const std::string& saveRootDir);
bool isActiveJourneyRmsInitializedForDir(const std::string& saveRootDir);
bool canLoadHdSaveForActiveJourney(const std::string& saveRootDir, const std::string& hdJsonText);
bool stampJourneyIdIntoHdJson(const std::string& hdJsonText, const std::string& journeyId, std::string& outJson);
bool finishPendingNewGameSlotCleanup(const std::string& saveRootDir);
bool recoverPendingRestore(const std::string&, std::string&, FaultInjectionPoint);
bool restoreArchivedJourney(const std::string& saveRootDir,
                            const std::string& targetJourneyId,
                            std::string& outError,
                            FaultInjectionPoint fault = FaultInjectionPoint::NONE);
void clearActiveJourneyBindingsForTest();

} // namespace ns3unified
