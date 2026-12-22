#pragma once

#include "map_definition.hpp"
#include "map_loader.hpp"
#include "portal_system.hpp"
#include "world_progress.hpp"
#include "map_transition.hpp"
#include <map>
#include <string>
#include <vector>

namespace ns3exp {

class WorldManager {
public:
    WorldManager();

    void initDefaults();
    bool loadWorldManifestJson(const std::string& jsonText);
    bool registerMapJson(const std::string& jsonText);
    bool loadShopJson(const std::string& jsonText);

    bool hasActiveMap(int32_t mapId) const;
    const MapDefinition* getMap(int32_t mapId) const;
    const WorldRegistryEntry* getRegistryEntry(int32_t mapId) const;
    const std::vector<WorldRegistryEntry>& registry() const { return registry_; }
    const std::vector<ShopOffer>& akaneShop() const { return shopOffers_; }

    bool setCurrentMap(int32_t mapId);
    int32_t currentMapId() const { return currentMapId_; }
    bool isWorldMode() const { return worldMode_; }
    void setWorldMode(bool v) { worldMode_ = v; }

    const MapDefinition& currentMap() const { return currentMap_; }
    WorldProgress& progress() { return progress_; }
    const WorldProgress& progress() const { return progress_; }
    PortalSystem& portals() { return portals_; }
    const PortalSystem& portals() const { return portals_; }
    MapTransition& transition() { return transition_; }
    const MapTransition& transition() const { return transition_; }

    std::string exportWorldMapStateJson() const;

private:
    bool worldMode_ = false;
    int32_t currentMapId_ = 100;
    MapDefinition currentMap_;
    std::vector<WorldRegistryEntry> registry_;
    std::map<int32_t, MapDefinition> loadedMaps_;
    std::vector<ShopOffer> shopOffers_;
    WorldProgress progress_;
    PortalSystem portals_;
    MapTransition transition_;
};

} // namespace ns3exp
