#pragma once

#include "unified_save_types.hpp"
#include <map>
#include <string>
#include <vector>

namespace ns3unified {

// Idempotent, transaction-tagged resource sync ledger.
// Strictly forbids summing two balances, blind max(), or timestamp-only conflict resolution.
class ResourceSyncLedger {
public:
    enum class RecordResult {
        APPLIED,
        IDEMPOTENT_DUPLICATE,
        CONFLICT_PRESERVED_BOTH,
        REJECTED_INVALID
    };

    RecordResult record(const ResourceSyncEntry& entry);
    bool hasTxId(const std::string& txId) const;
    size_t appliedCount() const { return entriesByTxId_.size(); }
    size_t conflictCount() const { return conflicts_.size(); }
    const std::vector<ProgressDiagnostic>& conflicts() const { return conflicts_; }
    const std::map<std::string, ResourceSyncEntry>& entries() const { return entriesByTxId_; }

    // Safe non-duplicating comparison of two numeric balances (money, exp, potions, blood stones).
    // If equal -> no conflict. If different -> NEVER sum, NEVER take max(); preserve both & report CONFLICT.
    static bool reconcileBalanceField(const std::string& fieldName,
                                      int64_t origVal,
                                      int64_t expVal,
                                      std::vector<ProgressDiagnostic>& outDiags);

    std::string toJson() const;

private:
    std::map<std::string, ResourceSyncEntry> entriesByTxId_;
    std::vector<ProgressDiagnostic> conflicts_;
};

} // namespace ns3unified
