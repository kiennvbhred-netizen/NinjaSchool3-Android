#pragma once

#include "unified_save_types.hpp"
#include <string>
#include <vector>

namespace ns3unified {

struct SnapshotManifest {
    uint64_t generation = 0;
    std::string snapshotDir;
    std::string txId;
    bool complete = false;
    std::vector<std::string> files;
    std::map<std::string, uint64_t> checksums;
    std::map<std::string, size_t> sizes;
};

class SaveSnapshotManager {
public:
    static constexpr size_t MIN_VALID_BACKUPS_TO_KEEP = 2;

    explicit SaveSnapshotManager(const std::string& saveRootDir);

    bool captureSnapshot(uint64_t generation,
                         const std::string& txId,
                         const std::vector<std::string>& relativeFilenames,
                         SnapshotManifest& outManifest,
                         std::string& outError,
                         FaultInjectionPoint fault = FaultInjectionPoint::NONE);

    bool validateSnapshot(const SnapshotManifest& manifest, std::string& outError) const;
    bool restoreSnapshot(const SnapshotManifest& manifest, std::string& outError) const;

    // Keeps at least MIN_VALID_BACKUPS_TO_KEEP valid backups; never deletes the last usable backup.
    size_t pruneOldBackups(const std::vector<SnapshotManifest>& validBackupsNewestFirst) const;

    std::string backupRootDir() const;

private:
    std::string saveRootDir_;
};

} // namespace ns3unified
