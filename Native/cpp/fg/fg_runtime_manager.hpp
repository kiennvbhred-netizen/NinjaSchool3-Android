#pragma once

#include "fg_portal_engine.hpp"
#include "fg_storage_adapter.hpp"
#include "fg_story_engine.hpp"
#include "fg_types.hpp"
#include <mutex>
#include <string>

namespace ns3fg {

struct PendingBaseWorldWarp {
    bool pending = false;
    int32_t mapId = 14;
    int32_t heroX = 312;
    int32_t heroY = 408;
    HeroStatsSnapshot stats;
};

struct FgHudRenderSnapshot {
    int32_t fgEnabled = 0;
    int32_t sealState = 0;        // PortalSealState
    int32_t worldKind = 0;        // WorldKind
    int32_t mapId = 0;
    int32_t heroX = 0;
    int32_t heroY = 0;
    int32_t g62 = 0;
    int32_t g76_14 = 0;
    int32_t showToriiEchoMap11 = 0;
    int32_t showOunioPortalMap14 = 0;
    int32_t canInteractAnchor = 0; // 0=none, 1=toyotomi, 2=torii_echo, 3=ritual_m14, 4=portal_m14_to_101, 5=portal_101_to_14
    int32_t activeCutsceneId = 0;  // FgCutsceneId
    int32_t hasBoundTalisman = 0;
    int32_t completedLinkCount = 0;
    int32_t recoveryBlocked = 0;
    int32_t useBackup14 = 0;
};

class FgRuntimeManager {
public:
    static FgRuntimeManager& instance();

    // Initialize & run startup recovery against bound B3 saveRootDir
    FgActionResult bootstrap(const std::string& saveRootDir,
                             const std::string& quests40fJson,
                             int64_t bootNowMs);

    // Called from game.cpp Canvas.serviceRepaints (base NS3 live loop)
    void updateLiveBaseSnapshot(const FgBaseGameSnapshot& snap);
    FgBaseGameSnapshot getLiveBaseSnapshot() const;

    // Called from game.cpp to apply a pending return warp (Map 101 -> Map 14 (312,408) or legacy Map 0)
    bool consumePendingBaseWorldWarp(PendingBaseWorldWarp& outWarp);

    // Gameplay triggers & interactions (called from Java FgRuntimeBridge / game.cpp)
    FgActionResult pollBaseWorldTriggers(int64_t nowMs);
    FgActionResult interactBaseWorld(int64_t nowMs, bool isNewPress, bool useBackup14 = false, bool skipCutscene = false);
    FgActionResult interactOldSaveCatchup(bool skipCutscene = false);
    FgActionResult interactPortalFromExpansion(int64_t nowMs, int32_t expMapId, int32_t heroX, int32_t heroY,
                                               const HeroStatsSnapshot& expStats,
                                               bool isNewPress, bool useBackup14 = false);
    void releaseInteractButton();

    // Cutscene & Map 101 real gameplay milestones
    FgActionResult completeOrSkipCutscene(FgCutsceneId csId, bool skipped);
    FgActionResult notifyMap101Milestone(int32_t milestoneKind, int32_t heroX, int32_t heroY, bool skipped = false);
    FgActionResult notifyHeroDeathNearPortal();
    FgActionResult notifyWorldRespawn(bool useBackup14 = false);

    // State query for Java HUD/Portal/Cutscene renderers (zero-allocation int[] packing)
    FgHudRenderSnapshot buildHudSnapshot() const;
    FgLinkState copyState() const;

    void setUseBackup14(bool v);
    void setNextCommitFaultForTest(ns3unified::FaultInjectionPoint fault);
    void resetForTest();

private:
    FgRuntimeManager();
    bool isWriteBlockedLocked() const;
    FgActionResult commitOrRollbackLocked(FgStorageAdapter& adapter,
                                          const FgLinkState& prevState,
                                          const std::string& tag,
                                          const FgActionResult& actionResult);

    mutable std::mutex mu_;
    FgConfig cfg_;
    FgStoryEngine story_;
    FgPortalEngine portal_;
    std::string saveRootDir_;
    bool bootstrapped_ = false;
    bool useBackup14_ = false;
    ns3unified::FaultInjectionPoint nextCommitFault_ = ns3unified::FaultInjectionPoint::NONE;
    FgLinkState state_;
    FgBaseGameSnapshot liveBaseSnap_;
    PendingBaseWorldWarp pendingWarp_;
};

// Lightweight C++ hooks called directly by game.cpp
void updateLiveBaseSnapshotHook(int32_t mapId, int32_t heroX, int32_t heroY,
                                int32_t g62, int32_t g76_14,
                                int32_t level, int32_t hp, int32_t maxHp,
                                int32_t mp, int32_t maxMp, int32_t exp, int32_t xu,
                                int32_t hpPot, int32_t mpPot, bool bossMumutaroAlive,
                                int32_t hpT0 = 0, int32_t hpT1 = 0, int32_t hpT2 = 0,
                                int32_t mpT0 = 0, int32_t mpT1 = 0, int32_t mpT2 = 0);

bool consumePendingBaseWorldWarpHook(PendingBaseWorldWarp& outWarp);

} // namespace ns3fg
