#pragma once

#include "expansion_progress_adapter.hpp"
#include "original_progress_adapter.hpp"
#include "progress_reward_ledger.hpp"
#include "progress_types.hpp"
#include "unified_character_profile.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ns3unified {

// Unified read-only progress profile spanning Original NS3 (Maps 0..22) and Huyet Nguyet HD (Maps 101..112).
// Covers all 15 required progress groups + full per-quest step preservation + dry-run unified_journey_link.json.
struct UnifiedProgressProfile {
    static constexpr int32_t LINK_SCHEMA_VERSION = 1;

    // Group 1: Identity & Link Header (strictly inherits B1 Fix2 Codex gates)
    int32_t linkSchemaVersion = LINK_SCHEMA_VERSION;
    std::string characterKey = "UNVERIFIED_CHARACTER";
    IdentityRelation identityRelation = IdentityRelation::MISSING_BOTH;
    bool externalLinkVerified = false;
    bool inputsValid = false;
    bool eligibleForComparison = false;
    bool eligibleForMerge = false;
    bool needsReconciliation = false;
    bool isDryRunOnly = true; // Forced true in 4.0B2 Fix2
    bool originalValid = false;
    bool expansionValid = false;
    bool isSyntheticTestData = false;
    ProgressCaseClass caseClass = ProgressCaseClass::CASE_F_UNVERIFIED_LINK;
    uint64_t deterministicFingerprint = 0;

    // Group 2: World Position & Active World
    ActiveWorldKind activeWorld = ActiveWorldKind::UNKNOWN;
    ProgressField<int32_t> originalMapId;
    ProgressField<int32_t> expansionMapId;
    ProgressField<int32_t> expansionRespawnMapId;
    std::string expansionLastPortalId;

    // Group 3: Original NS3 Story Progress
    ProgressField<int32_t> originalQuestStageG62;
    OriginalMilestonePhase originalMilestonePhase = OriginalMilestonePhase::INVALID_STAGE;
    bool originalHasStoryFlagsG69 = false;
    std::array<int32_t, 100> originalStoryFlagsG69{};
    int32_t originalActiveStoryFlagsG69 = 0;
    ProgressTriState originalToyotomiHiddenG69_14 = ProgressTriState::MISSING;
    bool originalHasVisitedMapsG76 = false;
    std::array<int32_t, 16> originalVisitedMapsG76{};
    int32_t originalVisitedMapSlotsG76 = 0;
    int32_t originalEquippedWeaponG78 = -1;
    ProgressTriState originalEquippedWeaponState = ProgressTriState::MISSING;
    ProgressTriState originalMumutaroDefeated = ProgressTriState::MISSING; // NEVER inferred!
    bool postMumutaroRmsDeletionCandidate = false;

    // Group 4: HD Quest Progress (93 canonical quests + full per-quest state/steps/rewardClaimed)
    int32_t hdSchemaVersion = 0;
    bool hdIsLegacySchema = false;
    std::string hdActiveScope;
    std::string hdTrackedQuestId;
    int32_t hdQuestsCompleted = 0;
    int32_t hdQuestsSkippedBypass = 0;
    int32_t hdQuestsActive = 0;
    int32_t hdQuestsReadyToTurnIn = 0;
    int32_t hdQuestsAvailable = 0;
    int32_t hdQuestsLocked = 0;
    std::set<std::string> hdCompletedQuestIds;
    std::set<std::string> hdSkippedBypassQuestIds;
    std::set<std::string> hdUnknownQuestIds;
    std::map<std::string, ExpansionQuestRecord> hdQuestEntries;

    // Group 5: Cutscenes & Story Flags (16 runtime / 15 logical)
    std::set<std::string> hdSeenCutscenes;
    std::set<std::string> hdUnknownCutscenes;
    std::map<std::string, bool> hdStoryFlags;

    // Group 6: Map Exploration & Visited Rooms
    std::set<int32_t> hdExploredMaps;
    std::set<std::string> hdVisitedRooms;

    // Group 7: Shrines & Respawn Anchors
    int32_t hdRespawnX = 0;
    int32_t hdRespawnY = 0;
    ProgressTriState hdCaveShrineActivated = ProgressTriState::MISSING;

    // Group 8: Chests & Interactables
    std::set<int32_t> hdOpenedChests;
    std::set<std::string> hdCompletedInteractables;

    // Group 9: Mechanisms & Shortcuts
    std::set<std::string> hdBrokenCocoons;
    std::set<std::string> hdOpenedShortcuts;
    std::set<std::string> hdSolvedMechanisms;

    // Group 10 & 11: Bosses, Seals & Special Mechanisms Audit
    SpecialMechanismAudit specialMechanisms;

    // Group 12: Skills & Weapons Progress (strict weapon vs skill separation)
    std::vector<SkillProgressEntry> skills;
    std::vector<WeaponProgressEntry> weapons;

    // Group 13: Reward Ledger (idempotent, non-duplicating)
    ProgressRewardLedger rewardLedger;

    // Group 14: Conflicts, Warnings & Errors
    std::vector<ProgressDiagnostic> diagnostics;
    int32_t errorCount = 0;
    int32_t conflictCount = 0;
    int32_t warningCount = 0;

    // Embedded B1 Fix2 Character reconciliation summary (for audit linkage)
    uint64_t characterProfileFingerprint = 0;
    bool characterEligibleForMerge = false;
    bool characterNeedsReconciliation = false;

    // Group 15: Dry-run unified_journey_link.json (linkSchemaVersion = 1)
    uint64_t computeDeterministicFingerprint() const;
    std::string exportUnifiedJourneyLinkJson() const;
};

} // namespace ns3unified
