#pragma once

#include "expansion_types.hpp"
#include <cstdint>
#include <functional>
#include <vector>

namespace ns3exp {

struct SolidRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 64.0f;
    float h = 32.0f;
    int32_t kind = 0; // 0=solid floor, 1=wall, 2=ceiling
    bool active = true; // allows destructible fake walls / shortcut gates to open!
    std::string revealedByMech; // optional: becomes active once mechanism ID is solved
};

struct DynPlatformRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 100.0f;
    float h = 16.0f;
    float dx = 0.0f; // delta moved this tick
    float dy = 0.0f;
    bool solid = true;
    int32_t index = -1;
};

struct MoveResult {
    bool landed = false;
    bool hitCeiling = false;
    bool hitWall = false;
    int32_t standingDynPlatIdx = -1;
};

class TerrainCollision {
public:
    TerrainCollision() = default;

    void clear();
    void setWorldBounds(float w, float h, bool multiLayer);
    void setSolids(const std::vector<SolidRect>& solids);
    void setPlatforms(const std::vector<Platform>& platforms);
    void setSolidActive(size_t idx, bool active);
    void addDynamicSolid(const SolidRect& s);

    const std::vector<SolidRect>& solids() const { return solids_; }
    const std::vector<Platform>& platforms() const { return platforms_; }
    bool isMultiLayer() const { return multiLayer_; }

    // Move an actor (feet at x, y; hitbox [x - halfW, x + halfW] x [y - height, y]) with swept anti-tunneling.
    MoveResult moveActor(float& x, float& y, float& vx, float& vy,
                         float halfW, float height, float dt,
                         bool dropThru, bool isDashing,
                         const std::vector<DynPlatformRect>& dynPlats) const;

    // Check if a point (e.g., projectile) hits solid rock/wall/ceiling.
    bool hitsSolidPoint(float x, float y) const;

    // Check unobstructed line of sight across solid floors/walls (so mobs don't aggro/attack through floors).
    bool hasLineOfSight(float x0, float y0, float x1, float y1) const;

    // Find nearest solid/platform surface at or below (x, y) for safe spawn/save grounding.
    float findFloorBelow(float x, float y, float maxDist = 260.0f) const;

    // 3.5B6B-Fix1: Multi-floor safe position validation (checks full hitbox clearance & static support)
    bool hasClearance(float x, float y, float halfW = 10.0f, float height = 34.0f) const;
    bool findStaticSupportAt(float x, float y, float halfW, float height,
                             float maxUpSnap, float maxDownDist, float& outFloorY) const;
    bool findNearestSafePosSameFloor(float targetX, float targetY, float halfW, float height,
                                     float maxHoriz, float maxFloorBandY,
                                     const std::function<bool(float, float)>& isHazardFn,
                                     float& outX, float& outY) const;

private:
    bool overlapsAnySolid(float left, float top, float right, float bottom) const;

    float worldW_ = 4200.0f;
    float worldH_ = 240.0f;
    bool multiLayer_ = false;
    std::vector<SolidRect> solids_;
    std::vector<Platform> platforms_;
};

} // namespace ns3exp
