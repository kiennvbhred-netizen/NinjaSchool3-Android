#include "boss_ai.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include "status_effects.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void BossAI::updateBloodWolfBoss(Entity& b, float dt,
                                 float playerX, float playerY, bool playerDead,
                                 const CombatBalance& bal,
                                 int32_t& outBossPhase,
                                 const BossCallbacks& cb) {
    if (!b.alive) return;

    // If player is dead, Boss stops attacking & returns to idle pose (Section XII rule)
    if (playerDead) {
        b.vx = 0.0f;
        b.state = AI_IDLE;
        b.stateTimer = 0.2f;
        return;
    }

    const float hpRatio = static_cast<float>(b.hp) / static_cast<float>(std::max(1, b.maxHp));

    // One-time Phase 2 transition (70% HP)
    if (!b.phase2Triggered && hpRatio <= bal.bossPhase2Ratio) {
        b.phase2Triggered = true;
        b.phase = 2;
        outBossPhase = 2;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_PHASE_SHIFT, b.id, 2, 0, 0);
#endif
        b.state = AI_TRANSFORM;
        b.stateTimer = 0.85f;
        b.vx = 0.0f;
        b.hitApplied = false;
        cb.spawnVfx(VFX_BOSS_PHASE2, b.x, b.y, b.facing, 0.85f);
        cb.spawnParticles(b.x, b.y - 26.0f, 0xfff43f5e, 24, 95.0f);
        cb.triggerShake(0.0f, 5.5f);
        return;
    }

    // One-time Phase 3 transition (30% HP)
    if (!b.phase3Triggered && hpRatio <= bal.bossPhase3Ratio) {
        b.phase3Triggered = true;
        b.phase = 3;
        outBossPhase = 3;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_PHASE_SHIFT, b.id, 3, 0, 0);
#endif
        b.state = AI_TRANSFORM;
        b.stateTimer = 1.00f;
        b.vx = 0.0f;
        b.hitApplied = false;
        b.bossUltCd = 2.0f; // Prepare first Huyet Nguyet Bao Pha shortly after transform
        cb.spawnVfx(VFX_BOSS_PHASE3, b.x, b.y, b.facing, 1.00f);
        cb.spawnParticles(b.x, b.y - 30.0f, 0xffff1e42, 32, 120.0f);
        cb.triggerShake(0.0f, 7.5f);
        return;
    }

    outBossPhase = b.phase;

    // Cooldowns
    if (b.attackCd > 0.0f) b.attackCd = std::max(0.0f, b.attackCd - dt);
    if (b.summonCd > 0.0f) b.summonCd = std::max(0.0f, b.summonCd - dt);
    if (b.bossWaveCd > 0.0f) b.bossWaveCd = std::max(0.0f, b.bossWaveCd - dt);
    if (b.bossUltCd > 0.0f) b.bossUltCd = std::max(0.0f, b.bossUltCd - dt);
    if (b.bossDangerCd > 0.0f) b.bossDangerCd = std::max(0.0f, b.bossDangerCd - dt);

    const float dx = playerX - b.x;
    const float adx = std::fabs(dx);

    // Arena engagement gate: idle if player hasn't entered Zone 5 arena yet
    if (playerX < bal.bossArenaMinX - 180.0f && b.state == AI_IDLE) {
        b.vx = 0.0f;
        return;
    }

    // Handle active timed states
    if (b.state == AI_TRANSFORM) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_IDLE;
            b.attackCd = 0.55f;
        }
        return;
    }

    if (b.state == AI_WEAKENED) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_IDLE;
            b.attackCd = 0.65f;
        }
        return;
    }

    if (b.state == AI_SUMMON || b.state == AI_HOWL) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        if (!b.hitApplied && b.stateTimer <= 0.35f) {
            b.hitApplied = true;
            // Enforce hard summon cap (max 3 wolves)
            int32_t curWolves = cb.countSummonedWolves();
            int32_t toSpawn = std::min(b.phase == 3 ? 2 : 2, bal.bossMaxSummons - curWolves);
            for (int i = 0; i < toSpawn; ++i) {
                float sx = std::clamp(b.x + (i == 0 ? -72.0f : 72.0f), bal.bossArenaMinX + 20.0f, bal.bossArenaMaxX - 20.0f);
                cb.summonWolf(sx, b.phase >= 3);
                cb.spawnVfx(VFX_BOSS_SUMMON_WOLF, sx, cb.groundAt(sx), b.facing, 0.55f);
            }
            cb.spawnParticles(b.x, b.y - 26.0f, 0xffef4444, 16, 75.0f);
        }
        if (b.stateTimer <= 0.0f) {
            b.state = AI_IDLE;
            b.attackCd = 0.90f;
        }
        return;
    }

    if (b.state == AI_ULT_CHARGE) {
        // Huyet Nguyet Bao Pha: 1.5s warning telegraph with safe gaps!
        b.stateTimer -= dt;
        b.vx = 0.0f;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_ULT_BLAST;
            b.stateTimer = 0.55f;
            b.hitApplied = false;
            cb.spawnVfx(VFX_BLOOD_NOVA, b.x, b.y, b.facing, 0.55f);
            cb.spawnParticles(b.x, b.y - 24.0f, 0xffff2448, 28, 130.0f);
            cb.triggerShake(0.0f, 8.0f);
        }
        return;
    }

    if (b.state == AI_ULT_BLAST) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        // Direct shockwave hit around boss body at hitFrame (danger zones handle arena blasts with safe gaps)
        if (!b.hitApplied && b.stateTimer <= 0.32f) {
            b.hitApplied = true;
            if (adx <= 72.0f && std::fabs(playerY - b.y) <= 44.0f) {
                // Ultimate deals ~2.4x Boss normal ATK (~18-22% MaxHP)
                int32_t ultDmg = static_cast<int32_t>(std::round(b.atk * 2.40f));
                cb.damagePlayer(ultDmg, (dx >= 0.0f) ? 1.0f : -1.0f, 0.35f);
            }
        }
        if (b.stateTimer <= 0.0f) {
            // Post-ultimate 2.0s Weakened state (Section IX rule)
            b.state = AI_WEAKENED;
            b.stateTimer = bal.bossUltWeakSec;
            StatusEffectsSystem::applyEntityWeakened(b, bal.bossUltWeakSec);
            b.bossUltCd = 14.0f;
        }
        return;
    }

    if (b.state == AI_TELEGRAPH) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        b.facing = (dx >= 0.0f) ? 1 : -1;
        if (b.stateTimer <= 0.0f) {
            b.hitApplied = false;
            if (b.bossPatternStep == 1) {
                // Pounce lunge
                b.state = AI_ATTACK;
                b.stateTimer = 0.42f;
                b.vx = b.facing * (b.phase == 3 ? 255.0f : (b.phase == 2 ? 225.0f : 195.0f));
            } else if (b.bossPatternStep == 2) {
                // Claw/Bite melee combo
                b.state = AI_BITE;
                b.stateTimer = 0.36f;
                b.vx = b.facing * 60.0f;
            } else {
                // Ranged energy / claw wave
                b.state = AI_ATTACK;
                b.stateTimer = 0.38f;
                b.vx = 0.0f;
            }
        }
        return;
    }

    if (b.state == AI_ATTACK || b.state == AI_BITE) {
        b.stateTimer -= dt;
        // Apply hit ONLY at hitFrame (never on frame 0!)
        if (!b.hitApplied && b.stateTimer <= 0.20f) {
            b.hitApplied = true;
            if (b.bossPatternStep == 3) {
                // Launch Crimson Energy Wave (P2) or Claw Energy Wave (P3)
                Projectile wave;
                wave.x = b.x + b.facing * 28.0f;
                wave.y = b.y - 20.0f;
                wave.vx = b.facing * (b.phase >= 3 ? 215.0f : 175.0f);
                wave.vy = 0.0f;
                wave.life = 2.0f;
                wave.dmg = static_cast<int32_t>(std::round(b.atk * (b.phase >= 3 ? 1.25f : 1.05f)));
                wave.color = 0xffff385c;
                wave.kind = (b.phase >= 3) ? PROJ_BOSS_CLAW : PROJ_BOSS_WAVE;
                wave.fromPlayer = false;
                cb.spawnProjectile(wave);
                cb.spawnParticles(wave.x, wave.y, 0xffff4268, 10, 65.0f);
            } else {
                // Melee hit check
                const float reach = (b.bossPatternStep == 1) ? 56.0f : 48.0f;
                if (adx <= reach && std::fabs(playerY - b.y) <= 36.0f) {
                    float mult = (b.bossPatternStep == 1) ? 1.25f : 1.00f;
                    int32_t dmg = static_cast<int32_t>(std::round(b.atk * mult));
                    cb.damagePlayer(dmg, static_cast<float>(b.facing), 0.0f);
                }
            }
        }

        if (b.stateTimer <= 0.0f) {
            b.vx = 0.0f;
            // Phase 3: 3x chained pounce!
            if (b.phase >= 3 && b.bossPatternStep == 1 && b.bossPounceChain > 0) {
                b.bossPounceChain--;
                b.state = AI_TELEGRAPH;
                b.stateTimer = 0.34f;
                b.facing = (dx >= 0.0f) ? 1 : -1;
            } else {
                // Recovery rest after strong attack so player can punish
                b.state = AI_IDLE;
                b.attackCd = (b.bossPatternStep == 1) ? 1.15f : (b.phase >= 3 ? 0.72f : 0.90f);
            }
        }
        // Clamp strictly inside Boss Arena
        b.x = std::clamp(b.x + b.vx * dt, bal.bossArenaMinX, bal.bossArenaMaxX);
        b.y = cb.groundAt(b.x);
        return;
    }

    // Decision making when idle/chasing
    b.facing = (dx >= 0.0f) ? 1 : -1;

    // Phase 3 Ultimate: Huyet Nguyet Bao Pha (1.5s warning with safe gaps!)
    if (b.phase >= 3 && b.bossUltCd <= 0.0f) {
        b.state = AI_ULT_CHARGE;
        b.stateTimer = bal.bossUltWarnSec;
        b.vx = 0.0f;
        b.hitApplied = false;
        // Create 3 arena danger zones with guaranteed safe gaps of >= 74 units between them!
        const float arenaSpan = bal.bossArenaMaxX - bal.bossArenaMinX;
        const float segW = 108.0f;
        const float gap = bal.bossUltSafeGap;
        float curX = bal.bossArenaMinX + 24.0f;
        int32_t ultDmg = static_cast<int32_t>(std::round(b.atk * 2.40f));
        for (int z = 0; z < 3 && curX + segW <= bal.bossArenaMaxX - 10.0f; ++z) {
            DangerZone dz;
            dz.x0 = curX;
            dz.x1 = curX + segW;
            dz.y = cb.groundAt((dz.x0 + dz.x1) * 0.5f);
            dz.timer = bal.bossUltWarnSec;
            dz.maxTimer = bal.bossUltWarnSec;
            dz.dmg = ultDmg;
            dz.isUlt = true;
            cb.spawnDangerZone(dz);
            curX += segW + gap;
        }
        (void)arenaSpan;
        return;
    }

    // Phase 2 & 3 Summon Wolves (hard cap 3!)
    if (b.phase >= 2 && b.summonCd <= 0.0f && cb.countSummonedWolves() < bal.bossMaxSummons) {
        b.state = AI_SUMMON;
        b.stateTimer = 0.75f;
        b.hitApplied = false;
        b.summonCd = (b.phase >= 3) ? 11.0f : 13.0f;
        b.vx = 0.0f;
        return;
    }

    // Phase 2+ Ground Danger Zone telegraph under player (dodgeable!)
    if (b.phase >= 2 && b.bossDangerCd <= 0.0f && adx < 260.0f) {
        b.bossDangerCd = (b.phase >= 3) ? 5.5f : 7.0f;
        DangerZone dz;
        dz.x0 = std::clamp(playerX - 34.0f, bal.bossArenaMinX, bal.bossArenaMaxX - 68.0f);
        dz.x1 = dz.x0 + 68.0f;
        dz.y = cb.groundAt((dz.x0 + dz.x1) * 0.5f);
        dz.timer = 1.25f;
        dz.maxTimer = 1.25f;
        dz.dmg = static_cast<int32_t>(std::round(b.atk * 1.35f));
        dz.isUlt = false;
        cb.spawnDangerZone(dz);
    }

    // Attack selection when off cooldown
    if (b.attackCd <= 0.0f) {
        if (b.phase >= 2 && b.bossWaveCd <= 0.0f && adx > 76.0f && adx < 280.0f) {
            // Ranged crimson / claw wave
            b.bossPatternStep = 3;
            b.bossWaveCd = (b.phase >= 3) ? 3.2f : 4.2f;
            b.state = AI_TELEGRAPH;
            b.stateTimer = 0.42f;
            b.vx = 0.0f;
            return;
        }
        if (adx > 64.0f && adx < 210.0f) {
            // Telegraphed pounce (3x chain in Phase 3)
            b.bossPatternStep = 1;
            b.bossPounceChain = (b.phase >= 3) ? 2 : 0; // +1 initial = 3 pounces total
            b.state = AI_TELEGRAPH;
            b.stateTimer = (b.phase >= 3) ? 0.44f : 0.52f;
            b.vx = 0.0f;
            return;
        }
        if (adx <= 64.0f) {
            // Close claw/bite combo
            b.bossPatternStep = 2;
            b.state = AI_TELEGRAPH;
            b.stateTimer = 0.34f;
            b.vx = 0.0f;
            return;
        }
    }

    // Chase player inside Boss Arena
    const float chaseSpeed = (b.phase == 3) ? 104.0f : (b.phase == 2 ? 92.0f : 74.0f);
    if (adx > 46.0f) {
        b.vx = b.facing * chaseSpeed;
        b.state = (b.phase >= 2) ? AI_RUN : AI_WALK;
        b.x = std::clamp(b.x + b.vx * dt, bal.bossArenaMinX, bal.bossArenaMaxX);
        b.y = cb.groundAt(b.x);
    } else {
        b.vx = 0.0f;
        b.state = AI_IDLE;
    }
}


// ============================================================================
// 3.5B6E2: Boss Sói Thần (Map 112 – Huyết Đàn) Independent 3-Phase Boss AI
// ============================================================================
void WolfGodAI::resetBoss(Entity& b, const WolfGodArenaConfig& cfg) {
    b.x = 3050.0f;
    b.y = cfg.floorY;
    b.vx = 0.0f;
    b.vy = 0.0f;
    b.facing = -1;
    b.hp = b.maxHp;
    b.phase = 1;
    b.phase2Triggered = false;
    b.phase3Triggered = false;
    b.state = AI_IDLE;
    b.activeSkillId = MSKILL_NONE;
    b.stateTimer = 0.0f;
    b.attackCd = 0.75f;
    b.weakenedTimer = 0.0f;
    b.hurtTimer = 0.0f;
    b.hitApplied = false;
    b.comboStage = 0;
    b.bossPatternStep = 0;
    b.wolfUltStep = 0;
    b.lockedTargetX = b.x;
    b.subHitTimer = 0.0f;
}

static CombatVfx makeWolfVfx(int32_t kind, float x, float y, int32_t facing, float life) {
    CombatVfx v;
    v.kind = kind;
    v.x = x;
    v.y = y;
    v.facing = facing;
    v.timer = life;
    v.duration = life;
    return v;
}

WolfGodOutput WolfGodAI::update(Entity& b, float dt,
                                float playerX, float playerY, bool playerDead,
                                const WolfGodArenaConfig& cfg,
                                bool& arenaTriggered) {
    WolfGodOutput out;
    if (!b.alive) return out;
    dt = std::clamp(dt, 0.001f, 0.05f);

    // Trigger arena strictly when player steps past threshold into Huyết Đàn
    if (!arenaTriggered) {
        b.x = std::clamp(b.x, cfg.minX + 60.0f, cfg.maxX - 60.0f);
        b.y = cfg.floorY;
        b.vx = 0.0f;
        b.state = AI_IDLE;
        b.activeSkillId = MSKILL_NONE;
        if (!playerDead && playerX >= cfg.triggerX) {
            arenaTriggered = true;
            b.attackCd = 0.55f;
            b.facing = (playerX < b.x) ? -1 : 1;
        } else {
            return out;
        }
    }

    if (playerDead) {
        b.vx = 0.0f;
        b.state = AI_IDLE;
        b.activeSkillId = MSKILL_NONE;
        return out;
    }

    // Phase thresholds: P1 (100-70%), P2 (70-35%), P3 (35-0%)
    const float hpPct = (b.maxHp > 0) ? (static_cast<float>(b.hp) / static_cast<float>(b.maxHp)) : 0.0f;
    if (!b.phase2Triggered && hpPct <= 0.70f) {
        b.phase2Triggered = true;
        b.phase = 2;
        out.enteredPhase = 2;
        out.clearOldCombat = true;
        b.state = AI_IDLE;
        b.activeSkillId = MSKILL_NONE;
        b.stateTimer = 0.0f;
        b.weakenedTimer = 0.0f;
        b.attackCd = 0.45f;
        b.comboStage = 0;
        b.hitApplied = false;
        b.y = cfg.floorY;
        b.vx = 0.0f;
        out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_HOWL, b.x, b.y - 42.0f, b.facing, 0.65f));
        return out;
    }
    if (!b.phase3Triggered && hpPct <= 0.35f) {
        b.phase3Triggered = true;
        b.phase = 3;
        out.enteredPhase = 3;
        out.clearOldCombat = true;
        b.state = AI_IDLE;
        b.activeSkillId = MSKILL_NONE;
        b.stateTimer = 0.0f;
        b.weakenedTimer = 0.0f;
        b.attackCd = 0.45f;
        b.comboStage = 0;
        b.hitApplied = false;
        b.y = cfg.floorY;
        b.vx = 0.0f;
        out.eclipseDimSec = 0.60f;
        out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_ECLIPSE, b.x, b.y - 44.0f, b.facing, 0.75f));
        return out;
    }

    // Weakened window (after hitting pillar on Dash or after Thiên Thực ultimate)
    if (b.weakenedTimer > 0.0f) {
        b.weakenedTimer = std::max(0.0f, b.weakenedTimer - dt);
        b.state = AI_WEAKENED;
        b.activeSkillId = MSKILL_NONE;
        b.vx = 0.0f;
        b.y = cfg.floorY;
        if (b.weakenedTimer <= 0.0f) {
            b.state = AI_IDLE;
            b.attackCd = 0.40f;
        }
        return out;
    }

    const float dx = playerX - b.x;
    const float absDx = std::fabs(dx);
    const int32_t dirToPlayer = (dx >= 0.0f) ? 1 : -1;
    const bool playerGrounded = (playerY >= cfg.floorY - 26.0f);

    // 1. TELEGRAPH state -> wait for windup then enter AI_ATTACK
    if (b.state == AI_TELEGRAPH || b.state == AI_ULT_CHARGE) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        // Never home mid-air or after lock for Vồ Trăng / Lao Xé Gió / Thiên Thực
        if (b.activeSkillId == MSKILL_WOLF_GOD_BITE || b.activeSkillId == MSKILL_WOLF_GOD_CLAW) {
            if (b.stateTimer > 0.14f) b.facing = dirToPlayer;
        }
        if (b.stateTimer <= 0.0f) {
            const MonsterSkillSpec spec = getMonsterSkillSpec(b.activeSkillId);
            b.state = AI_ATTACK;
            b.stateTimer = spec.active;
            b.subHitTimer = 0.0f;
            b.hitApplied = false;
            b.comboStage = 0;

            // On-start skill effects
            if (b.activeSkillId == MSKILL_WOLF_GOD_CHAIN) {
                // Spawn neck-tethered chain projectile that extends & retracts cleanly
                Projectile p;
                p.kind = PROJ_WOLF_GOD_CHAIN;
                p.fromPlayer = false;
                p.ownerId = b.id;
                p.originX = b.x + static_cast<float>(b.facing) * 28.0f;
                p.originY = b.y - 44.0f;
                p.x = p.originX;
                p.y = cfg.floorY - 14.0f;
                p.vx = static_cast<float>(b.facing) * 520.0f;
                p.vy = 0.0f;
                p.dmg = std::max(10, static_cast<int32_t>(b.atk * 1.05f));
                p.life = 0.50f;
                p.color = 0xFFDC2626;
                out.newProjectiles.push_back(p);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_CHAIN, p.originX, p.originY, b.facing, 0.48f));
            } else if (b.activeSkillId == MSKILL_WOLF_GOD_FANG) {
                // 3-crescent moon spread (dodgeable gap!)
                const float yOffsets[3] = { -16.0f, -44.0f, -74.0f };
                const float spdMult[3] = { 1.00f, 1.08f, 0.94f };
                for (int k = 0; k < 3; ++k) {
                    Projectile p;
                    p.kind = PROJ_WOLF_GOD_FANG;
                    p.fromPlayer = false;
                    p.ownerId = b.id;
                    p.x = std::max(cfg.minX, b.x + static_cast<float>(b.facing) * 34.0f);
                    p.y = cfg.floorY + yOffsets[k];
                    p.vx = static_cast<float>(b.facing) * (310.0f * spdMult[k]);
                    p.vy = (k == 2) ? -14.0f : ((k == 0) ? 4.0f : 0.0f);
                    p.dmg = std::max(10, static_cast<int32_t>(b.atk * 0.95f));
                    p.life = 2.1f;
                    p.color = 0xFFEF4444;
                    out.newProjectiles.push_back(p);
                }
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_FANG, b.x + b.facing * 32.0f, b.y - 40.0f, b.facing, 0.42f));
            } else if (b.activeSkillId == MSKILL_WOLF_GOD_HOWL) {
                // Wave 1 immediately; Wave 2 fires at subHitTimer >= 0.42s
                for (int dir = -1; dir <= 1; dir += 2) {
                    Projectile p;
                    p.kind = PROJ_WOLF_GOD_WAVE;
                    p.fromPlayer = false;
                    p.ownerId = b.id;
                    p.x = std::clamp(b.x + dir * 28.0f, cfg.minX, cfg.maxX);
                    p.y = cfg.floorY - 12.0f;
                    p.vx = dir * 290.0f;
                    p.vy = 0.0f;
                    p.dmg = std::max(10, static_cast<int32_t>(b.atk * 1.00f));
                    p.life = 1.85f;
                    p.color = 0xFFFCA5A5;
                    out.newProjectiles.push_back(p);
                }
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_HOWL, b.x, b.y - 46.0f, b.facing, 0.50f));
            } else if (b.activeSkillId == MSKILL_WOLF_GOD_ECLIPSE) {
                // Erupt 4 fire pillars leaving guaranteed >= 120u safe gap around lockedTargetX!
                const float safeCenter = std::clamp(b.lockedTargetX, cfg.minX + 120.0f, cfg.maxX - 120.0f);
                const float safeHalf = 68.0f; // 136u wide safe gap (>= 100u!)
                out.safeGapMinX = safeCenter - safeHalf;
                out.safeGapMaxX = safeCenter + safeHalf;
                const float pillarCenters[4] = {
                    safeCenter - safeHalf - 190.0f,
                    safeCenter - safeHalf - 55.0f,
                    safeCenter + safeHalf + 55.0f,
                    safeCenter + safeHalf + 190.0f
                };
                for (float px : pillarCenters) {
                    if (px < cfg.minX + 20.0f || px > cfg.maxX - 20.0f) continue;
                    out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_ECLIPSE, px, cfg.floorY, b.facing, 0.85f));
                    if (std::fabs(playerX - px) <= 44.0f && playerX >= cfg.minX) {
                        out.hitPlayer = true;
                        out.playerDmg = std::max(14, static_cast<int32_t>(b.atk * 1.35f));
                        out.playerKnockDir = (playerX >= px) ? 1.0f : -1.0f;
                        out.playerSlowSec = 0.35f;
                    }
                }
                b.hitApplied = true;
            }
        }
        return out;
    }

    // 2. ACTIVE ATTACK state
    if (b.state == AI_ATTACK) {
        b.stateTimer -= dt;
        b.subHitTimer += dt;
        const int32_t sk = b.activeSkillId;

        if (sk == MSKILL_WOLF_GOD_BITE) {
            // Ferocious forward lunge bite
            if (b.subHitTimer < 0.20f) {
                b.x = std::clamp(b.x + static_cast<float>(b.facing) * 280.0f * dt, cfg.minX + 24.0f, cfg.maxX - 24.0f);
            }
            if (!b.hitApplied && b.subHitTimer >= 0.08f) {
                b.hitApplied = true;
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_BITE, b.x + b.facing * 42.0f, b.y - 36.0f, b.facing, 0.36f));
                float rel = (playerX - b.x) * static_cast<float>(b.facing);
                if (rel >= -16.0f && rel <= 116.0f && std::fabs(playerY - b.y) <= 58.0f && playerX >= cfg.minX) {
                    out.hitPlayer = true;
                    out.playerDmg = std::max(10, static_cast<int32_t>(b.atk * 1.10f));
                    out.playerKnockDir = static_cast<float>(b.facing);
                }
            }
        } else if (sk == MSKILL_WOLF_GOD_CLAW) {
            // 2 distinct claw hits (Hit 1 at 0.10s, Hit 2 at 0.30s)
            if (b.comboStage == 0 && b.subHitTimer >= 0.10f) {
                b.comboStage = 1;
                b.x = std::clamp(b.x + static_cast<float>(b.facing) * 28.0f, cfg.minX + 24.0f, cfg.maxX - 24.0f);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_CLAW, b.x + b.facing * 44.0f, b.y - 42.0f, b.facing, 0.32f));
                float rel = (playerX - b.x) * static_cast<float>(b.facing);
                if (rel >= -18.0f && rel <= 122.0f && std::fabs(playerY - b.y) <= 64.0f && playerX >= cfg.minX) {
                    out.hitPlayer = true;
                    out.playerDmg = std::max(8, static_cast<int32_t>(b.atk * 0.85f));
                    out.playerKnockDir = static_cast<float>(b.facing);
                }
            } else if (b.comboStage == 1 && b.subHitTimer >= 0.30f) {
                b.comboStage = 2;
                b.x = std::clamp(b.x + static_cast<float>(b.facing) * 34.0f, cfg.minX + 24.0f, cfg.maxX - 24.0f);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_CLAW, b.x + b.facing * 50.0f, b.y - 38.0f, b.facing, 0.34f));
                float rel = (playerX - b.x) * static_cast<float>(b.facing);
                if (rel >= -18.0f && rel <= 128.0f && std::fabs(playerY - b.y) <= 64.0f && playerX >= cfg.minX) {
                    out.hitPlayer = true;
                    out.playerDmg = std::max(9, static_cast<int32_t>(b.atk * 0.95f));
                    out.playerKnockDir = static_cast<float>(b.facing);
                }
            }
        } else if (sk == MSKILL_WOLF_GOD_POUNCE) {
            // Arc leap toward lockedTargetX (set BEFORE jump — never homes mid-air!)
            const float totalT = 0.56f;
            float u = std::clamp(b.subHitTimer / totalT, 0.0f, 1.0f);
            float stepX = (b.lockedTargetX - b.x) * std::min(1.0f, dt * 7.5f);
            b.x = std::clamp(b.x + stepX, cfg.minX + 24.0f, cfg.maxX - 24.0f);
            b.y = cfg.floorY - std::sin(u * 3.14159265f) * 118.0f;
            if (!b.hitApplied && u >= 0.82f) {
                b.hitApplied = true;
                b.y = cfg.floorY;
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_POUNCE, b.x, cfg.floorY - 12.0f, b.facing, 0.45f));
                if (std::fabs(playerX - b.x) <= 78.0f && std::fabs(playerY - cfg.floorY) <= 44.0f && playerX >= cfg.minX) {
                    out.hitPlayer = true;
                    out.playerDmg = std::max(12, static_cast<int32_t>(b.atk * 1.20f));
                    out.playerKnockDir = (playerX >= b.x) ? 1.0f : -1.0f;
                }
            }
        } else if (sk == MSKILL_WOLF_GOD_CHAIN) {
            // Handled cleanly by neck-tethered PROJ_WOLF_GOD_CHAIN (zero ghost hits!)
            b.vx = 0.0f;
        } else if (sk == MSKILL_WOLF_GOD_DASH) {
            // Direction-locked gale charge! Hitting arena pillar while missing Hero -> Weakened!
            const float dashSpd = 560.0f;
            b.x = std::clamp(b.x + static_cast<float>(b.facing) * dashSpd * dt, cfg.minX + 28.0f, cfg.maxX - 28.0f);
            b.y = cfg.floorY;
            if (!b.hitApplied && std::fabs(playerX - b.x) <= 58.0f && std::fabs(playerY - b.y) <= 56.0f && playerX >= cfg.minX) {
                b.hitApplied = true;
                out.hitPlayer = true;
                out.playerDmg = std::max(12, static_cast<int32_t>(b.atk * 1.25f));
                out.playerKnockDir = static_cast<float>(b.facing);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_DASH, b.x, b.y - 36.0f, b.facing, 0.36f));
            }
            // Check pillar collision if Boss missed Hero
            bool hitLeftPillar = (b.facing < 0 && b.x <= cfg.leftPillarX + 24.0f);
            bool hitRightPillar = (b.facing > 0 && b.x >= cfg.rightPillarX - 24.0f);
            if (!b.hitApplied && (hitLeftPillar || hitRightPillar) && b.subHitTimer >= 0.14f) {
                out.pillarCracked = true;
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_FISSURE, b.x, cfg.floorY - 16.0f, b.facing, 0.55f));
                b.weakenedTimer = 2.20f;
                b.state = AI_WEAKENED;
                b.activeSkillId = MSKILL_NONE;
                b.vx = 0.0f;
                return out;
            }
        } else if (sk == MSKILL_WOLF_GOD_HOWL) {
            // Second shockwave wave at 0.42s (giving 0.42s jump/dodge gap between Wave 1 and Wave 2!)
            if (b.comboStage == 0 && b.subHitTimer >= 0.42f) {
                b.comboStage = 1;
                for (int dir = -1; dir <= 1; dir += 2) {
                    Projectile p;
                    p.kind = PROJ_WOLF_GOD_WAVE;
                    p.fromPlayer = false;
                    p.ownerId = b.id;
                    p.x = std::clamp(b.x + dir * 28.0f, cfg.minX, cfg.maxX);
                    p.y = cfg.floorY - 12.0f;
                    p.vx = dir * 320.0f;
                    p.vy = 0.0f;
                    p.dmg = std::max(10, static_cast<int32_t>(b.atk * 1.05f));
                    p.life = 1.85f;
                    p.color = 0xFFEF4444;
                    out.newProjectiles.push_back(p);
                }
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_HOWL, b.x, b.y - 46.0f, b.facing, 0.46f));
            }
        } else if (sk == MSKILL_WOLF_GOD_CLONE) {
            // 3 sequential shadow-wolf clone dashes at 0.10s, 0.50s, 0.90s
            const float times[3] = { 0.10f, 0.50f, 0.90f };
            if (b.comboStage < 3 && b.subHitTimer >= times[b.comboStage]) {
                int idx = b.comboStage++;
                int dir = (idx % 2 == 0) ? b.facing : -b.facing;
                float startX = (dir > 0) ? (cfg.minX + 40.0f) : (cfg.maxX - 40.0f);
                Projectile p;
                p.kind = PROJ_WOLF_GOD_CLONE;
                p.fromPlayer = false;
                p.ownerId = b.id;
                p.x = startX;
                p.y = cfg.floorY - 26.0f;
                p.vx = static_cast<float>(dir) * 470.0f;
                p.vy = 0.0f;
                p.dmg = std::max(10, static_cast<int32_t>(b.atk * 1.00f));
                p.life = 2.4f;
                p.color = 0xFF991B1B;
                out.newProjectiles.push_back(p);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_CLONE, startX, cfg.floorY - 28.0f, dir, 0.45f));
            }
        } else if (sk == MSKILL_WOLF_GOD_FISSURE) {
            // 3 staggered floor fissure waves at 0.15s, 0.52s, 0.88s
            const float times[3] = { 0.15f, 0.52f, 0.88f };
            if (b.comboStage < 3 && b.subHitTimer >= times[b.comboStage]) {
                int idx = b.comboStage++;
                float fx = std::clamp(b.lockedTargetX + static_cast<float>(b.facing) * (idx - 1) * 145.0f, cfg.minX + 40.0f, cfg.maxX - 40.0f);
                out.newVfx.push_back(makeWolfVfx(VFX_WOLF_GOD_FISSURE, fx, cfg.floorY, b.facing, 0.55f));
                if (std::fabs(playerX - fx) <= 52.0f && playerGrounded && playerX >= cfg.minX) {
                    out.hitPlayer = true;
                    out.playerDmg = std::max(11, static_cast<int32_t>(b.atk * 1.15f));
                    out.playerKnockDir = (playerX >= fx) ? 1.0f : -1.0f;
                }
            }
        }

        if (b.stateTimer <= 0.0f) {
            b.y = cfg.floorY;
            b.vx = 0.0f;
            if (sk == MSKILL_WOLF_GOD_ECLIPSE) {
                // Guaranteed Weakened window after Thiên Thực ultimate!
                b.weakenedTimer = 2.60f;
                b.state = AI_WEAKENED;
                b.activeSkillId = MSKILL_NONE;
            } else {
                const MonsterSkillSpec spec = getMonsterSkillSpec(sk);
                b.state = AI_IDLE;
                b.activeSkillId = MSKILL_NONE;
                b.attackCd = std::max(0.55f, spec.recovery + (b.phase == 1 ? 0.55f : (b.phase == 2 ? 0.42f : 0.34f)));
            }
        }
        return out;
    }

    // 3. IDLE / WALK approach & skill selection (separate ultimate counter -> 10/10 skills guaranteed!)
    b.y = cfg.floorY;
    b.facing = dirToPlayer;
    if (b.attackCd > 0.0f) {
        b.attackCd -= dt;
        float moveSpd = (b.phase == 1) ? 120.0f : ((b.phase == 2) ? 155.0f : 175.0f);
        if (absDx > 105.0f) {
            b.state = (b.phase >= 2) ? AI_RUN : AI_WALK;
            b.x = std::clamp(b.x + static_cast<float>(dirToPlayer) * moveSpd * dt, cfg.minX + 30.0f, cfg.maxX - 30.0f);
        } else {
            b.state = AI_IDLE;
        }
        return out;
    }

    // Pick next skill cleanly by phase with separate ultimate counter
    int32_t chosen = MSKILL_WOLF_GOD_BITE;
    if (b.phase == 1) {
        static const int32_t p1Seq[4] = {
            MSKILL_WOLF_GOD_BITE, MSKILL_WOLF_GOD_CLAW,
            MSKILL_WOLF_GOD_POUNCE, MSKILL_WOLF_GOD_CHAIN
        };
        chosen = p1Seq[b.bossPatternStep % 4];
        b.bossPatternStep++;
    } else if (b.phase == 2) {
        static const int32_t p2Seq[7] = {
            MSKILL_WOLF_GOD_DASH, MSKILL_WOLF_GOD_FANG, MSKILL_WOLF_GOD_HOWL,
            MSKILL_WOLF_GOD_BITE, MSKILL_WOLF_GOD_CLAW, MSKILL_WOLF_GOD_POUNCE, MSKILL_WOLF_GOD_CHAIN
        };
        chosen = p2Seq[b.bossPatternStep % 7];
        b.bossPatternStep++;
    } else {
        // Phase 3: separate ultimate counter guarantees Thiên Thực fires every 3rd attack!
        b.wolfUltStep++;
        if (b.wolfUltStep % 3 == 0) {
            chosen = MSKILL_WOLF_GOD_ECLIPSE;
        } else {
            static const int32_t p3Seq[9] = {
                MSKILL_WOLF_GOD_CLONE, MSKILL_WOLF_GOD_FISSURE,
                MSKILL_WOLF_GOD_DASH, MSKILL_WOLF_GOD_FANG, MSKILL_WOLF_GOD_HOWL,
                MSKILL_WOLF_GOD_BITE, MSKILL_WOLF_GOD_CLAW, MSKILL_WOLF_GOD_POUNCE, MSKILL_WOLF_GOD_CHAIN
            };
            chosen = p3Seq[b.bossPatternStep % 9];
            b.bossPatternStep++;
        }
    }

    const MonsterSkillSpec spec = getMonsterSkillSpec(chosen);
    b.activeSkillId = chosen;
    b.state = (chosen == MSKILL_WOLF_GOD_ECLIPSE) ? AI_ULT_CHARGE : AI_TELEGRAPH;
    b.stateTimer = spec.windup;
    b.hitApplied = false;
    b.comboStage = 0;
    b.subHitTimer = 0.0f;
    b.facing = dirToPlayer;
    b.lockedTargetX = std::clamp(playerX, cfg.minX + 60.0f, cfg.maxX - 60.0f);

    // Emit readable ground danger zone / directional telegraph for ranged/off-screen skills!
    if (chosen == MSKILL_WOLF_GOD_POUNCE) {
        DangerZone dz;
        dz.x0 = std::max(cfg.minX, b.lockedTargetX - 72.0f);
        dz.x1 = std::min(cfg.maxX, b.lockedTargetX + 72.0f);
        dz.y = cfg.floorY;
        dz.timer = spec.windup + 0.45f;
        dz.maxTimer = dz.timer;
        dz.isUlt = false;
        dz.impactVfx = -1; // 3.5B6E2 Fix1: suppress legacy VFX_BLOOD_NOVA; Wolf God emits dedicated HD VFX
        out.newDangerZones.push_back(dz);
    } else if (chosen == MSKILL_WOLF_GOD_DASH) {
        DangerZone dz;
        dz.x0 = (b.facing > 0) ? b.x : cfg.minX;
        dz.x1 = (b.facing > 0) ? cfg.maxX : b.x;
        dz.y = cfg.floorY;
        dz.timer = spec.windup;
        dz.maxTimer = spec.windup;
        dz.isUlt = false;
        dz.impactVfx = -1;
        out.newDangerZones.push_back(dz);
    } else if (chosen == MSKILL_WOLF_GOD_CLONE) {
        // Clear sequential telegraph lanes across arena
        DangerZone dz;
        dz.x0 = cfg.minX + 20.0f;
        dz.x1 = cfg.maxX - 20.0f;
        dz.y = cfg.floorY;
        dz.timer = spec.windup;
        dz.maxTimer = spec.windup;
        dz.isUlt = false;
        dz.impactVfx = -1;
        out.newDangerZones.push_back(dz);
    } else if (chosen == MSKILL_WOLF_GOD_FISSURE) {
        for (int idx = 0; idx < 3; ++idx) {
            float fx = std::clamp(b.lockedTargetX + static_cast<float>(b.facing) * (idx - 1) * 145.0f, cfg.minX + 40.0f, cfg.maxX - 40.0f);
            DangerZone dz;
            dz.x0 = fx - 50.0f;
            dz.x1 = fx + 50.0f;
            dz.y = cfg.floorY;
            dz.timer = spec.windup + 0.15f + idx * 0.36f;
            dz.maxTimer = dz.timer;
            dz.isUlt = false;
            dz.impactVfx = -1;
            out.newDangerZones.push_back(dz);
        }
    } else if (chosen == MSKILL_WOLF_GOD_ECLIPSE) {
        out.eclipseDimSec = 0.85f;
        // Guaranteed >= 136u safe gap within <= 140u of player so Hero can always reach it in 0.95s!
        const float safeCenter = std::clamp(playerX + (playerX > 2850.0f ? -95.0f : 95.0f), cfg.minX + 130.0f, cfg.maxX - 130.0f);
        b.lockedTargetX = safeCenter;
        const float safeHalf = 68.0f;
        out.safeGapMinX = safeCenter - safeHalf;
        out.safeGapMaxX = safeCenter + safeHalf;
        const float pillarCenters[4] = {
            safeCenter - safeHalf - 190.0f,
            safeCenter - safeHalf - 55.0f,
            safeCenter + safeHalf + 55.0f,
            safeCenter + safeHalf + 190.0f
        };
        for (float px : pillarCenters) {
            if (px < cfg.minX + 20.0f || px > cfg.maxX - 20.0f) continue;
            DangerZone dz;
            dz.x0 = px - 44.0f;
            dz.x1 = px + 44.0f;
            dz.y = cfg.floorY;
            dz.timer = spec.windup;
            dz.maxTimer = spec.windup;
            dz.isUlt = true;
            dz.impactVfx = -1;
            out.newDangerZones.push_back(dz);
        }
    }

    return out;
}

} // namespace ns3exp
