#pragma once

#include "map_definition.hpp"
#include <string>

namespace ns3exp {

class PortalSystem {
public:
    void resetCooldown(float sec = 0.65f);
    void tick(float dt);
    bool isOnCooldown() const { return cooldown_ > 0.0f; }

    // Returns index of nearest portal within trigger radius, or -1
    int32_t findNearestPortal(const MapDefinition& map, float px, float py, float maxDx = 54.0f, float maxDy = 44.0f) const;

    // Resolves safe landing coordinates on destination map from targetPortalId
    bool resolveArrival(const MapDefinition& destMap, const std::string& targetPortalId,
                        float& outX, float& outY) const;

private:
    float cooldown_ = 0.0f;
};

} // namespace ns3exp
