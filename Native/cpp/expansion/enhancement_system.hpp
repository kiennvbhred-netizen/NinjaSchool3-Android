#pragma once

#include "equipment_system.hpp"
#include "inventory_system.hpp"
#include "item_database.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace ns3exp {

struct EnhanceStepConfig {
    float successRate = 1.0f;
    int32_t xuCost = 80;
    int32_t stoneCost = 1;
};

struct EnhanceResult {
    bool attempted = false;
    bool succeeded = false;
    int32_t newLevel = 0;
    int32_t xuSpent = 0;
    int32_t stonesSpent = 0;
    std::string reason;
};

struct SalvageResult {
    bool succeeded = false;
    int32_t stonesGained = 0;
    int32_t xuGained = 0;
    std::string reason;
};

class EnhancementSystem {
public:
    static constexpr int32_t MAX_ENHANCE_LEVEL = 10;

    EnhancementSystem();

    void initDefaults();
    bool loadEnhancementJson(const std::string& jsonText);

    const EnhanceStepConfig& stepConfig(int32_t currentLevel) const;
    void previewSalvage(const ItemDef& def, const InventoryItem& item,
                        int32_t& outStones, int32_t& outXu) const;

    // Enhances either an equipped slot (isEquipped=true, targetId=slot) or bag item (isEquipped=false, targetId=uid).
    // On failure: deducts Xu + Huyet Thach ONLY; NEVER destroys or downgrades item!
    EnhanceResult enhanceItem(const ItemDatabase& db, InventorySystem& inv, EquipmentSystem& equip,
                              bool isEquipped, int32_t targetId,
                              int32_t& inOutMoney,
                              const std::function<float()>& rand01) const;

    // Salvages an unequipped, unlocked, non-quest equipment item in inventory.
    // Returns strictly less Huyet Thach than invested (no infinite profit loop).
    SalvageResult salvageItem(const ItemDatabase& db, InventorySystem& inv,
                              int32_t uid, int32_t& inOutMoney) const;

private:
    std::array<EnhanceStepConfig, MAX_ENHANCE_LEVEL> steps_;
    std::array<int32_t, 5> salvageStones_;
    std::array<int32_t, 5> salvageXu_;
};

} // namespace ns3exp
