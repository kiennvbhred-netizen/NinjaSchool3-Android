#include "fg_portal_engine.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>
#include <cmath>

namespace ns3fg {

FgPortalEngine::FgPortalEngine(const FgConfig& cfg) : cfg_(cfg) {}

void FgPortalEngine::getSafeLanding14(bool useBackup14, int32_t& outX, int32_t& outY) const {
    if (useBackup14) {
        outX = cfg_.map14BackupSafeX;
        outY = cfg_.map14BackupSafeY;
    } else {
        outX = cfg_.map14PrimarySafeX;
        outY = cfg_.map14PrimarySafeY;
    }
}

void FgPortalEngine::getSafeLanding101(int32_t& outX, int32_t& outY) const {
    outX = cfg_.map101SafeX;
    outY = cfg_.map101SafeY;
}

bool FgPortalEngine::isWithinPortalHitbox(const FgLinkState& state, bool useBackup14) const {
    if (state.world == WorldKind::ORIGINAL_NS3 && state.mapId == 14) {
        const int32_t cx = useBackup14 ? cfg_.map14BackupX : cfg_.map14PrimaryX;
        const int32_t cy = useBackup14 ? cfg_.map14BackupY : cfg_.map14PrimaryY;
        const int32_t halfW = cfg_.map14WidthPx / 2;
        return (state.x >= cx - halfW && state.x <= cx + halfW) &&
               (state.y >= cy - cfg_.map14FeetYTolUp && state.y <= cy + cfg_.map14FeetYTolDown);
    }
    if (state.world == WorldKind::EXPANSION_HD && state.mapId == 101) {
        const int32_t cx = cfg_.map101PortalX;
        const int32_t cy = cfg_.map101PortalY;
        const int32_t halfW = cfg_.map101WidthPx / 2;
        return (state.x >= cx - halfW && state.x <= cx + halfW) &&
               (state.y >= cy - cfg_.map101FeetYTolUp && state.y <= cy + cfg_.map101FeetYTolDown);
    }
    return false;
}

int32_t FgPortalEngine::distanceToPortalCenterX(const FgLinkState& state, bool useBackup14) const {
    if (state.world == WorldKind::ORIGINAL_NS3 && state.mapId == 14) {
        const int32_t cx = useBackup14 ? cfg_.map14BackupX : cfg_.map14PrimaryX;
        return std::abs(state.x - cx);
    }
    if (state.world == WorldKind::EXPANSION_HD && state.mapId == 101) {
        return std::abs(state.x - cfg_.map101PortalX);
    }
    return 999999;
}

void FgPortalEngine::releaseInteractButton(FgLinkState& state) const {
    state.interactButtonHeld = false;
}

void FgPortalEngine::movePlayer(FgLinkState& state, int32_t newX, int32_t newY, bool useBackup14) const {
    state.x = newX;
    state.y = newY;
    if (state.mustLeavePortalZone && distanceToPortalCenterX(state, useBackup14) >= cfg_.exitZoneDistancePx) {
        state.mustLeavePortalZone = false;
    }
}

FgActionResult FgPortalEngine::interactPortal(FgLinkState& state,
                                              FgStorageAdapter& adapter,
                                              int64_t nowMs,
                                              bool bossMumutaroAlive,
                                              bool explicitInteract,
                                              bool isNewPress,
                                              bool useBackup14,
                                              const std::string& crashAtStep) {
    // === PHASE 0: PURE ZERO-MUTATION PRECHECK (BUG-40FG-01 & 08_CODEX.md) ===
    if (!explicitInteract) {
        return {false, "IGNORED_TOUCH_ONLY_REQUIRE_INTERACT", ""};
    }
    if (state.hasTransitJournal || state.transitState != PortalTransitState::IDLE) {
        return {false, "BLOCKED_ACTIVE_TRANSIT_LOCK", ""};
    }
    if (!isNewPress || state.interactButtonHeld) {
        return {false, "IGNORED_BUTTON_HELD_REQUIRE_NEW_PRESS", ""};
    }
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", ""};
    }
    if (state.recoveryStatus == "ERROR_BLOCKED") {
        return {false, "BLOCKED_RECOVERY_ERROR", ""};
    }
    // 08_CODEX.md: BOTH hp <= 0 AND isDead must block portal interaction!
    if (state.stats.isDead || state.stats.hp <= 0) {
        return {false, "BLOCKED_HERO_DEAD", ""};
    }

    WorldKind fromWorld = state.world;
    WorldKind toWorld = WorldKind::EXPANSION_HD;
    int32_t fromMap = state.mapId;
    int32_t toMap = 101;
    int32_t fromSafeX = 0, fromSafeY = 0;
    int32_t toSafeX = 0, toSafeY = 0;
    std::map<std::string, bool> targetFlags;

    if (state.world == WorldKind::ORIGINAL_NS3 && state.mapId == 14) {
        if (bossMumutaroAlive) {
            return {false, "BLOCKED_BOSS_ALIVE", ""};
        }
        if (state.portalSealState != PortalSealState::OPEN_PERMANENT || !state.getFlag("ouniPortalOpened")) {
            return {false, std::string("BLOCKED_SEAL_STATE:") + portalSealStateToString(state.portalSealState), ""};
        }
        fromWorld = WorldKind::ORIGINAL_NS3;
        fromMap = 14;
        getSafeLanding14(useBackup14, fromSafeX, fromSafeY);
        toWorld = WorldKind::EXPANSION_HD;
        toMap = 101;
        getSafeLanding101(toSafeX, toSafeY);
        targetFlags["link_006_entered_101"] = true;
    } else if (state.world == WorldKind::EXPANSION_HD && state.mapId == 101) {
        fromWorld = WorldKind::EXPANSION_HD;
        fromMap = 101;
        getSafeLanding101(fromSafeX, fromSafeY);
        toWorld = WorldKind::ORIGINAL_NS3;
        if (state.getFlag("ouniPortalOpened") && state.portalSealState == PortalSealState::OPEN_PERMANENT) {
            toMap = 14;
            getSafeLanding14(useBackup14, toSafeX, toSafeY);
        } else if (state.hasLegacyHdAccess) {
            toMap = cfg_.legacyFallbackMapId;
            toSafeX = cfg_.legacyFallbackX;
            toSafeY = cfg_.legacyFallbackY;
        } else {
            return {false, "BLOCKED_NO_PORTAL_OR_LEGACY_ACCESS", ""};
        }
    } else {
        return {false, "NOT_AT_PORTAL_ENDPOINT", ""};
    }

    // Strict XY feet hitbox check (BUG-40FG-02)
    if (!isWithinPortalHitbox(state, useBackup14)) {
        return {false, "OUT_OF_PORTAL_HITBOX", ""};
    }
    if (state.mustLeavePortalZone) {
        return {false, "BLOCKED_MUST_LEAVE_PORTAL_ZONE", ""};
    }
    const int64_t elapsedInteract = nowMs - state.lastPortalInteractMs;
    if (elapsedInteract >= 0 && elapsedInteract < cfg_.debounceInteractMs) {
        return {false, "DEBOUNCED_SPAM_INTERACT", ""};
    }
    const int64_t elapsedTransit = nowMs - state.lastPortalTransitMs;
    if (elapsedTransit >= 0 && elapsedTransit < cfg_.reentryCooldownMs) {
        return {false, "COOLDOWN_ANTI_BOUNCE", ""};
    }

    // === SNAPSHOT BEFORE ANY MUTATION ===
    const FgLinkState preSnapshot = state;
    const std::string transitId = "tr_" + state.journeyId + "_" + std::to_string(state.bootEpoch) + "_" + std::to_string(nowMs);

    // === PHASE A: SAVE_COMMIT_SOURCE ===
    state.lastPortalInteractMs = nowMs;
    state.interactButtonHeld = true;
    state.transitState = PortalTransitState::SAVE_COMMIT_SOURCE;
    state.hasTransitJournal = true;
    state.transitJournal = PortalTransitJournal{};
    state.transitJournal.transitId = transitId;
    state.transitJournal.journeyId = state.journeyId;
    state.transitJournal.step = "SAVE_COMMIT_SOURCE";
    state.transitJournal.fromWorld = fromWorld;
    state.transitJournal.fromMapId = fromMap;
    state.transitJournal.fromSafeX = fromSafeX;
    state.transitJournal.fromSafeY = fromSafeY;
    state.transitJournal.toWorld = toWorld;
    state.transitJournal.toMapId = toMap;
    state.transitJournal.toSafeX = toSafeX;
    state.transitJournal.toSafeY = toSafeY;
    state.transitJournal.targetCommitted = false;
    state.transitJournal.pendingClear = false;
    state.transitJournal.pendingRollback = false;
    state.transitJournal.originNowMs = nowMs;
    state.transitJournal.originBootEpoch = state.bootEpoch;
    state.transitJournal.targetFlagsOnArrive = targetFlags;
    state.transitJournal.statsSnapshot = state.stats;

    std::string commitErr;
    if (!adapter.commitState(state, "SAVE_COMMIT_SOURCE", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
        state = preSnapshot; // Zero mutation on source commit fail!
        return {false, "BLOCKED_SOURCE_COMMIT_FAILED", commitErr};
    }
    if (crashAtStep == "SAVE_COMMIT_SOURCE") {
        return {false, "SIMULATED_CRASH_AT_SAVE_COMMIT_SOURCE", ""};
    }

    // === PHASE B: TRANSIT_IN_FLIGHT ===
    const FgLinkState lastPersistedAfterSource = state;
    state.transitState = PortalTransitState::TRANSIT_IN_FLIGHT;
    state.transitJournal.step = "TRANSIT_IN_FLIGHT";
    if (!adapter.commitState(state, "TRANSIT_IN_FLIGHT", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
        state = preSnapshot;
        if (!adapter.commitState(state, "ROLLBACK_INFLIGHT_CLEANUP", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
            // 08_CODEX.md double-failure: BOTH transit write AND rollback failed!
            // Sync RAM from persisted journal and lock new transits until recovery succeeds.
            state = lastPersistedAfterSource;
            state.transitJournal.pendingRollback = true;
            return {false, "PENDING_ROLLBACK_INFLIGHT", commitErr};
        }
        return {false, "BLOCKED_INFLIGHT_COMMIT_FAILED", commitErr};
    }
    if (crashAtStep == "TRANSIT_IN_FLIGHT") {
        return {false, "SIMULATED_CRASH_AT_TRANSIT_IN_FLIGHT", ""};
    }

    // === PHASE C: TARGET_LOAD_SPAWN ===
    const FgLinkState lastPersistedAfterInflight = state;
    state.transitState = PortalTransitState::TARGET_LOAD_SPAWN;
    state.world = toWorld;
    state.mapId = toMap;
    state.x = toSafeX;
    state.y = toSafeY;
    state.facing = "RIGHT";
    for (const auto& kv : targetFlags) {
        state.flags[kv.first] = kv.second;
    }
    state.lastPortalTransitMs = nowMs;
    state.mustLeavePortalZone = false; // Safe landing is already >= 48px outside hitbox
    state.transitJournal.step = "TARGET_LOAD_SPAWN";
    state.transitJournal.targetCommitted = true;

    if (!adapter.commitState(state, "TARGET_LOAD_SPAWN", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
        state = preSnapshot;
        if (!adapter.commitState(state, "ROLLBACK_TARGET_CLEANUP", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
            // 08_CODEX.md double-failure: BOTH target write AND rollback failed!
            state = lastPersistedAfterInflight;
            state.transitJournal.pendingRollback = true;
            return {false, "PENDING_ROLLBACK_TARGET", commitErr};
        }
        return {false, "ROLLBACK_TARGET_COMMIT_FAILED", commitErr};
    }
    if (crashAtStep == "TARGET_LOAD_SPAWN") {
        return {false, "SIMULATED_CRASH_AT_TARGET_LOAD_SPAWN", ""};
    }

    // === PHASE D: POST_COMMIT_CLEAR_TRANSIT (BUG-40FG-05 & BUG-PORTAL14-03) ===
    const FgLinkState postTargetSnapshot = state;
    state.transitState = PortalTransitState::IDLE;
    state.hasTransitJournal = false;
    state.transitJournal = PortalTransitJournal{};
    // BUG-PORTAL14-03: Never persist interactButtonHeld=true into the target scene;
    // mustLeavePortalZone + portalCooldownMs + isNewPress still prevent hold/spam/auto-bounce.
    state.interactButtonHeld = false;

    if (!adapter.commitState(state, "POST_COMMIT_CLEAR_TRANSIT", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
        state = postTargetSnapshot;
        state.transitJournal.pendingClear = true;
        return {false, "PENDING_CLEAR_COMMIT_FAILED", commitErr};
    }

#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_clear_transient_c();
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PORTAL_14_101, fromMap, toMap, nowMs, 0);
#endif
    return {true, "TRANSIT_OK:" + std::to_string(fromMap) + "_TO_" + std::to_string(toMap), ""};
}

FgActionResult FgPortalEngine::recoverOnStartup(FgLinkState& state,
                                                FgStorageAdapter& adapter,
                                                int64_t bootNowMs,
                                                int32_t newBootEpoch) {
    if (newBootEpoch >= 0) {
        state.bootEpoch = newBootEpoch;
    } else {
        state.bootEpoch += 1;
    }
    state.interactButtonHeld = false;

    if (!state.hasTransitJournal) {
        if (state.recoveryStatus == "ERROR_BLOCKED") {
            return {false, "RECOVERY_STILL_ERROR_BLOCKED", ""};
        }
        return {true, "NO_RECOVERY_NEEDED", ""};
    }

    const PortalTransitJournal journal = state.transitJournal;

    // BUG-40FG-03: Journey mismatch -> KEEP journal evidence, persist ERROR_BLOCKED to current profile only!
    if (journal.journeyId != state.journeyId) {
        state.recoveryStatus = "ERROR_BLOCKED";
        state.transitState = PortalTransitState::RECOVERY_ERROR_LOCK;
        std::string lockErr;
        if (!adapter.commitState(state, "RECOVERY_ERROR_LOCK", ns3unified::FaultInjectionPoint::NONE, &lockErr)) {
            return {false, "RECOVERY_LOCK_COMMIT_FAILED", lockErr};
        }
        return {false, "RECOVERY_JOURNEY_MISMATCH_LOCKED", ""};
    }

    const FgLinkState beforeRecovery = state;
    std::string msg;
    if (!journal.targetCommitted) {
        // Pre-target crash -> rollback cleanly to source safe point
        state.transitState = PortalTransitState::RECOVERY_ROLLBACK;
        state.world = journal.fromWorld;
        state.mapId = journal.fromMapId;
        state.x = journal.fromSafeX;
        state.y = journal.fromSafeY;
        state.facing = "RIGHT";
        state.stats = journal.statsSnapshot;
        if (state.stats.hp <= 0) state.stats.isDead = true;
        msg = "RECOVERED_ROLLBACK_TO_" + std::to_string(journal.fromMapId);
    } else {
        // Post-target crash -> forward complete with full parity (flags + bootNowMs + stats)
        state.world = journal.toWorld;
        state.mapId = journal.toMapId;
        state.x = journal.toSafeX;
        state.y = journal.toSafeY;
        state.facing = "RIGHT";
        state.stats = journal.statsSnapshot;
        if (state.stats.hp <= 0) state.stats.isDead = true;
        for (const auto& kv : journal.targetFlagsOnArrive) {
            state.flags[kv.first] = kv.second;
        }
        msg = "RECOVERED_FORWARD_TO_" + std::to_string(journal.toMapId);
    }

    state.lastPortalTransitMs = bootNowMs;
    state.lastPortalInteractMs = bootNowMs;
    state.mustLeavePortalZone = false;
    state.hasTransitJournal = false;
    state.transitJournal = PortalTransitJournal{};
    state.transitState = PortalTransitState::IDLE;
    state.recoveryStatus = "RECOVERED_ONCE";
    state.recoveryAppliedCount += 1;

    // BUG-40FG-05 + Codex probe: MUST check commit return on RECOVERY_COMPLETE!
    std::string commitErr;
    if (!adapter.commitState(state, "RECOVERY_COMPLETE", ns3unified::FaultInjectionPoint::NONE, &commitErr)) {
        state = beforeRecovery;
        return {false, "RECOVERY_COMMIT_FAILED", commitErr};
    }
    return {true, msg, ""};
}

FgActionResult FgPortalEngine::handleDeathNearPortal(FgLinkState& state, FgStorageAdapter& adapter) {
    // 1. Resolve in-flight journal safely (NEVER blindly wipe!)
    if (state.hasTransitJournal) {
        if (state.transitJournal.journeyId != state.journeyId) {
            state.recoveryStatus = "ERROR_BLOCKED";
            state.transitState = PortalTransitState::RECOVERY_ERROR_LOCK;
            std::string err;
            if (!adapter.commitState(state, "RECOVERY_ERROR_LOCK", ns3unified::FaultInjectionPoint::NONE, &err)) {
                return {false, "DEATH_MISMATCH_LOCK_COMMIT_FAILED", err};
            }
            return {false, "DEATH_BLOCKED_JOURNEY_MISMATCH", ""};
        }
        const auto j = state.transitJournal;
        if (!j.targetCommitted) {
            state.world = j.fromWorld;
            state.mapId = j.fromMapId;
            state.x = j.fromSafeX;
            state.y = j.fromSafeY;
        } else {
            state.world = j.toWorld;
            state.mapId = j.toMapId;
            state.x = j.toSafeX;
            state.y = j.toSafeY;
            for (const auto& kv : j.targetFlagsOnArrive) {
                state.flags[kv.first] = kv.second;
            }
        }
        state.hasTransitJournal = false;
        state.transitJournal = PortalTransitJournal{};
    }

    // 2. Persist dead state with HP = 0 and PRESERVE MP (never auto-refill MP!)
    state.transitState = PortalTransitState::IDLE;
    state.stats.hp = 0;
    state.stats.isDead = true;
    state.interactButtonHeld = false;

    std::string err;
    if (!adapter.commitState(state, "DEATH_NEAR_PORTAL", ns3unified::FaultInjectionPoint::NONE, &err)) {
        return {false, "DEATH_STATE_COMMIT_FAILED", err};
    }
    return {true, "DEAD_STATE_PERSISTED", ""};
}

FgActionResult FgPortalEngine::applyWorldRespawn(FgLinkState& state, FgStorageAdapter& adapter, bool useBackup14) {
    if (!state.stats.isDead && state.stats.hp > 0) {
        return {false, "HERO_NOT_DEAD", ""};
    }
    if (state.recoveryStatus == "ERROR_BLOCKED") {
        return {false, "BLOCKED_RECOVERY_ERROR", ""};
    }
    // Restore HP > 0 per world rule while preserving MP (including MP = 0)!
    state.stats.isDead = false;
    state.stats.hp = std::max(1, state.stats.maxHp);
    if (state.world == WorldKind::ORIGINAL_NS3) {
        if (state.mapId == 14) {
            getSafeLanding14(useBackup14, state.x, state.y);
        }
    } else {
        if (state.mapId == 101) {
            getSafeLanding101(state.x, state.y);
        }
    }
    state.mustLeavePortalZone = false;
    state.interactButtonHeld = false;

    std::string err;
    if (!adapter.commitState(state, "WORLD_RESPAWN", ns3unified::FaultInjectionPoint::NONE, &err)) {
        return {false, "RESPAWN_COMMIT_FAILED", err};
    }
    return {true, std::string("RESPAWNED_IN_") + worldKindToString(state.world), ""};
}

} // namespace ns3fg
