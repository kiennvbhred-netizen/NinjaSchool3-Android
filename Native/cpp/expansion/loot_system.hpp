#pragma once

#include "expansion_types.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ns3exp {

struct LootEntry {
    std::string itemId;
    float chance = 1.0f;
    int32_t minQty = 1;
    int32_t maxQty = 1;
};

struct DroppedItem {
    std::string itemId;
    int32_t qty = 1;
};

class LootSystem {
public:
    LootSystem();

    void initDefaults();
    bool loadLootTablesJson(const std::string& jsonText);

    std::vector<DroppedItem> getChest8001Rewards() const;
    std::vector<DroppedItem> getBossFirstKillRewards() const;

    // Summoned wolves ALWAYS return empty (anti-farm guard)
    std::vector<DroppedItem> rollMonsterLoot(int32_t entityType, bool isSummoned,
                                             bool isBossFirstKill,
                                             const std::function<float()>& rand01) const;

private:
    std::vector<DroppedItem> chest8001_;
    std::vector<LootEntry> wolf_;
    std::vector<LootEntry> wisp_;
    std::vector<LootEntry> shadowNinja_;
    std::vector<LootEntry> demonSpider_;
    std::vector<DroppedItem> bossFirstKill_;
    std::vector<LootEntry> bossBonus_;
};

} // namespace ns3exp
