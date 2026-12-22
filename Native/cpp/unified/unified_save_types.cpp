#include "unified_save_types.hpp"
#include "save_snapshot_manager.hpp"
#include "save_transaction_manager.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ns3unified {

// Default OFF in production until Android 17 ARM64 QA passes.
#if defined(NS3_UNIFIED_JOURNEY_QA) && (NS3_UNIFIED_JOURNEY_QA == 1)
bool g_unified_journey_enabled = true;
#else
bool g_unified_journey_enabled = false;
#endif

uint64_t computeBytesFnv1a64(const std::vector<uint8_t>& bytes) {
    uint64_t h = 14695981039346656037ULL;
    for (uint8_t b : bytes) {
        h ^= static_cast<uint64_t>(b);
        h *= 1099511628211ULL;
    }
    return h;
}

uint64_t computeBytesFnv1a64(const std::string& text) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : text) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

std::string toHex64(uint64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

bool isSafeRelativeSaveFilename(const std::string& name) {
    if (name.empty() || name.size() > 160) return false;
    if (name[0] == '/' || name[0] == '\\' || name == "." || name == "..") return false;
    if (name.find("..") != std::string::npos) return false;
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) return false;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F || c == ':') return false;
    }
    return true;
}

bool writeFileFullyWithSync(const std::string& path,
                            const std::vector<uint8_t>& data,
                            FaultInjectionPoint fault) {
    if (fault == FaultInjectionPoint::OUT_OF_SPACE ||
        fault == FaultInjectionPoint::WRITE_FAILURE) {
        return false;
    }
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return false;

    size_t targetSize = data.size();
    if (fault == FaultInjectionPoint::TRUNCATED_TEMP && targetSize > 4) {
        targetSize /= 2;
    }

    size_t written = 0;
    while (written < targetSize) {
        const ssize_t n = ::write(fd, data.data() + written, targetSize - written);
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            return false;
        }
        written += static_cast<size_t>(n);
    }

    if (::fsync(fd) != 0) {
        // On some virtual filesystems fsync may return EINVAL/EROFS; fail only on real IO errors.
        if (errno != EINVAL) {
            ::close(fd);
            return false;
        }
    }
    return ::close(fd) == 0;
}

bool readFileFully(const std::string& path, std::vector<uint8_t>& out) {
    out.clear();
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return false;
    uint8_t buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            return false;
        }
        if (n == 0) break;
        out.insert(out.end(), buf, buf + n);
    }
    ::close(fd);
    return true;
}

PolicyCVitalsOutput applyPolicyCSharedBaseRecomputeEquip(const PolicyCVitalsInput& in) {
    PolicyCVitalsOutput out;
    if (!in.valid) return out;

    const int32_t baseHp = (in.baseHpCap > 0) ? in.baseHpCap : std::max(120, in.maxHp);
    const int32_t baseMp = (in.baseMpCap > 0) ? in.baseMpCap : std::max(80, in.maxMp);
    out.baseCapMissingLegacy = (in.baseHpCap <= 0 || in.baseMpCap <= 0);

    // Policy C: SHARED_BASE_RECOMPUTE_EQUIP (never double-count bonuses, never 3500/120 scale!)
    const int64_t newMaxHp64 = static_cast<int64_t>(baseHp) + static_cast<int64_t>(in.targetEquipHpBonus);
    const int64_t newMaxMp64 = static_cast<int64_t>(baseMp) + static_cast<int64_t>(in.targetEquipMpBonus);
    out.maxHp = static_cast<int32_t>(std::clamp<int64_t>(newMaxHp64, 120, 2000000000));
    out.maxMp = static_cast<int32_t>(std::clamp<int64_t>(newMaxMp64, 80, 2000000000));

    // HP preservation: NEVER auto-refill HP=0 (dead) or positive HP!
    if (in.hp == 0) {
        out.hp = 0;
        out.preservedDeadState = true;
    } else if (in.hp < 0) {
        // Missing/invalid sentinel: clamp conservatively to 1 rather than fabricating full HP
        out.hp = 1;
    } else if (in.maxHp > 0) {
        if (in.maxHp == out.maxHp) {
            out.hp = std::clamp(in.hp, 1, out.maxHp);
        } else {
            const double ratio = std::clamp(static_cast<double>(in.hp) / static_cast<double>(in.maxHp), 0.0, 1.0);
            out.hp = std::clamp(static_cast<int32_t>(std::llround(ratio * static_cast<double>(out.maxHp))), 1, out.maxHp);
        }
    } else {
        out.hp = std::clamp(in.hp, 1, out.maxHp);
    }

    // MP preservation (BUG-40A2-02 fix): MP=0 is valid and MUST stay 0!
    if (in.mp == 0) {
        out.mp = 0;
        out.preservedZeroMp = true;
    } else if (in.mp < 0) {
        // Missing/invalid sentinel: stay 0 rather than fabricating free full MP
        out.mp = 0;
        out.preservedZeroMp = true;
    } else if (in.maxMp > 0) {
        if (in.maxMp == out.maxMp) {
            out.mp = std::clamp(in.mp, 1, out.maxMp);
        } else {
            const double ratio = std::clamp(static_cast<double>(in.mp) / static_cast<double>(in.maxMp), 0.0, 1.0);
            out.mp = std::clamp(static_cast<int32_t>(std::llround(ratio * static_cast<double>(out.maxMp))), 0, out.maxMp);
        }
    } else {
        out.mp = std::clamp(in.mp, 0, out.maxMp);
    }

    return out;
}

std::string UnifiedJourneyLinkV2::serializeJson() const {
    std::string out = "{";
    out += "\"linkSchemaVersion\":" + std::to_string(linkSchemaVersion);
    out += ",\"sourceContractVersion\":\"" + jsonEscapeProgress(sourceContractVersion) + "\"";
    out += ",\"isDryRunOnly\":" + std::string(isDryRunOnly ? "true" : "false");
    out += ",\"journeyId\":\"" + jsonEscapeProgress(journeyId) + "\"";
    out += ",\"originalSaveId\":\"" + jsonEscapeProgress(originalSaveId) + "\"";
    out += ",\"expansionSaveId\":\"" + jsonEscapeProgress(expansionSaveId) + "\"";
    out += ",\"activeWorld\":\"" + jsonEscapeProgress(activeWorld) + "\"";
    out += ",\"lastStableWorld\":\"" + jsonEscapeProgress(lastStableWorld) + "\"";
    out += ",\"lastStableMap\":" + std::to_string(lastStableMap);
    out += ",\"baseGameCompleted\":" + std::string(baseGameCompleted ? "true" : "false");
    out += ",\"expansionCompleted\":" + std::string(expansionCompleted ? "true" : "false");
    out += ",\"identityVerificationState\":\"" + std::string(identityVerificationStateToString(identityVerificationState)) + "\"";
    out += ",\"transactionId\":\"" + jsonEscapeProgress(transactionId) + "\"";
    out += ",\"generation\":" + std::to_string(generation);
    out += ",\"lastCommittedGeneration\":" + std::to_string(lastCommittedGeneration);
    out += ",\"migrationState\":\"" + jsonEscapeProgress(migrationState) + "\"";
    out += ",\"originalSourcePresent\":" + std::string(originalSourcePresent ? "true" : "false");
    out += ",\"originalSourceValid\":" + std::string(originalSourceValid ? "true" : "false");
    out += ",\"expansionSourcePresent\":" + std::string(expansionSourcePresent ? "true" : "false");
    out += ",\"expansionSourceValid\":" + std::string(expansionSourceValid ? "true" : "false");
    out += ",\"integrityChecksumHex\":\"" + jsonEscapeProgress(integrityChecksumHex) + "\"";
    out += ",\"postMumutaro\":{";
    out += "\"baseGameCompleted\":" + std::string(postMumutaro.baseGameCompleted ? "true" : "false");
    out += ",\"mumutaroDefeated\":" + std::string(postMumutaro.mumutaroDefeated ? "true" : "false");
    out += ",\"completionTransactionId\":\"" + jsonEscapeProgress(postMumutaro.completionTransactionId) + "\"";
    out += ",\"completionRewardState\":\"" + jsonEscapeProgress(postMumutaro.completionRewardState) + "\"";
    out += ",\"safeRespawnMapId\":" + std::to_string(postMumutaro.safeRespawnMapId);
    out += ",\"safeRespawnX\":" + std::to_string(postMumutaro.safeRespawnX);
    out += ",\"safeRespawnY\":" + std::to_string(postMumutaro.safeRespawnY);
    out += ",\"map14PositionVerifiedOnDevice\":" + std::string(postMumutaro.map14PositionVerifiedOnDevice ? "true" : "false");
    out += ",\"creditsCompleted\":" + std::string(postMumutaro.creditsCompleted ? "true" : "false");
    out += "}";
    out += ",\"rewardLedger\":" + rewardLedger.toJson();
    out += ",\"resourceSyncLedger\":[";
    for (size_t i = 0; i < resourceSyncEntries.size(); ++i) {
        if (i > 0) out += ",";
        const auto& e = resourceSyncEntries[i];
        out += "{\"txId\":\"" + jsonEscapeProgress(e.txId) + "\""
             + ",\"resourceKey\":\"" + jsonEscapeProgress(e.resourceKey) + "\""
             + ",\"sourceWorld\":\"" + jsonEscapeProgress(e.sourceWorld) + "\""
             + ",\"deltaOrValue\":" + std::to_string(e.deltaOrValue)
             + ",\"isAbsoluteSnapshot\":" + std::string(e.isAbsoluteSnapshot ? "true" : "false")
             + ",\"verified\":" + std::string(e.verified ? "true" : "false") + "}";
    }
    out += "]}";
    return out;
}

} // namespace ns3unified


#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <unistd.h>

namespace ns3unified {

std::string canonicalizeSaveDir(const std::string& dirPath) {
    std::error_code ec;
    std::filesystem::path p(dirPath);
    auto canon = std::filesystem::weakly_canonical(p, ec);
    if (!ec) return canon.string();
    return std::filesystem::absolute(p, ec).string();
}

bool fsyncDirectory(const std::string& dirPath, FaultInjectionPoint fault) {
    if (fault == FaultInjectionPoint::FSYNC_DIR_FAIL) return false;
    int fd = ::open(dirPath.c_str(), O_RDONLY | O_DIRECTORY);
    if (fd < 0) return false;
    int rc = ::fsync(fd);
    ::close(fd);
    return rc == 0;
}

namespace {
struct StrictJsonParser {
    const std::string& s;
    size_t pos;
    int depth;
    std::string err;

    StrictJsonParser(const std::string& text) : s(text), pos(0), depth(0), err() {}

    void skipWs() {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n')) ++pos;
    }
    bool parseHex4() {
        for (int i = 0; i < 4; ++i) {
            if (pos >= s.size() || !std::isxdigit(static_cast<unsigned char>(s[pos]))) {
                err = "Invalid unicode escape.";
                return false;
            }
            ++pos;
        }
        return true;
    }
    bool parseString() {
        if (pos >= s.size() || s[pos] != '"') { err = "Expected quote."; return false; }
        ++pos;
        while (pos < s.size()) {
            unsigned char c = static_cast<unsigned char>(s[pos++]);
            if (c == '"') return true;
            if (c < 0x20) { err = "Control char in string."; return false; }
            if (c == '\\') {
                if (pos >= s.size()) { err = "Unterminated escape."; return false; }
                char e = s[pos++];
                if (e == 'u') { if (!parseHex4()) return false; }
                else if (std::string("\"\\/bfnrt").find(e) == std::string::npos) { err = "Bad escape."; return false; }
            }
        }
        err = "Unterminated string.";
        return false;
    }
    bool parseNumber() {
        if (pos < s.size() && s[pos] == '-') ++pos;
        if (pos >= s.size()) { err = "Truncated number."; return false; }
        if (s[pos] == '0') ++pos;
        else if (std::isdigit(static_cast<unsigned char>(s[pos]))) {
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        } else { err = "Invalid number."; return false; }
        if (pos < s.size() && s[pos] == '.') {
            ++pos;
            if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) { err = "Bad frac."; return false; }
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            ++pos;
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) ++pos;
            if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) { err = "Bad exp."; return false; }
            while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        return true;
    }
    bool parseValue() {
        if (++depth > 64) { err = "Nesting too deep."; return false; }
        skipWs();
        if (pos >= s.size()) { err = "Unexpected EOF."; --depth; return false; }
        char c = s[pos];
        bool ok = false;
        if (c == '{') ok = parseObject();
        else if (c == '[') ok = parseArray();
        else if (c == '"') ok = parseString();
        else if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) ok = parseNumber();
        else if (s.compare(pos, 4, "true") == 0) { pos += 4; ok = true; }
        else if (s.compare(pos, 5, "false") == 0) { pos += 5; ok = true; }
        else if (s.compare(pos, 4, "null") == 0) { pos += 4; ok = true; }
        else { err = "Unexpected token."; }
        --depth;
        return ok;
    }
    bool parseArray() {
        ++pos; skipWs();
        if (pos < s.size() && s[pos] == ']') { ++pos; return true; }
        while (true) {
            if (!parseValue()) return false;
            skipWs();
            if (pos >= s.size()) { err = "Unterminated array."; return false; }
            if (s[pos] == ']') { ++pos; return true; }
            if (s[pos] != ',') { err = "Expected ',' in array."; return false; }
            ++pos;
        }
    }
    bool parseObject() {
        if (pos >= s.size() || s[pos] != '{') { err = "Expected '{'."; return false; }
        ++pos; skipWs();
        if (pos < s.size() && s[pos] == '}') { ++pos; return true; }
        while (true) {
            skipWs();
            if (!parseString()) return false;
            skipWs();
            if (pos >= s.size() || s[pos] != ':') { err = "Expected ':'."; return false; }
            ++pos;
            if (!parseValue()) return false;
            skipWs();
            if (pos >= s.size()) { err = "Unterminated object."; return false; }
            if (s[pos] == '}') { ++pos; return true; }
            if (s[pos] != ',') { err = "Expected ',' in object."; return false; }
            ++pos;
        }
    }
};

bool findKeyVal(const std::string& json, const std::string& key, size_t& outPos) {
    std::string needle = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = json.find(needle, pos)) != std::string::npos) {
        size_t a = pos + needle.size();
        while (a < json.size() && std::isspace(static_cast<unsigned char>(json[a]))) ++a;
        if (a < json.size() && json[a] == ':') {
            ++a;
            while (a < json.size() && std::isspace(static_cast<unsigned char>(json[a]))) ++a;
            outPos = a;
            return true;
        }
        pos = a;
    }
    return false;
}
} // namespace

bool isValidJsonObject(const std::string& text, std::string& err) {
    StrictJsonParser p(text);
    p.skipWs();
    if (!p.parseObject()) { err = p.err; return false; }
    p.skipWs();
    if (p.pos != text.size()) { err = "Trailing chars after JSON object."; return false; }
    return true;
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

bool jsonExtractString(const std::string& json, const std::string& key, std::string& out) {
    size_t pos = 0;
    if (!findKeyVal(json, key, pos) || pos >= json.size() || json[pos] != '"') return false;
    ++pos;
    std::string res;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '"') { out = res; return true; }
        if (c == '\\' && pos < json.size()) {
            char e = json[pos++];
            if (e == 'n') res.push_back('\n');
            else if (e == 'r') res.push_back('\r');
            else if (e == 't') res.push_back('\t');
            else res.push_back(e);
        } else res.push_back(c);
    }
    return false;
}

bool jsonExtractUint64(const std::string& json, const std::string& key, uint64_t& out) {
    size_t pos = 0;
    if (!findKeyVal(json, key, pos) || pos >= json.size() || !std::isdigit(static_cast<unsigned char>(json[pos]))) return false;
    size_t end = pos;
    while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) ++end;
    std::string ns = json.substr(pos, end - pos);
    errno = 0;
    char* ep = nullptr;
    unsigned long long v = std::strtoull(ns.c_str(), &ep, 10);
    if (errno != 0 || ep != ns.c_str() + ns.size()) return false;
    out = static_cast<uint64_t>(v);
    return true;
}

bool jsonExtractInt64(const std::string& json, const std::string& key, int64_t& out) {
    size_t pos = 0;
    if (!findKeyVal(json, key, pos)) return false;
    size_t end = pos;
    if (end < json.size() && json[end] == '-') ++end;
    if (end >= json.size() || !std::isdigit(static_cast<unsigned char>(json[end]))) return false;
    while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) ++end;
    std::string ns = json.substr(pos, end - pos);
    errno = 0;
    char* ep = nullptr;
    long long v = std::strtoll(ns.c_str(), &ep, 10);
    if (errno != 0 || ep != ns.c_str() + ns.size()) return false;
    out = static_cast<int64_t>(v);
    return true;
}

bool jsonExtractBool(const std::string& json, const std::string& key, bool& out) {
    size_t pos = 0;
    if (!findKeyVal(json, key, pos)) return false;
    if (json.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (json.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool loadFeatureFlagFromConfigFile(const std::string& configPath, bool& outEnabled) {
    std::vector<uint8_t> raw;
    if (!readFileFully(configPath, raw)) return false;
    std::string text(raw.begin(), raw.end());
    std::string err;
    if (!isValidJsonObject(text, err)) return false;
    bool val = false;
    if (!jsonExtractBool(text, "unifiedJourneyEnabled", val) && !jsonExtractBool(text, "enabled", val)) return false;
    outEnabled = val;
    g_unified_journey_enabled = val;
    return true;
}

bool validateSavePayloadContent(const SaveFilePayload& payload, std::string& err) {
    if (!isSafeRelativeSaveFilename(payload.logicalName)) { err = "Unsafe filename: " + payload.logicalName; return false; }
    if (payload.data.size() != payload.byteSize) { err = "Byte size mismatch: " + payload.logicalName; return false; }
    if (computeBytesFnv1a64(payload.data) != payload.fnv1a64) { err = "Checksum mismatch: " + payload.logicalName; return false; }
    if (payload.data.empty()) { err = "Empty payload: " + payload.logicalName; return false; }
    const std::string& name = payload.logicalName;
    if (name.size() >= 5 && name.compare(name.size() - 5, 5, ".json") == 0) {
        std::string text(payload.data.begin(), payload.data.end());
        if (!isValidJsonObject(text, err)) { err = "Invalid JSON in " + name + ": " + err; return false; }
        if (name == "expansion_huyet_nguyet.json") {
            uint64_t sv = 0;
            if (!jsonExtractUint64(text, "schemaVersion", sv) || sv < 1 || sv > 4) {
                err = "expansion_huyet_nguyet.json missing valid schemaVersion (1..4)."; return false;
            }
            int64_t money = 0, hp = 0, mp = 0;
            if (jsonExtractInt64(text, "money", money) && money < 0) { err = "Negative money."; return false; }
            if (jsonExtractInt64(text, "hp", hp) && hp < 0) { err = "Negative hp."; return false; }
            if (jsonExtractInt64(text, "mp", mp) && mp < 0) { err = "Negative mp."; return false; }
        } else if (name == "unified_journey_link.json") {
            uint64_t lv = 0, gen = 0;
            if (!jsonExtractUint64(text, "linkSchemaVersion", lv) || lv < 1) { err = "Bad linkSchemaVersion."; return false; }
            if (!jsonExtractUint64(text, "generation", gen) || gen < 1) { err = "Bad generation."; return false; }
        } else if (name == "post_mumutaro_state.json") {
            bool def = false;
            if (!jsonExtractBool(text, "mumutaroDefeated", def)) { err = "Missing mumutaroDefeated."; return false; }
            std::string jid;
            if (!jsonExtractString(text, "journeyId", jid) || jid.empty()) {
                err = "Missing or empty journeyId in post_mumutaro_state.json."; return false;
            }
            int64_t sx = 0, sy = 0;
            if (jsonExtractInt64(text, "safeX", sx) && jsonExtractInt64(text, "safeY", sy) && sx == 96 && sy == 408) {
                err = "Forbidden unsafe spike coord (96, 408)."; return false;
            }
        }
    } else if (name == "rms_bmluamFzYXZl") {
        if (payload.data.size() != 2000) { err = "rms_bmluamFzYXZl must be exactly 2000 bytes."; return false; }
    } else if (name == "rms_c2F2ZWQ") {
        if (payload.data.size() != 1 || (payload.data[0] != 0 && payload.data[0] != 1)) { err = "rms_c2F2ZWQ invalid."; return false; }
    }
    return true;
}

} // namespace ns3unified


#include <mutex>
namespace ns3unified {
namespace {
std::mutex g_saveRootMutex;
std::string g_boundSaveRootDir;
} // namespace

const char* unifiedJourneyBuildMode() {
#if defined(NS3_UNIFIED_JOURNEY_QA) && (NS3_UNIFIED_JOURNEY_QA == 1)
    return "QA_ENABLED";
#else
    return "PROD_OFF";
#endif
}

bool bindAndroidSaveRootDir(const std::string& absDir) {
    if (absDir.empty() || absDir == "." || absDir == "..") return false;
    if (absDir[0] != '/') return false;
    if (absDir.find('\0') != std::string::npos) return false;
    std::lock_guard<std::mutex> lk(g_saveRootMutex);
    g_boundSaveRootDir = absDir;
    return true;
}

std::string getBoundAndroidSaveRootDir() {
    std::lock_guard<std::mutex> lk(g_saveRootMutex);
    return g_boundSaveRootDir;
}

bool hasValidBoundSaveRootDir() {
    std::lock_guard<std::mutex> lk(g_saveRootMutex);
    return !g_boundSaveRootDir.empty() && g_boundSaveRootDir[0] == '/';
}

void clearBoundAndroidSaveRootDirForTest() {
    std::lock_guard<std::mutex> lk(g_saveRootMutex);
    g_boundSaveRootDir.clear();
}

namespace {
std::mutex g_recoveryBlockMutex;
std::map<std::string, std::string> g_blockedDirs;

std::mutex g_activeJourneyMutex;
std::map<std::string, ActiveJourneyRecord> g_activeJourneyByDir;
uint64_t g_newJourneyCounter = 0;

static const char* const kJourneySlotFiles[] = {
    "rms_bmluamFzYXZl",
    "rms_c2F2ZWQ",
    "expansion_huyet_nguyet.json",
    "expansion_huyet_nguyet.bak.json",
    "unified_journey_link.json"
};

bool isSafeJourneyIdToken(const std::string& id) {
    if (id.empty() || id.size() > 128) return false;
    if (id == "." || id == "..") return false;
    for (unsigned char c : id) {
        if (!(std::isalnum(c) || c == '_' || c == '-')) return false;
    }
    return true;
}

std::string serializeActiveJourneyRecord(const ActiveJourneyRecord& rec) {
    std::string s = "{";
    s += "\"schemaVersion\":2,";
    s += "\"journeyId\":\"" + jsonEscape(rec.journeyId) + "\",";
    s += "\"previousJourneyId\":\"" + jsonEscape(rec.previousJourneyId) + "\",";
    s += "\"previousArchiveDir\":\"" + jsonEscape(rec.previousArchiveDir) + "\",";
    s += "\"legacyUnverifiedOrigin\":" + std::string(rec.legacyUnverifiedOrigin ? "true" : "false") + ",";
    s += "\"rmsInitialized\":" + std::string(rec.rmsInitialized ? "true" : "false") + ",";
    s += "\"hdInitialized\":" + std::string(rec.hdInitialized ? "true" : "false");
    s += "}";
    return s;
}

bool readActiveJourneyRecordInternal(const std::string& saveRootDir,
                                     ActiveJourneyRecord& outRec,
                                     bool& outFileExists) {
    outRec = ActiveJourneyRecord{};
    outFileExists = false;
    if (saveRootDir.empty()) return false;
    std::error_code ec;
    const std::filesystem::path p = std::filesystem::path(saveRootDir) / ACTIVE_JOURNEY_FILENAME;
    if (!std::filesystem::exists(p, ec)) return false;
    outFileExists = true;
    if (!std::filesystem::is_regular_file(p, ec)) return false;
    std::vector<uint8_t> raw;
    if (!readFileFully(p.string(), raw) || raw.empty()) return false;
    std::string text(raw.begin(), raw.end());
    std::string err;
    if (!isValidJsonObject(text, err)) return false;
    std::string jid;
    if (!jsonExtractString(text, "journeyId", jid) || jid.empty()) return false;
    if (jid.find('\0') != std::string::npos) return false;

    outRec.journeyId = jid;
    int64_t sv = 1;
    if (jsonExtractInt64(text, "schemaVersion", sv)) {
        outRec.schemaVersion = static_cast<int32_t>(sv);
    } else {
        outRec.schemaVersion = 1;
    }
    jsonExtractString(text, "previousJourneyId", outRec.previousJourneyId);
    jsonExtractString(text, "previousArchiveDir", outRec.previousArchiveDir);
    bool b = false;
    if (jsonExtractBool(text, "legacyUnverifiedOrigin", b)) {
        outRec.legacyUnverifiedOrigin = b;
    } else {
        // Backward compatibility with Fix3/Fix4 v1 files that only had {"schemaVersion":1,"journeyId":"..."}
        outRec.legacyUnverifiedOrigin = (outRec.schemaVersion < 2);
    }
    if (jsonExtractBool(text, "rmsInitialized", b)) {
        outRec.rmsInitialized = b;
    } else {
        outRec.rmsInitialized = (outRec.schemaVersion < 2);
    }
    if (jsonExtractBool(text, "hdInitialized", b)) {
        outRec.hdInitialized = b;
    } else {
        outRec.hdInitialized = (outRec.schemaVersion < 2);
    }
    return true;
}

bool writeActiveJourneyRecordAtomic(const std::string& saveRootDir,
                                    const ActiveJourneyRecord& rec,
                                    FaultInjectionPoint fault,
                                    bool& outRenameSucceeded, bool restoring = false) {
    outRenameSucceeded = false;
    if (saveRootDir.empty() || rec.journeyId.empty()) return false;
    if (!restoring && isRecoveryWritesBlockedForDir(saveRootDir)) return false;
    std::error_code ec;
    std::filesystem::create_directories(saveRootDir, ec);
    const std::string payload = serializeActiveJourneyRecord(rec);
    std::vector<uint8_t> bytes(payload.begin(), payload.end());
    const std::filesystem::path tmpPath = std::filesystem::path(saveRootDir) / (std::string(ACTIVE_JOURNEY_FILENAME) + ".wtmp");
    const std::filesystem::path dstPath = std::filesystem::path(saveRootDir) / ACTIVE_JOURNEY_FILENAME;
    const std::string tmp = tmpPath.string();
    const std::string dst = dstPath.string();

    auto cleanupTmpIfRegular = [&]() {
        std::error_code rmEc;
        if (std::filesystem::is_regular_file(tmpPath, rmEc)) {
            std::filesystem::remove(tmpPath, rmEc);
        }
    };

    if (!writeFileFullyWithSync(tmp, bytes, fault)) {
        cleanupTmpIfRegular();
        return false;
    }

    std::vector<uint8_t> tmpReadBack;
    if (!readFileFully(tmp, tmpReadBack) || tmpReadBack != bytes) {
        cleanupTmpIfRegular();
        return false;
    }

    if (fault == FaultInjectionPoint::RENAME_FAIL) {
        cleanupTmpIfRegular();
        return false;
    }
    if (::rename(tmp.c_str(), dst.c_str()) != 0) {
        cleanupTmpIfRegular();
        return false;
    }
    outRenameSucceeded = true;

    if (!fsyncDirectory(saveRootDir, fault)) {
        return false;
    }

    if (fault == FaultInjectionPoint::CORRUPT_TEMP_READBACK) {
        return false;
    }

    ActiveJourneyRecord verified;
    bool dstExists = false;
    if (!readActiveJourneyRecordInternal(saveRootDir, verified, dstExists) ||
        !dstExists || verified.journeyId != rec.journeyId ||
        verified.hdInitialized != rec.hdInitialized ||
        verified.rmsInitialized != rec.rmsInitialized ||
        verified.legacyUnverifiedOrigin != rec.legacyUnverifiedOrigin) {
        return false;
    }
    return true;
}

bool bindActiveJourneyRecordInternal(const std::string& saveRootDir,
                                     const ActiveJourneyRecord& rec,
                                     FaultInjectionPoint fault) {
    if (saveRootDir.empty() || rec.journeyId.empty()) return false;
    if (rec.journeyId.find('\0') != std::string::npos) return false;
    if (isRecoveryWritesBlockedForDir(saveRootDir)) return false;

    bool renameSucceeded = false;
    if (!writeActiveJourneyRecordAtomic(saveRootDir, rec, fault, renameSucceeded)) {
        if (renameSucceeded) {
            setRecoveryWritesBlockedForDir(
                saveRootDir, true,
                "Active journey identity durability/read-back verification failed after rename.");
        }
        return false;
    }

    const std::string canon = canonicalizeSaveDir(saveRootDir);
    {
        std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
        g_activeJourneyByDir[canon] = rec;
    }
    return true;
}

bool archiveJourneySlotFiles(const std::string& saveRootDir,
                             const ActiveJourneyRecord& ownerRec,
                             std::string& outArchiveRelDir,
                             bool& outArchivedAny,
                             FaultInjectionPoint fault) {
    outArchiveRelDir.clear();
    outArchivedAny = false;
    if (saveRootDir.empty() || !isSafeJourneyIdToken(ownerRec.journeyId)) return false;

    std::vector<std::string> presentFiles;
    std::error_code ec;
    for (const char* name : kJourneySlotFiles) {
        const std::filesystem::path p = std::filesystem::path(saveRootDir) / name;
        if (std::filesystem::exists(p, ec) && std::filesystem::is_regular_file(p, ec)) {
            presentFiles.emplace_back(name);
        }
    }
    // Empty slots also need a durable rollback manifest.

    const std::string relDir = std::string(JOURNEY_ARCHIVES_DIR) + "/" + ownerRec.journeyId;
    const std::filesystem::path archDir = std::filesystem::path(saveRootDir) / relDir;
    std::filesystem::create_directories(archDir, ec);
    if (ec) return false;

    // Only inject archive write faults when explicitly testing storage write errors.
    const FaultInjectionPoint archFault =
        (fault == FaultInjectionPoint::OUT_OF_SPACE ||
         fault == FaultInjectionPoint::WRITE_FAILURE ||
         fault == FaultInjectionPoint::TRUNCATED_TEMP)
            ? fault
            : FaultInjectionPoint::NONE;

    std::string manifest = "{";
    manifest += "\"schemaVersion\":1,";
    manifest += "\"journeyId\":\"" + jsonEscape(ownerRec.journeyId) + "\",";
    manifest += "\"legacyUnverifiedOrigin\":" + std::string(ownerRec.legacyUnverifiedOrigin ? "true" : "false") + ",";
    manifest += "\"rmsInitialized\":" + std::string(ownerRec.rmsInitialized ? "true" : "false") + ",";
    manifest += "\"hdInitialized\":" + std::string(ownerRec.hdInitialized ? "true" : "false") + ",";
    manifest += "\"files\":{";

    bool first = true;
    for (const std::string& name : presentFiles) {
        std::vector<uint8_t> srcBytes;
        const std::filesystem::path srcPath = std::filesystem::path(saveRootDir) / name;
        if (!readFileFully(srcPath.string(), srcBytes)) return false;
        const uint64_t expectedHash = computeBytesFnv1a64(srcBytes);

        const std::filesystem::path dstTmp = archDir / (name + ".tmp");
        const std::filesystem::path dstFinal = archDir / name;
        if (!writeFileFullyWithSync(dstTmp.string(), srcBytes, archFault)) {
            std::filesystem::remove(dstTmp, ec);
            return false;
        }
        std::vector<uint8_t> rb;
        if (!readFileFully(dstTmp.string(), rb) || rb.size() != srcBytes.size() ||
            computeBytesFnv1a64(rb) != expectedHash) {
            std::filesystem::remove(dstTmp, ec);
            return false;
        }
        if (::rename(dstTmp.string().c_str(), dstFinal.string().c_str()) != 0) {
            std::filesystem::remove(dstTmp, ec);
            return false;
        }

        if (!first) manifest += ",";
        first = false;
        manifest += "\"" + jsonEscape(name) + "\":{\"bytes\":" + std::to_string(srcBytes.size()) +
                    ",\"fnv1a64\":\"" + toHex64(expectedHash) + "\"}";
    }
    manifest += "}}";

    std::vector<uint8_t> mBytes(manifest.begin(), manifest.end());
    const std::filesystem::path mTmp = archDir / "manifest.json.tmp";
    const std::filesystem::path mFinal = archDir / "manifest.json";
    if (!writeFileFullyWithSync(mTmp.string(), mBytes, archFault)) {
        std::filesystem::remove(mTmp, ec);
        return false;
    }
    std::vector<uint8_t> mRb;
    if (!readFileFully(mTmp.string(), mRb) || mRb != mBytes) {
        std::filesystem::remove(mTmp, ec);
        return false;
    }
    if (::rename(mTmp.string().c_str(), mFinal.string().c_str()) != 0) {
        std::filesystem::remove(mTmp, ec);
        return false;
    }
    if (!fsyncDirectory(archDir.string(), FaultInjectionPoint::NONE)) return false;

    outArchiveRelDir = relDir;
    outArchivedAny = true;
    return true;
}

bool verifyJourneyArchiveManifest(const std::string& saveRootDir,
                                  const std::string& archiveRelDir,
                                  std::string& outManifestText,
                                  std::vector<std::string>& outVerifiedFiles,
                                  std::string& outError) {
    outManifestText.clear();
    outVerifiedFiles.clear();
    outError.clear();
    if (saveRootDir.empty() || archiveRelDir.empty()) {
        outError = "Empty archive path.";
        return false;
    }
    if (archiveRelDir.find("..") != std::string::npos || archiveRelDir[0] == '/') {
        outError = "Unsafe archive relative path.";
        return false;
    }
    const std::filesystem::path archDir = std::filesystem::path(saveRootDir) / archiveRelDir;
    const std::filesystem::path mPath = archDir / "manifest.json";
    std::vector<uint8_t> mRaw;
    if (!readFileFully(mPath.string(), mRaw) || mRaw.empty()) {
        outError = "Missing archive manifest.json.";
        return false;
    }
    outManifestText.assign(mRaw.begin(), mRaw.end());
    std::string jErr;
    if (!isValidJsonObject(outManifestText, jErr)) {
        outError = "Corrupt archive manifest.json: " + jErr;
        return false;
    }
    std::string jid;
    if (!jsonExtractString(outManifestText, "journeyId", jid) || !isSafeJourneyIdToken(jid) ||
        archiveRelDir != std::string(JOURNEY_ARCHIVES_DIR) + "/" + jid) {
        outError = "Archive owner mismatch.";
        return false;
    }

    // Verify each known slot file present in manifest
    for (const char* name : kJourneySlotFiles) {
        const std::string needle = std::string("\"") + name + "\":{";
        const size_t pos = outManifestText.find(needle);
        if (pos == std::string::npos) continue;
        const size_t endObj = outManifestText.find('}', pos + needle.size());
        if (endObj == std::string::npos) {
            outError = std::string("Malformed manifest entry for ") + name;
            return false;
        }
        const std::string sub = outManifestText.substr(pos + needle.size() - 1, endObj - (pos + needle.size() - 1) + 1);
        uint64_t expectedBytes = 0;
        std::string expectedHash;
        if (!jsonExtractUint64(sub, "bytes", expectedBytes) ||
            !jsonExtractString(sub, "fnv1a64", expectedHash) || expectedHash.empty()) {
            outError = std::string("Incomplete manifest entry for ") + name;
            return false;
        }
        std::vector<uint8_t> fRaw;
        if (!readFileFully((archDir / name).string(), fRaw) ||
            fRaw.size() != expectedBytes ||
            toHex64(computeBytesFnv1a64(fRaw)) != expectedHash) {
            outError = std::string("Archive file checksum/size mismatch for ") + name;
            return false;
        }
        outVerifiedFiles.emplace_back(name);
    }
    return true;
}

void clearActiveSlotFilesOnDisk(const std::string& saveRootDir, bool clearHd, bool clearRms) {
    std::error_code ec;
    if (clearHd) {
        std::filesystem::remove(std::filesystem::path(saveRootDir) / "expansion_huyet_nguyet.json", ec);
        std::filesystem::remove(std::filesystem::path(saveRootDir) / "expansion_huyet_nguyet.bak.json", ec);
        std::filesystem::remove(std::filesystem::path(saveRootDir) / "unified_journey_link.json", ec);
    }
    if (clearRms) {
        std::filesystem::remove(std::filesystem::path(saveRootDir) / "rms_bmluamFzYXZl", ec);
        std::filesystem::remove(std::filesystem::path(saveRootDir) / "rms_c2F2ZWQ", ec);
    }
    fsyncDirectory(saveRootDir, FaultInjectionPoint::NONE);
}
} // namespace

void setRecoveryWritesBlockedForDir(const std::string& saveRootDir, bool blocked, const std::string& reason) {
    if (saveRootDir.empty()) return;
    const std::string canon = canonicalizeSaveDir(saveRootDir);
    std::lock_guard<std::mutex> lk(g_recoveryBlockMutex);
    if (blocked) {
        g_blockedDirs[canon] = reason.empty() ? "Recovery failed; writes blocked." : reason;
    } else {
        g_blockedDirs.erase(canon);
    }
}

static bool restorePending(const std::string& root) {
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(root) / "journey_restore.pending", ec) || ec;
}

bool isRecoveryWritesBlockedForDir(const std::string& saveRootDir) {
    if (!saveRootDir.empty() && restorePending(saveRootDir)) return true;
    if (saveRootDir.empty()) return false;
    const std::string canon = canonicalizeSaveDir(saveRootDir);
    std::lock_guard<std::mutex> lk(g_recoveryBlockMutex);
    return g_blockedDirs.find(canon) != g_blockedDirs.end();
}

std::string getRecoveryBlockReasonForDir(const std::string& saveRootDir) {
    if (saveRootDir.empty()) return "";
    const std::string canon = canonicalizeSaveDir(saveRootDir);
    std::lock_guard<std::mutex> lk(g_recoveryBlockMutex);
    auto it = g_blockedDirs.find(canon);
    return (it != g_blockedDirs.end()) ? it->second : "";
}

bool isBoundSaveRootRecoveryBlocked() {
    const std::string bound = getBoundAndroidSaveRootDir();
    if (bound.empty()) return false;
    return isRecoveryWritesBlockedForDir(bound);
}

void clearRecoveryBlocksForTest() {
    std::lock_guard<std::mutex> lk(g_recoveryBlockMutex);
    g_blockedDirs.clear();
}

bool isActiveJourneyFileCorruptForDir(const std::string& saveRootDir) {
    if (saveRootDir.empty()) return false;
    ActiveJourneyRecord rec;
    bool fileExists = false;
    const bool ok = readActiveJourneyRecordInternal(saveRootDir, rec, fileExists);
    return fileExists && !ok;
}

bool readActiveJourneyRecordForDir(const std::string& saveRootDir, ActiveJourneyRecord& outRec) {
    outRec = ActiveJourneyRecord{};
    if (saveRootDir.empty()) return false;
    const std::string canon = canonicalizeSaveDir(saveRootDir);
    bool fileExists = false;
    if (readActiveJourneyRecordInternal(saveRootDir, outRec, fileExists)) {
        std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
        g_activeJourneyByDir[canon] = outRec;
        return true;
    }
    if (fileExists) {
        {
            std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
            g_activeJourneyByDir.erase(canon);
        }
        setRecoveryWritesBlockedForDir(
            saveRootDir, true,
            "Corrupt active_journey_identity.json on disk; blocking writes.");
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
        auto it = g_activeJourneyByDir.find(canon);
        if (it != g_activeJourneyByDir.end() && !it->second.journeyId.empty()) {
            outRec = it->second;
            return true;
        }
    }
    return false;
}

bool bindActiveJourneyIdForDir(const std::string& saveRootDir,
                               const std::string& journeyId,
                               FaultInjectionPoint fault) {
    if (saveRootDir.empty() || journeyId.empty()) return false;
    ActiveJourneyRecord rec;
    std::error_code ec;
    const bool hasRms = std::filesystem::exists(std::filesystem::path(saveRootDir) / "rms_bmluamFzYXZl", ec) ||
                        std::filesystem::exists(std::filesystem::path(saveRootDir) / "rms_c2F2ZWQ", ec);
    const bool hasHd = std::filesystem::exists(std::filesystem::path(saveRootDir) / "expansion_huyet_nguyet.json", ec);
    rec.schemaVersion = 2;
    rec.journeyId = journeyId;
    rec.legacyUnverifiedOrigin = (hasRms || hasHd);
    rec.rmsInitialized = hasRms;
    rec.hdInitialized = hasHd;
    return bindActiveJourneyRecordInternal(saveRootDir, rec, fault);
}

std::string getBoundActiveJourneyIdForDir(const std::string& saveRootDir) {
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec)) return "";
    return rec.journeyId;
}

std::string resolveOrCreateActiveJourneyId(const std::string& saveRootDir) {
    if (saveRootDir.empty()) return "";
    if (isActiveJourneyFileCorruptForDir(saveRootDir)) {
        setRecoveryWritesBlockedForDir(
            saveRootDir, true,
            "Corrupt active_journey_identity.json on disk; refusing to fabricate journeyId.");
        return "";
    }
    std::string existing = getBoundActiveJourneyIdForDir(saveRootDir);
    if (!existing.empty()) return existing;

    std::error_code ec;
    const bool hasRms = std::filesystem::exists(std::filesystem::path(saveRootDir) / "rms_bmluamFzYXZl", ec) ||
                        std::filesystem::exists(std::filesystem::path(saveRootDir) / "rms_c2F2ZWQ", ec);
    const bool hasHd = std::filesystem::exists(std::filesystem::path(saveRootDir) / "expansion_huyet_nguyet.json", ec);

    auto makeInitialRec = [&](const std::string& jid) {
        ActiveJourneyRecord r;
        r.schemaVersion = 2;
        r.journeyId = jid;
        r.legacyUnverifiedOrigin = (hasRms || hasHd);
        r.rmsInitialized = hasRms;
        r.hdInitialized = hasHd;
        return r;
    };

    // Check unified_journey_link.json if present
    {
        std::vector<uint8_t> raw;
        const std::string linkPath = (std::filesystem::path(saveRootDir) / "unified_journey_link.json").string();
        if (readFileFully(linkPath, raw)) {
            std::string text(raw.begin(), raw.end());
            std::string err, jid;
            if (isValidJsonObject(text, err) && jsonExtractString(text, "journeyId", jid) && !jid.empty()) {
                if (isRecoveryWritesBlockedForDir(saveRootDir)) return jid;
                return bindActiveJourneyRecordInternal(saveRootDir, makeInitialRec(jid), FaultInjectionPoint::NONE) ? jid : "";
            }
        }
    }
    // Check post_mumutaro_state.json if present
    {
        std::vector<uint8_t> raw;
        const std::string pmPath = (std::filesystem::path(saveRootDir) / "post_mumutaro_state.json").string();
        if (readFileFully(pmPath, raw)) {
            std::string text(raw.begin(), raw.end());
            std::string err, jid;
            if (isValidJsonObject(text, err) && jsonExtractString(text, "journeyId", jid) && !jid.empty()) {
                if (isRecoveryWritesBlockedForDir(saveRootDir)) return jid;
                return bindActiveJourneyRecordInternal(saveRootDir, makeInitialRec(jid), FaultInjectionPoint::NONE) ? jid : "";
            }
        }
    }
    if (isRecoveryWritesBlockedForDir(saveRootDir)) return "";

    std::vector<uint8_t> rmsBytes;
    const std::string rmsPath = (std::filesystem::path(saveRootDir) / "rms_bmluamFzYXZl").string();
    std::string derived;
    if (readFileFully(rmsPath, rmsBytes) && !rmsBytes.empty()) {
        derived = "JOURNEY_ORIG_" + toHex64(computeBytesFnv1a64(rmsBytes));
    } else {
        const std::string canon = canonicalizeSaveDir(saveRootDir);
        derived = "JOURNEY_BOUND_" + toHex64(computeBytesFnv1a64(canon));
    }
    return bindActiveJourneyRecordInternal(saveRootDir, makeInitialRec(derived), FaultInjectionPoint::NONE) ? derived : "";
}

std::string startNewJourneyIsolated(const std::string& saveRootDir,
                                    const std::string& entropyTag,
                                    FaultInjectionPoint fault) {
    if (saveRootDir.empty()) return "";
    SaveTransactionManager guard(saveRootDir);
    if (!guard.tryAcquireAutosaveLock() || isRecoveryWritesBlockedForDir(saveRootDir)) return "";
    if (isActiveJourneyFileCorruptForDir(saveRootDir)) {
        setRecoveryWritesBlockedForDir(
            saveRootDir, true,
            "Corrupt active_journey_identity.json; refusing New Game isolation.");
        return "";
    }

    ActiveJourneyRecord prevRec;
    if (!readActiveJourneyRecordForDir(saveRootDir, prevRec) || prevRec.journeyId.empty()) {
        const std::string resolved = resolveOrCreateActiveJourneyId(saveRootDir);
        if (resolved.empty() || !readActiveJourneyRecordForDir(saveRootDir, prevRec)) {
            return "";
        }
    }
    const std::string prev = prevRec.journeyId;
    const std::string canon = canonicalizeSaveDir(saveRootDir);
    uint64_t seq = 0;
    {
        std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
        seq = ++g_newJourneyCounter;
    }

    // Step 1: Preserve previous character's RMS, HD main, HD .bak, and link into BOTH
    //         a verified backup snapshot AND a restorable per-journey archive BEFORE switching ID.
    std::vector<std::string> filesToPreserve;
    for (const char* name : kJourneySlotFiles) {
        std::error_code ec;
        const std::filesystem::path p = std::filesystem::path(saveRootDir) / name;
        if (std::filesystem::exists(p, ec) && std::filesystem::is_regular_file(p, ec)) {
            filesToPreserve.emplace_back(name);
        }
    }

    std::string archiveRelDir;
    bool archivedAny = false;
    if (!filesToPreserve.empty()) {
        SaveSnapshotManager snapMgr(saveRootDir);
        SnapshotManifest manifest;
        const std::string snapTxId = "NEW_GAME_PRESERVE_" + toHex64(computeBytesFnv1a64(canon + "|" + prev + "|" + std::to_string(seq)));
        const FaultInjectionPoint snapFault = (fault == FaultInjectionPoint::OUT_OF_SPACE)
            ? FaultInjectionPoint::OUT_OF_SPACE : FaultInjectionPoint::NONE;
        std::string snapErr;
        if (!snapMgr.captureSnapshot(seq, snapTxId, filesToPreserve, manifest, snapErr, snapFault)) {
            return "";
        }
        if (!archiveJourneySlotFiles(saveRootDir, prevRec, archiveRelDir, archivedAny, fault)) {
            return "";
        }
        // Double-check the archive manifest before proceeding to Step 2.
        std::string mText, vErr;
        std::vector<std::string> vFiles;
        if (archivedAny && !verifyJourneyArchiveManifest(saveRootDir, archiveRelDir, mText, vFiles, vErr)) {
            return "";
        }
    }

    std::string seed = canon + "|" + entropyTag + "|" + prev + "|" + std::to_string(seq);
    std::string nextId = "JOURNEY_NEW_" + toHex64(computeBytesFnv1a64(seed));
    if (nextId == prev) {
        nextId += "_" + std::to_string(seq);
    }

    // Step 2: Atomically switch active_journey_identity.json to B (with fresh hdInitialized=false, rmsInitialized=false).
    ActiveJourneyRecord nextRec;
    nextRec.schemaVersion = 2;
    nextRec.journeyId = nextId;
    nextRec.previousJourneyId = prev;
    nextRec.previousArchiveDir = archivedAny ? archiveRelDir : "";
    nextRec.legacyUnverifiedOrigin = false;
    nextRec.rmsInitialized = false;
    nextRec.hdInitialized = false;

    const FaultInjectionPoint bindFault =
        (fault == FaultInjectionPoint::KILL_AFTER_COMMIT || fault == FaultInjectionPoint::KILL_BEFORE_JOURNAL_CLEAR)
            ? FaultInjectionPoint::NONE
            : fault;
    if (!bindActiveJourneyRecordInternal(saveRootDir, nextRec, bindFault)) {
        return "";
    }

    // Step 3: Clear active-slot files of A (A's verified copy is already durable in unified_journeys/<prev>/ and unified_backups/).
    // If fault simulates power loss right after Step 2, skip Step 3 so recovery & ownership gates can be tested!
    if (fault == FaultInjectionPoint::KILL_AFTER_COMMIT || fault == FaultInjectionPoint::KILL_BEFORE_JOURNAL_CLEAR) {
        return nextId;
    }

    if (archivedAny) {
        clearActiveSlotFilesOnDisk(saveRootDir, true, true);
    }
    return nextId;
}

bool markActiveJourneyHdInitialized(const std::string& saveRootDir, const std::string& journeyId) {
    if (saveRootDir.empty() || journeyId.empty()) return false;
    if (isRecoveryWritesBlockedForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec) || rec.journeyId != journeyId) {
        return false;
    }
    if (rec.hdInitialized) return true;
    rec.hdInitialized = true;
    return bindActiveJourneyRecordInternal(saveRootDir, rec, FaultInjectionPoint::NONE);
}

bool markActiveJourneyRmsInitialized(const std::string& saveRootDir, const std::string& journeyId) {
    if (saveRootDir.empty() || journeyId.empty()) return false;
    if (isRecoveryWritesBlockedForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec) || rec.journeyId != journeyId) {
        return false;
    }
    if (rec.rmsInitialized) return true;
    rec.rmsInitialized = true;
    return bindActiveJourneyRecordInternal(saveRootDir, rec, FaultInjectionPoint::NONE);
}

bool isActiveJourneyHdInitializedForDir(const std::string& saveRootDir) {
    if (saveRootDir.empty() || isActiveJourneyFileCorruptForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec)) return false;
    return rec.hdInitialized;
}

bool isActiveJourneyRmsInitializedForDir(const std::string& saveRootDir) {
    if (saveRootDir.empty() || isActiveJourneyFileCorruptForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec)) return false;
    return rec.rmsInitialized;
}

bool canLoadHdSaveForActiveJourney(const std::string& saveRootDir, const std::string& hdJsonText) {
    if (isRecoveryWritesBlockedForDir(saveRootDir)) return false;
    if (saveRootDir.empty() || hdJsonText.empty()) return false;
    if (isActiveJourneyFileCorruptForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec) || rec.journeyId.empty()) return false;
    if (!rec.hdInitialized) return false;

    std::string jErr;
    if (!isValidJsonObject(hdJsonText, jErr)) return false;

    std::string fileJid;
    if (jsonExtractString(hdJsonText, "journeyId", fileJid) && !fileJid.empty()) {
        return fileJid == rec.journeyId;
    }
    // Unstamped legacy HD save: ONLY loadable by the original pre-B3 legacy journey, NEVER by a new journey B!
    return rec.legacyUnverifiedOrigin;
}

bool stampJourneyIdIntoHdJson(const std::string& hdJsonText, const std::string& journeyId, std::string& outJson) {
    outJson.clear();
    if (hdJsonText.empty() || journeyId.empty()) return false;
    std::string jErr;
    if (!isValidJsonObject(hdJsonText, jErr)) return false;

    std::string existingJid;
    if (jsonExtractString(hdJsonText, "journeyId", existingJid) && !existingJid.empty()) {
        if (existingJid != journeyId) {
            return false; // Refuse to overwrite/adopt another journey's HD save!
        }
        outJson = hdJsonText;
        return true;
    }

    const size_t openBrace = hdJsonText.find('{');
    if (openBrace == std::string::npos) return false;
    size_t nextNonWs = openBrace + 1;
    while (nextNonWs < hdJsonText.size() &&
           (hdJsonText[nextNonWs] == ' ' || hdJsonText[nextNonWs] == '\t' ||
            hdJsonText[nextNonWs] == '\r' || hdJsonText[nextNonWs] == '\n')) {
        ++nextNonWs;
    }
    const bool isEmptyObj = (nextNonWs < hdJsonText.size() && hdJsonText[nextNonWs] == '}');
    std::string stamped = hdJsonText.substr(0, openBrace + 1);
    stamped += "\"journeyId\":\"" + jsonEscape(journeyId) + "\"";
    if (!isEmptyObj) stamped += ",";
    stamped += hdJsonText.substr(openBrace + 1);

    if (!isValidJsonObject(stamped, jErr)) return false;
    outJson = std::move(stamped);
    return true;
}

bool finishPendingNewGameSlotCleanup(const std::string& saveRootDir) {
    if (saveRootDir.empty() || isRecoveryWritesBlockedForDir(saveRootDir)) return false;
    if (isActiveJourneyFileCorruptForDir(saveRootDir)) return false;
    ActiveJourneyRecord rec;
    if (!readActiveJourneyRecordForDir(saveRootDir, rec) || rec.journeyId.empty()) return true;
    if (rec.legacyUnverifiedOrigin || rec.previousArchiveDir.empty()) return true;
    if (rec.hdInitialized && rec.rmsInitialized) return true;

    std::string mText, vErr;
    std::vector<std::string> vFiles;
    if (!verifyJourneyArchiveManifest(saveRootDir, rec.previousArchiveDir, mText, vFiles, vErr)) {
        // Archive is missing or corrupt — NEVER delete active-slot files without verified archive!
        return false;
    }
    clearActiveSlotFilesOnDisk(saveRootDir, !rec.hdInitialized, !rec.rmsInitialized);
    return true;
}

namespace {
namespace pathfs = std::filesystem;
using FaultPoint = FaultInjectionPoint;

struct SlotImage {
    std::string manifest;
    std::vector<std::string> files;
    std::vector<std::vector<uint8_t>> bytes;
    bool load(const std::string& root, const std::string& id, std::string& error) {
        const auto rel = std::string(JOURNEY_ARCHIVES_DIR) + "/" + id;
        if (!isSafeJourneyIdToken(id) ||
            !verifyJourneyArchiveManifest(root, rel, manifest, files, error)) return false;
        for (const auto& name : files) {
            bytes.emplace_back();
            if (!readFileFully((pathfs::path(root)/rel/name).string(), bytes.back())) return false;
            if (name.find("expansion_huyet_nguyet") == 0 || name == "unified_journey_link.json") {
                const std::string text(bytes.back().begin(), bytes.back().end());
                std::string owner;
                if (jsonExtractString(text, "journeyId", owner) && owner != id) {
                    error = "Foreign journey in archive";
                    return false;
                }
            }
        }
        return true;
    }
    bool install(const std::string& root, FaultPoint fault) const {
        for (const auto name : kJourneySlotFiles) {
            auto pos = std::find(files.begin(), files.end(), name);
            const auto dst = pathfs::path(root)/name;
            if (pos == files.end()) {
                if (::unlink(dst.c_str()) && errno != ENOENT) return false;
            } else {
                const auto& data = bytes.at(pos-files.begin());
                const auto tmp = dst.string()+".rstmp";
                std::vector<uint8_t> check;
                if (!writeFileFullyWithSync(tmp,data,fault) || !readFileFully(tmp,check) ||
                    check != data || ::rename(tmp.c_str(),dst.c_str()) ||
                    !readFileFully(dst.string(),check) || check != data) return false;
            }
            if (fault == FaultPoint::KILL_MID_COMMIT_REPLACE || fault == FaultPoint::KILL_MID_RECOVERY) return false;
        }
        return fsyncDirectory(root,FaultPoint::NONE);
    }
};

bool finishRestore(const std::string& root) {
    if (!fsyncDirectory(root,FaultPoint::NONE) ||
        ::unlink((pathfs::path(root)/"journey_restore.pending").c_str()) ||
        !fsyncDirectory(root,FaultPoint::NONE)) {
        setRecoveryWritesBlockedForDir(root,true,"Cannot finalize restore");
        return false;
    }
    ActiveJourneyRecord refreshed;
    return readActiveJourneyRecordForDir(root,refreshed);
}
} // namespace

// ID is the commit point. Until it changes the previous archive is authoritative.
bool recoverPendingRestore(const std::string& root, std::string& error, FaultPoint fault) {
    if (!restorePending(root)) return true;
    SaveTransactionManager guard(root);
    error = "Busy or invalid restore journal";
    std::error_code ec;
    if (!guard.tryAcquireAutosaveLock() || pathfs::exists(guard.journalPath(),ec) || ec) return false;
    if (!restorePending(root)) return true;
    std::vector<uint8_t> raw;
    if (!readFileFully((pathfs::path(root)/"journey_restore.pending").string(),raw)) return false;
    const std::string text(raw.begin(),raw.end());
    const auto split = text.find('\n');
    if (split == std::string::npos) return false;
    const auto from = text.substr(0,split), to = text.substr(split+1);
    ActiveJourneyRecord rec;
    bool exists = false;
    if (!isSafeJourneyIdToken(from) || !isSafeJourneyIdToken(to) || from == to ||
        !readActiveJourneyRecordInternal(root,rec,exists) || !exists ||
        (rec.journeyId != from && rec.journeyId != to)) return false;
    SlotImage image;
    return image.load(root,rec.journeyId,error) && image.install(root,fault) && finishRestore(root);
}

bool restoreArchivedJourney(const std::string& root,const std::string& target,
                            std::string& error,FaultPoint fault) {
    error = "Restore unavailable";
    if (root.empty() || !isSafeJourneyIdToken(target)) return false;
    SaveTransactionManager guard(root);
    std::error_code ec;
    ActiveJourneyRecord old;
    bool exists = false;
    if (!guard.tryAcquireAutosaveLock() || isRecoveryWritesBlockedForDir(root) ||
        pathfs::exists(guard.journalPath(),ec) || ec ||
        !readActiveJourneyRecordInternal(root,old,exists) || !exists) return false;
    if (old.journeyId == target) { error.clear(); return true; }
    SlotImage next, previous;
    std::string archive;
    bool saved = false;
    if (!next.load(root,target,error) ||
        !archiveJourneySlotFiles(root,old,archive,saved,fault) || !saved ||
        !fsyncDirectory((pathfs::path(root)/JOURNEY_ARCHIVES_DIR).string(),FaultPoint::NONE) ||
        !previous.load(root,old.journeyId,error)) return false;
    ActiveJourneyRecord rec;
    rec.schemaVersion = 2;
    rec.journeyId = target;
    rec.previousJourneyId = old.journeyId;
    rec.previousArchiveDir = archive;
    if (!jsonExtractBool(next.manifest,"legacyUnverifiedOrigin",rec.legacyUnverifiedOrigin) ||
        !jsonExtractBool(next.manifest,"rmsInitialized",rec.rmsInitialized) ||
        !jsonExtractBool(next.manifest,"hdInitialized",rec.hdInitialized)) return false;
    const auto journal = (pathfs::path(root)/"journey_restore.pending").string();
    const auto text = old.journeyId+"\n"+target;
    const std::vector<uint8_t> bytes(text.begin(),text.end());
    std::vector<uint8_t> check;
    error = "Restore journal write failed";
    if (!writeFileFullyWithSync(journal+".tmp",bytes,fault) ||
        !readFileFully(journal+".tmp",check) || check != bytes ||
        ::rename((journal+".tmp").c_str(),journal.c_str()) ||
        !fsyncDirectory(root,FaultPoint::NONE)) return false;
    error = "Restore interrupted; recover on startup";
    if (fault == FaultPoint::KILL_BEFORE_COMMIT) return false;
    bool renamed = false;
    if (!next.install(root,fault) ||
        !writeActiveJourneyRecordAtomic(root,rec,fault,renamed,true)) {
        // A failed fsync after rename is ambiguous. Leave the journal for boot.
        if (!renamed && fault != FaultPoint::KILL_MID_COMMIT_REPLACE &&
            fault != FaultPoint::KILL_MID_RECOVERY &&
            previous.install(root,FaultPoint::NONE) && finishRestore(root))
            error = "Restore rolled back";
        return false;
    }
    if (fault == FaultPoint::KILL_AFTER_COMMIT || !finishRestore(root)) return false;
    error.clear();
    return true;
}

void clearActiveJourneyBindingsForTest() {
    std::lock_guard<std::mutex> lk(g_activeJourneyMutex);
    g_activeJourneyByDir.clear();
}
} // namespace ns3unified
