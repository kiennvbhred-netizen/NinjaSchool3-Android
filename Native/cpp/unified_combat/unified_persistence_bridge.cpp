#include <cerrno>
#include <sys/stat.h>
#include "unified_persistence_bridge.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

#if defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ns3 {
namespace combat {

namespace {

uint32_t computeFnv1a32(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= static_cast<uint32_t>(c);
        h *= 16777619u;
    }
    return h;
}

std::string serializeCorePayload(const UnifiedCombatSaveBlob& blob) {
    std::ostringstream oss;
    oss << "v=" << blob.schemaVersion
        << ";eq=" << blob.equippedSwordId
        << ";ow=" << blob.ownedSwordsMask
        << ";tr=" << blob.trialStates[0] << "," << blob.trialStates[1] << "," << blob.trialStates[2] << "," << blob.trialStates[3]
        << ";rc=" << blob.trialRewardClaimedMask
        << ";sk=" << blob.skillLevels[0] << "," << blob.skillLevels[1] << "," << blob.skillLevels[2] << "," << blob.skillLevels[3]
        << ";pe=" << blob.skillPointsEarned
        << ";ps=" << blob.skillPointsSpent
        << ";pm=" << blob.skillPointMilestonesMask
        << ";cd=" << blob.skillCooldownMs[0] << "," << blob.skillCooldownMs[1] << "," << blob.skillCooldownMs[2] << "," << blob.skillCooldownMs[3]
        << ";lg=" << (blob.legacyShopOwnershipPreserved ? 1 : 0)
        << ";jid=" << blob.journeyId;
    return oss.str();
}

std::string serializeWithChecksum(const UnifiedCombatSaveBlob& blob) {
    const std::string body = serializeCorePayload(blob);
    const uint32_t crc = computeFnv1a32(body);
    std::ostringstream oss;
    oss << body << ";crc=" << std::hex << std::setw(8) << std::setfill('0') << crc;
    return oss.str();
}

bool deserializeCorePayload(const std::string& data, UnifiedCombatSaveBlob& outBlob) {
    if (data.empty()) {
        return false;
    }

    // Verify checksum if present (mandatory for schema v2)
    std::string body = data;
    bool hasChecksum = false;
    uint32_t expectedCrc = 0;
    const size_t crcPos = data.rfind(";crc=");
    if (crcPos != std::string::npos) {
        body = data.substr(0, crcPos);
        const std::string crcHex = data.substr(crcPos + 5);
        try {
            size_t idx = 0;
            unsigned long v = std::stoul(crcHex, &idx, 16);
            if (idx != crcHex.size()) return false;
            expectedCrc = static_cast<uint32_t>(v);
            hasChecksum = true;
        } catch (...) {
            return false;
        }
        if (computeFnv1a32(body) != expectedCrc) {
            return false;
        }
    }

    UnifiedCombatSaveBlob tmp;
    std::istringstream iss(body);
    std::string token;
    int parsedFields = 0;

    auto parseInt = [](const std::string& s, int32_t& out) -> bool {
        try {
            size_t idx = 0;
            long v = std::stol(s, &idx);
            if (idx != s.size()) return false;
            out = static_cast<int32_t>(v);
            return true;
        } catch (...) {
            return false;
        }
    };

    auto parseUint = [](const std::string& s, uint32_t& out) -> bool {
        try {
            size_t idx = 0;
            unsigned long v = std::stoul(s, &idx);
            if (idx != s.size()) return false;
            out = static_cast<uint32_t>(v);
            return true;
        } catch (...) {
            return false;
        }
    };

    auto parseQuad = [&](const std::string& s, std::array<int32_t, 4>& arr) -> bool {
        std::istringstream qss(s);
        std::string part;
        for (int i = 0; i < 4; ++i) {
            if (!std::getline(qss, part, ',')) return false;
            if (!parseInt(part, arr[i])) return false;
        }
        return true;
    };

    while (std::getline(iss, token, ';')) {
        const size_t eq = token.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = token.substr(0, eq);
        const std::string val = token.substr(eq + 1);
        if (key == "v") {
            if (!parseInt(val, tmp.schemaVersion) || (tmp.schemaVersion != 1 && tmp.schemaVersion != 2)) return false;
            parsedFields++;
        } else if (key == "eq") {
            if (!parseInt(val, tmp.equippedSwordId)) return false;
            if (tmp.equippedSwordId < -1 || tmp.equippedSwordId >= kMaxSwords) return false;
            parsedFields++;
        } else if (key == "ow") {
            int32_t m = 0;
            if (!parseInt(val, m) || m < 0) return false;
            tmp.ownedSwordsMask = (static_cast<uint32_t>(m) & 0x3Fu) | 0x01u;
            parsedFields++;
        } else if (key == "tr") {
            if (!parseQuad(val, tmp.trialStates)) return false;
            parsedFields++;
        } else if (key == "rc") {
            int32_t rc = 0;
            if (!parseInt(val, rc) || rc < 0) return false;
            tmp.trialRewardClaimedMask = static_cast<uint32_t>(rc) & 0x0Fu;
            parsedFields++;
        } else if (key == "sk") {
            if (!parseQuad(val, tmp.skillLevels)) return false;
            for (int32_t& lv : tmp.skillLevels) {
                if (lv < 0 || lv > 5) return false;
            }
            parsedFields++;
        } else if (key == "pe") {
            if (!parseInt(val, tmp.skillPointsEarned) || tmp.skillPointsEarned < 0 || tmp.skillPointsEarned > 16) return false;
            parsedFields++;
        } else if (key == "ps") {
            if (!parseInt(val, tmp.skillPointsSpent) || tmp.skillPointsSpent < 0 || tmp.skillPointsSpent > 16) return false;
            parsedFields++;
        } else if (key == "pm") {
            uint32_t pm = 0u;
            if (!parseUint(val, pm)) return false;
            tmp.skillPointMilestonesMask = pm;
        } else if (key == "cd") {
            if (!parseQuad(val, tmp.skillCooldownMs)) return false;
            for (int32_t& cd : tmp.skillCooldownMs) {
                if (cd < 0) cd = 0;
            }
            parsedFields++;
        } else if (key == "lg") {
            int32_t lg = 0;
            if (!parseInt(val, lg)) return false;
            tmp.legacyShopOwnershipPreserved = (lg != 0);
            parsedFields++;
        } else if (key == "jid") {
            tmp.journeyId = val;
            parsedFields++;
        }
    }

    if (tmp.schemaVersion == 2 && !hasChecksum) {
        return false;
    }
    if (parsedFields < 8 || tmp.skillPointsSpent > tmp.skillPointsEarned) {
        return false;
    }
    // Equipped sword must be owned (or -1)
    if (tmp.equippedSwordId >= 0 && !tmp.ownsSword(static_cast<SwordId>(tmp.equippedSwordId))) {
        tmp.equippedSwordId = static_cast<int32_t>(SwordId::KATANA);
    }
    outBlob = tmp;
    return true;
}

bool writeAndSyncFile(const std::string& path, const std::string& content) {
#if defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return false;
    const char* ptr = content.data();
    size_t rem = content.size();
    while (rem > 0) {
        ssize_t n = ::write(fd, ptr, rem);
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        ptr += n;
        rem -= static_cast<size_t>(n);
    }
    const bool synced = (::fsync(fd) == 0) || (errno == EINVAL || errno == ENOTSUP);
    ::close(fd);
    return synced;
#else
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.good()) return false;
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    ofs.flush();
    return ofs.good();
#endif
}

bool readWholeFile(const std::string& path, std::string& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.good()) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    out = ss.str();
    return !out.empty();
}

} // namespace

// ---------------- InMemoryPersistenceBridge ----------------

std::string InMemoryPersistenceBridge::serializeBlob(const UnifiedCombatSaveBlob& blob) const {
    return serializeWithChecksum(blob);
}

bool InMemoryPersistenceBridge::deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const {
    return deserializeCorePayload(data, outBlob);
}

bool InMemoryPersistenceBridge::loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) {
    if (serializedPayload_.empty() || journeyId.empty() || journeyId != lastJourneyId_) {
        return false;
    }
    UnifiedCombatSaveBlob tmp;
    if (!deserializeBlob(serializedPayload_, tmp)) {
        return false;
    }
    if (tmp.journeyId != journeyId) {
        return false;
    }
    outBlob = tmp;
    return true;
}

bool InMemoryPersistenceBridge::saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) {
    if (journeyId.empty()) {
        return false;
    }
    UnifiedCombatSaveBlob copy = blob;
    copy.journeyId = journeyId;
    serializedPayload_ = serializeBlob(copy);
    lastJourneyId_ = journeyId;
    return true;
}

void InMemoryPersistenceBridge::clear() {
    lastJourneyId_.clear();
    serializedPayload_.clear();
}

// ---------------- FilePersistenceBridge ----------------

bool FilePersistenceBridge::isForbiddenPlaceholderJourneyId(const std::string& journeyId) {
    return journeyId.empty()
        || journeyId == "journey_default_active"
        || journeyId == "qa_in_memory_session"
        || journeyId == "default"
        || journeyId == "unknown";
}

FilePersistenceBridge::FilePersistenceBridge(std::string saveRootDir, bool identityVerified, bool recoveryLocked)
    : saveRootDir_(std::move(saveRootDir)),
      identityVerified_(identityVerified),
      recoveryLocked_(recoveryLocked) {}

void FilePersistenceBridge::setSecurityGate(bool identityVerified, bool recoveryLocked) {
    identityVerified_ = identityVerified;
    recoveryLocked_ = recoveryLocked;
}

std::string FilePersistenceBridge::sanitizeJourneyId(const std::string& journeyId) {
    std::string safe;
    safe.reserve(journeyId.size());
    for (unsigned char c : journeyId) {
        if (std::isalnum(c) || c == '_' || c == '-') {
            safe.push_back(static_cast<char>(c));
        } else {
            safe.push_back('_');
        }
    }
    if (safe.size() > 64) {
        safe.resize(64);
    }
    return safe;
}

uint32_t FilePersistenceBridge::fnv1a32(const std::string& s) {
    return computeFnv1a32(s);
}

std::string FilePersistenceBridge::mainPathForJourney(const std::string& journeyId) const {
    return saveRootDir_ + "/cde_journey_" + sanitizeJourneyId(journeyId) + ".dat";
}

std::string FilePersistenceBridge::backupPathForJourney(const std::string& journeyId) const {
    return saveRootDir_ + "/cde_journey_" + sanitizeJourneyId(journeyId) + ".bak";
}

std::string FilePersistenceBridge::serializeBlob(const UnifiedCombatSaveBlob& blob) const {
    return serializeWithChecksum(blob);
}

bool FilePersistenceBridge::deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const {
    return deserializeCorePayload(data, outBlob);
}

bool FilePersistenceBridge::tryReadVerified(
    const std::string& filePath,
    const std::string& expectedJourneyId,
    UnifiedCombatSaveBlob& outBlob) const {
    if (isForbiddenPlaceholderJourneyId(expectedJourneyId)) return false;
    std::string raw;
    if (!readWholeFile(filePath, raw)) return false;
    UnifiedCombatSaveBlob tmp;
    if (!deserializeCorePayload(raw, tmp)) return false;
    // Strict schema v2 + ownerless / cross-owner rejection (never auto-adopt!)
    if (tmp.schemaVersion != 2) return false;
    if (tmp.journeyId.empty() || isForbiddenPlaceholderJourneyId(tmp.journeyId)) return false;
    if (tmp.journeyId != expectedJourneyId) return false;
    outBlob = tmp;
    return true;
}

bool FilePersistenceBridge::loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) {
    if (!isDurable() || isForbiddenPlaceholderJourneyId(journeyId)) {
        return false;
    }
    // Ensure save root directory exists (Android first-launch safety)
    {
        std::string cur;
        for (size_t i = 0; i < saveRootDir_.size(); ++i) {
            cur.push_back(saveRootDir_[i]);
            if (saveRootDir_[i] == '/' && cur.size() > 1) {
                ::mkdir(cur.c_str(), 0700);
            }
        }
        if (!cur.empty()) {
            ::mkdir(cur.c_str(), 0700);
        }
    }
    const std::string mainPath = mainPathForJourney(journeyId);
    if (tryReadVerified(mainPath, journeyId, outBlob)) {
        return true;
    }
    const std::string bakPath = backupPathForJourney(journeyId);
    return tryReadVerified(bakPath, journeyId, outBlob);
}

bool FilePersistenceBridge::saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) {
    if (!isDurable() || isForbiddenPlaceholderJourneyId(journeyId)) {
        return false;
    }
    UnifiedCombatSaveBlob copy = blob;
    copy.schemaVersion = 2;
    copy.journeyId = journeyId;
    const std::string payload = serializeWithChecksum(copy);

    // Ensure save root directory exists before writing temp/main/bak
    {
        std::string cur;
        for (size_t i = 0; i < saveRootDir_.size(); ++i) {
            cur.push_back(saveRootDir_[i]);
            if (saveRootDir_[i] == '/' && cur.size() > 1) {
                ::mkdir(cur.c_str(), 0700);
            }
        }
        if (!cur.empty()) {
            ::mkdir(cur.c_str(), 0700);
        }
    }
    const std::string mainPath = mainPathForJourney(journeyId);
    const std::string bakPath = backupPathForJourney(journeyId);
    const std::string tmpPath = mainPath + ".tmp";

    // 1. Write & fsync temporary file first
    if (!writeAndSyncFile(tmpPath, payload)) {
        std::remove(tmpPath.c_str());
        return false;
    }

    // 2. If a verified main file already exists for THIS exact journey, copy it safely to .bak before replacing
    std::string existingRaw;
    if (readWholeFile(mainPath, existingRaw)) {
        UnifiedCombatSaveBlob existingVerified;
        if (deserializeCorePayload(existingRaw, existingVerified)
            && existingVerified.schemaVersion == 2
            && existingVerified.journeyId == journeyId) {
            writeAndSyncFile(bakPath, existingRaw);
        }
    }

    // Fault-injection point for crash-during-commit tests: leaves previous main/.bak intact!
    if (faultKillBeforeRename_) {
        return false;
    }

    // 3. Atomic rename tmp -> main
    if (std::rename(tmpPath.c_str(), mainPath.c_str()) != 0) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

} // namespace combat
} // namespace ns3
