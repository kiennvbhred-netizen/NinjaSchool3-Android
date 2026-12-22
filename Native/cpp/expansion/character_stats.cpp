#include "character_stats.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

int32_t CharacterStatsCalculator::scaledIntStat(int32_t baseVal, int32_t enhanceLevel) {
    if (baseVal == 0) return 0;
    int32_t lv = std::clamp(enhanceLevel, 0, 10);
    float mult = 1.0f + lv * ENHANCE_PER_LEVEL;
    return static_cast<int32_t>(std::round(baseVal * mult));
}

float CharacterStatsCalculator::scaledFloatStat(float baseVal, int32_t enhanceLevel) {
    if (baseVal == 0.0f) return 0.0f;
    int32_t lv = std::clamp(enhanceLevel, 0, 10);
    float mult = 1.0f + lv * ENHANCE_PER_LEVEL;
    return baseVal * mult;
}

CharacterStatsSummary CharacterStatsCalculator::recompute(int32_t level, int32_t weaponIdx,
                                                          int32_t baseMaxHp, int32_t baseMaxMp,
                                                          const CombatBalance& bal,
                                                          const HeroStatusState& status,
                                                          const ItemDatabase& db,
                                                          const EquipmentSystem& equip) {
    CharacterStatsSummary s;
    const int32_t lv = std::max(1, level);
    const int32_t wIdx = std::max(0, weaponIdx);

    s.baseAtk = static_cast<int32_t>(std::round(bal.baseAtk + lv * bal.atkPerLevel + wIdx * bal.weaponAtkBonus));
    s.baseDef = static_cast<int32_t>(std::round(bal.baseDef + lv * bal.defPerLevel));
    s.baseMaxHp = std::max(120, baseMaxHp);
    s.baseMaxMp = std::max(80, baseMaxMp);

    float eqCritRate = 0.0f;
    float eqCritDmg = 0.0f;
    float eqAspd = 0.0f;
    float eqMspd = 0.0f;
    float eqDodge = 0.0f;
    float eqLifesteal = 0.0f;

    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        const InventoryItem* it = equip.getSlot(slot);
        if (!it) continue;
        const ItemDef* def = db.find(it->itemId);
        if (!def) continue;
        int32_t elv = std::clamp(it->enhanceLevel, 0, 10);
        s.equipAtk += scaledIntStat(def->atk, elv);
        s.equipDef += scaledIntStat(def->def, elv);
        s.equipHp  += scaledIntStat(def->hp, elv);
        s.equipMp  += scaledIntStat(def->mp, elv);
        eqCritRate += scaledFloatStat(def->critRate, elv);
        eqCritDmg  += scaledFloatStat(def->critDmg, elv);
        eqAspd     += scaledFloatStat(def->aspd, elv);
        eqMspd     += scaledFloatStat(def->mspd, elv);
        eqDodge    += scaledFloatStat(def->dodge, elv);
        eqLifesteal += scaledFloatStat(def->lifesteal, elv);
    }

    s.totalAtk = std::max(1, s.baseAtk + s.equipAtk);
    s.totalDef = std::max(0, s.baseDef + s.equipDef);
    s.totalMaxHp = std::max(120, s.baseMaxHp + s.equipHp);
    s.totalMaxMp = std::max(80, s.baseMaxMp + s.equipMp);

    // Enforce strict caps
    s.critRate = std::min(CAP_CRIT_RATE, std::max(0.0f, bal.critRate + eqCritRate));
    s.critDamage = std::max(1.20f, bal.critDamage + eqCritDmg);
    s.equipAspdBonus = std::min(CAP_EQUIP_ASPD, std::max(0.0f, eqAspd));
    s.equipMspdBonus = std::min(CAP_EQUIP_MSPD, std::max(0.0f, eqMspd));
    s.dodgeRate = std::min(0.45f, std::max(0.0f, bal.dodgeRate + eqDodge));
    s.equipLifesteal = std::min(CAP_EQUIP_LIFESTEAL, std::max(0.0f, eqLifesteal));

    // Set bonus: Huyet Nguyet Dong Tam (2 pieces) -> +8% skill damage
    s.bloodMoonSetCount = equip.countEquippedSetPieces(db, "huyet_nguyet_dong_tam");
    s.bloodMoonSetActive = (s.bloodMoonSetCount >= 2);
    if (s.bloodMoonSetActive) {
        const EquipmentSetDef* setDef = db.findSet("huyet_nguyet_dong_tam");
        s.skillDamageBonus = setDef ? setDef->skillDamageBonusPct : 0.08f;
    }

    // Active buffs (Awakening, Slow)
    float awakeAspd = status.isAwakened() ? bal.awakeningAtkSpdBonus : 0.0f;
    float awakeMspd = status.isAwakened() ? bal.awakeningMoveSpdBonus : 0.0f;
    float awakeLs = status.isAwakened() ? bal.awakeningLifesteal : 0.0f;

    s.totalAttackSpeed = 1.0f + s.equipAspdBonus + awakeAspd;
    s.totalMoveSpeed = bal.moveSpeed * (1.0f + s.equipMspdBonus + awakeMspd);
    if (status.isSlowed()) {
        s.totalMoveSpeed *= 0.55f;
    }
    s.totalLifesteal = s.equipLifesteal + awakeLs;

    // Display-only Combat Power (never used in damage formulas)
    double cp = s.totalAtk * 5.2
              + s.totalDef * 3.8
              + s.totalMaxHp * 0.45
              + s.totalMaxMp * 0.35
              + (s.critRate * 100.0) * 14.0
              + ((s.critDamage - 1.0) * 100.0) * 4.0
              + (s.equipAspdBonus * 100.0) * 12.0
              + (s.equipMspdBonus * 100.0) * 8.0
              + (s.equipLifesteal * 100.0) * 18.0
              + (s.bloodMoonSetActive ? 350.0 : 0.0);
    s.combatPower = static_cast<int32_t>(std::round(cp));
    return s;
}

CombatStats CharacterStatsCalculator::toCombatStats(const CharacterStatsSummary& sum) {
    CombatStats cs;
    cs.atk = sum.totalAtk;
    cs.def = sum.totalDef;
    cs.critRate = sum.critRate;
    cs.critDamage = sum.critDamage;
    cs.attackSpeed = sum.totalAttackSpeed;
    cs.moveSpeed = sum.totalMoveSpeed;
    cs.dodgeRate = sum.dodgeRate;
    return cs;
}

} // namespace ns3exp
