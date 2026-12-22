#pragma once
#include "unified_combat_types.hpp"
#include <cstdint>
#include <vector>

namespace ns3 {
namespace combat {

class SharedCombatController {
public:
    SharedCombatController();

    void resetForWorld(WorldDomain world, float arenaWidth, float groundY);
    void setWallColliders(const std::vector<AABB>& walls);

    // Fixed-step accumulator: deterministic across 30Hz / 60Hz / 120Hz deltaTimes
    int32_t stepFrame(float dtSeconds, const CombatInputFrame& input);

    // Direct 1/60s simulation tick
    void tickFixed(const CombatInputFrame& input);

    // Incoming enemy hit evaluation (supports perfect dodge & invuln frames)
    bool receiveIncomingHit(int32_t rawDamage, ElementType element);

    // Outgoing hit evaluation (supports sword element, crit, status, Blood Moon lifesteal, Mumutaro immunity/QTE)
    HitResult evaluateOutgoingHit(
        int32_t baseDamage,
        ElementType element,
        uint32_t deterministicRollSeed,
        const MumutaroBossContext& mumutaroCtx);

    // Cross-world transfer: preserves core stats/cooldowns and PURGES transient projectiles/VFX
    CombatSnapshot exportSnapshot() const;
    void importSnapshot(const CombatSnapshot& snap, WorldDomain targetWorld, float arenaWidth, float groundY);

    void spawnProjectile(const ActiveProjectile& proj);
    void spawnVfx(const std::string& id, float x, float y, float ttlSec);

    const CombatActorState& player() const { return player_; }
    CombatActorState& mutablePlayer() { return player_; }
    WorldDomain world() const { return world_; }
    const std::vector<ActiveProjectile>& projectiles() const { return projectiles_; }
    const std::vector<ActiveVfx>& vfx() const { return vfx_; }
    uint64_t totalFixedTicks() const { return totalFixedTicks_; }

private:
    void moveWithSubsteps(float dx, float dy, int substeps);

    WorldDomain world_ = WorldDomain::ORIGINAL_WORLD;
    float arenaWidth_ = 1280.0f;
    float groundY_ = 584.0f;
    float accumulator_ = 0.0f;
    uint64_t totalFixedTicks_ = 0;

    CombatActorState player_;
    std::vector<AABB> walls_;
    std::vector<ActiveProjectile> projectiles_;
    std::vector<ActiveVfx> vfx_;
};

} // namespace combat
} // namespace ns3
