#pragma once

#include "expansion_types.hpp"
#include "status_effects.hpp"
#include <functional>
#include <vector>

namespace ns3exp {

struct SkillSlotState {
    float cooldown = 0.0f;
    float maxCooldown = 4.0f;
    float mpCostPct = 0.08f;
    bool requiresFullRage = false;
};

struct SkillRuntime {
    SkillSlotState slots[4];
    int32_t rage = 0;
    float rageHitGateTimer = 0.0f; // Rate-limits multi-hit rage gain
    std::vector<ShadowClone> clones;

    void initDefaults();
    void resetAll();
    void updateCooldowns(float dt);
    bool canCast(int32_t skillIdx, int32_t curMp, int32_t maxMp, const CombatBalance& bal) const;
    int32_t mpCostFor(int32_t skillIdx, int32_t maxMp) const;
    void addRage(int32_t delta, bool isMultiHit, const CombatBalance& bal);
};

struct SkillCastCallbacks {
    std::function<void(Entity&, int32_t, float, bool, int32_t)> damageEntity;
    std::function<void(float, float, int32_t, int32_t, float)> spawnParticles;
    std::function<void(int32_t, float, float, int32_t, float)> spawnVfx;
    std::function<void(float, float, int32_t, int32_t, int32_t)> spawnAfterimage;
    std::function<void(const Projectile&)> spawnProjectile;
    std::function<float(float)> groundAt;
    std::function<void(float, float)> triggerHitStopAndShake;
};

class SkillSystem {
public:
    // Cast skillIdx in [0..3]:
    // 0: Loi Dinh Tram, 1: Hoa Long Kiem, 2: Anh Phan Than, 3: Huyet Nguyet Tram
    static bool castSkill(int32_t skillIdx,
                          SkillRuntime& rt,
                          const CombatBalance& bal,
                          const CombatStats& heroStats,
                          HeroStatusState& heroStatus,
                          float& px, float& py, int32_t facing, float worldW,
                          int32_t& curMp, int32_t maxMp,
                          std::vector<Entity>& entities,
                          const SkillCastCallbacks& cb);

    // Update autonomous Shadow Clones (cannot re-summon clones, cannot double rewards)
    static void updateClones(SkillRuntime& rt, float dt,
                             std::vector<Entity>& entities,
                             const SkillCastCallbacks& cb);
};

} // namespace ns3exp
