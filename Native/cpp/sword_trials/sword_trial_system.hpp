#pragma once
#include "../unified_combat/unified_combat_types.hpp"
#include "../unified_combat/unified_persistence_bridge.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ns3 {
namespace swords {

constexpr int32_t kArenaIdWind = 201;
constexpr int32_t kArenaIdIce = 202;
constexpr int32_t kArenaIdFire = 203;
constexpr int32_t kArenaIdThunder = 204;

// Unified logical arena geometry matching Huyet Nguyet HD (height=240, groundY=206).
// 4.0CDE Fix5 (BUG-40CDE-F4-08): Compact 480px width keeps Hero (112), Puzzle (185..265),
// and Boss (300) cleanly framed inside both 1280x720 (vw=427) and 1600x720 (vw=533),
// clear of left Hero HUD and right-side CombatControls skill buttons (1/3/7/9).
constexpr float kArenaWorldWidth = 480.0f;
constexpr float kArenaGroundY = 206.0f;
constexpr float kArenaHeroStartX = 140.0f; // 4.0BI Fix1 (BUG-40BI-04): clear of 16:9 left joystick (>=125 screen X), y=206 preserved
constexpr float kArenaBossStartX = 300.0f;

enum class TrialState : int32_t {
    LOCKED = 0,
    AVAILABLE = 1,
    IN_PROGRESS = 2,
    COMPLETED = 3
};

enum class BossActionState : int32_t {
    IDLE = 0,
    TELEGRAPH = 1,
    ACTIVE = 2,
    RECOVERY = 3,
    STAGGERED = 4,
    DEFEATED = 5
};

enum class ShopDisplayMode : int32_t {
    PURCHASABLE = 0,
    QUEST_HINT = 1,
    ALREADY_OWNED_HINT = 2
};

struct SwordSpec {
    combat::SwordId id = combat::SwordId::KATANA;
    std::string codeId;
    std::string nameVi;
    combat::ElementType element = combat::ElementType::NONE;
    std::string colorHex;
    int32_t baseAttack = 25;
    int32_t critBonusPct = 0;
    float moveSpeedMult = 1.0f;
    std::string tacticalRole;
    std::string assetPath;
};

struct BossRuntime {
    int32_t arenaId = 0;
    std::string bossId;
    std::string nameVi;
    int32_t hp = 0;
    int32_t maxHp = 0;
    int32_t phase = 1;
    BossActionState actionState = BossActionState::IDLE;
    int32_t currentSkillIndex = 0; // 0..2 (>=3 distinct skills per boss)
    float stateTimerSec = 0.0f;
    bool shieldOrOverheatActive = false;
    std::array<std::string, 3> skillNames;
};

struct ArenaRuntime {
    int32_t arenaId = 0;
    int32_t trialIndex = -1; // 0..3
    bool active = false;
    int32_t puzzleTotalCount = 0;
    int32_t puzzleTargetsRemaining = 0;
    bool puzzleCompleted = false;
    bool copperWireCut = false;
    std::vector<float> puzzleInitialPositionsX; // All arena mechanism slots (for locked/activated rendering)
    std::vector<float> puzzlePositionsX;        // Remaining unactivated mechanism slots
    combat::SwordId requiredPuzzleSword = combat::SwordId::KATANA;
    combat::SwordId rewardSword = combat::SwordId::PHONG_KIEM;
    std::vector<combat::AABB> walls;
    BossRuntime boss;
};

struct ShopItemView {
    std::string itemId;
    ShopDisplayMode mode = ShopDisplayMode::PURCHASABLE;
    std::string hintTextVi;
    int32_t linkedArenaId = 0;
};

class SwordTrialSystem {
public:
    SwordTrialSystem();

    const std::vector<SwordSpec>& allSwords() const { return swords_; }
    const SwordSpec* findSword(combat::SwordId id) const;

    // Validate & apply sword equip
    bool equipSword(combat::UnifiedCombatSaveBlob& save, combat::SwordId id) const;

    // Official post-game 4.0J forging integration hook for Sword 5 (never auto-granted from arenas 201..204)
    bool grantBloodMoonSwordFromPostGame40J(combat::UnifiedCombatSaveBlob& save, bool postGameForgeVerified) const;

    // Import legacy save ownership (keeps previously bought swords, never strips them)
    void importLegacySwordOwnership(combat::UnifiedCombatSaveBlob& save, uint32_t legacyOwnedMask) const;

    // Shop conversion: exact 3 original shop elemental swords (NS3_WPN_2/3/4) -> QUEST_HINT; other items -> PURCHASABLE
    ShopItemView evaluateShopItem(const std::string& itemId, const combat::UnifiedCombatSaveBlob& save) const;

    // Trial lifecycle (Arena IDs 201..204 — zero collision with Map 101..112)
    bool canEnterTrial(int32_t trialIndex, const combat::UnifiedCombatSaveBlob& save, std::string& outReason) const;
    bool startTrial(int32_t trialIndex, combat::UnifiedCombatSaveBlob& save);
    bool interactPuzzle(combat::SwordId equippedSword);
    void tickArena(float dtSeconds);
    combat::HitResult strikeBoss(int32_t rawDamage, combat::SwordId equippedSword, uint32_t rollSeed);
    bool completeCurrentTrialIfDefeated(combat::UnifiedCombatSaveBlob& save, bool& outDuplicatePrevented);
    void exitOrResetArena();

    const ArenaRuntime& arena() const { return arena_; }

private:
    std::vector<SwordSpec> swords_;
    ArenaRuntime arena_;
};

} // namespace swords
} // namespace ns3
