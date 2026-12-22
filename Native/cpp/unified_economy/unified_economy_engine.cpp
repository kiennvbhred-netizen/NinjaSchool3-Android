#include "unified_economy_engine.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>
#include <cstdlib>

namespace ns3economy {

namespace {
void recordResourceDelta(ns3unified::ResourceSyncLedger& ledger,
                         const std::string& txId,
                         const std::string& resourceKey,
                         int64_t delta,
                         const std::string& sourceWorld) {
    ns3unified::ResourceSyncEntry e;
    e.txId = txId;
    e.resourceKey = resourceKey;
    e.sourceWorld = sourceWorld;
    e.deltaOrValue = delta;
    e.isAbsoluteSnapshot = false;
    e.verified = true;
    ledger.record(e);
}

ns3unified::RewardLedgerKey makeRewardKey(const std::string& journeyId, const std::string& rewardId) {
    ns3unified::RewardLedgerKey k;
    k.world = "EXPANSION_HD";
    k.characterKey = journeyId;
    k.eventType = "UNIFIED_REWARD";
    k.stableId = rewardId;
    return k;
}
} // namespace


UnifiedEconomyEngine::UnifiedEconomyEngine(const std::string& saveRootDir)
    : storage_(saveRootDir) {}

ns3unified::RecoveryReport UnifiedEconomyEngine::startupRecoverAndLoad(
    ns3unified::FaultInjectionPoint fault) {
    bool loaded = false;
    UnifiedEconomyState diskState;
    auto rep = storage_.recoverAndLoad(diskState, loaded, fault);
    if (!rep.recoveredCleanly || rep.recoveryBlockedWrites) {
        state_.recoveryLocked = true;
        return rep;
    }
    if (loaded) {
        state_ = std::move(diskState);
        state_.recoveryLocked = false;
    }
    return rep;
}

EconomyOpResult UnifiedEconomyEngine::checkWritePreconditions(const std::string& txId,
                                                              const std::string& journeyId) const {
    EconomyOpResult r;
    if (!g_unified_economy_enabled) {
        r.code = EconomyErrorCode::FEATURE_DISABLED;
        r.message = "Unified Economy 4.0H is OFF";
        return r;
    }
    if (isRecoveryLocked()) {
        r.code = EconomyErrorCode::RECOVERY_BLOCKED;
        r.message = "Writes blocked: B3 recovery is locked";
        return r;
    }
    if (txId.empty()) {
        r.code = EconomyErrorCode::INVALID_TX_ID;
        r.message = "Empty transactionId";
        return r;
    }
    if (journeyId.empty()) {
        r.code = EconomyErrorCode::JOURNEY_MISMATCH;
        r.message = "Empty journeyId";
        return r;
    }
    if (!state_.journeyId.empty() && state_.journeyId != journeyId) {
        r.code = EconomyErrorCode::JOURNEY_MISMATCH;
        r.message = "Journey ID mismatch: cross-journey access blocked";
        return r;
    }
    if (state_.hasAppliedTx(txId)) {
        r.ok = true;
        r.idempotentDuplicate = true;
        r.code = EconomyErrorCode::DUPLICATE_TX_ID;
        r.message = "Duplicate transactionId ignored idempotently";
        r.committedGeneration = state_.generation;
        r.newXuBalance = state_.xuBalance;
        r.newBloodStoneBalance = state_.bloodStoneBalance;
        return r;
    }
    r.ok = true;
    r.code = EconomyErrorCode::OK;
    return r;
}

EconomyOpResult UnifiedEconomyEngine::commitCandidate(UnifiedEconomyState& candidate,
                                                      const std::string& txId,
                                                      ns3unified::FaultInjectionPoint fault) {
    EconomyOpResult res;
    candidate.appliedTxIds.push_back(txId);
    auto txRes = storage_.commitAtomic(candidate, txId, {}, fault);
    if (!txRes.success) {
        if (!txRes.rolledBack) {
            state_.recoveryLocked = true;
            res.code = EconomyErrorCode::ROLLBACK_FAILED_LOCKED;
            res.message = "Commit & rollback failed; economy locked: " + txRes.errorMessage;
        } else {
            res.code = EconomyErrorCode::STORAGE_WRITE_FAILED;
            res.message = "Commit failed and rolled back cleanly: " + txRes.errorMessage;
        }
        res.newXuBalance = state_.xuBalance;
        res.newBloodStoneBalance = state_.bloodStoneBalance;
        return res;
    }
    candidate.generation = txRes.committedGeneration;
    state_ = std::move(candidate);
    res.ok = true;
    res.code = EconomyErrorCode::OK;
    res.committedGeneration = state_.generation;
    res.newXuBalance = state_.xuBalance;
    res.newBloodStoneBalance = state_.bloodStoneBalance;
    return res;
}

void UnifiedEconomyEngine::syncBloodStoneItemMirror(UnifiedEconomyState& st) {
    // Keep mat_blood_stone item stack in sync with bloodStoneBalance
    int64_t totalInBag = 0;
    for (const auto& e : st.mainBag) {
        if (e.itemId == "mat_blood_stone") totalInBag += e.qty;
    }
    for (const auto& e : st.overflowPocket) {
        if (e.itemId == "mat_blood_stone") totalInBag += e.qty;
    }
    if (totalInBag == st.bloodStoneBalance) return;
    // Remove old stacks and rebuild cleanly
    st.mainBag.erase(std::remove_if(st.mainBag.begin(), st.mainBag.end(),
                                    [](const UnifiedItemEntry& e) { return e.itemId == "mat_blood_stone"; }),
                     st.mainBag.end());
    st.overflowPocket.erase(std::remove_if(st.overflowPocket.begin(), st.overflowPocket.end(),
                                           [](const UnifiedItemEntry& e) { return e.itemId == "mat_blood_stone"; }),
                            st.overflowPocket.end());
    int64_t rem = st.bloodStoneBalance;
    while (rem > 0) {
        int32_t take = static_cast<int32_t>(std::min<int64_t>(999, rem));
        UnifiedItemEntry e;
        e.uid = st.nextUid++;
        e.itemId = "mat_blood_stone";
        e.qty = take;
        e.ownerJourneyId = st.journeyId;
        e.provenance = "BLOOD_STONE_LEDGER";
        if (static_cast<int32_t>(st.mainBag.size()) < kHdMainBagSlots) {
            e.pocket = ItemPocket::MAIN_BAG;
            st.mainBag.push_back(std::move(e));
        } else {
            e.pocket = ItemPocket::OVERFLOW_POCKET;
            st.overflowPocket.push_back(std::move(e));
        }
        rem -= take;
    }
}

bool UnifiedEconomyEngine::addItemToBagInternal(UnifiedEconomyState& st,
                                                const std::string& itemId,
                                                int32_t qty,
                                                int32_t enhanceLevel,
                                                const std::string& provenance,
                                                const std::string& unmappedRawPayload,
                                                bool allowPendingQueue,
                                                const std::string& rewardIdForPending,
                                                int32_t& outQueuedPending) {
    if (qty <= 0) return false;
    const auto& cat = UnifiedEconomyCatalog::instance();
    const ItemCatalogEntry* def = cat.find(itemId);

    // 1. Quest / Unique items always route to dedicated Quest Pocket (never lost, never blocked by 40-slot bag)
    if (cat.isProtectedQuestOrUnique(itemId) && (!def || !def->isEquipment)) {
        for (const auto& q : st.questPocket) {
            if (q.itemId == itemId) return true; // unique quest item already owned, no duplicate
        }
        UnifiedItemEntry e;
        e.uid = st.nextUid++;
        e.itemId = itemId;
        e.qty = 1;
        e.locked = true;
        e.ownerJourneyId = st.journeyId;
        e.pocket = ItemPocket::QUEST_POCKET;
        e.provenance = provenance;
        e.unmappedRawPayload = unmappedRawPayload;
        st.questPocket.push_back(std::move(e));
        return true;
    }

    // 2. Stackable vs non-stackable
    bool stackable = def ? def->stackable : true;
    int32_t maxStack = def ? def->maxStack : 99;
    bool defaultLocked = def ? def->protectedQuestOrUnique : false;

    int32_t remaining = qty;
    if (stackable) {
        for (auto& e : st.mainBag) {
            if (e.itemId == itemId && e.qty < maxStack && e.ownerJourneyId == st.journeyId) {
                int32_t space = maxStack - e.qty;
                int32_t take = std::min(space, remaining);
                e.qty += take;
                remaining -= take;
                if (remaining == 0) break;
            }
        }
        while (remaining > 0 && static_cast<int32_t>(st.mainBag.size()) < kHdMainBagSlots) {
            int32_t take = std::min(maxStack, remaining);
            UnifiedItemEntry e;
            e.uid = st.nextUid++;
            e.itemId = itemId;
            e.qty = take;
            e.locked = defaultLocked;
            e.ownerJourneyId = st.journeyId;
            e.pocket = ItemPocket::MAIN_BAG;
            e.provenance = provenance;
            e.unmappedRawPayload = unmappedRawPayload;
            st.mainBag.push_back(std::move(e));
            remaining -= take;
        }
    } else {
        while (remaining > 0 && static_cast<int32_t>(st.mainBag.size()) < kHdMainBagSlots) {
            UnifiedItemEntry e;
            e.uid = st.nextUid++;
            e.itemId = itemId;
            e.qty = 1;
            e.enhanceLevel = std::clamp(enhanceLevel, 0, kMaxEnhanceLevel);
            e.locked = defaultLocked;
            e.ownerJourneyId = st.journeyId;
            e.pocket = ItemPocket::MAIN_BAG;
            e.provenance = provenance;
            e.unmappedRawPayload = unmappedRawPayload;
            st.mainBag.push_back(std::move(e));
            remaining--;
        }
    }

    if (remaining > 0) {
        if (!allowPendingQueue) {
            return false; // Shop purchase MUST fail when bag is full; pending queue cannot bypass bag limit!
        }
        PendingRewardEntry pr;
        pr.rewardId = rewardIdForPending;
        pr.sourceTag = provenance;
        pr.itemId = itemId;
        pr.qty = remaining;
        pr.enhanceLevel = std::clamp(enhanceLevel, 0, kMaxEnhanceLevel);
        pr.ownerJourneyId = st.journeyId;
        pr.claimed = false;
        st.pendingRewards.push_back(std::move(pr));
        outQueuedPending += remaining;
    }
    return true;
}

bool UnifiedEconomyEngine::removeItemByIdOrUid(UnifiedEconomyState& st,
                                               const std::string& itemIdOrUid,
                                               int32_t qty,
                                               const std::string& expectedJourneyId,
                                               std::string& outResolvedItemId,
                                               EconomyErrorCode& outErr) {
    if (qty <= 0) {
        outErr = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        return false;
    }
    // Try UID first if numeric
    bool isNumeric = !itemIdOrUid.empty() &&
                     std::all_of(itemIdOrUid.begin(), itemIdOrUid.end(),
                                 [](unsigned char ch) { return std::isdigit(ch) != 0; });
    if (isNumeric) {
        int64_t targetUid = std::stoll(itemIdOrUid);
        auto tryEraseUid = [&](std::vector<UnifiedItemEntry>& vec) -> int {
            for (auto it = vec.begin(); it != vec.end(); ++it) {
                if (it->uid == targetUid) {
                    if (!it->ownerJourneyId.empty() && it->ownerJourneyId != expectedJourneyId) {
                        outErr = EconomyErrorCode::JOURNEY_MISMATCH;
                        return -1;
                    }
                    if (it->locked || UnifiedEconomyCatalog::instance().isProtectedQuestOrUnique(it->itemId)) {
                        outErr = EconomyErrorCode::QUEST_ITEM_PROTECTED;
                        return -1;
                    }
                    if (it->qty < qty) {
                        outErr = EconomyErrorCode::ITEM_NOT_FOUND;
                        return -1;
                    }
                    outResolvedItemId = it->itemId;
                    it->qty -= qty;
                    if (it->qty == 0) vec.erase(it);
                    return 1;
                }
            }
            return 0;
        };
        int r1 = tryEraseUid(st.mainBag);
        if (r1 != 0) return r1 > 0;
        int r2 = tryEraseUid(st.overflowPocket);
        if (r2 != 0) return r2 > 0;
        // Check questPocket to return QUEST_ITEM_PROTECTED explicitly
        for (const auto& q : st.questPocket) {
            if (q.uid == targetUid) {
                outErr = EconomyErrorCode::QUEST_ITEM_PROTECTED;
                return false;
            }
        }
        outErr = EconomyErrorCode::ITEM_NOT_FOUND;
        return false;
    }

    // Remove by canonical itemId
    if (UnifiedEconomyCatalog::instance().isProtectedQuestOrUnique(itemIdOrUid)) {
        outErr = EconomyErrorCode::QUEST_ITEM_PROTECTED;
        return false;
    }
    int64_t available = 0;
    for (const auto& e : st.mainBag) {
        if (e.itemId == itemIdOrUid && e.ownerJourneyId == expectedJourneyId) available += e.qty;
    }
    for (const auto& e : st.overflowPocket) {
        if (e.itemId == itemIdOrUid && e.ownerJourneyId == expectedJourneyId) available += e.qty;
    }
    if (available < qty) {
        outErr = EconomyErrorCode::ITEM_NOT_FOUND;
        return false;
    }
    int32_t rem = qty;
    auto drain = [&](std::vector<UnifiedItemEntry>& vec) {
        for (auto it = vec.begin(); it != vec.end() && rem > 0;) {
            if (it->itemId == itemIdOrUid && it->ownerJourneyId == expectedJourneyId) {
                int32_t take = std::min(it->qty, rem);
                it->qty -= take;
                rem -= take;
                if (it->qty == 0) {
                    it = vec.erase(it);
                    continue;
                }
            }
            ++it;
        }
    };
    drain(st.mainBag);
    drain(st.overflowPocket);
    outResolvedItemId = itemIdOrUid;
    return rem == 0;
}

EconomyOpResult UnifiedEconomyEngine::bindOrInitializeJourney(
    const std::string& journeyId,
    const std::string& txId,
    int64_t initialXu,
    ns3unified::FaultInjectionPoint fault) {
    EconomyOpResult r;
    if (!g_unified_economy_enabled) {
        r.code = EconomyErrorCode::FEATURE_DISABLED;
        r.message = "Unified Economy 4.0H is OFF";
        return r;
    }
    if (isRecoveryLocked()) {
        r.code = EconomyErrorCode::RECOVERY_BLOCKED;
        r.message = "Writes blocked: recovery locked";
        return r;
    }
    if (journeyId.empty() || txId.empty()) {
        r.code = EconomyErrorCode::JOURNEY_MISMATCH;
        r.message = "journeyId and txId required";
        return r;
    }
    if (initialXu < 0 || initialXu > kMaxXuBalance) {
        r.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        r.message = "Invalid initial Xu";
        return r;
    }
    if (state_.journeyId == journeyId && state_.hasAppliedTx(txId)) {
        r.ok = true;
        r.idempotentDuplicate = true;
        r.code = EconomyErrorCode::DUPLICATE_TX_ID;
        r.committedGeneration = state_.generation;
        r.newXuBalance = state_.xuBalance;
        return r;
    }
    if (state_.journeyId == journeyId) {
        r.ok = true;
        r.code = EconomyErrorCode::OK;
        r.committedGeneration = state_.generation;
        r.newXuBalance = state_.xuBalance;
        return r;
    }
    UnifiedEconomyState next;
    next.journeyId = journeyId;
    next.xuBalance = initialXu;
    next.bloodStoneBalance = 0;
    next.initDefaultSwords(journeyId);
    if (initialXu > 0) {
        recordResourceDelta(next.resourceLedger, txId + ":init_xu", "xu", initialXu, "JOURNEY_INIT");
    }
    return commitCandidate(next, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::buyItem(
    const std::string& txId,
    const std::string& journeyId,
    WorldOrigin /*shopWorld*/,
    const std::string& itemId,
    int32_t qty,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (qty <= 0) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Quantity must be positive";
        return res;
    }
    const auto& cat = UnifiedEconomyCatalog::instance();
    const ItemCatalogEntry* def = cat.find(itemId);
    if (!def || def->buyPriceXu <= 0) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Item not purchasable";
        return res;
    }

    // 4.0D elemental sword shop limit: at most 1 per journey, never duplicate
    if (def->sword40dIndex >= 0) {
        if (qty != 1) {
            res.code = EconomyErrorCode::SWORD_ALREADY_OWNED;
            res.message = "4.0D sword shop limit is 1 per journey";
            return res;
        }
        if (state_.swords[static_cast<size_t>(def->sword40dIndex)].owned) {
            res.code = EconomyErrorCode::SWORD_ALREADY_OWNED;
            res.message = "Sword already owned in this journey";
            return res;
        }
    }

    int64_t totalCost = 0;
    if (!safeMulI64(def->buyPriceXu, qty, kMaxXuBalance, totalCost)) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Cost overflow";
        return res;
    }
    int64_t nextXu = 0;
    if (!safeSubI64(state_.xuBalance, totalCost, nextXu)) {
        res.code = EconomyErrorCode::INSUFFICIENT_XU;
        res.message = "Insufficient Xu";
        return res;
    }

    UnifiedEconomyState cand = state_;
    cand.xuBalance = nextXu;
    recordResourceDelta(cand.resourceLedger, txId + ":xu", "xu", -totalCost, "SHOP_BUY:" + itemId);

    if (def->sword40dIndex >= 0) {
        auto& sw = cand.swords[static_cast<size_t>(def->sword40dIndex)];
        sw.owned = true;
        sw.acquiredSource = "SHOP_BUY";
        sw.ownerJourneyId = journeyId;
    } else if (cat.isBloodStone(itemId)) {
        int64_t nextBs = 0;
        if (!safeAddI64(cand.bloodStoneBalance, qty, kMaxXuBalance, nextBs)) {
            res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
            res.message = "BloodStone overflow";
            return res;
        }
        cand.bloodStoneBalance = nextBs;
        recordResourceDelta(cand.resourceLedger, txId + ":bs", "mat_blood_stone", qty, "SHOP_BUY");
        syncBloodStoneItemMirror(cand);
    } else {
        int32_t queued = 0;
        // allowPendingQueue = false -> pending queue NEVER bypasses bag limit in shop!
        if (!addItemToBagInternal(cand, itemId, qty, 0, "SHOP_BUY", "", false, "", queued)) {
            res.code = EconomyErrorCode::BAG_FULL;
            res.message = "Bag full: shop purchase rejected (pending queue cannot bypass bag limit)";
            return res;
        }
    }

    res = commitCandidate(cand, txId, fault);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    if (res.ok && !res.idempotentDuplicate) {
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SHOP_BUY_SELL, 1, qty, 0, 0);
    }
#endif
    return res;
}

EconomyOpResult UnifiedEconomyEngine::sellItem(
    const std::string& txId,
    const std::string& journeyId,
    WorldOrigin /*shopWorld*/,
    const std::string& itemIdOrUid,
    int32_t qty,
    int64_t overrideSellPriceXu,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (qty <= 0) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Quantity must be positive";
        return res;
    }

    UnifiedEconomyState cand = state_;
    std::string resolvedItemId;
    EconomyErrorCode rmErr = EconomyErrorCode::OK;
    if (!removeItemByIdOrUid(cand, itemIdOrUid, qty, journeyId, resolvedItemId, rmErr)) {
        res.code = rmErr;
        res.message = std::string("Sell rejected: ") + errorCodeName(rmErr);
        return res;
    }

    const auto& cat = UnifiedEconomyCatalog::instance();
    const ItemCatalogEntry* def = cat.find(resolvedItemId);
    if (!def || !def->sellable || def->protectedQuestOrUnique) {
        res.code = EconomyErrorCode::QUEST_ITEM_PROTECTED;
        res.message = "Item cannot be sold";
        return res;
    }

    int64_t unitPrice = (overrideSellPriceXu >= 0) ? overrideSellPriceXu : def->sellPriceXu;
    if (!cat.validateNoCrossWorldArbitrage(resolvedItemId, unitPrice)) {
        res.code = EconomyErrorCode::ARBITRAGE_BLOCKED;
        res.message = "Cross-world arbitrage detected and blocked (sell >= min buy)";
        return res;
    }

    int64_t totalGain = 0;
    if (!safeMulI64(unitPrice, qty, kMaxXuBalance, totalGain)) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Sell total overflow";
        return res;
    }
    int64_t nextXu = 0;
    if (!safeAddI64(cand.xuBalance, totalGain, kMaxXuBalance, nextXu)) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Xu balance overflow";
        return res;
    }

    if (cat.isBloodStone(resolvedItemId)) {
        int64_t nextBs = 0;
        if (!safeSubI64(cand.bloodStoneBalance, qty, nextBs)) {
            res.code = EconomyErrorCode::INSUFFICIENT_BLOOD_STONE;
            res.message = "Insufficient BloodStone";
            return res;
        }
        cand.bloodStoneBalance = nextBs;
        recordResourceDelta(cand.resourceLedger, txId + ":bs", "mat_blood_stone", -qty, "SHOP_SELL");
    }

    cand.xuBalance = nextXu;
    recordResourceDelta(cand.resourceLedger, txId + ":xu", "xu", totalGain, "SHOP_SELL:" + resolvedItemId);
    res = commitCandidate(cand, txId, fault);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    if (res.ok && !res.idempotentDuplicate) {
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SHOP_BUY_SELL, 0, qty, 0, 0);
    }
#endif
    return res;
}

EconomyOpResult UnifiedEconomyEngine::usePotion(
    const std::string& txId,
    const std::string& journeyId,
    const std::string& potionId,
    int32_t& inOutHp,
    int32_t maxHp,
    int32_t& inOutMp,
    int32_t maxMp,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    const auto& cat = UnifiedEconomyCatalog::instance();
    std::string targetId = potionId;
    if (targetId == "AUTO_HP") {
        targetId = state_.selectQuickPotionId(true);
        if (targetId.empty()) {
            res.code = EconomyErrorCode::ITEM_NOT_FOUND;
            res.message = "Hết bình HP trong túi đồ";
            return res;
        }
    } else if (targetId == "AUTO_MP") {
        targetId = state_.selectQuickPotionId(false);
        if (targetId.empty()) {
            res.code = EconomyErrorCode::ITEM_NOT_FOUND;
            res.message = "Hết bình MP trong túi đồ";
            return res;
        }
    }

    const ItemCatalogEntry* def = cat.find(targetId);
    if (!def || def->potionKind == PotionKind::NONE) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Not a valid potion tier";
        return res;
    }

    // Do NOT waste a potion when the target stat is already full
    if (def->potionKind == PotionKind::HP && inOutHp >= maxHp) {
        res.code = EconomyErrorCode::ALREADY_FULL;
        res.message = "HP đã đầy, không tiêu hao bình";
        return res;
    }
    if (def->potionKind == PotionKind::MP && inOutMp >= maxMp) {
        res.code = EconomyErrorCode::ALREADY_FULL;
        res.message = "MP đã đầy, không tiêu hao bình";
        return res;
    }

    UnifiedEconomyState cand = state_;
    std::string resolved;
    EconomyErrorCode rmErr = EconomyErrorCode::OK;
    if (!removeItemByIdOrUid(cand, targetId, 1, journeyId, resolved, rmErr)) {
        res.code = rmErr;
        res.message = "Potion not available in bag";
        return res;
    }

    recordResourceDelta(cand.resourceLedger, txId + ":pot", targetId, -1, "USE_POTION");
    res = commitCandidate(cand, txId, fault);
    if (!res.ok) return res;

    // Apply exact tier restore ONLY after durable commit succeeds; NEVER touch MP on HP potion (preserve mp == 0)
    res.consumedItemId = targetId;
    if (def->potionKind == PotionKind::HP) {
        int32_t before = inOutHp;
        inOutHp = std::min(maxHp, inOutHp + def->potionRestoreAmount);
        res.restoredAmount = inOutHp - before;
    } else if (def->potionKind == PotionKind::MP) {
        int32_t before = inOutMp;
        inOutMp = std::min(maxMp, inOutMp + def->potionRestoreAmount);
        res.restoredAmount = inOutMp - before;
    }
    return res;
}

EconomyOpResult UnifiedEconomyEngine::equipItem(
    const std::string& txId,
    const std::string& journeyId,
    int64_t uid,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    UnifiedEconomyState cand = state_;
    auto it = std::find_if(cand.mainBag.begin(), cand.mainBag.end(),
                           [uid](const UnifiedItemEntry& e) { return e.uid == uid; });
    if (it == cand.mainBag.end()) {
        res.code = EconomyErrorCode::ITEM_NOT_FOUND;
        res.message = "Equipment UID not found in bag";
        return res;
    }
    if (!it->ownerJourneyId.empty() && it->ownerJourneyId != journeyId) {
        res.code = EconomyErrorCode::JOURNEY_MISMATCH;
        res.message = "Cross-journey equipment blocked";
        return res;
    }
    const ItemCatalogEntry* def = UnifiedEconomyCatalog::instance().find(it->itemId);
    if (!def || !def->isEquipment || def->equipSlot < 0 || def->equipSlot >= kEquipmentSlotCount) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Item is not equippable";
        return res;
    }

    UnifiedItemEntry toEquip = *it;
    cand.mainBag.erase(it);

    auto& slot = cand.equipped[static_cast<size_t>(def->equipSlot)];
    if (slot.occupied) {
        UnifiedItemEntry prev;
        prev.uid = slot.uid;
        prev.itemId = slot.itemId;
        prev.qty = 1;
        prev.enhanceLevel = slot.enhanceLevel;
        prev.investedStones = slot.investedStones;
        prev.locked = slot.locked;
        prev.ownerJourneyId = slot.ownerJourneyId;
        prev.pocket = ItemPocket::MAIN_BAG;
        prev.provenance = "UNEQUIP_SWAP";
        cand.mainBag.push_back(std::move(prev));
    }

    slot.occupied = true;
    slot.uid = toEquip.uid;
    slot.itemId = toEquip.itemId;
    slot.enhanceLevel = toEquip.enhanceLevel;
    slot.investedStones = toEquip.investedStones;
    slot.locked = toEquip.locked;
    slot.ownerJourneyId = journeyId;

    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::unequipSlot(
    const std::string& txId,
    const std::string& journeyId,
    int32_t slotIndex,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (slotIndex < 0 || slotIndex >= kEquipmentSlotCount) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Invalid equipment slot";
        return res;
    }
    UnifiedEconomyState cand = state_;
    auto& slot = cand.equipped[static_cast<size_t>(slotIndex)];
    if (!slot.occupied) {
        res.code = EconomyErrorCode::ITEM_NOT_FOUND;
        res.message = "Slot is empty";
        return res;
    }
    if (static_cast<int32_t>(cand.mainBag.size()) >= kHdMainBagSlots) {
        res.code = EconomyErrorCode::BAG_FULL;
        res.message = "Bag full: cannot unequip";
        return res;
    }

    UnifiedItemEntry back;
    back.uid = slot.uid;
    back.itemId = slot.itemId;
    back.qty = 1;
    back.enhanceLevel = slot.enhanceLevel;
    back.investedStones = slot.investedStones;
    back.locked = slot.locked;
    back.ownerJourneyId = slot.ownerJourneyId;
    back.pocket = ItemPocket::MAIN_BAG;
    back.provenance = "UNEQUIP";
    cand.mainBag.push_back(std::move(back));
    slot = EquipmentSlotState{};

    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::enhanceItem(
    const std::string& txId,
    const std::string& journeyId,
    int64_t uidOrSlot,
    bool isEquipped,
    float roll01,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    UnifiedEconomyState cand = state_;
    int32_t* pEnhance = nullptr;
    int32_t* pInvested = nullptr;
    std::string itemId;

    if (isEquipped) {
        if (uidOrSlot < 0 || uidOrSlot >= kEquipmentSlotCount) {
            res.code = EconomyErrorCode::INVALID_ITEM;
            return res;
        }
        auto& sl = cand.equipped[static_cast<size_t>(uidOrSlot)];
        if (!sl.occupied) {
            res.code = EconomyErrorCode::ITEM_NOT_FOUND;
            return res;
        }
        if (sl.ownerJourneyId != journeyId) {
            res.code = EconomyErrorCode::JOURNEY_MISMATCH;
            return res;
        }
        itemId = sl.itemId;
        pEnhance = &sl.enhanceLevel;
        pInvested = &sl.investedStones;
    } else {
        auto it = std::find_if(cand.mainBag.begin(), cand.mainBag.end(),
                               [uidOrSlot](const UnifiedItemEntry& e) { return e.uid == uidOrSlot; });
        if (it == cand.mainBag.end()) {
            res.code = EconomyErrorCode::ITEM_NOT_FOUND;
            return res;
        }
        if (it->ownerJourneyId != journeyId) {
            res.code = EconomyErrorCode::JOURNEY_MISMATCH;
            return res;
        }
        itemId = it->itemId;
        pEnhance = &it->enhanceLevel;
        pInvested = &it->investedStones;
    }

    const auto& cat = UnifiedEconomyCatalog::instance();
    const ItemCatalogEntry* def = cat.find(itemId);
    if (!def || !def->isEquipment) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Only equipment can be enhanced";
        return res;
    }
    if (*pEnhance >= kMaxEnhanceLevel) {
        res.code = EconomyErrorCode::ENHANCE_MAX_LEVEL;
        res.newEnhanceLevel = *pEnhance;
        res.message = "Equipment already at +10";
        return res;
    }

    const auto& step = cat.enhanceStep(*pEnhance);
    int64_t nextXu = 0;
    if (!safeSubI64(cand.xuBalance, step.xuCost, nextXu)) {
        res.code = EconomyErrorCode::INSUFFICIENT_XU;
        res.message = "Insufficient Xu for enhancement";
        return res;
    }
    int64_t nextBs = 0;
    if (!safeSubI64(cand.bloodStoneBalance, step.stoneCost, nextBs)) {
        res.code = EconomyErrorCode::INSUFFICIENT_BLOOD_STONE;
        res.message = "Insufficient Huyet Thach for enhancement";
        return res;
    }

    cand.xuBalance = nextXu;
    cand.bloodStoneBalance = nextBs;
    syncBloodStoneItemMirror(cand);
    recordResourceDelta(cand.resourceLedger, txId + ":xu", "xu", -step.xuCost, "ENHANCE:" + itemId);
    recordResourceDelta(cand.resourceLedger, txId + ":bs", "mat_blood_stone", -step.stoneCost, "ENHANCE:" + itemId);

    bool succeeded = (roll01 < step.successRate);
    if (succeeded) {
        (*pEnhance)++;
        (*pInvested) += step.stoneCost;
    }
    // Safe fail: NEVER destroy, NEVER downgrade!
    int32_t finalLv = *pEnhance;
    res = commitCandidate(cand, txId, fault);
    res.enhanceSucceeded = succeeded;
    res.newEnhanceLevel = finalLv;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    if (res.ok && !res.idempotentDuplicate) {
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_ENHANCE_RESULT, succeeded ? 1 : 0, finalLv, 0, 0);
    }
#endif
    return res;
}

EconomyOpResult UnifiedEconomyEngine::salvageItem(
    const std::string& txId,
    const std::string& journeyId,
    int64_t uid,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    UnifiedEconomyState cand = state_;
    auto it = std::find_if(cand.mainBag.begin(), cand.mainBag.end(),
                           [uid](const UnifiedItemEntry& e) { return e.uid == uid; });
    if (it == cand.mainBag.end()) {
        res.code = EconomyErrorCode::ITEM_NOT_FOUND;
        return res;
    }
    if (it->ownerJourneyId != journeyId) {
        res.code = EconomyErrorCode::JOURNEY_MISMATCH;
        return res;
    }
    const auto& cat = UnifiedEconomyCatalog::instance();
    const ItemCatalogEntry* def = cat.find(it->itemId);
    if (!def || !def->isEquipment || !def->salvageable || it->locked || def->protectedQuestOrUnique) {
        res.code = EconomyErrorCode::QUEST_ITEM_PROTECTED;
        res.message = "Protected/locked/unique item cannot be salvaged";
        return res;
    }

    int32_t stonesYield = 0;
    int64_t xuYield = 0;
    cat.computeSalvageYield(def->rarity, it->investedStones, stonesYield, xuYield);

    int64_t nextXu = 0, nextBs = 0;
    if (!safeAddI64(cand.xuBalance, xuYield, kMaxXuBalance, nextXu) ||
        !safeAddI64(cand.bloodStoneBalance, stonesYield, kMaxXuBalance, nextBs)) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        return res;
    }

    std::string salvagedId = it->itemId;
    cand.mainBag.erase(it);
    cand.xuBalance = nextXu;
    cand.bloodStoneBalance = nextBs;
    syncBloodStoneItemMirror(cand);
    recordResourceDelta(cand.resourceLedger, txId + ":xu", "xu", xuYield, "SALVAGE:" + salvagedId);
    recordResourceDelta(cand.resourceLedger, txId + ":bs", "mat_blood_stone", stonesYield, "SALVAGE:" + salvagedId);
    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::grantReward(
    const std::string& txId,
    const std::string& rewardId,
    const std::string& journeyId,
    const std::string& sourceTag,
    int64_t xuDelta,
    int64_t bloodStoneDelta,
    const std::vector<RewardItemSpec>& items,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (rewardId.empty()) {
        res.code = EconomyErrorCode::INVALID_TX_ID;
        res.message = "Empty rewardId";
        return res;
    }
    if (xuDelta < 0 || bloodStoneDelta < 0) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        res.message = "Negative reward delta blocked";
        return res;
    }
    if (state_.hasClaimedReward(rewardId) || state_.rewardLedger.isClaimed(makeRewardKey(journeyId, rewardId))) {
        res.ok = true;
        res.idempotentDuplicate = true;
        res.code = EconomyErrorCode::DUPLICATE_TX_ID;
        res.message = "Duplicate rewardId blocked";
        res.committedGeneration = state_.generation;
        res.newXuBalance = state_.xuBalance;
        res.newBloodStoneBalance = state_.bloodStoneBalance;
        return res;
    }

    UnifiedEconomyState cand = state_;
    int64_t nextXu = 0, nextBs = 0;
    if (!safeAddI64(cand.xuBalance, xuDelta, kMaxXuBalance, nextXu) ||
        !safeAddI64(cand.bloodStoneBalance, bloodStoneDelta, kMaxXuBalance, nextBs)) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        return res;
    }
    cand.xuBalance = nextXu;
    cand.bloodStoneBalance = nextBs;
    if (xuDelta > 0) {
        recordResourceDelta(cand.resourceLedger, txId + ":xu", "xu", xuDelta, sourceTag);
    }
    if (bloodStoneDelta > 0) {
        recordResourceDelta(cand.resourceLedger, txId + ":bs", "mat_blood_stone", bloodStoneDelta, sourceTag);
        syncBloodStoneItemMirror(cand);
    }

    int32_t queuedPending = 0;
    const auto& cat = UnifiedEconomyCatalog::instance();
    for (const auto& sp : items) {
        if (sp.qty <= 0 || sp.itemId.empty()) continue;
        if (cat.isSword40d(sp.itemId)) {
            int32_t swIdx = cat.sword40dIndex(sp.itemId);
            if (swIdx >= 0 && !cand.swords[static_cast<size_t>(swIdx)].owned) {
                cand.swords[static_cast<size_t>(swIdx)].owned = true;
                cand.swords[static_cast<size_t>(swIdx)].acquiredSource = sourceTag;
                cand.swords[static_cast<size_t>(swIdx)].ownerJourneyId = journeyId;
            }
            // Pure 4.0D sword IDs (weapon_*) do not occupy a bag slot; HD equipment swords (eq_wpn_*) also add to bag
            if (sp.itemId.rfind("weapon_", 0) == 0) {
                continue;
            }
        }
        if (cat.isBloodStone(sp.itemId)) {
            int64_t extraBs = 0;
            if (!safeAddI64(cand.bloodStoneBalance, sp.qty, kMaxXuBalance, extraBs)) {
                res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
                return res;
            }
            cand.bloodStoneBalance = extraBs;
            recordResourceDelta(cand.resourceLedger, txId + ":bs_item", "mat_blood_stone", sp.qty, sourceTag);
            syncBloodStoneItemMirror(cand);
            continue;
        }
        addItemToBagInternal(cand, sp.itemId, sp.qty, sp.enhanceLevel, sourceTag,
                             sp.unmappedRawPayload, true, rewardId, queuedPending);
    }

    cand.claimedRewardIds.push_back(rewardId);
    { ns3unified::RewardLedgerEntry pe; pe.key = makeRewardKey(journeyId, rewardId); pe.claimState = ns3unified::RewardClaimState::CLAIMED; pe.sourceFlag = sourceTag; pe.evidenceNote = txId; cand.rewardLedger.record(pe); }

    res = commitCandidate(cand, txId, fault);
    res.queuedPendingCount = queuedPending;
    return res;
}

EconomyOpResult UnifiedEconomyEngine::claimPendingRewards(
    const std::string& txId,
    const std::string& journeyId,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    UnifiedEconomyState cand = state_;
    int32_t claimedItems = 0;
    for (auto& pr : cand.pendingRewards) {
        if (pr.claimed) continue;
        if (pr.ownerJourneyId != journeyId) continue;
        int32_t dummyQueued = 0;
        if (addItemToBagInternal(cand, pr.itemId, pr.qty, pr.enhanceLevel,
                                 "CLAIM_PENDING:" + pr.rewardId, "", false, "", dummyQueued)) {
            pr.claimed = true;
            claimedItems += pr.qty;
        }
    }
    auto res = commitCandidate(cand, txId, fault);
    res.queuedPendingCount = claimedItems;
    return res;
}

EconomyOpResult UnifiedEconomyEngine::syncWorldSwitch(
    const std::string& txId,
    const std::string& journeyId,
    WorldOrigin fromWorld,
    WorldOrigin toWorld,
    OriginalRmsInventoryView& inOutRmsView,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (inOutRmsView.rmsByteLength != kOriginalRmsByteSize) {
        res.code = EconomyErrorCode::INVALID_RMS_SIZE;
        res.message = "RMS byte size must remain strictly 2000 bytes";
        return res;
    }

    UnifiedEconomyState cand = state_;
    // Note: NEVER modify inOutRmsView.mp when mp == 0!
    // Project/sync verified 4.0D swords from RMS -> unified (NEVER convert Phi Tieu/Fukiya/Hebi, NEVER auto-unlock unearned!)
    if (fromWorld == WorldOrigin::ORIGINAL_NS3 && toWorld == WorldOrigin::HUYET_NGUYET_HD) {
        if (inOutRmsView.ownsKatana) cand.swords[0].owned = true;
        if (inOutRmsView.ownsHanBangKiem && !cand.swords[2].owned) {
            cand.swords[2].owned = true;
            cand.swords[2].acquiredSource = "RMS_VERIFIED_SYNC";
            cand.swords[2].ownerJourneyId = journeyId;
        }
        if (inOutRmsView.ownsHoaLongKiem && !cand.swords[3].owned) {
            cand.swords[3].owned = true;
            cand.swords[3].acquiredSource = "RMS_VERIFIED_SYNC";
            cand.swords[3].ownerJourneyId = journeyId;
        }
        if (inOutRmsView.ownsLoiThienKiem && !cand.swords[4].owned) {
            cand.swords[4].owned = true;
            cand.swords[4].acquiredSource = "RMS_VERIFIED_SYNC";
            cand.swords[4].ownerJourneyId = journeyId;
        }
        // Preserve Lông Phượng Hoàng in dedicated quest pocket if present in RMS
        if (inOutRmsView.hasPhoenixFeather) {
            int32_t q = 0;
            addItemToBagInternal(cand, "ns3_quest_phoenix_feather", 1, 0, "RMS_SYNC", "", false, "", q);
        }
        // Sync 14 original slots from RMS without touching or deleting any HD items or overflow items
        static const char* kSlotIds[14] = {
            "ns3_pot_hp_small", "ns3_pot_hp_medium", "ns3_pot_hp_large",
            "ns3_pot_mp_small", "ns3_pot_mp_medium", "ns3_pot_mp_large",
            "ns3_sup_ashiko", "ns3_sup_bua_no", "ns3_sup_bua_tang_hinh",
            "ns3_sup_ngoc_the_than", "ns3_sup_vien_oxi", "ns3_key_tamatamo_map",
            "ns3_pet_cu_thong_thai", "ns3_pet_chim_giup_viec"
        };
        std::array<int32_t, 14> rmsQtys = {
            inOutRmsView.hpPotions[0], inOutRmsView.hpPotions[1], inOutRmsView.hpPotions[2],
            inOutRmsView.mpPotions[0], inOutRmsView.mpPotions[1], inOutRmsView.mpPotions[2],
            inOutRmsView.supportItems[0], inOutRmsView.supportItems[1], inOutRmsView.supportItems[2],
            inOutRmsView.supportItems[3], inOutRmsView.supportItems[4], inOutRmsView.supportItems[5],
            inOutRmsView.pets[0], inOutRmsView.pets[1]
        };
        // 4.0HI Fix1 (BUG-PORTAL14-02): Exact bidirectional RMS <-> Unified sync.
        // 1) Validate all 14 RMS slots first (no negative values).
        for (int32_t i = 0; i < (inOutRmsView.potionsOnly ? 6 : 14); ++i) {
            if (rmsQtys[static_cast<size_t>(i)] < 0) {
                res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
                res.message = "Negative RMS item quantity rejected";
                return res;
            }
        }

        // 2) First-time RMS import guard:
        //    - Strip any unverified HD default starter pack (provenance == "HD_STARTER_DEFAULT") so 8 never becomes 8+3=11.
        //    - If an independent legacy HD save already has unprovable conflicting NS3-slot items before baseline,
        //      block merge cleanly (CONFLICT_REQUIRES_RESOLUTION) instead of max()/sum/overwrite!
        if (!cand.rmsBaselineImported) {
            // Remove ONLY default uninitialized HD starter potions if present
            auto stripStarter = [&](std::vector<UnifiedItemEntry>& vec) {
                vec.erase(std::remove_if(vec.begin(), vec.end(), [](const UnifiedItemEntry& e) {
                    return e.provenance == "HD_STARTER_DEFAULT" &&
                           (e.itemId == "pot_hp_small" || e.itemId == "pot_mp_small");
                }), vec.end());
            };
            stripStarter(cand.mainBag);
            stripStarter(cand.overflowPocket);

            for (int32_t i = 0; i < (inOutRmsView.potionsOnly ? 6 : 14); ++i) {
                const std::string sid = kSlotIds[i];
                int32_t curQty = cand.countItemInPockets(sid);
                int32_t rmsQty = rmsQtys[static_cast<size_t>(i)];
                if (curQty > 0 && rmsQty > 0 && curQty != rmsQty) {
                    // Check if existing entries have unprovable/conflicting provenance
                    bool hasNonRmsProv = false;
                    for (const auto& e : cand.mainBag) {
                        if (e.itemId == sid && e.provenance != "RMS_SYNC" && e.provenance != "RMS_SYNC_OVERFLOW") {
                            hasNonRmsProv = true;
                        }
                    }
                    if (hasNonRmsProv) {
                        state_.recoveryLocked = true;
                        state_.mergeConflictReason = "Xung đột nguồn gốc vật phẩm " + sid + " (RMS=" + std::to_string(rmsQty) + ", HD=" + std::to_string(curQty) + ")";
                        std::string bErr;
                        storage_.archiveJourneyState(journeyId + "_conflict_backup", state_, bErr);
                        res.code = EconomyErrorCode::CONFLICT_REQUIRES_RESOLUTION;
                        res.message = state_.mergeConflictReason;
                        return res;
                    }
                }
            }
            // First-time Xu baseline from RMS if ledger Xu is still 0
            if (cand.xuBalance == 0 && inOutRmsView.xu > 0) {
                cand.xuBalance = std::min(inOutRmsView.xu, kMaxXuBalance);
            }
            cand.rmsBaselineImported = true;
        } else {
            // Subsequent ORIGINAL_NS3 -> HUYET_NGUYET_HD transit: sync exact Xu delta from original world
            if (inOutRmsView.xu >= 0 && inOutRmsView.xu <= kMaxXuBalance) {
                cand.xuBalance = inOutRmsView.xu;
            }
        }

        // 3) Sync exact quantities (BOTH additions AND consumptions!) for all 14 RMS slots.
        //    Never converts ns3_pot_* to pot_hp_small, never clamps 8->3, never reverts consumed potions.
        for (int32_t i = 0; i < (inOutRmsView.potionsOnly ? 6 : 14); ++i) {
            const std::string sid = kSlotIds[i];
            int32_t curQty = cand.countItemInPockets(sid);
            int32_t targetQty = rmsQtys[static_cast<size_t>(i)];
            if (targetQty > curQty) {
                int32_t diff = targetQty - curQty;
                int32_t q = 0;
                if (!addItemToBagInternal(cand, sid, diff, 0, "RMS_SYNC", "", false, "", q)) {
                    UnifiedItemEntry ov;
                    ov.uid = cand.nextUid++;
                    ov.itemId = sid;
                    ov.qty = diff;
                    ov.ownerJourneyId = journeyId;
                    ov.pocket = ItemPocket::OVERFLOW_POCKET;
                    ov.provenance = "RMS_SYNC_OVERFLOW";
                    cand.overflowPocket.push_back(std::move(ov));
                }
            } else if (targetQty < curQty) {
                int32_t toRemove = curQty - targetQty;
                std::string resolved;
                EconomyErrorCode rmErr = EconomyErrorCode::OK;
                removeItemByIdOrUid(cand, sid, toRemove, journeyId, resolved, rmErr);
            }
        }
    } else if (fromWorld == WorldOrigin::HUYET_NGUYET_HD && toWorld == WorldOrigin::ORIGINAL_NS3) {
        // Project ONLY the 14 NS3-compatible slots + Xu + verified swords back into 2000-byte RMS view.
        // NEVER force incompatible HD items into RMS; keep all HD items safely in mainBag/overflowPocket/questPocket.
        inOutRmsView.xu = cand.xuBalance;
        inOutRmsView.hpPotions[0] = cand.countItemInPockets("ns3_pot_hp_small");
        inOutRmsView.hpPotions[1] = cand.countItemInPockets("ns3_pot_hp_medium");
        inOutRmsView.hpPotions[2] = cand.countItemInPockets("ns3_pot_hp_large");
        inOutRmsView.mpPotions[0] = cand.countItemInPockets("ns3_pot_mp_small");
        inOutRmsView.mpPotions[1] = cand.countItemInPockets("ns3_pot_mp_medium");
        inOutRmsView.mpPotions[2] = cand.countItemInPockets("ns3_pot_mp_large");
        inOutRmsView.supportItems[0] = cand.countItemInPockets("ns3_sup_ashiko");
        inOutRmsView.supportItems[1] = cand.countItemInPockets("ns3_sup_bua_no");
        inOutRmsView.supportItems[2] = cand.countItemInPockets("ns3_sup_bua_tang_hinh");
        inOutRmsView.supportItems[3] = cand.countItemInPockets("ns3_sup_ngoc_the_than");
        inOutRmsView.supportItems[4] = cand.countItemInPockets("ns3_sup_vien_oxi");
        inOutRmsView.supportItems[5] = cand.countItemInPockets("ns3_key_tamatamo_map");
        inOutRmsView.pets[0] = cand.countItemInPockets("ns3_pet_cu_thong_thai");
        inOutRmsView.pets[1] = cand.countItemInPockets("ns3_pet_chim_giup_viec");
        inOutRmsView.ownsKatana = cand.swords[0].owned;
        inOutRmsView.ownsHanBangKiem = cand.swords[2].owned;
        inOutRmsView.ownsHoaLongKiem = cand.swords[3].owned;
        inOutRmsView.ownsLoiThienKiem = cand.swords[4].owned;
        inOutRmsView.hasPhoenixFeather = (cand.countItemInPockets("ns3_quest_phoenix_feather") > 0);
        // inOutRmsView.mp is untouched -> mp == 0 stays 0!
        // inOutRmsView.rmsByteLength stays 2000!
    }

    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::reconcileLegacySaves(
    const std::string& txId,
    const std::string& journeyId,
    const OriginalRmsInventoryView& rmsView,
    int32_t hdSaveVersion,
    int64_t hdXu,
    int64_t hdBloodStones,
    const std::vector<RewardItemSpec>& hdItems,
    LegacyConflictPolicy conflictPolicy,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    if (hdSaveVersion < 1 || hdSaveVersion > 4) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Unsupported HD save version (expected v1..v4)";
        return res;
    }
    if (rmsView.rmsByteLength != kOriginalRmsByteSize) {
        res.code = EconomyErrorCode::INVALID_RMS_SIZE;
        return res;
    }
    if (rmsView.xu < 0 || hdXu < 0 || hdBloodStones < 0 ||
        rmsView.xu > kMaxXuBalance || hdXu > kMaxXuBalance) {
        res.code = EconomyErrorCode::NEGATIVE_OR_OVERFLOW;
        return res;
    }

    // NEVER sum two legacy Xu balances, and NEVER auto-pick max on conflict!
    int64_t resolvedXu = 0;
    if (rmsView.xu == hdXu) {
        resolvedXu = rmsView.xu;
    } else if (rmsView.xu == 0 && hdXu > 0 && conflictPolicy == LegacyConflictPolicy::EXPLICIT_TRUST_HD) {
        resolvedXu = hdXu;
    } else if (hdXu == 0 && rmsView.xu > 0 && conflictPolicy == LegacyConflictPolicy::EXPLICIT_TRUST_ORIGINAL) {
        resolvedXu = rmsView.xu;
    } else if (conflictPolicy == LegacyConflictPolicy::EXPLICIT_TRUST_ORIGINAL) {
        resolvedXu = rmsView.xu;
    } else if (conflictPolicy == LegacyConflictPolicy::EXPLICIT_TRUST_HD) {
        resolvedXu = hdXu;
    } else {
        res.code = EconomyErrorCode::CONFLICT_REQUIRES_RESOLUTION;
        res.message = "Xu conflict between legacy RMS and HD save: refusing to sum or auto-pick max";
        return res;
    }

    UnifiedEconomyState cand = state_;
    cand.journeyId = journeyId;
    cand.hdSaveVersion = hdSaveVersion;
    cand.xuBalance = resolvedXu;
    cand.bloodStoneBalance = hdBloodStones;
    cand.initDefaultSwords(journeyId);
    if (rmsView.ownsHanBangKiem) { cand.swords[2].owned = true; cand.swords[2].acquiredSource = "LEGACY_RMS"; }
    if (rmsView.ownsHoaLongKiem) { cand.swords[3].owned = true; cand.swords[3].acquiredSource = "LEGACY_RMS"; }
    if (rmsView.ownsLoiThienKiem) { cand.swords[4].owned = true; cand.swords[4].acquiredSource = "LEGACY_RMS"; }
    syncBloodStoneItemMirror(cand);

    // Import HD items including unmapped items (preserved verbatim, never auto-deleted)
    int32_t queued = 0;
    for (const auto& sp : hdItems) {
        if (sp.qty <= 0 || sp.itemId.empty()) continue;
        if (sp.itemId == "mat_blood_stone") continue;
        if (!addItemToBagInternal(cand, sp.itemId, sp.qty, sp.enhanceLevel,
                                  "LEGACY_HD_V" + std::to_string(hdSaveVersion),
                                  sp.unmappedRawPayload, false, "", queued)) {
            UnifiedItemEntry ov;
            ov.uid = cand.nextUid++;
            ov.itemId = sp.itemId;
            ov.qty = sp.qty;
            ov.enhanceLevel = sp.enhanceLevel;
            ov.ownerJourneyId = journeyId;
            ov.pocket = ItemPocket::OVERFLOW_POCKET;
            ov.provenance = "LEGACY_HD_OVERFLOW";
            ov.unmappedRawPayload = sp.unmappedRawPayload;
            cand.overflowPocket.push_back(std::move(ov));
        }
    }
    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::startNewJourneyIsolated(
    const std::string& newJourneyId,
    const std::string& txId,
    ns3unified::FaultInjectionPoint fault) {
    EconomyOpResult res;
    if (!g_unified_economy_enabled) {
        res.code = EconomyErrorCode::FEATURE_DISABLED;
        return res;
    }
    if (isRecoveryLocked()) {
        res.code = EconomyErrorCode::RECOVERY_BLOCKED;
        return res;
    }
    if (newJourneyId.empty() || txId.empty()) {
        res.code = EconomyErrorCode::JOURNEY_MISMATCH;
        return res;
    }

    // 1. Archive current journey A first so A's assets are 100% preserved
    if (!state_.journeyId.empty() && state_.journeyId != newJourneyId) {
        std::string archErr;
        if (!storage_.archiveJourneyState(state_.journeyId, state_, archErr)) {
            res.code = EconomyErrorCode::STORAGE_WRITE_FAILED;
            res.message = "Failed to archive previous journey before New Game: " + archErr;
            return res;
        }
    }

    // 2. Build completely clean isolated state for journey B (zero leaked RAM/disk state from A)
    UnifiedEconomyState freshB;
    freshB.journeyId = newJourneyId;
    freshB.xuBalance = 0;
    freshB.bloodStoneBalance = 0;
    freshB.initDefaultSwords(newJourneyId);

    return commitCandidate(freshB, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::restoreArchivedJourney(
    const std::string& targetJourneyId,
    const std::string& txId,
    ns3unified::FaultInjectionPoint fault) {
    EconomyOpResult res;
    if (!g_unified_economy_enabled) {
        res.code = EconomyErrorCode::FEATURE_DISABLED;
        return res;
    }
    if (isRecoveryLocked()) {
        res.code = EconomyErrorCode::RECOVERY_BLOCKED;
        return res;
    }
    if (targetJourneyId.empty() || txId.empty()) {
        res.code = EconomyErrorCode::JOURNEY_MISMATCH;
        return res;
    }
    // Archive current journey before switching back
    if (!state_.journeyId.empty() && state_.journeyId != targetJourneyId) {
        std::string archErr;
        if (!storage_.archiveJourneyState(state_.journeyId, state_, archErr)) {
            res.code = EconomyErrorCode::STORAGE_WRITE_FAILED;
            res.message = "Failed to archive active journey before restore: " + archErr;
            return res;
        }
    }
    UnifiedEconomyState restored;
    std::string err;
    if (!storage_.restoreArchivedJourneyState(targetJourneyId, txId, restored, err, fault)) {
        res.code = EconomyErrorCode::STORAGE_WRITE_FAILED;
        res.message = "Restore archived journey failed: " + err;
        return res;
    }
    state_ = std::move(restored);
    res.ok = true;
    res.code = EconomyErrorCode::OK;
    res.committedGeneration = state_.generation;
    res.newXuBalance = state_.xuBalance;
    res.newBloodStoneBalance = state_.bloodStoneBalance;
    return res;
}

EconomyOpResult UnifiedEconomyEngine::attemptRealMoneyOrSmsPurchase(const std::string& /*sku*/) const {
    EconomyOpResult r;
    r.ok = false;
    r.code = EconomyErrorCode::REAL_MONEY_DISABLED;
    r.message = "Real-money and SMS payments are permanently disabled in 4.0H";
    return r;
}

EconomyOpResult UnifiedEconomyEngine::attemptAutoConvertBloodStoneToXu(int64_t /*amount*/) const {
    EconomyOpResult r;
    r.ok = false;
    r.code = EconomyErrorCode::ARBITRAGE_BLOCKED;
    r.message = "Automatic Huyet Thach -> Xu conversion is strictly forbidden";
    return r;
}

EconomyOpResult UnifiedEconomyEngine::dropItem(
    const std::string& txId,
    const std::string& journeyId,
    int64_t uid,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    UnifiedEconomyState cand = state_;
    std::string resolved;
    EconomyErrorCode rmErr = EconomyErrorCode::OK;
    if (!removeItemByIdOrUid(cand, std::to_string(uid), 1, journeyId, resolved, rmErr)) {
        EconomyOpResult r;
        r.code = rmErr;
        r.message = std::string("Drop blocked: ") + errorCodeName(rmErr);
        return r;
    }
    return commitCandidate(cand, txId, fault);
}

EconomyOpResult UnifiedEconomyEngine::unlockSwordVerified(
    const std::string& txId,
    const std::string& journeyId,
    const std::string& swordId,
    const std::string& verifiedSource,
    ns3unified::FaultInjectionPoint fault) {
    auto pre = checkWritePreconditions(txId, journeyId);
    if (!pre.ok || pre.idempotentDuplicate) return pre;

    EconomyOpResult res;
    int32_t idx = UnifiedEconomyCatalog::instance().sword40dIndex(swordId);
    if (idx < 0) {
        res.code = EconomyErrorCode::INVALID_ITEM;
        res.message = "Not a 4.0D sword";
        return res;
    }
    if (verifiedSource.empty()) {
        res.code = EconomyErrorCode::SWORD_NOT_EARNED;
        res.message = "Verified progression source required to unlock sword";
        return res;
    }
    if (state_.swords[static_cast<size_t>(idx)].owned) {
        res.ok = true;
        res.idempotentDuplicate = true;
        res.code = EconomyErrorCode::SWORD_ALREADY_OWNED;
        res.message = "Sword already owned; no duplicate created";
        return res;
    }

    UnifiedEconomyState cand = state_;
    cand.swords[static_cast<size_t>(idx)].owned = true;
    cand.swords[static_cast<size_t>(idx)].acquiredSource = verifiedSource;
    cand.swords[static_cast<size_t>(idx)].ownerJourneyId = journeyId;
    return commitCandidate(cand, txId, fault);
}

ComputedEquipmentStats UnifiedEconomyEngine::currentEquipmentStats() const {
    return UnifiedEconomyCatalog::instance().computeEquipmentStats(state_.equipped);
}

} // namespace ns3economy
