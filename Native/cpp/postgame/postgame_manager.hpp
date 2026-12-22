#pragma once

#include "postgame_types.hpp"
#include "expansion/world_progress.hpp"
#include "sword_trials/sword_trial_system.hpp"
#include "unified_combat/unified_combat_types.hpp"
#include <string>

namespace ns3 {
namespace postgame {

/**
 * 4.0J Authoritative Post-Game & Blood Moon Sword Forge Manager (C++17).
 *
 * Key Invariants:
 * - Default OFF when NS3_UNIFIED_POSTGAME_QA == 0 (zero runtime side effects).
 * - Never infers completion from item ownership alone, missing boss, or missing save.
 * - Syncs MQ_043 / MQ_044 / MQ_045 + legacy completed-save catch-up cleanly.
 * - Never consumes Tam An, Nanh Soi Than, Kazuma Amulet, or any quest/unique item.
 * - Calls SwordTrialSystem::grantBloodMoonSwordFromPostGame40J() directly for Sword ID=5.
 * - Atomic per-journeyId persistence with deterministic power-loss crash recovery.
 * - Strictly isolates Journey A vs New Game B and supports full Restore A.
 */
class PostGameManager {
public:
    PostGameManager();

    // Bind save root & active verified journeyId (rejects empty/fake IDs or recovery lock)
    PostGameOpResult bindJourney(
        const std::string& saveRootDir,
        const std::string& journeyId,
        bool recoveryLocked);

    // Synchronize authoritative flags from WorldProgress + QuestSystem (including legacy catch-up)
    PostGameOpResult syncFromWorldAndQuests(
        const ns3exp::WorldProgress& wp,
        bool mq043DoneOrEpilogueSeen,
        bool mq044DoneOrBellSeen,
        bool mq045DoneOrFreeRoam,
        bool hasKazumaAmulet,
        bool map110Discovered);

    // Explicit story progression transitions (watch OR skip cutscene — never replays once done)
    PostGameOpResult markEndingSeenOrSkipped();
    PostGameOpResult markReturnedToVillageMq043();
    PostGameOpResult markAftercreditBellSeenMq044();
    PostGameOpResult unlockFreeRoamMq045();

    // Post-game world & boss queries (strictly grounded in 13_BANG_THAY_DOI_SAU_KET_THUC.csv)
    MapPostGameVisualState queryMapVisualState(int32_t mapId) const;
    bool canStoryBossRespawn(int32_t mapId, const ns3exp::WorldProgress& wp) const;
    bool isOriginalWorldSkyRestored() const;
    bool isOunioPortalPermanentActive() const;
    bool shouldTriggerEndingCutscene() const;

    // NPC post-game dialogue selector (never blocks unfinished side quests, never leaks undiscovered secrets)
    std::string selectNpcDialogueId(
        const std::string& npcId,
        bool npcHasUnfinishedSideQuest) const;

    // 6-step Kiếm Huyết Nguyệt forge chain (Tetsuya, Map 102)
    PostGameOpResult advanceForgeStep(ForgeStep nextStep);

    // Validates that an item is NEVER consumed by forging (blocks Tam An, Nanh Soi Than, Kazuma Amulet, quest items)
    bool isProtectedFromForgeConsumption(const std::string& itemId) const;

    /**
     * Atomic, idempotent Blood Moon Sword forge execution:
     * - Checks post-game eligibility & forge step (TRIAL_COMPLETED or FORGE_ANIM_COMPLETED).
     * - Deducts 5 Huyết Thạch + 1500 Xu atomically (never loses materials on crash).
     * - If bag is full (bagUsed >= bagMax), queues sword into persistent pendingSwordInQueue.
     * - Otherwise invokes SwordTrialSystem::grantBloodMoonSwordFromPostGame40J(combatSave, true).
     * - Never strips old elemental swords; never auto-equips without explicit player choice.
     * - 1,000x idempotent: never grants more than 1 sword per journeyId.
     */
    PostGameOpResult executeAtomicForge(
        const std::string& txId,
        int64_t& inOutXu,
        int32_t& inOutBloodStones,
        int32_t bagUsed,
        int32_t bagMax,
        const swords::SwordTrialSystem& trialSys,
        combat::UnifiedCombatSaveBlob& combatSave,
        PostGameFaultPoint fault = PostGameFaultPoint::NONE);

    // Claims queued Blood Moon Sword once bag has at least 1 free slot (idempotent, crash-safe)
    PostGameOpResult claimPendingBloodMoonSword(
        const std::string& txId,
        int32_t bagUsed,
        int32_t bagMax,
        const swords::SwordTrialSystem& trialSys,
        combat::UnifiedCombatSaveBlob& combatSave,
        PostGameFaultPoint fault = PostGameFaultPoint::NONE);

    // Optional explicit player choice to equip Blood Moon Sword (never auto-equipped)
    PostGameOpResult equipBloodMoonSwordByPlayerChoice(
        const swords::SwordTrialSystem& trialSys,
        combat::UnifiedCombatSaveBlob& combatSave);

    // Crash recovery on startup after power loss mid-forge
    PostGameOpResult recoverPendingForgeIfAny(
        int64_t& inOutXu,
        int32_t& inOutBloodStones,
        int32_t bagUsed,
        int32_t bagMax,
        const swords::SwordTrialSystem& trialSys,
        combat::UnifiedCombatSaveBlob& combatSave);

    // Record bidirectional world switch (Original NS3 <-> Huyet Nguyet) post-ending
    PostGameOpResult recordWorldSwitch(int32_t fromMapId, int32_t toMapId);

    // Isolated Journey A -> New Game B and Restore A
    PostGameOpResult startNewJourneyIsolated(const std::string& newJourneyId);
    PostGameOpResult restoreJourney(const std::string& targetJourneyId);

    // Explicit save & reload for persistence verification
    PostGameOpResult persistNow();
    PostGameOpResult reloadFromDisk();

    void setRecoveryLocked(bool locked) { recoveryLocked_ = locked; }
    bool isRecoveryLocked() const { return recoveryLocked_; }
    const PostGameState& state() const { return state_; }

private:
    PostGameOpResult checkWritable() const;
    std::string stateFilePathForJourney(const std::string& journeyId) const;
    bool writeFileAtomic(const std::string& path, const std::string& content) const;
    bool readFileText(const std::string& path, std::string& out) const;
    std::string serializeState(const PostGameState& s) const;
    bool deserializeState(const std::string& json, PostGameState& out) const;
    void recomputePhase();

    std::string saveRootDir_;
    bool recoveryLocked_ = false;
    PostGameState state_;
};

} // namespace postgame
} // namespace ns3
