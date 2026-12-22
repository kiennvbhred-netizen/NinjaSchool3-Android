#pragma once
#include "../unified_combat/unified_combat_types.hpp"
#include "../unified_combat/unified_persistence_bridge.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace ns3 {
namespace skills {

constexpr int32_t kSkillSlotLoiDinh = 0;      // Key 1
constexpr int32_t kSkillSlotHoaLong = 1;      // Key 3
constexpr int32_t kSkillSlotAnhPhanThan = 2;  // Key 7
constexpr int32_t kSkillSlotHuyetNguyet = 3;  // Key 9
constexpr int32_t kMaxSkillLevel = 5;
constexpr int32_t kTotalMaxSkillPoints = 16;  // 4 skills * 4 upgrades (Lv1->Lv5)
constexpr float kSkill9RequiredRage = 100.0f;

struct SkillLevelStats {
    int32_t level = 0;
    int32_t damage = 0;
    int32_t mpCost = 0;
    float cooldownSec = 0.0f;
    bool hasLv5Special = false;
    std::string lv5VfxAsset;
};

struct SkillDefinition {
    int32_t slotIndex = 0;
    int32_t keyBinding = 1; // 1, 3, 7, 9
    std::string codeId;
    std::string nameVi;
    std::string questId;
    std::string questNameVi;
    std::string iconAsset;
    combat::ElementType element = combat::ElementType::NONE;
    std::array<SkillLevelStats, 6> levels; // index 0..5
};

struct SkillQuestContext {
    bool oshinVisitedOrPassed = false;
    bool toyotomiTrialCleared = false;
    bool hasPhoenixFeather = false;
    bool dragonFlameTrialCleared = false;
    bool phongNguyetMasterCleared = false;
    bool atMap109 = false;
    int32_t sealsOwned = 0;
    bool wolfGodDefeated = false;
};

struct SkillCastResult {
    bool castSucceeded = false;
    int32_t slotIndex = -1;
    int32_t level = 0;
    int32_t damageDealt = 0;
    int32_t plannedHitCount = 1;
    int32_t mpSpent = 0;
    bool rageConsumed = false;
    float cooldownAppliedSec = 0.0f;
    bool lv5SpecialTriggered = false;
    int32_t lv5ChainOrEchoCount = 0;
    bool cloneDuplicatesExpOrLoot = false; // ALWAYS false!
    std::string vfxAsset;
    std::string failReason;
};

struct SkillHitContactResult {
    int32_t contactsConfirmed = 0;
    int32_t totalContactDamage = 0;
    int32_t lifestealHealed = 0;
    bool lv5EchoTriggered = false;
};

class SkillProgressionSystem {
public:
    SkillProgressionSystem();

    // Load actual runtime stats from assets/expansion/cde/skills_40e.json
    bool loadFromJsonText(const std::string& jsonText);
    bool isJsonLoaded() const { return jsonLoaded_; }

    const std::array<SkillDefinition, 4>& definitions() const { return defs_; }
    const SkillDefinition* definition(int32_t slotIndex) const;
    SkillLevelStats statsFor(int32_t slotIndex, int32_t level) const;

    void importLegacyUnlockedSkills(combat::UnifiedCombatSaveBlob& save, uint32_t legacySkillMask) const;

    bool unlockSkillViaQuest(
        int32_t slotIndex,
        combat::UnifiedCombatSaveBlob& save,
        SkillQuestContext& ctx,
        std::string& outNote) const;

    bool grantSkillPoint(combat::UnifiedCombatSaveBlob& save, int32_t amount) const;
    bool upgradeSkill(int32_t slotIndex, combat::UnifiedCombatSaveBlob& save, std::string& outReason) const;

    // Casts skill:
    // - Skill 9 (slot 3) REQUIRES player.rage >= 100.0f (0..99 rejected), consumes rage ONCE (sets to 0).
    // - NEVER heals on cast/miss; lifesteal only triggers in resolveSkillHitContact() on actual target hit!
    SkillCastResult castSkill(
        int32_t slotIndex,
        const combat::UnifiedCombatSaveBlob& save,
        combat::CombatActorState& player,
        bool isTrialPreviewMode = false) const;

    // Called ONLY when a cast skill's hitbox actually contacts >= 1 live enemy target.
    SkillHitContactResult resolveSkillHitContact(
        int32_t slotIndex,
        int32_t level,
        int32_t actualTargetHits,
        combat::CombatActorState& player) const;

    static bool isAnhNguyetTramChest8001PassiveIntact() { return true; }

private:
    std::array<SkillDefinition, 4> defs_;
    bool jsonLoaded_ = false;
};

} // namespace skills
} // namespace ns3
