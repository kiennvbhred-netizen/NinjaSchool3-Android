#pragma once

#include "../unified/unified_save_types.hpp"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ns3fg {

// Feature flag: default OFF in production; enabled only when -DNS3_UNIFIED_FG_QA=1 or explicitly toggled in QA.
extern bool g_unified_fg_enabled;

const char* unifiedFgBuildMode();

enum class PortalSealState : int32_t {
    LOCKED = 0,
    CLUE_DETECTED = 1,
    SEAL_RECOGNIZED = 2,
    CRACKED = 3,
    OPEN_PERMANENT = 4
};

inline const char* portalSealStateToString(PortalSealState s) {
    switch (s) {
        case PortalSealState::LOCKED: return "LOCKED";
        case PortalSealState::CLUE_DETECTED: return "CLUE_DETECTED";
        case PortalSealState::SEAL_RECOGNIZED: return "SEAL_RECOGNIZED";
        case PortalSealState::CRACKED: return "CRACKED";
        case PortalSealState::OPEN_PERMANENT: return "OPEN_PERMANENT";
    }
    return "LOCKED";
}

inline PortalSealState portalSealStateFromString(const std::string& s) {
    if (s == "CLUE_DETECTED") return PortalSealState::CLUE_DETECTED;
    if (s == "SEAL_RECOGNIZED") return PortalSealState::SEAL_RECOGNIZED;
    if (s == "CRACKED") return PortalSealState::CRACKED;
    if (s == "OPEN_PERMANENT") return PortalSealState::OPEN_PERMANENT;
    return PortalSealState::LOCKED;
}

enum class PortalTransitState : int32_t {
    IDLE = 0,
    PRECHECK = 1,
    SAVE_COMMIT_SOURCE = 2,
    TRANSIT_IN_FLIGHT = 3,
    TARGET_LOAD_SPAWN = 4,
    POST_COMMIT_CLEAR_TRANSIT = 5,
    RECOVERY_ROLLBACK = 6,
    RECOVERY_ERROR_LOCK = 7
};

inline const char* portalTransitStateToString(PortalTransitState s) {
    switch (s) {
        case PortalTransitState::IDLE: return "IDLE";
        case PortalTransitState::PRECHECK: return "PRECHECK";
        case PortalTransitState::SAVE_COMMIT_SOURCE: return "SAVE_COMMIT_SOURCE";
        case PortalTransitState::TRANSIT_IN_FLIGHT: return "TRANSIT_IN_FLIGHT";
        case PortalTransitState::TARGET_LOAD_SPAWN: return "TARGET_LOAD_SPAWN";
        case PortalTransitState::POST_COMMIT_CLEAR_TRANSIT: return "POST_COMMIT_CLEAR_TRANSIT";
        case PortalTransitState::RECOVERY_ROLLBACK: return "RECOVERY_ROLLBACK";
        case PortalTransitState::RECOVERY_ERROR_LOCK: return "RECOVERY_ERROR_LOCK";
    }
    return "IDLE";
}

inline PortalTransitState portalTransitStateFromString(const std::string& s) {
    if (s == "PRECHECK") return PortalTransitState::PRECHECK;
    if (s == "SAVE_COMMIT_SOURCE") return PortalTransitState::SAVE_COMMIT_SOURCE;
    if (s == "TRANSIT_IN_FLIGHT") return PortalTransitState::TRANSIT_IN_FLIGHT;
    if (s == "TARGET_LOAD_SPAWN") return PortalTransitState::TARGET_LOAD_SPAWN;
    if (s == "POST_COMMIT_CLEAR_TRANSIT") return PortalTransitState::POST_COMMIT_CLEAR_TRANSIT;
    if (s == "RECOVERY_ROLLBACK") return PortalTransitState::RECOVERY_ROLLBACK;
    if (s == "RECOVERY_ERROR_LOCK") return PortalTransitState::RECOVERY_ERROR_LOCK;
    return PortalTransitState::IDLE;
}

enum class WorldKind : int32_t {
    ORIGINAL_NS3 = 0,
    EXPANSION_HD = 1
};

inline const char* worldKindToString(WorldKind w) {
    return w == WorldKind::EXPANSION_HD ? "EXPANSION_HD" : "ORIGINAL_NS3";
}

inline WorldKind worldKindFromString(const std::string& s) {
    return s == "EXPANSION_HD" ? WorldKind::EXPANSION_HD : WorldKind::ORIGINAL_NS3;
}

enum class FgCutsceneId : int32_t {
    NONE = 0,
    CS_LINK_001 = 1,
    CS_LINK_003 = 2,
    CS_LINK_004 = 3,
    CS_LINK_005 = 4
};

inline const char* fgCutsceneIdToString(FgCutsceneId id) {
    switch (id) {
        case FgCutsceneId::NONE: return "NONE";
        case FgCutsceneId::CS_LINK_001: return "CS_LINK_001";
        case FgCutsceneId::CS_LINK_003: return "CS_LINK_003";
        case FgCutsceneId::CS_LINK_004: return "CS_LINK_004";
        case FgCutsceneId::CS_LINK_005: return "CS_LINK_005";
    }
    return "NONE";
}

struct BoundKeyItem {
    std::string itemId;
    std::string ownerJourneyId;
    int32_t qty = 1;
    bool isBareStringLegacy = false; // Explicitly flags corrupt/bare entries for rejection
};

struct HeroStatsSnapshot {
    bool hasProjectedTiers = false;
    int32_t level = 1;
    int32_t hp = 120;
    int32_t maxHp = 120;
    int32_t mp = 80;
    int32_t maxMp = 80;
    int32_t exp = 0;
    int32_t xu = 0;
    int32_t hpPotions = 0;
    int32_t mpPotions = 0;
    int32_t hpTier0 = 0;
    int32_t hpTier1 = 0;
    int32_t hpTier2 = 0;
    int32_t mpTier0 = 0;
    int32_t mpTier1 = 0;
    int32_t mpTier2 = 0;
    bool isDead = false;
};

struct PortalTransitJournal {
    std::string transitId;
    std::string journeyId;
    std::string step; // SAVE_COMMIT_SOURCE, TRANSIT_IN_FLIGHT, TARGET_LOAD_SPAWN
    WorldKind fromWorld = WorldKind::ORIGINAL_NS3;
    int32_t fromMapId = 14;
    int32_t fromSafeX = 312;
    int32_t fromSafeY = 408;
    WorldKind toWorld = WorldKind::EXPANSION_HD;
    int32_t toMapId = 101;
    int32_t toSafeX = 116;
    int32_t toSafeY = 192;
    bool targetCommitted = false;
    bool pendingClear = false;
    bool pendingRollback = false;
    int64_t originNowMs = 0;
    int32_t originBootEpoch = 1;
    std::map<std::string, bool> targetFlagsOnArrive;
    HeroStatsSnapshot statsSnapshot;
};

struct FgBaseGameSnapshot {
    int32_t mapId = 0;
    int32_t heroX = 0;
    int32_t heroY = 0;
    int32_t g62 = 0;
    int32_t g76_14 = 0;
    int32_t level = 1;
    int32_t hp = 120;
    int32_t maxHp = 120;
    int32_t mp = 80;
    int32_t maxMp = 80;
    int32_t exp = 0;
    int32_t xu = 0;
    int32_t hpPotions = 0;
    int32_t mpPotions = 0;
    int32_t hpTier0 = 0;
    int32_t hpTier1 = 0;
    int32_t hpTier2 = 0;
    int32_t mpTier0 = 0;
    int32_t mpTier1 = 0;
    int32_t mpTier2 = 0;
    bool bossMumutaroAlive = false;
    bool hasPhoenixFeather = false;
    int32_t bagUsedSlots = 0;
    int32_t bagMaxSlots = 40;
    bool inDialogue = false;
};

struct FgLinkState {
    static constexpr int32_t SCHEMA_VERSION = 1;
    int32_t schemaVersion = SCHEMA_VERSION;
    std::string journeyId;
    bool journeyIdVerified = false;
    bool hasLegacyHdAccess = false;
    bool baseGameCompleted = false;
    bool mumutaroVictoryVerified = false;

    WorldKind world = WorldKind::ORIGINAL_NS3;
    int32_t mapId = 0;
    int32_t x = 120;
    int32_t y = 336;
    std::string facing = "RIGHT";

    HeroStatsSnapshot stats;
    bool hasPhoenixFeather = false;
    int32_t bagUsedSlots = 0;
    int32_t bagMaxSlots = 40;
    std::vector<BoundKeyItem> bagItems;
    std::vector<BoundKeyItem> keyItemPocket;

    PortalSealState portalSealState = PortalSealState::LOCKED;
    PortalTransitState transitState = PortalTransitState::IDLE;
    std::string recoveryStatus = "OK"; // OK | RECOVERED_ONCE | ERROR_BLOCKED
    int32_t recoveryAppliedCount = 0;
    int32_t bootEpoch = 1;

    int64_t lastPortalInteractMs = -10000;
    int64_t lastPortalTransitMs = -10000;
    bool mustLeavePortalZone = false;
    bool interactButtonHeld = false;

    std::set<std::string> completedLinkQuests;
    std::set<std::string> completedHdQuests;
    std::map<std::string, bool> flags;
    std::set<std::string> rewardsGrantedKeys;

    bool hasTransitJournal = false;
    PortalTransitJournal transitJournal;

    FgCutsceneId activeCutscene = FgCutsceneId::NONE;
    std::string activeDialogueId;

    bool getFlag(const std::string& k) const {
        auto it = flags.find(k);
        return it != flags.end() && it->second;
    }
    void setFlag(const std::string& k, bool v = true) { flags[k] = v; }
};

struct FgConfig {
    // Portal Map 14 geometry (4.0FG Fix1 Codex verified)
    int32_t map14PrimaryX = 360;
    int32_t map14PrimaryY = 408;
    int32_t map14PrimarySafeX = 312;
    int32_t map14PrimarySafeY = 408;

    int32_t map14BackupX = 384;
    int32_t map14BackupY = 408;
    int32_t map14BackupSafeX = 336;
    int32_t map14BackupSafeY = 408;

    int32_t map14WidthPx = 44;
    int32_t map14FeetYTolUp = 24;
    int32_t map14FeetYTolDown = 8;

    // Portal Map 101 geometry
    int32_t map101PortalX = 54;
    int32_t map101PortalY = 192;
    int32_t map101SafeX = 116;
    int32_t map101SafeY = 192;
    int32_t map101WidthPx = 64;
    int32_t map101FeetYTolUp = 24;
    int32_t map101FeetYTolDown = 8;

    // Legacy HD fallback return
    int32_t legacyFallbackMapId = 0;
    int32_t legacyFallbackX = 1320;
    int32_t legacyFallbackY = 672;

    // Anti-bounce & spam timings
    int32_t exitZoneDistancePx = 48;
    int64_t debounceInteractMs = 450;
    int64_t reentryCooldownMs = 1500;

    // Map 11 anchor coordinates
    int32_t map11ToyotomiX = 696;
    int32_t map11ToyotomiY = 336;
    int32_t map11ToriiEchoX = 688;
    int32_t map11ToriiEchoY = 336;

    // Map 101 quest handoff coordinates
    int32_t map101ToriiX = 220;
    int32_t map101ToriiY = 192;
    int32_t map101LaoMocSuX = 330;
    int32_t map101LaoMocSuY = 192;

    // Discrete allowedG62 sets loaded from quests_40f_link.json (non-linear: 11 and 12 forbidden)
    std::map<std::string, std::set<int32_t>> allowedG62ByQuest = {
        {"LINK_001", {5, 6, 7, 8, 9, 10}},
        {"LINK_002", {8, 9, 10}},
        {"LINK_003", {9, 10}},
        {"LINK_004", {10}},
        {"LINK_005", {10}},
        {"LINK_006", {10}}
    };

    // Loads allowedG62 arrays dynamically from quests_40f_link.json text (returns true if parsed).
    bool loadQuestsJson(const std::string& questsJsonText);
    bool isG62AllowedFor(const std::string& questId, int32_t g62) const;
};

struct FgActionResult {
    bool ok = false;
    std::string code;
    std::string detail;
};

} // namespace ns3fg
