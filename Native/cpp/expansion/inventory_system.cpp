#include "inventory_system.hpp"
#include <algorithm>

namespace ns3exp {

void InventorySystem::clear() {
    items_.clear();
    pending_.clear();
    nextUid_ = 1001;
}

int32_t InventorySystem::addItem(const ItemDatabase& db, const std::string& itemId, int32_t qty,
                                 int32_t enhanceLevel, bool forceLock, bool allowPending) {
    if (qty <= 0) return 0;
    const ItemDef* def = db.find(itemId);
    if (!def) return 0;

    int32_t remaining = qty;
    int32_t addedDirect = 0;

    if (def->stackable) {
        // Fill existing stacks first
        for (auto& it : items_) {
            if (it.itemId == itemId && it.qty < def->maxStack) {
                int32_t space = def->maxStack - it.qty;
                int32_t take = std::min(space, remaining);
                it.qty += take;
                it.isNew = true;
                remaining -= take;
                addedDirect += take;
                if (remaining <= 0) break;
            }
        }
        // Allocate new stacks if needed
        while (remaining > 0 && static_cast<int32_t>(items_.size()) < MAX_SLOTS) {
            int32_t take = std::min(def->maxStack, remaining);
            InventoryItem ni;
            ni.uid = allocUid();
            ni.itemId = itemId;
            ni.qty = take;
            ni.enhanceLevel = 0;
            ni.locked = forceLock || def->defaultLocked;
            ni.isNew = true;
            items_.push_back(ni);
            remaining -= take;
            addedDirect += take;
        }
    } else {
        const bool isQuestBypass = (def->category == CAT_QUEST);
        while (remaining > 0 && (isQuestBypass || static_cast<int32_t>(items_.size()) < MAX_SLOTS)) {
            InventoryItem ni;
            ni.uid = allocUid();
            ni.itemId = itemId;
            ni.qty = 1;
            ni.enhanceLevel = std::clamp(enhanceLevel, 0, 10);
            ni.locked = forceLock || def->defaultLocked;
            ni.isNew = true;
            items_.push_back(ni);
            remaining--;
            addedDirect++;
        }
    }

    if (remaining > 0 && allowPending) {
        // Queue overflow so rewards are NEVER lost!
        bool merged = false;
        if (def->stackable) {
            for (auto& p : pending_) {
                if (p.itemId == itemId) {
                    p.qty += remaining;
                    merged = true;
                    break;
                }
            }
        }
        if (!merged) {
            PendingReward pr;
            pr.itemId = itemId;
            pr.qty = remaining;
            pr.enhanceLevel = std::clamp(enhanceLevel, 0, 10);
            pending_.push_back(pr);
        }
    }
    return addedDirect;
}

bool InventorySystem::insertExistingItem(const InventoryItem& item, bool allowOverflow) {
    if (!allowOverflow && static_cast<int32_t>(items_.size()) >= MAX_SLOTS) return false;
    InventoryItem copy = item;
    if (copy.uid <= 0) copy.uid = allocUid();
    else if (copy.uid >= nextUid_) nextUid_ = copy.uid + 1;
    items_.push_back(copy);
    return true;
}

bool InventorySystem::removeByUid(int32_t uid, int32_t qty) {
    if (qty <= 0) return false;
    for (auto it = items_.begin(); it != items_.end(); ++it) {
        if (it->uid == uid) {
            if (it->qty < qty) return false;
            it->qty -= qty;
            if (it->qty <= 0) items_.erase(it);
            return true;
        }
    }
    return false;
}

bool InventorySystem::consumeById(const std::string& itemId, int32_t qty) {
    if (qty <= 0) return false;
    if (countById(itemId) < qty) return false;
    int32_t rem = qty;
    for (auto it = items_.begin(); it != items_.end() && rem > 0; ) {
        if (it->itemId == itemId) {
            int32_t take = std::min(it->qty, rem);
            it->qty -= take;
            rem -= take;
            if (it->qty <= 0) {
                it = items_.erase(it);
                continue;
            }
        }
        ++it;
    }
    return true;
}

int32_t InventorySystem::countById(const std::string& itemId) const {
    int32_t total = 0;
    for (const auto& it : items_) {
        if (it.itemId == itemId) total += it.qty;
    }
    return total;
}

InventoryItem* InventorySystem::findByUid(int32_t uid) {
    for (auto& it : items_) {
        if (it.uid == uid) return &it;
    }
    return nullptr;
}

const InventoryItem* InventorySystem::findByUid(int32_t uid) const {
    for (const auto& it : items_) {
        if (it.uid == uid) return &it;
    }
    return nullptr;
}

bool InventorySystem::toggleLock(const ItemDatabase& db, int32_t uid) {
    InventoryItem* it = findByUid(uid);
    if (!it) return false;
    const ItemDef* def = db.find(it->itemId);
    if (def && def->category == CAT_QUEST) {
        it->locked = true;
        return false; // Quest items are permanently locked
    }
    it->locked = !it->locked;
    return true;
}

void InventorySystem::markAllSeen() {
    for (auto& it : items_) it.isNew = false;
}

void InventorySystem::sortItems(const ItemDatabase& db) {
    std::stable_sort(items_.begin(), items_.end(), [&](const InventoryItem& a, const InventoryItem& b) {
        const ItemDef* da = db.find(a.itemId);
        const ItemDef* dbDef = db.find(b.itemId);
        int32_t ca = da ? da->category : 99;
        int32_t cb = dbDef ? dbDef->category : 99;
        if (ca != cb) return ca < cb;
        int32_t ra = da ? da->rarity : 0;
        int32_t rb = dbDef ? dbDef->rarity : 0;
        if (ra != rb) return ra > rb;
        if (a.enhanceLevel != b.enhanceLevel) return a.enhanceLevel > b.enhanceLevel;
        return a.itemId < b.itemId;
    });
}

int32_t InventorySystem::claimPendingRewards(const ItemDatabase& db) {
    if (pending_.empty()) return 0;
    int32_t claimedCount = 0;
    std::vector<PendingReward> stillPending;
    for (const auto& pr : pending_) {
        int32_t added = addItem(db, pr.itemId, pr.qty, pr.enhanceLevel, false, false);
        claimedCount += added;
        if (added < pr.qty) {
            PendingReward rem = pr;
            rem.qty = pr.qty - added;
            stillPending.push_back(rem);
        }
    }
    pending_ = std::move(stillPending);
    return claimedCount;
}

} // namespace ns3exp
