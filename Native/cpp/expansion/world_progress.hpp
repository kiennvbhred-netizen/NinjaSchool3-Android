#pragma once

#include <cstdint>
#include <set>
#include <string>

namespace ns3exp {

class WorldProgress {
public:
    WorldProgress();

    void reset();
    void markMapExplored(int32_t mapId);
    bool isMapExplored(int32_t mapId) const;

    void markChestOpened(int32_t chestId);
    bool isChestOpened(int32_t chestId) const;

    void markInteractableCompleted(const std::string& id);
    bool isInteractableCompleted(const std::string& id) const;

    void setRespawnShrine(int32_t mapId, float x, float y);
    int32_t respawnMapId() const { return respawnMapId_; }
    float respawnX() const { return respawnX_; }
    float respawnY() const { return respawnY_; }

    void setLastPortalId(const std::string& pid) { lastPortalId_ = pid; }
    const std::string& lastPortalId() const { return lastPortalId_; }

    const std::set<int32_t>& exploredMaps() const { return exploredMaps_; }
    const std::set<int32_t>& openedChests() const { return openedChests_; }
    const std::set<std::string>& completedInteractables() const { return completedInteractables_; }

    // 3.5B6B Metroidvania & Sub-Boss Progress (Schema v4, fully separate from Blood Wolf!)
    std::set<std::string>& brokenCocoonsMutable() { return brokenCocoons_; }
    const std::set<std::string>& brokenCocoons() const { return brokenCocoons_; }
    std::set<std::string>& openedShortcutsMutable() { return openedShortcuts_; }
    const std::set<std::string>& openedShortcuts() const { return openedShortcuts_; }
    std::set<std::string>& solvedMechanismsMutable() { return solvedMechanisms_; }
    const std::set<std::string>& solvedMechanisms() const { return solvedMechanisms_; }
    void markRoomVisited(const std::string& roomId) { if (!roomId.empty()) visitedRooms_.insert(roomId); }
    const std::set<std::string>& visitedRooms() const { return visitedRooms_; }
    bool isSpiderQueenDefeated() const { return spiderQueenDefeated_; }
    void setSpiderQueenDefeated(bool v) { spiderQueenDefeated_ = v; }
    bool hasPoisonSeal() const { return hasPoisonSeal_; }
    void setHasPoisonSeal(bool v) { hasPoisonSeal_ = v; }
    bool isSpiderQueenRewardGranted() const { return spiderQueenRewardGranted_; }
    void setSpiderQueenRewardGranted(bool v) { spiderQueenRewardGranted_ = v; }
    // 3.5B6D2: Map 109 Ancient Guardian Boss & Three-Seal Sanctuary State
    bool isAncientGuardianDefeated() const { return ancientGuardianDefeated_; }
    void setAncientGuardianDefeated(bool v) { ancientGuardianDefeated_ = v; }
    bool hasBloodSeal() const { return hasBloodSeal_; }
    void setHasBloodSeal(bool v) { hasBloodSeal_ = v; }
    bool hasSpiritSeal() const { return hasSpiritSeal_; }
    void setHasSpiritSeal(bool v) { hasSpiritSeal_ = v; }
    bool hasAllThreeSeals() const { return hasPoisonSeal_ && hasSpiritSeal_ && hasBloodSeal_; }
    bool isAncientGuardianRewardGranted() const { return ancientGuardianRewardGranted_; }
    void setAncientGuardianRewardGranted(bool v) { ancientGuardianRewardGranted_ = v; }
    // 3.5B6D3: Map 110 Secret Cave Progress (Vault Warden & 3 Mirror Dials)
    bool isVaultWardenDefeated() const { return vaultWardenDefeated_; }
    void setVaultWardenDefeated(bool v) { vaultWardenDefeated_ = v; }
    bool isCaveShrineActivated() const { return caveShrineActivated_; }
    void setCaveShrineActivated(bool v) { caveShrineActivated_ = v; }
    int32_t caveMirrorAngle(int idx) const { return (idx >= 0 && idx < 3) ? caveMirrorAngles_[idx] : 0; }
    void setCaveMirrorAngle(int idx, int32_t v) { if (idx >= 0 && idx < 3) caveMirrorAngles_[idx] = ((v % 4) + 4) % 4; }
    int32_t* caveMirrorAnglesMutable() { return caveMirrorAngles_; }
    const int32_t* caveMirrorAngles() const { return caveMirrorAngles_; }
    // 3.5B6E1: Map 111 Blood Moon Mountain Progress
    bool isBlizzardSwordsmanDefeated() const { return blizzardSwordsmanDefeated_; }
    void setBlizzardSwordsmanDefeated(bool v) { blizzardSwordsmanDefeated_ = v; }
    bool isMountainWinchUnlocked() const { return mountainWinchUnlocked_; }
    void setMountainWinchUnlocked(bool v) { mountainWinchUnlocked_ = v; }
    // 3.5B6E2: Map 112 Boss Sói Thần Progress (separate defeat & reward flags)
    bool isWolfGodDefeated() const { return wolfGodDefeated_; }
    void setWolfGodDefeated(bool v) { wolfGodDefeated_ = v; }
    bool isWolfGodRewardGranted() const { return wolfGodRewardGranted_; }
    void setWolfGodRewardGranted(bool v) { wolfGodRewardGranted_ = v; }
    void setSafePos(int32_t mapId, float x, float y) { safeMapId_ = mapId; safeX_ = x; safeY_ = y; hasSafePos_ = (mapId > 0); }
    bool hasSafePosForMap(int32_t mapId) const { return hasSafePos_ && safeMapId_ == mapId; }
    bool hasSafePos() const { return hasSafePos_; }
    int32_t safeMapId() const { return safeMapId_; }
    float safeX() const { return safeX_; }
    float safeY() const { return safeY_; }

    std::string exportJson(int32_t currentMapId) const;
    bool importJson(const std::string& jsonText);

private:
    int32_t respawnMapId_ = 101;
    float respawnX_ = 116.0f;
    float respawnY_ = 192.0f;
    std::string lastPortalId_;
    std::set<int32_t> exploredMaps_;
    std::set<int32_t> openedChests_;
    std::set<std::string> completedInteractables_;
    std::set<std::string> brokenCocoons_;
    std::set<std::string> openedShortcuts_;
    std::set<std::string> solvedMechanisms_;
    std::set<std::string> visitedRooms_;
    bool spiderQueenDefeated_ = false;
    bool hasPoisonSeal_ = false;
    bool spiderQueenRewardGranted_ = false;
    bool ancientGuardianDefeated_ = false;
    bool hasBloodSeal_ = false;
    bool hasSpiritSeal_ = false;
    bool ancientGuardianRewardGranted_ = false;
    bool vaultWardenDefeated_ = false;
    bool caveShrineActivated_ = false;
    int32_t caveMirrorAngles_[3] = { 0, 0, 0 };
    bool blizzardSwordsmanDefeated_ = false;
    bool mountainWinchUnlocked_ = false;
    bool wolfGodDefeated_ = false;
    bool wolfGodRewardGranted_ = false;
    bool hasSafePos_ = false;
    int32_t safeMapId_ = 0;
    float safeX_ = 110.0f;
    float safeY_ = 540.0f;
};

} // namespace ns3exp
