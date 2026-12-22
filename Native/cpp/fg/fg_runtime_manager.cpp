#include "fg_runtime_manager.hpp"
#include <cmath>

namespace ns3fg {

FgRuntimeManager& FgRuntimeManager::instance() {
    static FgRuntimeManager mgr;
    return mgr;
}

FgRuntimeManager::FgRuntimeManager()
    : cfg_(), story_(cfg_), portal_(cfg_) {}

void FgRuntimeManager::resetForTest() {
    std::lock_guard<std::mutex> lk(mu_);
    cfg_ = FgConfig{};
    story_.setConfig(cfg_);
    portal_.setConfig(cfg_);
    saveRootDir_.clear();
    bootstrapped_ = false;
    useBackup14_ = false;
    nextCommitFault_ = ns3unified::FaultInjectionPoint::NONE;
    state_ = FgLinkState{};
    liveBaseSnap_ = FgBaseGameSnapshot{};
    pendingWarp_ = PendingBaseWorldWarp{};
}

void FgRuntimeManager::setUseBackup14(bool v) {
    std::lock_guard<std::mutex> lk(mu_);
    useBackup14_ = v;
}

void FgRuntimeManager::setNextCommitFaultForTest(ns3unified::FaultInjectionPoint fault) {
    std::lock_guard<std::mutex> lk(mu_);
    nextCommitFault_ = fault;
}

bool FgRuntimeManager::isWriteBlockedLocked() const {
    if (state_.hasTransitJournal) return true;
    if (state_.recoveryStatus == "ERROR_BLOCKED") return true;
    if (!saveRootDir_.empty() && ns3unified::isRecoveryWritesBlockedForDir(saveRootDir_)) return true;
    return false;
}

FgActionResult FgRuntimeManager::commitOrRollbackLocked(FgStorageAdapter& adapter,
                                                        const FgLinkState& prevState,
                                                        const std::string& tag,
                                                        const FgActionResult& actionResult) {
    if (!actionResult.ok) {
        state_ = prevState;
        return actionResult;
    }
    const ns3unified::FaultInjectionPoint fault = nextCommitFault_;
    nextCommitFault_ = ns3unified::FaultInjectionPoint::NONE;
    std::string commitErr;
    const bool committed = adapter.commitState(state_, tag, fault, &commitErr);
    if (!committed) {
        // 4.0BI Fix1 (BUG-40BI-03): Never allow RAM to advance ahead of disk or fake success on commit failure.
        state_ = prevState;
        return {false, "COMMIT_FAILED:" + tag + ":" + (commitErr.empty() ? "IO_ERROR" : commitErr), ""};
    }
    return actionResult;
}

FgActionResult FgRuntimeManager::bootstrap(const std::string& saveRootDir,
                                           const std::string& quests40fJson,
                                           int64_t bootNowMs) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!quests40fJson.empty()) {
        cfg_.loadQuestsJson(quests40fJson);
        story_.setConfig(cfg_);
        portal_.setConfig(cfg_);
    }
    saveRootDir_ = ns3unified::canonicalizeSaveDir(saveRootDir);
    if (saveRootDir_.empty()) {
        return {false, "EMPTY_SAVE_ROOT", ""};
    }

    FgStorageAdapter adapter(saveRootDir_);
    const std::string activeJid = ns3unified::resolveOrCreateActiveJourneyId(saveRootDir_);
    bool createdFresh = false;
    std::string loadErr;
    adapter.loadStateForJourney(activeJid, state_, createdFresh, &loadErr);

    // Sync B3 post-Mumutaro verification if present for this exact journeyId
    if (!activeJid.empty()) {
        auto b3Pm = adapter.queryB3PostMumutaro(activeJid, false);
        if (b3Pm.found && !b3Pm.rejectedDifferentJourney && b3Pm.mumutaroDefeated && b3Pm.baseGameCompleted) {
            state_.mumutaroVictoryVerified = true;
            state_.baseGameCompleted = true;
        }
    }

    FgActionResult recRes{true, "NO_RECOVERY_NEEDED", ""};
    if (state_.hasTransitJournal || state_.recoveryStatus == "ERROR_BLOCKED") {
        recRes = portal_.recoverOnStartup(state_, adapter, bootNowMs, -1);
    } else if (createdFresh && !activeJid.empty() && !ns3unified::isRecoveryWritesBlockedForDir(saveRootDir_)) {
        const ns3unified::FaultInjectionPoint fault = nextCommitFault_;
        nextCommitFault_ = ns3unified::FaultInjectionPoint::NONE;
        std::string commitErr;
        if (!adapter.commitState(state_, "FG_BOOTSTRAP_INIT", fault, &commitErr)) {
            bootstrapped_ = false;
            return {false, "COMMIT_FAILED:FG_BOOTSTRAP_INIT:" + (commitErr.empty() ? "IO_ERROR" : commitErr), ""};
        }
    }

    bootstrapped_ = true;
    return recRes;
}

void FgRuntimeManager::updateLiveBaseSnapshot(const FgBaseGameSnapshot& snap) {
    std::lock_guard<std::mutex> lk(mu_);
    liveBaseSnap_ = snap;
    if (!g_unified_fg_enabled || !bootstrapped_) return;
    if (state_.world == WorldKind::ORIGINAL_NS3) {
        portal_.movePlayer(state_, snap.heroX, snap.heroY, useBackup14_);
        state_.mapId = snap.mapId;
        state_.stats.level = snap.level;
        state_.stats.hp = snap.hp;
        state_.stats.maxHp = snap.maxHp;
        state_.stats.mp = snap.mp;
        state_.stats.maxMp = snap.maxMp;
        state_.stats.exp = snap.exp;
        state_.stats.xu = snap.xu;
        state_.stats.hpPotions = snap.hpPotions;
        state_.stats.mpPotions = snap.mpPotions;
        state_.stats.hpTier0 = snap.hpTier0;
        state_.stats.hpTier1 = snap.hpTier1;
        state_.stats.hpTier2 = snap.hpTier2;
        state_.stats.mpTier0 = snap.mpTier0;
        state_.stats.mpTier1 = snap.mpTier1;
        state_.stats.mpTier2 = snap.mpTier2;
        state_.stats.isDead = (snap.hp <= 0);
    }
}

FgBaseGameSnapshot FgRuntimeManager::getLiveBaseSnapshot() const {
    std::lock_guard<std::mutex> lk(mu_);
    return liveBaseSnap_;
}

bool FgRuntimeManager::consumePendingBaseWorldWarp(PendingBaseWorldWarp& outWarp) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!pendingWarp_.pending) return false;
    outWarp = pendingWarp_;
    pendingWarp_.pending = false;
    return true;
}

FgActionResult FgRuntimeManager::pollBaseWorldTriggers(int64_t /*nowMs*/) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (state_.world != WorldKind::ORIGINAL_NS3) return {false, "NOT_IN_BASE_WORLD", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};

    FgStorageAdapter adapter(saveRootDir_);

    // 1. Check LINK_001 omen on Map 0 or Map 3
    if ((liveBaseSnap_.mapId == 0 || liveBaseSnap_.mapId == 3) && !state_.getFlag("link_001_omen_seen")) {
        const FgLinkState backup = state_;
        auto r = story_.checkLink001OmenTrigger(state_, liveBaseSnap_, false);
        if (r.ok) {
            return commitOrRollbackLocked(adapter, backup, "LINK_001_OMEN", r);
        }
        state_ = backup;
    }

    // 2. Check LINK_004 post-Mumutaro seal collapse on Map 14
    if (liveBaseSnap_.mapId == 14 && state_.completedLinkQuests.count("LINK_004") == 0) {
        const FgLinkState backup = state_;
        auto r = story_.triggerLink004PostMumutaro(state_, liveBaseSnap_, &adapter, false);
        if (r.ok) {
            return commitOrRollbackLocked(adapter, backup, "LINK_004_SEAL_COLLAPSE", r);
        }
        state_ = backup;
    }

    return {false, "NO_AUTO_TRIGGER", ""};
}

FgActionResult FgRuntimeManager::interactBaseWorld(int64_t nowMs, bool isNewPress, bool useBackup14, bool skipCutscene) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};
    FgStorageAdapter adapter(saveRootDir_);

    // Map 11: Toyotomi (G[76][14]==0) or Torii Echo Pillar (G[76][14]!=0)
    if (liveBaseSnap_.mapId == 11) {
        const bool toyotomiHidden = (liveBaseSnap_.g76_14 != 0);
        const int32_t ax = toyotomiHidden ? cfg_.map11ToriiEchoX : cfg_.map11ToyotomiX;
        const int32_t ay = toyotomiHidden ? cfg_.map11ToriiEchoY : cfg_.map11ToyotomiY;
        if (std::abs(liveBaseSnap_.heroX - ax) <= 44 && std::abs(liveBaseSnap_.heroY - ay) <= 32) {
            const std::string anchor = toyotomiHidden ? "torii_echo_map11" : "npc_toyotomi_map11";
            const FgLinkState backup = state_;
            auto r = story_.interactMap11Anchor(state_, liveBaseSnap_, anchor, skipCutscene);
            return commitOrRollbackLocked(adapter, backup, "MAP11_LINK_INTERACT", r);
        }
        return {false, "OUT_OF_MAP11_ANCHOR_RANGE", ""};
    }

    // Map 14: Either opening ritual (LINK_005) when CRACKED, or portal transit (4.0G) when OPEN_PERMANENT
    if (liveBaseSnap_.mapId == 14) {
        if (state_.portalSealState == PortalSealState::CRACKED && !state_.getFlag("ouniPortalOpened")) {
            const FgLinkState backup = state_;
            auto r = story_.performMap14OpeningRitual(state_, liveBaseSnap_, useBackup14, skipCutscene);
            return commitOrRollbackLocked(adapter, backup, "LINK_005_RITUAL", r);
        }
        return portal_.interactPortal(state_, adapter, nowMs, liveBaseSnap_.bossMumutaroAlive,
                                      true, isNewPress, useBackup14, "");
    }

    return {false, "NO_INTERACTABLE_FG_OBJECT", ""};
}

FgActionResult FgRuntimeManager::interactOldSaveCatchup(bool skipCutscene) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};
    FgStorageAdapter adapter(saveRootDir_);
    const std::string anchor = (liveBaseSnap_.g76_14 != 0) ? "torii_echo_map11" : "npc_toyotomi_map11";
    const FgLinkState backup = state_;
    auto r = story_.interactMap11OldSaveCatchup(state_, liveBaseSnap_, anchor, skipCutscene);
    return commitOrRollbackLocked(adapter, backup, "MAP11_OLD_SAVE_CATCHUP", r);
}

FgActionResult FgRuntimeManager::interactPortalFromExpansion(int64_t nowMs,
                                                             int32_t expMapId,
                                                             int32_t heroX,
                                                             int32_t heroY,
                                                             const HeroStatsSnapshot& expStats,
                                                             bool isNewPress,
                                                             bool useBackup14) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};
    FgStorageAdapter adapter(saveRootDir_);

    state_.world = WorldKind::EXPANSION_HD;
    state_.mapId = expMapId;
    portal_.movePlayer(state_, heroX, heroY, useBackup14);
    state_.stats = expStats;
    if (expStats.hp <= 0) state_.stats.isDead = true;

    auto r = portal_.interactPortal(state_, adapter, nowMs, false, true, isNewPress, useBackup14, "");
    if (r.ok) {
        // Queue base-world warp so game.cpp places Hiroya at Map 14 (312,408) or legacy Map 0 (1320,672)
        pendingWarp_.pending = true;
        pendingWarp_.mapId = state_.mapId;
        pendingWarp_.heroX = state_.x;
        pendingWarp_.heroY = state_.y;
        pendingWarp_.stats = state_.stats;
    }
    return r;
}

void FgRuntimeManager::releaseInteractButton() {
    std::lock_guard<std::mutex> lk(mu_);
    portal_.releaseInteractButton(state_);
}

FgActionResult FgRuntimeManager::completeOrSkipCutscene(FgCutsceneId csId, bool skipped) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};
    FgStorageAdapter adapter(saveRootDir_);
    const FgLinkState backup = state_;
    auto r = story_.completeOrSkipCutscene(state_, csId, skipped);
    return commitOrRollbackLocked(adapter, backup, "CUTSCENE_END", r);
}

FgActionResult FgRuntimeManager::notifyMap101Milestone(int32_t milestoneKind, int32_t heroX, int32_t heroY, bool skipped) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    if (isWriteBlockedLocked()) return {false, "RECOVERY_BLOCKED", ""};
    FgStorageAdapter adapter(saveRootDir_);
    const FgLinkState backup = state_;
    state_.world = WorldKind::EXPANSION_HD;
    state_.mapId = 101;
    state_.x = heroX;
    state_.y = heroY;

    FgActionResult r{false, "UNKNOWN_MILESTONE", ""};
    if (milestoneKind == 1) {
        r = story_.onMap101PrologueCs00(state_, skipped);
    } else if (milestoneKind == 2) {
        r = story_.onMap101CrossToriiCs01(state_, heroX, heroY, skipped);
    } else if (milestoneKind == 3) {
        r = story_.onMap101TalkLaoMocSu(state_, heroX, heroY);
    }
    return commitOrRollbackLocked(adapter, backup, "MAP101_MILESTONE", r);
}

FgActionResult FgRuntimeManager::notifyHeroDeathNearPortal() {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    FgStorageAdapter adapter(saveRootDir_);
    return portal_.handleDeathNearPortal(state_, adapter);
}

FgActionResult FgRuntimeManager::notifyWorldRespawn(bool useBackup14) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!g_unified_fg_enabled || !bootstrapped_) return {false, "FG_DISABLED", ""};
    FgStorageAdapter adapter(saveRootDir_);
    return portal_.applyWorldRespawn(state_, adapter, useBackup14);
}

FgHudRenderSnapshot FgRuntimeManager::buildHudSnapshot() const {
    std::lock_guard<std::mutex> lk(mu_);
    FgHudRenderSnapshot h;
    h.fgEnabled = g_unified_fg_enabled ? 1 : 0;
    h.sealState = static_cast<int32_t>(state_.portalSealState);
    h.worldKind = static_cast<int32_t>(state_.world);
    h.mapId = (state_.world == WorldKind::ORIGINAL_NS3) ? liveBaseSnap_.mapId : state_.mapId;
    h.heroX = (state_.world == WorldKind::ORIGINAL_NS3) ? liveBaseSnap_.heroX : state_.x;
    h.heroY = (state_.world == WorldKind::ORIGINAL_NS3) ? liveBaseSnap_.heroY : state_.y;
    h.g62 = liveBaseSnap_.g62;
    h.g76_14 = liveBaseSnap_.g76_14;
    h.showToriiEchoMap11 = (h.worldKind == 0 && h.mapId == 11 && h.g76_14 != 0) ? 1 : 0;
    h.showOunioPortalMap14 = (h.worldKind == 0 && h.mapId == 14) ? 1 : 0;
    h.activeCutsceneId = static_cast<int32_t>(state_.activeCutscene);
    h.hasBoundTalisman = (FgStoryEngine::countValidBoundTalisman(state_) > 0) ? 1 : 0;
    h.completedLinkCount = static_cast<int32_t>(state_.completedLinkQuests.size());
    h.recoveryBlocked = (state_.recoveryStatus == "ERROR_BLOCKED") ? 1 : 0;
    h.useBackup14 = useBackup14_ ? 1 : 0;

    // Determine interact hint without mutating state
    if (h.worldKind == 0 && h.mapId == 11) {
        const int32_t ax = (h.g76_14 != 0) ? cfg_.map11ToriiEchoX : cfg_.map11ToyotomiX;
        const int32_t ay = (h.g76_14 != 0) ? cfg_.map11ToriiEchoY : cfg_.map11ToyotomiY;
        if (std::abs(h.heroX - ax) <= 44 && std::abs(h.heroY - ay) <= 32) {
            h.canInteractAnchor = (h.g76_14 != 0) ? 2 : 1;
        }
    } else if (h.worldKind == 0 && h.mapId == 14) {
        if (portal_.isWithinPortalHitbox(state_, useBackup14_)) {
            if (state_.portalSealState == PortalSealState::CRACKED && h.hasBoundTalisman) {
                h.canInteractAnchor = 3; // Ritual
            } else if (state_.portalSealState == PortalSealState::OPEN_PERMANENT && !liveBaseSnap_.bossMumutaroAlive) {
                h.canInteractAnchor = 4; // Transit 14 -> 101
            }
        }
    } else if (h.worldKind == 1 && h.mapId == 101) {
        if (portal_.isWithinPortalHitbox(state_, useBackup14_)) {
            h.canInteractAnchor = 5; // Transit 101 -> 14 (or 0 legacy)
        }
    }
    return h;
}

FgLinkState FgRuntimeManager::copyState() const {
    std::lock_guard<std::mutex> lk(mu_);
    return state_;
}

void updateLiveBaseSnapshotHook(int32_t mapId, int32_t heroX, int32_t heroY,
                                int32_t g62, int32_t g76_14,
                                int32_t level, int32_t hp, int32_t maxHp,
                                int32_t mp, int32_t maxMp, int32_t exp, int32_t xu,
                                int32_t hpPot, int32_t mpPot, bool bossMumutaroAlive,
                                int32_t hpT0, int32_t hpT1, int32_t hpT2,
                                int32_t mpT0, int32_t mpT1, int32_t mpT2) {
    if (!g_unified_fg_enabled) return;
    FgBaseGameSnapshot s;
    s.mapId = mapId;
    s.heroX = heroX;
    s.heroY = heroY;
    s.g62 = g62;
    s.g76_14 = g76_14;
    s.level = level;
    s.hp = hp;
    s.maxHp = maxHp;
    s.mp = mp;
    s.maxMp = maxMp;
    s.exp = exp;
    s.xu = xu;
    s.hpPotions = hpPot;
    s.mpPotions = mpPot;
    s.hpTier0 = hpT0; s.hpTier1 = hpT1; s.hpTier2 = hpT2;
    s.mpTier0 = mpT0; s.mpTier1 = mpT1; s.mpTier2 = mpT2;
    s.bossMumutaroAlive = bossMumutaroAlive;
    FgRuntimeManager::instance().updateLiveBaseSnapshot(s);
}

bool consumePendingBaseWorldWarpHook(PendingBaseWorldWarp& outWarp) {
    if (!g_unified_fg_enabled) return false;
    return FgRuntimeManager::instance().consumePendingBaseWorldWarp(outWarp);
}

} // namespace ns3fg
