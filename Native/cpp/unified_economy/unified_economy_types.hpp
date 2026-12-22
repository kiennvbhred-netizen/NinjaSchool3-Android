#pragma once

#include "unified/progress_reward_ledger.hpp"
#include "unified/resource_sync_ledger.hpp"
#include "unified/unified_save_types.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

namespace ns3economy {

#ifdef NS3_UNIFIED_ECONOMY_QA
inline bool g_unified_economy_enabled = true;
#else
inline bool g_unified_economy_enabled = false;
#endif

inline const char* unifiedEconomyBuildMode() {
#ifdef NS3_UNIFIED_ECONOMY_QA
    return "QA";
#else
    return "OFF";
#endif
}

static constexpr int32_t kOriginalRmsByteSize = 2000;
static constexpr int32_t kOriginalVisibleSlots = 14;
static constexpr int32_t kHdMainBagSlots = 40;
static constexpr int32_t kEquipmentSlotCount = 7;
static constexpr int32_t kSword40dCount = 6;
static constexpr int64_t kMaxXuBalance = 2000000000LL;
static constexpr int32_t kMaxEnhanceLevel = 10;

enum class ItemClassification : int32_t {
    DIRECT_SHARED = 0,
    VERIFIED_CONVERSION = 1,
    ORIGINAL_ONLY = 2,
    HD_ONLY = 3,
    QUEST_UNIQUE = 4,
    INSUFFICIENT_EVIDENCE = 5
};

enum class WorldOrigin : int32_t {
    ORIGINAL_NS3 = 0,
    HUYET_NGUYET_HD = 1
};

enum class ItemPocket : int32_t {
    MAIN_BAG = 0,
    OVERFLOW_POCKET = 1,
    QUEST_POCKET = 2
};

enum class PotionKind : int32_t {
    NONE = 0,
    HP = 1,
    MP = 2
};

enum class EconomyErrorCode : int32_t {
    OK = 0,
    FEATURE_DISABLED = 1,
    RECOVERY_BLOCKED = 2,
    JOURNEY_MISMATCH = 3,
    INVALID_TX_ID = 4,
    DUPLICATE_TX_ID = 5,
    INSUFFICIENT_XU = 6,
    INSUFFICIENT_BLOOD_STONE = 7,
    NEGATIVE_OR_OVERFLOW = 8,
    BAG_FULL = 9,
    QUEST_ITEM_PROTECTED = 10,
    ARBITRAGE_BLOCKED = 11,
    INVALID_ITEM = 12,
    SWORD_ALREADY_OWNED = 13,
    SWORD_NOT_EARNED = 14,
    ENHANCE_MAX_LEVEL = 15,
    STORAGE_WRITE_FAILED = 16,
    ROLLBACK_FAILED_LOCKED = 17,
    CONFLICT_REQUIRES_RESOLUTION = 18,
    REAL_MONEY_DISABLED = 19,
    INVALID_RMS_SIZE = 20,
    ITEM_NOT_FOUND = 21,
    ALREADY_FULL = 22
};

struct ItemCatalogEntry {
    std::string canonicalId;
    std::string sourceId;
    std::string nameVi;
    ItemClassification classification = ItemClassification::INSUFFICIENT_EVIDENCE;
    WorldOrigin primaryWorld = WorldOrigin::HUYET_NGUYET_HD;
    bool stackable = true;
    int32_t maxStack = 99;
    int64_t buyPriceXu = 0;
    int64_t sellPriceXu = 0;
    bool sellable = true;
    bool droppable = true;
    bool salvageable = false;
    bool protectedQuestOrUnique = false;
    bool isEquipment = false;
    int32_t equipSlot = -1; // 0..6
    int32_t rarity = 0;     // 0..4
    int32_t baseAtk = 0;
    int32_t baseDef = 0;
    int32_t baseHp = 0;
    int32_t baseMp = 0;
    std::string setId;
    PotionKind potionKind = PotionKind::NONE;
    int32_t potionRestoreAmount = 0;
    int32_t rmsSlotIndex = -1; // 0..13 for original 14-slot projection
    int32_t sword40dIndex = -1; // 0..5 for 4.0D swords
    bool isNonSwordOrigWeapon = false;
};

struct UnifiedItemEntry {
    int64_t uid = 0;
    std::string itemId;
    int32_t qty = 0;
    int32_t enhanceLevel = 0;
    int32_t investedStones = 0;
    bool locked = false;
    std::string ownerJourneyId;
    ItemPocket pocket = ItemPocket::MAIN_BAG;
    std::string provenance;
    std::string unmappedRawPayload;
};

struct EquipmentSlotState {
    bool occupied = false;
    int64_t uid = 0;
    std::string itemId;
    int32_t enhanceLevel = 0;
    int32_t investedStones = 0;
    bool locked = false;
    std::string ownerJourneyId;
};

struct ComputedEquipmentStats {
    int32_t bonusAtk = 0;
    int32_t bonusDef = 0;
    int32_t bonusHp = 0;
    int32_t bonusMp = 0;
    int32_t setSkillDmgPct = 0;
    bool redAuraActive = false;
};

struct SwordOwnershipRecord {
    std::string swordId;
    int32_t swordIndex = 0;
    bool owned = false;
    std::string acquiredSource;
    std::string ownerJourneyId;
};

struct PendingRewardEntry {
    std::string rewardId;
    std::string sourceTag;
    std::string itemId;
    int32_t qty = 0;
    int32_t enhanceLevel = 0;
    std::string ownerJourneyId;
    bool claimed = false;
};

struct OriginalRmsInventoryView {
    bool potionsOnly = false;
    int32_t rmsByteLength = kOriginalRmsByteSize;
    int64_t xu = 0;
    std::array<int32_t, 3> hpPotions = {0, 0, 0};
    std::array<int32_t, 3> mpPotions = {0, 0, 0};
    std::array<int32_t, 6> supportItems = {0, 0, 0, 0, 0, 0};
    std::array<int32_t, 2> pets = {0, 0};
    int32_t weaponTypeG22 = 0;
    bool ownsKatana = true;
    bool ownsLoiThienKiem = false;
    bool ownsHanBangKiem = false;
    bool ownsHoaLongKiem = false;
    bool ownsPhiTieu = true;
    bool ownsFukiya = false;
    bool ownsHebi = false;
    bool hasPhoenixFeather = false;
    int32_t hp = 100;
    int32_t maxHp = 100;
    int32_t mp = 50;
    int32_t maxMp = 50;
};

struct UnifiedEconomyState {
    int32_t schemaVersion = 1;
    int32_t hdSaveVersion = 4; // supports v1..v4
    std::string journeyId;
    uint64_t generation = 0;
    int64_t xuBalance = 0;
    int64_t bloodStoneBalance = 0;
    int64_t nextUid = 10001;
    bool recoveryLocked = false;
    bool hoaLongKiemSeparateFromKey3Skill = true;
    bool rmsBaselineImported = false;
    std::string mergeConflictReason;

    std::vector<UnifiedItemEntry> mainBag;        // capped at kHdMainBagSlots (40)
    std::vector<UnifiedItemEntry> overflowPocket; // safe paging pocket (no item loss on 14-slot UI)
    std::vector<UnifiedItemEntry> questPocket;    // dedicated protected quest pocket
    std::array<EquipmentSlotState, kEquipmentSlotCount> equipped;
    std::array<SwordOwnershipRecord, kSword40dCount> swords;
    std::vector<PendingRewardEntry> pendingRewards;
    std::vector<std::string> appliedTxIds;
    std::vector<std::string> claimedRewardIds;

    ns3unified::ResourceSyncLedger resourceLedger;
    ns3unified::ProgressRewardLedger rewardLedger;

    void initDefaultSwords(const std::string& jid);
    bool hasAppliedTx(const std::string& txId) const;
    bool hasClaimedReward(const std::string& rewardId) const;
    int32_t countItemInPockets(const std::string& itemId) const;
    int32_t countTotalHpPotions() const;
    int32_t countTotalMpPotions() const;
    std::string selectQuickPotionId(bool isHp, const std::string& preferredId = "") const;
};

struct EconomyOpResult {
    bool ok = false;
    bool idempotentDuplicate = false;
    EconomyErrorCode code = EconomyErrorCode::OK;
    std::string message;
    uint64_t committedGeneration = 0;
    int64_t newXuBalance = 0;
    int64_t newBloodStoneBalance = 0;
    int32_t queuedPendingCount = 0;
    bool enhanceSucceeded = false;
    int32_t newEnhanceLevel = 0;
    std::string consumedItemId;
    int32_t restoredAmount = 0;
};

bool safeAddI64(int64_t a, int64_t b, int64_t maxVal, int64_t& out);
bool safeSubI64(int64_t a, int64_t b, int64_t& out);
bool safeMulI64(int64_t a, int64_t b, int64_t maxVal, int64_t& out);

const char* errorCodeName(EconomyErrorCode code);
const char* classificationName(ItemClassification cls);

} // namespace ns3economy
