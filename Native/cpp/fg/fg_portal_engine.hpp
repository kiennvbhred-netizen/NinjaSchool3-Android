#pragma once

#include "fg_storage_adapter.hpp"
#include "fg_types.hpp"
#include <cstdint>
#include <string>

namespace ns3fg {

class FgPortalEngine {
public:
    explicit FgPortalEngine(const FgConfig& cfg);

    void setConfig(const FgConfig& cfg) { cfg_ = cfg; }
    const FgConfig& config() const { return cfg_; }

    // Geometry checks
    bool isWithinPortalHitbox(const FgLinkState& state, bool useBackup14 = false) const;
    int32_t distanceToPortalCenterX(const FgLinkState& state, bool useBackup14 = false) const;

    // Input & movement helpers
    void releaseInteractButton(FgLinkState& state) const;
    void movePlayer(FgLinkState& state, int32_t newX, int32_t newY, bool useBackup14 = false) const;

    // Atomic two-way portal transit (Map 14 <-> Map 101, or Map 101 -> Map 0 legacy fallback)
    // Implements 100% of Fix1 + 08_CODEX.md:
    // - Pure zero-mutation PRECHECK
    // - HP <= 0 or isDead both block
    // - Checks EVERY commit result including POST_COMMIT_CLEAR_TRANSIT
    // - Double failure (write + rollback both fail) -> PENDING_ROLLBACK_INFLIGHT / PENDING_ROLLBACK_TARGET
    FgActionResult interactPortal(FgLinkState& state,
                                  FgStorageAdapter& adapter,
                                  int64_t nowMs,
                                  bool bossMumutaroAlive,
                                  bool explicitInteract = true,
                                  bool isNewPress = true,
                                  bool useBackup14 = false,
                                  const std::string& crashAtStep = "");

    // Startup crash recovery (runs once when hasTransitJournal == true)
    // - Journey mismatch -> keeps journal evidence, commits RECOVERY_ERROR_LOCK (ERROR_BLOCKED)
    // - Pre-target crash -> rollback to source safe point
    // - Post-target crash -> forward complete with targetFlagsOnArrive + bootNowMs + bootEpoch
    // - Checks RECOVERY_COMPLETE commit result (returns RECOVERY_COMMIT_FAILED if disk still holds journal)
    FgActionResult recoverOnStartup(FgLinkState& state,
                                    FgStorageAdapter& adapter,
                                    int64_t bootNowMs,
                                    int32_t newBootEpoch = -1);

    // Death near portal: resolves in-flight journal safely (blocks mismatch),
    // persists hp = 0, isDead = true, preserves mp without refilling.
    FgActionResult handleDeathNearPortal(FgLinkState& state, FgStorageAdapter& adapter);

    // World-specific respawn event (restores HP > 0, preserves MP = 0, clears isDead)
    FgActionResult applyWorldRespawn(FgLinkState& state, FgStorageAdapter& adapter, bool useBackup14 = false);

private:
    void getSafeLanding14(bool useBackup14, int32_t& outX, int32_t& outY) const;
    void getSafeLanding101(int32_t& outX, int32_t& outY) const;

    FgConfig cfg_;
};

} // namespace ns3fg
