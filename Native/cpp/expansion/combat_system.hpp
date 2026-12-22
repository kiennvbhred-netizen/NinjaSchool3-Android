#pragma once

#include "expansion_types.hpp"
#include "status_effects.hpp"
#include <string>

namespace ns3exp {

struct DamageResult {
    int32_t finalDamage = 0;
    bool isCrit = false;
    bool dodged = false;
    int32_t lifestealHeal = 0;
};

class CombatSystem {
public:
    static bool loadBalanceFromJson(const std::string& jsonText, CombatBalance& outBal);

    // Derive hero combat stats strictly from verified HeroSnapshot fields (level, maxHp, maxMp, weaponIdx)
    static CombatStats computeHeroStats(int32_t level, int32_t weaponIdx,
                                        const CombatBalance& bal,
                                        const HeroStatusState& status);

    // Rebalance mob/elite/boss HP, ATK, DEF dynamically relative to Hero's effective power
    // so normal mobs take ~3-6 hits, elites ~8-15 hits, Mini Boss ~45-90s TTK.
    static void scaleEntityForHero(Entity& e, int32_t heroMaxHp, const CombatStats& heroBaseStats,
                                   const CombatBalance& bal);

    // Player -> Entity damage calculation
    static DamageResult computePlayerDamage(int32_t baseAtk, float skillMult,
                                            const CombatStats& heroStats,
                                            const HeroStatusState& heroStatus,
                                            const Entity& target,
                                            const CombatBalance& bal,
                                            float rand01,
                                            bool consumePerfectDodgeBuff,
                                            bool& outConsumedPdBuff);

    // Entity -> Player damage calculation
    static DamageResult computeEnemyDamage(int32_t enemyAtk, float attackMult,
                                           const CombatStats& heroStats,
                                           const CombatBalance& bal,
                                           float rand01);
};

} // namespace ns3exp
