#pragma once

#include "terrain_collision.hpp"
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace ns3exp {

enum HazardKind : int32_t {
    HZ_POISON_POOL       = 0,
    HZ_STICKY_WEB        = 1,
    HZ_STALACTITE        = 2,
    HZ_POISON_SAC        = 3,
    HZ_SPIDER_EGG        = 4,
    HZ_TOXIC_MIST        = 5,
    HZ_DEEP_WATER        = 6,
    HZ_SHALLOW_WATER     = 7,
    HZ_WATERFALL_CURTAIN = 8,
    HZ_WIND_VENT         = 9,
    HZ_DART_TRAP         = 10
};

enum HazardState : int32_t {
    HSTATE_IDLE   = 0,
    HSTATE_WARN   = 1,
    HSTATE_ACTIVE = 2,
    HSTATE_BROKEN = 3
};

struct HazardDef {
    std::string id;
    int32_t kind = HZ_POISON_POOL;
    float x = 0.0f;
    float y = 0.0f;
    float w = 64.0f;
    float h = 36.0f;
    int32_t dmg = 16;
    int32_t hp = 35;
    float tickSec = 0.75f;
    float triggerDist = 75.0f;
    float radius = 68.0f;
    float cycleSec = 4.0f;
    std::string disabledByMech; // e.g., Chuông Tịnh Sương neutralizes toxic mist
};

struct HazardRuntime {
    HazardDef def;
    float curX = 0.0f;
    float curY = 0.0f;
    float vy = 0.0f;
    int32_t hp = 35;
    int32_t state = HSTATE_IDLE;
    float timer = 0.0f;
    bool hatched = false;
};

struct HazardTickOut {
    int32_t playerPoisonDmg = 0;
    int32_t playerImpactDmg = 0;
    float playerSlowSec = 0.0f;
    bool inPoisonPool = false;
    bool inToxicMist = false;
    bool inDeepWater = false;
    bool inShallowWater = false;
    bool behindWaterfall = false;
    bool inWindVent = false;
    float windPushX = 0.0f;
    int32_t windState = HSTATE_IDLE;
    float toxicBuildupRatio = 0.0f;
    std::vector<std::pair<float, float>> hatchPositions; // spiderlings to spawn
    struct FiredDart { float x; float y; float dirX; int32_t dmg; };
    std::vector<FiredDart> firedDarts;
};

class HazardSystem {
public:
    HazardSystem() = default;

    void clear();
    void load(const std::vector<HazardDef>& defs);

    // Update hazards; if pausedForUi is true, never deals damage or hatches eggs.
    HazardTickOut update(float dt, float px, float py, bool playerInvuln, bool pausedForUi,
                         const TerrainCollision& terrain, int32_t activeSpiderlings, int32_t maxSpiderlings);

    // Melee slash can cut sticky webs and destroy spider eggs before hatching!
    int32_t applyMeleeSlash(float slashMinX, float slashMaxX, float slashMinY, float slashMaxY, int32_t dmg);

    void syncSolvedMechanisms(const std::set<std::string>& solvedMechs);
    void resetBuildup() { toxicMistAcc_ = 0.0f; }
    float toxicBuildupRatio() const { return toxicMistAcc_; }

    const std::vector<HazardRuntime>& hazards() const { return hazards_; }
    bool isPointInPoisonPool(float x, float y) const;
    bool isPointInUnsafeHazard(float x, float y) const;

private:
    std::vector<HazardRuntime> hazards_;
    float poolTickCd_ = 0.0f;
    float toxicMistAcc_ = 0.0f; // 0..1 gradual poison buildup in toxic mist
};

} // namespace ns3exp
