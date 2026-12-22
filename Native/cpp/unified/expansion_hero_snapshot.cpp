#include "expansion_hero_snapshot.hpp"

namespace ns3unified {

ExpansionHeroSnapshot ExpansionHeroSnapshot::makeDefaultHd(bool synthetic) {
    ExpansionHeroSnapshot s;
    s.present = true;
    s.isSyntheticTestData = synthetic;
    s.saveSchemaVersion = CURRENT_SCHEMA_VERSION;
    s.rpgSchemaVersion = 2;
    s.saveIdentifier = synthetic ? "SYNTHETIC_UNIT_TEST_ONLY:hd_default" : "hd_default";

    s.hasLevel = true;
    s.level = DEFAULT_LEVEL;
    s.hasExp = true;
    s.exp = 0;
    s.hasMapId = true;
    s.mapId = 101;
    s.hasIsNewCharacter = true;
    s.isNewCharacter = true;
    s.hasQuestsCompleted = true;
    s.questsCompleted = 0;
    s.questsSkippedBypass = 0;
    s.hasBossDefeated = true;
    s.bossDefeated = false;

    s.hasHp = true;
    s.hp = DEFAULT_MAX_HP;
    s.hasExplicitBaseHpCap = true;
    s.baseMaxHp = DEFAULT_MAX_HP;
    s.hasEquipmentBonusHp = true;
    s.equipmentBonusHp = 0;
    s.hasTotalMaxHp = true;
    s.totalMaxHp = DEFAULT_MAX_HP;

    s.hasMp = true;
    s.mp = DEFAULT_MAX_MP;
    s.hasExplicitBaseMpCap = true;
    s.baseMaxMp = DEFAULT_MAX_MP;
    s.hasEquipmentBonusMp = true;
    s.equipmentBonusMp = 0;
    s.hasTotalMaxMp = true;
    s.totalMaxMp = DEFAULT_MAX_MP;

    s.hasRage = true;
    s.rage = 0;
    s.hasAwakened = true;
    s.awakened = false;
    s.hasAliveState = true;
    s.alive = true;

    s.hasMoney = true;
    s.money = 0;
    s.hasHpPotions = true;
    s.hpPotions = 3;
    s.hasMpPotions = true;
    s.mpPotions = 3;
    s.hasBloodStones = true;
    s.bloodStones = 0;

    s.hasEquippedSlots = true;
    s.equippedItemIds[0] = "eq_wpn_katana";
    s.hasCombatStats = true;
    s.baseAtk = 32;
    s.equipAtk = 8;
    s.totalAtk = 40;
    s.baseDef = 10;
    s.equipDef = 0;
    s.totalDef = 10;
    return s;
}

bool ExpansionHeroSnapshot::hasAnyEquipmentStatBonus() const {
    return equipmentBonusHp != 0 || equipmentBonusMp != 0 || equipAtk != 0 || equipDef != 0;
}

} // namespace ns3unified
