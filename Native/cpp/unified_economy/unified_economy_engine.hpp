#pragma once

#include "unified_economy_catalog.hpp"
#include "unified_economy_ledger.hpp"
#include "unified_economy_types.hpp"
#include <string>
#include <vector>

namespace ns3economy {

struct RewardItemSpec {
    std::string itemId;
    int32_t qty = 1;
    int32_t enhanceLevel = 0;
    std::string unmappedRawPayload;
};

enum class LegacyConflictPolicy : int32_t {
    FAIL_ON_CONFLICT = 0, // Default: never sum, never auto-pick max
    EXPLICIT_TRUST_ORIGINAL = 1,
    EXPLICIT_TRUST_HD = 2
};

class UnifiedEconomyEngine {
public:
    explicit UnifiedEconomyEngine(const std::string& saveRootDir);

    // Startup recovery + load via B3 SaveRecoveryManager
    ns3unified::RecoveryReport startupRecoverAndLoad(
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // Initializes or binds a verified journey.
    EconomyOpResult bindOrInitializeJourney(
        const std::string& journeyId,
        const std::string& txId,
        int64_t initialXu = 0,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 1. Shop Buy (checks Xu, bag space, NO pending-queue bypass, 4.0D sword shop limit = 1)
    EconomyOpResult buyItem(
        const std::string& txId,
        const std::string& journeyId,
        WorldOrigin shopWorld,
        const std::string& itemId,
        int32_t qty,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 2. Shop Sell (blocks protected quest/unique, checks ownerJourneyId, blocks cross-world arbitrage)
    EconomyOpResult sellItem(
        const std::string& txId,
        const std::string& journeyId,
        WorldOrigin shopWorld,
        const std::string& itemIdOrUid,
        int32_t qty,
        int64_t overrideSellPriceXu = -1,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 3. Use Potion (6 NS3 + 4 HD exact tiers, deducts 1, NEVER merges tiers, NEVER auto-refills MP when mp==0)
    EconomyOpResult usePotion(
        const std::string& txId,
        const std::string& journeyId,
        const std::string& potionId,
        int32_t& inOutHp,
        int32_t maxHp,
        int32_t& inOutMp,
        int32_t maxMp,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 4. Equip / Unequip (preserves UID, enhanceLevel, stats, set bonus; ZERO stat stacking on repeated equip/reload)
    EconomyOpResult equipItem(
        const std::string& txId,
        const std::string& journeyId,
        int64_t uid,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    EconomyOpResult unequipSlot(
        const std::string& txId,
        const std::string& journeyId,
        int32_t slotIndex,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 5. Enhance / Salvage (exact enhancement.json table, safe fail no destroy/downgrade, blocks quest/unique salvage)
    EconomyOpResult enhanceItem(
        const std::string& txId,
        const std::string& journeyId,
        int64_t uidOrSlot,
        bool isEquipped,
        float roll01,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    EconomyOpResult salvageItem(
        const std::string& txId,
        const std::string& journeyId,
        int64_t uid,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 6. Grant Quest/Boss/Chest Reward (deduped via B3 ProgressRewardLedger + ResourceSyncLedger;
    //    routes quest items to questPocket, overflow when 40-slot mainBag full to persistent pendingRewards)
    EconomyOpResult grantReward(
        const std::string& txId,
        const std::string& rewardId,
        const std::string& journeyId,
        const std::string& sourceTag,
        int64_t xuDelta,
        int64_t bloodStoneDelta,
        const std::vector<RewardItemSpec>& items,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 7. Claim Pending Rewards (once-only when bag space opens)
    EconomyOpResult claimPendingRewards(
        const std::string& txId,
        const std::string& journeyId,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 8. World Switch Sync (1000x idempotent; projects 14-slot RMS without losing HD/overflow/quest items;
    //    keeps RMS 2000 bytes; preserves mp==0; syncs verified 4.0D swords without converting shuriken/Fukiya/Hebi)
    EconomyOpResult syncWorldSwitch(
        const std::string& txId,
        const std::string& journeyId,
        WorldOrigin fromWorld,
        WorldOrigin toWorld,
        OriginalRmsInventoryView& inOutRmsView,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 9. Reconcile Legacy Saves (HD v1..v4 + Original RMS; never sums Xu; never auto-picks max on conflict;
    //    preserves unmapped items verbatim)
    EconomyOpResult reconcileLegacySaves(
        const std::string& txId,
        const std::string& journeyId,
        const OriginalRmsInventoryView& rmsView,
        int32_t hdSaveVersion,
        int64_t hdXu,
        int64_t hdBloodStones,
        const std::vector<RewardItemSpec>& hdItems,
        LegacyConflictPolicy conflictPolicy = LegacyConflictPolicy::FAIL_ON_CONFLICT,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 10. New Game B / Restore A (atomic per-journey archival & clean isolated init; zero A->B leak)
    EconomyOpResult startNewJourneyIsolated(
        const std::string& newJourneyId,
        const std::string& txId,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    EconomyOpResult restoreArchivedJourney(
        const std::string& targetJourneyId,
        const std::string& txId,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 11. Explicitly reject real-money/SMS purchases & auto Huyet Thach -> Xu conversions
    EconomyOpResult attemptRealMoneyOrSmsPurchase(const std::string& sku) const;
    EconomyOpResult attemptAutoConvertBloodStoneToXu(int64_t amount) const;

    // 12. Drop/Delete guard (blocks quest/unique items & cross-journey items)
    EconomyOpResult dropItem(
        const std::string& txId,
        const std::string& journeyId,
        int64_t uid,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // 13. Unlock 4.0D sword explicitly via verified progression (never duplicates, never auto-unlocks unearned)
    EconomyOpResult unlockSwordVerified(
        const std::string& txId,
        const std::string& journeyId,
        const std::string& swordId,
        const std::string& verifiedSource,
        ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    ComputedEquipmentStats currentEquipmentStats() const;
    const UnifiedEconomyState& state() const { return state_; }
    bool isRecoveryLocked() const { return state_.recoveryLocked || ns3unified::isBoundSaveRootRecoveryBlocked(); }
    void setRecoveryLockedForTest(bool locked) { state_.recoveryLocked = locked; }

private:
    EconomyOpResult checkWritePreconditions(const std::string& txId, const std::string& journeyId) const;
    EconomyOpResult commitCandidate(UnifiedEconomyState& candidate,
                                    const std::string& txId,
                                    ns3unified::FaultInjectionPoint fault);

    bool addItemToBagInternal(UnifiedEconomyState& st,
                              const std::string& itemId,
                              int32_t qty,
                              int32_t enhanceLevel,
                              const std::string& provenance,
                              const std::string& unmappedRawPayload,
                              bool allowPendingQueue,
                              const std::string& rewardIdForPending,
                              int32_t& outQueuedPending);

    bool removeItemByIdOrUid(UnifiedEconomyState& st,
                             const std::string& itemIdOrUid,
                             int32_t qty,
                             const std::string& expectedJourneyId,
                             std::string& outResolvedItemId,
                             EconomyErrorCode& outErr);

    void syncBloodStoneItemMirror(UnifiedEconomyState& st);

    UnifiedEconomyLedgerStorage storage_;
    UnifiedEconomyState state_;
};

} // namespace ns3economy
