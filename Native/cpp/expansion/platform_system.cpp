#include "platform_system.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void PlatformSystem::clear() {
    plats_.clear();
}

void PlatformSystem::load(const std::vector<MovingPlatformDef>& defs) {
    plats_.clear();
    plats_.reserve(defs.size());
    for (const auto& d : defs) {
        MovingPlatformRuntime rt;
        rt.def = d;
        rt.x = d.baseX;
        rt.y = d.baseY;
        rt.collapseState = CSTATE_SOLID;
        rt.stateTimer = 0.0f;
        plats_.push_back(rt);
    }
}

void PlatformSystem::update(float dt) {
    for (auto& p : plats_) {
        float prevX = p.x;
        float prevY = p.y;

        if (p.def.kind == MPLAT_COLLAPSING) {
            if (p.collapseState == CSTATE_SHAKING) {
                p.stateTimer -= dt;
                if (p.stateTimer <= 0.0f) {
                    p.collapseState = CSTATE_COLLAPSED;
                    p.stateTimer = std::max(1.0f, p.def.respawnSec);
                }
            } else if (p.collapseState == CSTATE_COLLAPSED) {
                p.stateTimer -= dt;
                if (p.stateTimer <= 0.0f) {
                    p.collapseState = CSTATE_SOLID;
                    p.stateTimer = 0.0f;
                }
            }
            p.lastDx = 0.0f;
            p.lastDy = 0.0f;
        } else if (p.def.kind == MPLAT_ELEVATOR) {
            float dist = std::sqrt(p.def.rangeX * p.def.rangeX + p.def.rangeY * p.def.rangeY);
            if (p.elevatorUnlocked && dist > 1.0f && p.def.speed > 1.0f) {
                if (p.pauseTimer > 0.0f) {
                    p.pauseTimer = std::max(0.0f, p.pauseTimer - dt);
                } else {
                    float goalT = (p.elevatorTargetEnd == 1) ? 1.0f : 0.0f;
                    float stepT = (p.def.speed / dist) * dt;
                    if (p.travelT < goalT) p.travelT = std::min(goalT, p.travelT + stepT);
                    else if (p.travelT > goalT) p.travelT = std::max(goalT, p.travelT - stepT);
                    p.x = p.def.baseX + p.def.rangeX * p.travelT;
                    p.y = p.def.baseY + p.def.rangeY * p.travelT;
                }
            }
            p.lastDx = p.x - prevX;
            p.lastDy = p.y - prevY;
        } else {
            float dist = std::sqrt(p.def.rangeX * p.def.rangeX + p.def.rangeY * p.def.rangeY);
            if (dist > 1.0f && p.def.speed > 1.0f) {
                if (p.def.pauseSec > 0.05f) {
                    if (p.pauseTimer > 0.0f) {
                        p.pauseTimer = std::max(0.0f, p.pauseTimer - dt);
                    } else {
                        float stepT = (p.def.speed / dist) * dt * static_cast<float>(p.travelDir);
                        p.travelT += stepT;
                        if (p.travelT >= 1.0f) {
                            p.travelT = 1.0f;
                            p.travelDir = -1;
                            p.pauseTimer = p.def.pauseSec;
                        } else if (p.travelT <= 0.0f) {
                            p.travelT = 0.0f;
                            p.travelDir = 1;
                            p.pauseTimer = p.def.pauseSec;
                        }
                    }
                    p.x = p.def.baseX + p.def.rangeX * p.travelT;
                    p.y = p.def.baseY + p.def.rangeY * p.travelT;
                } else {
                    float omega = (p.def.speed / dist) * 3.14159265f;
                    p.phase += dt * omega;
                    float t = 0.5f - 0.5f * std::cos(p.phase); // smooth 0..1..0 oscillation
                    p.x = p.def.baseX + p.def.rangeX * t;
                    p.y = p.def.baseY + p.def.rangeY * t;
                }
            }
            p.lastDx = p.x - prevX;
            p.lastDy = p.y - prevY;
        }
    }
}

void PlatformSystem::notifyPlayerStoodOn(int32_t idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= plats_.size()) return;
    auto& p = plats_[idx];
    if (p.def.kind == MPLAT_COLLAPSING && p.collapseState == CSTATE_SOLID) {
        p.collapseState = CSTATE_SHAKING;
        p.stateTimer = std::max(0.25f, p.def.warnSec);
    }
}

void PlatformSystem::triggerShatterCollapsing() {
    for (auto& p : plats_) {
        if (p.def.kind == MPLAT_COLLAPSING && p.collapseState == CSTATE_SOLID) {
            p.collapseState = CSTATE_SHAKING;
            p.stateTimer = std::max(0.35f, p.def.warnSec);
        }
    }
}

void PlatformSystem::fillCollisionRects(std::vector<DynPlatformRect>& out) const {
    out.clear();
    out.reserve(plats_.size());
    for (size_t i = 0; i < plats_.size(); ++i) {
        const auto& p = plats_[i];
        DynPlatformRect r;
        r.x = p.x;
        r.y = p.y;
        r.w = p.def.w;
        r.h = p.def.h;
        r.dx = p.lastDx;
        r.dy = p.lastDy;
        r.solid = (p.collapseState != CSTATE_COLLAPSED);
        r.index = static_cast<int32_t>(i);
        out.push_back(r);
    }
}

void PlatformSystem::syncSolvedMechanisms(const std::set<std::string>& solvedMechs) {
    for (auto& p : plats_) {
        if (p.def.kind == MPLAT_ELEVATOR) {
            if (p.def.requiresMech.empty() || solvedMechs.count(p.def.requiresMech) > 0 || solvedMechs.count(p.def.id) > 0) {
                p.elevatorUnlocked = true;
            }
        }
    }
}

bool PlatformSystem::callOrToggleElevator(const std::string& elevId, int32_t preferEnd) {
    for (auto& p : plats_) {
        if (p.def.kind == MPLAT_ELEVATOR && (elevId.empty() || p.def.id == elevId)) {
            p.elevatorUnlocked = true;
            if (preferEnd == 0 || preferEnd == 1) {
                if ((preferEnd == 0 && p.travelT <= 0.05f) || (preferEnd == 1 && p.travelT >= 0.95f)) {
                    p.elevatorTargetEnd = 1 - preferEnd;
                    // Boarding grace window so the player pulling the nearby lever can step onto the lift
                    p.pauseTimer = std::max(0.85f, p.def.pauseSec);
                } else {
                    p.elevatorTargetEnd = preferEnd;
                    p.pauseTimer = 0.0f;
                }
            } else {
                p.elevatorTargetEnd = (p.travelT >= 0.5f) ? 0 : 1;
            }
            return true;
        }
    }
    return false;
}

bool PlatformSystem::isStandingOnMoving(int32_t idx) const {
    if (idx < 0 || static_cast<size_t>(idx) >= plats_.size()) return false;
    return plats_[idx].def.kind != MPLAT_COLLAPSING;
}

} // namespace ns3exp
