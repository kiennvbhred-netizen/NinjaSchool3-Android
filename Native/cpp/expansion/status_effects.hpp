#pragma once

#include "expansion_types.hpp"

namespace ns3exp {

struct HeroStatusState {
    float slowTimer = 0.0f;
    float stunTimer = 0.0f;
    float stunImmunityTimer = 0.0f;
    float awakeningTimer = 0.0f;
    float perfectDodgeBuffTimer = 0.0f;
    float respawnInvulnTimer = 0.0f;
    float dashIFrameTimer = 0.0f;
    float hurtInvulnTimer = 0.0f;

    bool isInvulnerable() const {
        return respawnInvulnTimer > 0.0f || dashIFrameTimer > 0.0f || hurtInvulnTimer > 0.0f;
    }
    bool isAwakened() const { return awakeningTimer > 0.0f; }
    bool hasPerfectDodgeBuff() const { return perfectDodgeBuffTimer > 0.0f; }
    bool isStunned() const { return stunTimer > 0.0f; }
    bool isSlowed() const { return slowTimer > 0.0f; }

    void resetAll();
};

class StatusEffectsSystem {
public:
    static void updateHeroStatuses(HeroStatusState& st, float dt);
    static void applyHeroSlow(HeroStatusState& st, float sec);
    static bool applyHeroStun(HeroStatusState& st, float sec);
    static void activateAwakening(HeroStatusState& st, const CombatBalance& bal);
    static void activatePerfectDodgeBuff(HeroStatusState& st, float sec = 4.0f);

    static void applyEntityStun(Entity& e, float sec);
    static void applyEntityBurn(Entity& e, float durationSec, int32_t dmgPerTick);
    static void applyEntityWeakened(Entity& e, float durationSec);

    // Returns burn damage dealt this tick (0 if no tick fired)
    static int32_t updateEntityStatuses(Entity& e, float dt);
};

} // namespace ns3exp
