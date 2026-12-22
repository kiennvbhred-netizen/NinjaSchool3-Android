#include "shared_combat_controller.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>
#include <cmath>

namespace ns3 {
namespace combat {

namespace {
constexpr float kGravity = 1650.0f;
constexpr float kMoveSpeed = 285.0f;
constexpr float kJumpVel = -610.0f;
constexpr float kDoubleJumpVel = -545.0f;
constexpr float kDashSpeed = 760.0f;
constexpr float kDashDuration = 0.16f;
constexpr float kDashCooldown = 0.65f;
constexpr float kPerfectDodgeWindow = 0.18f;
constexpr float kComboWindow = 0.72f;
constexpr float kAwakeningDuration = 8.0f;
} // namespace

SharedCombatController::SharedCombatController() {
    resetForWorld(WorldDomain::ORIGINAL_WORLD, 1280.0f, 584.0f);
}

void SharedCombatController::resetForWorld(WorldDomain world, float arenaWidth, float groundY) {
    world_ = world;
    arenaWidth_ = std::max(320.0f, arenaWidth);
    groundY_ = groundY;
    accumulator_ = 0.0f;
    projectiles_.clear();
    vfx_.clear();
    player_.x = 120.0f;
    player_.y = groundY_ - player_.height;
    player_.vx = 0.0f;
    player_.vy = 0.0f;
    player_.grounded = true;
    player_.jumpsUsed = 0;
}

void SharedCombatController::setWallColliders(const std::vector<AABB>& walls) {
    walls_ = walls;
}

int32_t SharedCombatController::stepFrame(float dtSeconds, const CombatInputFrame& input) {
    if (!isUnifiedCombatActive()) {
        return 0; // Strictly inert when UNIFIED_COMBAT_QA != 1
    }
    if (dtSeconds <= 0.0f) {
        return 0;
    }
    const float clamped = std::min(dtSeconds, 0.1f);
    accumulator_ += clamped;
    int32_t ticks = 0;
    CombatInputFrame tickInput = input;
    while (accumulator_ + 1e-6f >= FIXED_DT) {
        tickFixed(tickInput);
        accumulator_ -= FIXED_DT;
        if (accumulator_ < 0.0f) accumulator_ = 0.0f;
        // Edge-triggered inputs fire only on the first fixed tick of a frame
        tickInput.jumpPressed = false;
        tickInput.dashPressed = false;
        tickInput.attackPressed = false;
        tickInput.awakenPressed = false;
        tickInput.skillSlotPressed = -1;
        ticks++;
    }
    return ticks;
}

void SharedCombatController::moveWithSubsteps(float dx, float dy, int substeps) {
    const int steps = std::max(1, substeps);
    const float stepX = dx / static_cast<float>(steps);
    const float stepY = dy / static_cast<float>(steps);

    for (int i = 0; i < steps; ++i) {
        const float prevX = player_.x;
        player_.x += stepX;
        if (player_.x < 0.0f) player_.x = 0.0f;
        if (player_.x + player_.width > arenaWidth_) {
            player_.x = arenaWidth_ - player_.width;
        }
        for (const auto& w : walls_) {
            if (player_.bounds().intersects(w)) {
                player_.x = prevX;
                player_.vx = 0.0f;
                break;
            }
        }

        const float prevY = player_.y;
        player_.y += stepY;
        for (const auto& w : walls_) {
            if (player_.bounds().intersects(w)) {
                player_.y = prevY;
                player_.vy = 0.0f;
                break;
            }
        }
        if (player_.y + player_.height >= groundY_) {
            player_.y = groundY_ - player_.height;
            player_.vy = 0.0f;
            player_.grounded = true;
            player_.jumpsUsed = 0;
        } else {
            player_.grounded = false;
        }
    }
}

void SharedCombatController::tickFixed(const CombatInputFrame& input) {
    totalFixedTicks_++;

    // Cooldowns & timers
    player_.dashCooldownSec = std::max(0.0f, player_.dashCooldownSec - FIXED_DT);
    player_.invulnTimerSec = std::max(0.0f, player_.invulnTimerSec - FIXED_DT);
    player_.perfectDodgeWindowSec = std::max(0.0f, player_.perfectDodgeWindowSec - FIXED_DT);
    player_.attackCooldownSec = std::max(0.0f, player_.attackCooldownSec - FIXED_DT);
    player_.perfectDodgeTriggered = false;

    if (player_.comboWindowSec > 0.0f) {
        player_.comboWindowSec = std::max(0.0f, player_.comboWindowSec - FIXED_DT);
        if (player_.comboWindowSec == 0.0f) {
            player_.comboStep = 0;
        }
    }

    for (float& cd : player_.skillCooldownSec) {
        cd = std::max(0.0f, cd - FIXED_DT);
    }

    if (player_.awakeningActive) {
        player_.awakeningRemainingSec -= FIXED_DT;
        player_.rage = std::max(0.0f, (player_.awakeningRemainingSec / kAwakeningDuration) * 100.0f);
        if (player_.awakeningRemainingSec <= 0.0f) {
            player_.awakeningActive = false;
            player_.awakeningRemainingSec = 0.0f;
            player_.rage = 0.0f;
        }
    }

    // Awakening activation
    if (input.awakenPressed && !player_.awakeningActive && player_.rage >= 100.0f) {
        player_.awakeningActive = true;
        player_.awakeningRemainingSec = kAwakeningDuration;
        spawnVfx("vfx_awakening_burst", player_.x, player_.y, 0.5f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_AWAKENING_BURST, 1, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
    }

    // Facing & horizontal movement
    if (input.moveX > 0.05f) player_.facing = 1;
    else if (input.moveX < -0.05f) player_.facing = -1;

    // Dash initiation (with perfect dodge window)
    if (input.dashPressed && player_.dashCooldownSec <= 0.0f && player_.dashTimerSec <= 0.0f) {
        player_.dashTimerSec = kDashDuration;
        player_.dashCooldownSec = kDashCooldown;
        player_.invulnTimerSec = kPerfectDodgeWindow;
        player_.perfectDodgeWindowSec = kPerfectDodgeWindow;
        player_.vy = 0.0f;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_DASH, player_.facing, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
    }

    if (player_.dashTimerSec > 0.0f) {
        player_.dashTimerSec = std::max(0.0f, player_.dashTimerSec - FIXED_DT);
        player_.vx = static_cast<float>(player_.facing) * kDashSpeed;
        moveWithSubsteps(player_.vx * FIXED_DT, 0.0f, 4); // 4 substeps prevent wall tunneling
    } else {
        const float speedMult = (player_.equippedSword == SwordId::PHONG_KIEM) ? 1.12f : 1.0f;
        player_.vx = input.moveX * kMoveSpeed * speedMult;

#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        const bool wasGrounded = player_.grounded;
#endif
        if (input.jumpPressed && player_.jumpsUsed < player_.maxJumps) {
            player_.vy = (player_.jumpsUsed == 0) ? kJumpVel : kDoubleJumpVel;
            player_.jumpsUsed++;
            player_.grounded = false;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_JUMP, player_.jumpsUsed, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
        }

        player_.vy += kGravity * FIXED_DT;
        moveWithSubsteps(player_.vx * FIXED_DT, player_.vy * FIXED_DT, 2);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        if (!wasGrounded && player_.grounded) {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_LAND, 0, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
        }
#endif
    }

    // 3-hit combo progression
    if (input.attackPressed && player_.attackCooldownSec <= 0.0f) {
        player_.comboStep = (player_.comboStep % 3) + 1;
        player_.comboWindowSec = kComboWindow;
        const float baseCd = (player_.comboStep == 3) ? 0.34f : 0.22f;
        player_.attackCooldownSec = player_.awakeningActive ? baseCd * 0.8f : baseCd;
        player_.rage = std::min(100.0f, player_.rage + 6.0f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SWORD_SWING, static_cast<int32_t>(player_.equippedSword),
                                   player_.facing, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
    }

    // Update projectiles & VFX
    for (auto it = projectiles_.begin(); it != projectiles_.end();) {
        it->x += it->vx * FIXED_DT;
        it->y += it->vy * FIXED_DT;
        it->ttl -= FIXED_DT;
        if (it->ttl <= 0.0f || it->x < -64.0f || it->x > arenaWidth_ + 64.0f) {
            it = projectiles_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = vfx_.begin(); it != vfx_.end();) {
        it->ttl -= FIXED_DT;
        if (it->ttl <= 0.0f) {
            it = vfx_.erase(it);
        } else {
            ++it;
        }
    }
}

bool SharedCombatController::receiveIncomingHit(int32_t rawDamage, ElementType /*element*/) {
    if (rawDamage <= 0) return false;
    if (player_.perfectDodgeWindowSec > 0.0f) {
        player_.perfectDodgeTriggered = true;
        player_.rage = std::min(100.0f, player_.rage + 25.0f);
        player_.mp = std::min(player_.maxMp, player_.mp + 15);
        spawnVfx("vfx_perfect_dodge", player_.x, player_.y, 0.35f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PERFECT_DODGE, 0, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
        return false; // Evaded cleanly
    }
    if (player_.invulnTimerSec > 0.0f) {
        return false;
    }
    player_.hp = std::max(0, player_.hp - rawDamage);
    player_.invulnTimerSec = 0.35f;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_push_event_c(player_.hp <= 0 ? ns3::audio40k2::EVT_HERO_DEATH : ns3::audio40k2::EVT_HERO_HURT,
                               rawDamage, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
    return true;
}

HitResult SharedCombatController::evaluateOutgoingHit(
    int32_t baseDamage,
    ElementType element,
    uint32_t deterministicRollSeed,
    const MumutaroBossContext& mumutaroCtx) {
    HitResult res;
    if (baseDamage <= 0) {
        return res;
    }

    // Mumutaro compatibility: preserve normal-sword immunity & QTE trigger rules
    if (mumutaroCtx.isMumutaro && mumutaroCtx.normalSwordImmunityActive) {
        const bool bypassAllowed = (player_.equippedSword == SwordId::HUYET_NGUYET_KIEM) || player_.awakeningActive;
        if (!bypassAllowed) {
            res.finalDamage = 0;
            res.blockedByImmunity = true;
            res.note = "MUMUTARO_NORMAL_SWORD_IMMUNE";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_GUARD_BLOCK, 1, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
            return res;
        }
    }

    if (mumutaroCtx.isMumutaro && mumutaroCtx.qteWindowOpen) {
        res.qteTriggered = true;
        res.note = "MUMUTARO_QTE_TRIGGERED";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_QTE_PROMPT, 1, 0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
    }

    float dmg = static_cast<float>(baseDamage);
    if (player_.comboStep == 3) {
        dmg *= 1.30f; // 3rd hit finisher
    }
    if (player_.awakeningActive) {
        dmg *= 1.25f;
    }

    // Crit rate by sword (Thunder Sword excels at crit/single-target burst)
    int32_t critPct = 10;
    if (player_.equippedSword == SwordId::LOI_THIEN_KIEM) critPct += 18;
    if (player_.awakeningActive) critPct += 12;
    const int32_t roll = static_cast<int32_t>(deterministicRollSeed % 100u);
    if (roll < critPct) {
        res.isCrit = true;
        dmg *= 1.50f;
    }

    res.finalDamage = std::max(1, static_cast<int32_t>(std::lround(dmg)));
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SWORD_HIT, static_cast<int32_t>(player_.equippedSword),
                               res.isCrit ? 1 : 0, static_cast<int64_t>(totalFixedTicks_ * 16), deterministicRollSeed);
    if (player_.comboStep == 3) {
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_COMBO_FINISHER, static_cast<int32_t>(player_.equippedSword),
                                   0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
    }
#endif

    // Elemental status & Blood Moon sustain
    switch (element) {
        case ElementType::ICE:
            res.appliedStatus = StatusEffectType::FREEZE_SLOW;
            break;
        case ElementType::FIRE:
            res.appliedStatus = StatusEffectType::BURN;
            break;
        case ElementType::THUNDER:
            res.appliedStatus = StatusEffectType::SHOCK;
            break;
        case ElementType::BLOOD_MOON:
            res.appliedStatus = StatusEffectType::BLEED;
            res.lifestealHealed = std::max(1, res.finalDamage / 12);
            player_.hp = std::min(player_.maxHp, player_.hp + res.lifestealHealed);
            break;
        default:
            break;
    }
    return res;
}

CombatSnapshot SharedCombatController::exportSnapshot() const {
    CombatSnapshot s;
    s.schemaVersion = 1;
    s.sourceWorld = world_;
    s.hp = player_.hp;
    s.maxHp = player_.maxHp;
    s.mp = player_.mp;
    s.maxMp = player_.maxMp;
    s.rage = player_.rage;
    s.awakeningActive = player_.awakeningActive;
    s.awakeningRemainingSec = player_.awakeningRemainingSec;
    s.equippedSword = player_.equippedSword;
    s.skillCooldownSec = player_.skillCooldownSec;
    return s;
}

void SharedCombatController::importSnapshot(
    const CombatSnapshot& snap,
    WorldDomain targetWorld,
    float arenaWidth,
    float groundY) {
    resetForWorld(targetWorld, arenaWidth, groundY);
    player_.maxHp = std::max(1, snap.maxHp);
    player_.hp = std::clamp(snap.hp, 0, player_.maxHp);
    player_.maxMp = std::max(0, snap.maxMp);
    player_.mp = std::clamp(snap.mp, 0, player_.maxMp);
    player_.rage = std::clamp(snap.rage, 0.0f, 100.0f);
    player_.awakeningActive = snap.awakeningActive;
    player_.awakeningRemainingSec = std::max(0.0f, snap.awakeningRemainingSec);
    player_.equippedSword = snap.equippedSword;
    for (int i = 0; i < kMaxSkillSlots; ++i) {
        player_.skillCooldownSec[i] = std::max(0.0f, snap.skillCooldownSec[i]);
    }
    // Explicitly guaranteed: projectiles_ and vfx_ are empty after resetForWorld
}

void SharedCombatController::spawnProjectile(const ActiveProjectile& proj) {
    projectiles_.push_back(proj);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PROJECTILE_CHAIN, static_cast<int32_t>(proj.element),
                               0, static_cast<int64_t>(totalFixedTicks_ * 16), 0);
#endif
}

void SharedCombatController::spawnVfx(const std::string& id, float x, float y, float ttlSec) {
    vfx_.push_back({id, x, y, ttlSec});
}

} // namespace combat
} // namespace ns3
