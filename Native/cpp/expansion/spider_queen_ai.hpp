#pragma once

#include "expansion_types.hpp"
#include <cstdint>
#include <vector>

namespace ns3exp {

struct SpiderQueenArenaConfig {
    int32_t bossType = ENT_BOSS_SPIDER_QUEEN;
    float triggerX = 660.0f;
    float minX = 540.0f;
    float maxX = 1680.0f;
    float floorY = 640.0f;
    float ceilingY = 124.0f;
};

struct SpiderQueenOutput {
    bool hitPlayer = false;
    int32_t playerDmg = 0;
    float playerKnockDir = 0.0f;
    float playerSlowSec = 0.0f;
    bool spawnSummon = false;
    float summonX = 0.0f;
    float summonY = 0.0f;
    bool shatterSidePlatforms = false;
    int32_t enteredPhase = 0; // 2 or 3 when phase transition triggers (once each!)
    std::vector<Projectile> newProjectiles;
    std::vector<DangerZone> newDangerZones;
    std::vector<CombatVfx> newVfx;
};

class SpiderQueenAI {
public:
    static SpiderQueenOutput update(
        Entity& boss,
        float dt,
        float px, float py,
        const SpiderQueenArenaConfig& arena,
        int32_t activeSpiderlings,
        bool& arenaTriggered);
};


class AncientGuardianAI {
public:
    static SpiderQueenOutput update(
        Entity& boss,
        float dt,
        float px, float py,
        const SpiderQueenArenaConfig& arena,
        bool& arenaTriggered);
};

} // namespace ns3exp
