#pragma once

#include "journey_identity_manager.hpp"
#include "unified_progress_profile.hpp"
#include "unified_save_types.hpp"
#include <string>
#include <vector>

namespace ns3unified {

struct MigrationPlan {
    SaveClassification classification = SaveClassification::CASE_A_NO_SAVES;
    IdentityVerificationState identityState = IdentityVerificationState::UNVERIFIED;
    bool allowContinueOriginal = false;
    bool allowContinueExpansion = false;
    bool allowAutoMerge = false;
    bool requiresBackupBeforeWrite = false;
    bool requiresRecoveryFirst = false;
    bool requiresUserConflictResolution40I = false;
    bool preservePostMumutaro = false;
    bool preserveExpansionCompletion = false;
    std::string recommendedAction;
    std::vector<ProgressDiagnostic> diagnostics;
};

class SaveMigrationPlanner {
public:
    static MigrationPlan plan(const OriginalProgressSnapshot& origProg,
                              const ExpansionProgressSnapshot& expProg,
                              const UnifiedProgressProfile& b2Profile,
                              const ExternalIdentityEvidence& idEvidence,
                              const PostMumutaroEvidence& postMumutaroEvidence,
                              bool origFileCorruptOrTruncated,
                              bool expFileCorruptOrTruncated);
};

} // namespace ns3unified
