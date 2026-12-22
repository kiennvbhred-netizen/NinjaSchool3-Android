#include "expansion_progress_adapter.hpp"
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace ns3unified {

namespace {

struct JVal {
    enum Type { J_NULL, J_BOOL, J_INT, J_DOUBLE, J_STRING, J_ARRAY, J_OBJECT } type = J_NULL;
    bool b = false;
    int64_t i = 0;
    double d = 0.0;
    std::string s;
    std::vector<JVal> arr;
    std::map<std::string, JVal> obj;

    const JVal* get(const std::string& k) const {
        if (type != J_OBJECT) return nullptr;
        auto it = obj.find(k);
        return (it != obj.end()) ? &it->second : nullptr;
    }
};

class StrictJsonParser {
public:
    explicit StrictJsonParser(const std::string& src) : s_(src) {}

    bool parse(JVal& out) {
        skipWs();
        if (!parseValue(out, 0)) return false;
        skipWs();
        if (pos_ != s_.size()) {
            error_ = "Trailing garbage after JSON root.";
            return false;
        }
        return true;
    }

    bool hasDuplicateKey() const { return dupKey_; }
    const std::string& duplicateKeyName() const { return dupKeyName_; }
    const std::string& error() const { return error_; }

private:
    static constexpr int MAX_DEPTH = 48;
    const std::string& s_;
    size_t pos_ = 0;
    bool dupKey_ = false;
    std::string dupKeyName_;
    std::string error_;

    void skipWs() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r')) {
            ++pos_;
        }
    }

    bool parseValue(JVal& out, int depth) {
        if (depth > MAX_DEPTH) {
            error_ = "JSON nesting depth exceeded.";
            return false;
        }
        skipWs();
        if (pos_ >= s_.size()) {
            error_ = "Unexpected end of JSON.";
            return false;
        }
        char c = s_[pos_];
        if (c == '{') return parseObject(out, depth + 1);
        if (c == '[') return parseArray(out, depth + 1);
        if (c == '"') {
            out.type = JVal::J_STRING;
            return parseString(out.s);
        }
        if (c == 't' && s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out.type = JVal::J_BOOL;
            out.b = true;
            return true;
        }
        if (c == 'f' && s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out.type = JVal::J_BOOL;
            out.b = false;
            return true;
        }
        if (c == 'n' && s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out.type = JVal::J_NULL;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNumber(out);
        }
        error_ = "Unexpected character in JSON.";
        return false;
    }

    bool parseString(std::string& out) {
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) {
                error_ = "Unescaped control char in JSON string.";
                return false;
            }
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    error_ = "Incomplete escape in JSON string.";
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
                    case 'u': {
                        if (pos_ + 4 > s_.size()) {
                            error_ = "Invalid unicode escape.";
                            return false;
                        }
                        uint32_t cp = 0;
                        for (int k = 0; k < 4; ++k) {
                            char h = s_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(10 + h - 'a');
                            else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(10 + h - 'A');
                            else {
                                error_ = "Invalid hex digit in unicode escape.";
                                return false;
                            }
                        }
                        if (cp < 0x80) {
                            out.push_back(static_cast<char>(cp));
                        } else if (cp < 0x800) {
                            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                        break;
                    }
                    default:
                        error_ = "Unsupported escape char.";
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        error_ = "Unterminated JSON string.";
        return false;
    }

    bool parseNumber(JVal& out) {
        size_t start = pos_;
        if (s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            error_ = "Invalid number.";
            return false;
        }
        if (s_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        bool isFloat = false;
        if (pos_ < s_.size() && s_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                error_ = "Invalid fractional number.";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                error_ = "Invalid exponent.";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        std::string token = s_.substr(start, pos_ - start);
        if (!isFloat) {
            errno = 0;
            char* endPtr = nullptr;
            long long v = std::strtoll(token.c_str(), &endPtr, 10);
            if (errno == ERANGE || endPtr != token.c_str() + token.size()) {
                error_ = "Integer overflow in JSON number: " + token;
                return false;
            }
            out.type = JVal::J_INT;
            out.i = static_cast<int64_t>(v);
            return true;
        }
        errno = 0;
        char* endPtr = nullptr;
        double dv = std::strtod(token.c_str(), &endPtr);
        if (errno == ERANGE || !std::isfinite(dv) || endPtr != token.c_str() + token.size()) {
            error_ = "Invalid floating point number: " + token;
            return false;
        }
        out.type = JVal::J_DOUBLE;
        out.d = dv;
        return true;
    }

    bool parseArray(JVal& out, int depth) {
        ++pos_; // skip '['
        out.type = JVal::J_ARRAY;
        out.arr.clear();
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            JVal elem;
            if (!parseValue(elem, depth)) return false;
            out.arr.push_back(std::move(elem));
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            error_ = "Expected ',' or ']' in array.";
            return false;
        }
        error_ = "Unterminated array.";
        return false;
    }

    bool parseObject(JVal& out, int depth) {
        ++pos_; // skip '{'
        out.type = JVal::J_OBJECT;
        out.obj.clear();
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            skipWs();
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                error_ = "Expected ':' after object key.";
                return false;
            }
            ++pos_;
            JVal val;
            if (!parseValue(val, depth)) return false;
            if (out.obj.find(key) != out.obj.end()) {
                dupKey_ = true;
                if (dupKeyName_.empty()) dupKeyName_ = key;
            }
            out.obj[key] = std::move(val);
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            error_ = "Expected ',' or '}' in object.";
            return false;
        }
        error_ = "Unterminated object.";
        return false;
    }
};

bool asStrictInt32(const JVal& v, int32_t& dst) {
    if (v.type != JVal::J_INT) return false;
    if (v.i < std::numeric_limits<int32_t>::min() || v.i > std::numeric_limits<int32_t>::max()) {
        return false;
    }
    dst = static_cast<int32_t>(v.i);
    return true;
}

ProgressTriState readOptionalBool(const JVal& obj, const std::string& key,
                                  std::vector<ProgressDiagnostic>& diags, bool& ok) {
    const JVal* v = obj.get(key);
    if (!v) return ProgressTriState::MISSING;
    if (v->type != JVal::J_BOOL) {
        ok = false;
        diags.push_back({
            "ERROR",
            "HD_BAD_BOOL_TYPE",
            key,
            "Expected boolean for field '" + key + "'."
        });
        return ProgressTriState::INVALID;
    }
    return v->b ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
}

bool isValidQuestStateString(const std::string& s) {
    return s == "LOCKED" || s == "AVAILABLE" || s == "ACTIVE" ||
           s == "READY_TO_TURN_IN" || s == "COMPLETED" || s == "SKIPPED_BYPASS";
}

} // namespace

const std::set<std::string>& ExpansionProgressAdapter::canonicalQuestIds() {
    static const std::set<std::string> kIds = []() {
        std::set<std::string> s;
        char buf[16];
        for (int i = 1; i <= 45; ++i) {
            std::snprintf(buf, sizeof(buf), "MQ_%03d", i);
            s.insert(buf);
        }
        for (int i = 1; i <= 33; ++i) {
            std::snprintf(buf, sizeof(buf), "SQ_%03d", i);
            s.insert(buf);
        }
        for (int i = 1; i <= 15; ++i) {
            std::snprintf(buf, sizeof(buf), "HQ_%03d", i);
            s.insert(buf);
        }
        return s;
    }();
    return kIds;
}

const std::set<std::string>& ExpansionProgressAdapter::canonicalRuntimeCutsceneIds() {
    static const std::set<std::string> kCutscenes = {
        "CS_00", "CS_01", "CS_02", "CS_03", "CS_04",
        "CS_05", "CS_06", "CS_07", "CS_08", "CS_09",
        "CS_10A", "CS_10B", "CS_11", "CS_12", "CS_13", "CS_14"
    };
    return kCutscenes;
}

bool ExpansionProgressAdapter::isCanonicalQuestId(const std::string& questId) {
    return canonicalQuestIds().count(questId) > 0;
}

bool ExpansionProgressAdapter::isCanonicalRuntimeCutsceneId(const std::string& csId) {
    return canonicalRuntimeCutsceneIds().count(csId) > 0;
}

ExpansionProgressSnapshot ExpansionProgressAdapter::fromJson(const std::string& jsonText,
                                                             const std::string& saveIdentifier,
                                                             bool isSynthetic) {
    ExpansionProgressSnapshot snap;
    snap.saveIdentifier = saveIdentifier;
    snap.isSyntheticTestData = isSynthetic;

    if (jsonText.empty()) {
        snap.present = false;
        snap.valid = false;
        return snap;
    }

    snap.present = true;
    StrictJsonParser parser(jsonText);
    JVal root;
    if (!parser.parse(root) || root.type != JVal::J_OBJECT) {
        snap.valid = false;
        snap.diagnostics.push_back({
            "ERROR",
            "HD_JSON_PARSE_ERROR",
            "expansion.json",
            "Failed to parse Huyet Nguyet HD save JSON: " + parser.error()
        });
        return snap;
    }

    bool ok = true;
    if (parser.hasDuplicateKey()) {
        snap.hasDuplicateJsonKeys = true;
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "HD_JSON_DUPLICATE_KEY",
            parser.duplicateKeyName(),
            "Duplicate JSON key detected: '" + parser.duplicateKeyName() + "'."
        });
    }

    // schemaVersion (1..4)
    if (const JVal* sv = root.get("schemaVersion")) {
        int32_t v = 0;
        if (!asStrictInt32(*sv, v) || v < ExpansionProgressSnapshot::MIN_SCHEMA_VERSION ||
            v > ExpansionProgressSnapshot::CURRENT_SCHEMA_VERSION) {
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "HD_SCHEMA_VERSION_INVALID",
                "schemaVersion",
                "HD schemaVersion must be integer in [1..4]."
            });
        } else {
            snap.schemaVersion = v;
            snap.isLegacySchema = (v < ExpansionProgressSnapshot::CURRENT_SCHEMA_VERSION);
        }
    } else {
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "HD_SCHEMA_VERSION_MISSING",
            "schemaVersion",
            "Missing required schemaVersion in HD save JSON."
        });
    }

    // mapId (101..112)
    if (const JVal* mv = root.get("mapId")) {
        int32_t m = 0;
        if (!asStrictInt32(*mv, m) || m < ExpansionProgressSnapshot::MIN_HD_MAP_ID ||
            m > ExpansionProgressSnapshot::MAX_HD_MAP_ID) {
            snap.mapIdState = ProgressTriState::INVALID;
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "HD_MAP_OUT_OF_RANGE",
                "mapId",
                "HD mapId out of valid range [101..112]."
            });
        } else {
            snap.mapId = m;
            snap.mapIdState = ProgressTriState::TRUE_STATE;
        }
    }

    snap.legacyChestOpenedState = readOptionalBool(root, "chestOpened", snap.diagnostics, ok);
    snap.legacyBossDefeatedState = readOptionalBool(root, "bossDefeated", snap.diagnostics, ok);

    if (const JVal* kv = root.get("killCount")) {
        int32_t kc = 0;
        if (!asStrictInt32(*kv, kc) || kc < 0) {
            snap.killCountState = ProgressTriState::INVALID;
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "HD_KILL_COUNT_INVALID",
                "killCount",
                "HD killCount must be a non-negative int32."
            });
        } else {
            snap.killCount = kc;
            snap.killCountState = (kc == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
        }
    }

    // Parse worldProgress
    if (const JVal* wp = root.get("worldProgress")) {
        if (wp->type != JVal::J_OBJECT) {
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "HD_WORLD_PROGRESS_BAD_TYPE",
                "worldProgress",
                "worldProgress must be a JSON object."
            });
        } else {
            snap.worldProgressPresent = true;
            if (const JVal* cm = wp->get("currentMapId")) {
                int32_t v = 0;
                if (!asStrictInt32(*cm, v) || v < 101 || v > 112) {
                    snap.wpCurrentMapIdState = ProgressTriState::INVALID;
                    ok = false;
                    snap.diagnostics.push_back({
                        "ERROR",
                        "HD_WP_MAP_INVALID",
                        "worldProgress.currentMapId",
                        "worldProgress.currentMapId out of range [101..112]."
                    });
                } else {
                    snap.wpCurrentMapId = v;
                    snap.wpCurrentMapIdState = ProgressTriState::TRUE_STATE;
                }
            }
            if (const JVal* rm = wp->get("respawnMapId")) {
                int32_t v = 0;
                if (!asStrictInt32(*rm, v) || v < 101 || v > 112) {
                    snap.respawnMapIdState = ProgressTriState::INVALID;
                    ok = false;
                    snap.diagnostics.push_back({
                        "ERROR",
                        "HD_WP_RESPAWN_MAP_INVALID",
                        "worldProgress.respawnMapId",
                        "worldProgress.respawnMapId out of range [101..112]."
                    });
                } else {
                    snap.respawnMapId = v;
                    snap.respawnMapIdState = ProgressTriState::TRUE_STATE;
                }
            }
            if (const JVal* rx = wp->get("respawnX")) {
                int32_t v = 0;
                if (asStrictInt32(*rx, v)) snap.respawnX = v;
            }
            if (const JVal* ry = wp->get("respawnY")) {
                int32_t v = 0;
                if (asStrictInt32(*ry, v)) snap.respawnY = v;
            }
            if (const JVal* lp = wp->get("lastPortalId")) {
                if (lp->type == JVal::J_STRING) snap.lastPortalId = lp->s;
                else {
                    ok = false;
                    snap.diagnostics.push_back({"ERROR", "HD_BAD_STRING", "worldProgress.lastPortalId", "Expected string."});
                }
            }

            auto readIntSet = [&](const char* key, std::set<int32_t>& dst, int32_t minV, int32_t maxV) {
                if (const JVal* a = wp->get(key)) {
                    if (a->type != JVal::J_ARRAY) {
                        ok = false;
                        snap.diagnostics.push_back({"ERROR", "HD_BAD_ARRAY", key, std::string("Expected array for ") + key});
                        return;
                    }
                    for (const auto& elem : a->arr) {
                        int32_t v = 0;
                        if (!asStrictInt32(elem, v) || v < minV || v > maxV) {
                            ok = false;
                            snap.diagnostics.push_back({"ERROR", "HD_INT_ELEM_INVALID", key, std::string("Out-of-range integer in ") + key});
                        } else {
                            dst.insert(v);
                        }
                    }
                }
            };

            auto readStrSet = [&](const char* key, std::set<std::string>& dst) {
                if (const JVal* a = wp->get(key)) {
                    if (a->type != JVal::J_ARRAY) {
                        ok = false;
                        snap.diagnostics.push_back({"ERROR", "HD_BAD_ARRAY", key, std::string("Expected array for ") + key});
                        return;
                    }
                    for (const auto& elem : a->arr) {
                        if (elem.type != JVal::J_STRING || elem.s.empty()) {
                            ok = false;
                            snap.diagnostics.push_back({"ERROR", "HD_STR_ELEM_INVALID", key, std::string("Invalid string element in ") + key});
                        } else {
                            dst.insert(elem.s);
                        }
                    }
                }
            };

            readIntSet("exploredMaps", snap.exploredMaps, 101, 112);
            readIntSet("openedChests", snap.openedChests, 1, 999999);
            readStrSet("completedInteractables", snap.completedInteractables);
            readStrSet("brokenCocoons", snap.brokenCocoons);
            readStrSet("openedShortcuts", snap.openedShortcuts);
            readStrSet("solvedMechanisms", snap.solvedMechanisms);
            readStrSet("visitedRooms", snap.visitedRooms);

            snap.spiderQueenDefeated = readOptionalBool(*wp, "spiderQueenDefeated", snap.diagnostics, ok);
            snap.hasPoisonSeal = readOptionalBool(*wp, "hasPoisonSeal", snap.diagnostics, ok);
            snap.spiderQueenRewardGranted = readOptionalBool(*wp, "spiderQueenRewardGranted", snap.diagnostics, ok);
            snap.ancientGuardianDefeated = readOptionalBool(*wp, "ancientGuardianDefeated", snap.diagnostics, ok);
            snap.hasBloodSeal = readOptionalBool(*wp, "hasBloodSeal", snap.diagnostics, ok);
            snap.hasSpiritSeal = readOptionalBool(*wp, "hasSpiritSeal", snap.diagnostics, ok);
            snap.ancientGuardianRewardGranted = readOptionalBool(*wp, "ancientGuardianRewardGranted", snap.diagnostics, ok);
            snap.vaultWardenDefeated = readOptionalBool(*wp, "vaultWardenDefeated", snap.diagnostics, ok);
            snap.caveShrineActivated = readOptionalBool(*wp, "caveShrineActivated", snap.diagnostics, ok);
            snap.blizzardSwordsmanDefeated = readOptionalBool(*wp, "blizzardSwordsmanDefeated", snap.diagnostics, ok);
            snap.mountainWinchUnlocked = readOptionalBool(*wp, "mountainWinchUnlocked", snap.diagnostics, ok);
            snap.wolfGodDefeated = readOptionalBool(*wp, "wolfGodDefeated", snap.diagnostics, ok);
            snap.wolfGodRewardGranted = readOptionalBool(*wp, "wolfGodRewardGranted", snap.diagnostics, ok);

            if (const JVal* cm = wp->get("caveMirrorAngles")) {
                if (cm->type != JVal::J_ARRAY || cm->arr.size() != 3) {
                    ok = false;
                    snap.diagnostics.push_back({
                        "ERROR",
                        "HD_MIRROR_ANGLES_INVALID",
                        "worldProgress.caveMirrorAngles",
                        "caveMirrorAngles must be an array of exactly 3 ints in [0..3]."
                    });
                } else {
                    bool anglesOk = true;
                    for (size_t i = 0; i < 3; ++i) {
                        int32_t ang = 0;
                        if (!asStrictInt32(cm->arr[i], ang) || ang < 0 || ang > 3) {
                            anglesOk = false;
                        } else {
                            snap.caveMirrorAngles[i] = ang;
                        }
                    }
                    if (!anglesOk) {
                        ok = false;
                        snap.diagnostics.push_back({
                            "ERROR",
                            "HD_MIRROR_ANGLE_RANGE",
                            "worldProgress.caveMirrorAngles",
                            "Each caveMirrorAngles element must be int in [0..3]."
                        });
                    } else {
                        snap.hasCaveMirrorAngles = true;
                    }
                }
            }
        }
    }

    // Parse questState
    if (const JVal* qs = root.get("questState")) {
        if (qs->type != JVal::J_OBJECT) {
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "HD_QUEST_STATE_BAD_TYPE",
                "questState",
                "questState must be a JSON object."
            });
        } else {
            snap.questStatePresent = true;
            if (const JVal* qsv = qs->get("schemaVersion")) {
                int32_t v = 0;
                if (asStrictInt32(*qsv, v) && v >= 1) snap.questStateSchemaVersion = v;
                else {
                    ok = false;
                    snap.diagnostics.push_back({"ERROR", "HD_QUEST_SCHEMA_INVALID", "questState.schemaVersion", "Invalid questState.schemaVersion."});
                }
            }
            if (const JVal* as = qs->get("activeScope")) {
                if (as->type == JVal::J_STRING) {
                    snap.activeScope = as->s;
                } else {
                    ok = false;
                    snap.hasInvalidQuestEntries = true;
                    snap.diagnostics.push_back({
                        "ERROR",
                        "HD_ACTIVE_SCOPE_BAD_TYPE",
                        "questState.activeScope",
                        "questState.activeScope must be a string."
                    });
                }
            }
            if (const JVal* tq = qs->get("trackedQuestId")) {
                if (tq->type != JVal::J_STRING) {
                    ok = false;
                    snap.hasInvalidQuestEntries = true;
                    snap.diagnostics.push_back({
                        "ERROR",
                        "HD_TRACKED_QUEST_BAD_TYPE",
                        "questState.trackedQuestId",
                        "questState.trackedQuestId must be a string."
                    });
                } else {
                    snap.trackedQuestId = tq->s;
                    if (!tq->s.empty() && !isCanonicalQuestId(tq->s)) {
                        snap.hasUnknownQuestIds = true;
                        snap.diagnostics.push_back({
                            "CONFLICT",
                            "HD_UNKNOWN_TRACKED_QUEST_ID",
                            "questState.trackedQuestId",
                            "trackedQuestId '" + tq->s + "' is not a canonical 3.6F quest ID (blocks merge)."
                        });
                    }
                }
            }
            if (const JVal* fl = qs->get("flags")) {
                if (fl->type != JVal::J_OBJECT) {
                    ok = false;
                    snap.diagnostics.push_back({"ERROR", "HD_QUEST_FLAGS_BAD_TYPE", "questState.flags", "questState.flags must be object."});
                } else {
                    for (const auto& kv : fl->obj) {
                        if (kv.second.type != JVal::J_BOOL) {
                            ok = false;
                            snap.diagnostics.push_back({"ERROR", "HD_QUEST_FLAG_NON_BOOL", "questState.flags." + kv.first, "Flag must be boolean."});
                        } else {
                            snap.storyFlags[kv.first] = kv.second.b;
                        }
                    }
                }
            }
            if (const JVal* sc = qs->get("seenCutscenes")) {
                if (sc->type != JVal::J_ARRAY) {
                    ok = false;
                    snap.diagnostics.push_back({"ERROR", "HD_SEEN_CUTSCENES_BAD_TYPE", "questState.seenCutscenes", "seenCutscenes must be array."});
                } else {
                    for (const auto& elem : sc->arr) {
                        if (elem.type != JVal::J_STRING || elem.s.empty()) {
                            ok = false;
                            snap.diagnostics.push_back({"ERROR", "HD_CUTSCENE_ID_INVALID", "questState.seenCutscenes", "Cutscene ID must be non-empty string."});
                        } else if (isCanonicalRuntimeCutsceneId(elem.s)) {
                            snap.seenCutscenes.insert(elem.s);
                        } else {
                            snap.unknownCutscenes.insert(elem.s);
                            snap.diagnostics.push_back({
                                "WARNING",
                                "HD_UNKNOWN_CUTSCENE_ID",
                                "questState.seenCutscenes",
                                "Unknown/forward-version cutscene ID: " + elem.s
                            });
                        }
                    }
                }
            }
            if (const JVal* qmap = qs->get("quests")) {
                if (qmap->type != JVal::J_OBJECT) {
                    ok = false;
                    snap.hasInvalidQuestEntries = true;
                    snap.diagnostics.push_back({"ERROR", "HD_QUESTS_BAD_TYPE", "questState.quests", "questState.quests must be object."});
                } else {
                    size_t canonicalSeen = 0;
                    for (const auto& kv : qmap->obj) {
                        const std::string& qid = kv.first;
                        const JVal& qv = kv.second;
                        if (qv.type != JVal::J_OBJECT) {
                            ok = false;
                            snap.hasInvalidQuestEntries = true;
                            snap.diagnostics.push_back({"ERROR", "HD_QUEST_ENTRY_BAD_TYPE", qid, "Quest entry must be object."});
                            continue;
                        }
                        ExpansionQuestRecord rec;
                        rec.questId = qid;
                        rec.isCanonical36F = isCanonicalQuestId(qid);
                        if (!rec.isCanonical36F) {
                            snap.hasUnknownQuestIds = true;
                            snap.unknownQuestIds.insert(qid);
                            snap.diagnostics.push_back({
                                "WARNING",
                                "HD_UNKNOWN_QUEST_ID",
                                "questState.quests." + qid,
                                "Unknown/forward-version quest ID '" + qid + "' -> treated as UNVERIFIED (blocks merge)."
                            });
                        } else {
                            ++canonicalSeen;
                        }

                        const JVal* st = qv.get("state");
                        if (!st || st->type != JVal::J_STRING || !isValidQuestStateString(st->s)) {
                            ok = false;
                            snap.hasInvalidQuestEntries = true;
                            rec.stateValid = false;
                            snap.diagnostics.push_back({
                                "ERROR",
                                "HD_QUEST_STATE_INVALID",
                                "questState.quests." + qid + ".state",
                                "Invalid or missing quest state for " + qid
                            });
                        } else {
                            rec.state = st->s;
                        }

                        rec.rewardClaimedState = readOptionalBool(qv, "rewardClaimed", snap.diagnostics, ok);
                        if (rec.rewardClaimedState == ProgressTriState::INVALID) {
                            snap.hasInvalidQuestEntries = true;
                        }

                        if (const JVal* steps = qv.get("steps")) {
                            if (steps->type != JVal::J_ARRAY) {
                                ok = false;
                                snap.hasInvalidQuestEntries = true;
                                snap.diagnostics.push_back({"ERROR", "HD_QUEST_STEPS_BAD_TYPE", qid, "steps must be array."});
                            } else {
                                for (const auto& sv : steps->arr) {
                                    int32_t sp = 0;
                                    if (!asStrictInt32(sv, sp) || sp < 0) {
                                        ok = false;
                                        snap.hasInvalidQuestEntries = true;
                                        snap.diagnostics.push_back({"ERROR", "HD_QUEST_STEP_INVALID", qid, "step progress must be non-negative int32."});
                                    } else {
                                        rec.stepProgress.push_back(sp);
                                    }
                                }
                            }
                        }

                        if (rec.isCanonical36F && rec.stateValid) {
                            if (rec.state == "COMPLETED") ++snap.completedCount;
                            else if (rec.state == "SKIPPED_BYPASS") ++snap.skippedBypassCount;
                            else if (rec.state == "ACTIVE") ++snap.activeCount;
                            else if (rec.state == "READY_TO_TURN_IN") ++snap.readyToTurnInCount;
                            else if (rec.state == "AVAILABLE") ++snap.availableCount;
                            else if (rec.state == "LOCKED") ++snap.lockedCount;
                        }
                        snap.quests[qid] = std::move(rec);
                    }
                    if (canonicalSeen > ExpansionProgressSnapshot::CANONICAL_QUEST_COUNT) {
                        ok = false;
                        snap.hasInvalidQuestEntries = true;
                        snap.diagnostics.push_back({"ERROR", "HD_QUEST_COUNT_EXCEEDED", "questState.quests", "Canonical quest count exceeded 93."});
                    }
                }
            }
        }
    }

    // Read-only rpg inventory/equipped inspection (for Tam An / Ngoc Boi / Hoa Long Kiem cross-checks)
    if (const JVal* rpg = root.get("rpg")) {
        if (rpg->type == JVal::J_OBJECT) {
            if (const JVal* rsv = rpg->get("schemaVersion")) {
                int32_t v = 0;
                if (asStrictInt32(*rsv, v)) snap.rpgSchemaVersion = v;
            }
            if (const JVal* inv = rpg->get("inventory")) {
                if (inv->type == JVal::J_ARRAY) {
                    for (const auto& item : inv->arr) {
                        if (item.type != JVal::J_OBJECT) continue;
                        const JVal* id = item.get("itemId");
                        if (!id) id = item.get("id");
                        const JVal* qty = item.get("qty");
                        if (id && id->type == JVal::J_STRING && !id->s.empty()) {
                            int32_t q = 1;
                            if (qty) {
                                if (!asStrictInt32(*qty, q) || q < 0) {
                                    ok = false;
                                    snap.diagnostics.push_back({
                                        "ERROR",
                                        "HD_INVENTORY_QTY_INVALID",
                                        "rpg.inventory." + id->s,
                                        "Invalid inventory quantity for " + id->s
                                    });
                                    continue;
                                }
                            }
                            int64_t nextQ = static_cast<int64_t>(snap.itemQuantities[id->s]) + static_cast<int64_t>(q);
                            if (nextQ > std::numeric_limits<int32_t>::max()) {
                                ok = false;
                                snap.diagnostics.push_back({
                                    "ERROR",
                                    "HD_INVENTORY_QTY_OVERFLOW",
                                    "rpg.inventory." + id->s,
                                    "Inventory quantity overflow for " + id->s
                                });
                            } else {
                                snap.itemQuantities[id->s] = static_cast<int32_t>(nextQ);
                            }
                        }
                    }
                }
            }
            if (const JVal* eq = rpg->get("equipped")) {
                if (eq->type == JVal::J_OBJECT) {
                    for (const auto& kv : eq->obj) {
                        if (kv.second.type == JVal::J_STRING && !kv.second.s.empty()) {
                            snap.equippedItemIds.insert(kv.second.s);
                        } else if (kv.second.type == JVal::J_OBJECT) {
                            const JVal* id = kv.second.get("itemId");
                            if (!id) id = kv.second.get("id");
                            if (id && id->type == JVal::J_STRING && !id->s.empty()) {
                                snap.equippedItemIds.insert(id->s);
                            }
                        }
                    }
                }
            }
        }
    }

    // Optional explicit skill progression block (absent in current v1..v4 saves!)
    if (const JVal* sk = root.get("skills")) {
        if (sk->type != JVal::J_OBJECT) {
            ok = false;
            snap.diagnostics.push_back({"ERROR", "HD_SKILLS_BAD_TYPE", "skills", "skills must be an object when present."});
        } else {
            snap.skillProgressBlockPresent = true;
            for (const auto& kv : sk->obj) {
                if (kv.second.type != JVal::J_OBJECT) {
                    ok = false;
                    snap.diagnostics.push_back({"ERROR", "HD_SKILL_ENTRY_BAD_TYPE", "skills." + kv.first, "Skill entry must be object."});
                    continue;
                }
                snap.explicitSkillUnlocked[kv.first] = readOptionalBool(kv.second, "unlocked", snap.diagnostics, ok);
                if (const JVal* lv = kv.second.get("level")) {
                    int32_t l = 0;
                    if (!asStrictInt32(*lv, l) || l < 0) {
                        ok = false;
                        snap.diagnostics.push_back({"ERROR", "HD_SKILL_LEVEL_INVALID", "skills." + kv.first, "Skill level must be non-negative int32."});
                    } else {
                        snap.explicitSkillLevels[kv.first] = l;
                    }
                }
            }
        }
    }

    snap.valid = ok;
    return snap;
}

std::vector<SkillProgressEntry> ExpansionProgressAdapter::buildSkillProgress(const ExpansionProgressSnapshot& snap) {
    struct SkillMeta {
        const char* id;
        int32_t slot;
        int32_t key;
        const char* name;
    };
    // Verified from Native/cpp/expansion/skill_system.hpp:44
    static constexpr SkillMeta kHdSkills[4] = {
        {"skill_loi_dinh_tram",     0, 1, "Loi Dinh Tram"},
        {"skill_hoa_long_kiem",     1, 3, "Hoa Long Kiem (Skill)"},
        {"skill_anh_phan_than",     2, 7, "Anh Phan Than"},
        {"skill_huyet_nguyet_tram", 3, 9, "Huyet Nguyet Tram"}
    };

    std::vector<SkillProgressEntry> out;
    out.reserve(4);
    for (const auto& m : kHdSkills) {
        SkillProgressEntry e;
        e.skillId = m.id;
        e.world = "EXPANSION_HD";
        e.slotIndex = m.slot;
        e.keyBinding = m.key;
        e.displayName = m.name;

        if (!snap.present || !snap.skillProgressBlockPresent) {
            // CRITICAL RULE: NEVER auto-unlock skills when skill save data is missing!
            e.unlockedState = ProgressTriState::MISSING;
            e.levelState = ProgressTriState::MISSING;
            e.masteryState = ProgressTriState::MISSING;
            e.evidenceNote = "HD save schema v1..v4 does not persist per-skill unlock/level/mastery flags -> MISSING (never auto-unlocked).";
        } else {
            auto uIt = snap.explicitSkillUnlocked.find(m.id);
            e.unlockedState = (uIt != snap.explicitSkillUnlocked.end()) ? uIt->second : ProgressTriState::MISSING;
            auto lIt = snap.explicitSkillLevels.find(m.id);
            if (lIt != snap.explicitSkillLevels.end()) {
                e.skillLevel = lIt->second;
                e.levelState = (lIt->second == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
            } else {
                e.levelState = ProgressTriState::MISSING;
            }
            e.masteryState = ProgressTriState::MISSING;
            e.evidenceNote = (m.slot == 1)
                ? "Active skill skill_hoa_long_kiem (slot 1, key 3) is strictly separate from weapon eq_wpn_hoa_long_kiem / NS3_WPN_4."
                : "Verified HD active skill slot " + std::to_string(m.slot) + " (key " + std::to_string(m.key) + ").";
        }
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<WeaponProgressEntry> ExpansionProgressAdapter::buildWeaponProgress(const ExpansionProgressSnapshot& snap) {
    struct HdWeaponMeta {
        const char* id;
        int32_t ns3Idx;
        const char* name;
        bool distinctSkill;
        const char* relSkill;
    };
    static constexpr HdWeaponMeta kHdWeapons[2] = {
        {"eq_wpn_hoa_long_kiem",    4, "Hoa Long Kiem (Weapon)", true,  "skill_hoa_long_kiem"},
        {"eq_wpn_blood_moon_blade", -1, "Kiem Huyet Nguyet",     false, ""}
    };

    std::vector<WeaponProgressEntry> out;
    for (const auto& m : kHdWeapons) {
        WeaponProgressEntry w;
        w.weaponId = m.id;
        w.ns3WeaponIndex = m.ns3Idx;
        w.world = "EXPANSION_HD";
        w.displayName = m.name;
        w.distinctFromSkill = m.distinctSkill;
        w.relatedSkillId = m.relSkill;

        if (!snap.present) {
            w.ownedState = ProgressTriState::MISSING;
            w.equippedState = ProgressTriState::MISSING;
        } else {
            const bool inInv = (snap.itemQuantities.count(m.id) > 0 && snap.itemQuantities.at(m.id) > 0);
            const bool isEq = (snap.equippedItemIds.count(m.id) > 0);
            w.ownedState = (inInv || isEq) ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
            w.equippedState = isEq ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
        }
        w.evidenceNote = m.distinctSkill
            ? "Weapon eq_wpn_hoa_long_kiem is strictly distinct from active skill skill_hoa_long_kiem (slot 1, key 3)."
            : "Verified HD legendary weapon eq_wpn_blood_moon_blade (item_database.cpp:186).";
        out.push_back(std::move(w));
    }
    return out;
}

} // namespace ns3unified
