#pragma once

#include "journey_identity_manager.hpp"
#include "post_mumutaro_handler.hpp"
#include "progress_reconciliation.hpp"
#include "resource_sync_ledger.hpp"
#include "save_migration_planner.hpp"
#include "save_recovery_manager.hpp"
#include "save_snapshot_manager.hpp"
#include "save_transaction_manager.hpp"
#include "unified_save_types.hpp"
#include <string>

namespace ns3unified {

struct CoordinatorCommitOutcome {
    bool featureEnabled = false;
    bool skippedBecauseDisabled = false;
    MigrationPlan plan;
    TransactionResult txResult;
    UnifiedJourneyLinkV2 link;
};

struct BoundDirectoryInspection {
    bool origPresent = false;
    bool origValid = false;
    bool origCorrupt = false;
    bool expPresent = false;
    bool expValid = false;
    bool expCorrupt = false;
    bool linkFileCorrupt = false;
    bool activeJourneyFileCorrupt = false;
    std::string activeJourneyId;
    OriginalHeroSnapshot origChar;
    ExpansionHeroSnapshot expChar;
    OriginalProgressSnapshot origProg;
    ExpansionProgressSnapshot expProg;
    MigrationPlan plan;
};

class UnifiedSaveCoordinator {
public:
    static constexpr const char* LINK_FILENAME = "unified_journey_link.json";

    explicit UnifiedSaveCoordinator(const std::string& saveRootDir);

    RecoveryReport startupRecover(const std::vector<SnapshotManifest>& knownBackups = {},
                                  FaultInjectionPoint fault = FaultInjectionPoint::NONE);

    // Strictly parses & validates real HD JSON into B1 ExpansionHeroSnapshot (rejects wrong types & malformed JSON).
    static bool parseExpansionHeroSnapshotFromJson(const std::string& hdJson,
                                                   const ExpansionProgressSnapshot& expProg,
                                                   ExpansionHeroSnapshot& outHero,
                                                   std::string& outError);

    // Reads & validates real RMS (rms_bmluamFzYXZl + rms_c2F2ZWQ) and HD JSON (expansion_huyet_nguyet.json)
    // via B1/B2 adapters. NEVER uses empty snapshots, NEVER treats file existence as validity, and NEVER
    // trusts self-declared identity flags inside JSON files.
    BoundDirectoryInspection inspectBoundDirectory(
        const ExternalIdentityEvidence* externalEvidence = nullptr) const;

    MigrationPlan inspectAndPlan(const OriginalHeroSnapshot& origChar,
                                 const ExpansionHeroSnapshot& expChar,
                                 const OriginalProgressSnapshot& origProg,
                                 const ExpansionProgressSnapshot& expProg,
                                 const ExternalIdentityEvidence& idEvidence,
                                 const PostMumutaroEvidence& postMumutaroEvidence,
                                 bool origCorrupt = false,
                                 bool expCorrupt = false) const;

    CoordinatorCommitOutcome commitUnifiedState(const UnifiedJourneyLinkV2& nextLink,
                                                const std::vector<SaveFilePayload>& saveFiles,
                                                uint64_t liveCurrentGeneration,
                                                const MigrationPlan& approvedPlan,
                                                FaultInjectionPoint fault = FaultInjectionPoint::NONE);

    MumutaroCompletionOutcome onMumutaroVictory(const std::string& journeyId,
                                                const std::string& txId,
                                                bool map14CenterVerifiedOnDevice,
                                                const PostMumutaroEvidence* existing = nullptr,
                                                FaultInjectionPoint fault = FaultInjectionPoint::NONE);

    const std::string& saveRootDir() const { return saveRootDir_; }

private:
    std::string saveRootDir_;
    SaveTransactionManager txMgr_;
    SaveRecoveryManager recoveryMgr_;
};

} // namespace ns3unified
