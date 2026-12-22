#include "save_recovery_manager.hpp"
#include "save_transaction_manager.hpp"

#include <filesystem>

namespace fs = std::filesystem;

namespace ns3unified {

namespace {
bool fileMatches(const std::string& path, bool shouldExist, uint64_t expectedSize, uint64_t expectedHash) {
    std::error_code ec;
    if (!shouldExist) {
        return !fs::exists(path, ec);
    }
    std::vector<uint8_t> data;
    if (!readFileFully(path, data)) return false;
    return data.size() == expectedSize && computeBytesFnv1a64(data) == expectedHash;
}

void removeOnlyTrackedTempFiles(const std::string& saveRootDir, const TransactionJournal& journal) {
    std::error_code ec;
    for (const auto& f : journal.files) {
        if (f.tempFilename.empty() || !isSafeRelativeSaveFilename(f.tempFilename)) continue;
        fs::path tp = fs::path(saveRootDir) / f.tempFilename;
        if (fs::exists(tp, ec)) {
            fs::remove(tp, ec);
        }
    }
}
} // namespace

SaveRecoveryManager::SaveRecoveryManager(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir), snapshotMgr_(saveRootDir) {}

RecoveryReport SaveRecoveryManager::recoverOnStartup(
    const std::vector<SnapshotManifest>& /*knownValidBackupsNewestFirst*/,
    FaultInjectionPoint fault) {
    RecoveryReport rep;
    struct BlockGateSync {
        const std::string& dir;
        RecoveryReport& r;
        ~BlockGateSync() {
            const bool blocked = (!r.recoveredCleanly || r.recoveryBlockedWrites);
            setRecoveryWritesBlockedForDir(dir, blocked, blocked ? r.actionSummary : "");
        }
    } gateSync{saveRootDir_, rep};

    const std::string jPath = (fs::path(saveRootDir_) / SaveTransactionManager::JOURNAL_FILENAME).string();
    std::error_code ec;
    std::string restoreError;
    if (!recoverPendingRestore(saveRootDir_, restoreError, fault)) {
        rep.recoveryNeeded = true;
        rep.recoveredCleanly = false;
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Restore pending: " + restoreError;
        return rep;
    }
    if (!fs::exists(jPath, ec)) {
        SaveTransactionManager genCheck(saveRootDir_);
        uint64_t liveGen = 0;
        std::string genErr;
        if (!genCheck.readLiveGenerationFromDiskStrict(liveGen, genErr)) {
            rep.recoveryNeeded = true;
            rep.recoveredCleanly = false;
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Generation marker corrupt (" + genErr + "); blocking writes.";
            rep.diagnostics.push_back({"ERROR", "REC_GEN_CORRUPT", "generation", rep.actionSummary});
            return rep;
        }
        if (isActiveJourneyFileCorruptForDir(saveRootDir_)) {
            rep.recoveryNeeded = true;
            rep.recoveredCleanly = false;
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Active journey identity file is corrupt; blocking writes.";
            rep.diagnostics.push_back({"ERROR", "REC_ACTIVE_JOURNEY_CORRUPT", ACTIVE_JOURNEY_FILENAME, rep.actionSummary});
            return rep;
        }
        finishPendingNewGameSlotCleanup(saveRootDir_);
        rep.recoveryNeeded = false;
        rep.recoveredCleanly = true;
        rep.recoveryBlockedWrites = false;
        rep.actionSummary = "No pending transaction journal; startup clean.";
        return rep;
    }

    rep.recoveryNeeded = true;
    rep.recoveredCleanly = false;
    rep.journalCleared = false;

    std::vector<uint8_t> jRaw;
    if (!readFileFully(jPath, jRaw)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Journal unreadable; keeping journal and blocking writes.";
        rep.diagnostics.push_back({"ERROR", "REC_JOURNAL_UNREADABLE", "journal", rep.actionSummary});
        return rep;
    }

    std::string jText(jRaw.begin(), jRaw.end());
    TransactionJournal journal;
    std::string parseErr;
    if (!TransactionJournal::parseJson(jText, journal, parseErr)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Journal corrupt (" + parseErr + "); keeping journal and blocking writes.";
        rep.diagnostics.push_back({"ERROR", "REC_JOURNAL_CORRUPT", "journal", rep.actionSummary});
        return rep;
    }

    if (journal.files.empty()) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Journal has zero tracked files; keeping journal and blocking writes.";
        return rep;
    }

    bool allMatchNew = true;
    bool allMatchOld = true;
    for (const auto& f : journal.files) {
        const std::string dst = (fs::path(saveRootDir_) / f.logicalName).string();
        if (!fileMatches(dst, true, f.newByteSize, f.newFnv1a64)) allMatchNew = false;
        if (!fileMatches(dst, f.existedBefore, f.oldByteSize, f.oldFnv1a64)) allMatchOld = false;
    }

    const bool committedPhase =
        (journal.phase == TransactionPhase::COMMITTED ||
         journal.phase == TransactionPhase::READ_BACK_VERIFY ||
         journal.phase == TransactionPhase::FINALIZE);

    // Case 1: Fully committed new generation — NEVER roll back blindly!
    if (committedPhase && allMatchNew) {
        removeOnlyTrackedTempFiles(saveRootDir_, journal);
        if (!SaveTransactionManager::writeGenerationFile(saveRootDir_, journal.newGeneration, journal.txId, fault)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Failed writing generation marker during roll-forward; journal preserved.";
            return rep;
        }
        if (fault == FaultInjectionPoint::KILL_MID_RECOVERY) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Fault injected during roll-forward recovery; journal preserved.";
            return rep;
        }
        fs::remove(jPath, ec);
        if (!fsyncDirectory(saveRootDir_, fault)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "fsyncDirectory failed during roll-forward finalize.";
            return rep;
        }
        rep.recoveredCleanly = true;
        rep.rolledForwardCommitted = true;
        rep.journalCleared = true;
        rep.actionSummary = "Verified fully committed generation " + std::to_string(journal.newGeneration) +
                            "; kept new generation and cleared journal.";
        return rep;
    }

    // Case 2: All files still match old generation cleanly (crash before commit rename).
    if (allMatchOld && !committedPhase) {
        removeOnlyTrackedTempFiles(saveRootDir_, journal);
        if (fault == FaultInjectionPoint::KILL_MID_RECOVERY) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Fault injected during pre-commit cleanup; journal preserved.";
            return rep;
        }
        fs::remove(jPath, ec);
        if (!fsyncDirectory(saveRootDir_, fault)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "fsyncDirectory failed during pre-commit journal clear.";
            return rep;
        }
        rep.recoveredCleanly = true;
        rep.rolledBackUncommitted = true;
        rep.journalCleared = true;
        rep.actionSummary = "All files verified at old generation " + std::to_string(journal.oldGeneration) +
                            "; cleaned tracked temp files and cleared journal.";
        return rep;
    }

    // Case 3: Partial/mixed state — MUST restore EVERY file from durable on-disk backup!
    if (journal.snapshotDir.empty() || !fs::exists(journal.snapshotDir, ec)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Mixed save state detected but durable backup directory is missing; journal preserved.";
        rep.diagnostics.push_back({"ERROR", "REC_BACKUP_MISSING", "backup", rep.actionSummary});
        return rep;
    }

    // First verify EVERY required backup file exists and matches old checksum BEFORE touching live saves.
    for (const auto& f : journal.files) {
        if (!f.existedBefore) continue;
        if (f.backupFilename.empty() || !isSafeRelativeSaveFilename(f.backupFilename)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Invalid backupFilename for " + f.logicalName + "; journal preserved.";
            return rep;
        }
        const std::string bakPath = (fs::path(journal.snapshotDir) / f.backupFilename).string();
        if (fault == FaultInjectionPoint::CORRUPT_BACKUP ||
            !fileMatches(bakPath, true, f.oldByteSize, f.oldFnv1a64)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Backup missing or checksum corrupt for " + f.logicalName + "; refusing blind recovery.";
            rep.diagnostics.push_back({"ERROR", "REC_BACKUP_CORRUPT", f.logicalName, rep.actionSummary});
            return rep;
        }
    }

    // Restore every file atomically via temp+sync+rename, or remove newly created files.
    for (size_t i = 0; i < journal.files.size(); ++i) {
        const auto& f = journal.files[i];
        if (fault == FaultInjectionPoint::KILL_MID_RECOVERY && i > 0) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Fault injected mid-recovery; journal and backup preserved for next boot.";
            return rep;
        }
        const std::string dst = (fs::path(saveRootDir_) / f.logicalName).string();
        if (!f.existedBefore) {
            if (fs::exists(dst, ec)) {
                fs::remove(dst, ec);
            }
            continue;
        }
        const std::string bakPath = (fs::path(journal.snapshotDir) / f.backupFilename).string();
        std::vector<uint8_t> bakBytes;
        if (!readFileFully(bakPath, bakBytes)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Failed reading backup for " + f.logicalName + "; journal preserved.";
            return rep;
        }
        const std::string rTmp = dst + ".recover.tmp";
        if (!writeFileFullyWithSync(rTmp, bakBytes, fault)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Failed writing recovery temp file for " + f.logicalName;
            return rep;
        }
        if (::rename(rTmp.c_str(), dst.c_str()) != 0) {
            fs::remove(rTmp, ec);
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Failed renaming restored file for " + f.logicalName;
            return rep;
        }
    }

    if (!fsyncDirectory(saveRootDir_, fault)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "fsyncDirectory failed after restoring backup.";
        return rep;
    }

    // Re-read and verify EVERY single file on disk matches old generation before clearing journal!
    for (const auto& f : journal.files) {
        const std::string dst = (fs::path(saveRootDir_) / f.logicalName).string();
        if (!fileMatches(dst, f.existedBefore, f.oldByteSize, f.oldFnv1a64)) {
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Post-restore verification failed for " + f.logicalName + "; keeping journal.";
            rep.diagnostics.push_back({"ERROR", "REC_VERIFY_FAILED", f.logicalName, rep.actionSummary});
            return rep;
        }
    }

    // Restore generation file to oldGeneration cleanly.
    if (!SaveTransactionManager::writeGenerationFile(saveRootDir_, journal.oldGeneration, "RECOVER_" + journal.txId, fault)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "Failed writing generation marker during rollback; journal preserved.";
        return rep;
    }
    removeOnlyTrackedTempFiles(saveRootDir_, journal);
    fs::remove(jPath, ec);
    if (!fsyncDirectory(saveRootDir_, fault)) {
        rep.recoveryBlockedWrites = true;
        rep.actionSummary = "fsyncDirectory failed after clearing journal post-rollback.";
        return rep;
    }

    rep.recoveredCleanly = true;
    rep.rolledBackUncommitted = true;
    rep.restoredFromBackup = true;
    rep.journalCleared = true;
    rep.actionSummary = "Rolled back mixed state and verified all files at old generation " +
                        std::to_string(journal.oldGeneration) + ".";
    return rep;
}

} // namespace ns3unified
