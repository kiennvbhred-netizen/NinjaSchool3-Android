#pragma once
#include "unified_persistence_bridge.hpp"
#include <functional>
#include <string>

namespace ns3 {
namespace combat {

/**
 * 4.0CDE Fix4 — Decoupled 4.0B3 Persistence Adapter (Header-only, zero compile dependency on B3).
 *
 * When integrating with 4.0B3's UnifiedSaveCoordinator, instantiate B3TransactionalPersistenceAdapter
 * with callbacks bound to B3's verified journeyId, recovery status, and atomic commit pipeline:
 *   - Refuses reads/writes whenever B3 identity is unverified or recovery is locked.
 *   - Never modifies base RMS files or invents synthetic journeyIds.
 *   - Rollbacks / rejects rewards whenever B3 transaction commit fails.
 */
class B3TransactionalPersistenceAdapter : public IUnifiedPersistenceBridge {
public:
    using ReadFn = std::function<bool(const std::string& journeyId, std::string& outPayload)>;
    using CommitFn = std::function<bool(const std::string& journeyId, const std::string& payload)>;
    using GateFn = std::function<bool()>;

    B3TransactionalPersistenceAdapter(ReadFn readFn, CommitFn commitFn, GateFn gateFn)
        : readFn_(std::move(readFn)),
          commitFn_(std::move(commitFn)),
          gateFn_(std::move(gateFn)) {}

    bool isDurable() const override {
        return static_cast<bool>(readFn_) && static_cast<bool>(commitFn_) && (!gateFn_ || gateFn_());
    }

    bool isWritePermitted() const override {
        return isDurable();
    }

    std::string serializeBlob(const UnifiedCombatSaveBlob& blob) const override {
        return codec_.serializeBlob(blob);
    }

    bool deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const override {
        return codec_.deserializeBlob(data, outBlob);
    }

    bool loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) override {
        if (!isDurable() || journeyId.empty()) return false;
        std::string raw;
        if (!readFn_(journeyId, raw)) return false;
        UnifiedCombatSaveBlob parsed;
        if (!codec_.deserializeBlob(raw, parsed)) return false;
        if (parsed.journeyId != journeyId) return false;
        outBlob = parsed;
        return true;
    }

    bool saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) override {
        if (!isDurable() || journeyId.empty()) return false;
        UnifiedCombatSaveBlob copy = blob;
        copy.schemaVersion = 2;
        copy.journeyId = journeyId;
        const std::string payload = codec_.serializeBlob(copy);
        return commitFn_(journeyId, payload);
    }

private:
    ReadFn readFn_;
    CommitFn commitFn_;
    GateFn gateFn_;
    InMemoryPersistenceBridge codec_;
};

} // namespace combat
} // namespace ns3
