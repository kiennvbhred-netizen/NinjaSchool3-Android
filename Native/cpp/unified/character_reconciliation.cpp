#include "character_reconciliation.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace ns3unified {

namespace {

void addConflict(UnifiedCharacterProfile& u,
                 const std::string& field,
                 const std::string& category,
                 const std::string& origVal,
                 const std::string& expVal,
                 FieldStatus status,
                 const std::string& reason,
                 const std::string& rule) {
    u.conflicts.push_back({field, category, origVal, expVal, status, reason, rule});
    u.needsReconciliation = true;
}

bool computeRatioClamped(int32_t cur, int32_t origMax, int32_t targetMax, bool minOneWhenAlive, int32_t& out) {
    if (origMax <= 0 || targetMax < 0 || cur < 0) {
        return false;
    }
    if (cur == 0) {
        out = 0;
        return true;
    }
    double ratio = static_cast<double>(cur) / static_cast<double>(origMax);
    if (!std::isfinite(ratio) || ratio < 0.0) {
        return false;
    }
    if (ratio > 1.0) ratio = 1.0;
    double scaled = static_cast<double>(targetMax) * ratio;
    if (!std::isfinite(scaled)) {
        return false;
    }
    int64_t rounded = std::llround(scaled);
    int32_t lo = (minOneWhenAlive && targetMax >= 1) ? 1 : 0;
    return safeClampInt32(rounded, lo, targetMax, out);
}

} // namespace

UnifiedCharacterProfile CharacterReconciliation::reconcile(const OriginalHeroSnapshot& orig,
                                                           const ExpansionHeroSnapshot& exp,
                                                           const ReconciliationOptions& opts) {
    UnifiedCharacterProfile u;
    u.isDryRunOnly = true; // Strictly enforced in 4.0B1

    ValidationResult vOrig = CharacterValidation::validateOriginal(orig);
    ValidationResult vExp = CharacterValidation::validateExpansion(exp);

    u.originalValid = orig.present && vOrig.valid;
    u.expansionValid = exp.present && vExp.valid;

    for (const auto& iss : vOrig.issues) u.validationIssues.push_back(iss);
    for (const auto& iss : vExp.issues) u.validationIssues.push_back(iss);

    const bool anyPresent = orig.present || exp.present;
    const bool origFailed = orig.present && !u.originalValid;
    const bool expFailed = exp.present && !u.expansionValid;

    // Separate read/comparison validity from strict merge eligibility!
    u.inputsValid = anyPresent && !origFailed && !expFailed;
    u.eligibleForComparison = u.inputsValid;
    u.eligibleForMerge = false; // Computed strictly at the end after all conflict & identity checks

    if (origFailed) {
        addConflict(u, "original_source", "VALIDATION",
                    orig.saveIdentifier.empty() ? "INVALID_ORIGINAL" : orig.saveIdentifier,
                    "N/A",
                    FieldStatus::INVALID,
                    "Original input failed validation; disqualified from merge selection.",
                    "RULE_REJECT_INVALID_INPUT");
    }
    if (expFailed) {
        addConflict(u, "expansion_source", "VALIDATION",
                    "N/A",
                    exp.saveIdentifier.empty() ? "INVALID_EXPANSION" : exp.saveIdentifier,
                    FieldStatus::INVALID,
                    "Expansion input failed validation; disqualified from merge selection.",
                    "RULE_REJECT_INVALID_INPUT");
    }

    // 1. Determine Identity Relation (NEVER fabricate a shared ID; NEVER trust self-declared tokens without external verification!)
    if (!orig.present && !exp.present) {
        u.identityRelation = IdentityRelation::MISSING_BOTH;
    } else if (orig.present && !exp.present) {
        u.identityRelation = u.originalValid ? IdentityRelation::SINGLE_SOURCE_ORIGINAL : IdentityRelation::UNVERIFIED_RELATION;
    } else if (!orig.present && exp.present) {
        u.identityRelation = u.expansionValid ? IdentityRelation::SINGLE_SOURCE_EXPANSION : IdentityRelation::UNVERIFIED_RELATION;
    } else {
        const bool canConfirmSame =
            u.originalValid && u.expansionValid &&
            opts.externalLinkVerified &&
            orig.linkTokenVerified && exp.linkTokenVerified &&
            !orig.verifiedLinkToken.empty() &&
            orig.verifiedLinkToken == exp.verifiedLinkToken;
        if (canConfirmSame) {
            u.identityRelation = IdentityRelation::CONFIRMED_SAME;
        } else {
            u.identityRelation = IdentityRelation::UNVERIFIED_RELATION;
            std::string reason;
            if (!u.originalValid || !u.expansionValid) {
                reason = "Cannot confirm character identity when either source is invalid.";
            } else if (!orig.verifiedLinkToken.empty() && orig.verifiedLinkToken == exp.verifiedLinkToken) {
                reason = "Matching link token lacks trusted external verification (externalLinkVerified=false or self-declared); refusing auto-confirmation.";
            } else {
                reason = "Both original and HD saves exist without a trusted externally verified link token; cannot assume same character.";
            }
            addConflict(u, "identity_relation", "A_IDENTITY",
                        orig.saveIdentifier.empty() ? "original_unlinked" : orig.saveIdentifier,
                        exp.saveIdentifier.empty() ? "expansion_unlinked" : exp.saveIdentifier,
                        FieldStatus::UNVERIFIED,
                        reason,
                        "RULE_NO_FABRICATED_ID");
        }
    }

    // Never select values for merge from any invalid source!
    const bool oOk = u.originalValid;
    const bool eOk = u.expansionValid;

    // 2. Identity fields
    if (oOk && eOk) {
        if (orig.characterName == exp.characterName) {
            u.characterName.set(orig.characterName, FieldSource::BOTH_AGREED, FieldStatus::MATCH,
                                "Fixed hero name Hiroya Onda");
        } else {
            u.characterName.markInvalid("Mismatched character names");
            addConflict(u, "character_name", "A_IDENTITY", orig.characterName, exp.characterName,
                        FieldStatus::CONFLICT, "Character names differ", "RULE_PRESERVE_BOTH_ON_CONFLICT");
        }
    } else if (oOk && !exp.present) {
        u.characterName.set(orig.characterName, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
    } else if (!orig.present && eOk) {
        u.characterName.set(exp.characterName, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    } else if (origFailed || expFailed) {
        u.characterName.markInvalid("Input source failed validation; no value selected");
    } else {
        u.characterName.markMissing("No snapshot present");
    }

    // Character ID: NEVER invent a synthetic ID to claim sameness
    u.characterId.markMissing("Neither original NS3 nor HD v4 stores a persistent unique character ID");
    if (oOk && !orig.saveIdentifier.empty()) {
        u.originalSaveId.set(orig.saveIdentifier, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
    }
    if (eOk && !exp.saveIdentifier.empty()) {
        u.expansionSaveId.set(exp.saveIdentifier, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    }

    if (oOk && orig.hasIsNewCharacter && !exp.present) {
        u.isNewCharacter.set(orig.isNewCharacter, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
    } else if (!orig.present && eOk && exp.hasIsNewCharacter) {
        u.isNewCharacter.set(exp.isNewCharacter, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    } else if (oOk && eOk && orig.hasIsNewCharacter && exp.hasIsNewCharacter) {
        if (orig.isNewCharacter == exp.isNewCharacter) {
            u.isNewCharacter.set(orig.isNewCharacter, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
        } else {
            u.isNewCharacter.hasValue = false;
            u.isNewCharacter.source = FieldSource::NONE;
            u.isNewCharacter.status = FieldStatus::CONFLICT;
            u.isNewCharacter.note = "One save is new while the other has progression";
            addConflict(u, "is_new_character", "A_IDENTITY",
                        orig.isNewCharacter ? "true" : "false",
                        exp.isNewCharacter ? "true" : "false",
                        FieldStatus::CONFLICT, "New vs played character mismatch", "RULE_EXPLICIT_RECONCILE");
        }
    } else if (origFailed || expFailed) {
        u.isNewCharacter.markInvalid("Source invalid; is_new_character not selected");
    } else {
        u.isNewCharacter.markMissing("is_new_character not explicitly available");
    }

    // 3. Progression — NEVER infer completion from missing RMS or HD bossDefeated; NEVER compare G[62] linearly!
    if (oOk && orig.hasQuestStage) {
        OriginalMilestonePhase phase = classifyOriginalQuestStage(orig.questStageG62);
        u.originalQuestStageG62.set(orig.questStageG62, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY,
                                    originalQuestStageLabel(orig.questStageG62));
        u.originalMilestonePhase.set(phase, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY,
                                     "Non-linear milestone classification (G[62]=11,12 precede 5/6)");
    } else if (orig.present && !oOk) {
        u.originalQuestStageG62.markInvalid("Invalid original snapshot or G[62] out of range 0..12");
    } else {
        u.originalQuestStageG62.markMissing("No original RMS save supplied");
    }

    const bool origLevelUnverifiedAboveContract =
        oOk && orig.hasLevel &&
        orig.level > OriginalHeroSnapshot::MAX_LEVEL &&
        orig.level <= OriginalHeroSnapshot::EXP_TABLE_MAX_LEVEL;

    // Verified G[377] EXP threshold & remaining EXP (24..78 contract; 79..90 raw table is UNVERIFIED)
    if (origLevelUnverifiedAboveContract) {
        u.originalExpThreshold.markUnverified(
            "Level " + std::to_string(orig.level) +
            " exceeds 4.0A verified character level contract 24..78 (raw G[377] has 67 entries up to lv 90)");
        u.originalExpRemaining.markUnverified(
            "Level outside 4.0A verified character level contract 24..78");
    } else if (oOk && orig.hasExpThreshold && orig.expNextThreshold > 0) {
        u.originalExpThreshold.set(orig.expNextThreshold, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY,
                                   "Exact G[377][lv-24] threshold from game.inc:33660-33930 (contract 24..78)");
        if (orig.hasExpToNext && orig.expToNext >= 0) {
            u.originalExpRemaining.set(orig.expToNext, FieldSource::DERIVED, FieldStatus::BASE_ONLY,
                                       "max(0, G[377][lv-24] - exp)");
        } else {
            u.originalExpRemaining.markUnverified("Missing/invalid current EXP to compute remaining EXP");
        }
    } else if (orig.present && !oOk) {
        u.originalExpThreshold.markInvalid("Original snapshot invalid");
        u.originalExpRemaining.markInvalid("Original snapshot invalid");
    } else if (oOk) {
        u.originalExpThreshold.markUnverified("Level outside verified 4.0A level contract 24..78");
        u.originalExpRemaining.markUnverified("Level outside verified 4.0A level contract 24..78");
    } else {
        u.originalExpThreshold.markMissing("No original snapshot");
        u.originalExpRemaining.markMissing("No original snapshot");
    }

    // CRITICAL RULE: Missing RMS or HD bossDefeated NEVER implies base game completion!
    u.originalBaseGameCompleted.markUnverified(
        orig.present
            ? "Original NS3 RMS does not store post-Mumutaro completion (fn302 deletes save); independent of HD bossDefeated"
            : "RMS is missing — NEVER infer base game completion from missing RMS or HD bossDefeated");

    if (oOk && orig.hasMapId) {
        u.originalMapId.set(orig.mapId, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
    } else if (origFailed) {
        u.originalMapId.markInvalid("Original snapshot invalid");
    }
    if (eOk && exp.hasMapId) {
        u.expansionMapId.set(exp.mapId, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    } else if (expFailed) {
        u.expansionMapId.markInvalid("Expansion snapshot invalid");
    }
    if (eOk) {
        if (exp.hasQuestsCompleted) {
            if (exp.hasUnknownQuests) {
                u.expansionQuestsCompleted.set(exp.questsCompleted, FieldSource::EXPANSION_HD, FieldStatus::UNVERIFIED,
                                               "Known canonical COMPLETED count only; unknown/forward-version quest IDs excluded and block merge");
                u.expansionQuestsSkippedBypass.set(exp.questsSkippedBypass, FieldSource::EXPANSION_HD, FieldStatus::UNVERIFIED,
                                                   "Known canonical SKIPPED_BYPASS count only; unknown quest IDs present");
                addConflict(u, "expansion_quests_completed", "B_PROGRESSION", "N/A",
                            "unknown_quests_present",
                            FieldStatus::UNVERIFIED,
                            "HD save contains unknown/forward-version quest IDs not in 3.6F canonical 93-quest set; preserved read-only and blocks merge",
                            "RULE_UNKNOWN_QUEST_UNVERIFIED");
            } else {
                u.expansionQuestsCompleted.set(exp.questsCompleted, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                                               "Strict COMPLETED count (canonical 3.6F IDs, excludes SKIPPED_BYPASS)");
                u.expansionQuestsSkippedBypass.set(exp.questsSkippedBypass, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                                                   "Counted separately from COMPLETED");
            }
        } else {
            u.expansionQuestsCompleted.markMissing("questState.quests not present in HD save");
            u.expansionQuestsSkippedBypass.markMissing("questState.quests not present in HD save");
        }
        if (exp.hasBossDefeated) {
            u.expansionBossDefeated.set(exp.bossDefeated, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                                        "HD boss flag only; NOT original Mumutaro completion");
        } else {
            u.expansionBossDefeated.markMissing("bossDefeated not present in HD save");
        }
    } else if (expFailed) {
        u.expansionQuestsCompleted.markInvalid("Expansion snapshot invalid");
        u.expansionQuestsSkippedBypass.markInvalid("Expansion snapshot invalid");
        u.expansionBossDefeated.markInvalid("Expansion snapshot invalid");
    }

    // Level & EXP: NEVER sum EXP! NEVER blindly take max()! NEVER select from invalid source!
    if (origFailed || expFailed) {
        u.level.markInvalid("Source failed validation; level not selected");
        u.exp.markInvalid("Source failed validation; exp not selected");
    } else if (origLevelUnverifiedAboveContract) {
        u.level.markUnverified("Original level " + std::to_string(orig.level) +
                               " exceeds 4.0A verified character max level 78 (raw G[377] table extends to 90)");
        addConflict(u, "level", "B_PROGRESSION",
                    std::to_string(orig.level),
                    (exp.present && exp.hasLevel) ? std::to_string(exp.level) : "N/A",
                    FieldStatus::UNVERIFIED,
                    "Original level in 79..90 exceeds verified 4.0A contract (24..78); marked UNVERIFIED and blocks merge",
                    "RULE_UNVERIFIED_LEVEL_RANGE");
        if (oOk && orig.hasExp && (!exp.present || !exp.hasExp)) {
            u.exp.set(orig.exp, FieldSource::ORIGINAL_GAME, FieldStatus::UNVERIFIED,
                      "EXP attached to unverified original level > 78");
        } else if (oOk && eOk && orig.hasExp && exp.hasExp && orig.exp != exp.exp) {
            u.exp.hasValue = false;
            u.exp.source = FieldSource::NONE;
            u.exp.status = FieldStatus::CONFLICT;
            addConflict(u, "exp", "B_PROGRESSION", std::to_string(orig.exp), std::to_string(exp.exp),
                        FieldStatus::CONFLICT, "EXP values differ; summing is strictly forbidden", "RULE_NO_EXP_SUMMING");
        } else if (oOk && eOk && orig.hasExp && exp.hasExp) {
            u.exp.set(orig.exp, FieldSource::BOTH_AGREED, FieldStatus::UNVERIFIED);
        } else {
            u.exp.markMissing("EXP missing");
        }
    } else if (oOk && !exp.present) {
        u.level.set(orig.level, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        if (orig.hasExp) u.exp.set(orig.exp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        else u.exp.markMissing("Original EXP missing");
    } else if (!orig.present && eOk) {
        if (exp.hasLevel) u.level.set(exp.level, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        if (exp.hasExp) u.exp.set(exp.exp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        else u.exp.markMissing("HD EXP missing");
    } else if (oOk && eOk) {
        if (orig.level == exp.level) {
            u.level.set(orig.level, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
        } else {
            u.level.hasValue = false;
            u.level.source = FieldSource::NONE;
            u.level.status = FieldStatus::CONFLICT;
            u.level.note = "Original and HD levels differ; do NOT auto-pick max() without approved rule";
            addConflict(u, "level", "B_PROGRESSION",
                        std::to_string(orig.level), std::to_string(exp.level),
                        FieldStatus::CONFLICT,
                        "Level mismatch between base game and HD save",
                        "RULE_NO_BLIND_MAX");
        }

        if (orig.hasExp && exp.hasExp) {
            if (orig.exp == exp.exp) {
                u.exp.set(orig.exp, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
            } else {
                u.exp.hasValue = false;
                u.exp.source = FieldSource::NONE;
                u.exp.status = FieldStatus::CONFLICT;
                u.exp.note = "EXP differs between saves; NEVER sum EXP across saves";
                addConflict(u, "exp", "B_PROGRESSION",
                            std::to_string(orig.exp), std::to_string(exp.exp),
                            FieldStatus::CONFLICT,
                            "EXP values differ; summing is strictly forbidden",
                            "RULE_NO_EXP_SUMMING");
            }
        } else if (orig.hasExp) {
            u.exp.set(orig.exp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        } else if (exp.hasExp) {
            u.exp.set(exp.exp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.exp.markMissing("EXP missing in both saves");
        }
    }

    // 4. Vitals — Strict separation: baseMaxHp / equipmentBonusHp / totalMaxHp & baseMaxMp / equipmentBonusMp / totalMaxMp
    //    AND strict preservation of MP == 0 and dead state (HP == 0, alive == false)!
    if (origFailed || expFailed) {
        u.hp.markInvalid("Source failed validation");
        u.baseMaxHp.markInvalid("Source failed validation");
        u.equipmentBonusHp.markInvalid("Source failed validation");
        u.totalMaxHp.markInvalid("Source failed validation");
        u.mp.markInvalid("Source failed validation");
        u.baseMaxMp.markInvalid("Source failed validation");
        u.equipmentBonusMp.markInvalid("Source failed validation");
        u.totalMaxMp.markInvalid("Source failed validation");
        u.alive.markInvalid("Source failed validation");
    } else if (oOk && !exp.present) {
        u.baseMaxHp.set(orig.maxHp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        u.equipmentBonusHp.set(0, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY, "No HP armor in original NS3");
        u.totalMaxHp.set(orig.maxHp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);

        if (orig.hasHp) {
            u.hp.set(orig.hp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY,
                     orig.hp == 0 ? "HP=0 preserved (dead state, no free revive)" : "");
        } else {
            u.hp.markMissing("Original HP missing; must not fabricate 0 or full");
        }

        u.baseMaxMp.set(orig.maxMp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        u.equipmentBonusMp.set(0, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        u.totalMaxMp.set(orig.maxMp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);

        if (orig.hasMp) {
            u.mp.set(orig.mp, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY,
                     orig.mp == 0 ? "MP=0 preserved (fixed applyHeroSnapshot refill risk)" : "");
        } else {
            u.mp.markMissing("Original MP missing; must not treat as 0 or refill to max");
        }

        if (orig.hasHp || orig.hasAliveState) {
            bool isAlive = orig.hasHp ? (orig.hp > 0 && (!orig.hasAliveState || orig.alive)) : orig.alive;
            u.alive.set(isAlive, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        } else {
            u.alive.markMissing("Alive state unavailable");
        }
    } else if (!orig.present && eOk) {
        if (exp.hasEquipmentBonusHp) {
            u.equipmentBonusHp.set(exp.equipmentBonusHp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.equipmentBonusHp.markUnverified("Cannot derive equipmentBonusHp without rpg.baseHpCap or explicit field");
        }
        if (exp.hasEquipmentBonusMp) {
            u.equipmentBonusMp.set(exp.equipmentBonusMp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.equipmentBonusMp.markUnverified("Cannot derive equipmentBonusMp without rpg.baseMpCap or explicit field");
        }

        if (exp.hasExplicitBaseHpCap) {
            int32_t computedTotalHp = 0;
            if (CharacterValidation::safeAddInt32(exp.baseMaxHp, exp.equipmentBonusHp, computedTotalHp)) {
                u.baseMaxHp.set(exp.baseMaxHp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                                "Verified from rpg.baseHpCap");
                u.totalMaxHp.set(computedTotalHp, FieldSource::DERIVED, FieldStatus::EXPANSION_ONLY,
                                 "baseMaxHp + equipmentBonusHp (no double-count)");
            } else {
                u.totalMaxHp.markInvalid("Overflow computing baseMaxHp + equipmentBonusHp");
            }
        } else {
            u.baseMaxHp.markUnverified("Missing rpg.baseHpCap; cannot safely separate base from equipment bonus");
            if (exp.hasTotalMaxHp) {
                u.totalMaxHp.set(exp.totalMaxHp, FieldSource::EXPANSION_HD, FieldStatus::UNVERIFIED,
                                 "Stored totalMaxHp only; do NOT feed back into baseMaxHp");
            }
            addConflict(u, "base_max_hp", "C_VITALS", "MISSING",
                        exp.hasTotalMaxHp ? std::to_string(exp.totalMaxHp) + " (total_only)" : "MISSING",
                        FieldStatus::UNVERIFIED,
                        "Legacy HD save lacks rpg.baseHpCap; refusing to double-count equipment bonus",
                        "RULE_NO_EQUIPMENT_DOUBLE_COUNT");
        }

        if (exp.hasExplicitBaseMpCap) {
            int32_t computedTotalMp = 0;
            if (CharacterValidation::safeAddInt32(exp.baseMaxMp, exp.equipmentBonusMp, computedTotalMp)) {
                u.baseMaxMp.set(exp.baseMaxMp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                                "Verified from rpg.baseMpCap");
                u.totalMaxMp.set(computedTotalMp, FieldSource::DERIVED, FieldStatus::EXPANSION_ONLY,
                                 "baseMaxMp + equipmentBonusMp (no double-count)");
            } else {
                u.totalMaxMp.markInvalid("Overflow computing baseMaxMp + equipmentBonusMp");
            }
        } else {
            u.baseMaxMp.markUnverified("Missing rpg.baseMpCap; cannot safely separate base from equipment bonus");
            if (exp.hasTotalMaxMp) {
                u.totalMaxMp.set(exp.totalMaxMp, FieldSource::EXPANSION_HD, FieldStatus::UNVERIFIED);
            }
            addConflict(u, "base_max_mp", "C_VITALS", "MISSING",
                        exp.hasTotalMaxMp ? std::to_string(exp.totalMaxMp) + " (total_only)" : "MISSING",
                        FieldStatus::UNVERIFIED,
                        "Legacy HD save lacks rpg.baseMpCap; refusing to double-count equipment bonus",
                        "RULE_NO_EQUIPMENT_DOUBLE_COUNT");
        }

        if (exp.hasHp) {
            u.hp.set(exp.hp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                     exp.hp == 0 ? "HP=0 preserved (dead state)" : "");
        }
        if (exp.hasMp) {
            u.mp.set(exp.mp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY,
                     exp.mp == 0 ? "MP=0 preserved" : "");
        }
        bool isAlive = exp.hasHp ? (exp.hp > 0 && (!exp.hasAliveState || exp.alive)) : exp.alive;
        u.alive.set(isAlive, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    } else if (oOk && eOk) {
        if (exp.hasEquipmentBonusHp) {
            u.equipmentBonusHp.set(exp.equipmentBonusHp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.equipmentBonusHp.markUnverified("HD equipmentBonusHp unavailable without rpg.baseHpCap");
        }
        if (exp.hasEquipmentBonusMp) {
            u.equipmentBonusMp.set(exp.equipmentBonusMp, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.equipmentBonusMp.markUnverified("HD equipmentBonusMp unavailable without rpg.baseMpCap");
        }

        // Compare baseMaxHp cleanly
        if (!exp.hasExplicitBaseHpCap) {
            u.baseMaxHp.markUnverified("HD save missing rpg.baseHpCap; cannot safely reconcile baseMaxHp");
            u.totalMaxHp.markUnverified("Cannot derive totalMaxHp without verified baseMaxHp");
            addConflict(u, "base_max_hp", "C_VITALS", std::to_string(orig.maxHp), "MISSING_BASE_CAP",
                        FieldStatus::UNVERIFIED,
                        "HD save missing rpg.baseHpCap; refusing to treat totalMaxHp as baseMaxHp",
                        "RULE_NO_EQUIPMENT_DOUBLE_COUNT");
        } else if (orig.maxHp == exp.baseMaxHp) {
            u.baseMaxHp.set(orig.maxHp, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
            int32_t tot = 0;
            if (CharacterValidation::safeAddInt32(orig.maxHp, exp.equipmentBonusHp, tot)) {
                u.totalMaxHp.set(tot, FieldSource::DERIVED, FieldStatus::MATCH, "baseMaxHp + equipmentBonusHp");
            } else {
                u.totalMaxHp.markInvalid("Overflow computing totalMaxHp");
            }
        } else {
            u.baseMaxHp.hasValue = false;
            u.baseMaxHp.source = FieldSource::NONE;
            u.baseMaxHp.status = FieldStatus::CONFLICT;
            u.baseMaxHp.note = "Base maxHp differs between original and HD rpg.baseHpCap";
            u.totalMaxHp.markUnverified("Depends on unresolved baseMaxHp conflict");
            addConflict(u, "base_max_hp", "C_VITALS",
                        std::to_string(orig.maxHp), std::to_string(exp.baseMaxHp),
                        FieldStatus::CONFLICT,
                        "Different baseMaxHp caps; requires approved balance policy before applying",
                        "RULE_NO_BLIND_MAX");
        }

        // Compare baseMaxMp cleanly
        if (!exp.hasExplicitBaseMpCap) {
            u.baseMaxMp.markUnverified("HD save missing rpg.baseMpCap");
            u.totalMaxMp.markUnverified("Cannot derive totalMaxMp without verified baseMaxMp");
            addConflict(u, "base_max_mp", "C_VITALS", std::to_string(orig.maxMp), "MISSING_BASE_CAP",
                        FieldStatus::UNVERIFIED,
                        "HD save missing rpg.baseMpCap; refusing to treat totalMaxMp as baseMaxMp",
                        "RULE_NO_EQUIPMENT_DOUBLE_COUNT");
        } else if (orig.maxMp == exp.baseMaxMp) {
            u.baseMaxMp.set(orig.maxMp, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
            int32_t tot = 0;
            if (CharacterValidation::safeAddInt32(orig.maxMp, exp.equipmentBonusMp, tot)) {
                u.totalMaxMp.set(tot, FieldSource::DERIVED, FieldStatus::MATCH, "baseMaxMp + equipmentBonusMp");
            } else {
                u.totalMaxMp.markInvalid("Overflow computing totalMaxMp");
            }
        } else {
            u.baseMaxMp.hasValue = false;
            u.baseMaxMp.source = FieldSource::NONE;
            u.baseMaxMp.status = FieldStatus::CONFLICT;
            u.totalMaxMp.markUnverified("Depends on unresolved baseMaxMp conflict");
            addConflict(u, "base_max_mp", "C_VITALS",
                        std::to_string(orig.maxMp), std::to_string(exp.baseMaxMp),
                        FieldStatus::CONFLICT,
                        "Different baseMaxMp caps; requires approved balance policy",
                        "RULE_NO_BLIND_MAX");
        }

        // Current HP / MP & alive preservation
        bool origAlive = orig.hasHp ? (orig.hp > 0 && (!orig.hasAliveState || orig.alive)) : orig.alive;
        bool expAlive = exp.hasHp ? (exp.hp > 0 && (!exp.hasAliveState || exp.alive)) : exp.alive;
        if (origAlive == expAlive) {
            u.alive.set(origAlive, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
        } else {
            u.alive.hasValue = false;
            u.alive.source = FieldSource::NONE;
            u.alive.status = FieldStatus::CONFLICT;
            u.alive.note = "One world reports dead state; refusing silent revive";
            addConflict(u, "alive", "C_VITALS",
                        origAlive ? "true" : "false", expAlive ? "true" : "false",
                        FieldStatus::CONFLICT,
                        "Alive vs dead conflict; must NOT turn dead character alive",
                        "RULE_NO_FREE_REVIVE");
        }

        if (orig.hasHp && exp.hasHp) {
            if (orig.hp == exp.hp) {
                u.hp.set(orig.hp, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
            } else {
                u.hp.hasValue = false;
                u.hp.source = FieldSource::NONE;
                u.hp.status = FieldStatus::CONFLICT;
                addConflict(u, "hp", "C_VITALS", std::to_string(orig.hp), std::to_string(exp.hp),
                            FieldStatus::CONFLICT, "Current HP differs; no free heal on world switch",
                            "RULE_NO_FREE_HEAL");
            }
        }

        if (orig.hasMp && exp.hasMp) {
            if (orig.mp == exp.mp) {
                u.mp.set(orig.mp, FieldSource::BOTH_AGREED, FieldStatus::MATCH,
                         orig.mp == 0 ? "MP=0 matched and preserved" : "");
            } else {
                u.mp.hasValue = false;
                u.mp.source = FieldSource::NONE;
                u.mp.status = FieldStatus::CONFLICT;
                addConflict(u, "mp", "C_VITALS", std::to_string(orig.mp), std::to_string(exp.mp),
                            FieldStatus::CONFLICT, "Current MP differs; no free MP refill on world switch",
                            "RULE_NO_FREE_MP_REFILL");
            }
        }
    }

    // HD-exclusive vitals & combat & equipment (only when expansionValid AND explicitly present!)
    if (eOk && !origFailed) {
        if (exp.hasRage) u.rage.set(exp.rage, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        else u.rage.markMissing("rage not persisted in SaveManager JSON");

        if (exp.hasAwakened) u.awakened.set(exp.awakened, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        else u.awakened.markMissing("awakened not persisted in SaveManager JSON");

        if (exp.hasCombatStats) {
            u.hdBaseAtk.set(exp.baseAtk, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdEquipAtk.set(exp.equipAtk, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdTotalAtk.set(exp.totalAtk, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdTotalDef.set(exp.totalDef, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdCritRate.set(exp.critRate, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdCritDamage.set(exp.critDamage, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdAttackSpeed.set(exp.attackSpeed, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdDodgeRate.set(exp.dodgeRate, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdLifesteal.set(exp.lifesteal, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.hdTotalAtk.markMissing("HD combat stats not persisted in SaveManager JSON");
            u.hdTotalDef.markMissing("HD combat stats not persisted in SaveManager JSON");
        }

        if (exp.hasEquippedSlots) {
            u.hdEquippedSlots.set(exp.equippedItemIds, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdEnhanceLevels.set(exp.enhanceLevels, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdBloodMoonSetCount.set(exp.bloodMoonSetCount, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdBloodMoonSetActive.set(exp.bloodMoonSetActive, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
            u.hdPassiveAnhNguyetTram.set(exp.passiveAnhNguyetTram, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.hdEquippedSlots.markMissing("rpg.equipped not present in HD save");
        }

        if (exp.hasBloodStones) {
            u.bloodStones.set(exp.bloodStones, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else {
            u.bloodStones.markMissing("rpg.inventory not present to count mat_blood_stone");
        }
        u.expansionSpecialItemsCount.set(exp.specialItemsCount, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
    } else if (expFailed) {
        u.rage.markInvalid("Expansion snapshot invalid");
        u.awakened.markInvalid("Expansion snapshot invalid");
        u.hdTotalAtk.markInvalid("Expansion snapshot invalid");
        u.hdTotalDef.markInvalid("Expansion snapshot invalid");
        u.hdEquippedSlots.markInvalid("Expansion snapshot invalid");
        u.bloodStones.markInvalid("Expansion snapshot invalid");
    }

    // Original-exclusive combat & equipment (only when originalValid!)
    if (oOk && !expFailed) {
        if (orig.hasWeaponAtks) {
            std::array<int32_t, 5> atks = {
                orig.atkSwordG23, orig.atkShurikenG24, orig.atkThunderG25, orig.atkIceG26, orig.atkFireG27
            };
            u.originalWeaponAtks.set(atks, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        }
        if (orig.hasEquippedWeapon) {
            u.originalEquippedWeaponG78.set(orig.equippedWeaponG78, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
            u.originalWeaponIconG79.set(orig.weaponIconG79, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        }
        // Safe int64 summation for support items
        int64_t supTot = 0;
        bool supBad = orig.supportItemsOverflow;
        for (int32_t c : orig.supportItems) {
            if (c < 0) {
                supBad = true;
                break;
            }
            supTot += static_cast<int64_t>(c);
        }
        if (!supBad && supTot <= static_cast<int64_t>(std::numeric_limits<int32_t>::max())) {
            u.originalSupportItemsTotal.set(static_cast<int32_t>(supTot), FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        } else {
            u.originalSupportItemsTotal.markInvalid("Overflow or negative value summing original supportItems");
        }
    } else if (origFailed) {
        u.originalWeaponAtks.markInvalid("Original snapshot invalid");
        u.originalEquippedWeaponG78.markInvalid("Original snapshot invalid");
        u.originalSupportItemsTotal.markInvalid("Original snapshot invalid");
    }

    // 5. Resources (READ-ONLY audit in 4.0B1 — NEVER sum money or potions! NEVER pick from invalid source!)
    auto reconcileResource = [&](const std::string& fieldName,
                                 bool hasO, int32_t oVal,
                                 bool hasE, int32_t eVal,
                                 TrackedField<int32_t>& target,
                                 const std::string& rule) {
        if (origFailed || expFailed) {
            target.markInvalid("Source failed validation; resource not selected");
            return;
        }
        if (oOk && hasO && (!exp.present || !hasE)) {
            target.set(oVal, FieldSource::ORIGINAL_GAME, FieldStatus::BASE_ONLY);
        } else if (eOk && hasE && (!orig.present || !hasO)) {
            target.set(eVal, FieldSource::EXPANSION_HD, FieldStatus::EXPANSION_ONLY);
        } else if (oOk && eOk && hasO && hasE) {
            if (oVal == eVal) {
                target.set(oVal, FieldSource::BOTH_AGREED, FieldStatus::MATCH);
            } else {
                target.hasValue = false;
                target.source = FieldSource::NONE;
                target.status = FieldStatus::CONFLICT;
                target.note = "Differs between saves; NEVER sum resources (economy merge deferred to 4.0H)";
                addConflict(u, fieldName, "F_RESOURCES",
                            std::to_string(oVal), std::to_string(eVal),
                            FieldStatus::CONFLICT,
                            "Resource mismatch; summing or blindly taking max() is forbidden in 4.0B1",
                            rule);
            }
        } else {
            target.markMissing("Missing in available sources");
        }
    };

    reconcileResource("money", orig.hasMoney, orig.money, exp.hasMoney, exp.money, u.money, "RULE_NO_MONEY_SUMMING");
    reconcileResource("hp_potions", orig.hasHpPotions, orig.hpPotions, exp.hasHpPotions, exp.hpPotions, u.hpPotions, "RULE_NO_ITEM_SUMMING");
    reconcileResource("mp_potions", orig.hasMpPotions, orig.mpPotions, exp.hasMpPotions, exp.mpPotions, u.mpPotions, "RULE_NO_ITEM_SUMMING");

    // 6. Strict Merge Eligibility Decision:
    //    MUST be false if missing either source, identity unverified, any error, any conflict, or needsReconciliation=true.
    u.eligibleForMerge =
        u.inputsValid &&
        orig.present && exp.present &&
        u.originalValid && u.expansionValid &&
        (u.identityRelation == IdentityRelation::CONFIRMED_SAME) &&
        !u.hasBlockingErrors() &&
        u.conflicts.empty() &&
        !u.needsReconciliation;

    u.deterministicFingerprint = u.computeFingerprint();
    return u;
}

std::vector<PolicySimulationResult> CharacterReconciliation::simulateBalancePolicies(
    const OriginalHeroSnapshot& orig,
    const ExpansionHeroSnapshot& exp) {

    std::vector<PolicySimulationResult> out;

    auto makeErrorResult = [](BalancePolicy pol, const std::string& name, const std::string& err) {
        PolicySimulationResult r;
        r.policy = pol;
        r.policyName = name;
        r.valid = false;
        r.errorMessage = err;
        r.preservesZeroHp = false;
        r.preservesZeroMp = false;
        r.avoidsEquipmentDoubleCount = true;
        r.summary = "FAILED: " + err;
        return r;
    };

    const std::string nameA = "Option A: Giu nguyen chi so co ban game goc khi lan dau vao HD";
    const std::string nameB = "Option B: Giu ty le % HP/MP hien tai khi doi gioi han toi da";
    const std::string nameC = "Option C (Khuyen nghi 4.0C+): Ho so chi so co ban chung + tinh lai trang bi theo tung the gioi";

    // NEVER fabricate default 3500/1500 or full HP/MP when source is missing or invalid!
    if (!orig.present || !orig.hasMaxHp || !orig.hasHp || !orig.hasMaxMp || !orig.hasMp) {
        const std::string err = "Missing required original vitals (hp/maxHp/mp/maxMp); refusing to fabricate full defaults";
        out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA, err));
        out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB, err));
        out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC, err));
        return out;
    }

    if (orig.maxHp <= 0 || orig.maxHp > CharacterValidation::MAX_SANE_HP ||
        orig.hp < 0 || orig.hp > orig.maxHp ||
        orig.maxMp <= 0 || orig.maxMp > CharacterValidation::MAX_SANE_MP ||
        orig.mp < 0 || orig.mp > orig.maxMp) {
        const std::string err = "Original vitals out of valid bounds (negative, over-cap, or exceeds MAX_SANE)";
        out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA, err));
        out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB, err));
        out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC, err));
        return out;
    }

    if (exp.present && (exp.equipmentBonusHp < 0 || exp.equipmentBonusMp < 0)) {
        const std::string err = "Negative HD equipment bonus HP/MP";
        out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA, err));
        out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB, err));
        out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC, err));
        return out;
    }

    const int32_t oMaxHp = orig.maxHp;
    const int32_t oHp    = orig.hp;
    const int32_t oMaxMp = orig.maxMp;
    const int32_t oMp    = orig.mp;
    const int32_t eqHp   = exp.present ? exp.equipmentBonusHp : 0;
    const int32_t eqMp   = exp.present ? exp.equipmentBonusMp : 0;

    // Option A: Keep original base stats on first entry to HD (overflow-safe!)
    {
        int32_t baseHp = std::max(ExpansionHeroSnapshot::FLOOR_MAX_HP, oMaxHp);
        int32_t baseMp = std::max(ExpansionHeroSnapshot::FLOOR_MAX_MP, oMaxMp);
        int32_t totHp = 0, totMp = 0, resHp = 0, resMp = 0;

        if (!CharacterValidation::safeAddInt32(baseHp, eqHp, totHp) || totHp > CharacterValidation::MAX_SANE_HP) {
            out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA,
                                          "Integer overflow or MAX_SANE_HP exceeded in baseMaxHp + equipmentBonusHp"));
        } else if (!CharacterValidation::safeAddInt32(baseMp, eqMp, totMp) || totMp > CharacterValidation::MAX_SANE_MP) {
            out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA,
                                          "Integer overflow or MAX_SANE_MP exceeded in baseMaxMp + equipmentBonusMp"));
        } else if (!safeClampInt32(oHp, 0, totHp, resHp) || !safeClampInt32(oMp, 0, totMp, resMp)) {
            out.push_back(makeErrorResult(BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY, nameA,
                                          "Clamp failed due to invalid bounds"));
        } else {
            PolicySimulationResult a;
            a.policy = BalancePolicy::KEEP_ORIGINAL_BASE_FIRST_ENTRY;
            a.policyName = nameA;
            a.valid = true;
            a.resultingBaseMaxHp = baseHp;
            a.resultingEquipBonusHp = eqHp;
            a.resultingTotalMaxHp = totHp;
            a.resultingHp = resHp;
            a.resultingBaseMaxMp = baseMp;
            a.resultingEquipBonusMp = eqMp;
            a.resultingTotalMaxMp = totMp;
            a.resultingMp = resMp;
            a.preservesZeroHp = (oHp != 0 || a.resultingHp == 0);
            a.preservesZeroMp = (oMp != 0 || a.resultingMp == 0);
            a.avoidsEquipmentDoubleCount = true;
            a.summary = "Khop co che applyHeroSnapshot hien tai (sau khi sua loi MP=0), nhung neu quay lai HD tu save cu co baseHpCap=1200 se lech.";
            out.push_back(a);
        }
    }

    // Option B: Preserve current HP/MP percentage ratio when max cap changes
    {
        if (exp.present && (!exp.hasExplicitBaseHpCap || !exp.hasExplicitBaseMpCap)) {
            out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB,
                                          "HD save missing explicit rpg.baseHpCap / rpg.baseMpCap; cannot simulate Option B safely"));
        } else {
            int32_t hdBaseHp = exp.present ? exp.baseMaxHp : ExpansionHeroSnapshot::DEFAULT_MAX_HP;
            int32_t hdBaseMp = exp.present ? exp.baseMaxMp : ExpansionHeroSnapshot::DEFAULT_MAX_MP;
            int32_t totHp = 0, totMp = 0, resHp = 0, resMp = 0;

            if (hdBaseHp < ExpansionHeroSnapshot::FLOOR_MAX_HP || hdBaseHp > CharacterValidation::MAX_SANE_HP ||
                hdBaseMp < ExpansionHeroSnapshot::FLOOR_MAX_MP || hdBaseMp > CharacterValidation::MAX_SANE_MP) {
                out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB,
                                              "HD baseMaxHp/baseMaxMp out of valid range"));
            } else if (!CharacterValidation::safeAddInt32(hdBaseHp, eqHp, totHp) || totHp > CharacterValidation::MAX_SANE_HP) {
                out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB,
                                              "Integer overflow or MAX_SANE_HP exceeded in hdBaseHp + equipmentBonusHp"));
            } else if (!CharacterValidation::safeAddInt32(hdBaseMp, eqMp, totMp) || totMp > CharacterValidation::MAX_SANE_MP) {
                out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB,
                                              "Integer overflow or MAX_SANE_MP exceeded in hdBaseMp + equipmentBonusMp"));
            } else if (!computeRatioClamped(oHp, oMaxHp, totHp, true, resHp) ||
                       !computeRatioClamped(oMp, oMaxMp, totMp, false, resMp)) {
                out.push_back(makeErrorResult(BalancePolicy::KEEP_HP_MP_RATIO, nameB,
                                              "Ratio scaling failed bounds check"));
            } else {
                PolicySimulationResult b;
                b.policy = BalancePolicy::KEEP_HP_MP_RATIO;
                b.policyName = nameB;
                b.valid = true;
                b.resultingBaseMaxHp = hdBaseHp;
                b.resultingEquipBonusHp = eqHp;
                b.resultingTotalMaxHp = totHp;
                b.resultingHp = resHp;
                b.resultingBaseMaxMp = hdBaseMp;
                b.resultingEquipBonusMp = eqMp;
                b.resultingTotalMaxMp = totMp;
                b.resultingMp = resMp;
                b.preservesZeroHp = (oHp != 0 || b.resultingHp == 0);
                b.preservesZeroMp = (oMp != 0 || b.resultingMp == 0);
                b.avoidsEquipmentDoubleCount = true;
                b.summary = "Chong hoi day HP/MP khi doi tran, nhung lam mat cam giac thang chi so goc 3500/1500 neu ep ve 1200/400.";
                out.push_back(b);
            }
        }
    }

    // Option C (Recommended): Shared canonical base profile + recompute world-specific equipment bonuses cleanly
    {
        int32_t baseHp = std::max(ExpansionHeroSnapshot::FLOOR_MAX_HP, oMaxHp);
        int32_t baseMp = std::max(ExpansionHeroSnapshot::FLOOR_MAX_MP, oMaxMp);
        int32_t totHp = 0, totMp = 0, resHp = 0, resMp = 0;

        if (!CharacterValidation::safeAddInt32(baseHp, eqHp, totHp) || totHp > CharacterValidation::MAX_SANE_HP) {
            out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC,
                                          "Integer overflow or MAX_SANE_HP exceeded in baseMaxHp + equipmentBonusHp"));
        } else if (!CharacterValidation::safeAddInt32(baseMp, eqMp, totMp) || totMp > CharacterValidation::MAX_SANE_MP) {
            out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC,
                                          "Integer overflow or MAX_SANE_MP exceeded in baseMaxMp + equipmentBonusMp"));
        } else if (!computeRatioClamped(oHp, oMaxHp, totHp, true, resHp) ||
                   !computeRatioClamped(oMp, oMaxMp, totMp, false, resMp)) {
            out.push_back(makeErrorResult(BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP, nameC,
                                          "Ratio scaling failed bounds check"));
        } else {
            PolicySimulationResult c;
            c.policy = BalancePolicy::SHARED_BASE_RECOMPUTE_EQUIP;
            c.policyName = nameC;
            c.valid = true;
            c.resultingBaseMaxHp = baseHp;
            c.resultingEquipBonusHp = eqHp;
            c.resultingTotalMaxHp = totHp;
            c.resultingHp = resHp;
            c.resultingBaseMaxMp = baseMp;
            c.resultingEquipBonusMp = eqMp;
            c.resultingTotalMaxMp = totMp;
            c.resultingMp = resMp;
            c.preservesZeroHp = (oHp != 0 || c.resultingHp == 0);
            c.preservesZeroMp = (oMp != 0 || c.resultingMp == 0);
            c.avoidsEquipmentDoubleCount = true;
            c.summary = "Toi uu nhat: tach bach baseMaxHp/Mp goc va equipmentBonusHp/Mp HD, tranh nhan doi chi so va giu nguyen HP=0/MP=0.";
            out.push_back(c);
        }
    }

    return out;
}

} // namespace ns3unified
