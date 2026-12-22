#pragma once

#include "fg_types.hpp"
#include "../unified/post_mumutaro_handler.hpp"
#include "../unified/save_transaction_manager.hpp"
#include "../unified/unified_save_types.hpp"
#include <string>

namespace ns3fg {

// Real B3 storage adapter for 4.0F/4.0G.
// Uses ns3unified::SaveTransactionManager directly — NEVER creates a second save system.
class FgStorageAdapter {
public:
    static constexpr const char* FG_STATE_FILENAME = "fg_link_state.json";
    static constexpr const char* HD_SAVE_FILENAME = "expansion_huyet_nguyet.json";

    explicit FgStorageAdapter(const std::string& saveRootDir);

    const std::string& saveRootDir() const { return saveRootDir_; }

    // Commits FgLinkState atomically through B3's 7-phase SaveTransactionManager.
    // ALWAYS checks and returns the real commit result.
    bool commitState(const FgLinkState& state,
                     const std::string& tag,
                     ns3unified::FaultInjectionPoint fault = ns3unified::FaultInjectionPoint::NONE,
                     std::string* outError = nullptr);

    // Loads FgLinkState from disk. Returns false if missing or malformed.
    bool loadRawState(FgLinkState& outState, std::string* outError = nullptr) const;

    // Loads state bound to active B3 journeyId; enforces strict A/B isolation and legacy HD v1-v4 detection.
    bool loadStateForJourney(const std::string& activeJourneyId,
                             FgLinkState& outState,
                             bool& outCreatedFresh,
                             std::string* outError = nullptr) const;

    // Reads authoritative B3 post-Mumutaro verification for the active journey.
    ns3unified::PostMumutaroLoadState queryB3PostMumutaro(const std::string& expectedJourneyId,
                                                          bool map14CenterVerified = false) const;

    // Detects whether a valid legacy HD v1-v4 save exists on disk for compatibility.
    bool detectLegacyHdV1ToV4Save() const;

    // Serialization helpers (strict JSON, no silent corruption).
    static std::string serializeStateJson(const FgLinkState& s);
    static bool deserializeStateJson(const std::string& json, FgLinkState& out, std::string& outErr);

    // Diagnostics counter for tests.
    int32_t commitSuccessCount() const { return commitSuccessCount_; }
    int32_t commitFailCount() const { return commitFailCount_; }

    // Optional scripted fault sequence for deterministic crash/double-failure tests.
    void setNextFaults(const std::vector<ns3unified::FaultInjectionPoint>& faults) {
        scriptedFaults_ = faults;
        faultCursor_ = 0;
    }

private:
    ns3unified::FaultInjectionPoint consumeFault(ns3unified::FaultInjectionPoint explicitFault);

    std::string saveRootDir_;
    int32_t commitSuccessCount_ = 0;
    int32_t commitFailCount_ = 0;
    std::vector<ns3unified::FaultInjectionPoint> scriptedFaults_;
    size_t faultCursor_ = 0;
};

} // namespace ns3fg
