#include "portal_system.hpp"
#include <cmath>

namespace ns3exp {

void PortalSystem::resetCooldown(float sec) {
    cooldown_ = sec > 0.0f ? sec : 0.0f;
}

void PortalSystem::tick(float dt) {
    if (cooldown_ > 0.0f) {
        cooldown_ -= dt;
        if (cooldown_ < 0.0f) cooldown_ = 0.0f;
    }
}

int32_t PortalSystem::findNearestPortal(const MapDefinition& map, float px, float py, float maxDx, float maxDy) const {
    int32_t bestIdx = -1;
    float bestDist = 1e9f;
    for (size_t i = 0; i < map.portals.size(); ++i) {
        const auto& pt = map.portals[i];
        float dx = std::fabs(px - pt.x);
        float dy = std::fabs(py - pt.y);
#if defined(NS3_UNIFIED_FG_QA) && NS3_UNIFIED_FG_QA == 1
        // Prompt and interaction use the same foot bounds as FgPortalEngine.
        if (map.mapId == 101 && pt.id == "p101_to_base" &&
            (dx > 32.f || py < pt.y - 24.f || py > pt.y + 8.f)) continue;
#endif
        if (dx <= maxDx && dy <= maxDy) {
            float d = dx + dy * 3.0f;
            if (d < bestDist) {
                bestDist = d;
                bestIdx = static_cast<int32_t>(i);
            }
        }
    }
    return bestIdx;
}

bool PortalSystem::resolveArrival(const MapDefinition& destMap, const std::string& targetPortalId,
                                  float& outX, float& outY) const {
    if (!targetPortalId.empty()) {
        for (const auto& pt : destMap.portals) {
            if (pt.id == targetPortalId) {
                outX = pt.spawnX;
                outY = pt.spawnY;
                // Safety clamp inside map bounds, never overlapping portal trigger center if spawnX == x
                if (std::fabs(outX - pt.x) < 32.0f) {
                    outX = (pt.x < destMap.width * 0.5f) ? (pt.x + 76.0f) : (pt.x - 76.0f);
                }
                if (outX < 40.0f) outX = 40.0f;
                if (outX > destMap.width - 40.0f) outX = destMap.width - 40.0f;
                return true;
            }
        }
    }
    outX = destMap.spawnX;
    outY = destMap.spawnY;
    return true;
}

} // namespace ns3exp
