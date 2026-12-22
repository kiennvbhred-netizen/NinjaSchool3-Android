#pragma once

#include "expansion_types.hpp"
#include <functional>
#include <vector>

namespace ns3exp {

struct BossCallbacks {
    std::function<void(int32_t, float, float)> damagePlayer; // (rawDmg, knockDir, stunSec)
    std::function<void(const Projectile&)> spawnProjectile;
    std::function<void(const DangerZone&)> spawnDangerZone;
    std::function<void(float, float, int32_t, int32_t, float)> spawnParticles;
    std::function<void(int32_t, float, float, int32_t, float)> spawnVfx;
    std::function<void(float, float)> triggerShake;
    std::function<void(float, bool)> summonWolf; // (x, isShadowWolf)
    std::function<int32_t()> countSummonedWolves;
    std::function<float(float)> groundAt;
};

struct WolfGodArenaConfig {
    float minX = 2230.0f;
    float maxX = 3460.0f;
    float floorY = 820.0f;
    float triggerX = 2255.0f;
    float leftPillarX = 2440.0f;
    float rightPillarX = 3280.0f;
};

struct WolfGodOutput {
    bool hitPlayer = false;
    int32_t playerDmg = 0;
    float playerKnockDir = 0.0f;
    float playerSlowSec = 0.0f;
    int32_t enteredPhase = 0; // 0=none, 2=P2, 3=P3
    bool clearOldCombat = false;
    bool pillarCracked = false;
    float eclipseDimSec = 0.0f;
    float safeGapMinX = 0.0f;
    float safeGapMaxX = 0.0f;
    std::vector<Projectile> newProjectiles;
    std::vector<DangerZone> newDangerZones;
    std::vector<CombatVfx> newVfx;
};

class WolfGodAI {
public:
    static WolfGodOutput update(Entity& b, float dt,
                                float playerX, float playerY, bool playerDead,
                                const WolfGodArenaConfig& cfg,
                                bool& arenaTriggered);
    static void resetBoss(Entity& b, const WolfGodArenaConfig& cfg);
};

class BossAI {
public:
    static void updateBloodWolfBoss(Entity& b, float dt,
                                    float playerX, float playerY, bool playerDead,
                                    const CombatBalance& bal,
                                    int32_t& outBossPhase,
                                    const BossCallbacks& cb);
};

} // namespace ns3exp
