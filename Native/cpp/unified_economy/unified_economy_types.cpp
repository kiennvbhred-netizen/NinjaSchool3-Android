#include "unified_economy_types.hpp"
#include <algorithm>

namespace ns3economy {

void UnifiedEconomyState::initDefaultSwords(const std::string& jid) {
    static const char* kSwordIds[kSword40dCount] = {
        "weapon_katana",
        "weapon_phong_kiem",
        "weapon_han_bang_kiem",
        "weapon_hoa_long_kiem",
        "weapon_loi_thien_kiem",
        "weapon_huyet_nguyet_kiem"
    };
    for (int32_t i = 0; i < kSword40dCount; ++i) {
        swords[static_cast<size_t>(i)].swordId = kSwordIds[i];
        swords[static_cast<size_t>(i)].swordIndex = i;
        swords[static_cast<size_t>(i)].owned = (i == 0); // starter katana only
        swords[static_cast<size_t>(i)].acquiredSource = (i == 0) ? "STARTER" : "";
        swords[static_cast<size_t>(i)].ownerJourneyId = jid;
    }
}

bool UnifiedEconomyState::hasAppliedTx(const std::string& txId) const {
    return std::find(appliedTxIds.begin(), appliedTxIds.end(), txId) != appliedTxIds.end();
}

bool UnifiedEconomyState::hasClaimedReward(const std::string& rewardId) const {
    return std::find(claimedRewardIds.begin(), claimedRewardIds.end(), rewardId) != claimedRewardIds.end();
}

int32_t UnifiedEconomyState::countItemInPockets(const std::string& itemId) const {
    int64_t total = 0;
    for (const auto& e : mainBag) {
        if (e.itemId == itemId) total += e.qty;
    }
    for (const auto& e : overflowPocket) {
        if (e.itemId == itemId) total += e.qty;
    }
    for (const auto& e : questPocket) {
        if (e.itemId == itemId) total += e.qty;
    }
    if (total > std::numeric_limits<int32_t>::max()) {
        return std::numeric_limits<int32_t>::max();
    }
    return static_cast<int32_t>(total);
}

int32_t UnifiedEconomyState::countTotalHpPotions() const {
    return countItemInPockets("ns3_pot_hp_small") +
           countItemInPockets("ns3_pot_hp_medium") +
           countItemInPockets("ns3_pot_hp_large") +
           countItemInPockets("pot_hp_small") +
           countItemInPockets("pot_hp_large");
}

int32_t UnifiedEconomyState::countTotalMpPotions() const {
    return countItemInPockets("ns3_pot_mp_small") +
           countItemInPockets("ns3_pot_mp_medium") +
           countItemInPockets("ns3_pot_mp_large") +
           countItemInPockets("pot_mp_small") +
           countItemInPockets("pot_mp_large");
}

std::string UnifiedEconomyState::selectQuickPotionId(bool isHp, const std::string& preferredId) const {
    if (!preferredId.empty() && countItemInPockets(preferredId) > 0) {
        return preferredId;
    }
    static const char* kHpOrder[5] = {
        "ns3_pot_hp_small", "pot_hp_small", "ns3_pot_hp_medium", "pot_hp_large", "ns3_pot_hp_large"
    };
    static const char* kMpOrder[5] = {
        "ns3_pot_mp_small", "pot_mp_small", "ns3_pot_mp_medium", "pot_mp_large", "ns3_pot_mp_large"
    };
    const char* const* arr = isHp ? kHpOrder : kMpOrder;
    for (int i = 0; i < 5; ++i) {
        if (countItemInPockets(arr[i]) > 0) return arr[i];
    }
    return "";
}

bool safeAddI64(int64_t a, int64_t b, int64_t maxVal, int64_t& out) {
    if (a < 0 || b < 0) return false;
    if (a > maxVal || b > maxVal) return false;
    if (b > maxVal - a) return false;
    out = a + b;
    return true;
}

bool safeSubI64(int64_t a, int64_t b, int64_t& out) {
    if (a < 0 || b < 0) return false;
    if (b > a) return false;
    out = a - b;
    return true;
}

bool safeMulI64(int64_t a, int64_t b, int64_t maxVal, int64_t& out) {
    if (a < 0 || b < 0) return false;
    if (a == 0 || b == 0) {
        out = 0;
        return true;
    }
    if (a > maxVal / b) return false;
    out = a * b;
    return true;
}

const char* errorCodeName(EconomyErrorCode code) {
    switch (code) {
        case EconomyErrorCode::OK: return "OK";
        case EconomyErrorCode::FEATURE_DISABLED: return "FEATURE_DISABLED";
        case EconomyErrorCode::RECOVERY_BLOCKED: return "RECOVERY_BLOCKED";
        case EconomyErrorCode::JOURNEY_MISMATCH: return "JOURNEY_MISMATCH";
        case EconomyErrorCode::INVALID_TX_ID: return "INVALID_TX_ID";
        case EconomyErrorCode::DUPLICATE_TX_ID: return "DUPLICATE_TX_ID";
        case EconomyErrorCode::INSUFFICIENT_XU: return "INSUFFICIENT_XU";
        case EconomyErrorCode::INSUFFICIENT_BLOOD_STONE: return "INSUFFICIENT_BLOOD_STONE";
        case EconomyErrorCode::NEGATIVE_OR_OVERFLOW: return "NEGATIVE_OR_OVERFLOW";
        case EconomyErrorCode::BAG_FULL: return "BAG_FULL";
        case EconomyErrorCode::QUEST_ITEM_PROTECTED: return "QUEST_ITEM_PROTECTED";
        case EconomyErrorCode::ARBITRAGE_BLOCKED: return "ARBITRAGE_BLOCKED";
        case EconomyErrorCode::INVALID_ITEM: return "INVALID_ITEM";
        case EconomyErrorCode::SWORD_ALREADY_OWNED: return "SWORD_ALREADY_OWNED";
        case EconomyErrorCode::SWORD_NOT_EARNED: return "SWORD_NOT_EARNED";
        case EconomyErrorCode::ENHANCE_MAX_LEVEL: return "ENHANCE_MAX_LEVEL";
        case EconomyErrorCode::STORAGE_WRITE_FAILED: return "STORAGE_WRITE_FAILED";
        case EconomyErrorCode::ROLLBACK_FAILED_LOCKED: return "ROLLBACK_FAILED_LOCKED";
        case EconomyErrorCode::CONFLICT_REQUIRES_RESOLUTION: return "CONFLICT_REQUIRES_RESOLUTION";
        case EconomyErrorCode::REAL_MONEY_DISABLED: return "REAL_MONEY_DISABLED";
        case EconomyErrorCode::INVALID_RMS_SIZE: return "INVALID_RMS_SIZE";
        case EconomyErrorCode::ITEM_NOT_FOUND: return "ITEM_NOT_FOUND";
        case EconomyErrorCode::ALREADY_FULL: return "ALREADY_FULL";
    }
    return "UNKNOWN";
}

const char* classificationName(ItemClassification cls) {
    switch (cls) {
        case ItemClassification::DIRECT_SHARED: return "DIRECT_SHARED";
        case ItemClassification::VERIFIED_CONVERSION: return "VERIFIED_CONVERSION";
        case ItemClassification::ORIGINAL_ONLY: return "ORIGINAL_ONLY";
        case ItemClassification::HD_ONLY: return "HD_ONLY";
        case ItemClassification::QUEST_UNIQUE: return "QUEST_UNIQUE";
        case ItemClassification::INSUFFICIENT_EVIDENCE: return "INSUFFICIENT_EVIDENCE";
    }
    return "INSUFFICIENT_EVIDENCE";
}

} // namespace ns3economy
