#pragma once
#include "difficulty_config.hpp"
#include "difficulty_flag.hpp"
#include "difficulty_persistence.hpp"
#include "difficulty_types.hpp"
#include <cstdint>
#include <string>
#include <unordered_set>

namespace ns3 {
namespace difficulty {

struct ScaledEntityStats {
    int32_t maxHp = 100;
    int32_t atk = 10;
    bool difficultyApplied = false;
    bool skippedDoubleScaling = false;
    ScalingOrigin origin = ScalingOrigin::STATIC_TABLE;
};

struct HeroComputedStats {
    int32_t atk = 24;
    int32_t def = 8;
    int32_t maxHp = 200;
    int32_t maxMp = 100;
    float critRate = 0.16f;
    float critDamage = 1.65f;
    int32_t armorPenPct = 5;
    float atkSpeedMult = 1.0f;
    float moveSpeedMult = 1.0f;
    float skillDamageBonusPct = 0.0f;
};

struct SwordHitEvalInput {
    uint64_t hitInstanceId = 0;   // Deduplicates multi-trigger on same hit
    int32_t swordId = 0;          // 0..5
    int32_t heroAtk = 40;
    int32_t heroMaxHp = 500;
    int32_t targetDef = 20;
    int32_t targetCount = 1;      // >= 1
    int32_t facingDir = 1;        // +1 right, -1 left
    bool isComboFinisher = false;
    bool perfectDodgeBuff = false;
    bool awakeningActive = false;
    bool targetIsBoss = false;
    bool isMumutaro = false;
    bool mumutaroNormalSwordImmune = false;
    float elapsedSec = 0.0f;
    uint32_t rollSeed = 0;
};

struct SwordHitEvalResult {
    int32_t finalDamage = 0;
    int32_t dotDamageTotal = 0;
    int32_t lifestealHealed = 0;
    float appliedCcSec = 0.0f;
    bool isCrit = false;
    bool blockedByImmunity = false;
    bool deduplicatedHit = false;
    bool ccBlockedByDr = false;
};

struct SkillBalanceEvalInput {
    int32_t slotIndex = 0;        // 0=Key1, 1=Key3, 2=Key7, 3=Key9
    int32_t skillLevel = 1;       // 0..5
    int32_t swordId = 0;          // 0..5
    int32_t currentMp = 100;
    float currentCooldownSec = 0.0f;
    float currentRage = 0.0f;
    bool hasBloodMoonSet2pc = false;
    int32_t targetCount = 1;
};

struct SkillBalanceEvalResult {
    bool allowed = false;
    int32_t finalDamage = 0;
    int32_t mpSpent = 0;
    float cooldownAppliedSec = 0.0f;
    bool rageConsumed = false;
    bool lv5SpecialActive = false;
    bool cloneDuplicatesExpOrLoot = false; // ALWAYS false
    std::string blockReason;
};

class DifficultyBalanceEngine {
public:
    DifficultyBalanceEngine();

    DifficultyConfigStore& config() { return config_; }
    const DifficultyConfigStore& config() const { return config_; }
    DifficultyPersistence& persistence() { return persistence_; }
    const DifficultyPersistence& persistence() const { return persistence_; }

    // Bind save directory and active journey (A/B isolated)
    void bindSaveRootDir(const std::string& saveRootDir);
    DifficultyStateRecord bindActiveJourney(const std::string& journeyId);
    const DifficultyStateRecord& activeRecord() const { return activeRecord_; }
    DifficultyLevel activeDifficulty() const;

    // New Game flow
    bool registerNewGameJourney(const std::string& journeyId);
    bool needsNewGameDifficultySelection(const std::string& journeyId) const;
    bool confirmNewGameDifficulty(const std::string& journeyId,
                                  DifficultyLevel chosen,
                                  PersistenceFaultPoint fault = PersistenceFaultPoint::NONE);

    // Sync world domain (0=Original, 1=Huyet Nguyet, 2=Trial Arena) without mutating difficulty
    void syncWorldDomain(int32_t worldDomain);

    // In-game Menu -> Settings -> Difficulty change with all 6 blockers + confirmation + atomic save
    DifficultyChangeResult requestDifficultyChange(
        DifficultyLevel targetLevel,
        const DifficultyChangeContext& ctx,
        PersistenceFaultPoint fault = PersistenceFaultPoint::NONE);

    // Entity scaling — guarantees difficulty is applied AT MOST ONCE (no double scaling)
    ScaledEntityStats applyEntityDifficultyOnce(
        int32_t baseMaxHp,
        int32_t baseAtk,
        EnemyTier tier,
        ScalingOrigin origin,
        bool alreadyDifficultyScaled) const;

    // Boss phase gate clamp: prevents a single huge hit from skipping mandatory story phases
    int32_t clampBossPhaseDamage(
        int32_t currentHp,
        int32_t maxHp,
        int32_t incomingDamage,
        int32_t totalPhases,
        int32_t currentPhase) const;

    // Telegraph duration scaling (never faster than human-reactable minTelegraphSecFloor)
    float computeTelegraphDuration(float baseTelegraphSec) const;

    // Mob group aggression cap
    int32_t maxSimultaneousMobAttackers() const;
    float bossAggressionMultiplier() const;
    float animationSpeedMultiplier() const { return config_.guardrails().animationSpeedInvariant; }
    int32_t physicsStepHz() const { return config_.guardrails().physicsStepHzInvariant; }

    // Idempotent Hero stat recomputation (changing swords/equipment never stacks stats)
    HeroComputedStats recomputeHeroStatsIdempotent(
        int32_t heroLevel,
        int32_t swordId,
        int32_t weaponEnhanceLv,
        int32_t armorAtkBonus,
        int32_t armorDefBonus,
        int32_t armorHpBonus,
        int32_t armorMpBonus,
        bool bloodMoonSet2pc) const;

    // Encounter reward lock (locks difficulty at combat start so late switches cannot exploit rewards)
    void beginEncounterRewardLock(uint64_t encounterId);
    void clearEncounterRewardLock();
    const EncounterRewardLock& encounterLock() const { return encounterLock_; }

    // Reward scaling (EXP/Xu for combat/quests only; NEVER scales shop, refund, conversion, or unique rewards)
    int64_t computeScaledReward(int64_t baseAmount, RewardCategory category) const;

    // 6-Sword combat evaluation with hit deduplication, lifesteal cap, and Boss CC diminishing returns
    SwordHitEvalResult evaluateSwordHit(
        const SwordHitEvalInput& in,
        BossCcState* bossCcState = nullptr);

    // Tick Boss CC DR reset timer & lifesteal window
    void tickCombatTimers(float dtSec, BossCcState* bossCcState = nullptr);
    void resetHitDeduplicationWindow();

    // 4-Skill (Keys 1/3/7/9, Lv 0..5) evaluation
    SkillBalanceEvalResult evaluateSkillCast(const SkillBalanceEvalInput& in) const;

private:
    static int32_t safeScaleInt32(int32_t baseVal, int32_t pct);
    static int64_t safeScaleInt64(int64_t baseVal, int32_t pct);

    DifficultyConfigStore config_;
    DifficultyPersistence persistence_;
    DifficultyStateRecord activeRecord_;
    EncounterRewardLock encounterLock_;

    // Runtime anti-exploit state
    std::unordered_set<uint64_t> seenHitIds_;
    float lifestealWindowAccumSec_ = 0.0f;
    int32_t lifestealHealedInWindow_ = 0;
    float lastBloodMoonHealTimeSec_ = -10.0f;
};

} // namespace difficulty
} // namespace ns3
