#pragma once

#include <cstdint>
#include <string>

#ifndef NS3_UNIFIED_POSTGAME_QA
#define NS3_UNIFIED_POSTGAME_QA 0
#endif

namespace ns3 {
namespace postgame {

// 8 distinct authoritative post-game lifecycle phases (4.0J - Tan Uoc Bach Lang)
enum class PostGamePhase : int32_t {
    PRE_ENDING = 0,               // Soi Than chua bi danh bai
    WOLF_GOD_DEFEATED = 1,        // Soi Than da bi danh bai
    ENDING_SEEN_OR_SKIPPED = 2,   // Da xem hoac bo qua ket thuc
    RETURNED_TO_VILLAGE_MQ043 = 3,// Da tro ve Lang Phong Nguyet (MQ_043 / story_epilogue_seen)
    AFTERCREDIT_BELL_MQ044 = 4,   // Da xem canh chuong dong sau danh de (MQ_044 / story_aftercredit_bell_seen)
    FREE_ROAM_UNLOCKED_MQ045 = 5, // Da mo tu do kham pha 2 the gioi (MQ_045 / postgame_unlock)
    FORGE_CHAIN_IN_PROGRESS = 6,  // Dang thuc hien chuoi ren Kiem Huyet Nguyet voi Tetsuya
    BLOOD_MOON_SWORD_OWNED = 7    // Da so huu Kiem Huyet Nguyet (SwordId::HUYET_NGUYET_KIEM, ID=5)
};

// 6-step Tetsuya forge chain aligned with official 4.0J spec
enum class ForgeStep : int32_t {
    NONE = 0,
    MET_TETSUYA = 1,              // Gap Tetsuya sau chien thang
    LEARNED_ORIGIN = 2,           // Tim hieu nguon goc thanh kiem & Doan Thiet Tuong
    MATERIALS_VERIFIED = 3,       // Xac nhan nguyen lieu (5 Huyet Thach + 1500 Xu; KHONG tieu hao Tam An / Tin vat)
    TRIAL_COMPLETED = 4,          // Hoan thanh thu thach ren cua Tetsuya
    FORGE_ANIM_COMPLETED = 5,     // Xem hoac bo qua hoat anh ren kiem 8 khung hinh
    SWORD_GRANTED = 6             // Da cap Kiem Huyet Nguyet (hoac dua vao hang cho tui day)
};

// Atomic crash-recovery stage for forging transaction
enum class ForgeTxStage : int32_t {
    IDLE = 0,
    MATERIALS_DEDUCTED_PENDING_GRANT = 1,
    SWORD_GRANTED_PENDING_FINALIZE = 2,
    COMMITTED = 3
};

enum class PostGameFaultPoint : int32_t {
    NONE = 0,
    CRASH_BEFORE_MATERIAL_DEDUCT = 1,
    CRASH_AFTER_MATERIAL_DEDUCT_BEFORE_GRANT = 2,
    CRASH_AFTER_GRANT_BEFORE_COMMIT = 3,
    CRASH_DURING_PENDING_CLAIM = 4
};

enum class PostGameError : int32_t {
    OK = 0,
    FEATURE_DISABLED = 1,
    RECOVERY_LOCKED = 2,
    INVALID_JOURNEY_ID = 3,
    NOT_ELIGIBLE_PRE_ENDING = 4,
    FORGE_STEP_OUT_OF_ORDER = 5,
    INSUFFICIENT_MATERIALS = 6,
    ALREADY_OWNED_DUPLICATE_BLOCKED = 7,
    BAG_FULL_QUEUED_PENDING = 8,
    PROTECTED_ITEM_BLOCKED = 9,
    CRASH_INJECTED = 10,
    IO_ERROR = 11
};

// Per-map visual/ambient changes matching 13_BANG_THAY_DOI_SAU_KET_THUC.csv
struct MapPostGameVisualState {
    int32_t mapId = 0;
    bool postGameActive = false;
    bool skyRestoredNormal = false;       // Original world & Map 101/108/112 crimson cleared
    bool dawnOrSilverMoon = false;        // Map 102 dawn/silver moon, Map 112 pure silver moon
    bool crimsonBarrierRemoved = false;   // Map 102 old crimson barrier gone
    bool portalOunioStabilized = false;   // Map 14 <-> Map 101 bidirectional permanent & calm
    bool showHistorySteleProp = false;    // Map 102 Bia su that 300 nam
    bool showHaruLanternProp = false;     // Map 102 Den long do tri an cua Haru
    bool showOunioBellProp = false;       // Map 101 Chuong dong Lao Moc Su
    bool showWolfCrestProp = false;       // Map 102 Dau Bach Lang lo ren Tetsuya
    bool showKurokageGuardian = false;    // Map 108 Kurokage tay bang bo tuan tra Phe Tich Co
    bool seigenDeparted = false;          // Map 106/109 Linh Anh Cu Seigen da sieu thoat
    bool blizzardSwordsmanDeparted = false;// Map 111 Kiem Si Tuyet Phong da di du hanh
    bool map110Accessible = true;         // Never locks Map 110 if skipped earlier
    bool bossRespawnBlocked = false;      // Story bosses stay defeated
    std::string ambientTag;               // Distinct per-map atmosphere (never a single flat tint)
};

// Persistent post-game state strictly scoped to a single verified B3 journeyId
struct PostGameState {
    static constexpr int32_t kSchemaVersion = 1;
    static constexpr int32_t kRequiredBloodStones = 5;
    static constexpr int64_t kRequiredXu = 1500;

    std::string journeyId;
    PostGamePhase phase = PostGamePhase::PRE_ENDING;
    ForgeStep forgeStep = ForgeStep::NONE;

    // Authoritative story & world flags synced with WorldProgress / QuestSystem
    bool wolfGodDefeated = false;
    bool endingSeenOrSkipped = false;
    bool mq043VillageReturned = false;     // story_epilogue_seen
    bool mq044AftercreditBellSeen = false; // story_aftercredit_bell_seen
    bool mq045FreeRoamUnlocked = false;    // postgame_unlock
    bool wolfGodFangClaimed = false;       // wolfGodRewardGranted (separate from post-game unlock)
    bool hasKazumaAmulet = false;          // Optional Map 110 chest 8401 (never mandatory)
    bool map110Discovered = false;         // Optional Map 110 explored
    bool legacySaveCatchupApplied = false; // True if migrated from pre-4.0J completed save

    // Blood Moon Sword (ID=5, weapon_huyet_nguyet_kiem, NS3_WPN_40J_FORGE) ownership & atomic forge tx
    bool bloodMoonSwordOwned = false;
    bool bloodMoonSwordEquippedByChoice = false; // Never auto-equipped unless player chooses
    bool pendingSwordInQueue = false;            // True if forged while bag 40/40 full
    ForgeTxStage forgeTxStage = ForgeTxStage::IDLE;
    std::string lastForgeTxId;
    int32_t forgedCount = 0;                     // Strict invariant: 0 or 1 per journeyId

    // World switch & replay protection counters
    int32_t worldSwitchCount = 0;
    bool endingReplayBlocked = false;
};

struct PostGameOpResult {
    bool ok = false;
    PostGameError error = PostGameError::OK;
    bool duplicatePrevented = false;
    bool queuedToPending = false;
    bool recoveredFromCrash = false;
    std::string messageVi;
};

// Compile-time feature gate functions
bool isPostGameCompileFlagOn();
bool isPostGameActive();
void setPostGameRuntimeOverride(int32_t mode); // 0=default, 1=force on (ignored when compile flag OFF), -1=force off
std::string getPostGameStatusLog();

} // namespace postgame
} // namespace ns3

extern "C" {
int ns3_postgame_compile_flag_c();
int ns3_postgame_is_active_c();
void ns3_postgame_set_override_c(int mode);
const char* ns3_postgame_status_log_c();
}
