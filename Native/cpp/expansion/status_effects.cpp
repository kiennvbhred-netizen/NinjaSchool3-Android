#include "status_effects.hpp"
#include <algorithm>

namespace ns3exp {

void HeroStatusState::resetAll() {
    slowTimer = 0.0f;
    stunTimer = 0.0f;
    stunImmunityTimer = 0.0f;
    awakeningTimer = 0.0f;
    perfectDodgeBuffTimer = 0.0f;
    respawnInvulnTimer = 0.0f;
    dashIFrameTimer = 0.0f;
    hurtInvulnTimer = 0.0f;
}

void StatusEffectsSystem::updateHeroStatuses(HeroStatusState& st, float dt) {
    if (st.slowTimer > 0.0f) st.slowTimer = std::max(0.0f, st.slowTimer - dt);
    if (st.stunTimer > 0.0f) st.stunTimer = std::max(0.0f, st.stunTimer - dt);
    if (st.stunImmunityTimer > 0.0f) st.stunImmunityTimer = std::max(0.0f, st.stunImmunityTimer - dt);
    if (st.awakeningTimer > 0.0f) st.awakeningTimer = std::max(0.0f, st.awakeningTimer - dt);
    if (st.perfectDodgeBuffTimer > 0.0f) st.perfectDodgeBuffTimer = std::max(0.0f, st.perfectDodgeBuffTimer - dt);
    if (st.respawnInvulnTimer > 0.0f) st.respawnInvulnTimer = std::max(0.0f, st.respawnInvulnTimer - dt);
    if (st.dashIFrameTimer > 0.0f) st.dashIFrameTimer = std::max(0.0f, st.dashIFrameTimer - dt);
    if (st.hurtInvulnTimer > 0.0f) st.hurtInvulnTimer = std::max(0.0f, st.hurtInvulnTimer - dt);
}

void StatusEffectsSystem::applyHeroSlow(HeroStatusState& st, float sec) {
    if (sec > st.slowTimer) st.slowTimer = sec;
}

bool StatusEffectsSystem::applyHeroStun(HeroStatusState& st, float sec) {
    // Anti-stunlock: after a stun, player is immune to stun for 2.5s
    if (st.stunImmunityTimer > 0.0f || st.isInvulnerable()) return false;
    st.stunTimer = std::max(st.stunTimer, std::min(sec, 0.65f));
    st.stunImmunityTimer = 2.5f;
    return true;
}

void StatusEffectsSystem::activateAwakening(HeroStatusState& st, const CombatBalance& bal) {
    // Refreshes exact duration, never stacks stats infinitely
    st.awakeningTimer = bal.awakeningDur;
}

void StatusEffectsSystem::activatePerfectDodgeBuff(HeroStatusState& st, float sec) {
    st.perfectDodgeBuffTimer = sec;
}

void StatusEffectsSystem::applyEntityStun(Entity& e, float sec) {
    if (!e.alive || sec <= 0.0f) return;
    // Boss is immune to normal stun so combat stays fair & telegraphed
    if (e.type == ENT_MINI_BOSS_WOLF) return;
    e.stunTimer = std::max(e.stunTimer, sec);
    e.state = AI_HURT;
    e.hurtTimer = std::max(e.hurtTimer, sec);
}

void StatusEffectsSystem::applyEntityBurn(Entity& e, float durationSec, int32_t dmgPerTick) {
    if (!e.alive || durationSec <= 0.0f) return;
    e.burnTimer = std::max(e.burnTimer, durationSec);
    e.burnDmgPerTick = std::max(e.burnDmgPerTick, dmgPerTick);
}

void StatusEffectsSystem::applyEntityWeakened(Entity& e, float durationSec) {
    if (!e.alive || durationSec <= 0.0f) return;
    e.weakenedTimer = std::max(e.weakenedTimer, durationSec);
}

int32_t StatusEffectsSystem::updateEntityStatuses(Entity& e, float dt) {
    if (!e.alive) return 0;
    if (e.stunTimer > 0.0f) e.stunTimer = std::max(0.0f, e.stunTimer - dt);
    if (e.slowTimer > 0.0f) e.slowTimer = std::max(0.0f, e.slowTimer - dt);
    if (e.weakenedTimer > 0.0f) e.weakenedTimer = std::max(0.0f, e.weakenedTimer - dt);

    int32_t burnDealt = 0;
    if (e.burnTimer > 0.0f) {
        e.burnTimer = std::max(0.0f, e.burnTimer - dt);
        e.burnTickAcc += dt;
        if (e.burnTickAcc >= 1.0f) {
            e.burnTickAcc -= 1.0f;
            burnDealt = std::max(1, e.burnDmgPerTick);
        }
        if (e.burnTimer <= 0.0f) {
            e.burnTickAcc = 0.0f;
            e.burnDmgPerTick = 0;
        }
    }
    return burnDealt;
}

} // namespace ns3exp
