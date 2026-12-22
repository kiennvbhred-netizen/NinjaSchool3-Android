#pragma once

#include "character_reconciliation.hpp"
#include "expansion_progress_adapter.hpp"
#include "original_progress_adapter.hpp"
#include "unified_progress_profile.hpp"

namespace ns3unified {

struct ProgressReconciliationOptions {
    BalancePolicy balancePolicy = BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP;
    bool dryRunOnly = true;                        // Forced true in 4.0B2
    bool externalLinkVerified = false;             // MUST come from trusted external verifier (B1 Fix2 Codex rule)
    std::string verifiedCharacterKey;              // Optional verified canonical key (never fabricated)
    bool originalPostMumutaroDeletionObserved = false; // Observational flag only; NEVER infers Mumutaro defeat!
    bool reentryWithClaimedRewardsCheck = false;   // Marks re-entry verification against existing claimed ledger
};

class ProgressReconciliation {
public:
    // Pure, deterministic, read-only, idempotent reconciliation across both worlds.
    // Inherits ALL B1 Fix2 Codex character merge gates without weakening any condition.
    static UnifiedProgressProfile reconcile(const OriginalHeroSnapshot& origChar,
                                            const ExpansionHeroSnapshot& expChar,
                                            const OriginalProgressSnapshot& origProg,
                                            const ExpansionProgressSnapshot& expProg,
                                            const ProgressReconciliationOptions& opts = {});
};

} // namespace ns3unified
