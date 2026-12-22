#include "unified_character_profile.hpp"

namespace ns3unified {

namespace {

inline void hashMix(uint64_t& h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
}

inline void hashStr(uint64_t& h, const std::string& s) {
    hashMix(h, static_cast<uint64_t>(s.size()));
    for (unsigned char c : s) {
        hashMix(h, static_cast<uint64_t>(c));
    }
}

template <typename T>
inline void hashTrackedInt(uint64_t& h, const TrackedField<T>& f) {
    hashMix(h, f.hasValue ? 1ULL : 0ULL);
    hashMix(h, static_cast<uint64_t>(f.source));
    hashMix(h, static_cast<uint64_t>(f.status));
    if (f.hasValue) {
        hashMix(h, static_cast<uint64_t>(static_cast<int64_t>(f.value)));
    }
}

} // namespace

uint64_t UnifiedCharacterProfile::computeFingerprint() const {
    uint64_t h = 1469598103934665603ULL;
    hashMix(h, static_cast<uint64_t>(identityRelation));
    hashMix(h, inputsValid ? 1ULL : 0ULL);
    hashMix(h, eligibleForComparison ? 1ULL : 0ULL);
    hashMix(h, eligibleForMerge ? 1ULL : 0ULL);
    hashMix(h, needsReconciliation ? 1ULL : 0ULL);
    hashMix(h, originalValid ? 1ULL : 0ULL);
    hashMix(h, expansionValid ? 1ULL : 0ULL);

    hashStr(h, characterName.value);
    hashMix(h, static_cast<uint64_t>(characterName.status));

    hashTrackedInt(h, level);
    hashTrackedInt(h, exp);
    hashTrackedInt(h, originalExpThreshold);
    hashTrackedInt(h, originalExpRemaining);
    hashTrackedInt(h, originalQuestStageG62);
    hashTrackedInt(h, expansionQuestsCompleted);
    hashTrackedInt(h, expansionQuestsSkippedBypass);
    hashTrackedInt(h, hp);
    hashTrackedInt(h, baseMaxHp);
    hashTrackedInt(h, equipmentBonusHp);
    hashTrackedInt(h, totalMaxHp);
    hashTrackedInt(h, mp);
    hashTrackedInt(h, baseMaxMp);
    hashTrackedInt(h, equipmentBonusMp);
    hashTrackedInt(h, totalMaxMp);
    hashTrackedInt(h, rage);
    hashTrackedInt(h, alive);
    hashTrackedInt(h, hdTotalAtk);
    hashTrackedInt(h, hdTotalDef);
    hashTrackedInt(h, money);
    hashTrackedInt(h, hpPotions);
    hashTrackedInt(h, mpPotions);
    hashTrackedInt(h, bloodStones);

    hashMix(h, static_cast<uint64_t>(conflicts.size()));
    for (const auto& c : conflicts) {
        hashStr(h, c.fieldName);
        hashStr(h, c.originalValue);
        hashStr(h, c.expansionValue);
        hashMix(h, static_cast<uint64_t>(c.status));
    }
    hashMix(h, static_cast<uint64_t>(validationIssues.size()));
    return h;
}

bool UnifiedCharacterProfile::hasBlockingErrors() const {
    for (const auto& issue : validationIssues) {
        if (issue.severity == "ERROR") return true;
    }
    return false;
}

} // namespace ns3unified
