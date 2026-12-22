#include "save_snapshot_manager.hpp"
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>

namespace ns3unified {

namespace {

bool ensureDir(const std::string& path) {
    struct stat st{};
    if (::stat(path.c_str(), &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    return (::mkdir(path.c_str(), 0700) == 0) || (errno == EEXIST);
}

bool removeDirContents(const std::string& dir, const std::vector<std::string>& files) {
    bool ok = true;
    for (const auto& f : files) {
        const std::string p = dir + "/" + f;
        if (::unlink(p.c_str()) != 0 && errno != ENOENT) {
            ok = false;
        }
    }
    ::rmdir(dir.c_str());
    return ok;
}

} // namespace

SaveSnapshotManager::SaveSnapshotManager(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir) {}

std::string SaveSnapshotManager::backupRootDir() const {
    return saveRootDir_ + "/unified_backups";
}

bool SaveSnapshotManager::captureSnapshot(uint64_t generation,
                                          const std::string& txId,
                                          const std::vector<std::string>& relativeFilenames,
                                          SnapshotManifest& outManifest,
                                          std::string& outError,
                                          FaultInjectionPoint fault) {
    outManifest = SnapshotManifest{};
    outManifest.generation = generation;
    outManifest.txId = txId;

    if (!ensureDir(backupRootDir())) {
        outError = "Failed to create backup root directory.";
        return false;
    }
    const std::string snapDir = backupRootDir() + "/gen_" + std::to_string(generation) + "_" + txId;
    if (!ensureDir(snapDir)) {
        outError = "Failed to create snapshot generation directory.";
        return false;
    }
    outManifest.snapshotDir = snapDir;

    for (const auto& rel : relativeFilenames) {
        if (!isSafeRelativeSaveFilename(rel)) {
            outError = "Rejected unsafe relative filename in snapshot: " + rel;
            return false;
        }
        const std::string src = saveRootDir_ + "/" + rel;
        std::vector<uint8_t> bytes;
        if (!readFileFully(src, bytes)) {
            // Optional missing source file before first creation is allowed to be skipped.
            continue;
        }
        const std::string dst = snapDir + "/" + rel;
        if (fault == FaultInjectionPoint::CORRUPT_BACKUP) {
            std::vector<uint8_t> corrupt = bytes;
            if (!corrupt.empty()) corrupt[0] ^= 0xFF;
            if (!writeFileFullyWithSync(dst, corrupt, FaultInjectionPoint::NONE)) {
                outError = "Failed writing backup file.";
                return false;
            }
            outManifest.files.push_back(rel);
            outManifest.checksums[rel] = computeBytesFnv1a64(bytes); // intentional mismatch
            outManifest.sizes[rel] = bytes.size();
            continue;
        }
        if (!writeFileFullyWithSync(dst, bytes, fault)) {
            outError = "Failed writing snapshot file: " + rel;
            return false;
        }
        outManifest.files.push_back(rel);
        outManifest.checksums[rel] = computeBytesFnv1a64(bytes);
        outManifest.sizes[rel] = bytes.size();
    }

    outManifest.complete = true;
    return true;
}

bool SaveSnapshotManager::validateSnapshot(const SnapshotManifest& manifest, std::string& outError) const {
    if (!manifest.complete || manifest.snapshotDir.empty()) {
        outError = "Snapshot manifest is incomplete.";
        return false;
    }
    for (const auto& rel : manifest.files) {
        if (!isSafeRelativeSaveFilename(rel)) {
            outError = "Unsafe filename in snapshot manifest: " + rel;
            return false;
        }
        std::vector<uint8_t> bytes;
        if (!readFileFully(manifest.snapshotDir + "/" + rel, bytes)) {
            outError = "Missing snapshot file: " + rel;
            return false;
        }
        auto itSize = manifest.sizes.find(rel);
        if (itSize != manifest.sizes.end() && bytes.size() != itSize->second) {
            outError = "Snapshot file size mismatch: " + rel;
            return false;
        }
        auto itHash = manifest.checksums.find(rel);
        if (itHash != manifest.checksums.end() && computeBytesFnv1a64(bytes) != itHash->second) {
            outError = "Snapshot file checksum mismatch: " + rel;
            return false;
        }
    }
    return true;
}

bool SaveSnapshotManager::restoreSnapshot(const SnapshotManifest& manifest, std::string& outError) const {
    if (!validateSnapshot(manifest, outError)) {
        return false;
    }
    for (const auto& rel : manifest.files) {
        std::vector<uint8_t> bytes;
        if (!readFileFully(manifest.snapshotDir + "/" + rel, bytes)) {
            outError = "Failed reading validated snapshot file: " + rel;
            return false;
        }
        const std::string tmpPath = saveRootDir_ + "/" + rel + ".restore.tmp";
        const std::string dstPath = saveRootDir_ + "/" + rel;
        if (!writeFileFullyWithSync(tmpPath, bytes, FaultInjectionPoint::NONE)) {
            outError = "Failed writing restore temp file: " + rel;
            return false;
        }
        if (::rename(tmpPath.c_str(), dstPath.c_str()) != 0) {
            ::unlink(tmpPath.c_str());
            outError = "Failed atomic rename during restore: " + rel;
            return false;
        }
    }
    return true;
}

size_t SaveSnapshotManager::pruneOldBackups(const std::vector<SnapshotManifest>& validBackupsNewestFirst) const {
    if (validBackupsNewestFirst.size() <= MIN_VALID_BACKUPS_TO_KEEP) {
        return 0;
    }
    size_t keptValid = 0;
    size_t removed = 0;
    for (const auto& m : validBackupsNewestFirst) {
        std::string err;
        const bool isValid = validateSnapshot(m, err);
        if (isValid && keptValid < MIN_VALID_BACKUPS_TO_KEEP) {
            ++keptValid;
            continue;
        }
        if (keptValid >= MIN_VALID_BACKUPS_TO_KEEP) {
            if (removeDirContents(m.snapshotDir, m.files)) {
                ++removed;
            }
        }
    }
    return removed;
}

} // namespace ns3unified
