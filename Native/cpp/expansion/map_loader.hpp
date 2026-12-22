#pragma once

#include "map_definition.hpp"
#include <string>
#include <vector>

namespace ns3exp {

class MapLoader {
public:
    static bool parseWorldManifest(const std::string& jsonText, std::vector<WorldRegistryEntry>& outEntries);
    static bool parseMapJson(const std::string& jsonText, MapDefinition& outMap);
    static bool parseShopJson(const std::string& jsonText, std::vector<ShopOffer>& outOffers);

    // Built-in canonical definitions for offline tests & fallback safety
    static std::vector<WorldRegistryEntry> defaultWorldRegistry();
    static MapDefinition buildDefaultMap101();
    static MapDefinition buildDefaultMap102();
    static MapDefinition buildDefaultMap103();
    static std::vector<ShopOffer> defaultAkaneShop();
};

} // namespace ns3exp
