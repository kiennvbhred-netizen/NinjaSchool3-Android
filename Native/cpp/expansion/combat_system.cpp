#include "combat_system.hpp"
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
#include "../difficulty/difficulty_adapter.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ns3exp {

namespace {

bool extractFloatKey(const std::string& src, const char* key, float& outVal) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = src.find(needle);
    if (pos == std::string::npos) return false;
    pos = src.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\n' || src[pos] == '\r')) pos++;
    if (pos >= src.size()) return false;
    char* endPtr = nullptr;
    float v = std::strtof(src.c_str() + pos, &endPtr);
    if (endPtr == src.c_str() + pos) return false;
    outVal = v;
    return true;
}

} // namespace

bool CombatSystem::loadBalanceFromJson(const std::string& jsonText, CombatBalance& outBal) {
    if (jsonText.empty()) return false;
    extractFloatKey(jsonText, "hitboxWidth", outBal.hitboxW);
    extractFloatKey(jsonText, "hitboxHeight", outBal.hitboxH);
    extractFloatKey(jsonText, "baseAtk", outBal.baseAtk);
    extractFloatKey(jsonText, "atkPerLevel", outBal.atkPerLevel);
    extractFloatKey(jsonText, "weaponAtkBonus", outBal.weaponAtkBonus);
    extractFloatKey(jsonText, "baseDef", outBal.baseDef);
    extractFloatKey(jsonText, "defPerLevel", outBal.defPerLevel);
    extractFloatKey(jsonText, "critRate", outBal.critRate);
    extractFloatKey(jsonText, "critDamage", outBal.critDamage);
    extractFloatKey(jsonText, "moveSpeed", outBal.moveSpeed);
    extractFloatKey(jsonText, "dodgeRate", outBal.dodgeRate);

    extractFloatKey(jsonText, "resetSeconds", outBal.comboResetSec);
    extractFloatKey(jsonText, "inputBufferSeconds", outBal.inputBufferSec);
    extractFloatKey(jsonText, "counterFadeSeconds", outBal.counterFadeSec);

    extractFloatKey(jsonText, "dashDistance", outBal.dashDistance);
    extractFloatKey(jsonText, "dashDuration", outBal.dashDuration);
    extractFloatKey(jsonText, "dashCooldown", outBal.dashCooldown);
    extractFloatKey(jsonText, "dashIFrameSec", outBal.dashIFrameSec);
    extractFloatKey(jsonText, "doubleJumpVelY", outBal.doubleJumpVelY);
    extractFloatKey(jsonText, "perfectDodgeWindow", outBal.perfectDodgeWindow);
    extractFloatKey(jsonText, "perfectDodgeSlowSec", outBal.perfectDodgeSlowSec);
    extractFloatKey(jsonText, "perfectDodgeSlowScale", outBal.perfectDodgeSlowScale);
    extractFloatKey(jsonText, "perfectDodgeMpRestorePct", outBal.perfectDodgeMpPct);
    extractFloatKey(jsonText, "perfectDodgeNextDmgBonus", outBal.perfectDodgeNextDmgBonus);

    extractFloatKey(jsonText, "awakeningDurationSec", outBal.awakeningDur);
    extractFloatKey(jsonText, "awakeningAtkSpdBonus", outBal.awakeningAtkSpdBonus);
    extractFloatKey(jsonText, "awakeningMoveSpdBonus", outBal.awakeningMoveSpdBonus);
    extractFloatKey(jsonText, "awakeningLifestealPct", outBal.awakeningLifesteal);

    extractFloatKey(jsonText, "normalMobHitsToKill", outBal.normalMobHits);
    extractFloatKey(jsonText, "eliteMobHitsToKill", outBal.eliteMobHits);
    extractFloatKey(jsonText, "bossTargetTtkSeconds", outBal.bossTargetTtk);
    extractFloatKey(jsonText, "normalMobDmgMaxHpPct", outBal.normalMobDmgPct);
    extractFloatKey(jsonText, "eliteMobDmgMaxHpPct", outBal.eliteMobDmgPct);
    extractFloatKey(jsonText, "bossNormalDmgMaxHpPct", outBal.bossNormalDmgPct);
    extractFloatKey(jsonText, "bossUltDmgMaxHpPct", outBal.bossUltDmgPct);
    extractFloatKey(jsonText, "defMitigationK", outBal.defMitigationK);

    extractFloatKey(jsonText, "arenaMinX", outBal.bossArenaMinX);
    extractFloatKey(jsonText, "arenaMaxX", outBal.bossArenaMaxX);
    extractFloatKey(jsonText, "phase2HpRatio", outBal.bossPhase2Ratio);
    extractFloatKey(jsonText, "phase3HpRatio", outBal.bossPhase3Ratio);
    extractFloatKey(jsonText, "ultWarningSec", outBal.bossUltWarnSec);
    extractFloatKey(jsonText, "ultWeakenedSec", outBal.bossUltWeakSec);
    return true;
}

CombatStats CombatSystem::computeHeroStats(int32_t level, int32_t weaponIdx,
                                           const CombatBalance& bal,
                                           const HeroStatusState& status) {
    CombatStats s;
    const int32_t lv = std::max(1, level);
    const int32_t wIdx = std::max(0, weaponIdx);
    s.atk = static_cast<int32_t>(std::round(bal.baseAtk + lv * bal.atkPerLevel + wIdx * bal.weaponAtkBonus));
    s.def = static_cast<int32_t>(std::round(bal.baseDef + lv * bal.defPerLevel));
    s.critRate = bal.critRate;
    s.critDamage = bal.critDamage;
    s.dodgeRate = bal.dodgeRate;
    s.attackSpeed = 1.0f + (status.isAwakened() ? bal.awakeningAtkSpdBonus : 0.0f);
    s.moveSpeed = bal.moveSpeed * (status.isAwakened() ? (1.0f + bal.awakeningMoveSpdBonus) : 1.0f);
    if (status.isSlowed()) {
        s.moveSpeed *= 0.55f;
    }
    return s;
}

void CombatSystem::scaleEntityForHero(Entity& e, int32_t heroMaxHp,
                                      const CombatStats& heroBaseStats,
                                      const CombatBalance& bal) {
    const float k = std::max(20.0f, bal.defMitigationK);
    // Expected average normal combo hit damage (weighted mean of 1.0, 1.25, 1.75 * crit factor)
    const float critEv = 1.0f + heroBaseStats.critRate * (heroBaseStats.critDamage - 1.0f);
    const float avgComboHit = heroBaseStats.atk * 1.30f * critEv;
    const float heroDefMit = k / (k + static_cast<float>(heroBaseStats.def));
    const float safeHeroHp = static_cast<float>(std::max(120, heroMaxHp));

    if (e.type == ENT_MINI_BOSS_WOLF) {
        // Boss DEF ~ 28% mitigation; realistic player active DPS ~ (combo + 4 skills + clones + dodges)
        // Average combo cycle = (1.0+1.25+1.75)/1.05s = 3.81 * ATK/s raw; with ~48% uptime while dodging boss patterns
        // plus skills (Loi Dinh 2.4/4s + Hoa Long 3.7/7s + Clones 1.4/15s + Ult 6.5/30s = +1.44 ATK/s) -> ~3.25 * ATK * critEv/s
        e.def = std::max(18, static_cast<int32_t>(heroBaseStats.atk * 0.40f));
        const float bossMit = k / (k + static_cast<float>(e.def));
        const float realisticDps = heroBaseStats.atk * 2.15f * critEv * bossMit;
        e.maxHp = std::max(1800, static_cast<int32_t>(std::round(realisticDps * bal.bossTargetTtk)));
        e.hp = e.maxHp;
        // Target boss normal attack = ~8% hero MaxHP after hero DEF mitigation
        e.atk = std::max(24, static_cast<int32_t>(std::round((safeHeroHp * bal.bossNormalDmgPct) / heroDefMit)));
    } else if (e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_DEMON_SPIDER) {
        // Elite mobs: 8-15 normal hits (target ~11), ~6.5% MaxHP per hit
        e.def = std::max(10, static_cast<int32_t>(heroBaseStats.atk * 0.22f));
        const float mit = k / (k + static_cast<float>(e.def));
        const float perHit = std::max(12.0f, avgComboHit * mit);
        const float typeMult = (e.type == ENT_MOB_DEMON_SPIDER) ? 1.08f : 0.96f;
        e.maxHp = std::max(240, static_cast<int32_t>(std::round(perHit * bal.eliteMobHits * typeMult)));
        e.hp = e.maxHp;
        e.atk = std::max(14, static_cast<int32_t>(std::round((safeHeroHp * bal.eliteMobDmgPct) / heroDefMit)));
    } else {
        // Normal mobs (Wolf, Wisp): 3-6 normal hits (target ~4.5), ~4% MaxHP per hit
        e.def = std::max(5, static_cast<int32_t>(heroBaseStats.atk * 0.10f));
        const float mit = k / (k + static_cast<float>(e.def));
        const float perHit = std::max(10.0f, avgComboHit * mit);
        const float typeMult = e.summoned ? 0.65f : ((e.type == ENT_MOB_WISP) ? 0.90f : 1.05f);
        e.maxHp = std::max(90, static_cast<int32_t>(std::round(perHit * bal.normalMobHits * typeMult)));
        e.hp = e.maxHp;
        e.atk = std::max(10, static_cast<int32_t>(std::round((safeHeroHp * bal.normalMobDmgPct) / heroDefMit)));
    }
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
    {
        const int32_t tier = (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN || e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD) ? 2
                           : ((e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_DEMON_SPIDER) ? 1 : 0);
        // Apply difficulty AT MOST ONCE on Hero-auto-scaled entity (origin=1 HERO_AUTO_SCALED)
        ns3_diff_scale_entity_once_c(&e.maxHp, &e.atk, tier, 1, 0);
        e.hp = e.maxHp;
    }
#endif
}

DamageResult CombatSystem::computePlayerDamage(int32_t baseAtk, float skillMult,
                                               const CombatStats& heroStats,
                                               const HeroStatusState& heroStatus,
                                               const Entity& target,
                                               const CombatBalance& bal,
                                               float rand01,
                                               bool consumePerfectDodgeBuff,
                                               bool& outConsumedPdBuff) {
    DamageResult res;
    outConsumedPdBuff = false;
    const float k = std::max(20.0f, bal.defMitigationK);
    const float mit = k / (k + static_cast<float>(std::max(0, target.def)));

    float dmg = static_cast<float>(std::max(1, baseAtk)) * skillMult * mit;
    if (consumePerfectDodgeBuff && heroStatus.hasPerfectDodgeBuff()) {
        dmg *= (1.0f + bal.perfectDodgeNextDmgBonus);
        outConsumedPdBuff = true;
    }
    if (target.weakenedTimer > 0.0f) {
        dmg *= 1.25f;
    }
    if (rand01 < heroStats.critRate) {
        res.isCrit = true;
        dmg *= heroStats.critDamage;
    }
    res.finalDamage = std::max(1, static_cast<int32_t>(std::round(dmg)));
    if (heroStatus.isAwakened()) {
        res.lifestealHeal = std::max(1, static_cast<int32_t>(std::round(res.finalDamage * bal.awakeningLifesteal)));
    }
    return res;
}

DamageResult CombatSystem::computeEnemyDamage(int32_t enemyAtk, float attackMult,
                                              const CombatStats& heroStats,
                                              const CombatBalance& bal,
                                              float rand01) {
    DamageResult res;
    if (rand01 < heroStats.dodgeRate) {
        res.dodged = true;
        return res;
    }
    const float k = std::max(20.0f, bal.defMitigationK);
    const float mit = k / (k + static_cast<float>(std::max(0, heroStats.def)));
    res.finalDamage = std::max(1, static_cast<int32_t>(std::round(enemyAtk * attackMult * mit)));
    return res;
}

} // namespace ns3exp
