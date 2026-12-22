#pragma once

#include "progress_types.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ns3unified {

struct ExpansionQuestRecord {
    std::string questId;
    std::string state; // "LOCKED", "AVAILABLE", "ACTIVE", "READY_TO_TURN_IN", "COMPLETED", "SKIPPED_BYPASS"
    ProgressTriState rewardClaimedState = ProgressTriState::MISSING;
    std::vector<int32_t> stepProgress;
    bool isCanonical36F = false;
    bool stateValid = true;
};

struct ExpansionProgressSnapshot {
    static constexpr int32_t MIN_SCHEMA_VERSION = 1;
    static constexpr int32_t CURRENT_SCHEMA_VERSION = 4;
    static constexpr int32_t MIN_HD_MAP_ID = 101;
    static constexpr int32_t MAX_HD_MAP_ID = 112;
    static constexpr size_t CANONICAL_QUEST_COUNT = 93;
    static constexpr size_t CANONICAL_RUNTIME_CUTSCENE_COUNT = 16; // 15 logical (CS_10 split CS_10A/CS_10B)

    bool present = false;
    bool valid = false;
    bool isSyntheticTestData = false;
    bool isLegacySchema = false; // schemaVersion in [1..3]
    bool hasDuplicateJsonKeys = false;
    bool hasUnknownQuestIds = false;
    bool hasInvalidQuestEntries = false;
    std::string saveIdentifier;

    int32_t schemaVersion = 0;
    int32_t rpgSchemaVersion = 0;

    // Top-level fields
    ProgressTriState mapIdState = ProgressTriState::MISSING;
    int32_t mapId = 0;
    ProgressTriState legacyChestOpenedState = ProgressTriState::MISSING;
    ProgressTriState legacyBossDefeatedState = ProgressTriState::MISSING;
    ProgressTriState killCountState = ProgressTriState::MISSING;
    int32_t killCount = 0;

    // worldProgress block
    bool worldProgressPresent = false;
    ProgressTriState wpCurrentMapIdState = ProgressTriState::MISSING;
    int32_t wpCurrentMapId = 0;
    ProgressTriState respawnMapIdState = ProgressTriState::MISSING;
    int32_t respawnMapId = 0;
    int32_t respawnX = 0;
    int32_t respawnY = 0;
    std::string lastPortalId;
    std::set<int32_t> exploredMaps;
    std::set<int32_t> openedChests;
    std::set<std::string> completedInteractables;
    std::set<std::string> brokenCocoons;
    std::set<std::string> openedShortcuts;
    std::set<std::string> solvedMechanisms;
    std::set<std::string> visitedRooms;

    // Bosses, Seals & Reward flags (STRICT tri-state: MISSING != FALSE!)
    ProgressTriState spiderQueenDefeated = ProgressTriState::MISSING;
    ProgressTriState hasPoisonSeal = ProgressTriState::MISSING;
    ProgressTriState spiderQueenRewardGranted = ProgressTriState::MISSING;
    ProgressTriState ancientGuardianDefeated = ProgressTriState::MISSING;
    ProgressTriState hasBloodSeal = ProgressTriState::MISSING;
    ProgressTriState hasSpiritSeal = ProgressTriState::MISSING;
    ProgressTriState ancientGuardianRewardGranted = ProgressTriState::MISSING;
    ProgressTriState vaultWardenDefeated = ProgressTriState::MISSING;
    ProgressTriState caveShrineActivated = ProgressTriState::MISSING;
    bool hasCaveMirrorAngles = false;
    std::array<int32_t, 3> caveMirrorAngles = {0, 0, 0};
    ProgressTriState blizzardSwordsmanDefeated = ProgressTriState::MISSING;
    ProgressTriState mountainWinchUnlocked = ProgressTriState::MISSING;
    ProgressTriState wolfGodDefeated = ProgressTriState::MISSING;
    ProgressTriState wolfGodRewardGranted = ProgressTriState::MISSING;

    // questState block
    bool questStatePresent = false;
    int32_t questStateSchemaVersion = 0;
    std::string activeScope;
    std::string trackedQuestId;
    std::map<std::string, bool> storyFlags;
    std::set<std::string> seenCutscenes;
    std::set<std::string> unknownCutscenes;
    std::map<std::string, ExpansionQuestRecord> quests;
    std::set<std::string> unknownQuestIds;

    // Quest summary counts (strictly canonical 3.6F quests)
    int32_t completedCount = 0;
    int32_t skippedBypassCount = 0;
    int32_t activeCount = 0;
    int32_t readyToTurnInCount = 0;
    int32_t availableCount = 0;
    int32_t lockedCount = 0;

    // Inventory/equipment evidence (read-only cross-checks, never mutating)
    std::map<std::string, int32_t> itemQuantities;
    std::set<std::string> equippedItemIds;

    // Optional explicit skill progression block (absent in v1..v4 -> MISSING, NEVER auto-unlocked!)
    bool skillProgressBlockPresent = false;
    std::map<std::string, ProgressTriState> explicitSkillUnlocked;
    std::map<std::string, int32_t> explicitSkillLevels;

    std::vector<ProgressDiagnostic> diagnostics;
};

class ExpansionProgressAdapter {
public:
    static bool isCanonicalQuestId(const std::string& questId);
    static bool isCanonicalRuntimeCutsceneId(const std::string& csId);
    static const std::set<std::string>& canonicalQuestIds();
    static const std::set<std::string>& canonicalRuntimeCutsceneIds();

    // Strict read-only JSON parser for expansion_huyet_nguyet.json (v1..v4).
    static ExpansionProgressSnapshot fromJson(const std::string& jsonText,
                                              const std::string& saveIdentifier = "",
                                              bool isSynthetic = false);

    // Builds HD active skill progress entries (slots 0..3; NEVER auto-unlocks on missing data).
    static std::vector<SkillProgressEntry> buildSkillProgress(const ExpansionProgressSnapshot& snap);

    // Builds HD weapon progress entries (including eq_wpn_hoa_long_kiem distinct from skill_hoa_long_kiem).
    static std::vector<WeaponProgressEntry> buildWeaponProgress(const ExpansionProgressSnapshot& snap);
};

} // namespace ns3unified
