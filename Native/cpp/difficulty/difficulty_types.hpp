#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#ifndef NS3_UNIFIED_DIFFICULTY_QA
#define NS3_UNIFIED_DIFFICULTY_QA 0
#endif

namespace ns3 {
namespace difficulty {

enum class DifficultyLevel : int32_t {
    EASY = 0,
    NORMAL = 1,
    HARD = 2
};

inline const char* difficultyCode(DifficultyLevel lv) {
    switch (lv) {
        case DifficultyLevel::EASY: return "EASY";
        case DifficultyLevel::NORMAL: return "NORMAL";
        case DifficultyLevel::HARD: return "HARD";
    }
    return "NORMAL";
}

inline const char* difficultyNameVi(DifficultyLevel lv) {
    switch (lv) {
        case DifficultyLevel::EASY: return "DỄ";
        case DifficultyLevel::NORMAL: return "THƯỜNG";
        case DifficultyLevel::HARD: return "KHÓ";
    }
    return "THƯỜNG";
}

inline bool isValidDifficultyInt(int32_t raw) {
    return raw >= 0 && raw <= 2;
}

inline DifficultyLevel difficultyFromIntSafe(int32_t raw, bool* outFallback = nullptr) {
    if (raw == 0) { if (outFallback) *outFallback = false; return DifficultyLevel::EASY; }
    if (raw == 1) { if (outFallback) *outFallback = false; return DifficultyLevel::NORMAL; }
    if (raw == 2) { if (outFallback) *outFallback = false; return DifficultyLevel::HARD; }
    if (outFallback) *outFallback = true;
    return DifficultyLevel::NORMAL;
}

inline DifficultyLevel difficultyFromCodeSafe(const std::string& code, bool* outFallback = nullptr) {
    if (code == "EASY" || code == "easy") { if (outFallback) *outFallback = false; return DifficultyLevel::EASY; }
    if (code == "NORMAL" || code == "normal") { if (outFallback) *outFallback = false; return DifficultyLevel::NORMAL; }
    if (code == "HARD" || code == "hard") { if (outFallback) *outFallback = false; return DifficultyLevel::HARD; }
    if (outFallback) *outFallback = true;
    return DifficultyLevel::NORMAL;
}

enum class ScalingOrigin : int32_t {
    STATIC_TABLE = 0,     // Original NS3 mobs/bosses & Trial Arena 201..204 fixed stats
    HERO_AUTO_SCALED = 1  // Huyet Nguyet HD CombatSystem::scaleEntityForHero()
};

enum class EnemyTier : int32_t {
    NORMAL_MOB = 0,
    ELITE_MOB = 1,
    BOSS = 2
};

enum class RewardCategory : int32_t {
    COMBAT_MOB_EXP = 0,
    COMBAT_MOB_XU = 1,
    COMBAT_BOSS_EXP = 2,
    COMBAT_BOSS_XU = 3,
    QUEST_EXP = 4,
    QUEST_XU = 5,
    SHOP_TRADE_XU = 6,       // NEVER scaled by difficulty
    REFUND_XU = 7,           // NEVER scaled by difficulty
    SAVE_CONVERSION_XU = 8,  // NEVER scaled by difficulty
    UNIQUE_REWARD = 9        // Tam An, SP, 6 Swords, Quest Items — NEVER scaled
};

enum class DifficultyChangeBlockReason : int32_t {
    NONE = 0,
    FEATURE_DISABLED = 1,
    NOT_CONFIRMED = 2,
    IN_COMBAT = 3,
    IN_BOSS_FIGHT = 4,
    IN_TRIAL_ARENA = 5,
    WORLD_TRANSITIONING = 6,
    SAVE_TRANSACTION_ACTIVE = 7,
    IN_CUTSCENE_OR_QTE = 8,
    INVALID_LEVEL = 9,
    PERSISTENCE_FAILED = 10
};

enum class PersistenceFaultPoint : int32_t {
    NONE = 0,
    CRASH_AFTER_TMP_WRITE = 1,
    CRASH_BEFORE_RENAME = 2,
    CORRUPT_PRIMARY_FILE = 3
};

struct DifficultyProfile {
    DifficultyLevel level = DifficultyLevel::NORMAL;
    std::string code = "NORMAL";
    std::string nameVi = "THƯỜNG";
    std::string subtitleVi;
    std::string shortDescVi;
    std::string rewardInfoVi;
    int32_t mobHpPct = 100;
    int32_t mobDamagePct = 100;
    int32_t bossHpPct = 100;
    int32_t bossDamagePct = 100;
    int32_t expPct = 100;
    int32_t xuPct = 100;
    float telegraphTimeMult = 1.0f;
    float mobGroupAggressionMult = 1.0f;
    float bossAggressionMult = 1.0f;
    int32_t maxSimultaneousMobAttackers = 3;
    bool preserveAllBossPhases = true;
};

struct SwordBalanceProfile {
    int32_t id = 0; // 0..5
    std::string codeId;
    std::string nameVi;
    int32_t baseAtk = 24;
    float atkSpeedMult = 1.0f;
    float reachPx = 48.0f;
    int32_t critBonusPct = 5;
    int32_t armorPenPct = 5;
    float dotDpsRatio = 0.0f;
    float ccDurationSec = 0.0f;
    float lifestealPct = 0.0f;
    float singleTargetMult = 1.0f;
    float multiTargetMult = 1.0f;
};

struct BalanceGuardrails {
    float minTelegraphSecFloor = 0.38f;
    float animationSpeedInvariant = 1.0f;
    int32_t physicsStepHzInvariant = 60;
    float maxTotalLifestealPctMaxHpPerSec = 0.065f;
    float bloodMoonLifestealPctMaxHpPerSec = 0.045f;
    float bloodMoonLifestealInternalCdSec = 0.35f;
    float bossCcImmunityResetSec = 8.0f;
    std::array<float, 4> bossCcDr{1.0f, 0.5f, 0.25f, 0.0f};
    bool bossPhaseClampEnabled = true;
    bool cloneDuplicatesExpOrLoot = false;
};

struct EncounterRewardLock {
    uint64_t encounterId = 0;
    bool active = false;
    DifficultyLevel lockedLevel = DifficultyLevel::NORMAL;
};

struct BossCcState {
    int32_t consecutiveApplications = 0;
    float resetTimerSec = 0.0f;
    bool immune = false;
};

struct DifficultyChangeContext {
    std::string journeyId;
    bool confirmed = false;
    bool inCombat = false;
    bool inBossFight = false;
    bool inTrialArena = false;
    bool worldTransitioning = false;
    bool saveTransactionActive = false;
    bool inCutsceneOrQte = false;
    bool inSafeZone = true; // Village / Shrine preferred
};

struct DifficultyChangeResult {
    bool applied = false;
    DifficultyChangeBlockReason blockReason = DifficultyChangeBlockReason::NONE;
    DifficultyLevel previousLevel = DifficultyLevel::NORMAL;
    DifficultyLevel currentLevel = DifficultyLevel::NORMAL;
    bool nonSafeZoneAdvisory = false;
    // Strict side-effect invariants (all MUST remain false on difficulty change)
    bool healedHero = false;
    bool respawnedBoss = false;
    bool resetChests = false;
    bool resetQuests = false;
    bool changedHeroLevel = false;
    bool duplicatedItems = false;
    std::string messageVi;
};

struct DifficultyStateRecord {
    std::string journeyId;
    DifficultyLevel level = DifficultyLevel::NORMAL;
    bool userExplicitlySelected = false; // false for legacy saves, true after New Game choice or Settings change
    int32_t worldDomain = 0;             // synced across Original (0), Huyet Nguyet (1), Arena (2)
    uint64_t revision = 0;
    bool recoveredFromFallback = false;
};

} // namespace difficulty
} // namespace ns3
