#pragma once
#include "difficulty_balance_engine.hpp"
#include <cstdint>
#include <string>

namespace ns3 {
namespace difficulty {

// Global singleton runtime adapter bridging B3/CDE/FG/H/I without replacing shared files.
DifficultyBalanceEngine& globalDifficultyEngine();

} // namespace difficulty
} // namespace ns3

extern "C" {
int32_t ns3_diff_is_active_c();
int32_t ns3_diff_get_active_level_c();
void ns3_diff_scale_entity_once_c(int32_t* inOutMaxHp, int32_t* inOutAtk, int32_t tier, int32_t origin, int32_t alreadyScaled);
int32_t ns3_diff_clamp_boss_phase_damage_c(int32_t curHp, int32_t maxHp, int32_t dmg, int32_t totalPhases, int32_t curPhase);
float ns3_diff_scale_telegraph_c(float baseSec);
int64_t ns3_diff_scale_reward_c(int64_t baseAmount, int32_t rewardCategory);
void ns3_diff_begin_encounter_lock_c(uint64_t encounterId);
void ns3_diff_clear_encounter_lock_c();
void ns3_diff_sync_world_domain_c(int32_t worldDomain);
int32_t ns3_diff_scale_incoming_damage_c(int32_t rawDmg, int32_t tier, int32_t origin);
int32_t ns3_diff_scale_player_hit_against_target_c(int32_t rawDmg, int32_t tier, int32_t origin);
}
