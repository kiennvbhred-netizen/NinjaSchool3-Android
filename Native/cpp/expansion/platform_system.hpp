#pragma once

#include "terrain_collision.hpp"
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace ns3exp {

enum MovingPlatformKind : int32_t {
    MPLAT_STONE      = 0,
    MPLAT_SILK       = 1,
    MPLAT_COLLAPSING = 2,
    MPLAT_ELEVATOR   = 3
};

enum CollapseState : int32_t {
    CSTATE_SOLID     = 0,
    CSTATE_SHAKING   = 1,
    CSTATE_COLLAPSED = 2
};

struct MovingPlatformDef {
    std::string id;
    float baseX = 0.0f;
    float baseY = 0.0f;
    float w = 120.0f;
    float h = 18.0f;
    float rangeX = 0.0f;
    float rangeY = 0.0f;
    float speed = 55.0f;
    int32_t kind = MPLAT_STONE;
    float warnSec = 0.55f;
    float respawnSec = 3.2f;
    float pauseSec = 0.0f;
    std::string requiresMech;
};

struct MovingPlatformRuntime {
    MovingPlatformDef def;
    float x = 0.0f;
    float y = 0.0f;
    float lastDx = 0.0f;
    float lastDy = 0.0f;
    float phase = 0.0f;
    int32_t collapseState = CSTATE_SOLID;
    float stateTimer = 0.0f;
    bool elevatorUnlocked = false;
    int32_t elevatorTargetEnd = 0; // 0 = base, 1 = base + range
    float travelT = 0.0f;
    int32_t travelDir = 1;
    float pauseTimer = 0.0f;
};

class PlatformSystem {
public:
    PlatformSystem() = default;

    void clear();
    void load(const std::vector<MovingPlatformDef>& defs);
    void update(float dt);

    // Called when Hero stands on dynamic platform index `idx`
    void notifyPlayerStoodOn(int32_t idx);

    // Boss Phase 2 can shatter collapsing silk platforms in the arena (they auto-recover!)
    void triggerShatterCollapsing();
    // 3.5B6D1: Counterweight elevator unlock & bidirectional call
    void syncSolvedMechanisms(const std::set<std::string>& solvedMechs);
    bool callOrToggleElevator(const std::string& elevId, int32_t preferEnd);

    void fillCollisionRects(std::vector<DynPlatformRect>& out) const;
    const std::vector<MovingPlatformRuntime>& platforms() const { return plats_; }
    bool isStandingOnMoving(int32_t idx) const;

private:
    std::vector<MovingPlatformRuntime> plats_;
};

} // namespace ns3exp
