#include "terrain_collision.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void TerrainCollision::clear() {
    solids_.clear();
    platforms_.clear();
    multiLayer_ = false;
}

void TerrainCollision::setWorldBounds(float w, float h, bool multiLayer) {
    worldW_ = std::max(320.0f, w);
    worldH_ = std::max(240.0f, h);
    multiLayer_ = multiLayer;
}

void TerrainCollision::setSolids(const std::vector<SolidRect>& solids) {
    solids_ = solids;
}

void TerrainCollision::setPlatforms(const std::vector<Platform>& platforms) {
    platforms_ = platforms;
}

void TerrainCollision::setSolidActive(size_t idx, bool active) {
    if (idx < solids_.size()) solids_[idx].active = active;
}

void TerrainCollision::addDynamicSolid(const SolidRect& s) {
    solids_.push_back(s);
}

bool TerrainCollision::overlapsAnySolid(float left, float top, float right, float bottom) const {
    for (const auto& s : solids_) {
        if (!s.active) continue;
        if (right > s.x && left < s.x + s.w && bottom > s.y && top < s.y + s.h) {
            return true;
        }
    }
    return false;
}

MoveResult TerrainCollision::moveActor(float& x, float& y, float& vx, float& vy,
                                       float halfW, float height, float dt,
                                       bool dropThru, bool isDashing,
                                       const std::vector<DynPlatformRect>& dynPlats) const {
    MoveResult res;

    // 1. Horizontal movement with swept substeps (anti-tunneling during high-speed Dash!)
    float totalDx = vx * dt;
    int steps = std::max(1, static_cast<int>(std::ceil(std::fabs(totalDx) / (isDashing ? 6.0f : 12.0f))));
    float stepDx = totalDx / static_cast<float>(steps);

    for (int i = 0; i < steps; ++i) {
        float nextX = std::clamp(x + stepDx, halfW + 4.0f, worldW_ - halfW - 4.0f);
        float left = nextX - halfW;
        float right = nextX + halfW;
        float top = y - height + 2.0f;
        float bottom = y - 2.0f;
        bool blocked = false;
        for (const auto& s : solids_) {
            if (!s.active) continue;
            if (right > s.x && left < s.x + s.w && bottom > s.y && top < s.y + s.h) {
                if (stepDx > 0.0f) {
                    nextX = s.x - halfW - 0.1f;
                } else if (stepDx < 0.0f) {
                    nextX = s.x + s.w + halfW + 0.1f;
                }
                blocked = true;
                break;
            }
        }
        x = std::clamp(nextX, halfW + 4.0f, worldW_ - halfW - 4.0f);
        if (blocked) {
            vx = 0.0f;
            res.hitWall = true;
            break;
        }
    }

    // 2. Vertical movement with ceiling, solid floor, one-way platform, and moving/collapsing platform support
    float prevY = y;
    float totalDy = vy * dt;
    int vSteps = std::max(1, static_cast<int>(std::ceil(std::fabs(totalDy) / 10.0f)));
    float stepDy = totalDy / static_cast<float>(vSteps);

    for (int i = 0; i < vSteps; ++i) {
        float curPrevY = y;
        float nextY = y + stepDy;
        float left = x - halfW + 1.0f;
        float right = x + halfW - 1.0f;

        if (stepDy < 0.0f) {
            // Moving UP: check solid ceilings / undersides of solid floors!
            float nextTop = nextY - height;
            bool hitCeil = false;
            for (const auto& s : solids_) {
                if (!s.active) continue;
                if (right > s.x && left < s.x + s.w) {
                    if ((curPrevY - height) >= s.y + s.h - 4.0f && nextTop <= s.y + s.h) {
                        nextY = s.y + s.h + height + 0.1f;
                        vy = 0.0f;
                        hitCeil = true;
                        res.hitCeiling = true;
                        break;
                    }
                }
            }
            y = nextY;
            if (hitCeil) break;
        } else {
            // Moving DOWN or resting: check solid floors first, then one-way platforms, then dynamic platforms
            bool landed = false;
            float bestY = nextY;
            int32_t dynIdx = -1;

            // a) Solid floors
            for (const auto& s : solids_) {
                if (!s.active) continue;
                if (right > s.x && left < s.x + s.w) {
                    if (curPrevY <= s.y + 6.0f && nextY >= s.y) {
                        if (!landed || s.y < bestY) {
                            bestY = s.y;
                            landed = true;
                            dynIdx = -1;
                        }
                    }
                }
            }

            // b) One-way platforms (skip if dropThru)
            if (!dropThru) {
                for (const auto& p : platforms_) {
                    if (right > p.x && left < p.x + p.w) {
                        if (curPrevY <= p.y + 6.0f && nextY >= p.y) {
                            if (!landed || p.y < bestY) {
                                bestY = p.y;
                                landed = true;
                                dynIdx = -1;
                            }
                        }
                    }
                }

                // c) Dynamic moving & collapsing platforms
                for (const auto& dp : dynPlats) {
                    if (!dp.solid) continue;
                    if (right > dp.x && left < dp.x + dp.w) {
                        if (curPrevY <= dp.y + 8.0f && nextY >= dp.y - 2.0f) {
                            if (!landed || dp.y < bestY) {
                                bestY = dp.y;
                                landed = true;
                                dynIdx = dp.index;
                            }
                        }
                    }
                }
            }

            if (landed) {
                y = bestY;
                vy = 0.0f;
                res.landed = true;
                res.standingDynPlatIdx = dynIdx;
                break;
            }
            y = nextY;
        }
    }

    // Safety clamp to bottom of world
    if (y > worldH_ - 12.0f) {
        y = worldH_ - 12.0f;
        vy = 0.0f;
        res.landed = true;
    }
    (void)prevY;
    return res;
}

bool TerrainCollision::hitsSolidPoint(float x, float y) const {
    if (x < 0.0f || x > worldW_ || y < 0.0f || y > worldH_) return true;
    for (const auto& s : solids_) {
        if (!s.active) continue;
        if (x >= s.x && x <= s.x + s.w && y >= s.y && y <= s.y + s.h) {
            return true;
        }
    }
    return false;
}

bool TerrainCollision::hasLineOfSight(float x0, float y0, float x1, float y1) const {
    if (!multiLayer_ || solids_.empty()) return true;
    float dx = x1 - x0;
    float dy = y1 - y0;
    float dist = std::sqrt(dx * dx + dy * dy);
    int samples = std::max(2, static_cast<int>(std::ceil(dist / 16.0f)));
    for (int i = 1; i < samples; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(samples);
        float sx = x0 + dx * t;
        float sy = y0 + dy * t;
        for (const auto& s : solids_) {
            if (!s.active) continue;
            if (sx >= s.x && sx <= s.x + s.w && sy >= s.y && sy <= s.y + s.h) {
                return false;
            }
        }
    }
    return true;
}

float TerrainCollision::findFloorBelow(float x, float y, float maxDist) const {
    float bestY = y;
    bool found = false;
    for (const auto& s : solids_) {
        if (!s.active) continue;
        if (x >= s.x + 2.0f && x <= s.x + s.w - 2.0f && s.y >= y - 8.0f && s.y <= y + maxDist) {
            if (!found || s.y < bestY) {
                bestY = s.y;
                found = true;
            }
        }
    }
    for (const auto& p : platforms_) {
        if (x >= p.x + 2.0f && x <= p.x + p.w - 2.0f && p.y >= y - 8.0f && p.y <= y + maxDist) {
            if (!found || p.y < bestY) {
                bestY = p.y;
                found = true;
            }
        }
    }
    return found ? bestY : y;
}

bool TerrainCollision::hasClearance(float x, float y, float halfW, float height) const {
    if (x < halfW + 4.0f || x > worldW_ - halfW - 4.0f) return false;
    if (y < height + 4.0f || y > worldH_ - 4.0f) return false;
    return !overlapsAnySolid(x - halfW + 1.0f, y - height + 2.0f, x + halfW - 1.0f, y - 2.0f);
}

bool TerrainCollision::findStaticSupportAt(float x, float y, float halfW, float height,
                                           float maxUpSnap, float maxDownDist, float& outFloorY) const {
    if (x < halfW + 4.0f || x > worldW_ - halfW - 4.0f) return false;
    bool found = false;
    float bestDist = 1e9f;
    float bestY = y;

    auto considerSurface = [&](float sx0, float sx1, float sy) {
        if (x < sx0 + 4.0f || x > sx1 - 4.0f) return;
        if (sy < y - maxUpSnap || sy > y + maxDownDist) return;
        if (!hasClearance(x, sy, halfW, height)) return;
        float d = std::fabs(sy - y);
        // Prefer surfaces at or just below y slightly over surfaces above y
        if (sy < y - 2.0f) d += 6.0f;
        if (!found || d < bestDist) {
            found = true;
            bestDist = d;
            bestY = sy;
        }
    };

    for (const auto& s : solids_) {
        if (!s.active || s.kind == 2) continue; // never stand on ceiling rect
        considerSurface(s.x, s.x + s.w, s.y);
    }
    for (const auto& p : platforms_) {
        considerSurface(p.x, p.x + p.w, p.y);
    }

    if (found) outFloorY = bestY;
    return found;
}

bool TerrainCollision::findNearestSafePosSameFloor(float targetX, float targetY, float halfW, float height,
                                                   float maxHoriz, float maxFloorBandY,
                                                   const std::function<bool(float, float)>& isHazardFn,
                                                   float& outX, float& outY) const {
    float clampedX = std::clamp(targetX, halfW + 6.0f, worldW_ - halfW - 6.0f);
    bool found = false;
    float bestScore = 1e9f;
    float bestX = clampedX;
    float bestY = targetY;

    auto testCandidate = [&](float cx) {
        if (cx < halfW + 6.0f || cx > worldW_ - halfW - 6.0f) return;
        float sy = targetY;
        if (!findStaticSupportAt(cx, targetY, halfW, height, maxFloorBandY, maxFloorBandY, sy)) return;
        if (isHazardFn && isHazardFn(cx, sy)) return;
        // Weight vertical floor deviation heavily so we strongly stay on the same floor
        float score = std::fabs(sy - targetY) * 3.0f + std::fabs(cx - clampedX);
        if (!found || score < bestScore) {
            found = true;
            bestScore = score;
            bestX = cx;
            bestY = sy;
        }
    };

    testCandidate(clampedX);
    for (float off = 16.0f; off <= maxHoriz; off += 16.0f) {
        testCandidate(clampedX - off);
        testCandidate(clampedX + off);
        if (found && bestScore <= off * 0.5f) break;
    }

    if (found) {
        outX = bestX;
        outY = bestY;
    }
    return found;
}

} // namespace ns3exp
