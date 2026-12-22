#pragma once

#include "save_snapshot_manager.hpp"
#include "unified_save_types.hpp"
#include <mutex>
#include <string>
#include <vector>

namespace ns3unified {

struct TransactionRequest {
    std::string txId;
    uint64_t expectedCurrentGeneration = 0;
    uint64_t nextGeneration = 1;
    std::vector<SaveFilePayload> files;
    FaultInjectionPoint fault = FaultInjectionPoint::NONE;
};

struct TransactionResult {
    bool success = false;
    bool rolledBack = false;
    bool journalCleared = false;
    bool rejectedStaleGeneration = false;
    bool rejectedConcurrentAutosave = false;
    TransactionPhase finalPhase = TransactionPhase::IDLE;
    uint64_t committedGeneration = 0;
    SnapshotManifest snapshot;
    std::string errorMessage;
};

struct JournalFileEntry {
    std::string logicalName;
    bool existedBefore = false;
    uint64_t oldByteSize = 0;
    uint64_t oldFnv1a64 = 0;
    uint64_t newByteSize = 0;
    uint64_t newFnv1a64 = 0;
    std::string backupFilename;
    std::string tempFilename;
};

struct TransactionJournal {
    int32_t schemaVersion = 2;
    std::string txId;
    uint64_t oldGeneration = 0;
    uint64_t newGeneration = 0;
    TransactionPhase phase = TransactionPhase::IDLE;
    std::string snapshotDir;
    std::vector<JournalFileEntry> files;

    std::string serializeJson() const;
    static bool parseJson(const std::string& json, TransactionJournal& out, std::string& err);
};

class SaveTransactionManager {
public:
    static constexpr const char* JOURNAL_FILENAME = "unified_save_journal.json";
    static constexpr const char* GENERATION_FILENAME = "unified_generation.json";
    static constexpr const char* LOCK_FILENAME = ".unified_write.lock";

    explicit SaveTransactionManager(const std::string& saveRootDir);
    ~SaveTransactionManager();

    // Reads authoritative committed generation from disk (0 if never written).
    uint64_t readLiveGenerationFromDisk() const;
    bool readLiveGenerationFromDiskStrict(uint64_t& outGen, std::string& outErr) const;

    // Executes the strict 7-phase atomic multi-file protocol with cross-instance
    // and cross-process locking, durable journal, fsync(file+dir), and validation.
    TransactionResult execute(const TransactionRequest& req, uint64_t liveCurrentGenerationHint);

    std::string journalPath() const;
    std::string generationPath() const;
    std::string lockPath() const;
    std::string tempPathFor(const std::string& logicalName, uint64_t generation) const;

    bool tryAcquireAutosaveLock();
    void releaseAutosaveLock();

    // Public helper for recovery & tests
    static bool writeJournalFile(const std::string& saveRootDir,
                                 const TransactionJournal& journal,
                                 FaultInjectionPoint fault = FaultInjectionPoint::NONE);
    static bool writeGenerationFile(const std::string& saveRootDir,
                                    uint64_t generation,
                                    const std::string& txId,
                                    FaultInjectionPoint fault = FaultInjectionPoint::NONE);

private:
    std::string saveRootDir_;
    std::string canonicalDir_;
    SaveSnapshotManager snapshotMgr_;
    int lockFd_ = -1;
    bool holdsLock_ = false;
};

} // namespace ns3unified
