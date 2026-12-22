#include "skill_system.hpp"
#include "combat_system.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void SkillRuntime::initDefaults() {
    // 0: Loi Dinh Tram (4s, 8% MP)
    slots[0] = { 0.0f, 4.0f, 0.08f, false };
    // 1: Hoa Long Kiem (7s, 12% MP)
    slots[1] = { 0.0f, 7.0f, 0.12f, false };
    // 2: Anh Phan Than (15s, 18% MP)
    slots[2] = { 0.0f, 15.0f, 0.18f, false };
    // 3: Huyet Nguyet Tram (30s, 30% MP, requires 100% Rage)
    slots[3] = { 0.0f, 30.0f, 0.30f, true };
    rage = 0;
    rageHitGateTimer = 0.0f;
    clones.clear();
}

void SkillRuntime::resetAll() {
    for (int i = 0; i < 4; ++i) slots[i].cooldown = 0.0f;
    rage = 0;
    rageHitGateTimer = 0.0f;
    clones.clear();
}

void SkillRuntime::updateCooldowns(float dt) {
    for (int i = 0; i < 4; ++i) {
        if (slots[i].cooldown > 0.0f) {
            slots[i].cooldown = std::max(0.0f, slots[i].cooldown - dt);
        }
    }
    if (rageHitGateTimer > 0.0f) {
        rageHitGateTimer = std::max(0.0f, rageHitGateTimer - dt);
    }
}

int32_t SkillRuntime::mpCostFor(int32_t skillIdx, int32_t maxMp) const {
    if (skillIdx < 0 || skillIdx >= 4) return 0;
    return std::max(1, static_cast<int32_t>(std::round(maxMp * slots[skillIdx].mpCostPct)));
}

bool SkillRuntime::canCast(int32_t skillIdx, int32_t curMp, int32_t maxMp, const CombatBalance& bal) const {
    if (skillIdx < 0 || skillIdx >= 4) return false;
    const auto& s = slots[skillIdx];
    if (s.cooldown > 0.0f) return false;
    if (curMp < mpCostFor(skillIdx, maxMp)) return false;
    if (s.requiresFullRage && rage < bal.rageMax) return false;
    return true;
}

void SkillRuntime::addRage(int32_t delta, bool isMultiHit, const CombatBalance& bal) {
    if (delta <= 0) return;
    if (isMultiHit) {
        if (rageHitGateTimer > 0.0f) return;
        rageHitGateTimer = bal.rageMultiHitCd;
    }
    rage = std::min(bal.rageMax, rage + delta);
}

bool SkillSystem::castSkill(int32_t skillIdx,
                            SkillRuntime& rt,
                            const CombatBalance& bal,
                            const CombatStats& heroStats,
                            HeroStatusState& heroStatus,
                            float& px, float& py, int32_t facing, float worldW,
                            int32_t& curMp, int32_t maxMp,
                            std::vector<Entity>& entities,
                            const SkillCastCallbacks& cb) {
    if (!rt.canCast(skillIdx, curMp, maxMp, bal)) return false;

    const int32_t cost = rt.mpCostFor(skillIdx, maxMp);
    curMp = std::max(0, curMp - cost);
    rt.slots[skillIdx].cooldown = rt.slots[skillIdx].maxCooldown;

    if (skillIdx == 0) {
        // SKILL 1: LOI DINH TRAM (dash-slash through enemies, 240% ATK, 0.5s stun on normal/elite, blue lightning)
        const float startX = px;
        const float dashDist = 72.0f;
        const float endX = std::clamp(px + facing * dashDist, 24.0f, worldW - 24.0f);
        // Spawn 4 electric-blue afterimages along dash path
        for (int k = 0; k < 4; ++k) {
            float u = k / 3.0f;
            float ax = startX + (endX - startX) * u;
            cb.spawnAfterimage(ax, py, facing, HERO_DASH, 0xff54ceff);
        }
        cb.spawnVfx(VFX_LIGHTNING_CAST, startX + facing * 18.0f, py - 14.0f, facing, 0.28f);
        px = endX;
        const float gY = cb.groundAt(px);
        if (py > gY) py = gY;
        heroStatus.dashIFrameTimer = std::max(heroStatus.dashIFrameTimer, 0.16f);

        const float minX = std::min(startX, endX) - 24.0f;
        const float maxX = std::max(startX, endX) + 28.0f;
        int32_t hits = 0;
        for (auto& e : entities) {
            if (!e.alive) continue;
            if (e.x >= minX && e.x <= maxX && std::fabs(e.y - py) <= 44.0f) {
                int32_t rawDmg = static_cast<int32_t>(std::round(heroStats.atk * 2.40f));
                cb.damageEntity(e, rawDmg, static_cast<float>(facing), true, POPUP_SKILL);
                StatusEffectsSystem::applyEntityStun(e, 0.50f);
                cb.spawnVfx(VFX_LIGHTNING, e.x, e.y, facing, 0.36f);
                cb.spawnParticles(e.x, e.y - 16.0f, 0xff62dcff, 12, 90.0f);
                hits++;
            }
        }
        if (hits == 0) {
            cb.spawnVfx(VFX_LIGHTNING, endX, py, facing, 0.36f);
        } else {
            cb.triggerHitStopAndShake(0.055f, 4.5f);
        }
        cb.spawnParticles(endX, py - 14.0f, 0xff9ef0ff, 10, 75.0f);
        return true;
    }

    if (skillIdx == 1) {
        // SKILL 2: HOA LONG KIEM (piercing flame dragon, 280% ATK direct + 3s Burn 30% ATK/s)
        Projectile p;
        p.x = px + facing * 22.0f;
        p.y = py - 18.0f;
        p.vx = facing * 240.0f;
        p.vy = 0.0f;
        p.life = 1.25f;
        p.dmg = static_cast<int32_t>(std::round(heroStats.atk * 2.80f));
        p.color = 0xffff7824;
        p.kind = PROJ_FIRE_DRAGON;
        p.fromPlayer = true;
        p.piercing = true;
        p.remainingHits = 8;
        p.burnSec = 3.0f;
        p.burnDmg = std::max(1, static_cast<int32_t>(std::round(heroStats.atk * 0.30f)));
        cb.spawnProjectile(p);
        cb.spawnParticles(p.x, p.y, 0xffff9636, 12, 70.0f);
        return true;
    }

    if (skillIdx == 2) {
        // SKILL 3: ANH PHAN THAN (2 autonomous ninja clones, 6s, 35% Hero ATK, cannot re-summon or double loot)
        rt.clones.clear();
        const float offsets[2] = { -26.0f, 26.0f };
        for (int i = 0; i < 2; ++i) {
            ShadowClone cl;
            cl.x = std::clamp(px + offsets[i], 28.0f, worldW - 28.0f);
            cl.y = cb.groundAt(cl.x);
            cl.facing = facing;
            cl.animState = HERO_IDLE;
            cl.life = 6.0f;
            cl.maxLife = 6.0f;
            cl.attackCd = 0.25f + i * 0.18f;
            cl.atk = std::max(1, static_cast<int32_t>(std::round(heroStats.atk * 0.35f)));
            rt.clones.push_back(cl);
            cb.spawnVfx(VFX_CLONE_SMOKE, cl.x, cl.y, facing, 0.32f);
            cb.spawnParticles(cl.x, cl.y - 16.0f, 0xffa682ff, 10, 55.0f);
        }
        return true;
    }

    if (skillIdx == 3) {
        // SKILL 4: HUYET NGUYET TRAM (requires 100% Rage -> consumes Rage, 650% ATK over 5 hits, triggers 8s Awakening)
        rt.rage = 0;
        StatusEffectsSystem::activateAwakening(heroStatus, bal);
        heroStatus.dashIFrameTimer = std::max(heroStatus.dashIFrameTimer, 0.35f);

        Projectile ult;
        ult.x = px + facing * 30.0f;
        ult.y = py - 24.0f;
        ult.vx = facing * 195.0f;
        ult.vy = 0.0f;
        ult.life = 1.35f;
        // 5 hits totaling 650% ATK => 130% ATK per hit
        ult.dmg = static_cast<int32_t>(std::round(heroStats.atk * 1.30f));
        ult.color = 0xffff244c;
        ult.kind = PROJ_BLOOD_CRESCENT;
        ult.fromPlayer = true;
        ult.piercing = true;
        ult.remainingHits = 5;
        ult.hitIntervalTimer = 0.0f;
        cb.spawnProjectile(ult);

        cb.spawnVfx(VFX_ULT_CAST, px, py, facing, 0.55f);
        cb.spawnParticles(px, py - 20.0f, 0xffff365c, 22, 110.0f);
        cb.triggerHitStopAndShake(0.085f, 7.5f);
        return true;
    }

    return false;
}

void SkillSystem::updateClones(SkillRuntime& rt, float dt,
                               std::vector<Entity>& entities,
                               const SkillCastCallbacks& cb) {
    for (size_t i = 0; i < rt.clones.size(); ) {
        auto& cl = rt.clones[i];
        cl.life -= dt;
        if (cl.life <= 0.0f) {
            cb.spawnAfterimage(cl.x, cl.y, cl.facing, cl.animState, 0xff9878ff);
            cb.spawnVfx(VFX_CLONE_EXPIRE, cl.x, cl.y, cl.facing, 0.32f);
            cb.spawnParticles(cl.x, cl.y - 16.0f, 0xff80d8ff, 8, 50.0f);
            rt.clones.erase(rt.clones.begin() + i);
            continue;
        }

        if (cl.attackCd > 0.0f) cl.attackCd = std::max(0.0f, cl.attackCd - dt);

        // Find nearest living enemy within 260 units
        Entity* target = nullptr;
        float bestDist = 260.0f;
        for (auto& e : entities) {
            if (!e.alive) continue;
            float d = std::fabs(e.x - cl.x);
            if (d < bestDist) {
                bestDist = d;
                target = &e;
            }
        }

        if (cl.attackTimer > 0.0f) {
            cl.attackTimer -= dt;
            cl.animState = HERO_ATK1;
            if (!cl.hitApplied && cl.attackTimer <= 0.16f) {
                cl.hitApplied = true;
                if (target && std::fabs(target->x - cl.x) <= 44.0f) {
                    cb.spawnVfx(VFX_CLONE_SLASH, cl.x + cl.facing * 18.0f, cl.y - 14.0f, cl.facing, 0.20f);
                    cb.damageEntity(*target, cl.atk, static_cast<float>(cl.facing), true, POPUP_SKILL);
                    cb.spawnParticles(target->x, target->y - 14.0f, 0xffa888ff, 5, 55.0f);
                }
            }
        } else if (target) {
            float dx = target->x - cl.x;
            cl.facing = (dx >= 0.0f) ? 1 : -1;
            if (std::fabs(dx) > 30.0f) {
                cl.vx = cl.facing * 124.0f;
                cl.animState = cl.onGround ? HERO_RUN : HERO_JUMP;
                // Jump if target is elevated (e.g. Wisp)
                if (cl.onGround && target->y < cl.y - 20.0f) {
                    cl.vy = -220.0f;
                    cl.onGround = false;
                }
            } else {
                cl.vx = 0.0f;
                if (cl.attackCd <= 0.0f) {
                    cl.attackTimer = 0.28f;
                    cl.hitApplied = false;
                    cl.attackCd = 0.65f;
                    cl.animState = HERO_ATK1;
                } else {
                    cl.animState = HERO_IDLE;
                }
            }
        } else {
            cl.vx = 0.0f;
            cl.animState = HERO_IDLE;
        }

        cl.vy += 760.0f * dt;
        cl.x += cl.vx * dt;
        cl.y += cl.vy * dt;
        float gY = cb.groundAt(cl.x);
        if (cl.y >= gY) {
            cl.y = gY;
            cl.vy = 0.0f;
            cl.onGround = true;
        }
        ++i;
    }
}

} // namespace ns3exp
