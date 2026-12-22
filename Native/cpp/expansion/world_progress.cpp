#include "world_progress.hpp"
#include <cctype>
#include <cstdlib>

namespace ns3exp {

WorldProgress::WorldProgress() {
    reset();
}

void WorldProgress::reset() {
    respawnMapId_ = 101;
    respawnX_ = 116.0f;
    respawnY_ = 192.0f;
    lastPortalId_.clear();
    exploredMaps_.clear();
    openedChests_.clear();
    completedInteractables_.clear();
    brokenCocoons_.clear();
    openedShortcuts_.clear();
    solvedMechanisms_.clear();
    visitedRooms_.clear();
    spiderQueenDefeated_ = false;
    hasPoisonSeal_ = false;
    spiderQueenRewardGranted_ = false;
    ancientGuardianDefeated_ = false;
    hasBloodSeal_ = false;
    hasSpiritSeal_ = false;
    ancientGuardianRewardGranted_ = false;
    vaultWardenDefeated_ = false;
    caveShrineActivated_ = false;
    blizzardSwordsmanDefeated_ = false;
    mountainWinchUnlocked_ = false;
    wolfGodDefeated_ = false;
    wolfGodRewardGranted_ = false;
    caveMirrorAngles_[0] = 0; caveMirrorAngles_[1] = 0; caveMirrorAngles_[2] = 0;
    hasSafePos_ = false;
    safeMapId_ = 0;
    exploredMaps_.insert(101);
}

void WorldProgress::markMapExplored(int32_t mapId) {
    if (mapId >= 100) exploredMaps_.insert(mapId);
}

bool WorldProgress::isMapExplored(int32_t mapId) const {
    return exploredMaps_.find(mapId) != exploredMaps_.end();
}

void WorldProgress::markChestOpened(int32_t chestId) {
    if (chestId > 0) openedChests_.insert(chestId);
}

bool WorldProgress::isChestOpened(int32_t chestId) const {
    return openedChests_.find(chestId) != openedChests_.end();
}

void WorldProgress::markInteractableCompleted(const std::string& id) {
    if (!id.empty()) completedInteractables_.insert(id);
}

bool WorldProgress::isInteractableCompleted(const std::string& id) const {
    return completedInteractables_.find(id) != completedInteractables_.end();
}

void WorldProgress::setRespawnShrine(int32_t mapId, float x, float y) {
    respawnMapId_ = mapId;
    respawnX_ = x;
    respawnY_ = y;
}

std::string WorldProgress::exportJson(int32_t currentMapId) const {
    std::string out = "{\"currentMapId\":" + std::to_string(currentMapId)
                    + ",\"respawnMapId\":" + std::to_string(respawnMapId_)
                    + ",\"respawnX\":" + std::to_string(static_cast<int32_t>(respawnX_))
                    + ",\"respawnY\":" + std::to_string(static_cast<int32_t>(respawnY_))
                    + ",\"lastPortalId\":\"" + lastPortalId_ + "\""
                    + ",\"exploredMaps\":[";
    bool first = true;
    for (int32_t m : exploredMaps_) {
        if (!first) out += ",";
        out += std::to_string(m);
        first = false;
    }
    out += "],\"openedChests\":[";
    first = true;
    for (int32_t c : openedChests_) {
        if (!first) out += ",";
        out += std::to_string(c);
        first = false;
    }
    out += "],\"completedInteractables\":[";
    first = true;
    for (const auto& s : completedInteractables_) {
        if (!first) out += ",";
        out += "\"" + s + "\"";
        first = false;
    }
    out += "],\"brokenCocoons\":[";
    first = true;
    for (const auto& s : brokenCocoons_) { if (!first) out += ","; out += "\"" + s + "\""; first = false; }
    out += "],\"openedShortcuts\":[";
    first = true;
    for (const auto& s : openedShortcuts_) { if (!first) out += ","; out += "\"" + s + "\""; first = false; }
    out += "],\"solvedMechanisms\":[";
    first = true;
    for (const auto& s : solvedMechanisms_) { if (!first) out += ","; out += "\"" + s + "\""; first = false; }
    out += "],\"visitedRooms\":[";
    first = true;
    for (const auto& s : visitedRooms_) { if (!first) out += ","; out += "\"" + s + "\""; first = false; }
    out += "],\"spiderQueenDefeated\":" + std::string(spiderQueenDefeated_ ? "true" : "false")
         + ",\"hasPoisonSeal\":" + std::string(hasPoisonSeal_ ? "true" : "false")
         + ",\"spiderQueenRewardGranted\":" + std::string(spiderQueenRewardGranted_ ? "true" : "false")
         + ",\"ancientGuardianDefeated\":" + std::string(ancientGuardianDefeated_ ? "true" : "false")
         + ",\"hasBloodSeal\":" + std::string(hasBloodSeal_ ? "true" : "false")
         + ",\"hasSpiritSeal\":" + std::string(hasSpiritSeal_ ? "true" : "false")
         + ",\"ancientGuardianRewardGranted\":" + std::string(ancientGuardianRewardGranted_ ? "true" : "false")
         + ",\"vaultWardenDefeated\":" + std::string(vaultWardenDefeated_ ? "true" : "false")
         + ",\"blizzardSwordsmanDefeated\":" + std::string(blizzardSwordsmanDefeated_ ? "true" : "false")
         + ",\"mountainWinchUnlocked\":" + std::string(mountainWinchUnlocked_ ? "true" : "false")
         + ",\"wolfGodDefeated\":" + std::string(wolfGodDefeated_ ? "true" : "false")
         + ",\"wolfGodRewardGranted\":" + std::string(wolfGodRewardGranted_ ? "true" : "false")
         + ",\"caveShrineActivated\":" + std::string(caveShrineActivated_ ? "true" : "false")
         + ",\"caveMirrorAngles\":[" + std::to_string(caveMirrorAngles_[0]) + "," + std::to_string(caveMirrorAngles_[1]) + "," + std::to_string(caveMirrorAngles_[2]) + "]"
         + ",\"safeMapId\":" + std::to_string(safeMapId_)
         + ",\"safeX\":" + std::to_string(static_cast<int32_t>(safeX_))
         + ",\"safeY\":" + std::to_string(static_cast<int32_t>(safeY_))
         + "}";
    return out;
}

bool WorldProgress::importJson(const std::string& jsonText) {
    if (jsonText.size() < 4) return false;

    auto readInt = [&](const char* key, int32_t& dst) {
        std::string pat = std::string("\"") + key + "\"";
        size_t pos = jsonText.find(pat);
        if (pos == std::string::npos) return;
        pos = jsonText.find(':', pos + pat.size());
        if (pos == std::string::npos) return;
        dst = static_cast<int32_t>(std::strtol(jsonText.c_str() + pos + 1, nullptr, 10));
    };

    int32_t rx = static_cast<int32_t>(respawnX_);
    int32_t ry = static_cast<int32_t>(respawnY_);
    readInt("respawnMapId", respawnMapId_);
    readInt("respawnX", rx);
    readInt("respawnY", ry);
    respawnX_ = static_cast<float>(rx);
    respawnY_ = static_cast<float>(ry);

    size_t lp = jsonText.find("\"lastPortalId\"");
    if (lp != std::string::npos) {
        size_t q0 = jsonText.find('"', jsonText.find(':', lp) + 1);
        if (q0 != std::string::npos) {
            size_t q1 = jsonText.find('"', q0 + 1);
            if (q1 != std::string::npos) lastPortalId_ = jsonText.substr(q0 + 1, q1 - q0 - 1);
        }
    }

    auto readIntSet = [&](const char* key, std::set<int32_t>& dst) {
        std::string pat = std::string("\"") + key + "\"";
        size_t pos = jsonText.find(pat);
        if (pos == std::string::npos) return;
        size_t lb = jsonText.find('[', pos);
        size_t rb = jsonText.find(']', lb);
        if (lb == std::string::npos || rb == std::string::npos) return;
        dst.clear();
        size_t p = lb + 1;
        while (p < rb) {
            while (p < rb && !std::isdigit(static_cast<unsigned char>(jsonText[p])) && jsonText[p] != '-') p++;
            if (p >= rb) break;
            char* endPtr = nullptr;
            long v = std::strtol(jsonText.c_str() + p, &endPtr, 10);
            if (endPtr == jsonText.c_str() + p) break;
            dst.insert(static_cast<int32_t>(v));
            p = static_cast<size_t>(endPtr - jsonText.c_str());
        }
    };

    readIntSet("exploredMaps", exploredMaps_);
    readIntSet("openedChests", openedChests_);

    size_t ci = jsonText.find("\"completedInteractables\"");
    if (ci != std::string::npos) {
        size_t lb = jsonText.find('[', ci);
        size_t rb = jsonText.find(']', lb);
        if (lb != std::string::npos && rb != std::string::npos) {
            completedInteractables_.clear();
            size_t p = lb + 1;
            while (p < rb) {
                size_t q0 = jsonText.find('"', p);
                if (q0 == std::string::npos || q0 >= rb) break;
                size_t q1 = jsonText.find('"', q0 + 1);
                if (q1 == std::string::npos || q1 > rb) break;
                completedInteractables_.insert(jsonText.substr(q0 + 1, q1 - q0 - 1));
                p = q1 + 1;
            }
        }
    }
    auto readStrSet = [&](const char* key, std::set<std::string>& dst) {
        std::string pat = std::string("\"") + key + "\"";
        size_t pos = jsonText.find(pat);
        if (pos == std::string::npos) return;
        size_t lb = jsonText.find('[', pos);
        size_t rb = jsonText.find(']', lb);
        if (lb == std::string::npos || rb == std::string::npos) return;
        dst.clear();
        size_t q = lb + 1;
        while (q < rb) {
            size_t q0 = jsonText.find('"', q);
            if (q0 == std::string::npos || q0 >= rb) break;
            size_t q1 = jsonText.find('"', q0 + 1);
            if (q1 == std::string::npos || q1 > rb) break;
            dst.insert(jsonText.substr(q0 + 1, q1 - q0 - 1));
            q = q1 + 1;
        }
    };
    auto readBool = [&](const char* key, bool& dst) {
        std::string pat = std::string("\"") + key + "\"";
        size_t pos = jsonText.find(pat);
        if (pos == std::string::npos) return;
        pos = jsonText.find(':', pos + pat.size());
        if (pos == std::string::npos) return;
        size_t t = jsonText.find("true", pos);
        size_t f = jsonText.find("false", pos);
        if (t != std::string::npos && t < pos + 12) dst = true;
        else if (f != std::string::npos && f < pos + 12) dst = false;
    };
    readStrSet("brokenCocoons", brokenCocoons_);
    readStrSet("openedShortcuts", openedShortcuts_);
    readStrSet("solvedMechanisms", solvedMechanisms_);
    readStrSet("visitedRooms", visitedRooms_);
    readBool("spiderQueenDefeated", spiderQueenDefeated_);
    readBool("hasPoisonSeal", hasPoisonSeal_);
    readBool("spiderQueenRewardGranted", spiderQueenRewardGranted_);
    readBool("ancientGuardianDefeated", ancientGuardianDefeated_);
    readBool("hasBloodSeal", hasBloodSeal_);
    readBool("hasSpiritSeal", hasSpiritSeal_);
    readBool("ancientGuardianRewardGranted", ancientGuardianRewardGranted_);
    readBool("vaultWardenDefeated", vaultWardenDefeated_);
    readBool("blizzardSwordsmanDefeated", blizzardSwordsmanDefeated_);
    readBool("mountainWinchUnlocked", mountainWinchUnlocked_);
    readBool("wolfGodDefeated", wolfGodDefeated_);
    readBool("wolfGodRewardGranted", wolfGodRewardGranted_);
    readBool("caveShrineActivated", caveShrineActivated_);
    {
        size_t maPos = jsonText.find("\"caveMirrorAngles\"");
        if (maPos != std::string::npos) {
            size_t lb = jsonText.find('[', maPos);
            size_t rb = jsonText.find(']', lb);
            if (lb != std::string::npos && rb != std::string::npos) {
                size_t p = lb + 1;
                for (int i = 0; i < 3 && p < rb; ++i) {
                    while (p < rb && !std::isdigit(static_cast<unsigned char>(jsonText[p])) && jsonText[p] != '-') p++;
                    if (p >= rb) break;
                    char* ep = nullptr;
                    long v = std::strtol(jsonText.c_str() + p, &ep, 10);
                    if (ep == jsonText.c_str() + p) break;
                    caveMirrorAngles_[i] = ((static_cast<int32_t>(v) % 4) + 4) % 4;
                    p = static_cast<size_t>(ep - jsonText.c_str());
                }
            }
        }
    }
    int32_t sm = 0;
    int32_t sx = static_cast<int32_t>(safeX_), sy = static_cast<int32_t>(safeY_);
    if (jsonText.find("\"safeMapId\"") != std::string::npos) {
        readInt("safeMapId", sm);
        readInt("safeX", sx);
        readInt("safeY", sy);
        safeMapId_ = sm;
        safeX_ = static_cast<float>(sx);
        safeY_ = static_cast<float>(sy);
        hasSafePos_ = (sm > 0);
    } else {
        // Legacy save without safeMapId: never blindly trust cross-map safeX/safeY
        safeMapId_ = 0;
        hasSafePos_ = false;
    }
    return true;
}

} // namespace ns3exp
