#pragma once

#include "inventory_system.hpp"
#include "item_database.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace ns3exp {

class EquipmentSystem {
public:
    EquipmentSystem();

    void clear();

    // Swaps seamlessly even when inventory is full (40/40) if target slot is occupied
    bool equipFromInventory(const ItemDatabase& db, InventorySystem& inv, int32_t uid);

    // Fails safely if inventory has no free slot (never deletes item)
    bool unequipToInventory(const ItemDatabase& db, InventorySystem& inv, int32_t slot);

    void setSlotDirect(int32_t slot, const InventoryItem& item);

    bool isOccupied(int32_t slot) const;
    const InventoryItem* getSlot(int32_t slot) const;
    InventoryItem* getSlotMutable(int32_t slot);

    bool toggleSlotLock(int32_t slot);

    int32_t countEquippedSetPieces(const ItemDatabase& db, const std::string& setId) const;
    bool hasBloodMoonSetBonus(const ItemDatabase& db) const;

    // Visual IDs for EquipmentRenderer.java
    // Weapon: 0 = katana (default), 1 = shadow, 2 = blood_moon
    int32_t weaponVisualCode(const ItemDatabase& db) const;
    // Cloak: 0 = none, 1 = black, 2 = red_wind, 3 = blood_moon
    int32_t cloakVisualCode(const ItemDatabase& db) const;
    int32_t weaponEnhanceLevel() const;
    bool hasLegendaryAura(const ItemDatabase& db) const;

private:
    std::array<InventoryItem, SLOT_COUNT> slots_;
    std::array<bool, SLOT_COUNT> occupied_;
};

} // namespace ns3exp
