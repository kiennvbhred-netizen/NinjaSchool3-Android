#include "save_migration_planner.hpp"

namespace ns3unified {

MigrationPlan SaveMigrationPlanner::plan(const OriginalProgressSnapshot& origProg,
                                         const ExpansionProgressSnapshot& expProg,
                                         const UnifiedProgressProfile& b2Profile,
                                         const ExternalIdentityEvidence& idEvidence,
                                         const PostMumutaroEvidence& postMumutaroEvidence,
                                         bool origFileCorruptOrTruncated,
                                         bool expFileCorruptOrTruncated) {
    MigrationPlan mp;
    std::string resolvedJourneyId;
    mp.identityState = JourneyIdentityManager::evaluate(
        idEvidence, origProg.present, expProg.present, resolvedJourneyId, mp.diagnostics);

    // Case L: New Game explicitly requested -> isolated generation & journeyId
    if (idEvidence.isNewGameRequested) {
        mp.classification = SaveClassification::CASE_L_NEW_GAME_ISOLATED;
        mp.allowContinueOriginal = false;
        mp.allowContinueExpansion = false;
        mp.allowAutoMerge = false;
        mp.requiresBackupBeforeWrite = true;
        mp.recommendedAction = "Start isolated New Game with new journeyId and incremented generation.";
        return mp;
    }

    // Case H: Corrupt or truncated save -> recover valid backup first, NEVER overwrite with fresh save
    if (origFileCorruptOrTruncated || expFileCorruptOrTruncated ||
        (origProg.present && !origProg.valid) ||
        (expProg.present && !expProg.valid)) {
        mp.classification = SaveClassification::CASE_H_CORRUPT_OR_TRUNCATED;
        mp.requiresRecoveryFirst = true;
        mp.requiresBackupBeforeWrite = true;
        mp.allowAutoMerge = false;
        mp.allowContinueOriginal = origProg.present && origProg.valid && !origFileCorruptOrTruncated;
        mp.allowContinueExpansion = expProg.present && expProg.valid && !expFileCorruptOrTruncated;
        mp.recommendedAction = "Recover latest valid backup generation. Do NOT initialize a new save over corrupt data.";
        return mp;
    }

    // Case I: Original post-Mumutaro with durable verified completion evidence
    if (postMumutaroEvidence.baseGameCompleted && postMumutaroEvidence.mumutaroDefeated &&
        !postMumutaroEvidence.completionTransactionId.empty()) {
        mp.classification = SaveClassification::CASE_I_POST_MUMUTARO_VERIFIED;
        mp.preservePostMumutaro = true;
        mp.allowContinueOriginal = true;
        mp.allowContinueExpansion = expProg.present && expProg.valid;
        mp.requiresBackupBeforeWrite = true;
        mp.allowAutoMerge = (mp.identityState == IdentityVerificationState::EXTERNALLY_VERIFIED_SAME) &&
                            b2Profile.eligibleForMerge;
        mp.recommendedAction = "Preserve verified post-Mumutaro state; do not respawn Mumutaro or replay ending.";
        return mp;
    }

    // Case J: Original RMS lost with NO Mumutaro completion evidence -> UNVERIFIED
    if (!origProg.present && !expProg.present && origProg.postMumutaroRmsDeletionCandidate) {
        mp.classification = SaveClassification::CASE_J_ORIG_RMS_LOST_UNVERIFIED;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Keep post-Mumutaro status UNVERIFIED; never grant completion without durable evidence.";
        return mp;
    }

    // Case A: No saves at all
    if (!origProg.present && !expProg.present) {
        mp.classification = SaveClassification::CASE_A_NO_SAVES;
        mp.recommendedAction = "Initialize fresh journey using existing game flow.";
        return mp;
    }

    // Case G: Legacy HD schema v1-v3
    if (expProg.present && expProg.isLegacySchema) {
        mp.classification = SaveClassification::CASE_G_LEGACY_HD_V1_V3;
        mp.allowContinueOriginal = origProg.present && origProg.valid;
        mp.allowContinueExpansion = true;
        mp.requiresBackupBeforeWrite = true;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Backup legacy HD v1-v3 save before upgrading; preserve unverified fields.";
        return mp;
    }

    // Case K: HD completed MQ_045 or 93/93 quests
    const bool hdCompleted = expProg.present &&
        (expProg.completedCount >= 93 ||
         b2Profile.specialMechanisms.mq045Completed == ProgressTriState::TRUE_STATE);
    if (hdCompleted && !origProg.present) {
        mp.classification = SaveClassification::CASE_K_HD_COMPLETED_93_OR_MQ045;
        mp.preserveExpansionCompletion = true;
        mp.allowContinueExpansion = true;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Preserve HD completion and post-game free roam without requiring base game replay.";
        return mp;
    }

    // Case B: Original only
    if (origProg.present && !expProg.present) {
        mp.classification = SaveClassification::CASE_B_ORIG_ONLY;
        mp.allowContinueOriginal = true;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Keep full original NS3 progress; do NOT pre-create HD quests or rewards.";
        return mp;
    }

    // Case C: HD only
    if (!origProg.present && expProg.present) {
        mp.classification = SaveClassification::CASE_C_HD_ONLY;
        mp.allowContinueExpansion = true;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Preserve full HD continue access without requiring base game completion.";
        return mp;
    }

    // Both present: Case F (different), Case E (verified same & B1+B2 clean), or Case D (unverified / conflict)
    if (mp.identityState == IdentityVerificationState::EXTERNALLY_VERIFIED_DIFFERENT) {
        mp.classification = SaveClassification::CASE_F_BOTH_DIFFERENT_JOURNEYS;
        mp.allowContinueOriginal = true;
        mp.allowContinueExpansion = true;
        mp.allowAutoMerge = false;
        mp.recommendedAction = "Keep both journeys strictly separated; never merge or overwrite.";
        return mp;
    }

    if (mp.identityState == IdentityVerificationState::EXTERNALLY_VERIFIED_SAME &&
        b2Profile.eligibleForMerge && b2Profile.errorCount == 0 && b2Profile.conflictCount == 0) {
        mp.classification = SaveClassification::CASE_E_BOTH_VERIFIED_SAME_JOURNEY;
        mp.preserveExpansionCompletion = hdCompleted;
        mp.allowContinueOriginal = true;
        mp.allowContinueExpansion = true;
        mp.allowAutoMerge = true;
        mp.requiresBackupBeforeWrite = true;
        mp.recommendedAction = "Verified same journey passing full B1+B2 checks; eligible for transactional sync.";
        return mp;
    }

    mp.classification = SaveClassification::CASE_D_BOTH_UNVERIFIED_IDENTITY;
    mp.preserveExpansionCompletion = hdCompleted;
    mp.allowContinueOriginal = true;
    mp.allowContinueExpansion = true;
    mp.allowAutoMerge = false;
    mp.requiresUserConflictResolution40I = true;
    mp.recommendedAction = "Allow independent play on both saves; defer merge/conflict resolution to 4.0I UI.";
    return mp;
}

} // namespace ns3unified
