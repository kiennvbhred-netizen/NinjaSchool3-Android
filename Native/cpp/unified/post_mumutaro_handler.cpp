#include "post_mumutaro_handler.hpp"
#include "save_transaction_manager.hpp"

#include <filesystem>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace ns3unified {

namespace {

struct JourneyCompletionRecord {
    std::string journeyId;
    PostMumutaroEvidence ev;
    bool endingSeen = false;
    std::string evidenceSource = "FN302_MUMUTARO_VICTORY_TX";
};

std::string serializeSingleRecordJson(const JourneyCompletionRecord& rec) {
    std::ostringstream oss;
    oss << "{"
        << "\"schemaVersion\":1"
        << ",\"journeyId\":\"" << jsonEscape(rec.journeyId) << "\""
        << ",\"mumutaroDefeated\":" << (rec.ev.mumutaroDefeated ? "true" : "false")
        << ",\"baseGameCompleted\":" << (rec.ev.baseGameCompleted ? "true" : "false")
        << ",\"endingSeen\":" << (rec.endingSeen ? "true" : "false")
        << ",\"creditsCompleted\":" << (rec.ev.creditsCompleted ? "true" : "false")
        << ",\"completionRewardState\":\"" << jsonEscape(rec.ev.completionRewardState) << "\""
        << ",\"completionTransactionId\":\"" << jsonEscape(rec.ev.completionTransactionId) << "\""
        << ",\"map14PositionVerifiedOnDevice\":" << (rec.ev.map14PositionVerifiedOnDevice ? "true" : "false")
        << ",\"safeMapId\":" << rec.ev.safeRespawnMapId
        << ",\"safeX\":" << rec.ev.safeRespawnX
        << ",\"safeY\":" << rec.ev.safeRespawnY
        << ",\"evidenceSource\":\"" << jsonEscape(rec.evidenceSource) << "\""
        << "}";
    return oss.str();
}

std::string serializePostMumutaroMultiJson(const JourneyCompletionRecord& activeRec,
                                           const std::vector<JourneyCompletionRecord>& allRecords) {
    std::ostringstream oss;
    oss << "{"
        << "\"schemaVersion\":2"
        << ",\"journeyId\":\"" << jsonEscape(activeRec.journeyId) << "\""
        << ",\"mumutaroDefeated\":" << (activeRec.ev.mumutaroDefeated ? "true" : "false")
        << ",\"baseGameCompleted\":" << (activeRec.ev.baseGameCompleted ? "true" : "false")
        << ",\"endingSeen\":" << (activeRec.endingSeen ? "true" : "false")
        << ",\"creditsCompleted\":" << (activeRec.ev.creditsCompleted ? "true" : "false")
        << ",\"completionRewardState\":\"" << jsonEscape(activeRec.ev.completionRewardState) << "\""
        << ",\"completionTransactionId\":\"" << jsonEscape(activeRec.ev.completionTransactionId) << "\""
        << ",\"map14PositionVerifiedOnDevice\":" << (activeRec.ev.map14PositionVerifiedOnDevice ? "true" : "false")
        << ",\"safeMapId\":" << activeRec.ev.safeRespawnMapId
        << ",\"safeX\":" << activeRec.ev.safeRespawnX
        << ",\"safeY\":" << activeRec.ev.safeRespawnY
        << ",\"evidenceSource\":\"" << jsonEscape(activeRec.evidenceSource) << "\""
        << ",\"journeys\":[";
    for (size_t i = 0; i < allRecords.size(); ++i) {
        if (i > 0) oss << ",";
        oss << serializeSingleRecordJson(allRecords[i]);
    }
    oss << "]}";
    return oss.str();
}

bool parseSingleRecordJson(const std::string& json, JourneyCompletionRecord& out) {
    std::string err;
    if (!isValidJsonObject(json, err)) return false;
    bool defeated = false;
    if (!jsonExtractBool(json, "mumutaroDefeated", defeated)) return false;
    out = JourneyCompletionRecord{};
    out.ev.mumutaroDefeated = defeated;
    jsonExtractBool(json, "baseGameCompleted", out.ev.baseGameCompleted);
    jsonExtractBool(json, "creditsCompleted", out.ev.creditsCompleted);
    jsonExtractBool(json, "map14PositionVerifiedOnDevice", out.ev.map14PositionVerifiedOnDevice);
    jsonExtractString(json, "completionRewardState", out.ev.completionRewardState);
    jsonExtractString(json, "completionTransactionId", out.ev.completionTransactionId);
    jsonExtractString(json, "journeyId", out.journeyId);
    jsonExtractString(json, "evidenceSource", out.evidenceSource);
    out.endingSeen = false;
    jsonExtractBool(json, "endingSeen", out.endingSeen);
    int64_t tmp = 0;
    if (jsonExtractInt64(json, "safeMapId", tmp)) out.ev.safeRespawnMapId = static_cast<int32_t>(tmp);
    if (jsonExtractInt64(json, "safeX", tmp)) out.ev.safeRespawnX = static_cast<int32_t>(tmp);
    if (jsonExtractInt64(json, "safeY", tmp)) out.ev.safeRespawnY = static_cast<int32_t>(tmp);
    return true;
}

bool parseAllJourneyRecords(const std::string& json, std::vector<JourneyCompletionRecord>& outRecords) {
    outRecords.clear();
    std::string err;
    if (!isValidJsonObject(json, err)) return false;

    const std::string key = "\"journeys\"";
    size_t pos = json.find(key);
    if (pos != std::string::npos) {
        size_t arrStart = json.find('[', pos + key.size());
        if (arrStart != std::string::npos) {
            size_t i = arrStart + 1;
            const size_t n = json.size();
            while (i < n) {
                while (i < n && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r' || json[i] == ',')) {
                    ++i;
                }
                if (i >= n || json[i] == ']') break;
                if (json[i] != '{') break;
                const size_t objStart = i;
                int depth = 0;
                bool inStr = false;
                bool esc = false;
                for (; i < n; ++i) {
                    const char ch = json[i];
                    if (inStr) {
                        if (esc) {
                            esc = false;
                        } else if (ch == '\\') {
                            esc = true;
                        } else if (ch == '"') {
                            inStr = false;
                        }
                    } else {
                        if (ch == '"') {
                            inStr = true;
                        } else if (ch == '{') {
                            ++depth;
                        } else if (ch == '}') {
                            --depth;
                            if (depth == 0) {
                                ++i;
                                break;
                            }
                        }
                    }
                }
                if (depth != 0) return false;
                JourneyCompletionRecord rec;
                if (parseSingleRecordJson(json.substr(objStart, i - objStart), rec)) {
                    outRecords.push_back(rec);
                }
            }
            if (!outRecords.empty()) return true;
        }
    }

    // Legacy single-record file fallback
    JourneyCompletionRecord single;
    if (!parseSingleRecordJson(json, single)) return false;
    outRecords.push_back(single);
    return true;
}

} // namespace

bool PostMumutaroCompletionHandler::shouldBlockMumutaroDelete(const std::string& recordStoreName,
                                                              bool inMumutaroEndFlow) {
    if (!g_unified_journey_enabled || !inMumutaroEndFlow) return false;
    return (recordStoreName == DELETE_SAVED_NAME || recordStoreName == DELETE_NINJASAVE_NAME);
}

MumutaroCompletionOutcome PostMumutaroCompletionHandler::handleVictory(
    const std::string& saveRootDir,
    const std::string& journeyId,
    const std::string& txId,
    bool map14CenterVerifiedOnDevice,
    const PostMumutaroEvidence* existingEvidence,
    FaultInjectionPoint fault,
    bool explicitEndingSeen,
    bool explicitCreditsCompleted,
    bool explicitRewardClaimed) {
    MumutaroCompletionOutcome out;
    if (!g_unified_journey_enabled) {
        out.handledByUnifiedJourney = false;
        out.blockEndFlowDeletes = false;
        return out;
    }

    out.handledByUnifiedJourney = true;
    out.blockEndFlowDeletes = true;
    out.preservedExistingBackup = true;

    if (saveRootDir.empty()) {
        out.commitVerified = false;
        out.errorMessage = "Empty saveRootDir; refusing to write post-Mumutaro state.";
        return out;
    }

    if (isRecoveryWritesBlockedForDir(saveRootDir)) {
        out.commitVerified = false;
        out.errorMessage = "Blocked post-Mumutaro commit: startup recovery failed for save directory.";
        return out;
    }

    // Never allow an empty journeyId! Resolve verified active journey if caller passed "".
    std::string effectiveJourneyId = journeyId.empty()
                                         ? resolveOrCreateActiveJourneyId(saveRootDir)
                                         : journeyId;
    if (effectiveJourneyId.empty()) {
        out.commitVerified = false;
        out.errorMessage = "Empty journeyId; refusing to write unisolated post-Mumutaro state.";
        return out;
    }

    // Load all existing per-journey records so previous heroes' clears are ALWAYS preserved.
    std::vector<JourneyCompletionRecord> allRecords;
    const std::string statePath = (fs::path(saveRootDir) / STATE_FILENAME).string();
    {
        std::vector<uint8_t> raw;
        if (readFileFully(statePath, raw)) {
            std::string text(raw.begin(), raw.end());
            parseAllJourneyRecords(text, allRecords);
        }
    }

    size_t existingIdx = allRecords.size();
    for (size_t i = 0; i < allRecords.size(); ++i) {
        if (!allRecords[i].journeyId.empty() && allRecords[i].journeyId == effectiveJourneyId) {
            existingIdx = i;
            break;
        }
    }

    PostMumutaroEvidence ev;
    bool endingSeen = false;
    bool hasDiskRecord = false;
    if (existingEvidence != nullptr && existingEvidence->mumutaroDefeated) {
        ev = *existingEvidence;
        if (existingIdx < allRecords.size()) {
            endingSeen = allRecords[existingIdx].endingSeen;
        }
        hasDiskRecord = !ev.completionTransactionId.empty();
    } else if (existingIdx < allRecords.size() && allRecords[existingIdx].ev.mumutaroDefeated) {
        ev = allRecords[existingIdx].ev;
        endingSeen = allRecords[existingIdx].endingSeen;
        hasDiskRecord = !ev.completionTransactionId.empty();
    }

    const bool nextEndingSeen = endingSeen || explicitEndingSeen;
    const bool nextCreditsCompleted = ev.creditsCompleted || explicitCreditsCompleted;
    const std::string nextRewardState = explicitRewardClaimed
                                            ? "CLAIMED"
                                            : (ev.completionRewardState == "CLAIMED" ? "CLAIMED" : "UNVERIFIED");
    const bool nextMap14 = ev.map14PositionVerifiedOnDevice || map14CenterVerifiedOnDevice;

    SaveTransactionManager txMgr(saveRootDir);
    uint64_t liveGen = 0;
    std::string genErr;
    if (!txMgr.readLiveGenerationFromDiskStrict(liveGen, genErr)) {
        out.commitVerified = false;
        out.errorMessage = genErr;
        return out;
    }

    // Strict idempotency: if ALREADY recorded for THIS journeyId with identical flags and no fault
    // injected, DO NOT create a new transaction (keeps MUMUTARO_VICTORY_G1 forever!).
    const bool unchanged =
        hasDiskRecord &&
        ev.baseGameCompleted &&
        ev.mumutaroDefeated &&
        (nextEndingSeen == endingSeen) &&
        (nextCreditsCompleted == ev.creditsCompleted) &&
        (nextRewardState == ev.completionRewardState) &&
        (nextMap14 == ev.map14PositionVerifiedOnDevice) &&
        (fault == FaultInjectionPoint::NONE);

    if (unchanged) {
        out.evidence = ev;
        out.commitVerified = true;
        out.reusedExistingRecord = true;
        out.committedGeneration = liveGen;
        out.preventRespawn = true;
        out.preventEndingReplay = endingSeen;
        out.preventDuplicateReward = (ev.completionRewardState == "CLAIMED");
        return out;
    }

    ev.mumutaroDefeated = true;
    ev.baseGameCompleted = true;
    endingSeen = nextEndingSeen;
    ev.creditsCompleted = nextCreditsCompleted;
    ev.completionRewardState = nextRewardState;
    ev.map14PositionVerifiedOnDevice = nextMap14;

    if (nextMap14) {
        ev.safeRespawnMapId = 14;
        ev.safeRespawnX = CANDIDATE_CENTER_X; // (360, 408) — never (96, 408)
        ev.safeRespawnY = CANDIDATE_CENTER_Y;
    } else {
        ev.safeRespawnMapId = VERIFIED_FALLBACK_MAP_ID; // Map 13
        ev.safeRespawnX = VERIFIED_FALLBACK_X;          // 120
        ev.safeRespawnY = VERIFIED_FALLBACK_Y;          // 528
    }

    const uint64_t nextGen = liveGen + 1;
    std::string txIdForWrite = txId.empty() ? ("MUMUTARO_VICTORY_G" + std::to_string(nextGen)) : txId;
    if (!isSafeRelativeSaveFilename(txIdForWrite)) {
        txIdForWrite = "MUMUTARO_VICTORY_G" + std::to_string(nextGen);
    }
    if (!hasDiskRecord) {
        ev.completionTransactionId = txIdForWrite;
    }

    JourneyCompletionRecord updatedRec;
    updatedRec.journeyId = effectiveJourneyId;
    updatedRec.ev = ev;
    updatedRec.endingSeen = endingSeen;
    updatedRec.evidenceSource = "FN302_MUMUTARO_VICTORY_TX";

    if (existingIdx < allRecords.size()) {
        allRecords[existingIdx] = updatedRec;
    } else {
        allRecords.push_back(updatedRec);
    }

    const std::string jsonStr = serializePostMumutaroMultiJson(updatedRec, allRecords);
    SaveFilePayload statePayload;
    statePayload.logicalName = STATE_FILENAME;
    statePayload.data.assign(jsonStr.begin(), jsonStr.end());
    statePayload.byteSize = statePayload.data.size();
    statePayload.fnv1a64 = computeBytesFnv1a64(statePayload.data);

    TransactionRequest req;
    req.txId = txIdForWrite;
    req.expectedCurrentGeneration = liveGen;
    req.nextGeneration = nextGen;
    req.files.push_back(statePayload);
    req.fault = fault;

    const TransactionResult txRes = txMgr.execute(req, liveGen);
    if (!txRes.success) {
        out.evidence = ev;
        out.commitVerified = false;
        out.errorMessage = txRes.errorMessage;
        return out;
    }

    out.evidence = ev;
    out.commitVerified = true;
    out.committedGeneration = txRes.committedGeneration;
    out.preventRespawn = true;
    out.preventEndingReplay = endingSeen;
    out.preventDuplicateReward = (ev.completionRewardState == "CLAIMED");
    return out;
}

PostMumutaroLoadState PostMumutaroCompletionHandler::loadPostMumutaroState(
    const std::string& saveRootDir,
    bool map14CenterVerifiedOnDevice,
    const std::string& expectedJourneyId) {
    PostMumutaroLoadState st;
    if (saveRootDir.empty()) return st;
    const std::string path = (fs::path(saveRootDir) / STATE_FILENAME).string();
    std::vector<uint8_t> raw;
    if (!readFileFully(path, raw)) return st;

    std::string text(raw.begin(), raw.end());
    std::vector<JourneyCompletionRecord> records;
    if (!parseAllJourneyRecords(text, records) || records.empty()) return st;

    // Resolve target journeyId: explicit caller arg > bound/persisted active journey > single non-empty record.
    // NEVER treat an empty saved journeyId as a wildcard matching every journey!
    std::string targetJourneyId = expectedJourneyId;
    if (targetJourneyId.empty()) {
        targetJourneyId = getBoundActiveJourneyIdForDir(saveRootDir);
    }
    if (targetJourneyId.empty() && !records.back().journeyId.empty()) {
        targetJourneyId = records.back().journeyId;
    }

    if (targetJourneyId.empty()) {
        st.rejectedDifferentJourney = true;
        return st;
    }

    const JourneyCompletionRecord* matched = nullptr;
    for (const auto& rec : records) {
        if (!rec.journeyId.empty() && rec.journeyId == targetJourneyId) {
            matched = &rec;
            break;
        }
    }

    if (matched == nullptr) {
        // Another journey's completion exists on disk (or legacy untagged empty journeyId) — strictly isolated!
        st.rejectedDifferentJourney = true;
        return st;
    }

    const PostMumutaroEvidence& ev = matched->ev;
    st.found = true;
    st.journeyId = matched->journeyId;
    st.evidence = ev;
    st.baseGameCompleted = ev.baseGameCompleted && ev.mumutaroDefeated;
    st.mumutaroDefeated = ev.mumutaroDefeated;
    st.endingSeen = matched->endingSeen;
    st.creditsCompleted = ev.creditsCompleted;
    st.rewardClaimed = (ev.completionRewardState == "CLAIMED");
    st.shouldBlockMumutaroRespawn = ev.mumutaroDefeated;
    st.shouldBlockEndingReplay = matched->endingSeen;
    st.shouldBlockDuplicateReward = st.rewardClaimed;
    st.shouldBlockQuestRollback = ev.mumutaroDefeated;

    const bool canUseMap14 = ev.mumutaroDefeated && (map14CenterVerifiedOnDevice || ev.map14PositionVerifiedOnDevice) &&
                             !(ev.safeRespawnX == UNSAFE_SPIKE_X && ev.safeRespawnY == UNSAFE_SPIKE_Y);
    if (canUseMap14) {
        st.spawnMapId = 14;
        st.spawnX = CANDIDATE_CENTER_X;
        st.spawnY = CANDIDATE_CENTER_Y;
    } else {
        st.spawnMapId = VERIFIED_FALLBACK_MAP_ID;
        st.spawnX = VERIFIED_FALLBACK_X;
        st.spawnY = VERIFIED_FALLBACK_Y;
    }
    return st;
}

MumutaroCompletionOutcome PostMumutaroCompletionHandler::onNativeMumutaroVictory(
    const std::string& saveRootDir,
    bool map14CenterVerifiedOnDevice) {
    const std::string activeId = resolveOrCreateActiveJourneyId(saveRootDir);
    return handleVictory(saveRootDir, activeId, "", map14CenterVerifiedOnDevice,
                         nullptr, FaultInjectionPoint::NONE,
                         false, false, false);
}

MumutaroCompletionOutcome PostMumutaroCompletionHandler::onNativeMumutaroVictoryBound(
    bool map14CenterVerifiedOnDevice) {
    const std::string bound = getBoundAndroidSaveRootDir();
    if (bound.empty() || bound[0] != '/') {
        MumutaroCompletionOutcome out;
        out.handledByUnifiedJourney = g_unified_journey_enabled;
        out.blockEndFlowDeletes = g_unified_journey_enabled;
        out.commitVerified = false;
        out.errorMessage = "Android save root dir not bound; refusing to write to working directory.";
        return out;
    }
    const std::string activeId = resolveOrCreateActiveJourneyId(bound);
    return handleVictory(bound, activeId, "", map14CenterVerifiedOnDevice,
                         nullptr, FaultInjectionPoint::NONE,
                         false, false, false);
}

} // namespace ns3unified
