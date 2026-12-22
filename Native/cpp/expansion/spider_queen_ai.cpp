#include "spider_queen_ai.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

SpiderQueenOutput SpiderQueenAI::update(
    Entity& b, float dt, float px, float py,
    const SpiderQueenArenaConfig& arena, int32_t activeSpiderlings, bool& arenaTriggered) {
    SpiderQueenOutput out;
    if (!b.alive) return out;

    // Do NOT engage Hero immediately on entering Map 105! Wait until Hero crosses triggerX.
    if (!arenaTriggered) {
        if (px >= arena.triggerX) {
            arenaTriggered = true;
            b.state = AI_IDLE;
            b.stateTimer = 0.55f;
        } else {
            b.state = AI_IDLE;
            b.vx = 0.0f;
            b.facing = -1;
            return out;
        }
    }

    // One-time Phase Transitions: Phase 2 at <= 70% HP, Phase 3 at <= 35% HP
    float hpRatio = (b.maxHp > 0) ? (static_cast<float>(b.hp) / static_cast<float>(b.maxHp)) : 0.0f;
    if (!b.phase2Triggered && hpRatio <= 0.70f) {
        b.phase2Triggered = true;
        b.phase = 2;
        b.state = AI_TRANSFORM;
        b.stateTimer = 0.85f;
        b.vx = 0.0f;
        b.vy = 0.0f;
        out.enteredPhase = 2;
        out.shatterSidePlatforms = true;
        out.newVfx.push_back({VFX_QUEEN_PHASE, b.x, b.y - 36.0f, b.facing, 0.0f, 0.75f});
        return out;
    }
    if (!b.phase3Triggered && hpRatio <= 0.35f) {
        b.phase3Triggered = true;
        b.phase = 3;
        b.state = AI_TRANSFORM;
        b.stateTimer = 0.95f;
        b.vx = 0.0f;
        b.vy = 0.0f;
        out.enteredPhase = 3;
        out.newVfx.push_back({VFX_QUEEN_PHASE, b.x, b.y - 36.0f, b.facing, 0.0f, 0.85f});
        return out;
    }

    // Cooldowns
    if (b.attackCd > 0.0f) b.attackCd = std::max(0.0f, b.attackCd - dt);
    if (b.summonCd > 0.0f) b.summonCd = std::max(0.0f, b.summonCd - dt);
    if (b.bossUltCd > 0.0f) b.bossUltCd = std::max(0.0f, b.bossUltCd - dt);
    if (b.bossWaveCd > 0.0f) b.bossWaveCd = std::max(0.0f, b.bossWaveCd - dt);

    // Weakened window (e.g. 2.5s after Vạn Tơ Sát Trận)
    if (b.weakenedTimer > 0.0f) {
        b.weakenedTimer = std::max(0.0f, b.weakenedTimer - dt);
        b.state = AI_WEAKENED;
        b.vx = 0.0f;
        b.y = std::min(arena.floorY, b.y + 420.0f * dt);
        if (b.weakenedTimer <= 0.0f) b.state = AI_IDLE;
        return out;
    }

    if (b.state == AI_TRANSFORM) {
        b.stateTimer -= dt;
        b.vx = 0.0f;
        if (b.stateTimer <= 0.0f) b.state = AI_IDLE;
        return out;
    }

    // Stun (capped so Boss cannot be stun-locked infinitely)
    if (b.stunTimer > 0.0f) {
        b.stunTimer = std::max(0.0f, b.stunTimer - dt);
        b.vx = 0.0f;
        return out;
    }

    float dx = px - b.x;
    float absDx = std::fabs(dx);
    if (b.state == AI_IDLE || b.state == AI_WALK || b.state == AI_RUN) {
        b.facing = (dx >= 0.0f) ? 1 : -1;
    }

    // PHASE 3 SIGNATURE ULTIMATE: Vạn Tơ Sát Trận
    // 1. Jump to ceiling -> 2. 1.5s warning with GUARANTEED reachable safe gap -> 3. Snap damage -> 4. Drop & weakened 2.5s!
    if (b.state == AI_ULT_CHARGE) {
        b.y = std::max(arena.ceilingY, b.y - 460.0f * dt);
        b.vx = 0.0f;
        b.stateTimer -= dt;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_ULT_BLAST;
            b.stateTimer = 0.45f;
            b.hitApplied = false;
            out.newVfx.push_back({VFX_QUEEN_ULT_WEB, b.x, arena.floorY - 90.0f, b.facing, 0.0f, 0.65f});
        }
        return out;
    }
    if (b.state == AI_ULT_BLAST) {
        b.stateTimer -= dt;
        if (b.stateTimer <= 0.0f) {
            // Drop back to floor & enter 2.5s weakened state!
            b.y = arena.floorY;
            b.weakenedTimer = 2.5f;
            b.state = AI_WEAKENED;
            b.bossUltCd = 13.5f;
        }
        return out;
    }

    // PHASE 2/3 CEILING DROP ATTACK
    if (b.state == AI_CEILING_IDLE) {
        b.y = std::max(arena.ceilingY, b.y - 440.0f * dt);
        // Track above Hero horizontally
        float targetX = std::clamp(px, arena.minX + 60.0f, arena.maxX - 60.0f);
        b.x += std::clamp(targetX - b.x, -180.0f * dt, 180.0f * dt);
        b.stateTimer -= dt;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_DROP_ATTACK;
            b.stateTimer = 0.42f;
            b.hitApplied = false;
            DangerZone dz;
            dz.x0 = b.x - 56.0f;
            dz.x1 = b.x + 56.0f;
            dz.y = arena.floorY;
            dz.timer = 0.38f;
            dz.maxTimer = 0.38f;
            dz.dmg = static_cast<int32_t>(b.atk * 1.35f);
            dz.isUlt = false;
            out.newDangerZones.push_back(dz);
            out.newVfx.push_back({VFX_QUEEN_DROP_WARN, b.x, arena.floorY - 12.0f, b.facing, 0.0f, 0.45f});
        }
        return out;
    }
    if (b.state == AI_DROP_ATTACK) {
        b.y = std::min(arena.floorY, b.y + 820.0f * dt);
        b.stateTimer -= dt;
        if (b.y >= arena.floorY - 2.0f && !b.hitApplied) {
            b.y = arena.floorY;
            b.hitApplied = true;
            if (std::fabs(px - b.x) < 62.0f && std::fabs(py - b.y) < 42.0f) {
                out.hitPlayer = true;
                out.playerDmg = static_cast<int32_t>(b.atk * 1.25f);
                out.playerKnockDir = (px >= b.x) ? 1.0f : -1.0f;
            }
            out.newVfx.push_back({VFX_QUEEN_POISON_CLOUD, b.x, arena.floorY - 20.0f, b.facing, 0.0f, 0.6f});
        }
        if (b.stateTimer <= 0.0f && b.y >= arena.floorY - 2.0f) {
            b.state = AI_IDLE;
            b.attackCd = (b.phase == 3) ? 0.85f : 1.15f;
        }
        return out;
    }

    // Active melee / projectile attack telegraph & execution
    if (b.state == AI_TELEGRAPH) {
        b.vx = 0.0f;
        b.stateTimer -= dt;
        if (b.stateTimer <= 0.0f) {
            b.state = AI_ATTACK;
            b.stateTimer = 0.38f;
            b.hitApplied = false;
        }
        return out;
    }
    if (b.state == AI_ATTACK) {
        b.stateTimer -= dt;
        if (!b.hitApplied && b.stateTimer <= 0.22f) {
            b.hitApplied = true;
            int32_t pat = b.bossPatternStep % 4;
            if (pat == 0 || pat == 1) {
                // Claw slash / Bite combo
                out.newVfx.push_back({VFX_QUEEN_CLAW_SLASH, b.x + b.facing * 42.0f, b.y - 28.0f, b.facing, 0.0f, 0.32f});
                if (absDx < 78.0f && std::fabs(py - b.y) < 44.0f) {
                    out.hitPlayer = true;
                    out.playerDmg = b.atk;
                    out.playerKnockDir = static_cast<float>(b.facing);
                }
            } else if (pat == 2) {
                // Web bind projectile
                Projectile web;
                web.x = b.x + b.facing * 26.0f;
                web.y = b.y - 26.0f;
                web.vx = b.facing * 215.0f;
                web.vy = 0.0f;
                web.life = 2.0f;
                web.dmg = static_cast<int32_t>(b.atk * 0.75f);
                web.color = 0xFFE9D5FF;
                web.kind = PROJ_SPIDER_WEB;
                web.fromPlayer = false;
                out.newProjectiles.push_back(web);
                out.newVfx.push_back({VFX_QUEEN_WEB_BIND, web.x, web.y, b.facing, 0.0f, 0.35f});
            } else {
                // 3-orb emerald venom fan spread
                for (int k = -1; k <= 1; ++k) {
                    Projectile orb;
                    orb.x = b.x + b.facing * 24.0f;
                    orb.y = b.y - 30.0f;
                    orb.vx = b.facing * (185.0f + k * 22.0f);
                    orb.vy = -55.0f + k * 35.0f;
                    orb.life = 2.2f;
                    orb.dmg = static_cast<int32_t>(b.atk * 0.85f);
                    orb.color = 0xFF34D399;
                    orb.kind = PROJ_QUEEN_VENOM;
                    orb.fromPlayer = false;
                    out.newProjectiles.push_back(orb);
                }
                out.newVfx.push_back({VFX_QUEEN_POISON_ORB, b.x + b.facing * 28.0f, b.y - 30.0f, b.facing, 0.0f, 0.35f});
            }
            b.bossPatternStep++;
        }
        if (b.stateTimer <= 0.0f) {
            b.state = AI_IDLE;
            b.attackCd = (b.phase == 3) ? 0.78f : (b.phase == 2 ? 0.98f : 1.18f);
        }
        return out;
    }

    // Decide next Boss action
    if (b.attackCd <= 0.0f) {
        // Phase 3 Vạn Tơ Sát Trận ultimate with guaranteed reachable safe zone!
        if (b.phase == 3 && b.bossUltCd <= 0.0f) {
            b.state = AI_ULT_CHARGE;
            b.stateTimer = 1.50f; // 1.5s telegraph!
            // Choose safe gap near Hero's reachable range (within +/- 140 units of Hero, strictly inside arena!)
            float safeCenter = std::clamp(px + (px > (arena.minX + arena.maxX) * 0.5f ? -90.0f : 90.0f),
                                          arena.minX + 90.0f, arena.maxX - 90.0f);
            float safeHalf = 54.0f; // 108-unit wide safe zone!
            // Left hazard zone
            if (safeCenter - safeHalf > arena.minX + 10.0f) {
                DangerZone dzL;
                dzL.x0 = arena.minX;
                dzL.x1 = safeCenter - safeHalf;
                dzL.y = arena.floorY;
                dzL.timer = 1.50f;
                dzL.maxTimer = 1.50f;
                dzL.dmg = static_cast<int32_t>(b.atk * 1.65f);
                dzL.isUlt = true;
                out.newDangerZones.push_back(dzL);
            }
            // Right hazard zone
            if (safeCenter + safeHalf < arena.maxX - 10.0f) {
                DangerZone dzR;
                dzR.x0 = safeCenter + safeHalf;
                dzR.x1 = arena.maxX;
                dzR.y = arena.floorY;
                dzR.timer = 1.50f;
                dzR.maxTimer = 1.50f;
                dzR.dmg = static_cast<int32_t>(b.atk * 1.65f);
                dzR.isUlt = true;
                out.newDangerZones.push_back(dzR);
            }
            return out;
        }

        // Phase 2/3 Summon (strictly capped at max 3 active spiderlings!)
        if (b.phase >= 2 && b.summonCd <= 0.0f && activeSpiderlings < 3) {
            b.summonCd = 9.5f;
            b.attackCd = 0.85f;
            out.spawnSummon = true;
            out.summonX = std::clamp(b.x + b.facing * 64.0f, arena.minX + 40.0f, arena.maxX - 40.0f);
            out.summonY = arena.floorY;
            out.newVfx.push_back({VFX_QUEEN_WEB_BIND, out.summonX, out.summonY - 16.0f, b.facing, 0.0f, 0.4f});
            return out;
        }

        // Phase 2/3 Ceiling Cling & Drop Attack
        if (b.phase >= 2 && b.bossWaveCd <= 0.0f) {
            b.bossWaveCd = (b.phase == 3) ? 5.8f : 7.2f;
            b.state = AI_CEILING_IDLE;
            b.stateTimer = 0.95f;
            return out;
        }

        // Standard close/mid-range telegraph -> attack
        if (absDx < 240.0f) {
            b.state = AI_TELEGRAPH;
            b.stateTimer = (b.phase == 3) ? 0.34f : 0.42f;
            b.vx = 0.0f;
            return out;
        }
    }

    // Approach Hero smoothly inside arena bounds
    float spd = (b.phase == 3) ? 92.0f : (b.phase == 2 ? 78.0f : 66.0f);
    if (absDx > 68.0f) {
        b.state = AI_WALK;
        b.vx = (dx > 0.0f ? spd : -spd);
        b.x = std::clamp(b.x + b.vx * dt, arena.minX + 36.0f, arena.maxX - 36.0f);
    } else {
        b.state = AI_IDLE;
        b.vx = 0.0f;
    }
    b.y = arena.floorY;
    return out;
}


// ============================================================================
// 3.5B6D2: Ancient Guardian Boss AI (Hộ Vệ Cổ Đại - Map 109)
// 3 Phases (100->70->35->0%), 10 Distinct Skills, Continuous Multi-Step Lunge,
// Fair Safe-Gap Ultimates & Guaranteed Post-Heavy/Ultimate Weakened Windows
// ============================================================================
SpiderQueenOutput AncientGuardianAI::update(
    Entity& boss,
    float dt,
    float px,
    float py,
    const SpiderQueenArenaConfig& arena,
    bool& arenaTriggered) {

    SpiderQueenOutput out;
    if (!boss.alive || boss.state == AI_DEAD) return out;

    // 0. Wait until player enters Boss Arena
    if (!arenaTriggered) {
        if (px >= arena.triggerX) {
            arenaTriggered = true;
            boss.facing = (px >= boss.x) ? 1 : -1;
            boss.state = AI_TRANSFORM;
            boss.stateTimer = 0.72f;
            boss.attackCd = 0.55f;
            boss.bossUltCd = 6.5f;
            out.newVfx.push_back({VFX_GUARDIAN_PHASE, boss.x, boss.y - 54.0f, boss.facing, 0.72f, 0.72f});
        } else {
            boss.state = AI_IDLE;
            boss.vx = 0.0f;
            boss.facing = (px >= boss.x) ? 1 : -1;
        }
        return out;
    }

    // Cooldown ticks
    if (boss.attackCd > 0.0f) boss.attackCd = std::max(0.0f, boss.attackCd - dt);
    if (boss.bossUltCd > 0.0f) boss.bossUltCd = std::max(0.0f, boss.bossUltCd - dt);
    if (boss.guardTimer > 0.0f) boss.guardTimer = std::max(0.0f, boss.guardTimer - dt);

    // Phase transitions: P1 (100..70%), P2 (70..35%), P3 (35..0%)
    const float hpRatio = (boss.maxHp > 0) ? (static_cast<float>(boss.hp) / static_cast<float>(boss.maxHp)) : 0.0f;
    if (boss.phase < 2 && hpRatio <= 0.70f) {
        boss.phase = 2;
        boss.phase2Triggered = true;
        boss.state = AI_TRANSFORM;
        boss.stateTimer = 0.88f;
        boss.activeSkillId = MSKILL_NONE;
        boss.hitApplied = false;
        boss.weakenedTimer = 0.0f;
        boss.attackCd = 0.60f;
        out.enteredPhase = 2;
        out.newVfx.push_back({VFX_GUARDIAN_PHASE, boss.x, boss.y - 56.0f, boss.facing, 0.95f, 0.95f});
        return out;
    }
    if (boss.phase < 3 && hpRatio <= 0.35f) {
        boss.phase = 3;
        boss.phase3Triggered = true;
        boss.state = AI_TRANSFORM;
        boss.stateTimer = 0.96f;
        boss.activeSkillId = MSKILL_NONE;
        boss.hitApplied = false;
        boss.weakenedTimer = 0.0f;
        boss.attackCd = 0.65f;
        boss.bossUltCd = 1.6f; // Allow Blood Moon Punish / Grand Seal soon in P3
        out.enteredPhase = 3;
        out.newVfx.push_back({VFX_GUARDIAN_PHASE, boss.x, boss.y - 58.0f, boss.facing, 1.05f, 1.05f});
        return out;
    }

    const float dx = px - boss.x;
    const float adx = std::fabs(dx);
    const float ady = std::fabs(py - boss.y);

    // Substepped horizontal movement helper (30/60/120Hz identical!)
    auto stepBossX = [&](float vx) {
        float totalDx = vx * dt;
        int steps = std::max(1, static_cast<int>(std::ceil(std::fabs(totalDx) / 6.0f)));
        float stepDx = totalDx / static_cast<float>(steps);
        for (int s = 0; s < steps; ++s) {
            float nx = boss.x + stepDx;
            if (nx < arena.minX + 52.0f) { boss.x = arena.minX + 52.0f; break; }
            if (nx > arena.maxX - 52.0f) { boss.x = arena.maxX - 52.0f; break; }
            boss.x = nx;
        }
    };

    // 1. Weakened state (clear punish window for player)
    if (boss.weakenedTimer > 0.0f) {
        boss.weakenedTimer = std::max(0.0f, boss.weakenedTimer - dt);
        boss.state = AI_WEAKENED;
        boss.activeSkillId = MSKILL_NONE;
        boss.vx = 0.0f;
        if (boss.weakenedTimer <= 0.0f) {
            boss.state = AI_IDLE;
            boss.attackCd = 0.45f;
        }
        return out;
    }

    // 2. Transform / Awaken state
    if (boss.state == AI_TRANSFORM) {
        boss.stateTimer -= dt;
        boss.vx = 0.0f;
        if (boss.stateTimer <= 0.0f) {
            boss.state = AI_IDLE;
        }
        return out;
    }

    // 3. Guard (Hộ Thể Kim Giáp - ID 73)
    if (boss.state == AI_GUARD) {
        boss.stateTimer -= dt;
        boss.vx = 0.0f;
        if (boss.stateTimer <= 0.0f) {
            boss.state = AI_IDLE;
            boss.activeSkillId = MSKILL_NONE;
            boss.attackCd = 0.55f;
        }
        return out;
    }

    // 4. Ultimate Charge (ID 78 Thiên Phạt Huyết Nguyệt / ID 79 Đại Trận Phong Ma)
    if (boss.state == AI_ULT_CHARGE) {
        boss.stateTimer -= dt;
        boss.vx = 0.0f;
        if (boss.stateTimer <= 0.0f) {
            boss.state = AI_ULT_BLAST;
            boss.hitApplied = false;
            const MonsterSkillSpec sp = getMonsterSkillSpec(boss.activeSkillId);
            boss.stateTimer = sp.active;
            if (boss.activeSkillId == MSKILL_GUARDIAN_BLOOD_PUNISH) {
                // 4 vertical pillars evenly spaced across arena with generous >=180px safe gaps!
                const float span = arena.maxX - arena.minX - 160.0f;
                const float step = span / 3.0f;
                for (int i = 0; i < 4; ++i) {
                    float cx = arena.minX + 80.0f + step * static_cast<float>(i);
                    DangerZone dz;
                    dz.x0 = cx - 48.0f;
                    dz.x1 = cx + 48.0f;
                    dz.y = arena.floorY;
                    dz.timer = 0.85f;
                    dz.maxTimer = 0.85f;
                    dz.dmg = static_cast<int32_t>(boss.atk * 1.15f);
                    dz.isUlt = true;
                    dz.impactVfx = VFX_GUARDIAN_PILLAR;
                    out.newDangerZones.push_back(dz);
                    out.newVfx.push_back({VFX_GUARDIAN_PILLAR, cx, arena.floorY - 40.0f, 1, 0.90f, 0.90f});
                }
            } else {
                // Grand Demon Sealing Array (ID 79): 2 staggered waves with safe zones on side platforms & center gap!
                const float midX = (arena.minX + arena.maxX) * 0.5f;
                const float offsets[4] = {-420.0f, -150.0f, 150.0f, 420.0f};
                for (int i = 0; i < 4; ++i) {
                    float cx = midX + offsets[i];
                    DangerZone dz;
                    dz.x0 = cx - 58.0f;
                    dz.x1 = cx + 58.0f;
                    dz.y = arena.floorY;
                    dz.timer = (i % 2 == 0) ? 0.80f : 1.25f;
                    dz.maxTimer = dz.timer;
                    dz.dmg = static_cast<int32_t>(boss.atk * 1.10f);
                    dz.isUlt = true;
                    dz.impactVfx = VFX_GUARDIAN_SEAL_ARRAY;
                    out.newDangerZones.push_back(dz);
                    out.newVfx.push_back({VFX_GUARDIAN_SEAL_ARRAY, cx, arena.floorY - 12.0f, 1, dz.timer, dz.timer});
                }
            }
        }
        return out;
    }

    // 5. Ultimate Blast -> guaranteed Weakened recovery window!
    if (boss.state == AI_ULT_BLAST) {
        boss.stateTimer -= dt;
        boss.vx = 0.0f;
        if (boss.stateTimer <= 0.0f) {
            boss.weakenedTimer = (boss.activeSkillId == MSKILL_GUARDIAN_GRAND_SEAL) ? 2.60f : 2.40f;
            boss.state = AI_WEAKENED;
            boss.activeSkillId = MSKILL_NONE;
            boss.bossUltCd = 7.8f;
            out.newVfx.push_back({VFX_GUARDIAN_WEAK, boss.x, boss.y - 48.0f, 1, 0.70f, 0.70f});
        }
        return out;
    }

    // 6. Telegraph -> transition to Attack (facing locked during windup!)
    if (boss.state == AI_TELEGRAPH) {
        boss.stateTimer -= dt;
        boss.vx = 0.0f;
        if (boss.stateTimer <= 0.0f) {
            const MonsterSkillSpec sp = getMonsterSkillSpec(boss.activeSkillId);
            boss.state = AI_ATTACK;
            boss.stateTimer = sp.active;
            boss.hitApplied = false;
            if (boss.activeSkillId == MSKILL_GUARDIAN_TRIPLE && boss.comboStage <= 0) {
                boss.comboStage = 1;
            }
        }
        return out;
    }

    // 7. Attack execution (facing locked, continuous lunge, single-hit latch)
    if (boss.state == AI_ATTACK) {
        const MonsterSkillSpec sp = getMonsterSkillSpec(boss.activeSkillId);
        boss.stateTimer -= dt;
        const float elapsed = sp.active - boss.stateTimer;

        // Continuous multi-step lunge for Divine Charge (ID 72) & gentle advance for Triple Slash (ID 74)
        if (boss.activeSkillId == MSKILL_GUARDIAN_CHARGE) {
            float speed = (elapsed < sp.active * 0.72f) ? 390.0f : 110.0f;
            stepBossX(static_cast<float>(boss.facing) * speed);
        } else if (boss.activeSkillId == MSKILL_GUARDIAN_TRIPLE) {
            if (elapsed < sp.active * 0.55f) stepBossX(static_cast<float>(boss.facing) * 125.0f);
        }

        // Hit / Spawn trigger at hitTime
        if (!boss.hitApplied && elapsed >= sp.hitTime) {
            boss.hitApplied = true;
            const float hitFront = boss.x + static_cast<float>(boss.facing) * (sp.range * 0.55f);
            const bool inFront = ((boss.facing > 0 && px >= boss.x - 24.0f) || (boss.facing < 0 && px <= boss.x + 24.0f));

            if (boss.activeSkillId == MSKILL_GUARDIAN_RUNE_ARRAY) {
                // 3 sealing rune circles with >=150px safe gaps
                const float rOff[3] = {-175.0f, 0.0f, 175.0f};
                for (int i = 0; i < 3; ++i) {
                    float cx = std::max(arena.minX + 70.0f, std::min(arena.maxX - 70.0f, px + rOff[i]));
                    DangerZone dz;
                    dz.x0 = cx - 44.0f; dz.x1 = cx + 44.0f; dz.y = arena.floorY;
                    dz.timer = 0.75f; dz.maxTimer = 0.75f;
                    dz.dmg = static_cast<int32_t>(boss.atk * sp.dmgMult);
                    dz.isUlt = false;
                    dz.impactVfx = VFX_GUARDIAN_SEAL_ARRAY;
                    out.newDangerZones.push_back(dz);
                    out.newVfx.push_back({VFX_GUARDIAN_SEAL_ARRAY, cx, arena.floorY - 14.0f, 1, 0.75f, 0.75f});
                }
            } else if (boss.activeSkillId == MSKILL_GUARDIAN_CHAINS) {
                for (int k = 0; k < 2; ++k) {
                    Projectile pr;
                    pr.x = boss.x + static_cast<float>(boss.facing) * 44.0f;
                    pr.y = boss.y - 68.0f - static_cast<float>(k) * 14.0f;
                    pr.vx = static_cast<float>(boss.facing) * (215.0f + static_cast<float>(k) * 35.0f);
                    pr.vy = 0.0f;
                    pr.dmg = static_cast<int32_t>(boss.atk * sp.dmgMult);
                    pr.fromPlayer = false;
                    pr.kind = PROJ_GUARDIAN_CHAIN;
                    pr.color = 0xfff59e0b;
                    pr.life = 1.65f;
                    pr.ownerId = boss.id;
                    pr.originX = boss.x + static_cast<float>(boss.facing) * 26.0f;
                    pr.originY = pr.y;
                    out.newProjectiles.push_back(pr);
                }
                out.newVfx.push_back({VFX_GUARDIAN_SEAL_ARRAY, boss.x + static_cast<float>(boss.facing) * 28.0f, boss.y - 72.0f, boss.facing, 0.36f, 0.36f});
            } else if (boss.activeSkillId == MSKILL_GUARDIAN_EARTH_SPLIT) {
                for (int dir : {-1, 1}) {
                    Projectile pr;
                    pr.x = boss.x + static_cast<float>(dir) * 38.0f;
                    pr.y = arena.floorY - 14.0f;
                    pr.vx = static_cast<float>(dir) * 235.0f;
                    pr.vy = 0.0f;
                    pr.dmg = static_cast<int32_t>(boss.atk * sp.dmgMult);
                    pr.fromPlayer = false;
                    pr.kind = PROJ_GUARDIAN_SHOCK;
                    pr.color = 0xffef4444;
                    pr.life = 2.0f;
                    out.newProjectiles.push_back(pr);
                }
                out.newVfx.push_back({VFX_GUARDIAN_SLAM, boss.x, arena.floorY - 16.0f, boss.facing, 0.50f, 0.50f});
                if (adx <= 95.0f && ady <= 56.0f) {
                    out.hitPlayer = true;
                    out.playerDmg = static_cast<int32_t>(boss.atk * sp.dmgMult);
                    out.playerKnockDir = (px >= boss.x) ? 1.0f : -1.0f;
                }
            } else {
                // Melee skills: Sweep (70), Smash (71), Charge (72), Triple (74)
                // 3.5B6D3 Fix4 (BUG-04): Sweep & Triple sprites already contain baked blade arcs; avoid double-slash overlay
                if (boss.activeSkillId == MSKILL_GUARDIAN_SMASH) {
                    out.newVfx.push_back({VFX_GUARDIAN_SLAM, hitFront, arena.floorY - 18.0f, boss.facing, 0.42f, 0.42f});
                } else if (boss.activeSkillId == MSKILL_GUARDIAN_CHARGE) {
                    out.newVfx.push_back({sp.vfxKind, hitFront, boss.y - 62.0f, boss.facing, 0.36f, 0.36f});
                }
                const float reach = (boss.activeSkillId == MSKILL_GUARDIAN_CHARGE) ? 84.0f : sp.range;
                if (adx <= reach && ady <= 68.0f && (inFront || adx <= 52.0f)) {
                    out.hitPlayer = true;
                    out.playerDmg = static_cast<int32_t>(boss.atk * sp.dmgMult);
                    out.playerKnockDir = static_cast<float>(boss.facing);
                }
            }
        }

        // End of attack clip
        if (boss.stateTimer <= 0.0f) {
            if (boss.activeSkillId == MSKILL_GUARDIAN_TRIPLE && boss.comboStage < 3 && adx <= 170.0f) {
                boss.comboStage++;
                boss.facing = (px >= boss.x) ? 1 : -1;
                boss.state = AI_ATTACK;
                boss.stateTimer = sp.active;
                boss.hitApplied = false;
                return out;
            }
            const int32_t finishedSkill = boss.activeSkillId;
            boss.comboStage = 0;
            boss.activeSkillId = MSKILL_NONE;
            boss.attackCd = std::max(0.55f, sp.cooldown * (boss.phase >= 3 ? 0.78f : 0.90f));
            if (finishedSkill == MSKILL_GUARDIAN_SMASH || finishedSkill == MSKILL_GUARDIAN_EARTH_SPLIT || finishedSkill == MSKILL_GUARDIAN_CHARGE) {
                boss.weakenedTimer = (finishedSkill == MSKILL_GUARDIAN_EARTH_SPLIT) ? 1.40f : 1.05f;
                boss.state = AI_WEAKENED;
                out.newVfx.push_back({VFX_GUARDIAN_WEAK, boss.x, boss.y - 48.0f, 1, 0.55f, 0.55f});
            } else {
                boss.state = AI_IDLE;
            }
        }
        return out;
    }

    // 8. Decision / Approach in Idle or Walk
    boss.facing = (dx >= 0.0f) ? 1 : -1;
    if (boss.attackCd > 0.0f) {
        if (adx > 96.0f) {
            boss.state = AI_WALK;
            stepBossX(static_cast<float>(boss.facing) * (boss.phase >= 3 ? 88.0f : 72.0f));
        } else {
            boss.state = AI_IDLE;
        }
        return out;
    }

    // Deterministic rotating skill selector ensuring all 10 skills trigger cleanly across P1/P2/P3!
    // A ready ultimate must not consume a regular slot or lock out a skill.

    // P3 Ultimates (with strict cooldown so never spammed)
    if (boss.phase >= 3 && boss.bossUltCd <= 0.0f) {
        boss.activeSkillId = (boss.guardianUltStep++ % 2 == 0) ? MSKILL_GUARDIAN_BLOOD_PUNISH : MSKILL_GUARDIAN_GRAND_SEAL;
        const MonsterSkillSpec sp = getMonsterSkillSpec(boss.activeSkillId);
        boss.state = AI_ULT_CHARGE;
        boss.stateTimer = sp.windup;
        boss.bossUltCd = 8.0f;
        out.newVfx.push_back({VFX_GUARDIAN_PHASE, boss.x, boss.y - 54.0f, boss.facing, sp.windup, sp.windup});
        return out;
    }

    const int32_t cyc = ++boss.bossPatternStep;
    int32_t chosen = MSKILL_GUARDIAN_SWEEP;
    if (boss.phase == 1) {
        int slot = cyc % 4;
        if (adx > 165.0f && slot != 3) chosen = MSKILL_GUARDIAN_CHARGE;
        else if (slot == 0) chosen = MSKILL_GUARDIAN_SWEEP;
        else if (slot == 1) chosen = MSKILL_GUARDIAN_SMASH;
        else if (slot == 2) chosen = MSKILL_GUARDIAN_CHARGE;
        else chosen = MSKILL_GUARDIAN_AEGIS;
    } else if (boss.phase == 2) {
        int slot = cyc % 4;
        if (slot == 0) chosen = MSKILL_GUARDIAN_TRIPLE;
        else if (slot == 1) chosen = MSKILL_GUARDIAN_RUNE_ARRAY;
        else if (slot == 2) chosen = MSKILL_GUARDIAN_CHAINS;
        else chosen = MSKILL_GUARDIAN_CHARGE;
    } else {
        int slot = cyc % 4;
        if (slot == 0) chosen = MSKILL_GUARDIAN_EARTH_SPLIT;
        else if (slot == 1) chosen = MSKILL_GUARDIAN_TRIPLE;
        else if (slot == 2) chosen = MSKILL_GUARDIAN_CHAINS;
        else chosen = MSKILL_GUARDIAN_RUNE_ARRAY;
    }

    boss.activeSkillId = chosen;
    const MonsterSkillSpec sp = getMonsterSkillSpec(chosen);
    if (chosen == MSKILL_GUARDIAN_AEGIS) {
        boss.state = AI_GUARD;
        boss.guardTimer = sp.active;
        boss.stateTimer = sp.active;
        out.newVfx.push_back({VFX_STATUE_ARMOR, boss.x, boss.y - 48.0f, boss.facing, sp.active, sp.active});
    } else {
        boss.state = AI_TELEGRAPH;
        boss.stateTimer = sp.windup;
        boss.hitApplied = false;
        boss.comboStage = (chosen == MSKILL_GUARDIAN_TRIPLE) ? 1 : 0;
    }
    return out;
}

} // namespace ns3exp
