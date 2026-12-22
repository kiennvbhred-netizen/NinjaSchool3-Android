#pragma once

#include "save_snapshot_manager.hpp"
#include "unified_save_types.hpp"
#include <string>
#include <vector>

namespace ns3unified {

struct RecoveryReport {
    bool recoveryNeeded = false;
    bool recoveredCleanly = true;
    bool rolledForwardCommitted = false;
    bool rolledBackUncommitted = false;
    bool restoredFromBackup = false;
    bool journalCleared = false;
    bool recoveryBlockedWrites = false;
    std::string actionSummary;
    std::vector<ProgressDiagnostic> diagnostics;
};

class SaveRecoveryManager {
public:
    explicit SaveRecoveryManager(const std::string& saveRootDir);

    // Discovers unified_save_journal.json AND durable backup manifests on disk.
    // Works across completely fresh OS processes with ZERO RAM state.
    RecoveryReport recoverOnStartup(const std::vector<SnapshotManifest>& knownValidBackupsNewestFirst = {},
                                    FaultInjectionPoint fault = FaultInjectionPoint::NONE);

private:
    std::string saveRootDir_;
    SaveSnapshotManager snapshotMgr_;
};

} // namespace ns3unified
