#include "journey_identity_manager.hpp"

namespace ns3unified {

namespace {

bool isNonEmptyClean(const std::string& s) {
    if (s.empty() || s == "UNVERIFIED_CHARACTER") return false;
    for (unsigned char c : s) {
        if (c > 0x20) return true;
    }
    return false;
}

} // namespace

IdentityVerificationState JourneyIdentityManager::evaluate(const ExternalIdentityEvidence& evidence,
                                                           bool origPresent,
                                                           bool expPresent,
                                                           std::string& outResolvedJourneyId,
                                                           std::vector<ProgressDiagnostic>& outDiags) {
    outResolvedJourneyId.clear();

    if (evidence.isNewGameRequested) {
        outResolvedJourneyId = isNonEmptyClean(evidence.journeyId) ? evidence.journeyId : "";
        return IdentityVerificationState::NEW_GAME_ISOLATED;
    }

    if (!origPresent || !expPresent) {
        if (isNonEmptyClean(evidence.journeyId)) {
            outResolvedJourneyId = evidence.journeyId;
        }
        return IdentityVerificationState::UNVERIFIED;
    }

    if (evidence.verifiedDifferent) {
        outDiags.push_back({
            "CONFLICT",
            "IDENTITY_EXTERNALLY_DIFFERENT",
            "identityVerificationState",
            "External authority confirmed two saves belong to DIFFERENT journeys; keeping strictly isolated."
        });
        return IdentityVerificationState::EXTERNALLY_VERIFIED_DIFFERENT;
    }

    // Strict check: requires external authority + non-empty journeyId.
    // Matching hero name ("Hiroya Onda"), level, stats, or B2 dry-run JSON is NEVER sufficient!
    if (evidence.externallyVerified &&
        isNonEmptyClean(evidence.externalAuthorityId) &&
        isNonEmptyClean(evidence.journeyId)) {
        outResolvedJourneyId = evidence.journeyId;
        return IdentityVerificationState::EXTERNALLY_VERIFIED_SAME;
    }

    outDiags.push_back({
        "CONFLICT",
        "IDENTITY_UNVERIFIED_PAIR",
        "identityVerificationState",
        "Both saves exist without verified external identity authority; blocking auto-merge for 4.0I UI review."
    });
    return IdentityVerificationState::PENDING_USER_REVIEW;
}

std::string JourneyIdentityManager::createNewGameJourneyId(uint64_t nextGeneration,
                                                           const std::string& entropyTag) {
    const uint64_t h = computeBytesFnv1a64("NEW_GAME:" + std::to_string(nextGeneration) + ":" + entropyTag);
    return "journey_g" + std::to_string(nextGeneration) + "_" + toHex64(h);
}

} // namespace ns3unified
