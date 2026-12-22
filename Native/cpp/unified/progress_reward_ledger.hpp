#pragma once

#include "progress_types.hpp"
#include <map>
#include <string>
#include <vector>

namespace ns3unified {

// Deterministic, read-only, idempotent Reward Ledger for 4.0B2.
// Keyed strictly by (world, characterKey, eventType, stableId).
// Guarantees:
// 1. Boss defeated != reward claimed (separate flags; missing reward evidence -> UNVERIFIED).
// 2. Never auto-grants rewards, never duplicates items/xu/EXP/quest-items.
// 3. Re-running 1,000+ times produces bit-for-bit identical ledger state and hash.
class ProgressRewardLedger {
public:
    void clear();

    // Records or idempotently merges a single reward evidence entry.
    // Returns false if a contradictory state conflict was detected (which is also recorded).
    bool record(const RewardLedgerEntry& entry);

    bool contains(const RewardLedgerKey& key) const;
    RewardClaimState stateOf(const RewardLedgerKey& key) const;
    bool isClaimed(const RewardLedgerKey& key) const;

    size_t size() const { return entries_.size(); }
    size_t claimedCount() const;
    size_t unverifiedCount() const;
    size_t conflictCount() const { return conflicts_.size(); }

    const std::map<RewardLedgerKey, RewardLedgerEntry>& entries() const { return entries_; }
    const std::vector<ProgressDiagnostic>& conflicts() const { return conflicts_; }

    // Idempotent merge of another ledger into this ledger.
    void mergeFrom(const ProgressRewardLedger& other);

    uint64_t deterministicHash() const;
    std::string toJson() const;

private:
    std::map<RewardLedgerKey, RewardLedgerEntry> entries_;
    std::vector<ProgressDiagnostic> conflicts_;
};

} // namespace ns3unified
