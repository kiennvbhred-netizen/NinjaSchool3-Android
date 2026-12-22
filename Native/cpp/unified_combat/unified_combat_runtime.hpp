#pragma once
#include "shared_combat_controller.hpp"
#include "unified_persistence_bridge.hpp"
#include "../sword_trials/sword_trial_system.hpp"
#include "../skill_progression/skill_progression_system.hpp"
#include <cstdint>
#include <memory>
#include <string>

namespace ns3 {
namespace combat {

constexpr int32_t kRenderIntBufferLenV2 = 24;
constexpr int32_t kArenaSceneIntBufferLenLegacy = 16;
constexpr int32_t kArenaSceneIntBufferLen = 20;
constexpr int32_t kSkillStatsIntBufferLen = 32; // 4 skills x 8 ints
constexpr int32_t kArenaExitSyncIntBufferLen = 6; // [mapId, x, y, hp, mp, heroDead]

struct CdeRenderSnapshot {
    int32_t active = 0;
    int32_t arenaId = 0; // 0 = world, 201..204 = trial arena
    int32_t heroX = 112;
    int32_t heroY = 206;
    int32_t equippedSwordId = 0;
    int32_t ownedSwordsMask = 1;
    int32_t rageInt = 0;
    int32_t hp = 500;
    int32_t mp = 200;
    int32_t bossHp = 0;
    int32_t bossMaxHp = 0;
    int32_t bossPhase = 1;
    int32_t bossAnimFrame = 0; // 0..7 matching boss_20x_sheet.png
    int32_t puzzleRemaining = 0;
    int32_t skillLevels[4] = {0, 0, 0, 0};
    int32_t availableSkillPoints = 0;
    int32_t jsonConfigsLoaded = 0;
    int32_t durableSaveAttached = 0; // 0 = RAM test double or locked, 1 = verified durable storage active
    // 4.0CDE Fix2/Fix3/Fix4/Fix5: Canonical OriginalMotion (fn146 / G[43] / G[78] / attacks.json) state
    int32_t originalPoseId = 13;      // G[43] pose index
    int32_t originalWeaponFrame = -1; // G[78] weapon frame (-1 = hidden/idle, 0..14 = attack frame)
    int32_t heroFacingDir = 1;        // +1 right, -1 left
    int32_t originalComboActive = 0;  // 0 = single slash, 1 = combo 2 chain (w6..w11)
};

class UnifiedCombatRuntime {
public:
    static UnifiedCombatRuntime& instance();

    bool loadConfigsFromJson(
        const std::string& swordsJson,
        const std::string& trialsJson,
        const std::string& skillsJson,
        const std::string& balanceJson);

    // Durable atomic file storage keyed strictly by authoritative B3 journeyId (BUG-40CDE-F4-01)
    bool attachDurableStorage(
        const std::string& saveRootDir,
        const std::string& journeyId,
        bool identityVerified,
        bool recoveryLocked);

    // Explicitly clears RAM combat/progression state & detaches file bridge (e.g. New Game / recovery lock / B3 switch)
    void detachAndResetRamState();
    const std::string& boundJourneyId() const { return boundJourneyId_; }

    // Attach external durable persistence bridge (e.g., B3TransactionalPersistenceAdapter)
    void attachDurablePersistenceBridge(IUnifiedPersistenceBridge* externalBridge);
    bool isDurableSaveAttached() const;

    // Sync unlocked swords/skills & minimum SP from verified host/quest progression (monotonic)
    void syncProgressionFromHost(uint32_t ownedSwordsMask, uint32_t unlockedSkillsMask, int32_t minSkillPoints);

    // 4.0CDE Fix5 (BUG-40CDE-F4-03): Real runtime gameplay skill unlock & milestone SP evaluator.
    // Returns bitmask of newly unlocked skills (bits 0..3 for keys 1/3/7/9).
    uint32_t evaluateGameplaySkillUnlocks(
        const skills::SkillQuestContext& ctx,
        uint32_t worldMilestoneMask = 0u);

    // 4.0CDE Fix5 (BUG-40CDE-F4-04): Evaluate original Echigo/Oshin shop weapon slot (G[238] = 2/3/4).
    // Returns ShopDisplayMode int (0=PURCHASABLE, 1=QUEST_HINT, 2=ALREADY_OWNED_HINT).
    int32_t evaluateOriginalShopWeapon(int32_t originalShopIndex, int32_t* outLinkedArenaId = nullptr) const;
    std::string getOriginalShopWeaponHintVi(int32_t originalShopIndex) const;

    // World-mode lightweight tick: advances ONLY OriginalMotion weapon cadence (single-owner combat!)
    void stepOriginalMotionOnly(float dtSeconds, float moveX, bool attackPressed);

    // Arena-mode authoritative tick: single simulation owner inside isolated Trial Arenas 201..204
    void stepGameplay(float dtSeconds, const CombatInputFrame& input);

    // Enter isolated arena importing live hero HP/MP and return point (NO free heal, BLOCKS entry at HP <= 0!)
    bool enterTrialArenaWithHeroState(
        int32_t trialIndex,
        int32_t hostMapId,
        int32_t hostX,
        int32_t hostY,
        int32_t hostHp,
        int32_t hostMaxHp,
        int32_t hostMp,
        int32_t hostMaxMp);
    bool enterTrialArena(int32_t trialIndex);
    void exitTrialArena();

    // 4.0CDE Fix5 (BUG-40CDE-F4-02): Consume exact post-arena Hero state strictly once (idempotent).
    // Returns true if an unconsumed exit snapshot was present and written to out params.
    bool consumeArenaExitHeroState(
        int32_t& outMapId,
        int32_t& outX,
        int32_t& outY,
        int32_t& outHp,
        int32_t& outMp,
        bool& outHeroDead);
    bool hasPendingArenaExitSync() const { return hasPendingExitSync_; }

    bool interactPuzzle();
    bool equipSword(int32_t swordId);
    bool upgradeSkill(int32_t slotIndex);
    bool unlockSkillViaQuest(int32_t slotIndex, skills::SkillQuestContext& ctx, std::string& outNote);
    bool castSkillWithContactCheck(int32_t slotIndex, int32_t targetsInHitbox);

    // Real per-skill hitbox range in unified logical arena space (480x240)
    static float skillHitRange(int32_t slotIndex);

    CdeRenderSnapshot captureRenderSnapshot() const;
    int32_t fillRenderIntBuffer(int32_t* outBuf, int32_t maxLen) const;
    int32_t fillArenaSceneBuffer(int32_t* outBuf, int32_t maxLen) const;
    int32_t fillSkillStatsBuffer(int32_t* outBuf, int32_t maxLen) const;

    int32_t returnMapId() const { return returnMapId_; }
    int32_t returnX() const { return returnX_; }
    int32_t returnY() const { return returnY_; }
    bool isHeroDeadInArena() const { return heroDeadInArena_; }

    UnifiedCombatSaveBlob& mutableSave() { return save_; }
    const UnifiedCombatSaveBlob& save() const { return save_; }
    SharedCombatController& controller() { return controller_; }
    swords::SwordTrialSystem& trials() { return trials_; }
    skills::SkillProgressionSystem& skills() { return skills_; }
    bool persistSaveNow() { return persistSave(); }

private:
    UnifiedCombatRuntime();
    int32_t mapBossStateToSheetFrame() const;
    int32_t computeArenaHeroAnimState() const;
    void stepOriginalMotionAttack(float dtSeconds, float moveX, bool attackPressed);
    bool persistSave();
    void syncCooldownsToSave();
    void syncCooldownsFromSave();
    void resetCombatSessionState(const std::string& newJourneyId);

    SharedCombatController controller_;
    swords::SwordTrialSystem trials_;
    skills::SkillProgressionSystem skills_;
    InMemoryPersistenceBridge qaBridge_;
    std::unique_ptr<FilePersistenceBridge> fileBridge_;
    IUnifiedPersistenceBridge* externalBridge_ = nullptr;
    UnifiedCombatSaveBlob save_;
    std::string boundJourneyId_;

    bool configsLoaded_ = false;
    bool bossAttackHitAppliedThisCycle_ = false;
    bool heroDeadInArena_ = false;
    float bossX_ = swords::kArenaBossStartX;
    float bossY_ = swords::kArenaGroundY;
    int32_t bossFacing_ = -1;
    float telegraphX0_ = 0.0f;
    float telegraphX1_ = 0.0f;

    // Preserved host return point & idempotent post-arena HP/MP sync snapshot (BUG-40CDE-F4-02)
    int32_t returnMapId_ = 101;
    int32_t returnX_ = 112;
    int32_t returnY_ = 206;
    bool hasPendingExitSync_ = false;
    int32_t lastExitHp_ = 0;
    int32_t lastExitMp_ = 0;
    bool lastExitHeroDead_ = false;

    // 4.0CDE OriginalMotion attacks.json cadence state (zero hitbox/balance modification)
    int32_t origPoseId_ = 13;
    int32_t origWeaponFrame_ = -1;
    int32_t heroFacingDir_ = 1;
    bool origAttackPlaying_ = false;
    bool origComboChained_ = false;
    int32_t origStepIndex_ = 0;
    float origStepElapsedMs_ = 0.0f;
};

} // namespace combat
} // namespace ns3
