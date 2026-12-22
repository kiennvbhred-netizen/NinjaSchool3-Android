#include "character_validation.hpp"
#include <limits>

namespace ns3unified {

bool CharacterValidation::safeAddInt32(int32_t a, int32_t b, int32_t& out) {
    int64_t sum = static_cast<int64_t>(a) + static_cast<int64_t>(b);
    if (sum > std::numeric_limits<int32_t>::max() || sum < std::numeric_limits<int32_t>::min()) {
        return false;
    }
    out = static_cast<int32_t>(sum);
    return true;
}

ValidationResult CharacterValidation::validateOriginal(const OriginalHeroSnapshot& orig) {
    ValidationResult r;
    if (!orig.present) {
        return r;
    }

    if (!orig.eligibleForMergeEvidence) {
        r.addError("ORIGINAL", "eligible_for_merge_evidence",
                   "4.0A audit marked this original source as eligible_for_merge_evidence=false");
    }

    if (orig.fromRmsFile && !orig.savedFlagValid) {
        r.addError("ORIGINAL", "saved_flag",
                   "RMS ninjasave present but rms_c2F2ZWQ flag is missing or invalid (not [0x01])");
    }

    if (!orig.fromRmsFile && orig.savedFlagValid) {
        r.addWarning("ORIGINAL", "source_kind",
                     "Live/detached snapshot claims savedFlagValid=true without an RMS file; keep detached snapshots distinct from verified RMS");
    }

    if (!orig.hasLevel) {
        r.addError("ORIGINAL", "level", "Missing G[46] level");
    } else if (orig.level < OriginalHeroSnapshot::MIN_LEVEL ||
               orig.level > OriginalHeroSnapshot::EXP_TABLE_MAX_LEVEL) {
        r.addError("ORIGINAL", "level",
                   "Original level out of valid range 24..78 (and outside raw G[377] table 24..90): " +
                   std::to_string(orig.level));
    } else if (orig.level > OriginalHeroSnapshot::MAX_LEVEL) {
        r.addWarning("ORIGINAL", "level",
                     "Original level " + std::to_string(orig.level) +
                     " exceeds 4.0A verified character max level 78 (raw G[377] table has 67 entries up to lv 90); marked UNVERIFIED and blocks merge");
    }

    if (orig.hasExp && orig.exp < 0) {
        r.addError("ORIGINAL", "exp", "Negative EXP: " + std::to_string(orig.exp));
    }

    if (orig.hasQuestStage) {
        if (orig.questStageG62 < 0 || orig.questStageG62 > OriginalHeroSnapshot::MAX_G62_STAGE) {
            r.addError("ORIGINAL", "questStageG62",
                       "Invalid G[62] stage (expected 0..12): " + std::to_string(orig.questStageG62));
        }
    }

    if (orig.hasMapId && (orig.mapId < 0 || orig.mapId > OriginalHeroSnapshot::MAX_MAP_ID)) {
        r.addError("ORIGINAL", "mapId",
                   "Invalid original mapId (expected 0..22): " + std::to_string(orig.mapId));
    }

    if (orig.playTimeSec < 0) {
        r.addError("ORIGINAL", "playTimeSec", "Negative playTimeSec");
    }

    // Vitals: strictly distinguish missing vs 0 vs negative vs over-cap
    if (!orig.hasMaxHp) {
        r.addError("ORIGINAL", "maxHp", "Missing G[29] maxHp");
    } else if (orig.maxHp <= 0 || orig.maxHp > MAX_SANE_HP) {
        r.addError("ORIGINAL", "maxHp",
                   "Invalid original maxHp (expected 1.." + std::to_string(MAX_SANE_HP) + "): " + std::to_string(orig.maxHp));
    }

    if (!orig.hasHp) {
        r.addWarning("ORIGINAL", "hp", "Missing G[30] hp; must NOT default to 0 or full silently");
    } else {
        if (orig.hp < 0) {
            r.addError("ORIGINAL", "hp", "Negative HP: " + std::to_string(orig.hp));
        } else if (orig.hasMaxHp && orig.maxHp > 0 && orig.hp > orig.maxHp) {
            r.addError("ORIGINAL", "hp", "HP exceeds maxHp");
        }
        if (orig.hp == 0 && orig.hasAliveState && orig.alive) {
            r.addError("ORIGINAL", "alive", "Contradiction: hp==0 while alive==true");
        }
    }

    if (!orig.hasMaxMp) {
        r.addError("ORIGINAL", "maxMp", "Missing G[31] maxMp");
    } else if (orig.maxMp <= 0 || orig.maxMp > MAX_SANE_MP) {
        r.addError("ORIGINAL", "maxMp",
                   "Invalid original maxMp (expected 1.." + std::to_string(MAX_SANE_MP) + "): " + std::to_string(orig.maxMp));
    }

    if (!orig.hasMp) {
        r.addWarning("ORIGINAL", "mp", "Missing G[32] mp; must NOT treat missing MP as 0 or refill to full");
    } else {
        // MP == 0 is 100% VALID!
        if (orig.mp < 0) {
            r.addError("ORIGINAL", "mp", "Negative MP: " + std::to_string(orig.mp));
        } else if (orig.hasMaxMp && orig.maxMp > 0 && orig.mp > orig.maxMp) {
            r.addError("ORIGINAL", "mp", "MP exceeds maxMp");
        }
    }

    if (orig.hasMoney && (orig.money < 0 || orig.money > MAX_SANE_MONEY)) {
        r.addError("ORIGINAL", "money", "Money out of valid range: " + std::to_string(orig.money));
    }
    if (orig.hpPotionsOverflow) {
        r.addError("ORIGINAL", "hpPotions", "HP potion slot sum overflowed int32_t or contained negative slot");
    } else if (orig.hasHpPotions && orig.hpPotions < 0) {
        r.addError("ORIGINAL", "hpPotions", "Negative hpPotions");
    }
    if (orig.mpPotionsOverflow) {
        r.addError("ORIGINAL", "mpPotions", "MP potion slot sum overflowed int32_t or contained negative slot");
    } else if (orig.hasMpPotions && orig.mpPotions < 0) {
        r.addError("ORIGINAL", "mpPotions", "Negative mpPotions");
    }
    if (orig.supportItemsOverflow) {
        r.addError("ORIGINAL", "supportItems", "Support item slot sum overflowed int32_t or contained negative slot");
    } else {
        int64_t supSum = 0;
        for (int32_t c : orig.supportItems) {
            if (c < 0) {
                r.addError("ORIGINAL", "supportItems", "Negative support item slot quantity: " + std::to_string(c));
                break;
            }
            supSum += static_cast<int64_t>(c);
            if (supSum > static_cast<int64_t>(std::numeric_limits<int32_t>::max())) {
                r.addError("ORIGINAL", "supportItems", "Support item slot sum overflowed int32_t");
                break;
            }
        }
    }

    return r;
}

ValidationResult CharacterValidation::validateExpansion(const ExpansionHeroSnapshot& exp) {
    ValidationResult r;
    if (!exp.present) {
        return r;
    }

    if (exp.saveSchemaVersion < ExpansionHeroSnapshot::MIN_SCHEMA_VERSION ||
        exp.saveSchemaVersion > ExpansionHeroSnapshot::CURRENT_SCHEMA_VERSION) {
        r.addError("EXPANSION", "saveSchemaVersion",
                   "Unsupported HD save schemaVersion (expected 1..4): " + std::to_string(exp.saveSchemaVersion));
    }

    if (exp.hasUnknownFields) {
        r.addWarning("EXPANSION", "unknown_fields",
                     "Save contains unknown forward fields; preserved as read-only without overwriting");
    }

    // Required core fields (reject empty/incomplete objects)
    if (!exp.hasLevel) {
        r.addError("EXPANSION", "level", "Missing required HD level");
    } else if (exp.level < 1 || exp.level > 200) {
        r.addError("EXPANSION", "level", "HD level out of valid range 1..200: " + std::to_string(exp.level));
    }

    if (exp.hasExp && exp.exp < 0) {
        r.addError("EXPANSION", "exp", "Negative HD EXP");
    }

    // Quest validation against 3.6F canonical 93-quest set
    if (exp.hasInvalidQuestData) {
        r.addError("EXPANSION", "questState.quests",
                   "Invalid questState.quests structure, duplicate keys, >93 entries, or invalid quest state");
    }
    if (exp.hasUnknownQuests) {
        r.addWarning("EXPANSION", "questState.quests",
                     "Save contains unknown/forward-version quest IDs; preserved as UNVERIFIED and excluded from COMPLETED/SKIPPED_BYPASS counts");
    }
    if (exp.hasQuestsCompleted &&
        (exp.questsCompleted < 0 || exp.questsCompleted > ExpansionHeroSnapshot::MAX_36F_QUESTS)) {
        r.addError("EXPANSION", "questsCompleted", "HD questsCompleted out of range 0..93");
    }
    if (exp.questsSkippedBypass < 0 || exp.questsSkippedBypass > ExpansionHeroSnapshot::MAX_36F_QUESTS) {
        r.addError("EXPANSION", "questsSkippedBypass", "HD questsSkippedBypass out of range 0..93");
    }
    if (exp.hasQuestsCompleted) {
        int64_t totalDoneOrBypassed = static_cast<int64_t>(exp.questsCompleted) +
                                      static_cast<int64_t>(exp.questsSkippedBypass);
        if (totalDoneOrBypassed > static_cast<int64_t>(ExpansionHeroSnapshot::MAX_36F_QUESTS)) {
            r.addError("EXPANSION", "questState.quests",
                       "Combined questsCompleted + questsSkippedBypass exceeds 93 canonical 3.6F quests");
        }
    }

    // Equipment validation
    if (exp.hasInvalidEquipData) {
        r.addError("EXPANSION", "rpg.equipped",
                   "Invalid rpg.equipped data (slot out of 0..7, duplicate slot/uid, >8 items, or invalid types)");
    }

    if (exp.equipmentBonusHp < 0) {
        r.addError("EXPANSION", "equipmentBonusHp", "Negative equipmentBonusHp");
    }
    if (exp.equipmentBonusMp < 0) {
        r.addError("EXPANSION", "equipmentBonusMp", "Negative equipmentBonusMp");
    }

    if (!exp.hasTotalMaxHp && !exp.hasExplicitBaseHpCap) {
        r.addError("EXPANSION", "maxHp", "Missing required HD maxHp / rpg.baseHpCap");
    }
    if (!exp.hasTotalMaxMp && !exp.hasExplicitBaseMpCap) {
        r.addError("EXPANSION", "maxMp", "Missing required HD maxMp / rpg.baseMpCap");
    }
    if (!exp.hasHp) {
        r.addError("EXPANSION", "hp", "Missing required HD hp");
    }
    if (!exp.hasMp) {
        r.addError("EXPANSION", "mp", "Missing required HD mp");
    }

    // Check base + equip overflow and strict consistency (mismatch is ERROR, never auto-fixed!)
    int32_t safeDerivedMaxHp = 0;
    bool hasSafeDerivedMaxHp = false;
    if (exp.hasExplicitBaseHpCap) {
        if (exp.baseMaxHp < ExpansionHeroSnapshot::FLOOR_MAX_HP || exp.baseMaxHp > MAX_SANE_HP) {
            r.addError("EXPANSION", "baseMaxHp",
                       "Invalid explicit baseMaxHp: " + std::to_string(exp.baseMaxHp));
        } else {
            int32_t expectedTotal = 0;
            if (!safeAddInt32(exp.baseMaxHp, exp.equipmentBonusHp, expectedTotal) || expectedTotal > MAX_SANE_HP) {
                r.addError("EXPANSION", "totalMaxHp", "Integer overflow or cap exceeded on baseMaxHp + equipmentBonusHp");
            } else {
                safeDerivedMaxHp = expectedTotal;
                hasSafeDerivedMaxHp = true;
                if (exp.hasTotalMaxHp) {
                    if (exp.totalMaxHp < ExpansionHeroSnapshot::FLOOR_MAX_HP || exp.totalMaxHp > MAX_SANE_HP) {
                        r.addError("EXPANSION", "totalMaxHp", "Invalid HD totalMaxHp");
                    } else if (exp.totalMaxHp != expectedTotal) {
                        r.addError("EXPANSION", "totalMaxHp",
                                   "Inconsistent HD HP caps: stored totalMaxHp (" + std::to_string(exp.totalMaxHp) +
                                   ") != baseMaxHp + equipmentBonusHp (" + std::to_string(expectedTotal) +
                                   "); refusing to auto-fix or finalize total");
                    }
                }
            }
        }
    } else if (exp.hasTotalMaxHp) {
        if (exp.totalMaxHp < ExpansionHeroSnapshot::FLOOR_MAX_HP || exp.totalMaxHp > MAX_SANE_HP) {
            r.addError("EXPANSION", "totalMaxHp", "Invalid HD totalMaxHp");
        } else {
            r.addWarning("EXPANSION", "baseMaxHp",
                         "Legacy/incomplete HD save missing rpg.baseHpCap; baseMaxHp is UNVERIFIED to prevent equipment double-counting");
        }
    }

    int32_t safeDerivedMaxMp = 0;
    bool hasSafeDerivedMaxMp = false;
    if (exp.hasExplicitBaseMpCap) {
        if (exp.baseMaxMp < ExpansionHeroSnapshot::FLOOR_MAX_MP || exp.baseMaxMp > MAX_SANE_MP) {
            r.addError("EXPANSION", "baseMaxMp",
                       "Invalid explicit baseMaxMp: " + std::to_string(exp.baseMaxMp));
        } else {
            int32_t expectedTotal = 0;
            if (!safeAddInt32(exp.baseMaxMp, exp.equipmentBonusMp, expectedTotal) || expectedTotal > MAX_SANE_MP) {
                r.addError("EXPANSION", "totalMaxMp", "Integer overflow or cap exceeded on baseMaxMp + equipmentBonusMp");
            } else {
                safeDerivedMaxMp = expectedTotal;
                hasSafeDerivedMaxMp = true;
                if (exp.hasTotalMaxMp) {
                    if (exp.totalMaxMp < ExpansionHeroSnapshot::FLOOR_MAX_MP || exp.totalMaxMp > MAX_SANE_MP) {
                        r.addError("EXPANSION", "totalMaxMp", "Invalid HD totalMaxMp");
                    } else if (exp.totalMaxMp != expectedTotal) {
                        r.addError("EXPANSION", "totalMaxMp",
                                   "Inconsistent HD MP caps: stored totalMaxMp (" + std::to_string(exp.totalMaxMp) +
                                   ") != baseMaxMp + equipmentBonusMp (" + std::to_string(expectedTotal) +
                                   "); refusing to auto-fix or finalize total");
                    }
                }
            }
        }
    } else if (exp.hasTotalMaxMp) {
        if (exp.totalMaxMp < ExpansionHeroSnapshot::FLOOR_MAX_MP || exp.totalMaxMp > MAX_SANE_MP) {
            r.addError("EXPANSION", "totalMaxMp", "Invalid HD totalMaxMp");
        } else {
            r.addWarning("EXPANSION", "baseMaxMp",
                         "Legacy/incomplete HD save missing rpg.baseMpCap; baseMaxMp is UNVERIFIED to prevent equipment double-counting");
        }
    }

    int32_t effectiveMaxHp = (exp.hasTotalMaxHp && exp.totalMaxHp > 0) ? exp.totalMaxHp
                           : (hasSafeDerivedMaxHp ? safeDerivedMaxHp : 0);
    if (exp.hasHp) {
        if (exp.hp < 0) {
            r.addError("EXPANSION", "hp", "Negative HD HP");
        } else if (effectiveMaxHp > 0 && exp.hp > effectiveMaxHp) {
            r.addError("EXPANSION", "hp", "HD HP exceeds totalMaxHp");
        }
        if (exp.hp == 0 && exp.hasAliveState && exp.alive) {
            r.addError("EXPANSION", "alive", "Contradiction: HD hp==0 while alive==true");
        }
    }

    int32_t effectiveMaxMp = (exp.hasTotalMaxMp && exp.totalMaxMp > 0) ? exp.totalMaxMp
                           : (hasSafeDerivedMaxMp ? safeDerivedMaxMp : 0);
    if (exp.hasMp) {
        if (exp.mp < 0) {
            r.addError("EXPANSION", "mp", "Negative HD MP");
        } else if (effectiveMaxMp > 0 && exp.mp > effectiveMaxMp) {
            r.addError("EXPANSION", "mp", "HD MP exceeds totalMaxMp");
        }
    }

    if (exp.hasMoney && (exp.money < 0 || exp.money > MAX_SANE_MONEY)) {
        r.addError("EXPANSION", "money", "HD money out of valid range");
    }
    if (exp.hasHpPotions && exp.hpPotions < 0) {
        r.addError("EXPANSION", "hpPotions", "Negative HD hpPotions");
    }
    if (exp.hasMpPotions && exp.mpPotions < 0) {
        r.addError("EXPANSION", "mpPotions", "Negative HD mpPotions");
    }
    if (exp.bloodStonesOverflow) {
        r.addError("EXPANSION", "bloodStones",
                   "Blood stone quantity invalid (<=0), overflowed int32_t, or conflicted between top-level and rpg.inventory");
    } else if (exp.hasBloodStones && exp.bloodStones < 0) {
        r.addError("EXPANSION", "bloodStones", "Negative bloodStones");
    }

    return r;
}

} // namespace ns3unified
