#pragma once

#include "item_database.hpp"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ns3exp {

struct InventoryItem {
    int32_t uid = 0;
    std::string itemId;
    int32_t qty = 1;
    int32_t enhanceLevel = 0;
    bool locked = false;
    bool isNew = true;
    int32_t investedStones = 0;
};

struct PendingReward {
    std::string itemId;
    int32_t qty = 1;
    int32_t enhanceLevel = 0;
};

class InventorySystem {
public:
    static constexpr int32_t MAX_SLOTS = 40;

    void clear();
    int32_t allocUid() { return nextUid_++; }

    // Returns quantity actually added directly to bag (rest goes to pendingRewards if allowPending)
    int32_t addItem(const ItemDatabase& db, const std::string& itemId, int32_t qty = 1,
                    int32_t enhanceLevel = 0, bool forceLock = false, bool allowPending = true);

    bool insertExistingItem(const InventoryItem& item, bool allowOverflow = false);
    bool removeByUid(int32_t uid, int32_t qty = 1);
    bool consumeById(const std::string& itemId, int32_t qty);
    int32_t countById(const std::string& itemId) const;
    bool hasItem(const std::string& itemId) const { return countById(itemId) > 0; }

    InventoryItem* findByUid(int32_t uid);
    const InventoryItem* findByUid(int32_t uid) const;

    bool toggleLock(const ItemDatabase& db, int32_t uid);
    void markAllSeen();
    void sortItems(const ItemDatabase& db);

    int32_t claimPendingRewards(const ItemDatabase& db);

    int32_t usedSlots() const { return static_cast<int32_t>(items_.size()); }
    int32_t freeSlots() const { return MAX_SLOTS - usedSlots(); }
    bool isFull() const { return usedSlots() >= MAX_SLOTS; }

    const std::vector<InventoryItem>& items() const { return items_; }
    std::vector<InventoryItem>& itemsMutable() { return items_; }
    const std::vector<PendingReward>& pendingRewards() const { return pending_; }
    std::vector<PendingReward>& pendingRewardsMutable() { return pending_; }
    int32_t nextUid() const { return nextUid_; }
    void setNextUid(int32_t v) { if (v > nextUid_) nextUid_ = v; }

private:
    std::vector<InventoryItem> items_;
    std::vector<PendingReward> pending_;
    int32_t nextUid_ = 1001;
};

} // namespace ns3exp
