#pragma once

#include "unified_save_types.hpp"
#include <string>

namespace ns3unified {

struct ExternalIdentityEvidence {
    bool externallyVerified = false;
    bool verifiedDifferent = false;
    bool isNewGameRequested = false;
    std::string externalAuthorityId; // e.g., "USER_UI_40I_CONFIRM" or "QA_HARNESS_SYNTHETIC"
    std::string journeyId;
    std::string originalSaveId;
    std::string expansionSaveId;
};

class JourneyIdentityManager {
public:
    // NEVER trusts B2 dry-run JSON, matching name ("Hiroya Onda"), level, or stats as identity proof.
    static IdentityVerificationState evaluate(const ExternalIdentityEvidence& evidence,
                                              bool origPresent,
                                              bool expPresent,
                                              std::string& outResolvedJourneyId,
                                              std::vector<ProgressDiagnostic>& outDiags);

    // Creates an isolated journeyId + bumped generation for New Game without colliding with old journeys.
    static std::string createNewGameJourneyId(uint64_t nextGeneration, const std::string& entropyTag);
};

} // namespace ns3unified
