#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ns3exp {

enum ItemCategory : int32_t {
    CAT_EQUIPMENT  = 0,
    CAT_CONSUMABLE = 1,
    CAT_MATERIAL   = 2,
    CAT_SCROLL     = 3,
    CAT_QUEST      = 4
};

enum EquipSlot : int32_t {
    SLOT_WEAPON   = 0,
    SLOT_ARMOR    = 1,
    SLOT_CLOAK    = 2,
    SLOT_HELMET   = 3,
    SLOT_BOOTS    = 4,
    SLOT_RING     = 5,
    SLOT_TALISMAN = 6,
    SLOT_RELIC    = 7,
    SLOT_COUNT    = 8
};

enum ItemRarity : int32_t {
    RARITY_COMMON    = 0,
    RARITY_UNCOMMON  = 1,
    RARITY_RARE      = 2,
    RARITY_EPIC      = 3,
    RARITY_LEGENDARY = 4
};

struct ItemDef {
    std::string id;
    std::string name;
    int32_t category = CAT_MATERIAL;
    int32_t slot = -1; // EquipSlot if CAT_EQUIPMENT, else -1
    int32_t rarity = RARITY_COMMON;
    std::string icon;
    std::string visualId;
    std::string setId;
    std::string passive;
    std::string passiveId;
    std::string desc;
    bool stackable = false;
    int32_t maxStack = 1;
    int32_t sellValue = 0;
    bool defaultLocked = false;

    // Consumable restore values
    int32_t hpRestore = 0;
    int32_t mpRestore = 0;

    // Base equipment stats (+0)
    int32_t atk = 0;
    int32_t def = 0;
    int32_t hp = 0;
    int32_t mp = 0;
    float critRate = 0.0f;
    float critDmg = 0.0f;
    float aspd = 0.0f;
    float mspd = 0.0f;
    float dodge = 0.0f;
    float lifesteal = 0.0f;
};

struct EquipmentSetDef {
    std::string id;
    std::string name;
    std::vector<std::string> pieces;
    int32_t requiredCount = 2;
    float skillDamageBonusPct = 0.08f;
    bool redAura = true;
    std::string desc;
};

class ItemDatabase {
public:
    ItemDatabase();

    void initDefaults();
    bool loadItemsJson(const std::string& jsonText);
    bool loadEquipmentJson(const std::string& jsonText);
    bool loadSetsJson(const std::string& jsonText);

    const ItemDef* find(const std::string& itemId) const;
    const EquipmentSetDef* findSet(const std::string& setId) const;
    const std::unordered_map<std::string, ItemDef>& allItems() const { return items_; }
    const std::vector<EquipmentSetDef>& allSets() const { return sets_; }

    static int32_t parseSlot(const std::string& s);
    static int32_t parseCategory(const std::string& s);
    static const char* slotName(int32_t slot);

private:
    std::unordered_map<std::string, ItemDef> items_;
    std::vector<EquipmentSetDef> sets_;
};

} // namespace ns3exp
