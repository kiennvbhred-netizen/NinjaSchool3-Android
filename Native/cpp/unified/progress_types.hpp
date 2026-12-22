#pragma once

#include "unified_types.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ns3unified {

// Explicit tri/multi-state for progress booleans/counters:
// NEVER conflate FALSE / ZERO with MISSING / INVALID / UNVERIFIED.
enum class ProgressTriState : int32_t {
    FALSE_STATE = 0,
    TRUE_STATE = 1,
    ZERO_STATE = 2,
    MISSING = 3,
    INVALID = 4,
    UNVERIFIED = 5
};

enum class ProgressCaseClass : int32_t {
    CASE_A_ORIG_ONLY_NOT_ENTERED_HD = 0,
    CASE_B_HD_ONLY_NO_ORIG = 1,
    CASE_C_BOTH_ACTIVE_DIFFERENT_WORLDS = 2,
    CASE_D_HD_DONE_ORIG_INCOMPLETE = 3,
    CASE_E_ORIG_POST_MUMUTARO_RMS_DELETED = 4,
    CASE_F_UNVERIFIED_LINK = 5,
    CASE_G_REWARD_ALREADY_CLAIMED = 6,
    CASE_H_CORRUPT_OR_OUT_OF_RANGE = 7,
    CASE_I_LEGACY_SCHEMA_V1_V3 = 8,
    CASE_J_RECONCILED_IDEMPOTENT_LINK = 9
};

enum class RewardClaimState : int32_t {
    NOT_CLAIMED = 0,
    CLAIMED = 1,
    UNVERIFIED = 2,
    INVALID = 3
};

enum class ActiveWorldKind : int32_t {
    UNKNOWN = 0,
    ORIGINAL_NS3 = 1,
    EXPANSION_HD = 2,
    BOTH_PRESENT = 3
};

inline const char* progressTriStateToString(ProgressTriState s) {
    switch (s) {
        case ProgressTriState::FALSE_STATE: return "FALSE";
        case ProgressTriState::TRUE_STATE:  return "TRUE";
        case ProgressTriState::ZERO_STATE:  return "ZERO";
        case ProgressTriState::MISSING:     return "MISSING";
        case ProgressTriState::INVALID:     return "INVALID";
        case ProgressTriState::UNVERIFIED:  return "UNVERIFIED";
    }
    return "UNVERIFIED";
}

inline const char* progressCaseClassToString(ProgressCaseClass c) {
    switch (c) {
        case ProgressCaseClass::CASE_A_ORIG_ONLY_NOT_ENTERED_HD:      return "CASE_A_ORIG_ONLY_NOT_ENTERED_HD";
        case ProgressCaseClass::CASE_B_HD_ONLY_NO_ORIG:               return "CASE_B_HD_ONLY_NO_ORIG";
        case ProgressCaseClass::CASE_C_BOTH_ACTIVE_DIFFERENT_WORLDS:  return "CASE_C_BOTH_ACTIVE_DIFFERENT_WORLDS";
        case ProgressCaseClass::CASE_D_HD_DONE_ORIG_INCOMPLETE:       return "CASE_D_HD_DONE_ORIG_INCOMPLETE";
        case ProgressCaseClass::CASE_E_ORIG_POST_MUMUTARO_RMS_DELETED:return "CASE_E_ORIG_POST_MUMUTARO_RMS_DELETED";
        case ProgressCaseClass::CASE_F_UNVERIFIED_LINK:               return "CASE_F_UNVERIFIED_LINK";
        case ProgressCaseClass::CASE_G_REWARD_ALREADY_CLAIMED:        return "CASE_G_REWARD_ALREADY_CLAIMED";
        case ProgressCaseClass::CASE_H_CORRUPT_OR_OUT_OF_RANGE:       return "CASE_H_CORRUPT_OR_OUT_OF_RANGE";
        case ProgressCaseClass::CASE_I_LEGACY_SCHEMA_V1_V3:           return "CASE_I_LEGACY_SCHEMA_V1_V3";
        case ProgressCaseClass::CASE_J_RECONCILED_IDEMPOTENT_LINK:    return "CASE_J_RECONCILED_IDEMPOTENT_LINK";
    }
    return "CASE_F_UNVERIFIED_LINK";
}

inline const char* rewardClaimStateToString(RewardClaimState s) {
    switch (s) {
        case RewardClaimState::NOT_CLAIMED: return "NOT_CLAIMED";
        case RewardClaimState::CLAIMED:     return "CLAIMED";
        case RewardClaimState::UNVERIFIED:  return "UNVERIFIED";
        case RewardClaimState::INVALID:     return "INVALID";
    }
    return "UNVERIFIED";
}

inline const char* originalMilestonePhaseToString(OriginalMilestonePhase p) {
    switch (p) {
        case OriginalMilestonePhase::INVALID_STAGE:             return "INVALID_STAGE";
        case OriginalMilestonePhase::PROLOGUE_AKAI:             return "PROLOGUE_AKAI";
        case OriginalMilestonePhase::EARLY_MISSIONS:            return "EARLY_MISSIONS";
        case OriginalMilestonePhase::PRE_KHOI_MOUNT_AND_ASHIKO: return "PRE_KHOI_MOUNT_AND_ASHIKO";
        case OriginalMilestonePhase::POST_KHOI_RESCUE:          return "POST_KHOI_RESCUE";
        case OriginalMilestonePhase::OSHIN_TOYOTOMI:            return "OSHIN_TOYOTOMI";
        case OriginalMilestonePhase::POST_SACRED_BOOK:          return "POST_SACRED_BOOK";
        case OriginalMilestonePhase::POST_PHOENIX_FEATHER:      return "POST_PHOENIX_FEATHER";
        case OriginalMilestonePhase::PRE_MUMUTARO_FINALE:       return "PRE_MUMUTARO_FINALE";
    }
    return "INVALID_STAGE";
}

inline const char* activeWorldKindToString(ActiveWorldKind w) {
    switch (w) {
        case ActiveWorldKind::UNKNOWN:      return "UNKNOWN";
        case ActiveWorldKind::ORIGINAL_NS3: return "ORIGINAL_NS3";
        case ActiveWorldKind::EXPANSION_HD: return "EXPANSION_HD";
        case ActiveWorldKind::BOTH_PRESENT: return "BOTH_PRESENT";
    }
    return "UNKNOWN";
}

template <typename T>
struct ProgressField {
    T value{};
    ProgressTriState triState = ProgressTriState::MISSING;
    FieldStatus status = FieldStatus::MISSING;
    FieldSource source = FieldSource::NONE;
    std::string note;
};

struct RewardLedgerKey {
    std::string world;        // "ORIGINAL_NS3" or "EXPANSION_HD"
    std::string characterKey; // Canonical verified character key or "UNVERIFIED_CHARACTER"
    std::string eventType;    // "QUEST_REWARD", "BOSS_REWARD", "CHEST", "SEAL_GRANT", "RELIC_GRANT"
    std::string stableId;     // e.g., "MQ_001", "boss_spider_queen", "chest_8401", "qst_an_doc"

    bool operator<(const RewardLedgerKey& o) const {
        if (world != o.world) return world < o.world;
        if (characterKey != o.characterKey) return characterKey < o.characterKey;
        if (eventType != o.eventType) return eventType < o.eventType;
        return stableId < o.stableId;
    }
    bool operator==(const RewardLedgerKey& o) const {
        return world == o.world && characterKey == o.characterKey &&
               eventType == o.eventType && stableId == o.stableId;
    }
};

struct RewardLedgerEntry {
    RewardLedgerKey key;
    RewardClaimState claimState = RewardClaimState::UNVERIFIED;
    std::string sourceFlag;   // e.g., "worldProgress.spiderQueenRewardGranted"
    std::string evidenceNote;
};

struct SkillProgressEntry {
    std::string skillId;      // e.g., "skill_loi_dinh_tram", "skill_hoa_long_kiem", ...
    std::string world;        // "EXPANSION_HD"
    int32_t slotIndex = -1;   // 0..3 for HD active skills
    int32_t keyBinding = -1;  // 1, 3, 7, 9
    std::string displayName;
    ProgressTriState unlockedState = ProgressTriState::MISSING;
    ProgressTriState levelState = ProgressTriState::MISSING;
    int32_t skillLevel = 0;
    ProgressTriState masteryState = ProgressTriState::MISSING;
    std::string evidenceNote;
};

struct WeaponProgressEntry {
    std::string weaponId;     // e.g., "eq_wpn_hoa_long_kiem" or "NS3_WPN_4_HOA_LONG_KIEM"
    int32_t ns3WeaponIndex = -1; // 0..6 in G[53] (never invent Phong Kiem / Katana in NS3)
    std::string world;        // "ORIGINAL_NS3" or "EXPANSION_HD"
    std::string displayName;
    ProgressTriState ownedState = ProgressTriState::MISSING;
    ProgressTriState equippedState = ProgressTriState::MISSING;
    bool distinctFromSkill = false;
    std::string relatedSkillId; // e.g., "skill_hoa_long_kiem" when weapon is eq_wpn_hoa_long_kiem
    std::string evidenceNote;
};

struct SpecialMechanismAudit {
    // 1. Map 103 dual branch freedom (104 Poison vs 106 Spirit in any order)
    ProgressTriState branchPoisonEntered = ProgressTriState::MISSING;
    ProgressTriState branchSpiritEntered = ProgressTriState::MISSING;
    bool branchOrderAgnosticValid = true;

    // 2. Map 104-105 Spider Cave + Jorogumo + Poison Seal
    int32_t cocoonsBrokenCount = 0;
    ProgressTriState spiderQueenDefeated = ProgressTriState::MISSING;
    ProgressTriState hasPoisonSeal = ProgressTriState::MISSING;
    ProgressTriState spiderQueenRewardGranted = ProgressTriState::MISSING;

    // 3. Map 107 Spirit Lake Pillars (spirit_pillar_west & spirit_pillar_east in any order) + Spirit Seal
    ProgressTriState spiritPillarWestSolved = ProgressTriState::MISSING;
    ProgressTriState spiritPillarEastSolved = ProgressTriState::MISSING;
    bool spiritPillarOrderAgnosticValid = true;
    ProgressTriState hasSpiritSeal = ProgressTriState::MISSING;

    // 4. Map 109 Ancient Guardian + Blood Seal
    ProgressTriState ancientGuardianDefeated = ProgressTriState::MISSING;
    ProgressTriState hasBloodSeal = ProgressTriState::MISSING;
    ProgressTriState ancientGuardianRewardGranted = ProgressTriState::MISSING;

    // 5. Three Seals Gate before Map 111 (p109_to_111)
    ProgressTriState hasAllThreeSeals = ProgressTriState::MISSING;
    bool map111EnteredWithoutThreeSeals = false;
    bool map111ThreeSealsUnverified = false;

    // 6. Map 110 Secret Cave (Optional: can be skipped without blocking MQ_036..MQ_045)
    bool map110OptionalSkipped = false;
    ProgressTriState vaultWardenDefeated = ProgressTriState::MISSING;
    ProgressTriState caveShrineActivated = ProgressTriState::MISSING;
    std::array<int32_t, 3> caveMirrorAngles = {0, 0, 0};
    bool hasCaveMirrorAngles = false;
    ProgressTriState chest8401Opened = ProgressTriState::MISSING;
    ProgressTriState hasNgocBoiOrKazumaToken = ProgressTriState::MISSING;
    ProgressTriState sq007KazumaCompleted = ProgressTriState::MISSING;
    ProgressTriState hq011KazumaEchoCompleted = ProgressTriState::MISSING;

    // 7. Map 111 Blizzard Swordsman defeat SEPARATE from mech_111_winch activation
    ProgressTriState blizzardSwordsmanDefeated = ProgressTriState::MISSING;
    ProgressTriState mountainWinchUnlocked = ProgressTriState::MISSING;
    bool winchSeparateFromBossVerified = true;

    // 8. Map 112 Wolf God Hakuro + Fang reward (MQ_041 vs MQ_042)
    ProgressTriState wolfGodDefeated = ProgressTriState::MISSING;
    ProgressTriState wolfGodRewardGranted = ProgressTriState::MISSING;
    ProgressTriState mq041Completed = ProgressTriState::MISSING;
    ProgressTriState mq042Completed = ProgressTriState::MISSING;

    // 9. Post-game free roam (MQ_045)
    ProgressTriState mq045Completed = ProgressTriState::MISSING;
    ProgressTriState postGameFreeRoam = ProgressTriState::MISSING;
};

struct ProgressDiagnostic {
    std::string severity; // "INFO", "WARNING", "CONFLICT", "ERROR"
    std::string code;
    std::string field;
    std::string message;
};

inline std::string jsonEscapeProgress(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

inline uint64_t fnv1a64Update(uint64_t h, const std::string& s) {
    constexpr uint64_t PRIME = 1099511628211ULL;
    for (unsigned char c : s) {
        h ^= static_cast<uint64_t>(c);
        h *= PRIME;
    }
    h ^= static_cast<uint64_t>(0xff);
    h *= PRIME;
    return h;
}

inline uint64_t fnv1a64Int(uint64_t h, int64_t v) {
    return fnv1a64Update(h, std::to_string(v));
}

} // namespace ns3unified
