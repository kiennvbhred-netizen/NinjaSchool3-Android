#pragma once

#include "equipment_system.hpp"
#include "expansion_types.hpp"
#include "item_database.hpp"
#include "status_effects.hpp"
#include <cstdint>

namespace ns3exp {

struct CharacterStatsSummary {
    int32_t baseAtk = 0;
    int32_t baseDef = 0;
    int32_t baseMaxHp = 120;
    int32_t baseMaxMp = 80;

    int32_t equipAtk = 0;
    int32_t equipDef = 0;
    int32_t equipHp = 0;
    int32_t equipMp = 0;

    int32_t totalAtk = 0;
    int32_t totalDef = 0;
    int32_t totalMaxHp = 120;
    int32_t totalMaxMp = 80;

    float critRate = 0.16f;        // Capped <= 0.60f
    float critDamage = 1.65f;
    float equipAspdBonus = 0.0f;   // Capped <= 0.30f
    float equipMspdBonus = 0.0f;   // Capped <= 0.20f
    float totalAttackSpeed = 1.0f;
    float totalMoveSpeed = 116.0f;
    float dodgeRate = 0.05f;
    float equipLifesteal = 0.0f;   // Capped <= 0.12f
    float totalLifesteal = 0.0f;   // equipLifesteal + Awakening 0.05f
    float skillDamageBonus = 0.0f; // +0.08f from Blood Moon 2-piece set
    bool bloodMoonSetActive = false;
    int32_t bloodMoonSetCount = 0;
    int32_t combatPower = 0;       // Display-only metric
};

class CharacterStatsCalculator {
public:
    static constexpr float CAP_CRIT_RATE       = 0.60f;
    static constexpr float CAP_EQUIP_LIFESTEAL = 0.12f;
    static constexpr float CAP_EQUIP_ASPD      = 0.30f;
    static constexpr float CAP_EQUIP_MSPD      = 0.20f;
    static constexpr float ENHANCE_PER_LEVEL   = 0.05f;

    // Computes scaled single item integer stat with +5% per enhancement level (linear)
    static int32_t scaledIntStat(int32_t baseVal, int32_t enhanceLevel);
    static float scaledFloatStat(float baseVal, int32_t enhanceLevel);

    // Deterministic clean recompute from base + equipment + enhance + set + active buffs
    static CharacterStatsSummary recompute(int32_t level, int32_t weaponIdx,
                                           int32_t baseMaxHp, int32_t baseMaxMp,
                                           const CombatBalance& bal,
                                           const HeroStatusState& status,
                                           const ItemDatabase& db,
                                           const EquipmentSystem& equip);

    static CombatStats toCombatStats(const CharacterStatsSummary& sum);
};

} // namespace ns3exp
