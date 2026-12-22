#include "unified_save_coordinator.hpp"
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <map>

namespace ns3unified {

namespace {

enum class StrictJsonType {
    J_NULL,
    J_BOOL,
    J_INT,
    J_DOUBLE,
    J_STRING,
    J_ARRAY,
    J_OBJECT
};

struct StrictJsonValue {
    StrictJsonType type = StrictJsonType::J_NULL;
    bool boolVal = false;
    int64_t intVal = 0;
    std::string strVal;
    std::map<std::string, StrictJsonValue> objVal;
};

class StrictJsonParser {
public:
    explicit StrictJsonParser(const std::string& s) : s_(s) {}

    bool parseRootObject(StrictJsonValue& out, std::string& err) {
        skipWs();
        if (!parseObject(out, err, 0)) return false;
        skipWs();
        if (pos_ != s_.size()) {
            err = "Trailing characters after JSON root object.";
            return false;
        }
        return true;
    }

private:
    static constexpr int MAX_DEPTH = 32;
    const std::string& s_;
    size_t pos_ = 0;

    void skipWs() {
        while (pos_ < s_.size() &&
               (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n')) {
            ++pos_;
        }
    }

    bool parseString(std::string& out, std::string& err) {
        if (pos_ >= s_.size() || s_[pos_] != '"') {
            err = "Expected string quote.";
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) {
                err = "Unescaped control char in JSON string.";
                return false;
            }
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    err = "Unterminated escape in JSON string.";
                    return false;
                }
                char e = s_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u':
                        if (pos_ + 4 > s_.size()) {
                            err = "Incomplete unicode escape.";
                            return false;
                        }
                        for (int i = 0; i < 4; ++i) {
                            if (!std::isxdigit(static_cast<unsigned char>(s_[pos_ + i]))) {
                                err = "Invalid hex in unicode escape.";
                                return false;
                            }
                        }
                        pos_ += 4;
                        out.push_back('?');
                        break;
                    default:
                        err = "Invalid escape sequence.";
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated JSON string.";
        return false;
    }

    bool parseNumber(StrictJsonValue& out, std::string& err) {
        const size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            err = "Invalid JSON number.";
            return false;
        }
        if (s_[pos_] == '0') {
            ++pos_;
            if (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                err = "Leading zero in JSON number.";
                return false;
            }
        } else {
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        bool isFloat = false;
        if (pos_ < s_.size() && s_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                err = "Missing fractional digits in JSON number.";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                err = "Missing exponent digits in JSON number.";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        const std::string token = s_.substr(start, pos_ - start);
        if (isFloat) {
            out.type = StrictJsonType::J_DOUBLE;
            return true;
        }
        char* endPtr = nullptr;
        errno = 0;
        const long long v = std::strtoll(token.c_str(), &endPtr, 10);
        if (errno != 0 || endPtr != token.c_str() + token.size()) {
            err = "Integer overflow in JSON number.";
            return false;
        }
        out.type = StrictJsonType::J_INT;
        out.intVal = static_cast<int64_t>(v);
        return true;
    }

    bool parseValue(StrictJsonValue& out, std::string& err, int depth) {
        if (depth > MAX_DEPTH) {
            err = "JSON nesting depth exceeded.";
            return false;
        }
        skipWs();
        if (pos_ >= s_.size()) {
            err = "Unexpected end of JSON.";
            return false;
        }
        char c = s_[pos_];
        if (c == '{') return parseObject(out, err, depth + 1);
        if (c == '[') return parseArray(out, err, depth + 1);
        if (c == '"') {
            out.type = StrictJsonType::J_STRING;
            return parseString(out.strVal, err);
        }
        if (c == 't' && s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out.type = StrictJsonType::J_BOOL;
            out.boolVal = true;
            return true;
        }
        if (c == 'f' && s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out.type = StrictJsonType::J_BOOL;
            out.boolVal = false;
            return true;
        }
        if (c == 'n' && s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out.type = StrictJsonType::J_NULL;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNumber(out, err);
        }
        err = "Unexpected token in JSON value.";
        return false;
    }

    bool parseArray(StrictJsonValue& out, std::string& err, int depth) {
        out.type = StrictJsonType::J_ARRAY;
        if (pos_ >= s_.size() || s_[pos_] != '[') {
            err = "Expected '['.";
            return false;
        }
        ++pos_;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return true;
        }
        for (;;) {
            StrictJsonValue elem;
            if (!parseValue(elem, err, depth + 1)) return false;
            skipWs();
            if (pos_ >= s_.size()) {
                err = "Unterminated JSON array.";
                return false;
            }
            if (s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            if (s_[pos_] != ',') {
                err = "Expected ',' or ']' in JSON array.";
                return false;
            }
            ++pos_;
        }
    }

    bool parseObject(StrictJsonValue& out, std::string& err, int depth) {
        out.type = StrictJsonType::J_OBJECT;
        out.objVal.clear();
        if (pos_ >= s_.size() || s_[pos_] != '{') {
            err = "Expected '{'.";
            return false;
        }
        ++pos_;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return true;
        }
        for (;;) {
            skipWs();
            std::string key;
            if (!parseString(key, err)) return false;
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "Expected ':' after JSON key.";
                return false;
            }
            ++pos_;
            StrictJsonValue val;
            if (!parseValue(val, err, depth + 1)) return false;
            if (out.objVal.find(key) != out.objVal.end()) {
                err = "Duplicate JSON key: " + key;
                return false;
            }
            // Only retain full nested maps at depth <= 2 (root and direct children like "rpg")
            if (depth <= 2) {
                out.objVal.emplace(std::move(key), std::move(val));
            } else {
                out.objVal.emplace(std::move(key), StrictJsonValue{});
            }
            skipWs();
            if (pos_ >= s_.size()) {
                err = "Unterminated JSON object.";
                return false;
            }
            if (s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            if (s_[pos_] != ',') {
                err = "Expected ',' or '}' in JSON object.";
                return false;
            }
            ++pos_;
        }
    }
};

bool getOptionalStrictInt32(const std::map<std::string, StrictJsonValue>& obj,
                            const std::string& key,
                            bool& outPresent,
                            int32_t& outVal,
                            std::string& outErr) {
    outPresent = false;
    auto it = obj.find(key);
    if (it == obj.end()) return true;
    if (it->second.type != StrictJsonType::J_INT) {
        outErr = "Field '" + key + "' has wrong JSON type (expected integer).";
        return false;
    }
    if (it->second.intVal < std::numeric_limits<int32_t>::min() ||
        it->second.intVal > std::numeric_limits<int32_t>::max()) {
        outErr = "Field '" + key + "' exceeds int32 range.";
        return false;
    }
    outPresent = true;
    outVal = static_cast<int32_t>(it->second.intVal);
    return true;
}

bool getOptionalStrictBool(const std::map<std::string, StrictJsonValue>& obj,
                           const std::string& key,
                           bool& outPresent,
                           bool& outVal,
                           std::string& outErr) {
    outPresent = false;
    auto it = obj.find(key);
    if (it == obj.end()) return true;
    if (it->second.type != StrictJsonType::J_BOOL) {
        outErr = "Field '" + key + "' has wrong JSON type (expected boolean).";
        return false;
    }
    outPresent = true;
    outVal = it->second.boolVal;
    return true;
}

int32_t decodeBeInt32(const std::vector<uint8_t>& bytes, size_t idx) {
    const size_t off = idx * 4U;
    const uint32_t u = (static_cast<uint32_t>(bytes[off + 0]) << 24) |
                       (static_cast<uint32_t>(bytes[off + 1]) << 16) |
                       (static_cast<uint32_t>(bytes[off + 2]) << 8) |
                       static_cast<uint32_t>(bytes[off + 3]);
    return static_cast<int32_t>(u);
}

} // namespace

UnifiedSaveCoordinator::UnifiedSaveCoordinator(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir), txMgr_(saveRootDir), recoveryMgr_(saveRootDir) {}

RecoveryReport UnifiedSaveCoordinator::startupRecover(const std::vector<SnapshotManifest>& knownBackups,
                                                      FaultInjectionPoint fault) {
    return recoveryMgr_.recoverOnStartup(knownBackups, fault);
}

bool UnifiedSaveCoordinator::parseExpansionHeroSnapshotFromJson(const std::string& hdJson,
                                                                const ExpansionProgressSnapshot& expProg,
                                                                ExpansionHeroSnapshot& outHero,
                                                                std::string& outError) {
    outHero = ExpansionHeroSnapshot{};
    outError.clear();

    StrictJsonParser parser(hdJson);
    StrictJsonValue root;
    if (!parser.parseRootObject(root, outError)) {
        return false;
    }

    outHero.present = true;
    outHero.saveIdentifier = expProg.saveIdentifier.empty() ? "expansion_huyet_nguyet.json" : expProg.saveIdentifier;

    bool hasSchema = false;
    if (!getOptionalStrictInt32(root.objVal, "schemaVersion", hasSchema, outHero.saveSchemaVersion, outError) ||
        !hasSchema) {
        if (outError.empty()) outError = "Missing required integer field 'schemaVersion'.";
        return false;
    }

    if (!getOptionalStrictInt32(root.objVal, "level", outHero.hasLevel, outHero.level, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "hp", outHero.hasHp, outHero.hp, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "maxHp", outHero.hasTotalMaxHp, outHero.totalMaxHp, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "mp", outHero.hasMp, outHero.mp, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "maxMp", outHero.hasTotalMaxMp, outHero.totalMaxMp, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "exp", outHero.hasExp, outHero.exp, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "money", outHero.hasMoney, outHero.money, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "hpPotions", outHero.hasHpPotions, outHero.hpPotions, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "mpPotions", outHero.hasMpPotions, outHero.mpPotions, outError)) return false;
    if (!getOptionalStrictInt32(root.objVal, "mapId", outHero.hasMapId, outHero.mapId, outError)) return false;
    if (!getOptionalStrictBool(root.objVal, "bossDefeated", outHero.hasBossDefeated, outHero.bossDefeated, outError)) return false;

    auto rpgIt = root.objVal.find("rpg");
    if (rpgIt != root.objVal.end()) {
        if (rpgIt->second.type != StrictJsonType::J_OBJECT) {
            outError = "Field 'rpg' has wrong JSON type (expected object).";
            return false;
        }
        const auto& rpgObj = rpgIt->second.objVal;
        bool hasRpgSchema = false;
        if (!getOptionalStrictInt32(rpgObj, "schemaVersion", hasRpgSchema, outHero.rpgSchemaVersion, outError)) return false;

        bool hasBaseHp = false;
        int32_t baseHp = 0;
        if (!getOptionalStrictInt32(rpgObj, "baseHpCap", hasBaseHp, baseHp, outError)) return false;
        if (hasBaseHp) {
            outHero.hasExplicitBaseHpCap = true;
            outHero.baseMaxHp = baseHp;
            if (outHero.hasTotalMaxHp && outHero.totalMaxHp >= baseHp) {
                outHero.hasEquipmentBonusHp = true;
                outHero.equipmentBonusHp = outHero.totalMaxHp - baseHp;
            }
        }

        bool hasBaseMp = false;
        int32_t baseMp = 0;
        if (!getOptionalStrictInt32(rpgObj, "baseMpCap", hasBaseMp, baseMp, outError)) return false;
        if (hasBaseMp) {
            outHero.hasExplicitBaseMpCap = true;
            outHero.baseMaxMp = baseMp;
            if (outHero.hasTotalMaxMp && outHero.totalMaxMp >= baseMp) {
                outHero.hasEquipmentBonusMp = true;
                outHero.equipmentBonusMp = outHero.totalMaxMp - baseMp;
            }
        }

        if (!getOptionalStrictInt32(rpgObj, "rage", outHero.hasRage, outHero.rage, outError)) return false;
        if (!getOptionalStrictBool(rpgObj, "awakened", outHero.hasAwakened, outHero.awakened, outError)) return false;
    }

    outHero.worldProgressPresent = expProg.worldProgressPresent;
    outHero.hasQuestsCompleted = expProg.questStatePresent;
    outHero.questsCompleted = expProg.completedCount;
    outHero.questsSkippedBypass = expProg.skippedBypassCount;
    outHero.hasUnknownQuests = expProg.hasUnknownQuestIds;
    outHero.hasInvalidQuestData = expProg.hasInvalidQuestEntries;
    if (outHero.hasHp) {
        outHero.hasAliveState = true;
        outHero.alive = (outHero.hp > 0);
    }

    const ValidationResult val = CharacterValidation::validateExpansion(outHero);
    if (!val.valid) {
        outError = val.issues.empty() ? "ExpansionHeroSnapshot failed B1 validation." : val.issues.front().message;
        return false;
    }
    return true;
}

BoundDirectoryInspection UnifiedSaveCoordinator::inspectBoundDirectory(
    const ExternalIdentityEvidence* externalEvidence) const {
    BoundDirectoryInspection out;
    std::error_code ec;

    // 1. Check active_journey_identity.json integrity first (never fabricate over corrupt identity file).
    if (isActiveJourneyFileCorruptForDir(saveRootDir_)) {
        out.activeJourneyFileCorrupt = true;
        out.plan.classification = SaveClassification::CASE_H_CORRUPT_OR_TRUNCATED;
        out.plan.requiresRecoveryFirst = true;
        out.plan.requiresBackupBeforeWrite = true;
        out.plan.allowAutoMerge = false;
        out.plan.recommendedAction = "Corrupt active_journey_identity.json; recover before any write or merge.";
        return out;
    }
    out.activeJourneyId = getBoundActiveJourneyIdForDir(saveRootDir_);
    if (out.activeJourneyId.empty() && !isRecoveryWritesBlockedForDir(saveRootDir_)) {
        out.activeJourneyId = resolveOrCreateActiveJourneyId(saveRootDir_);
    }
    ActiveJourneyRecord activeRec{};
    const bool hasActiveRec = readActiveJourneyRecordForDir(saveRootDir_, activeRec);
    const bool allowReadRms = !hasActiveRec || activeRec.rmsInitialized || activeRec.legacyUnverifiedOrigin;
    const bool allowReadHd = !hasActiveRec || activeRec.hdInitialized || activeRec.legacyUnverifiedOrigin;

    // 2. Read and validate real Original NS3 RMS via B1 + B2 adapters (ONLY if owned by active journey).
    const std::filesystem::path rmsPath = std::filesystem::path(saveRootDir_) / "rms_bmluamFzYXZl";
    const std::filesystem::path savedPath = std::filesystem::path(saveRootDir_) / "rms_c2F2ZWQ";
    const bool rmsExists = allowReadRms && std::filesystem::exists(rmsPath, ec);
    const bool savedExists = allowReadRms && std::filesystem::exists(savedPath, ec);

    if (rmsExists) {
        out.origPresent = true;
        std::vector<uint8_t> rmsBytes;
        const bool rmsReadOk = std::filesystem::is_regular_file(rmsPath, ec) &&
                               readFileFully(rmsPath.string(), rmsBytes);

        std::vector<uint8_t> savedBytes;
        const bool savedReadOk = savedExists &&
                                 std::filesystem::is_regular_file(savedPath, ec) &&
                                 readFileFully(savedPath.string(), savedBytes);
        const bool savedFlagPresent = savedReadOk && (savedBytes.size() == 1);
        const uint8_t savedByte = savedFlagPresent ? savedBytes[0] : 0;

        if (!rmsReadOk) {
            out.origValid = false;
            out.origCorrupt = true;
            out.origProg.present = true;
            out.origProg.valid = false;
        } else {
            out.origProg = OriginalProgressAdapter::fromRmsBytes(
                rmsBytes, savedFlagPresent, savedByte, "rms_bmluamFzYXZl", false);
            if (rmsBytes.size() == OriginalProgressSnapshot::RMS_EXACT_BYTES) {
                int32_t ints[OriginalProgressSnapshot::RMS_INT32_COUNT];
                for (size_t i = 0; i < OriginalProgressSnapshot::RMS_INT32_COUNT; ++i) {
                    ints[i] = decodeBeInt32(rmsBytes, i);
                }
                const bool savedFlagIsOne = savedFlagPresent && (savedByte == 0x01);
                out.origChar = OriginalHeroSnapshot::fromRmsInts(ints, savedFlagIsOne, "rms_bmluamFzYXZl", false);
                const ValidationResult origVal = CharacterValidation::validateOriginal(out.origChar);
                out.origValid = out.origProg.valid && origVal.valid;
                out.origCorrupt = !out.origValid;
                if (!out.origValid) {
                    out.origProg.valid = false;
                }
            } else {
                out.origValid = false;
                out.origCorrupt = true;
                out.origProg.present = true;
                out.origProg.valid = false;
            }
        }
    } else if (savedExists) {
        // rms_c2F2ZWQ exists without rms_bmluamFzYXZl -> incomplete/corrupt original save pair.
        out.origPresent = true;
        out.origValid = false;
        out.origCorrupt = true;
        out.origProg.present = true;
        out.origProg.valid = false;
    }

    // 3. Read and validate real Expansion HD JSON via B1 + B2 adapters (strictly enforcing journeyId ownership).
    const std::filesystem::path hdPath = std::filesystem::path(saveRootDir_) / "expansion_huyet_nguyet.json";
    if (allowReadHd && std::filesystem::exists(hdPath, ec)) {
        std::vector<uint8_t> hdBytes;
        const bool hdReadOk = std::filesystem::is_regular_file(hdPath, ec) &&
                              readFileFully(hdPath.string(), hdBytes) &&
                              !hdBytes.empty();
        if (!hdReadOk) {
            out.expPresent = true;
            out.expValid = false;
            out.expCorrupt = true;
            out.expProg.present = true;
            out.expProg.valid = false;
        } else {
            const std::string hdJson(hdBytes.begin(), hdBytes.end());
            // Check journey ownership BEFORE claiming this HD save for activeJourneyId!
            bool hdOwnedByActive = true;
            std::string hdSyntaxErr;
            if (isValidJsonObject(hdJson, hdSyntaxErr)) {
                std::string fileJid;
                if (jsonExtractString(hdJson, "journeyId", fileJid) && !fileJid.empty()) {
                    if (!out.activeJourneyId.empty() && fileJid != out.activeJourneyId) {
                        hdOwnedByActive = false;
                    }
                } else if (hasActiveRec && !activeRec.legacyUnverifiedOrigin) {
                    // Unstamped/unverified HD JSON is NEVER adopted by a new isolated journey B!
                    hdOwnedByActive = false;
                }
            }
            if (hdOwnedByActive) {
                out.expPresent = true;
                out.expProg = ExpansionProgressAdapter::fromJson(hdJson, "expansion_huyet_nguyet.json", false);
                std::string heroErr;
                const bool heroOk = parseExpansionHeroSnapshotFromJson(hdJson, out.expProg, out.expChar, heroErr);
                out.expValid = out.expProg.valid && heroOk;
                out.expCorrupt = !out.expValid;
                if (!out.expValid) {
                    out.expProg.present = true;
                    out.expProg.valid = false;
                }
            }
        }
    }

    // 4. Identity evidence: NEVER self-verify from JSON flags!
    //    Inspect unified_journey_link.json ONLY to detect corruption or cross-character mismatch.
    ExternalIdentityEvidence idEv{};
    if (externalEvidence != nullptr) {
        idEv = *externalEvidence;
        if (idEv.journeyId.empty()) {
            idEv.journeyId = out.activeJourneyId;
        }
        if (idEv.externallyVerified && !idEv.verifiedDifferent &&
            !idEv.externalAuthorityId.empty() && !idEv.journeyId.empty()) {
            out.origChar.verifiedLinkToken = idEv.journeyId;
            out.origChar.linkTokenVerified = true;
            out.expChar.verifiedLinkToken = idEv.journeyId;
            out.expChar.linkTokenVerified = true;
        }
    } else {
        idEv.externallyVerified = false;
        idEv.verifiedDifferent = false;
        idEv.journeyId = out.activeJourneyId;

        const std::filesystem::path linkPath = std::filesystem::path(saveRootDir_) / LINK_FILENAME;
        if (std::filesystem::exists(linkPath, ec)) {
            std::vector<uint8_t> linkRaw;
            if (!std::filesystem::is_regular_file(linkPath, ec) ||
                !readFileFully(linkPath.string(), linkRaw) ||
                linkRaw.empty()) {
                out.linkFileCorrupt = true;
            } else {
                const std::string linkTxt(linkRaw.begin(), linkRaw.end());
                std::string jErr;
                if (!isValidJsonObject(linkTxt, jErr)) {
                    out.linkFileCorrupt = true;
                } else {
                    std::string linkedJid;
                    std::string verState;
                    jsonExtractString(linkTxt, "journeyId", linkedJid);
                    jsonExtractString(linkTxt, "identityVerificationState", verState);
                    if (!linkedJid.empty() && !out.activeJourneyId.empty() && linkedJid != out.activeJourneyId) {
                        idEv.verifiedDifferent = true;
                    }
                    if (verState == "EXTERNALLY_VERIFIED_DIFFERENT") {
                        idEv.verifiedDifferent = true;
                    }
                    // Explicitly NEVER set idEv.externallyVerified = true from verState in JSON!
                }
            }
        }
    }

    if (out.linkFileCorrupt) {
        out.plan.classification = SaveClassification::CASE_H_CORRUPT_OR_TRUNCATED;
        out.plan.requiresRecoveryFirst = true;
        out.plan.requiresBackupBeforeWrite = true;
        out.plan.allowAutoMerge = false;
        out.plan.allowContinueOriginal = out.origValid;
        out.plan.allowContinueExpansion = out.expValid;
        out.plan.recommendedAction = "Corrupt unified_journey_link.json; recover valid backup before writing.";
        return out;
    }

    // 5. Load journey-scoped Post-Mumutaro evidence.
    PostMumutaroEvidence pmEv{};
    if (!out.activeJourneyId.empty()) {
        const auto pmSt = PostMumutaroCompletionHandler::loadPostMumutaroState(
            saveRootDir_, false, out.activeJourneyId);
        if (pmSt.found && pmSt.baseGameCompleted) {
            pmEv = pmSt.evidence;
        }
    }

    out.plan = inspectAndPlan(out.origChar, out.expChar, out.origProg, out.expProg,
                              idEv, pmEv, out.origCorrupt, out.expCorrupt);
    return out;
}

MigrationPlan UnifiedSaveCoordinator::inspectAndPlan(const OriginalHeroSnapshot& origChar,
                                                       const ExpansionHeroSnapshot& expChar,
                                                       const OriginalProgressSnapshot& origProg,
                                                       const ExpansionProgressSnapshot& expProg,
                                                       const ExternalIdentityEvidence& idEvidence,
                                                       const PostMumutaroEvidence& postMumutaroEvidence,
                                                       bool origCorrupt,
                                                       bool expCorrupt) const {
    ProgressReconciliationOptions b2Opts;
    b2Opts.externalLinkVerified = idEvidence.externallyVerified && !idEvidence.verifiedDifferent;
    b2Opts.verifiedCharacterKey = idEvidence.journeyId;
    b2Opts.originalPostMumutaroDeletionObserved = origProg.postMumutaroRmsDeletionCandidate;

    const UnifiedProgressProfile b2Profile =
        ProgressReconciliation::reconcile(origChar, expChar, origProg, expProg, b2Opts);

    return SaveMigrationPlanner::plan(origProg, expProg, b2Profile, idEvidence,
                                      postMumutaroEvidence, origCorrupt, expCorrupt);
}

CoordinatorCommitOutcome UnifiedSaveCoordinator::commitUnifiedState(
    const UnifiedJourneyLinkV2& nextLink,
    const std::vector<SaveFilePayload>& saveFiles,
    uint64_t liveCurrentGeneration,
    const MigrationPlan& approvedPlan,
    FaultInjectionPoint fault) {
    CoordinatorCommitOutcome out;
    out.featureEnabled = g_unified_journey_enabled;
    out.plan = approvedPlan;
    out.link = nextLink;

    if (!g_unified_journey_enabled) {
        out.skippedBecauseDisabled = true;
        return out;
    }

    if (approvedPlan.requiresRecoveryFirst || isRecoveryWritesBlockedForDir(saveRootDir_)) {
        out.txResult.success = false;
        out.txResult.finalPhase = TransactionPhase::FAILED;
        out.txResult.errorMessage = "Blocked commit: save requires recovery before writing.";
        return out;
    }

    if (nextLink.originalSourcePresent && nextLink.expansionSourcePresent &&
        !approvedPlan.allowAutoMerge &&
        approvedPlan.classification != SaveClassification::CASE_I_POST_MUMUTARO_VERIFIED) {
        out.txResult.success = false;
        out.txResult.finalPhase = TransactionPhase::FAILED;
        out.txResult.errorMessage = "Blocked auto-merge commit: identity unverified or unresolved conflict.";
        return out;
    }

    const uint64_t diskGen = txMgr_.readLiveGenerationFromDisk();
    if (liveCurrentGeneration != diskGen) {
        out.txResult.success = false;
        out.txResult.rejectedStaleGeneration = true;
        out.txResult.finalPhase = TransactionPhase::FAILED;
        out.txResult.errorMessage = "Caller live generation does not match authoritative disk generation.";
        return out;
    }

    // Stamp lastCommittedGeneration to the generation being committed BEFORE checksum & serialization!
    UnifiedJourneyLinkV2 stamped = nextLink;
    stamped.isDryRunOnly = false;
    stamped.generation = diskGen + 1;
    stamped.lastCommittedGeneration = stamped.generation;
    stamped.integrityChecksumHex.clear();
    const std::string canonicalJson = stamped.serializeJson();
    stamped.integrityChecksumHex = toHex64(computeBytesFnv1a64(canonicalJson));

    SaveFilePayload linkPayload;
    linkPayload.logicalName = LINK_FILENAME;
    const std::string finalLinkJson = stamped.serializeJson();
    linkPayload.data.assign(finalLinkJson.begin(), finalLinkJson.end());
    linkPayload.byteSize = linkPayload.data.size();
    linkPayload.fnv1a64 = computeBytesFnv1a64(linkPayload.data);

    TransactionRequest req;
    req.txId = stamped.transactionId;
    req.expectedCurrentGeneration = diskGen;
    req.nextGeneration = stamped.generation;
    req.files = saveFiles;
    req.files.push_back(linkPayload);
    req.fault = fault;

    out.txResult = txMgr_.execute(req, diskGen);
    out.link = stamped;
    return out;
}

MumutaroCompletionOutcome UnifiedSaveCoordinator::onMumutaroVictory(
    const std::string& journeyId,
    const std::string& txId,
    bool map14CenterVerifiedOnDevice,
    const PostMumutaroEvidence* existing,
    FaultInjectionPoint fault) {
    return PostMumutaroCompletionHandler::handleVictory(
        saveRootDir_, journeyId, txId, map14CenterVerifiedOnDevice, existing, fault);
}

} // namespace ns3unified
