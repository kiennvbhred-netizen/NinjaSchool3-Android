#include "character_field_mapper.hpp"
#include <sstream>

namespace ns3unified {

namespace {

template <typename T>
std::string optInt(bool has, T v) {
    return has ? std::to_string(v) : "MISSING";
}

std::string optBool(bool has, bool v) {
    return has ? (v ? "true" : "false") : "MISSING";
}

} // namespace

std::vector<FieldMappingEntry> CharacterFieldMapper::buildFieldMapping(
    const OriginalHeroSnapshot& orig,
    const ExpansionHeroSnapshot& exp,
    const UnifiedCharacterProfile& u) {

    std::vector<FieldMappingEntry> rows;
    auto add = [&](const std::string& name, const std::string& cat,
                   const std::string& oSrc, const std::string& eSrc,
                   const std::string& oVal, const std::string& eVal,
                   const std::string& pVal, FieldSource chosen, FieldStatus st,
                   const std::string& note) {
        rows.push_back({name, cat, oSrc, eSrc, oVal, eVal, pVal, chosen, st, note});
    };

    // Exact 28 canonical fields matching CHARACTER_FIELD_MAPPING.csv + Python compare_character_profiles.py

    // A. Identity (4)
    add("character_name", "A_IDENTITY", "fn224 (fixed)", "fixed",
        orig.present ? orig.characterName : "MISSING",
        exp.present ? exp.characterName : "MISSING",
        u.characterName.hasValue ? u.characterName.value : "UNSET",
        u.characterName.source, u.characterName.status, u.characterName.note);

    add("character_id", "A_IDENTITY", "none_in_ns3", "none_in_hd_v4",
        orig.hasCharacterId ? orig.characterId : "MISSING",
        exp.hasCharacterId ? exp.characterId : "MISSING",
        u.characterId.hasValue ? u.characterId.value : "NONE",
        u.characterId.source, u.characterId.status, u.characterId.note);

    FieldStatus relStatus = (u.identityRelation == IdentityRelation::CONFIRMED_SAME) ? FieldStatus::MATCH
                          : (u.identityRelation == IdentityRelation::SINGLE_SOURCE_ORIGINAL) ? FieldStatus::BASE_ONLY
                          : (u.identityRelation == IdentityRelation::SINGLE_SOURCE_EXPANSION) ? FieldStatus::EXPANSION_ONLY
                          : (u.identityRelation == IdentityRelation::MISSING_BOTH) ? FieldStatus::MISSING
                          : FieldStatus::UNVERIFIED;
    FieldSource relSource = (u.identityRelation == IdentityRelation::CONFIRMED_SAME) ? FieldSource::BOTH_AGREED
                          : (u.identityRelation == IdentityRelation::SINGLE_SOURCE_ORIGINAL) ? FieldSource::ORIGINAL_GAME
                          : (u.identityRelation == IdentityRelation::SINGLE_SOURCE_EXPANSION) ? FieldSource::EXPANSION_HD
                          : FieldSource::NONE;
    add("identity_relation", "A_IDENTITY", "verifiedLinkToken", "verifiedLinkToken",
        orig.present ? (orig.verifiedLinkToken.empty() ? "UNLINKED" : orig.verifiedLinkToken) : "MISSING",
        exp.present ? (exp.verifiedLinkToken.empty() ? "UNLINKED" : exp.verifiedLinkToken) : "MISSING",
        identityRelationToString(u.identityRelation),
        relSource, relStatus,
        "Requires valid sources + verifiedLinkToken + linkTokenVerified=true for CONFIRMED_SAME");

    add("is_new_character", "A_IDENTITY", "G[62] in {0,1} && G[750]<120", "new_save_state",
        optBool(orig.present && orig.hasIsNewCharacter, orig.isNewCharacter),
        optBool(exp.present && exp.hasIsNewCharacter, exp.isNewCharacter),
        optBool(u.isNewCharacter.hasValue, u.isNewCharacter.value),
        u.isNewCharacter.source, u.isNewCharacter.status, u.isNewCharacter.note);

    // B. Progression (5 canonical + supplementary map/EXP/bypass/boss)
    add("level", "B_PROGRESSION", "G[46] (24..90)", "SaveManager.level (default 10)",
        optInt(orig.present && orig.hasLevel, orig.level),
        optInt(exp.present && exp.hasLevel, exp.level),
        optInt(u.level.hasValue, u.level.value),
        u.level.source, u.level.status, u.level.note);

    add("exp", "B_PROGRESSION", "G[47]", "SaveManager.exp",
        optInt(orig.present && orig.hasExp, orig.exp),
        optInt(exp.present && exp.hasExp, exp.exp),
        optInt(u.exp.hasValue, u.exp.value),
        u.exp.source, u.exp.status, u.exp.note);

    add("original_quest_stage_G62", "B_PROGRESSION", "G[62] (0..12 non-linear)", "N/A",
        optInt(orig.present && orig.hasQuestStage, orig.questStageG62),
        "N/A",
        optInt(u.originalQuestStageG62.hasValue, u.originalQuestStageG62.value),
        u.originalQuestStageG62.source, u.originalQuestStageG62.status, u.originalQuestStageG62.note);

    add("original_base_game_completed", "B_PROGRESSION", "NOT_SAVED_IN_RMS (fn302 deletes)", "N/A",
        orig.present ? "UNVERIFIED_FROM_RMS" : "MISSING_RMS_NOT_COMPLETION",
        "N/A",
        optBool(u.originalBaseGameCompleted.hasValue, u.originalBaseGameCompleted.value),
        u.originalBaseGameCompleted.source, u.originalBaseGameCompleted.status, u.originalBaseGameCompleted.note);

    add("expansion_quests_completed", "B_PROGRESSION", "N/A", "questState.quests (COMPLETED only)",
        "N/A",
        optInt(exp.present && exp.hasQuestsCompleted, exp.questsCompleted),
        optInt(u.expansionQuestsCompleted.hasValue, u.expansionQuestsCompleted.value),
        u.expansionQuestsCompleted.source, u.expansionQuestsCompleted.status, u.expansionQuestsCompleted.note);

    // C. Vitals (11)
    add("hp", "C_VITALS", "G[30]", "SaveManager.hp",
        optInt(orig.present && orig.hasHp, orig.hp),
        optInt(exp.present && exp.hasHp, exp.hp),
        optInt(u.hp.hasValue, u.hp.value),
        u.hp.source, u.hp.status, u.hp.note);

    add("base_max_hp", "C_VITALS", "G[29]", "rpg.baseHpCap (floor 120, default 1200)",
        optInt(orig.present && orig.hasMaxHp, orig.maxHp),
        optInt(exp.present && exp.hasExplicitBaseHpCap, exp.baseMaxHp),
        optInt(u.baseMaxHp.hasValue, u.baseMaxHp.value),
        u.baseMaxHp.source, u.baseMaxHp.status, u.baseMaxHp.note);

    add("equipment_bonus_hp", "C_VITALS", "N/A (0)", "CharacterStatsSummary.equipHp",
        orig.present ? "0" : "MISSING",
        optInt(exp.present && exp.hasEquipmentBonusHp, exp.equipmentBonusHp),
        optInt(u.equipmentBonusHp.hasValue, u.equipmentBonusHp.value),
        u.equipmentBonusHp.source, u.equipmentBonusHp.status, u.equipmentBonusHp.note);

    add("total_max_hp", "C_VITALS", "G[29]", "baseMaxHp + equipHp",
        optInt(orig.present && orig.hasMaxHp, orig.maxHp),
        optInt(exp.present && exp.hasTotalMaxHp, exp.totalMaxHp),
        optInt(u.totalMaxHp.hasValue, u.totalMaxHp.value),
        u.totalMaxHp.source, u.totalMaxHp.status, u.totalMaxHp.note);

    add("mp", "C_VITALS", "G[32] (0 is valid!)", "SaveManager.mp (0 is valid!)",
        optInt(orig.present && orig.hasMp, orig.mp),
        optInt(exp.present && exp.hasMp, exp.mp),
        optInt(u.mp.hasValue, u.mp.value),
        u.mp.source, u.mp.status, u.mp.note);

    add("base_max_mp", "C_VITALS", "G[31]", "rpg.baseMpCap (floor 80, default 400)",
        optInt(orig.present && orig.hasMaxMp, orig.maxMp),
        optInt(exp.present && exp.hasExplicitBaseMpCap, exp.baseMaxMp),
        optInt(u.baseMaxMp.hasValue, u.baseMaxMp.value),
        u.baseMaxMp.source, u.baseMaxMp.status, u.baseMaxMp.note);

    add("equipment_bonus_mp", "C_VITALS", "N/A (0)", "CharacterStatsSummary.equipMp",
        orig.present ? "0" : "MISSING",
        optInt(exp.present && exp.hasEquipmentBonusMp, exp.equipmentBonusMp),
        optInt(u.equipmentBonusMp.hasValue, u.equipmentBonusMp.value),
        u.equipmentBonusMp.source, u.equipmentBonusMp.status, u.equipmentBonusMp.note);

    add("total_max_mp", "C_VITALS", "G[31]", "baseMaxMp + equipMp",
        optInt(orig.present && orig.hasMaxMp, orig.maxMp),
        optInt(exp.present && exp.hasTotalMaxMp, exp.totalMaxMp),
        optInt(u.totalMaxMp.hasValue, u.totalMaxMp.value),
        u.totalMaxMp.source, u.totalMaxMp.status, u.totalMaxMp.note);

    add("rage", "C_VITALS", "N/A", "SkillRuntime.rage",
        "N/A", optInt(exp.present && exp.hasRage, exp.rage), optInt(u.rage.hasValue, u.rage.value),
        u.rage.source, u.rage.status, u.rage.note);

    add("awakened", "C_VITALS", "N/A", "HeroStatusState.isAwakened",
        "N/A", optBool(exp.present && exp.hasAwakened, exp.awakened), optBool(u.awakened.hasValue, u.awakened.value),
        u.awakened.source, u.awakened.status, u.awakened.note);

    add("alive", "C_VITALS", "G[40]!=6 && G[30]>0", "heroDeadState==0 && hp>0",
        optBool(orig.present && orig.hasAliveState, orig.alive),
        optBool(exp.present && exp.hasAliveState, exp.alive),
        optBool(u.alive.hasValue, u.alive.value),
        u.alive.source, u.alive.status, u.alive.note);

    // D. Combat (2) — exact names from CHARACTER_FIELD_MAPPING.csv
    add("original_weapon_atks", "D_COMBAT", "G[23..27] (5 channels)", "N/A",
        orig.present && orig.hasWeaponAtks ? "5_WEAPON_CHANNELS" : "MISSING", "N/A",
        u.originalWeaponAtks.hasValue ? "PRESERVED_BASE_ONLY" : "MISSING",
        u.originalWeaponAtks.source, u.originalWeaponAtks.status, u.originalWeaponAtks.note);

    add("hd_combat_stats", "D_COMBAT", "N/A", "ATK/DEF/Crit/ASPD/Dodge/Lifesteal",
        "N/A",
        (exp.present && exp.hasCombatStats)
            ? ("ATK=" + std::to_string(exp.totalAtk) + ",DEF=" + std::to_string(exp.totalDef))
            : "MISSING",
        u.hdTotalAtk.hasValue
            ? ("ATK=" + std::to_string(u.hdTotalAtk.value) + ",DEF=" + std::to_string(u.hdTotalDef.value))
            : "MISSING",
        u.hdTotalAtk.source, u.hdTotalAtk.status, u.hdTotalAtk.note);

    // E. Equipment (2)
    add("original_equipped_weapon", "E_EQUIPMENT", "G[78]/G[79]", "N/A",
        optInt(orig.present && orig.hasEquippedWeapon, orig.equippedWeaponG78), "N/A",
        optInt(u.originalEquippedWeaponG78.hasValue, u.originalEquippedWeaponG78.value),
        u.originalEquippedWeaponG78.source, u.originalEquippedWeaponG78.status, u.originalEquippedWeaponG78.note);

    add("hd_equipped_slots_8", "E_EQUIPMENT", "N/A", "EquipmentSystem[0..7]",
        "N/A", (exp.present && exp.hasEquippedSlots) ? "8_HD_SLOTS" : "MISSING",
        u.hdEquippedSlots.hasValue ? "PRESERVED_HD_ONLY" : "MISSING",
        u.hdEquippedSlots.source, u.hdEquippedSlots.status, u.hdEquippedSlots.note);

    // F. Resources (4) — READ-ONLY audit in 4.0B1; NEVER summed!
    add("money", "F_RESOURCES", "G[61]", "SaveManager.money",
        optInt(orig.present && orig.hasMoney, orig.money),
        optInt(exp.present && exp.hasMoney, exp.money),
        optInt(u.money.hasValue, u.money.value),
        u.money.source, u.money.status, u.money.note);

    add("hp_potions", "F_RESOURCES", "sum(G[374][0][0..2])", "SaveManager.hpPotions",
        optInt(orig.present && orig.hasHpPotions, orig.hpPotions),
        optInt(exp.present && exp.hasHpPotions, exp.hpPotions),
        optInt(u.hpPotions.hasValue, u.hpPotions.value),
        u.hpPotions.source, u.hpPotions.status, u.hpPotions.note);

    add("mp_potions", "F_RESOURCES", "sum(G[374][0][3..5])", "SaveManager.mpPotions",
        optInt(orig.present && orig.hasMpPotions, orig.mpPotions),
        optInt(exp.present && exp.hasMpPotions, exp.mpPotions),
        optInt(u.mpPotions.hasValue, u.mpPotions.value),
        u.mpPotions.source, u.mpPotions.status, u.mpPotions.note);

    add("blood_stones", "F_RESOURCES", "N/A", "inventory.count(mat_blood_stone)",
        "N/A", optInt(exp.present && exp.hasBloodStones, exp.bloodStones),
        optInt(u.bloodStones.hasValue, u.bloodStones.value),
        u.bloodStones.source, u.bloodStones.status, u.bloodStones.note);

    // Supplementary world/progress audit fields (matched in Python too)
    add("original_map_id", "B_PROGRESSION", "G[113] (0..22)", "N/A",
        optInt(orig.present && orig.hasMapId, orig.mapId), "N/A",
        optInt(u.originalMapId.hasValue, u.originalMapId.value),
        u.originalMapId.source, u.originalMapId.status, u.originalMapId.note);

    add("expansion_map_id", "B_PROGRESSION", "N/A", "SaveManager.mapId (101..112)",
        "N/A", optInt(exp.present && exp.hasMapId, exp.mapId),
        optInt(u.expansionMapId.hasValue, u.expansionMapId.value),
        u.expansionMapId.source, u.expansionMapId.status, u.expansionMapId.note);

    add("expansion_quests_skipped_bypass", "B_PROGRESSION", "N/A", "questState.quests (SKIPPED_BYPASS)",
        "N/A", optInt(exp.present && exp.hasQuestsCompleted, exp.questsSkippedBypass),
        optInt(u.expansionQuestsSkippedBypass.hasValue, u.expansionQuestsSkippedBypass.value),
        u.expansionQuestsSkippedBypass.source, u.expansionQuestsSkippedBypass.status, u.expansionQuestsSkippedBypass.note);

    add("expansion_boss_defeated", "B_PROGRESSION", "N/A", "SaveManager.bossDefeated (HD only)",
        "N/A", optBool(exp.present && exp.hasBossDefeated, exp.bossDefeated),
        optBool(u.expansionBossDefeated.hasValue, u.expansionBossDefeated.value),
        u.expansionBossDefeated.source, u.expansionBossDefeated.status, u.expansionBossDefeated.note);

    add("original_exp_threshold", "B_PROGRESSION", "G[377][lv-24] (game.inc:33660-33930)", "N/A",
        optInt(orig.present && orig.hasExpThreshold, orig.expNextThreshold), "N/A",
        optInt(u.originalExpThreshold.hasValue, u.originalExpThreshold.value),
        u.originalExpThreshold.source, u.originalExpThreshold.status, u.originalExpThreshold.note);

    add("original_exp_remaining", "B_PROGRESSION", "max(0, G[377][lv-24] - G[47])", "N/A",
        optInt(orig.present && orig.hasExpToNext, orig.expToNext), "N/A",
        optInt(u.originalExpRemaining.hasValue, u.originalExpRemaining.value),
        u.originalExpRemaining.source, u.originalExpRemaining.status, u.originalExpRemaining.note);

    return rows;
}

} // namespace ns3unified
