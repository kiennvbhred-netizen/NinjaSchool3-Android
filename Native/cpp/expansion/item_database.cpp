#include "item_database.hpp"
#include <cstdlib>

namespace ns3exp {

namespace {

bool extractStr(const std::string& obj, const char* key, std::string& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = obj.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    size_t end = pos + 1;
    std::string res;
    while (end < obj.size() && obj[end] != '"') {
        if (obj[end] == '\\' && end + 1 < obj.size()) {
            end++;
        }
        res.push_back(obj[end++]);
    }
    if (end >= obj.size()) return false;
    out = res;
    return true;
}

bool extractNum(const std::string& obj, const char* key, float& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t' || obj[pos] == '\n' || obj[pos] == '\r')) pos++;
    if (pos >= obj.size()) return false;
    char* ep = nullptr;
    float v = std::strtof(obj.c_str() + pos, &ep);
    if (ep == obj.c_str() + pos) return false;
    out = v;
    return true;
}

bool extractBool(const std::string& obj, const char* key, bool& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) pos++;
    if (obj.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (obj.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

std::vector<std::string> splitObjectsInArray(const std::string& json, const char* arrayKey) {
    std::vector<std::string> out;
    std::string needle = std::string("\"") + arrayKey + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return out;
    pos = json.find('[', pos + needle.size());
    if (pos == std::string::npos) return out;
    int depth = 0;
    bool inStr = false;
    size_t objStart = std::string::npos;
    for (size_t i = pos + 1; i < json.size(); ++i) {
        char c = json[i];
        if (c == '"' && (i == 0 || json[i - 1] != '\\')) {
            inStr = !inStr;
            continue;
        }
        if (inStr) continue;
        if (c == '{') {
            if (depth == 0) objStart = i;
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0 && objStart != std::string::npos) {
                out.push_back(json.substr(objStart, i - objStart + 1));
                objStart = std::string::npos;
            }
        } else if (c == ']' && depth == 0) {
            break;
        }
    }
    return out;
}

} // namespace

ItemDatabase::ItemDatabase() {
    initDefaults();
}

int32_t ItemDatabase::parseSlot(const std::string& s) {
    if (s == "weapon") return SLOT_WEAPON;
    if (s == "armor") return SLOT_ARMOR;
    if (s == "cloak") return SLOT_CLOAK;
    if (s == "helmet") return SLOT_HELMET;
    if (s == "boots") return SLOT_BOOTS;
    if (s == "ring") return SLOT_RING;
    if (s == "talisman") return SLOT_TALISMAN;
    if (s == "relic") return SLOT_RELIC;
    return -1;
}

int32_t ItemDatabase::parseCategory(const std::string& s) {
    if (s == "equipment") return CAT_EQUIPMENT;
    if (s == "consumable") return CAT_CONSUMABLE;
    if (s == "material") return CAT_MATERIAL;
    if (s == "scroll") return CAT_SCROLL;
    if (s == "quest") return CAT_QUEST;
    return CAT_MATERIAL;
}

const char* ItemDatabase::slotName(int32_t slot) {
    switch (slot) {
        case SLOT_WEAPON: return "Vũ Khí";
        case SLOT_ARMOR: return "Áo Giáp";
        case SLOT_CLOAK: return "Áo Choàng";
        case SLOT_HELMET: return "Mũ / Băng Trán";
        case SLOT_BOOTS: return "Giày";
        case SLOT_RING: return "Nhẫn";
        case SLOT_TALISMAN: return "Bùa";
        case SLOT_RELIC: return "Bảo Vật";
        default: return "Khác";
    }
}

void ItemDatabase::initDefaults() {
    items_.clear();
    sets_.clear();

    auto addNonEq = [&](const char* id, const char* name, int32_t cat, int32_t rar,
                        const char* icon, bool stack, int32_t maxS, int32_t sell,
                        bool locked, int32_t hpR, int32_t mpR, const char* passiveId, const char* desc) {
        ItemDef d;
        d.id = id; d.name = name; d.category = cat; d.slot = -1; d.rarity = rar;
        d.icon = icon; d.stackable = stack; d.maxStack = maxS; d.sellValue = sell;
        d.defaultLocked = locked; d.hpRestore = hpR; d.mpRestore = mpR;
        d.passiveId = passiveId; d.desc = desc;
        items_[d.id] = d;
    };

    addNonEq("pot_hp_small", "Bình HP Thường", CAT_CONSUMABLE, RARITY_COMMON, "pot_hp_small", true, 99, 15, false, 140, 0, "", "Hồi ngay 140 HP.");
    addNonEq("pot_hp_large", "Bình HP Cao Cấp", CAT_CONSUMABLE, RARITY_RARE, "pot_hp_large", true, 99, 45, false, 360, 0, "", "Hồi ngay 360 HP.");
    addNonEq("pot_mp_small", "Bình MP Thường", CAT_CONSUMABLE, RARITY_COMMON, "pot_mp_small", true, 99, 15, false, 0, 90, "", "Hồi ngay 90 MP.");
    addNonEq("pot_mp_large", "Bình MP Cao Cấp", CAT_CONSUMABLE, RARITY_RARE, "pot_mp_large", true, 99, 45, false, 0, 240, "", "Hồi ngay 240 MP.");
    addNonEq("ns3_pot_hp_small", "Bình HP nhỏ (Gốc)", CAT_CONSUMABLE, RARITY_COMMON, "pot_hp_small", true, 99, 0, false, 80, 0, "", "Bình HP gốc bậc nhỏ, hồi ngay 80 HP.");
    addNonEq("ns3_pot_hp_medium", "Bình HP vừa (Gốc)", CAT_CONSUMABLE, RARITY_UNCOMMON, "pot_hp_small", true, 99, 0, false, 200, 0, "", "Bình HP gốc bậc vừa, hồi ngay 200 HP.");
    addNonEq("ns3_pot_hp_large", "Bình HP to (Gốc)", CAT_CONSUMABLE, RARITY_RARE, "pot_hp_large", true, 99, 0, false, 500, 0, "", "Bình HP gốc bậc lớn, hồi ngay 500 HP.");
    addNonEq("ns3_pot_mp_small", "Bình MP nhỏ (Gốc)", CAT_CONSUMABLE, RARITY_COMMON, "pot_mp_small", true, 99, 0, false, 0, 50, "", "Bình MP gốc bậc nhỏ, hồi ngay 50 MP.");
    addNonEq("ns3_pot_mp_medium", "Bình MP vừa (Gốc)", CAT_CONSUMABLE, RARITY_UNCOMMON, "pot_mp_small", true, 99, 0, false, 0, 150, "", "Bình MP gốc bậc vừa, hồi ngay 150 MP.");
    addNonEq("ns3_pot_mp_large", "Bình MP to (Gốc)", CAT_CONSUMABLE, RARITY_RARE, "pot_mp_large", true, 99, 0, false, 0, 350, "", "Bình MP gốc bậc lớn, hồi ngay 350 MP.");
    addNonEq("mat_blood_stone", "Huyết Thạch", CAT_MATERIAL, RARITY_RARE, "mat_blood_stone", true, 999, 18, false, 0, 0, "", "Nguyên liệu cường hóa trang bị +0 đến +10.");
    addNonEq("mat_wolf_fang", "Nanh Sói Hắc Ám", CAT_MATERIAL, RARITY_COMMON, "mat_wolf_fang", true, 999, 12, false, 0, 0, "", "Chiến lợi phẩm từ Sói Hắc Ám.");
    addNonEq("mat_wisp_essence", "Tinh Hoa Sương Độc", CAT_MATERIAL, RARITY_UNCOMMON, "mat_wisp_essence", true, 999, 20, false, 0, 0, "", "Linh lực từ Oán Linh Sương Độc.");
    addNonEq("mat_spider_venom", "Tơ Nhện Quỷ", CAT_MATERIAL, RARITY_UNCOMMON, "mat_spider_venom", true, 999, 24, false, 0, 0, "", "Tơ độc từ Nhện Quỷ.");
    addNonEq("mat_mist_crystal", "Tinh Thạch Sương", CAT_MATERIAL, RARITY_UNCOMMON, "mat_mist_crystal", true, 999, 32, false, 0, 0, "", "Tinh thạch kết tụ từ sương trắng Thung Lũng Sương.");
    addNonEq("mat_spirit_crystal_shard", "Mảnh Pha Lê Linh Hồn", CAT_MATERIAL, RARITY_RARE, "mat_spirit_crystal_shard", true, 999, 44, false, 0, 0, "", "Mảnh pha lê phát sáng thu thập trong Hang Pha Lê sau Thác Linh Hồn.");
    addNonEq("mat_water_spirit_essence", "Tinh Chất Thủy Linh", CAT_MATERIAL, RARITY_RARE, "mat_water_spirit_essence", true, 999, 46, false, 0, 0, "", "Giọt linh thủy tinh khiết kết tinh từ Suối Linh Hồn.");
    addNonEq("scr_anh_nguyet_tram", "Bí Kíp Ảnh Nguyệt Trảm", CAT_SCROLL, RARITY_LEGENDARY, "scr_anh_nguyet_tram", false, 1, 0, true, 0, 0, "anh_nguyet_tram", "Mở nội tại Ảnh Nguyệt Trảm: Combo 3 phóng thêm sóng trăng +60% ATK (CD 8s).");
    addNonEq("qst_blood_seal_shard", "Mảnh Ấn Huyết Nguyệt", CAT_QUEST, RARITY_LEGENDARY, "qst_blood_seal_shard", false, 1, 0, true, 0, 0, "", "Cổ vật nhiệm vụ từ Rương Huyết Nguyệt.");
    addNonEq("qst_an_doc", "Ấn Độc", CAT_QUEST, RARITY_LEGENDARY, "qst_an_doc", false, 1, 0, true, 0, 0, "", "Một trong Tam Ấn cổ đại thu được từ Nữ Vương Tơ Độc.");
    addNonEq("qst_an_huyet", "Ấn Huyết", CAT_QUEST, RARITY_LEGENDARY, "qst_an_huyet", false, 1, 0, true, 0, 0, "", "Một trong Tam Ấn cổ đại thu được sau khi hạ Hộ Vệ Cổ Đại tại Đền Phong Ấn.");
    addNonEq("qst_an_linh", "Ấn Linh", CAT_QUEST, RARITY_LEGENDARY, "qst_an_linh", false, 1, 0, true, 0, 0, "", "Một trong Tam Ấn cổ đại kết tinh tại Hồ Tịnh Linh (Suối Linh Hồn). Không thể bán hay tiêu hao.");
    addNonEq("mat_temple_seal_jade", "Ngọc Ấn Cổ Đền", CAT_MATERIAL, RARITY_RARE, "mat_temple_seal_jade", true, 999, 65, false, 0, 0, "", "Mảnh ngọc linh lực kết tinh từ cổ trận Đền Phong Ấn.");

    auto addEq = [&](const char* id, const char* name, int32_t slot, int32_t rar,
                     const char* icon, const char* vis, const char* setId,
                     int32_t atk, int32_t def, int32_t hp, int32_t mp,
                     float crit, float cdmg, float aspd, float mspd, float dodge, float ls,
                     const char* passive, const char* desc) {
        ItemDef d;
        d.id = id; d.name = name; d.category = CAT_EQUIPMENT; d.slot = slot; d.rarity = rar;
        d.icon = icon; d.visualId = vis; d.setId = setId; d.stackable = false; d.maxStack = 1;
        d.sellValue = (rar + 1) * 35;
        d.atk = atk; d.def = def; d.hp = hp; d.mp = mp;
        d.critRate = crit; d.critDmg = cdmg; d.aspd = aspd; d.mspd = mspd;
        d.dodge = dodge; d.lifesteal = ls; d.passive = passive; d.desc = desc;
        items_[d.id] = d;
    };

    // Weapons (6)
    addEq("eq_wpn_katana", "Katana Thường", SLOT_WEAPON, RARITY_COMMON, "wpn_katana", "katana", "", 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "Thanh katana cơ bản.");
    addEq("eq_wpn_mist_tanto", "Đoản Kiếm Rừng Sương", SLOT_WEAPON, RARITY_UNCOMMON, "wpn_mist_tanto", "katana", "", 14, 0, 0, 0, 0.04f, 0.05f, 0.05f, 0, 0, 0, "", "Đoản kiếm linh hoạt.");
    addEq("eq_wpn_venom_blade", "Kiếm Sương Độc", SLOT_WEAPON, RARITY_RARE, "wpn_venom_blade", "shadow", "", 22, 0, 0, 20, 0.06f, 0.10f, 0.04f, 0, 0, 0, "", "Lưỡi kiếm thấm sương độc.");
    addEq("eq_wpn_silver_shuriken", "Phi Tiêu Bạc Thần", SLOT_WEAPON, RARITY_RARE, "wpn_silver_shuriken", "katana", "", 20, 0, 0, 15, 0.08f, 0.10f, 0.10f, 0, 0, 0, "", "Ám khí bạc siêu tốc.");
    addEq("eq_wpn_shadow_blade", "Kiếm Hắc Ảnh", SLOT_WEAPON, RARITY_EPIC, "wpn_shadow_blade", "shadow", "", 34, 0, 0, 30, 0.09f, 0.18f, 0.08f, 0, 0, 0, "", "Thần kiếm bóng đêm.");
    addEq("eq_wpn_blood_moon_blade", "Kiếm Huyết Nguyệt", SLOT_WEAPON, RARITY_LEGENDARY, "wpn_blood_moon_blade", "blood_moon", "huyet_nguyet_dong_tam", 48, 0, 80, 40, 0.12f, 0.25f, 0.10f, 0, 0, 0.06f, "Huyết Ấn: Chí mạng hồi 2% MP.", "Bảo kiếm Huyền Thoại từ Rương Huyết Nguyệt.");

    // Armor (3)
    addEq("eq_arm_shinobi_vest", "Giáp Nhẫn Giả", SLOT_ARMOR, RARITY_COMMON, "arm_shinobi_vest", "", "", 0, 8, 45, 0, 0, 0, 0, 0, 0, 0, "", "Giáp lưới thép nhẹ.");
    addEq("eq_arm_shadow_mail", "Giáp Bóng Đêm", SLOT_ARMOR, RARITY_RARE, "arm_shinobi_vest", "", "", 0, 18, 120, 25, 0, 0, 0, 0, 0.03f, 0, "", "Hắc giáp cường lực.");
    addEq("eq_arm_blood_shadow", "Giáp Huyết Ảnh", SLOT_ARMOR, RARITY_EPIC, "arm_blood_shadow", "", "", 8, 28, 210, 40, 0, 0, 0, 0, 0.04f, 0, "", "Chiến giáp hộ vệ Huyết Nguyệt.");

    // Cloaks (3)
    addEq("eq_clk_black", "Áo Choàng Đen", SLOT_CLOAK, RARITY_COMMON, "clk_black", "black", "", 0, 5, 25, 0, 0, 0, 0, 0.04f, 0.02f, 0, "", "Áo choàng đen truyền thống.");
    addEq("eq_clk_red_wind", "Áo Choàng Phong Đỏ", SLOT_CLOAK, RARITY_RARE, "clk_red_wind", "red_wind", "", 6, 12, 80, 20, 0, 0, 0.04f, 0.08f, 0.04f, 0, "", "Áo choàng đỏ tăng tốc độ.");
    addEq("eq_clk_blood_moon", "Áo Choàng Huyết Nguyệt", SLOT_CLOAK, RARITY_LEGENDARY, "clk_blood_moon", "blood_moon", "huyet_nguyet_dong_tam", 14, 24, 180, 50, 0.05f, 0.12f, 0.06f, 0.10f, 0.06f, 0.04f, "Huyết Phong: Hào quang đỏ thẫm.", "Bảo vật Huyền Thoại từ Boss Sói Huyết Nguyệt.");

    // Helmets (3)
    addEq("eq_hlm_headband", "Băng Trán Nhẫn Giả", SLOT_HELMET, RARITY_COMMON, "hlm_headband", "", "", 0, 5, 30, 20, 0, 0, 0, 0, 0, 0, "", "Băng trán thép cơ bản.");
    addEq("eq_hlm_mist_band", "Băng Trán Sương Mù", SLOT_HELMET, RARITY_UNCOMMON, "hlm_headband", "", "", 4, 10, 65, 35, 0.03f, 0, 0, 0, 0.02f, 0, "", "Khắc phù văn tĩnh tâm.");
    addEq("eq_hlm_night_mask", "Mặt Nạ Bóng Đêm", SLOT_HELMET, RARITY_EPIC, "hlm_night_mask", "", "", 10, 18, 110, 45, 0.07f, 0.15f, 0, 0, 0.03f, 0, "", "Mặt nạ quỷ đỏ sát thủ.");

    // Boots (3)
    addEq("eq_bts_shinobi_tabi", "Giày Nhẫn Giả", SLOT_BOOTS, RARITY_COMMON, "bts_shinobi_tabi", "", "", 0, 4, 20, 0, 0, 0, 0, 0.05f, 0.02f, 0, "", "Giày tabi đế mềm.");
    addEq("eq_bts_spider_step", "Giày Bộ Ảnh Nhện", SLOT_BOOTS, RARITY_RARE, "bts_shinobi_tabi", "", "", 0, 10, 60, 0, 0, 0, 0.04f, 0.08f, 0.05f, 0, "", "Dệt từ tơ Nhện Quỷ.");
    addEq("eq_bts_wind_step", "Giày Phong Ảnh", SLOT_BOOTS, RARITY_EPIC, "bts_wind_step", "", "", 6, 15, 90, 20, 0.03f, 0, 0.06f, 0.12f, 0.07f, 0, "", "Chiến hài đỏ vàng nhẹ như gió.");

    // Rings (2)
    addEq("eq_rng_moon_shadow", "Nhẫn Ảnh Nguyệt", SLOT_RING, RARITY_RARE, "rng_moon_shadow", "", "", 14, 4, 0, 30, 0.06f, 0.10f, 0.04f, 0, 0, 0, "", "Nhẫn bạc trăng khuyết tím.");
    addEq("eq_rng_blood_jade", "Nhẫn Huyết Ngọc", SLOT_RING, RARITY_EPIC, "rng_blood_jade", "", "", 22, 6, 60, 35, 0.08f, 0.15f, 0.05f, 0, 0, 0.04f, "", "Nhẫn huyết ngọc hút sinh lực.");

    // Talismans (2)
    addEq("eq_tal_ward_ofuda", "Bùa Hộ Mệnh", SLOT_TALISMAN, RARITY_UNCOMMON, "tal_ward_ofuda", "", "", 4, 10, 70, 45, 0, 0, 0, 0, 0.02f, 0, "", "Lá bùa cổ của Lão Mộc Sư.");
    addEq("eq_tal_blood_seal", "Bùa Ấn Huyết Nguyệt", SLOT_TALISMAN, RARITY_EPIC, "tal_ward_ofuda", "", "", 16, 14, 90, 60, 0.05f, 0.12f, 0, 0, 0.03f, 0.02f, "", "Phù ấn khuếch đại nhẫn thuật.");

    // Relics (2)
    addEq("eq_rel_forest_spirit", "Ngọc Linh Rừng Cổ", SLOT_RELIC, RARITY_RARE, "mat_wisp_essence", "", "", 12, 10, 80, 50, 0.04f, 0.08f, 0, 0.03f, 0.02f, 0, "", "Bảo thạch Suối Linh Hồn.");
    addEq("eq_rel_crimson_core", "Trái Tim Huyết Nguyệt", SLOT_RELIC, RARITY_LEGENDARY, "mat_blood_stone", "", "", 26, 18, 160, 80, 0.08f, 0.20f, 0.05f, 0.04f, 0.04f, 0.03f, "Huyết Tâm: Cộng hưởng sức mạnh Huyết Nguyệt.", "Bảo vật Huyền Thoại lõi Sói Huyết Nguyệt.");

    EquipmentSetDef s;
    s.id = "huyet_nguyet_dong_tam";
    s.name = "Huyết Nguyệt Đồng Tâm";
    s.pieces = {"eq_wpn_blood_moon_blade", "eq_clk_blood_moon"};
    s.requiredCount = 2;
    s.skillDamageBonusPct = 0.08f;
    s.redAura = true;
    s.desc = "(2 món) +8% Sát thương kỹ năng & Hào quang Huyết Nguyệt đỏ.";
    sets_.push_back(s);
}

bool ItemDatabase::loadItemsJson(const std::string& jsonText) {
    auto objs = splitObjectsInArray(jsonText, "items");
    if (objs.empty()) return false;
    for (const auto& obj : objs) {
        ItemDef d;
        if (!extractStr(obj, "id", d.id) || d.id.empty()) continue;
        extractStr(obj, "name", d.name);
        std::string catStr;
        if (extractStr(obj, "category", catStr)) d.category = parseCategory(catStr);
        float num = 0.0f;
        if (extractNum(obj, "rarity", num)) d.rarity = static_cast<int32_t>(num);
        extractStr(obj, "icon", d.icon);
        extractBool(obj, "stackable", d.stackable);
        if (extractNum(obj, "maxStack", num)) d.maxStack = static_cast<int32_t>(num);
        if (extractNum(obj, "sellValue", num)) d.sellValue = static_cast<int32_t>(num);
        extractBool(obj, "locked", d.defaultLocked);
        if (extractNum(obj, "hpRestore", num)) d.hpRestore = static_cast<int32_t>(num);
        if (extractNum(obj, "mpRestore", num)) d.mpRestore = static_cast<int32_t>(num);
        extractStr(obj, "passiveId", d.passiveId);
        extractStr(obj, "desc", d.desc);
        items_[d.id] = d;
    }
    return true;
}

bool ItemDatabase::loadEquipmentJson(const std::string& jsonText) {
    auto objs = splitObjectsInArray(jsonText, "equipment");
    if (objs.empty()) return false;
    for (const auto& obj : objs) {
        ItemDef d;
        if (!extractStr(obj, "id", d.id) || d.id.empty()) continue;
        d.category = CAT_EQUIPMENT;
        d.stackable = false;
        d.maxStack = 1;
        extractStr(obj, "name", d.name);
        std::string slotStr;
        if (extractStr(obj, "slot", slotStr)) d.slot = parseSlot(slotStr);
        float num = 0.0f;
        if (extractNum(obj, "rarity", num)) d.rarity = static_cast<int32_t>(num);
        extractStr(obj, "icon", d.icon);
        extractStr(obj, "visualId", d.visualId);
        extractStr(obj, "setId", d.setId);
        extractStr(obj, "passive", d.passive);
        extractStr(obj, "desc", d.desc);
        if (extractNum(obj, "atk", num)) d.atk = static_cast<int32_t>(num);
        if (extractNum(obj, "def", num)) d.def = static_cast<int32_t>(num);
        if (extractNum(obj, "hp", num)) d.hp = static_cast<int32_t>(num);
        if (extractNum(obj, "mp", num)) d.mp = static_cast<int32_t>(num);
        extractNum(obj, "critRate", d.critRate);
        extractNum(obj, "critDmg", d.critDmg);
        extractNum(obj, "aspd", d.aspd);
        extractNum(obj, "mspd", d.mspd);
        extractNum(obj, "dodge", d.dodge);
        extractNum(obj, "lifesteal", d.lifesteal);
        d.sellValue = (d.rarity + 1) * 35;
        items_[d.id] = d;
    }
    return true;
}

bool ItemDatabase::loadSetsJson(const std::string& jsonText) {
    auto objs = splitObjectsInArray(jsonText, "sets");
    if (objs.empty()) return false;
    sets_.clear();
    for (const auto& obj : objs) {
        EquipmentSetDef s;
        if (!extractStr(obj, "id", s.id) || s.id.empty()) continue;
        extractStr(obj, "name", s.name);
        float num = 0.0f;
        if (extractNum(obj, "skillDamageBonusPct", num)) s.skillDamageBonusPct = num;
        extractBool(obj, "redAura", s.redAura);
        extractStr(obj, "desc", s.desc);
        // Extract pieces array strings
        size_t pPos = obj.find("\"pieces\"");
        if (pPos != std::string::npos) {
            size_t b0 = obj.find('[', pPos);
            size_t b1 = obj.find(']', b0);
            if (b0 != std::string::npos && b1 != std::string::npos) {
                size_t cur = b0 + 1;
                while (cur < b1) {
                    size_t q0 = obj.find('"', cur);
                    if (q0 == std::string::npos || q0 >= b1) break;
                    size_t q1 = obj.find('"', q0 + 1);
                    if (q1 == std::string::npos || q1 >= b1) break;
                    s.pieces.push_back(obj.substr(q0 + 1, q1 - q0 - 1));
                    cur = q1 + 1;
                }
            }
        }
        sets_.push_back(s);
    }
    return !sets_.empty();
}

const ItemDef* ItemDatabase::find(const std::string& itemId) const {
    auto it = items_.find(itemId);
    return (it != items_.end()) ? &it->second : nullptr;
}

const EquipmentSetDef* ItemDatabase::findSet(const std::string& setId) const {
    for (const auto& s : sets_) {
        if (s.id == setId) return &s;
    }
    return nullptr;
}

} // namespace ns3exp
