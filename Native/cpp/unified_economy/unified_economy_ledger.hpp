#pragma once

#include "unified_economy_types.hpp"
#include "unified/save_recovery_manager.hpp"
#include "unified/save_transaction_manager.hpp"
#include <string>

namespace ns3economy {

class UnifiedEconomyLedgerStorage {
public:
    static constexpr const char* STATE_FILENAME = "unified_economy_state.json";
    static constexpr const char* ARCHIVE_DIRNAME = "journey_archives";

    explicit UnifiedEconomyLedgerStorage(const std::string& saveRootDir);

    static std::string serializeJson(const UnifiedEconomyState& state);
    static bool parseJson(const std::string& json, UnifiedEconomyState& out, std::string& outErr);

    // Runs B3 SaveRecoveryManager on startup and loads persisted state if clean.
    ns3unified::RecoveryReport recoverAndLoad(UnifiedEconomyState& outState,
                                              bool& outLoaded,
                                              ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // Loads state directly from disk (strictly validates JSON and optional expectedJourneyId).
    bool loadFromDisk(UnifiedEconomyState& outState,
                      std::string& outErr,
                      const std::string& expectedJourneyId = "") const;

    // Atomically commits UnifiedEconomyState via B3 SaveTransactionManager (reuses B3 journal,
    // generation counter, lockfile, and snapshot backups — zero competing save system).
    ns3unified::TransactionResult commitAtomic(const UnifiedEconomyState& nextState,
                                               const std::string& txId,
                                               const std::vector<ns3unified::SaveFilePayload>& extraFiles = {},
                                               ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    // Archives a journey's economy state safely so New Game B does not overwrite or inherit A's data.
    bool archiveJourneyState(const std::string& journeyId,
                             const UnifiedEconomyState& state,
                             std::string& outErr) const;

    // Restores an archived journey's economy state atomically via B3 SaveTransactionManager.
    bool restoreArchivedJourneyState(const std::string& journeyId,
                                     const std::string& txId,
                                     UnifiedEconomyState& outRestored,
                                     std::string& outErr,
                                     ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE);

    std::string statePath() const;
    std::string archivePathFor(const std::string& journeyId) const;
    const std::string& saveRootDir() const { return saveRootDir_; }

private:
    std::string saveRootDir_;
    ns3unified::SaveTransactionManager txMgr_;
    ns3unified::SaveRecoveryManager recoveryMgr_;
};

} // namespace ns3economy
