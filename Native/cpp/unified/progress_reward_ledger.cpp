#include "progress_reward_ledger.hpp"

namespace ns3unified {

void ProgressRewardLedger::clear() {
    entries_.clear();
    conflicts_.clear();
}

bool ProgressRewardLedger::record(const RewardLedgerEntry& entry) {
    if (entry.key.world.empty() || entry.key.characterKey.empty() ||
        entry.key.eventType.empty() || entry.key.stableId.empty()) {
        conflicts_.push_back({
            "ERROR",
            "LEDGER_INVALID_KEY",
            "rewardLedger",
            "Rejected reward ledger entry with empty key component."
        });
        return false;
    }

    auto it = entries_.find(entry.key);
    if (it == entries_.end()) {
        entries_.emplace(entry.key, entry);
        return true;
    }

    // Idempotent if identical claimState
    if (it->second.claimState == entry.claimState) {
        return true;
    }

    // If existing is INVALID or incoming is INVALID, keep INVALID and report
    if (it->second.claimState == RewardClaimState::INVALID ||
        entry.claimState == RewardClaimState::INVALID) {
        it->second.claimState = RewardClaimState::INVALID;
        conflicts_.push_back({
            "ERROR",
            "LEDGER_INVALID_STATE",
            entry.key.stableId,
            "Invalid reward claim state encountered for " + entry.key.eventType + ":" + entry.key.stableId
        });
        return false;
    }

    // Never silently overwrite CLAIMED with NOT_CLAIMED or vice versa!
    if ((it->second.claimState == RewardClaimState::CLAIMED &&
         entry.claimState == RewardClaimState::NOT_CLAIMED) ||
        (it->second.claimState == RewardClaimState::NOT_CLAIMED &&
         entry.claimState == RewardClaimState::CLAIMED)) {
        conflicts_.push_back({
            "CONFLICT",
            "LEDGER_STATE_CONFLICT",
            entry.key.stableId,
            "Contradictory reward claim state for " + entry.key.world + "/" +
            entry.key.eventType + "/" + entry.key.stableId +
            " (existing=" + rewardClaimStateToString(it->second.claimState) +
            ", incoming=" + rewardClaimStateToString(entry.claimState) +
            "). Preserving CLAIMED-safe lock to prevent double-grant."
        });
        // Safe non-duplicating rule: if either evidence claims CLAIMED, never re-grant
        it->second.claimState = RewardClaimState::CLAIMED;
        return false;
    }

    // One side is UNVERIFIED and the other is explicit CLAIMED or NOT_CLAIMED:
    // Keep UNVERIFIED if we are merging uncertain evidence over NOT_CLAIMED,
    // or keep CLAIMED if explicit CLAIMED exists (never downgrade CLAIMED to UNVERIFIED).
    if (it->second.claimState == RewardClaimState::CLAIMED ||
        entry.claimState == RewardClaimState::CLAIMED) {
        it->second.claimState = RewardClaimState::CLAIMED;
        if (entry.claimState == RewardClaimState::CLAIMED && !entry.sourceFlag.empty()) {
            it->second.sourceFlag = entry.sourceFlag;
            it->second.evidenceNote = entry.evidenceNote;
        }
        return true;
    }

    // UNVERIFIED vs NOT_CLAIMED -> remain UNVERIFIED so we never blindly grant
    it->second.claimState = RewardClaimState::UNVERIFIED;
    return true;
}

bool ProgressRewardLedger::contains(const RewardLedgerKey& key) const {
    return entries_.find(key) != entries_.end();
}

RewardClaimState ProgressRewardLedger::stateOf(const RewardLedgerKey& key) const {
    auto it = entries_.find(key);
    if (it == entries_.end()) return RewardClaimState::UNVERIFIED;
    return it->second.claimState;
}

bool ProgressRewardLedger::isClaimed(const RewardLedgerKey& key) const {
    return stateOf(key) == RewardClaimState::CLAIMED;
}

size_t ProgressRewardLedger::claimedCount() const {
    size_t n = 0;
    for (const auto& kv : entries_) {
        if (kv.second.claimState == RewardClaimState::CLAIMED) ++n;
    }
    return n;
}

size_t ProgressRewardLedger::unverifiedCount() const {
    size_t n = 0;
    for (const auto& kv : entries_) {
        if (kv.second.claimState == RewardClaimState::UNVERIFIED) ++n;
    }
    return n;
}

void ProgressRewardLedger::mergeFrom(const ProgressRewardLedger& other) {
    for (const auto& kv : other.entries_) {
        record(kv.second);
    }
}

uint64_t ProgressRewardLedger::deterministicHash() const {
    uint64_t h = 14695981039346656037ULL;
    for (const auto& kv : entries_) {
        h = fnv1a64Update(h, kv.first.world);
        h = fnv1a64Update(h, kv.first.characterKey);
        h = fnv1a64Update(h, kv.first.eventType);
        h = fnv1a64Update(h, kv.first.stableId);
        h = fnv1a64Int(h, static_cast<int64_t>(kv.second.claimState));
        h = fnv1a64Update(h, kv.second.sourceFlag);
    }
    return h;
}

std::string ProgressRewardLedger::toJson() const {
    std::string out = "[";
    bool first = true;
    for (const auto& kv : entries_) {
        if (!first) out += ",";
        const auto& e = kv.second;
        out += "{\"world\":\"" + jsonEscapeProgress(e.key.world) + "\""
             + ",\"characterKey\":\"" + jsonEscapeProgress(e.key.characterKey) + "\""
             + ",\"eventType\":\"" + jsonEscapeProgress(e.key.eventType) + "\""
             + ",\"stableId\":\"" + jsonEscapeProgress(e.key.stableId) + "\""
             + ",\"claimState\":\"" + std::string(rewardClaimStateToString(e.claimState)) + "\""
             + ",\"sourceFlag\":\"" + jsonEscapeProgress(e.sourceFlag) + "\""
             + ",\"evidenceNote\":\"" + jsonEscapeProgress(e.evidenceNote) + "\"}";
        first = false;
    }
    out += "]";
    return out;
}

} // namespace ns3unified
