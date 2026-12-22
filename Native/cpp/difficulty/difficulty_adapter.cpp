#include "difficulty_adapter.hpp"

namespace ns3 {
namespace difficulty {

DifficultyBalanceEngine& globalDifficultyEngine() {
    static DifficultyBalanceEngine instance;
    return instance;
}

} // namespace difficulty
} // namespace ns3

extern "C" {

int32_t ns3_diff_is_active_c() {
    return ns3::difficulty::isUnifiedDifficultyActive() ? 1 : 0;
}

int32_t ns3_diff_get_active_level_c() {
    return static_cast<int32_t>(ns3::difficulty::globalDifficultyEngine().activeDifficulty());
}

void ns3_diff_scale_entity_once_c(int32_t* inOutMaxHp, int32_t* inOutAtk, int32_t tier, int32_t origin, int32_t alreadyScaled) {
    if (!inOutMaxHp && !inOutAtk) return;
    if (!ns3::difficulty::isUnifiedDifficultyActive()) return;
    const auto t = static_cast<ns3::difficulty::EnemyTier>(tier);
    const auto o = static_cast<ns3::difficulty::ScalingOrigin>(origin);
    int32_t hpVal = inOutMaxHp ? *inOutMaxHp : 100;
    int32_t atkVal = inOutAtk ? *inOutAtk : 100;
    const auto scaled = ns3::difficulty::globalDifficultyEngine().applyEntityDifficultyOnce(
        hpVal, atkVal, t, o, alreadyScaled != 0);
    if (inOutMaxHp) *inOutMaxHp = scaled.maxHp;
    if (inOutAtk) *inOutAtk = scaled.atk;
}

int32_t ns3_diff_scale_incoming_damage_c(int32_t rawDmg, int32_t tier, int32_t origin) {
    if (rawDmg <= 0 || !ns3::difficulty::isUnifiedDifficultyActive()) return rawDmg;
    int32_t scaledAtk = rawDmg;
    ns3_diff_scale_entity_once_c(nullptr, &scaledAtk, tier, origin, 0);
    return scaledAtk < 1 ? 1 : scaledAtk;
}

int32_t ns3_diff_scale_player_hit_against_target_c(int32_t rawDmg, int32_t tier, int32_t origin) {
    if (rawDmg <= 0 || !ns3::difficulty::isUnifiedDifficultyActive()) return rawDmg;
    int32_t refHp = 1000;
    ns3_diff_scale_entity_once_c(&refHp, nullptr, tier, origin, 0);
    if (refHp <= 0 || refHp == 1000) return rawDmg;
    // Effective hit scaled inversely by target HP multiplier (Easy 75%/80% -> faster kill; Hard 130%/125% -> tougher)
    int64_t scaled = (static_cast<int64_t>(rawDmg) * 1000LL + (refHp / 2)) / refHp;
    return scaled < 1 ? 1 : static_cast<int32_t>(scaled);
}

int32_t ns3_diff_clamp_boss_phase_damage_c(int32_t curHp, int32_t maxHp, int32_t dmg, int32_t totalPhases, int32_t curPhase) {
    return ns3::difficulty::globalDifficultyEngine().clampBossPhaseDamage(curHp, maxHp, dmg, totalPhases, curPhase);
}

float ns3_diff_scale_telegraph_c(float baseSec) {
    return ns3::difficulty::globalDifficultyEngine().computeTelegraphDuration(baseSec);
}

int64_t ns3_diff_scale_reward_c(int64_t baseAmount, int32_t rewardCategory) {
    return ns3::difficulty::globalDifficultyEngine().computeScaledReward(
        baseAmount, static_cast<ns3::difficulty::RewardCategory>(rewardCategory));
}

void ns3_diff_begin_encounter_lock_c(uint64_t encounterId) {
    ns3::difficulty::globalDifficultyEngine().beginEncounterRewardLock(encounterId);
}

void ns3_diff_clear_encounter_lock_c() {
    ns3::difficulty::globalDifficultyEngine().clearEncounterRewardLock();
}

void ns3_diff_sync_world_domain_c(int32_t worldDomain) {
    ns3::difficulty::globalDifficultyEngine().syncWorldDomain(worldDomain);
}

} // extern "C"
