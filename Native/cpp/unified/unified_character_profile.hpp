#pragma once

#include "expansion_hero_snapshot.hpp"
#include "original_hero_snapshot.hpp"
#include "unified_types.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ns3unified {

struct PolicySimulationResult {
    BalancePolicy policy = BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP;
    std::string policyName;
    bool valid = true;               // False if inputs are missing/invalid or arithmetic would overflow
    std::string errorMessage;        // Non-empty when valid == false
    int32_t resultingBaseMaxHp = 0;
    int32_t resultingEquipBonusHp = 0;
    int32_t resultingTotalMaxHp = 0;
    int32_t resultingHp = 0;
    int32_t resultingBaseMaxMp = 0;
    int32_t resultingEquipBonusMp = 0;
    int32_t resultingTotalMaxMp = 0;
    int32_t resultingMp = 0;
    bool preservesZeroHp = true;
    bool preservesZeroMp = true;
    bool avoidsEquipmentDoubleCount = true;
    std::string summary;
};

// Proposed unified character profile produced by read-only reconciliation (DRY_RUN).
struct UnifiedCharacterProfile {
    // High-level status (STRICT separation between read/comparison validity vs merge eligibility!)
    IdentityRelation identityRelation = IdentityRelation::MISSING_BOTH;
    bool inputsValid = false;            // True if >=1 input is present and ALL present inputs pass validation
    bool eligibleForComparison = false;  // True if safe to read & compare (same as inputsValid)
    bool eligibleForMerge = false;       // True ONLY if BOTH inputs valid + CONFIRMED_SAME + 0 conflicts + !needsReconciliation
    bool needsReconciliation = false;
    bool originalValid = false;
    bool expansionValid = false;
    bool isDryRunOnly = true;            // Always true in 4.0B1 (read-only)
    uint64_t deterministicFingerprint = 0;

    // A. Identity
    TrackedField<std::string> characterName;
    TrackedField<std::string> characterId;       // Never fabricated!
    TrackedField<std::string> originalSaveId;
    TrackedField<std::string> expansionSaveId;
    TrackedField<bool> isNewCharacter;

    // B. Progression
    TrackedField<int32_t> level;
    TrackedField<int32_t> exp;
    TrackedField<int64_t> originalExpThreshold;  // Exact G[377][lv-24] threshold for verified lv 24..78, else UNVERIFIED
    TrackedField<int64_t> originalExpRemaining;  // Remaining EXP = max(0, threshold - exp), else UNVERIFIED
    TrackedField<int32_t> originalQuestStageG62;
    TrackedField<OriginalMilestonePhase> originalMilestonePhase;
    TrackedField<bool> originalBaseGameCompleted; // NEVER inferred from missing RMS or HD bossDefeated!
    TrackedField<int32_t> expansionQuestsCompleted;
    TrackedField<int32_t> expansionQuestsSkippedBypass;
    TrackedField<bool> expansionBossDefeated;
    TrackedField<int32_t> originalMapId;
    TrackedField<int32_t> expansionMapId;

    // C. Vitals — strictly separated base / equip / total (prevents double-counting & MP refill!)
    TrackedField<int32_t> hp;
    TrackedField<int32_t> baseMaxHp;
    TrackedField<int32_t> equipmentBonusHp;
    TrackedField<int32_t> totalMaxHp;

    TrackedField<int32_t> mp;
    TrackedField<int32_t> baseMaxMp;
    TrackedField<int32_t> equipmentBonusMp;
    TrackedField<int32_t> totalMaxMp;

    TrackedField<int32_t> rage;
    TrackedField<bool> awakened;
    TrackedField<bool> alive;

    // D. Combat (keeps original 5-weapon ATK separate from HD RPG stats)
    TrackedField<int32_t> hdBaseAtk;
    TrackedField<int32_t> hdEquipAtk;
    TrackedField<int32_t> hdTotalAtk;
    TrackedField<int32_t> hdTotalDef;
    TrackedField<float> hdCritRate;
    TrackedField<float> hdCritDamage;
    TrackedField<float> hdAttackSpeed;
    TrackedField<float> hdDodgeRate;
    TrackedField<float> hdLifesteal;
    TrackedField<std::array<int32_t, 5>> originalWeaponAtks; // G[23..27]

    // E. Equipment (preserves both worlds without loss)
    TrackedField<int32_t> originalEquippedWeaponG78;
    TrackedField<int32_t> originalWeaponIconG79;
    TrackedField<std::array<std::string, 8>> hdEquippedSlots;
    TrackedField<std::array<int32_t, 8>> hdEnhanceLevels;
    TrackedField<int32_t> hdBloodMoonSetCount;
    TrackedField<bool> hdBloodMoonSetActive;
    TrackedField<bool> hdPassiveAnhNguyetTram;

    // F. Resources (READ-ONLY audit in 4.0B1 — NEVER summed across saves!)
    TrackedField<int32_t> money;
    TrackedField<int32_t> hpPotions;
    TrackedField<int32_t> mpPotions;
    TrackedField<int32_t> bloodStones;
    TrackedField<int32_t> originalSupportItemsTotal;
    TrackedField<int32_t> expansionSpecialItemsCount;

    // Diagnostics
    std::vector<FieldConflict> conflicts;
    std::vector<ValidationIssue> validationIssues;

    uint64_t computeFingerprint() const;
    bool hasBlockingErrors() const;
    size_t conflictCount() const { return conflicts.size(); }
};

} // namespace ns3unified
