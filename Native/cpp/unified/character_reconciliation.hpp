#pragma once

#include "character_validation.hpp"
#include "unified_character_profile.hpp"
#include <vector>

namespace ns3unified {

struct ReconciliationOptions {
    BalancePolicy policy = BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP;
    bool dryRunOnly = true;           // Forced true in 4.0B1 (read-only foundation)
    bool externalLinkVerified = false; // MUST be supplied by a trusted external verifier; self-declared JSON tokens NEVER suffice
};

class CharacterReconciliation {
public:
    // Pure, deterministic, idempotent read-only reconciliation.
    // Running N times with the same inputs MUST produce bit-for-bit identical output.
    static UnifiedCharacterProfile reconcile(const OriginalHeroSnapshot& orig,
                                             const ExpansionHeroSnapshot& exp,
                                             const ReconciliationOptions& opts = {});

    // Simulates Options A, B, and C from Section VIII without modifying gameplay.
    static std::vector<PolicySimulationResult> simulateBalancePolicies(const OriginalHeroSnapshot& orig,
                                                                       const ExpansionHeroSnapshot& exp);
};

} // namespace ns3unified
