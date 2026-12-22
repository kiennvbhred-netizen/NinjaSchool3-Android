#include "resource_sync_ledger.hpp"

namespace ns3unified {

ResourceSyncLedger::RecordResult ResourceSyncLedger::record(const ResourceSyncEntry& entry) {
    if (entry.txId.empty() || entry.resourceKey.empty() || entry.sourceWorld.empty() || !entry.verified) {
        conflicts_.push_back({
            "ERROR",
            "RES_SYNC_INVALID_ENTRY",
            entry.resourceKey,
            "Rejected unverified or incomplete resource sync entry."
        });
        return RecordResult::REJECTED_INVALID;
    }

    auto it = entriesByTxId_.find(entry.txId);
    if (it != entriesByTxId_.end()) {
        const auto& prev = it->second;
        if (prev.resourceKey == entry.resourceKey &&
            prev.sourceWorld == entry.sourceWorld &&
            prev.deltaOrValue == entry.deltaOrValue &&
            prev.isAbsoluteSnapshot == entry.isAbsoluteSnapshot) {
            return RecordResult::IDEMPOTENT_DUPLICATE;
        }
        conflicts_.push_back({
            "CONFLICT",
            "RES_SYNC_TX_ID_COLLISION",
            entry.txId,
            "Transaction ID reused with conflicting payload; preserving both and blocking overwrite."
        });
        return RecordResult::CONFLICT_PRESERVED_BOTH;
    }

    entriesByTxId_.emplace(entry.txId, entry);
    return RecordResult::APPLIED;
}

bool ResourceSyncLedger::hasTxId(const std::string& txId) const {
    return entriesByTxId_.find(txId) != entriesByTxId_.end();
}

bool ResourceSyncLedger::reconcileBalanceField(const std::string& fieldName,
                                               int64_t origVal,
                                               int64_t expVal,
                                               std::vector<ProgressDiagnostic>& outDiags) {
    if (origVal == expVal) {
        return true;
    }
    outDiags.push_back({
        "CONFLICT",
        "RES_SYNC_BALANCE_MISMATCH",
        fieldName,
        "Balance mismatch for '" + fieldName + "' (orig=" + std::to_string(origVal) +
        ", hd=" + std::to_string(expVal) + "). NEVER summing or taking max(); preserving both."
    });
    return false;
}

std::string ResourceSyncLedger::toJson() const {
    std::string out = "[";
    bool first = true;
    for (const auto& kv : entriesByTxId_) {
        if (!first) out += ",";
        const auto& e = kv.second;
        out += "{\"txId\":\"" + jsonEscapeProgress(e.txId) + "\""
             + ",\"resourceKey\":\"" + jsonEscapeProgress(e.resourceKey) + "\""
             + ",\"sourceWorld\":\"" + jsonEscapeProgress(e.sourceWorld) + "\""
             + ",\"deltaOrValue\":" + std::to_string(e.deltaOrValue)
             + ",\"isAbsoluteSnapshot\":" + std::string(e.isAbsoluteSnapshot ? "true" : "false")
             + ",\"verified\":" + std::string(e.verified ? "true" : "false") + "}";
        first = false;
    }
    out += "]";
    return out;
}

} // namespace ns3unified
