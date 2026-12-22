#include "world_manager.hpp"

namespace ns3exp {

WorldManager::WorldManager() {
    initDefaults();
}

void WorldManager::initDefaults() {
    registry_ = MapLoader::defaultWorldRegistry();
    loadedMaps_.clear();
    loadedMaps_[101] = MapLoader::buildDefaultMap101();
    loadedMaps_[102] = MapLoader::buildDefaultMap102();
    loadedMaps_[103] = MapLoader::buildDefaultMap103();
    shopOffers_ = MapLoader::defaultAkaneShop();
    progress_.reset();
    portals_.resetCooldown(0.0f);
    transition_.reset();
    currentMapId_ = 101;
    currentMap_ = loadedMaps_[101];
    worldMode_ = false;
}

bool WorldManager::loadWorldManifestJson(const std::string& jsonText) {
    std::vector<WorldRegistryEntry> parsed;
    if (!MapLoader::parseWorldManifest(jsonText, parsed)) return false;
    registry_ = parsed;
    return true;
}

bool WorldManager::registerMapJson(const std::string& jsonText) {
    MapDefinition m;
    if (!MapLoader::parseMapJson(jsonText, m)) return false;
    // Reject locked maps (104..112) from silently activating unless registry marks active
    const WorldRegistryEntry* reg = getRegistryEntry(m.mapId);
    if (reg && !reg->active) return false;
    loadedMaps_[m.mapId] = m;
    if (worldMode_ && currentMapId_ == m.mapId) {
        currentMap_ = m;
    }
    return true;
}

bool WorldManager::loadShopJson(const std::string& jsonText) {
    std::vector<ShopOffer> offers;
    if (!MapLoader::parseShopJson(jsonText, offers)) return false;
    shopOffers_ = offers;
    return true;
}

bool WorldManager::hasActiveMap(int32_t mapId) const {
    const WorldRegistryEntry* reg = getRegistryEntry(mapId);
    if (reg && !reg->active) return false;
    return loadedMaps_.find(mapId) != loadedMaps_.end();
}

const MapDefinition* WorldManager::getMap(int32_t mapId) const {
    auto it = loadedMaps_.find(mapId);
    return (it != loadedMaps_.end()) ? &it->second : nullptr;
}

const WorldRegistryEntry* WorldManager::getRegistryEntry(int32_t mapId) const {
    for (const auto& e : registry_) {
        if (e.mapId == mapId) return &e;
    }
    return nullptr;
}

bool WorldManager::setCurrentMap(int32_t mapId) {
    if (!hasActiveMap(mapId)) return false;
    currentMapId_ = mapId;
    currentMap_ = loadedMaps_[mapId];
    worldMode_ = true;
    progress_.markMapExplored(mapId);
    return true;
}

std::string WorldManager::exportWorldMapStateJson() const {
    std::string out = "{\"currentMapId\":" + std::to_string(currentMapId_)
                    + ",\"worldMode\":" + std::string(worldMode_ ? "true" : "false")
                    + ",\"respawnMapId\":" + std::to_string(progress_.respawnMapId())
                    + ",\"fadeAlpha\":" + std::to_string(static_cast<int32_t>(transition_.fadeAlpha() * 100.0f))
                    + ",\"bannerMs\":" + std::to_string(static_cast<int32_t>(transition_.bannerTimer() * 1000.0f))
                    + ",\"bannerTitle\":\"" + transition_.bannerTitle() + "\""
                    + ",\"bannerSubtitle\":\"" + transition_.bannerSubtitle() + "\""
                    + ",\"maps\":[";
    for (size_t i = 0; i < registry_.size(); ++i) {
        const auto& e = registry_[i];
        if (i > 0) out += ",";
        bool explored = progress_.isMapExplored(e.mapId);
        bool effActive = e.active;
        if (e.mapId == 111) effActive = e.active && progress_.hasAllThreeSeals();
        else if (e.mapId == 112) effActive = e.active && progress_.hasAllThreeSeals() && progress_.isBlizzardSwordsmanDefeated();
        out += "{\"id\":" + std::to_string(e.mapId)
             + ",\"code\":\"" + e.code + "\""
             + ",\"name\":\"" + e.name + "\""
             + ",\"active\":" + std::string(effActive ? "true" : "false")
             + ",\"explored\":" + std::string(explored ? "true" : "false")
             + ",\"safe\":" + std::string(e.safeZone ? "true" : "false")
             + ",\"hasShrine\":" + std::string(e.hasShrine ? "true" : "false")
             + ",\"mapX\":" + std::to_string(static_cast<int32_t>(e.mapX * 1000.0f))
             + ",\"mapY\":" + std::to_string(static_cast<int32_t>(e.mapY * 1000.0f))
             + ",\"links\":[";
        for (size_t j = 0; j < e.links.size(); ++j) {
            if (j > 0) out += ",";
            out += std::to_string(e.links[j]);
        }
        out += "],\"npcs\":[";
        for (size_t j = 0; j < e.npcs.size(); ++j) {
            if (j > 0) out += ",";
            out += "\"" + e.npcs[j] + "\"";
        }
        out += "]}";
    }
    out += "]}";
    return out;
}

} // namespace ns3exp
