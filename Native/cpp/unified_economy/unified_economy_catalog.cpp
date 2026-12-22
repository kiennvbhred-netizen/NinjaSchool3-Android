#include "unified_economy_catalog.hpp"
#include <algorithm>
#include <cmath>

namespace ns3economy {

const UnifiedEconomyCatalog& UnifiedEconomyCatalog::instance() {
    static const UnifiedEconomyCatalog inst;
    return inst;
}

void UnifiedEconomyCatalog::registerEntry(const ItemCatalogEntry& e) {
    size_t idx = entries_.size();
    entries_.push_back(e);
    byCanonical_[e.canonicalId] = idx;
    if (!e.sourceId.empty()) {
        bySource_[e.sourceId] = idx;
    }
}

UnifiedEconomyCatalog::UnifiedEconomyCatalog() {
    // Exact enhancement.json steps (100/100/100/90/90/75/75/60/50/40%)
    enhanceSteps_[0] = {1.00f, 80, 1};
    enhanceSteps_[1] = {1.00f, 120, 1};
    enhanceSteps_[2] = {1.00f, 160, 2};
    enhanceSteps_[3] = {0.90f, 220, 2};
    enhanceSteps_[4] = {0.90f, 300, 3};
    enhanceSteps_[5] = {0.75f, 420, 4};
    enhanceSteps_[6] = {0.75f, 560, 5};
    enhanceSteps_[7] = {0.60f, 740, 6};
    enhanceSteps_[8] = {0.50f, 960, 8};
    enhanceSteps_[9] = {0.40f, 1250, 10};

    salvageStones_ = {1, 2, 3, 5, 8};
    salvageXu_ = {25, 45, 80, 140, 240};

    auto addPotion = [&](const std::string& id, const std::string& srcId, const std::string& name,
                         ItemClassification cls, WorldOrigin world, int64_t buy, int64_t sell,
                         PotionKind kind, int32_t restore, int32_t rmsSlot) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = srcId;
        e.nameVi = name;
        e.classification = cls;
        e.primaryWorld = world;
        e.stackable = true;
        e.maxStack = 99;
        e.buyPriceXu = buy;
        e.sellPriceXu = sell;
        e.sellable = (sell > 0);
        e.droppable = true;
        e.potionKind = kind;
        e.potionRestoreAmount = restore;
        e.rmsSlotIndex = rmsSlot;
        registerEntry(e);
    };

    // 6 Original NS3 potions (exact tiers, NEVER merged with HD potions)
    addPotion("ns3_pot_hp_small", "NS3_BAG_0_0", "Bình HP nhỏ (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 200, 0, PotionKind::HP, 80, 0);
    addPotion("ns3_pot_hp_medium", "NS3_BAG_0_1", "Bình HP vừa (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 600, 0, PotionKind::HP, 200, 1);
    addPotion("ns3_pot_hp_large", "NS3_BAG_0_2", "Bình HP to (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 1500, 0, PotionKind::HP, 500, 2);
    addPotion("ns3_pot_mp_small", "NS3_BAG_0_3", "Bình MP nhỏ (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 200, 0, PotionKind::MP, 50, 3);
    addPotion("ns3_pot_mp_medium", "NS3_BAG_0_4", "Bình MP vừa (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 600, 0, PotionKind::MP, 150, 4);
    addPotion("ns3_pot_mp_large", "NS3_BAG_0_5", "Bình MP to (Gốc)", ItemClassification::DIRECT_SHARED, WorldOrigin::ORIGINAL_NS3, 1200, 0, PotionKind::MP, 350, 5);

    // 4 HD potions (exact items.json + shop_akane.json)
    addPotion("pot_hp_small", "pot_hp_small", "Bình Máu Nhỏ (HD)", ItemClassification::DIRECT_SHARED, WorldOrigin::HUYET_NGUYET_HD, 40, 15, PotionKind::HP, 140, -1);
    addPotion("pot_hp_large", "pot_hp_large", "Bình Máu Lớn (HD)", ItemClassification::DIRECT_SHARED, WorldOrigin::HUYET_NGUYET_HD, 120, 45, PotionKind::HP, 360, -1);
    addPotion("pot_mp_small", "pot_mp_small", "Bình Linh Lực Nhỏ (HD)", ItemClassification::DIRECT_SHARED, WorldOrigin::HUYET_NGUYET_HD, 40, 15, PotionKind::MP, 90, -1);
    addPotion("pot_mp_large", "pot_mp_large", "Bình Linh Lực Lớn (HD)", ItemClassification::DIRECT_SHARED, WorldOrigin::HUYET_NGUYET_HD, 120, 45, PotionKind::MP, 240, -1);

    // 6 Original support/key + 2 pets (RMS slots 6..13)
    auto addOrigItem = [&](const std::string& id, const std::string& srcId, const std::string& name,
                           ItemClassification cls, int64_t buy, int32_t maxStack, int32_t rmsSlot, bool protectedQ) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = srcId;
        e.nameVi = name;
        e.classification = cls;
        e.primaryWorld = WorldOrigin::ORIGINAL_NS3;
        e.stackable = (maxStack > 1);
        e.maxStack = maxStack;
        e.buyPriceXu = buy;
        e.sellPriceXu = 0;
        e.sellable = false;
        e.droppable = !protectedQ;
        e.protectedQuestOrUnique = protectedQ;
        e.rmsSlotIndex = rmsSlot;
        registerEntry(e);
    };
    addOrigItem("ns3_sup_ashiko", "NS3_BAG_1_0", "Ashiko", ItemClassification::ORIGINAL_ONLY, 20000, 99, 6, false);
    addOrigItem("ns3_sup_bua_no", "NS3_BAG_1_1", "Bùa nổ", ItemClassification::ORIGINAL_ONLY, 400, 99, 7, false);
    addOrigItem("ns3_sup_bua_tang_hinh", "NS3_BAG_1_2", "Bùa tàng hình", ItemClassification::ORIGINAL_ONLY, 400, 99, 8, false);
    addOrigItem("ns3_sup_ngoc_the_than", "NS3_BAG_1_3", "Ngọc thế thân", ItemClassification::ORIGINAL_ONLY, 10000, 99, 9, false);
    addOrigItem("ns3_sup_vien_oxi", "NS3_BAG_1_4", "Viên oxi", ItemClassification::ORIGINAL_ONLY, 5000, 99, 10, false);
    addOrigItem("ns3_key_tamatamo_map", "NS3_BAG_1_5", "Bản đồ động Tamatamo", ItemClassification::QUEST_UNIQUE, 0, 1, 11, true);
    addOrigItem("ns3_pet_cu_thong_thai", "NS3_BAG_2_0", "Cú thông thái", ItemClassification::ORIGINAL_ONLY, 10000, 1, 12, false);
    addOrigItem("ns3_pet_chim_giup_viec", "NS3_BAG_2_1", "Chim giúp việc", ItemClassification::ORIGINAL_ONLY, 30000, 1, 13, false);

    // Non-sword original weapons (NEVER convert into 4.0D swords)
    auto addOrigNonSword = [&](const std::string& id, const std::string& srcId, const std::string& name, int64_t buy) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = srcId;
        e.nameVi = name;
        e.classification = ItemClassification::ORIGINAL_ONLY;
        e.primaryWorld = WorldOrigin::ORIGINAL_NS3;
        e.stackable = false;
        e.maxStack = 1;
        e.buyPriceXu = buy;
        e.sellPriceXu = 0;
        e.sellable = false;
        e.droppable = false;
        e.isNonSwordOrigWeapon = true;
        registerEntry(e);
    };
    addOrigNonSword("ns3_wpn_phi_tieu", "NS3_WPN_0", "Phi tiêu", 0);
    addOrigNonSword("ns3_wpn_fukiya", "NS3_WPN_5", "Fukiya", 12000);
    addOrigNonSword("ns3_wpn_hebi", "NS3_WPN_6", "Hebi", 12000);

    // 6 4.0D Swords
    auto addSword = [&](const std::string& id, const std::string& srcId, const std::string& name,
                        ItemClassification cls, int32_t swIdx, int64_t buy, int32_t atk) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = srcId;
        e.nameVi = name;
        e.classification = cls;
        e.primaryWorld = WorldOrigin::HUYET_NGUYET_HD;
        e.stackable = false;
        e.maxStack = 1;
        e.buyPriceXu = buy;
        e.sellPriceXu = 0;
        e.sellable = false;
        e.droppable = false;
        e.salvageable = false;
        e.protectedQuestOrUnique = true;
        e.isEquipment = true;
        e.equipSlot = 0;
        e.baseAtk = atk;
        e.sword40dIndex = swIdx;
        registerEntry(e);
    };
    addSword("weapon_katana", "NS3_WPN_1", "Kiếm Katana", ItemClassification::DIRECT_SHARED, 0, 0, 24);
    addSword("weapon_phong_kiem", "NS3_WPN_NONE", "Phong Kiếm", ItemClassification::HD_ONLY, 1, 25000, 30);
    addSword("weapon_han_bang_kiem", "NS3_WPN_3", "Hàn Băng Kiếm", ItemClassification::VERIFIED_CONVERSION, 2, 45000, 34);
    addSword("weapon_hoa_long_kiem", "NS3_WPN_4", "Hỏa Long Kiếm", ItemClassification::VERIFIED_CONVERSION, 3, 182000, 38);
    addSword("weapon_loi_thien_kiem", "NS3_WPN_2", "Lôi Thiên Kiếm", ItemClassification::VERIFIED_CONVERSION, 4, 12000, 40);
    addSword("weapon_huyet_nguyet_kiem", "weapon_huyet_nguyet_kiem", "Kiếm Huyết Nguyệt", ItemClassification::DIRECT_SHARED, 5, 0, 42);

    // HD Materials
    auto addMat = [&](const std::string& id, const std::string& name, int64_t buy, int64_t sell, int32_t maxStack, bool protectedQ) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = id;
        e.nameVi = name;
        e.classification = protectedQ ? ItemClassification::QUEST_UNIQUE : ItemClassification::HD_ONLY;
        e.primaryWorld = WorldOrigin::HUYET_NGUYET_HD;
        e.stackable = (maxStack > 1);
        e.maxStack = maxStack;
        e.buyPriceXu = buy;
        e.sellPriceXu = protectedQ ? 0 : sell;
        e.sellable = (!protectedQ && sell > 0);
        e.droppable = !protectedQ;
        e.protectedQuestOrUnique = protectedQ;
        registerEntry(e);
    };
    addMat("mat_blood_stone", "Huyết Thạch", 90, 18, 999, false);
    addMat("mat_wolf_fang", "Nanh Sói Huyết", 0, 12, 999, false);
    addMat("mat_wisp_essence", "Tinh Hoa Ma Trơi", 0, 20, 999, false);
    addMat("mat_spider_venom", "Nọc Nhện Độc", 0, 24, 999, false);
    addMat("mat_spider_queen_silk", "Tơ Nhện Chúa", 0, 55, 999, false);
    addMat("mat_mist_crystal", "Tinh Thể Sương Mù", 0, 32, 999, false);
    addMat("mat_spirit_crystal_shard", "Mảnh Linh Tinh", 0, 44, 999, false);
    addMat("mat_water_spirit_essence", "Tinh Hoa Thủy Linh", 0, 46, 999, false);
    addMat("mat_temple_seal_jade", "Ngọc Ấn Cổ Tự", 0, 65, 999, false);
    addMat("item_wolf_god_fang", "Nanh Sói Thần", 0, 0, 1, true);

    // Protected Quest & Unique & 4.0F Link Items
    auto addQuest = [&](const std::string& id, const std::string& srcId, const std::string& name) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = srcId;
        e.nameVi = name;
        e.classification = ItemClassification::QUEST_UNIQUE;
        e.primaryWorld = WorldOrigin::HUYET_NGUYET_HD;
        e.stackable = false;
        e.maxStack = 1;
        e.buyPriceXu = 0;
        e.sellPriceXu = 0;
        e.sellable = false;
        e.droppable = false;
        e.salvageable = false;
        e.protectedQuestOrUnique = true;
        registerEntry(e);
    };
    addQuest("ns3_quest_phoenix_feather", "NS3_QUEST_PHOENIX_FEATHER", "Lông Phượng Hoàng");
    addQuest("qst_bua_thanh_tay", "qst_bua_thanh_tay", "Bùa Thanh Tẩy");
    addQuest("qst_an_doc", "qst_an_doc", "Ấn Độc");
    addQuest("qst_an_linh", "qst_an_linh", "Ấn Linh");
    addQuest("qst_an_huyet", "qst_an_huyet", "Ấn Huyết");
    addQuest("qst_blood_seal_shard", "qst_blood_seal_shard", "Mảnh Phong Ấn Huyết Nguyệt");
    addQuest("qst_scout_armband", "qst_scout_armband", "Băng Tay Trinh Sát");
    addQuest("qst_kurokage_scarf", "qst_kurokage_scarf", "Khăn Kurokage");
    addQuest("qst_mizunoe_scroll", "qst_mizunoe_scroll", "Cuộn Thư Mizunoe");
    addQuest("scr_anh_nguyet_tram", "scr_anh_nguyet_tram", "Bí Kíp Ảnh Nguyệt Trảm");

    // HD Equipment (all 7 slots: 0=weapon, 1=armor, 2=cloak, 3=helmet, 4=boots, 5=ring, 6=talisman/relic)
    auto addEquip = [&](const std::string& id, const std::string& name, int32_t slot, int32_t rarity,
                        int64_t buy, int64_t sell, int32_t atk, int32_t def, int32_t hp, int32_t mp,
                        const std::string& setId, bool protectedQ, int32_t swIdx = -1) {
        ItemCatalogEntry e;
        e.canonicalId = id;
        e.sourceId = id;
        e.nameVi = name;
        e.classification = protectedQ ? ItemClassification::QUEST_UNIQUE
                                      : (swIdx >= 0 ? ItemClassification::VERIFIED_CONVERSION : ItemClassification::HD_ONLY);
        e.primaryWorld = WorldOrigin::HUYET_NGUYET_HD;
        e.stackable = false;
        e.maxStack = 1;
        e.buyPriceXu = buy;
        e.sellPriceXu = protectedQ ? 0 : sell;
        e.sellable = (!protectedQ && sell > 0);
        e.droppable = !protectedQ;
        e.salvageable = !protectedQ;
        e.protectedQuestOrUnique = protectedQ;
        e.isEquipment = true;
        e.equipSlot = slot;
        e.rarity = rarity;
        e.baseAtk = atk;
        e.baseDef = def;
        e.baseHp = hp;
        e.baseMp = mp;
        e.setId = setId;
        e.sword40dIndex = swIdx;
        registerEntry(e);
    };
    addEquip("eq_wpn_katana", "Katana Tân Thủ", 0, 0, 0, 20, 12, 0, 0, 0, "", false, 0);
    addEquip("eq_wpn_mist_tanto", "Đoản Đao Sương Mù", 0, 1, 280, 70, 20, 0, 0, 10, "", false);
    addEquip("eq_wpn_venom_blade", "Độc Nha Đao", 0, 2, 520, 130, 28, 0, 0, 0, "", false);
    addEquip("eq_wpn_silver_shuriken", "Ngân Phi Tiêu", 0, 2, 480, 120, 26, 0, 0, 15, "", false);
    addEquip("eq_wpn_shadow_blade", "Ảnh Nhận", 0, 3, 950, 240, 36, 0, 20, 0, "", false);
    addEquip("eq_wpn_blood_moon_blade", "Huyết Nguyệt Đao", 0, 4, 0, 0, 46, 0, 40, 20, "huyet_nguyet_dong_tam", true, 5);

    addEquip("eq_arm_shinobi_vest", "Giáp Nhẫn Giả", 1, 0, 160, 40, 0, 10, 40, 0, "", false);
    addEquip("eq_arm_shadow_mail", "Ảnh Giáp", 1, 2, 460, 115, 0, 20, 90, 0, "", false);
    addEquip("eq_arm_blood_shadow", "Huyết Ảnh Giáp", 1, 3, 880, 220, 5, 30, 150, 20, "", false);

    addEquip("eq_clk_black", "Áo Choàng Đen", 2, 0, 140, 35, 0, 6, 20, 10, "", false);
    addEquip("eq_clk_red_wind", "Áo Choàng Xích Phong", 2, 2, 420, 105, 6, 12, 50, 20, "", false);
    addEquip("eq_clk_blood_moon", "Áo Choàng Huyết Nguyệt", 2, 4, 0, 0, 12, 18, 80, 40, "huyet_nguyet_dong_tam", true);

    addEquip("eq_hlm_headband", "Băng Trán Nhẫn Giả", 3, 0, 120, 30, 2, 5, 25, 10, "", false);
    addEquip("eq_hlm_mist_band", "Băng Trán Sương Mù", 3, 1, 260, 65, 4, 10, 45, 20, "", false);
    addEquip("eq_hlm_night_mask", "Mặt Nạ Dạ Ảnh", 3, 3, 720, 180, 10, 16, 70, 35, "", false);

    addEquip("eq_bts_shinobi_tabi", "Giày Tabi Nhẫn Giả", 4, 0, 120, 30, 0, 4, 20, 10, "", false);
    addEquip("eq_bts_spider_step", "Giày Bộ Nhện", 4, 2, 380, 95, 4, 10, 45, 20, "", false);
    addEquip("eq_bts_wind_step", "Giày Lăng Phong", 4, 3, 680, 170, 8, 14, 65, 30, "", false);

    addEquip("eq_rng_moon_shadow", "Nhẫn Nguyệt Ảnh", 5, 1, 240, 60, 6, 4, 20, 20, "", false);
    addEquip("eq_rng_blood_jade", "Nhẫn Huyết Ngọc", 5, 2, 520, 130, 10, 8, 40, 30, "", false);
    addEquip("eq_rng_doc_nhan", "Độc Nhẫn", 5, 3, 760, 190, 14, 10, 50, 40, "", false);

    addEquip("eq_tal_ward_ofuda", "Bùa Hộ Mệnh", 6, 1, 220, 55, 4, 8, 30, 25, "", false);
    addEquip("eq_tal_blood_seal", "Huyết Ấn Phù", 6, 3, 740, 185, 12, 12, 60, 45, "", false);
    addEquip("eq_tal_huyet_nguyet_ngoc_boi", "Huyết Nguyệt Ngọc Bội", 6, 4, 0, 0, 15, 15, 100, 60, "", true);
    addEquip("eq_rel_forest_spirit", "Linh Thạch Rừng Sâu", 6, 2, 480, 120, 8, 10, 60, 35, "", false);
    addEquip("eq_rel_crimson_core", "Huyết Tâm Thạch", 6, 4, 0, 0, 18, 14, 110, 50, "", true);
}

const ItemCatalogEntry* UnifiedEconomyCatalog::find(const std::string& canonicalId) const {
    auto it = byCanonical_.find(canonicalId);
    if (it == byCanonical_.end()) return nullptr;
    return &entries_[it->second];
}

const ItemCatalogEntry* UnifiedEconomyCatalog::findBySourceId(const std::string& sourceId) const {
    auto it = bySource_.find(sourceId);
    if (it == bySource_.end()) return nullptr;
    return &entries_[it->second];
}

bool UnifiedEconomyCatalog::isProtectedQuestOrUnique(const std::string& canonicalId) const {
    const ItemCatalogEntry* e = find(canonicalId);
    if (e) return e->protectedQuestOrUnique || e->classification == ItemClassification::QUEST_UNIQUE;
    return canonicalId.rfind("qst_", 0) == 0 || canonicalId.rfind("scr_", 0) == 0;
}

bool UnifiedEconomyCatalog::isSword40d(const std::string& canonicalId) const {
    const ItemCatalogEntry* e = find(canonicalId);
    return e && e->sword40dIndex >= 0;
}

int32_t UnifiedEconomyCatalog::sword40dIndex(const std::string& canonicalId) const {
    const ItemCatalogEntry* e = find(canonicalId);
    return e ? e->sword40dIndex : -1;
}

bool UnifiedEconomyCatalog::isNonSwordOriginalWeapon(const std::string& canonicalId) const {
    const ItemCatalogEntry* e = find(canonicalId);
    return e && e->isNonSwordOrigWeapon;
}

bool UnifiedEconomyCatalog::validateNoCrossWorldArbitrage(const std::string& canonicalId,
                                                          int64_t candidateSellPriceXu) const {
    if (candidateSellPriceXu < 0) return false;
    const ItemCatalogEntry* e = find(canonicalId);
    if (!e) return false;
    if (!e->sellable || e->protectedQuestOrUnique) return false;
    if (e->buyPriceXu > 0 && candidateSellPriceXu >= e->buyPriceXu) {
        return false; // blocks infinite buy-low/sell-high arbitrage
    }
    if (candidateSellPriceXu > e->sellPriceXu) {
        return false; // never exceed audited sell value
    }
    return true;
}

const EnhanceStepRule& UnifiedEconomyCatalog::enhanceStep(int32_t currentLevel) const {
    int32_t idx = std::clamp(currentLevel, 0, kMaxEnhanceLevel - 1);
    return enhanceSteps_[static_cast<size_t>(idx)];
}

void UnifiedEconomyCatalog::computeSalvageYield(int32_t rarity, int32_t investedStones,
                                                int32_t& outStones, int64_t& outXu) const {
    int32_t r = std::clamp(rarity, 0, 4);
    int32_t refund = static_cast<int32_t>(std::floor(std::max(0, investedStones) * 0.25));
    outStones = salvageStones_[static_cast<size_t>(r)] + refund;
    outXu = salvageXu_[static_cast<size_t>(r)];
}

ComputedEquipmentStats UnifiedEconomyCatalog::computeEquipmentStats(
    const std::array<EquipmentSlotState, kEquipmentSlotCount>& equipped) const {
    ComputedEquipmentStats stats;
    int32_t setBloodMoonCount = 0;
    for (const auto& slot : equipped) {
        if (!slot.occupied) continue;
        const ItemCatalogEntry* def = find(slot.itemId);
        if (!def) continue;
        // +5% per enhance level (matching enhancement.json statPerLevelPct=5)
        double mult = 1.0 + 0.05 * static_cast<double>(std::clamp(slot.enhanceLevel, 0, kMaxEnhanceLevel));
        stats.bonusAtk += static_cast<int32_t>(std::lround(def->baseAtk * mult));
        stats.bonusDef += static_cast<int32_t>(std::lround(def->baseDef * mult));
        stats.bonusHp += static_cast<int32_t>(std::lround(def->baseHp * mult));
        stats.bonusMp += static_cast<int32_t>(std::lround(def->baseMp * mult));
        if (def->setId == "huyet_nguyet_dong_tam") {
            setBloodMoonCount++;
        }
    }
    if (setBloodMoonCount >= 2) {
        stats.setSkillDmgPct = 8;
        stats.redAuraActive = true;
    }
    return stats;
}

} // namespace ns3economy
