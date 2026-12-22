#include "equipment_system.hpp"

namespace ns3exp {

EquipmentSystem::EquipmentSystem() {
    clear();
}

void EquipmentSystem::clear() {
    for (int i = 0; i < SLOT_COUNT; ++i) {
        slots_[i] = InventoryItem();
        occupied_[i] = false;
    }
}

bool EquipmentSystem::equipFromInventory(const ItemDatabase& db, InventorySystem& inv, int32_t uid) {
    InventoryItem* found = inv.findByUid(uid);
    if (!found) return false;
    const ItemDef* def = db.find(found->itemId);
    if (!def || def->category != CAT_EQUIPMENT) return false;
    if (def->slot < 0 || def->slot >= SLOT_COUNT) return false;

    InventoryItem toEquip = *found;
    toEquip.isNew = false;

    // Remove new item from bag first so swapping works even at 40/40 slots!
    if (!inv.removeByUid(uid, 1)) return false;

    if (occupied_[def->slot]) {
        InventoryItem prev = slots_[def->slot];
        prev.isNew = false;
        inv.insertExistingItem(prev);
    }

    slots_[def->slot] = toEquip;
    occupied_[def->slot] = true;
    return true;
}

bool EquipmentSystem::unequipToInventory(const ItemDatabase& db, InventorySystem& inv, int32_t slot) {
    (void)db;
    if (slot < 0 || slot >= SLOT_COUNT || !occupied_[slot]) return false;
    if (inv.isFull()) return false; // Never lose item when bag is full!
    InventoryItem prev = slots_[slot];
    prev.isNew = false;
    if (!inv.insertExistingItem(prev)) return false;
    slots_[slot] = InventoryItem();
    occupied_[slot] = false;
    return true;
}

void EquipmentSystem::setSlotDirect(int32_t slot, const InventoryItem& item) {
    if (slot < 0 || slot >= SLOT_COUNT) return;
    slots_[slot] = item;
    occupied_[slot] = true;
}

bool EquipmentSystem::isOccupied(int32_t slot) const {
    if (slot < 0 || slot >= SLOT_COUNT) return false;
    return occupied_[slot];
}

const InventoryItem* EquipmentSystem::getSlot(int32_t slot) const {
    if (slot < 0 || slot >= SLOT_COUNT || !occupied_[slot]) return nullptr;
    return &slots_[slot];
}

InventoryItem* EquipmentSystem::getSlotMutable(int32_t slot) {
    if (slot < 0 || slot >= SLOT_COUNT || !occupied_[slot]) return nullptr;
    return &slots_[slot];
}

bool EquipmentSystem::toggleSlotLock(int32_t slot) {
    if (slot < 0 || slot >= SLOT_COUNT || !occupied_[slot]) return false;
    slots_[slot].locked = !slots_[slot].locked;
    return true;
}

int32_t EquipmentSystem::countEquippedSetPieces(const ItemDatabase& db, const std::string& setId) const {
    if (setId.empty()) return 0;
    int32_t count = 0;
    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (!occupied_[i]) continue;
        const ItemDef* def = db.find(slots_[i].itemId);
        if (def && def->setId == setId) count++;
    }
    return count;
}

bool EquipmentSystem::hasBloodMoonSetBonus(const ItemDatabase& db) const {
    return countEquippedSetPieces(db, "huyet_nguyet_dong_tam") >= 2;
}

int32_t EquipmentSystem::weaponVisualCode(const ItemDatabase& db) const {
    if (!occupied_[SLOT_WEAPON]) return 0;
    const ItemDef* def = db.find(slots_[SLOT_WEAPON].itemId);
    if (!def) return 0;
    if (def->visualId == "blood_moon") return 2;
    if (def->visualId == "shadow") return 1;
    return 0;
}

int32_t EquipmentSystem::cloakVisualCode(const ItemDatabase& db) const {
    if (!occupied_[SLOT_CLOAK]) return 0;
    const ItemDef* def = db.find(slots_[SLOT_CLOAK].itemId);
    if (!def) return 0;
    if (def->visualId == "blood_moon") return 3;
    if (def->visualId == "red_wind") return 2;
    if (def->visualId == "black") return 1;
    return 0;
}

int32_t EquipmentSystem::weaponEnhanceLevel() const {
    if (!occupied_[SLOT_WEAPON]) return 0;
    return slots_[SLOT_WEAPON].enhanceLevel;
}

bool EquipmentSystem::hasLegendaryAura(const ItemDatabase& db) const {
    if (hasBloodMoonSetBonus(db)) return true;
    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (!occupied_[i]) continue;
        const ItemDef* def = db.find(slots_[i].itemId);
        if (def && def->rarity >= RARITY_LEGENDARY) return true;
    }
    return false;
}

} // namespace ns3exp
