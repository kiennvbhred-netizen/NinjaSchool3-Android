#include "enhancement_system.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>
#include <cmath>

namespace ns3exp {

EnhancementSystem::EnhancementSystem() {
    initDefaults();
}

void EnhancementSystem::initDefaults() {
    // Exact rates specified: 100 / 90 / 75 / 60 / 50 / 40%
    steps_[0] = {1.00f, 80,   1}; // +0 -> +1
    steps_[1] = {1.00f, 120,  1}; // +1 -> +2
    steps_[2] = {1.00f, 160,  2}; // +2 -> +3
    steps_[3] = {0.90f, 220,  2}; // +3 -> +4
    steps_[4] = {0.90f, 300,  3}; // +4 -> +5
    steps_[5] = {0.75f, 420,  4}; // +5 -> +6
    steps_[6] = {0.75f, 560,  5}; // +6 -> +7
    steps_[7] = {0.60f, 740,  6}; // +7 -> +8
    steps_[8] = {0.50f, 960,  8}; // +8 -> +9
    steps_[9] = {0.40f, 1250, 10}; // +9 -> +10

    salvageStones_ = {1, 2, 3, 5, 8};
    salvageXu_     = {25, 45, 80, 140, 240};
}

bool EnhancementSystem::loadEnhancementJson(const std::string& jsonText) {
    if (jsonText.empty()) return false;
    return jsonText.find("statPerLevelPct") != std::string::npos;
}

const EnhanceStepConfig& EnhancementSystem::stepConfig(int32_t currentLevel) const {
    int32_t idx = std::clamp(currentLevel, 0, MAX_ENHANCE_LEVEL - 1);
    return steps_[idx];
}

void EnhancementSystem::previewSalvage(const ItemDef& def, const InventoryItem& item,
                                       int32_t& outStones, int32_t& outXu) const {
    int32_t rar = std::clamp(def.rarity, 0, 4);
    int32_t refund = static_cast<int32_t>(std::floor(std::max(0, item.investedStones) * 0.25f));
    outStones = salvageStones_[rar] + refund;
    outXu = salvageXu_[rar];
}

EnhanceResult EnhancementSystem::enhanceItem(const ItemDatabase& db, InventorySystem& inv, EquipmentSystem& equip,
                                             bool isEquipped, int32_t targetId,
                                             int32_t& inOutMoney,
                                             const std::function<float()>& rand01) const {
    EnhanceResult res;
    InventoryItem* item = isEquipped ? equip.getSlotMutable(targetId) : inv.findByUid(targetId);
    if (!item) {
        res.reason = "Không tìm thấy trang bị.";
        return res;
    }
    const ItemDef* def = db.find(item->itemId);
    if (!def || def->category != CAT_EQUIPMENT) {
        res.reason = "Chỉ có thể cường hóa trang bị.";
        return res;
    }
    if (item->enhanceLevel >= MAX_ENHANCE_LEVEL) {
        res.newLevel = item->enhanceLevel;
        res.reason = "Đã đạt cấp cường hóa tối đa (+10).";
        return res;
    }

    const EnhanceStepConfig& cfg = stepConfig(item->enhanceLevel);
    if (inOutMoney < cfg.xuCost) {
        res.newLevel = item->enhanceLevel;
        res.reason = "Không đủ Xu để cường hóa.";
        return res;
    }
    if (inv.countById("mat_blood_stone") < cfg.stoneCost) {
        res.newLevel = item->enhanceLevel;
        res.reason = "Không đủ Huyết Thạch.";
        return res;
    }

    // Deduct cost
    inOutMoney -= cfg.xuCost;
    inv.consumeById("mat_blood_stone", cfg.stoneCost);
    res.attempted = true;
    res.xuSpent = cfg.xuCost;
    res.stonesSpent = cfg.stoneCost;

    float roll = rand01();
    if (roll < cfg.successRate) {
        item->enhanceLevel++;
        item->investedStones += cfg.stoneCost;
        res.succeeded = true;
        res.newLevel = item->enhanceLevel;
        res.reason = "Cường hóa thành công!";
    } else {
        // Safe fail: never destroy, never downgrade!
        res.succeeded = false;
        res.newLevel = item->enhanceLevel;
        res.reason = "Cường hóa thất bại (trang bị vẫn an toàn).";
    }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_ENHANCE_RESULT, res.succeeded ? 1 : 0, res.newLevel, 0, 0);
#endif
    return res;
}

SalvageResult EnhancementSystem::salvageItem(const ItemDatabase& db, InventorySystem& inv,
                                             int32_t uid, int32_t& inOutMoney) const {
    SalvageResult res;
    const InventoryItem* found = inv.findByUid(uid);
    if (!found) {
        res.reason = "Không tìm thấy trang bị trong túi đồ.";
        return res;
    }
    const ItemDef* def = db.find(found->itemId);
    if (!def) {
        res.reason = "Vật phẩm không hợp lệ.";
        return res;
    }
    if (def->category == CAT_QUEST || def->category == CAT_SCROLL) {
        res.reason = "Không thể phân giải vật phẩm nhiệm vụ hoặc bí kíp.";
        return res;
    }
    if (def->category != CAT_EQUIPMENT) {
        res.reason = "Chỉ có thể phân giải trang bị.";
        return res;
    }
    if (found->locked) {
        res.reason = "Trang bị đang bị khóa.";
        return res;
    }

    int32_t stones = 0, xu = 0;
    previewSalvage(*def, *found, stones, xu);

    if (!inv.removeByUid(uid, 1)) {
        res.reason = "Không thể xóa vật phẩm khỏi túi.";
        return res;
    }

    inv.addItem(db, "mat_blood_stone", stones, 0, false, true);
    inOutMoney += xu;
    res.succeeded = true;
    res.stonesGained = stones;
    res.xuGained = xu;
    res.reason = "Phân giải thành công.";
    return res;
}

} // namespace ns3exp
