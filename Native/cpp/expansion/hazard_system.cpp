#include "hazard_system.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void HazardSystem::clear() {
    hazards_.clear();
    poolTickCd_ = 0.0f;
    toxicMistAcc_ = 0.0f;
}

void HazardSystem::load(const std::vector<HazardDef>& defs) {
    hazards_.clear();
    hazards_.reserve(defs.size());
    poolTickCd_ = 0.0f;
    toxicMistAcc_ = 0.0f;
    for (const auto& d : defs) {
        HazardRuntime rt;
        rt.def = d;
        rt.curX = d.x;
        rt.curY = d.y;
        rt.hp = d.hp;
        rt.state = HSTATE_IDLE;
        rt.timer = (d.kind == HZ_POISON_SAC || d.kind == HZ_DART_TRAP) ? d.cycleSec * 0.5f : 0.0f;
        hazards_.push_back(rt);
    }
}

void HazardSystem::syncSolvedMechanisms(const std::set<std::string>& solvedMechs) {
    for (auto& h : hazards_) {
        if (!h.def.disabledByMech.empty() && solvedMechs.count(h.def.disabledByMech) > 0) {
            h.state = HSTATE_BROKEN;
        }
    }
}

bool HazardSystem::isPointInPoisonPool(float x, float y) const {
    for (const auto& h : hazards_) {
        if (h.state == HSTATE_BROKEN) continue;
        if (h.def.kind != HZ_POISON_POOL && h.def.kind != HZ_TOXIC_MIST && h.def.kind != HZ_DEEP_WATER) continue;
        if (x >= h.def.x && x <= h.def.x + h.def.w && y >= h.def.y && y <= h.def.y + h.def.h + 12.0f) {
            return true;
        }
    }
    return false;
}

bool HazardSystem::isPointInUnsafeHazard(float x, float y) const {
    return isPointInPoisonPool(x, y);
}

HazardTickOut HazardSystem::update(float dt, float px, float py, bool playerInvuln, bool pausedForUi,
                                   const TerrainCollision& terrain, int32_t activeSpiderlings, int32_t maxSpiderlings) {
    HazardTickOut out;
    if (pausedForUi) return out;

    if (poolTickCd_ > 0.0f) poolTickCd_ = std::max(0.0f, poolTickCd_ - dt);

    float heroLeft = px - 10.0f, heroRight = px + 10.0f;
    float heroTop = py - 32.0f, heroBot = py;

    for (auto& h : hazards_) {
        if (h.def.kind == HZ_POISON_POOL) {
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y + 4.0f && heroTop < h.def.y + h.def.h + 10.0f) {
                out.inPoisonPool = true;
                if (!playerInvuln && poolTickCd_ <= 0.0f) {
                    out.playerPoisonDmg += std::max(4, h.def.dmg);
                    poolTickCd_ = std::max(0.45f, h.def.tickSec);
                }
            }
        } else if (h.def.kind == HZ_STICKY_WEB) {
            if (h.state == HSTATE_BROKEN) continue;
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                out.playerSlowSec = std::max(out.playerSlowSec, 1.35f);
            }
        } else if (h.def.kind == HZ_STALACTITE) {
            if (h.state == HSTATE_IDLE) {
                if (std::fabs(px - (h.def.x + h.def.w * 0.5f)) < h.def.triggerDist &&
                    py > h.def.y && py < h.def.y + 240.0f) {
                    h.state = HSTATE_WARN;
                    h.timer = 0.45f; // falling dust telegraph!
                }
            } else if (h.state == HSTATE_WARN) {
                h.timer -= dt;
                if (h.timer <= 0.0f) {
                    h.state = HSTATE_ACTIVE;
                    h.vy = 40.0f;
                }
            } else if (h.state == HSTATE_ACTIVE) {
                h.vy += 680.0f * dt;
                h.curY += h.vy * dt;
                if (!playerInvuln &&
                    heroRight > h.curX && heroLeft < h.curX + h.def.w &&
                    heroBot > h.curY && heroTop < h.curY + h.def.h) {
                    out.playerImpactDmg += h.def.dmg;
                    h.state = HSTATE_BROKEN;
                    h.timer = 5.5f;
                } else if (terrain.hitsSolidPoint(h.curX + h.def.w * 0.5f, h.curY + h.def.h)) {
                    h.state = HSTATE_BROKEN;
                    h.timer = 5.5f;
                }
            } else if (h.state == HSTATE_BROKEN) {
                h.timer -= dt;
                if (h.timer <= 0.0f) {
                    h.curX = h.def.x;
                    h.curY = h.def.y;
                    h.vy = 0.0f;
                    h.state = HSTATE_IDLE;
                }
            }
        } else if (h.def.kind == HZ_POISON_SAC) {
            h.timer -= dt;
            if (h.state == HSTATE_IDLE && h.timer <= 0.0f) {
                h.state = HSTATE_WARN;
                h.timer = 0.85f; // bright glow warning before burst!
            } else if (h.state == HSTATE_WARN && h.timer <= 0.0f) {
                h.state = HSTATE_ACTIVE;
                h.timer = 1.6f; // lingering toxic cloud
            } else if (h.state == HSTATE_ACTIVE) {
                float dx = px - (h.def.x + h.def.w * 0.5f);
                float dy = (py - 16.0f) - (h.def.y + h.def.h * 0.5f);
                if (!playerInvuln && (dx * dx + dy * dy) <= (h.def.radius * h.def.radius) && poolTickCd_ <= 0.0f) {
                    out.playerPoisonDmg += h.def.dmg;
                    poolTickCd_ = 0.65f;
                }
                if (h.timer <= 0.0f) {
                    h.state = HSTATE_IDLE;
                    h.timer = std::max(2.0f, h.def.cycleSec);
                }
            }
        } else if (h.def.kind == HZ_SPIDER_EGG) {
            if (h.state == HSTATE_BROKEN) continue;
            float dist = std::hypot(px - (h.def.x + h.def.w * 0.5f), py - (h.def.y + h.def.h));
            if (h.state == HSTATE_IDLE && dist < 130.0f && !h.hatched) {
                h.state = HSTATE_WARN;
                h.timer = 0.90f; // wobbling/glowing before hatching
            } else if (h.state == HSTATE_WARN) {
                h.timer -= dt;
                if (h.timer <= 0.0f) {
                    h.hatched = true;
                    h.state = HSTATE_BROKEN;
                    if (activeSpiderlings + static_cast<int32_t>(out.hatchPositions.size()) < maxSpiderlings) {
                        out.hatchPositions.push_back({h.def.x + h.def.w * 0.5f, h.def.y + h.def.h});
                    }
                }
            }
        } else if (h.def.kind == HZ_TOXIC_MIST) {
            if (h.state == HSTATE_BROKEN) continue;
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                out.inToxicMist = true;
                if (!playerInvuln) {
                    toxicMistAcc_ = std::min(1.0f, toxicMistAcc_ + dt * 0.62f);
                    if (toxicMistAcc_ >= 1.0f && poolTickCd_ <= 0.0f) {
                        out.playerPoisonDmg += std::max(5, h.def.dmg);
                        poolTickCd_ = std::max(0.65f, h.def.tickSec);
                    }
                }
            }
        } else if (h.def.kind == HZ_WIND_VENT) {
            // Rhythmic mountain wind cycle when cycleSec >= 4.5f (Map 111 Cloud Bridge):
            // [0..2.2s] IDLE -> [2.2..3.2s] WARN (telegraph) -> [3.2..5.0s] ACTIVE (leftward gust)
            if (h.def.cycleSec >= 4.5f) {
                h.timer += dt;
                if (h.timer >= h.def.cycleSec) h.timer -= h.def.cycleSec;
                if (h.timer < h.def.cycleSec * 0.44f) h.state = HSTATE_IDLE;
                else if (h.timer < h.def.cycleSec * 0.64f) h.state = HSTATE_WARN;
                else h.state = HSTATE_ACTIVE;
                out.windState = h.state;
                if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                    heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                    if (h.state == HSTATE_ACTIVE) {
                        out.windPushX = -78.0f;
                    }
                }
            } else if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                out.inWindVent = true;
                toxicMistAcc_ = std::max(0.0f, toxicMistAcc_ - dt * 1.4f);
            }
        } else if (h.def.kind == HZ_DEEP_WATER) {
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y + 8.0f && heroTop < h.def.y + h.def.h) {
                out.inDeepWater = true;
            }
        } else if (h.def.kind == HZ_SHALLOW_WATER) {
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                out.inShallowWater = true;
            }
        } else if (h.def.kind == HZ_WATERFALL_CURTAIN) {
            if (heroRight > h.def.x && heroLeft < h.def.x + h.def.w &&
                heroBot > h.def.y && heroTop < h.def.y + h.def.h) {
                out.behindWaterfall = true;
            }
        } else if (h.def.kind == HZ_DART_TRAP) {
            if (h.state == HSTATE_BROKEN) continue;
            h.timer -= dt;
            if (h.state == HSTATE_IDLE && h.timer <= 0.0f) {
                h.state = HSTATE_WARN;
                h.timer = 0.65f; // clear glowing dart telegraph
            } else if (h.state == HSTATE_WARN && h.timer <= 0.0f) {
                h.state = HSTATE_ACTIVE;
                h.timer = 0.25f;
                float dirX = (h.def.triggerDist < 0.0f) ? -1.0f : 1.0f;
                out.firedDarts.push_back({h.def.x + h.def.w * 0.5f + dirX * 14.0f, h.def.y + h.def.h * 0.5f, dirX, std::max(8, h.def.dmg)});
            } else if (h.state == HSTATE_ACTIVE && h.timer <= 0.0f) {
                h.state = HSTATE_IDLE;
                h.timer = std::max(1.8f, h.def.cycleSec);
            }
        }
    }
    if (!out.inToxicMist || playerInvuln) {
        toxicMistAcc_ = std::max(0.0f, toxicMistAcc_ - dt * 0.85f);
    }
    out.toxicBuildupRatio = toxicMistAcc_;
    return out;
}

int32_t HazardSystem::applyMeleeSlash(float slashMinX, float slashMaxX, float slashMinY, float slashMaxY, int32_t dmg) {
    int32_t destroyed = 0;
    for (auto& h : hazards_) {
        if (h.state == HSTATE_BROKEN) continue;
        if (h.def.kind != HZ_STICKY_WEB && h.def.kind != HZ_SPIDER_EGG) continue;
        if (slashMaxX >= h.def.x && slashMinX <= h.def.x + h.def.w &&
            slashMaxY >= h.def.y && slashMinY <= h.def.y + h.def.h) {
            h.hp -= std::max(10, dmg);
            if (h.hp <= 0) {
                h.state = HSTATE_BROKEN;
                h.hatched = true;
                destroyed++;
            }
        }
    }
    return destroyed;
}

} // namespace ns3exp
