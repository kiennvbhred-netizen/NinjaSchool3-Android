#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#ifndef NS3_UNIFIED_COMBAT_QA
#define NS3_UNIFIED_COMBAT_QA 0
#endif

namespace ns3 {
namespace combat {

constexpr float FIXED_DT = 1.0f / 60.0f;
constexpr int kMaxSkillSlots = 4;
constexpr int kMaxSwords = 6; // 0:Katana, 1:Wind, 2:Ice, 3:Fire, 4:Thunder, 5:BloodMoon

enum class WorldDomain : int32_t {
    ORIGINAL_WORLD = 0,
    BLOOD_MOON_WORLD = 1,
    SWORD_TRIAL_ARENA = 2
};

enum class ElementType : int32_t {
    NONE = 0,
    WIND = 1,
    ICE = 2,
    FIRE = 3,
    THUNDER = 4,
    BLOOD_MOON = 5
};

enum class StatusEffectType : int32_t {
    NONE = 0,
    BLEED = 1,
    FREEZE_SLOW = 2,
    BURN = 3,
    SHOCK = 4,
    STUN = 5
};

enum class SwordId : int32_t {
    NONE = -1,
    KATANA = 0,
    PHONG_KIEM = 1,
    HAN_BANG_KIEM = 2,
    HOA_LONG_KIEM = 3,
    LOI_THIEN_KIEM = 4,
    HUYET_NGUYET_KIEM = 5
};

struct AABB {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool intersects(const AABB& o) const {
        return (x < o.x + o.w) && (x + w > o.x) && (y < o.y + o.h) && (y + h > o.y);
    }
};

struct ActiveProjectile {
    int32_t id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float ttl = 0.0f;
    int32_t damage = 0;
    ElementType element = ElementType::NONE;
    bool fromPlayer = true;
};

struct ActiveVfx {
    std::string id;
    float x = 0.0f;
    float y = 0.0f;
    float ttl = 0.0f;
};

struct StatusInstance {
    StatusEffectType type = StatusEffectType::NONE;
    float remainingSec = 0.0f;
    float tickAccumSec = 0.0f;
    int32_t dmgPerTick = 0;
};

struct CombatActorState {
    float x = 120.0f;
    float y = 520.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float width = 44.0f;
    float height = 64.0f;
    int32_t facing = 1; // 1 = right, -1 = left

    int32_t hp = 500;
    int32_t maxHp = 500;
    int32_t mp = 200;
    int32_t maxMp = 200;

    float rage = 0.0f; // 0..100
    bool awakeningActive = false;
    float awakeningRemainingSec = 0.0f;

    bool grounded = true;
    int32_t jumpsUsed = 0;
    int32_t maxJumps = 2;

    float dashTimerSec = 0.0f;
    float dashCooldownSec = 0.0f;
    float invulnTimerSec = 0.0f;
    float perfectDodgeWindowSec = 0.0f;
    bool perfectDodgeTriggered = false;

    int32_t comboStep = 0; // 0..3
    float comboWindowSec = 0.0f;
    float attackCooldownSec = 0.0f;

    SwordId equippedSword = SwordId::KATANA;
    std::array<float, kMaxSkillSlots> skillCooldownSec{0.0f, 0.0f, 0.0f, 0.0f};
    std::vector<StatusInstance> statuses;

    AABB bounds() const { return {x, y, width, height}; }
};

struct CombatInputFrame {
    float moveX = 0.0f; // -1..1
    bool jumpPressed = false;
    bool dashPressed = false;
    bool attackPressed = false;
    bool awakenPressed = false;
    int32_t skillSlotPressed = -1; // 0..3 for keys 1,3,7,9
};

struct CombatSnapshot {
    int32_t schemaVersion = 1;
    WorldDomain sourceWorld = WorldDomain::ORIGINAL_WORLD;
    int32_t hp = 500;
    int32_t maxHp = 500;
    int32_t mp = 200;
    int32_t maxMp = 200;
    float rage = 0.0f;
    bool awakeningActive = false;
    float awakeningRemainingSec = 0.0f;
    SwordId equippedSword = SwordId::KATANA;
    std::array<float, kMaxSkillSlots> skillCooldownSec{0.0f, 0.0f, 0.0f, 0.0f};
};

struct HitResult {
    int32_t finalDamage = 0;
    bool isCrit = false;
    bool blockedByImmunity = false;
    bool qteTriggered = false;
    int32_t lifestealHealed = 0;
    StatusEffectType appliedStatus = StatusEffectType::NONE;
    std::string note;
};

struct MumutaroBossContext {
    bool isMumutaro = false;
    bool normalSwordImmunityActive = false;
    bool qteWindowOpen = false;
    int32_t phase = 1;
};

// Compile-time & runtime feature flag gates (OFF by default unless -DUNIFIED_COMBAT_QA=1)
bool isUnifiedCombatCompileFlagOn();
bool isUnifiedCombatActive();
void setUnifiedCombatRuntimeOverride(int32_t mode); // -1=compile default, 0=force OFF, 1=force ON (only if compile flag on)
std::string getUnifiedCombatStatusLog();

} // namespace combat
} // namespace ns3
