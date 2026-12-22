#pragma once

#include "unified_economy_types.hpp"
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace ns3economy {

struct EnhanceStepRule {
    float successRate = 1.0f;
    int64_t xuCost = 0;
    int32_t stoneCost = 0;
};

class UnifiedEconomyCatalog {
public:
    static const UnifiedEconomyCatalog& instance();

    const ItemCatalogEntry* find(const std::string& canonicalId) const;
    const ItemCatalogEntry* findBySourceId(const std::string& sourceId) const;
    const std::vector<ItemCatalogEntry>& allEntries() const { return entries_; }

    bool isProtectedQuestOrUnique(const std::string& canonicalId) const;
    bool isBloodStone(const std::string& canonicalId) const { return canonicalId == "mat_blood_stone"; }
    bool isSword40d(const std::string& canonicalId) const;
    int32_t sword40dIndex(const std::string& canonicalId) const;
    bool isNonSwordOriginalWeapon(const std::string& canonicalId) const;

    // Cross-world arbitrage guard: returns false if selling this item in sellWorld
    // could yield >= its minimum purchase price in any world.
    bool validateNoCrossWorldArbitrage(const std::string& canonicalId,
                                       int64_t candidateSellPriceXu) const;

    const EnhanceStepRule& enhanceStep(int32_t currentLevel) const;
    void computeSalvageYield(int32_t rarity, int32_t investedStones,
                             int32_t& outStones, int64_t& outXu) const;

    ComputedEquipmentStats computeEquipmentStats(
        const std::array<EquipmentSlotState, kEquipmentSlotCount>& equipped) const;

private:
    UnifiedEconomyCatalog();
    void registerEntry(const ItemCatalogEntry& e);

    std::vector<ItemCatalogEntry> entries_;
    std::unordered_map<std::string, size_t> byCanonical_;
    std::unordered_map<std::string, size_t> bySource_;
    std::array<EnhanceStepRule, kMaxEnhanceLevel> enhanceSteps_;
    std::array<int32_t, 5> salvageStones_;
    std::array<int64_t, 5> salvageXu_;
};

} // namespace ns3economy
