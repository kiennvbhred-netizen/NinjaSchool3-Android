#pragma once

#include "map_definition.hpp"
#include <vector>

namespace ns3exp {

class SpawnManager {
public:
    static void spawnForMap(const MapDefinition& map, const CombatStats& heroStats,
                            int32_t heroMaxHp, const CombatBalance& bal,
                            std::vector<Entity>& outEntities);
};

} // namespace ns3exp
