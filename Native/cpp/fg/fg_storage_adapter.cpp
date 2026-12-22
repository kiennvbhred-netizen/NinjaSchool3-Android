#include "fg_storage_adapter.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace ns3fg {

#if defined(NS3_UNIFIED_FG_QA) && (NS3_UNIFIED_FG_QA == 1)
bool g_unified_fg_enabled = true;
const char* unifiedFgBuildMode() { return "QA_ENABLED"; }
#else
bool g_unified_fg_enabled = false;
const char* unifiedFgBuildMode() { return "PROD_OFF"; }
#endif

namespace {

bool extractIntArrayForKey(const std::string& json, size_t startPos, const std::string& key, std::vector<int32_t>& out) {
    out.clear();
    const std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle, startPos);
    if (pos == std::string::npos) return false;
    size_t lb = json.find('[', pos + needle.size());
    if (lb == std::string::npos) return false;
    size_t rb = json.find(']', lb + 1);
    if (rb == std::string::npos) return false;
    std::string body = json.substr(lb + 1, rb - lb - 1);
    size_t i = 0;
    while (i < body.size()) {
        while (i < body.size() && !std::isdigit(static_cast<unsigned char>(body[i])) && body[i] != '-') ++i;
        if (i >= body.size()) break;
        size_t j = i;
        if (body[j] == '-') ++j;
        while (j < body.size() && std::isdigit(static_cast<unsigned char>(body[j]))) ++j;
        try {
            out.push_back(std::stoi(body.substr(i, j - i)));
        } catch (...) {
            return false;
        }
        i = j;
    }
    return !out.empty();
}

bool extractStringArray(const std::string& json, const std::string& key, std::vector<std::string>& out) {
    out.clear();
    const std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    size_t lb = json.find('[', pos + needle.size());
    if (lb == std::string::npos) return false;
    size_t rb = json.find(']', lb + 1);
    if (rb == std::string::npos) return false;
    size_t i = lb + 1;
    while (i < rb) {
        size_t q1 = json.find('"', i);
        if (q1 == std::string::npos || q1 >= rb) break;
        size_t q2 = q1 + 1;
        std::string val;
        while (q2 < rb) {
            if (json[q2] == '\\' && q2 + 1 < rb) {
                val.push_back(json[q2 + 1]);
                q2 += 2;
                continue;
            }
            if (json[q2] == '"') break;
            val.push_back(json[q2]);
            ++q2;
        }
        out.push_back(val);
        i = q2 + 1;
    }
    return true;
}

bool extractObjectSlice(const std::string& json, const std::string& key, std::string& outObj) {
    const std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    size_t colon = json.find(':', pos + needle.size());
    if (colon == std::string::npos) return false;
    size_t i = colon + 1;
    while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
    if (i >= json.size() || json[i] != '{') return false;
    int depth = 0;
    bool inStr = false;
    for (size_t j = i; j < json.size(); ++j) {
        char c = json[j];
        if (inStr) {
            if (c == '\\' && j + 1 < json.size()) { ++j; continue; }
            if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '{') ++depth;
            else if (c == '}') {
                --depth;
                if (depth == 0) {
                    outObj = json.substr(i, j - i + 1);
                    return true;
                }
            }
        }
    }
    return false;
}

bool extractArraySlice(const std::string& json, const std::string& key, std::string& outArr) {
    const std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    size_t colon = json.find(':', pos + needle.size());
    if (colon == std::string::npos) return false;
    size_t i = colon + 1;
    while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
    if (i >= json.size() || json[i] != '[') return false;
    int depth = 0;
    bool inStr = false;
    for (size_t j = i; j < json.size(); ++j) {
        char c = json[j];
        if (inStr) {
            if (c == '\\' && j + 1 < json.size()) { ++j; continue; }
            if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '[') ++depth;
            else if (c == ']') {
                --depth;
                if (depth == 0) {
                    outArr = json.substr(i, j - i + 1);
                    return true;
                }
            }
        }
    }
    return false;
}

void parseBoundItemsArray(const std::string& arrSlice, std::vector<BoundKeyItem>& out) {
    out.clear();
    size_t i = 1;
    while (i + 1 < arrSlice.size()) {
        while (i < arrSlice.size() && (std::isspace(static_cast<unsigned char>(arrSlice[i])) || arrSlice[i] == ',')) ++i;
        if (i >= arrSlice.size() || arrSlice[i] == ']') break;
        if (arrSlice[i] == '"') {
            // Bare string legacy/corrupt item — preserve flag so engine rejects it explicitly!
            size_t end = arrSlice.find('"', i + 1);
            if (end == std::string::npos) break;
            BoundKeyItem b;
            b.itemId = arrSlice.substr(i + 1, end - i - 1);
            b.ownerJourneyId = "";
            b.qty = 1;
            b.isBareStringLegacy = true;
            out.push_back(b);
            i = end + 1;
        } else if (arrSlice[i] == '{') {
            int depth = 0;
            bool inStr = false;
            size_t j = i;
            for (; j < arrSlice.size(); ++j) {
                char c = arrSlice[j];
                if (inStr) {
                    if (c == '\\' && j + 1 < arrSlice.size()) { ++j; continue; }
                    if (c == '"') inStr = false;
                } else {
                    if (c == '"') inStr = true;
                    else if (c == '{') ++depth;
                    else if (c == '}') { --depth; if (depth == 0) break; }
                }
            }
            if (j < arrSlice.size()) {
                std::string obj = arrSlice.substr(i, j - i + 1);
                BoundKeyItem b;
                ns3unified::jsonExtractString(obj, "itemId", b.itemId);
                ns3unified::jsonExtractString(obj, "ownerJourneyId", b.ownerJourneyId);
                int64_t q = 1;
                if (ns3unified::jsonExtractInt64(obj, "qty", q)) b.qty = static_cast<int32_t>(q);
                bool bare = false;
                if (ns3unified::jsonExtractBool(obj, "isBareStringLegacy", bare)) b.isBareStringLegacy = bare;
                if (!b.itemId.empty()) out.push_back(b);
                i = j + 1;
            } else {
                break;
            }
        } else {
            ++i;
        }
    }
}

void parseBoolMapObject(const std::string& objSlice, std::map<std::string, bool>& out) {
    out.clear();
    size_t i = 1;
    while (i + 1 < objSlice.size()) {
        size_t q1 = objSlice.find('"', i);
        if (q1 == std::string::npos) break;
        size_t q2 = objSlice.find('"', q1 + 1);
        if (q2 == std::string::npos) break;
        std::string key = objSlice.substr(q1 + 1, q2 - q1 - 1);
        size_t colon = objSlice.find(':', q2 + 1);
        if (colon == std::string::npos) break;
        size_t v = colon + 1;
        while (v < objSlice.size() && std::isspace(static_cast<unsigned char>(objSlice[v]))) ++v;
        if (objSlice.compare(v, 4, "true") == 0) {
            out[key] = true;
            i = v + 4;
        } else if (objSlice.compare(v, 5, "false") == 0) {
            out[key] = false;
            i = v + 5;
        } else {
            i = v + 1;
        }
    }
}

std::string serializeStatsJson(const HeroStatsSnapshot& st) {
    std::ostringstream oss;
    oss << "{"
        << "\"level\":" << st.level << ","
        << "\"hp\":" << st.hp << ","
        << "\"maxHp\":" << st.maxHp << ","
        << "\"mp\":" << st.mp << ","
        << "\"maxMp\":" << st.maxMp << ","
        << "\"exp\":" << st.exp << ","
        << "\"xu\":" << st.xu << ","
        << "\"hpPotions\":" << st.hpPotions << ","
        << "\"mpPotions\":" << st.mpPotions << ","
        << "\"hpTier0\":" << st.hpTier0 << ","
        << "\"hpTier1\":" << st.hpTier1 << ","
        << "\"hpTier2\":" << st.hpTier2 << ","
        << "\"mpTier0\":" << st.mpTier0 << ","
        << "\"mpTier1\":" << st.mpTier1 << ","
        << "\"mpTier2\":" << st.mpTier2 << ","
        << "\"isDead\":" << (st.isDead ? "true" : "false")
        << "}";
    return oss.str();
}

void parseStatsJson(const std::string& obj, HeroStatsSnapshot& st) {
    int64_t v = 0;
    bool b = false;
    if (ns3unified::jsonExtractInt64(obj, "level", v)) st.level = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "hp", v)) st.hp = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "maxHp", v)) st.maxHp = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "mp", v)) st.mp = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "maxMp", v)) st.maxMp = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "exp", v)) st.exp = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "xu", v)) st.xu = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "hpPotions", v)) st.hpPotions = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "mpPotions", v)) st.mpPotions = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "hpTier0", v)) st.hpTier0 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "hpTier1", v)) st.hpTier1 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "hpTier2", v)) st.hpTier2 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "mpTier0", v)) st.mpTier0 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "mpTier1", v)) st.mpTier1 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractInt64(obj, "mpTier2", v)) st.mpTier2 = static_cast<int32_t>(v);
    if (ns3unified::jsonExtractBool(obj, "isDead", b)) st.isDead = b;
}

std::string serializeBoundItemsJson(const std::vector<BoundKeyItem>& items) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) oss << ",";
        if (items[i].isBareStringLegacy) {
            oss << "\"" << ns3unified::jsonEscape(items[i].itemId) << "\"";
        } else {
            oss << "{\"itemId\":\"" << ns3unified::jsonEscape(items[i].itemId)
                << "\",\"ownerJourneyId\":\"" << ns3unified::jsonEscape(items[i].ownerJourneyId)
                << "\",\"qty\":" << items[i].qty << "}";
        }
    }
    oss << "]";
    return oss.str();
}

std::string serializeStringSetJson(const std::set<std::string>& s) {
    std::ostringstream oss;
    oss << "[";
    bool first = true;
    for (const auto& v : s) {
        if (!first) oss << ",";
        first = false;
        oss << "\"" << ns3unified::jsonEscape(v) << "\"";
    }
    oss << "]";
    return oss.str();
}

std::string serializeBoolMapJson(const std::map<std::string, bool>& m) {
    std::ostringstream oss;
    oss << "{";
    bool first = true;
    for (const auto& kv : m) {
        if (!first) oss << ",";
        first = false;
        oss << "\"" << ns3unified::jsonEscape(kv.first) << "\":" << (kv.second ? "true" : "false");
    }
    oss << "}";
    return oss.str();
}

} // namespace

bool FgConfig::loadQuestsJson(const std::string& questsJsonText) {
    if (questsJsonText.empty()) return false;
    static const char* kQuestIds[] = {"LINK_001", "LINK_002", "LINK_003", "LINK_004", "LINK_005", "LINK_006"};
    bool parsedAny = false;
    for (const char* qid : kQuestIds) {
        const std::string needle = std::string("\"id\"") ;
        size_t searchPos = 0;
        while (true) {
            size_t p = questsJsonText.find(qid, searchPos);
            if (p == std::string::npos) break;
            // Verify this occurrence is a quest id block
            size_t condPos = questsJsonText.find("\"openCondition\"", p);
            size_t nextIdPos = questsJsonText.find("\"id\"", p + 8);
            if (condPos != std::string::npos && (nextIdPos == std::string::npos || condPos < nextIdPos)) {
                std::vector<int32_t> vals;
                if (extractIntArrayForKey(questsJsonText, condPos, "allowedG62", vals)) {
                    std::set<int32_t> s(vals.begin(), vals.end());
                    // Hard safety guard: never allow non-linear 11 or 12 even if config is mutated
                    s.erase(11);
                    s.erase(12);
                    allowedG62ByQuest[qid] = std::move(s);
                    parsedAny = true;
                }
                break;
            }
            searchPos = p + 8;
        }
    }
    return parsedAny;
}

bool FgConfig::isG62AllowedFor(const std::string& questId, int32_t g62) const {
    if (g62 == 11 || g62 == 12) return false;
    auto it = allowedG62ByQuest.find(questId);
    if (it == allowedG62ByQuest.end()) return false;
    return it->second.count(g62) > 0;
}

FgStorageAdapter::FgStorageAdapter(const std::string& saveRootDir)
    : saveRootDir_(ns3unified::canonicalizeSaveDir(saveRootDir)) {}

ns3unified::FaultInjectionPoint FgStorageAdapter::consumeFault(ns3unified::FaultInjectionPoint explicitFault) {
    if (explicitFault != ns3unified::FaultInjectionPoint::NONE) return explicitFault;
    if (faultCursor_ < scriptedFaults_.size()) {
        return scriptedFaults_[faultCursor_++];
    }
    return ns3unified::FaultInjectionPoint::NONE;
}

std::string FgStorageAdapter::serializeStateJson(const FgLinkState& s) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"schemaVersion\": " << s.schemaVersion << ",\n"
        << "  \"journeyId\": \"" << ns3unified::jsonEscape(s.journeyId) << "\",\n"
        << "  \"journeyIdVerified\": " << (s.journeyIdVerified ? "true" : "false") << ",\n"
        << "  \"hasLegacyHdAccess\": " << (s.hasLegacyHdAccess ? "true" : "false") << ",\n"
        << "  \"baseGameCompleted\": " << (s.baseGameCompleted ? "true" : "false") << ",\n"
        << "  \"mumutaroVictoryVerified\": " << (s.mumutaroVictoryVerified ? "true" : "false") << ",\n"
        << "  \"world\": \"" << worldKindToString(s.world) << "\",\n"
        << "  \"mapId\": " << s.mapId << ",\n"
        << "  \"x\": " << s.x << ",\n"
        << "  \"y\": " << s.y << ",\n"
        << "  \"facing\": \"" << ns3unified::jsonEscape(s.facing) << "\",\n"
        << "  \"stats\": " << serializeStatsJson(s.stats) << ",\n"
        << "  \"hasPhoenixFeather\": " << (s.hasPhoenixFeather ? "true" : "false") << ",\n"
        << "  \"bagUsedSlots\": " << s.bagUsedSlots << ",\n"
        << "  \"bagMaxSlots\": " << s.bagMaxSlots << ",\n"
        << "  \"bagItems\": " << serializeBoundItemsJson(s.bagItems) << ",\n"
        << "  \"keyItemPocket\": " << serializeBoundItemsJson(s.keyItemPocket) << ",\n"
        << "  \"portalSealState\": \"" << portalSealStateToString(s.portalSealState) << "\",\n"
        << "  \"transitState\": \"" << portalTransitStateToString(s.transitState) << "\",\n"
        << "  \"recoveryStatus\": \"" << ns3unified::jsonEscape(s.recoveryStatus) << "\",\n"
        << "  \"recoveryAppliedCount\": " << s.recoveryAppliedCount << ",\n"
        << "  \"bootEpoch\": " << s.bootEpoch << ",\n"
        << "  \"lastPortalInteractMs\": " << s.lastPortalInteractMs << ",\n"
        << "  \"lastPortalTransitMs\": " << s.lastPortalTransitMs << ",\n"
        << "  \"mustLeavePortalZone\": " << (s.mustLeavePortalZone ? "true" : "false") << ",\n"
        << "  \"interactButtonHeld\": false,\n"
        << "  \"completedLinkQuests\": " << serializeStringSetJson(s.completedLinkQuests) << ",\n"
        << "  \"completedHdQuests\": " << serializeStringSetJson(s.completedHdQuests) << ",\n"
        << "  \"flags\": " << serializeBoolMapJson(s.flags) << ",\n"
        << "  \"rewardsGrantedKeys\": " << serializeStringSetJson(s.rewardsGrantedKeys) << ",\n"
        << "  \"hasTransitJournal\": " << (s.hasTransitJournal ? "true" : "false");
    if (s.hasTransitJournal) {
        const auto& j = s.transitJournal;
        oss << ",\n  \"transitJournal\": {"
            << "\"transitId\":\"" << ns3unified::jsonEscape(j.transitId) << "\","
            << "\"journeyId\":\"" << ns3unified::jsonEscape(j.journeyId) << "\","
            << "\"step\":\"" << ns3unified::jsonEscape(j.step) << "\","
            << "\"fromWorld\":\"" << worldKindToString(j.fromWorld) << "\","
            << "\"fromMapId\":" << j.fromMapId << ","
            << "\"fromSafeX\":" << j.fromSafeX << ","
            << "\"fromSafeY\":" << j.fromSafeY << ","
            << "\"toWorld\":\"" << worldKindToString(j.toWorld) << "\","
            << "\"toMapId\":" << j.toMapId << ","
            << "\"toSafeX\":" << j.toSafeX << ","
            << "\"toSafeY\":" << j.toSafeY << ","
            << "\"targetCommitted\":" << (j.targetCommitted ? "true" : "false") << ","
            << "\"pendingClear\":" << (j.pendingClear ? "true" : "false") << ","
            << "\"pendingRollback\":" << (j.pendingRollback ? "true" : "false") << ","
            << "\"originNowMs\":" << j.originNowMs << ","
            << "\"originBootEpoch\":" << j.originBootEpoch << ","
            << "\"targetFlagsOnArrive\":" << serializeBoolMapJson(j.targetFlagsOnArrive) << ","
            << "\"statsSnapshot\":" << serializeStatsJson(j.statsSnapshot)
            << "}";
    }
    oss << "\n}\n";
    return oss.str();
}

bool FgStorageAdapter::deserializeStateJson(const std::string& json, FgLinkState& out, std::string& outErr) {
    if (!ns3unified::isValidJsonObject(json, outErr)) return false;
    FgLinkState s;
    int64_t iv = 0;
    bool bv = false;
    std::string sv;

    if (ns3unified::jsonExtractInt64(json, "schemaVersion", iv)) s.schemaVersion = static_cast<int32_t>(iv);
    ns3unified::jsonExtractString(json, "journeyId", s.journeyId);
    if (ns3unified::jsonExtractBool(json, "journeyIdVerified", bv)) s.journeyIdVerified = bv;
    if (ns3unified::jsonExtractBool(json, "hasLegacyHdAccess", bv)) s.hasLegacyHdAccess = bv;
    if (ns3unified::jsonExtractBool(json, "baseGameCompleted", bv)) s.baseGameCompleted = bv;
    if (ns3unified::jsonExtractBool(json, "mumutaroVictoryVerified", bv)) s.mumutaroVictoryVerified = bv;
    if (ns3unified::jsonExtractString(json, "world", sv)) s.world = worldKindFromString(sv);
    if (ns3unified::jsonExtractInt64(json, "mapId", iv)) s.mapId = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractInt64(json, "x", iv)) s.x = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractInt64(json, "y", iv)) s.y = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractString(json, "facing", sv)) s.facing = sv;

    std::string statsSlice;
    if (extractObjectSlice(json, "stats", statsSlice)) {
        parseStatsJson(statsSlice, s.stats);
    }
    if (ns3unified::jsonExtractBool(json, "hasPhoenixFeather", bv)) s.hasPhoenixFeather = bv;
    if (ns3unified::jsonExtractInt64(json, "bagUsedSlots", iv)) s.bagUsedSlots = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractInt64(json, "bagMaxSlots", iv)) s.bagMaxSlots = static_cast<int32_t>(iv);

    std::string arrSlice;
    if (extractArraySlice(json, "bagItems", arrSlice)) parseBoundItemsArray(arrSlice, s.bagItems);
    if (extractArraySlice(json, "keyItemPocket", arrSlice)) parseBoundItemsArray(arrSlice, s.keyItemPocket);

    if (ns3unified::jsonExtractString(json, "portalSealState", sv)) s.portalSealState = portalSealStateFromString(sv);
    if (ns3unified::jsonExtractString(json, "transitState", sv)) s.transitState = portalTransitStateFromString(sv);
    if (ns3unified::jsonExtractString(json, "recoveryStatus", sv)) s.recoveryStatus = sv;
    if (ns3unified::jsonExtractInt64(json, "recoveryAppliedCount", iv)) s.recoveryAppliedCount = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractInt64(json, "bootEpoch", iv)) s.bootEpoch = static_cast<int32_t>(iv);
    if (ns3unified::jsonExtractInt64(json, "lastPortalInteractMs", iv)) s.lastPortalInteractMs = iv;
    if (ns3unified::jsonExtractInt64(json, "lastPortalTransitMs", iv)) s.lastPortalTransitMs = iv;
    if (ns3unified::jsonExtractBool(json, "mustLeavePortalZone", bv)) s.mustLeavePortalZone = bv;
    s.interactButtonHeld = false; // BUG-PORTAL14-03: transient input flag is never restored as held

    std::vector<std::string> vec;
    if (extractStringArray(json, "completedLinkQuests", vec)) s.completedLinkQuests.insert(vec.begin(), vec.end());
    if (extractStringArray(json, "completedHdQuests", vec)) s.completedHdQuests.insert(vec.begin(), vec.end());
    if (extractStringArray(json, "rewardsGrantedKeys", vec)) s.rewardsGrantedKeys.insert(vec.begin(), vec.end());

    std::string mapSlice;
    if (extractObjectSlice(json, "flags", mapSlice)) parseBoolMapObject(mapSlice, s.flags);

    if (ns3unified::jsonExtractBool(json, "hasTransitJournal", bv)) s.hasTransitJournal = bv;
    std::string jSlice;
    if (s.hasTransitJournal && extractObjectSlice(json, "transitJournal", jSlice)) {
        auto& j = s.transitJournal;
        ns3unified::jsonExtractString(jSlice, "transitId", j.transitId);
        ns3unified::jsonExtractString(jSlice, "journeyId", j.journeyId);
        ns3unified::jsonExtractString(jSlice, "step", j.step);
        if (ns3unified::jsonExtractString(jSlice, "fromWorld", sv)) j.fromWorld = worldKindFromString(sv);
        if (ns3unified::jsonExtractInt64(jSlice, "fromMapId", iv)) j.fromMapId = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractInt64(jSlice, "fromSafeX", iv)) j.fromSafeX = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractInt64(jSlice, "fromSafeY", iv)) j.fromSafeY = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractString(jSlice, "toWorld", sv)) j.toWorld = worldKindFromString(sv);
        if (ns3unified::jsonExtractInt64(jSlice, "toMapId", iv)) j.toMapId = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractInt64(jSlice, "toSafeX", iv)) j.toSafeX = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractInt64(jSlice, "toSafeY", iv)) j.toSafeY = static_cast<int32_t>(iv);
        if (ns3unified::jsonExtractBool(jSlice, "targetCommitted", bv)) j.targetCommitted = bv;
        if (ns3unified::jsonExtractBool(jSlice, "pendingClear", bv)) j.pendingClear = bv;
        if (ns3unified::jsonExtractBool(jSlice, "pendingRollback", bv)) j.pendingRollback = bv;
        if (ns3unified::jsonExtractInt64(jSlice, "originNowMs", iv)) j.originNowMs = iv;
        if (ns3unified::jsonExtractInt64(jSlice, "originBootEpoch", iv)) j.originBootEpoch = static_cast<int32_t>(iv);
        std::string tfSlice;
        if (extractObjectSlice(jSlice, "targetFlagsOnArrive", tfSlice)) parseBoolMapObject(tfSlice, j.targetFlagsOnArrive);
        std::string jsSlice;
        if (extractObjectSlice(jSlice, "statsSnapshot", jsSlice)) parseStatsJson(jsSlice, j.statsSnapshot);
    }

    out = std::move(s);
    return true;
}

bool FgStorageAdapter::commitState(const FgLinkState& state,
                                   const std::string& tag,
                                   ns3unified::FaultInjectionPoint fault,
                                   std::string* outError) {
    const auto activeFault = consumeFault(fault);
    if (saveRootDir_.empty()) {
        ++commitFailCount_;
        if (outError) *outError = "EMPTY_SAVE_ROOT";
        return false;
    }

    // Never allow writing while B3 recovery gate is locked (except explicit RECOVERY_ERROR_LOCK persistence).
    if (tag != "RECOVERY_ERROR_LOCK" && ns3unified::isRecoveryWritesBlockedForDir(saveRootDir_)) {
        ++commitFailCount_;
        if (outError) *outError = "B3_RECOVERY_WRITES_BLOCKED";
        return false;
    }

    std::string json = serializeStateJson(state);
    ns3unified::SaveFilePayload payload;
    payload.logicalName = FG_STATE_FILENAME;
    payload.data.assign(json.begin(), json.end());
    payload.byteSize = payload.data.size();
    payload.fnv1a64 = ns3unified::computeBytesFnv1a64(payload.data);

    ns3unified::SaveTransactionManager txMgr(saveRootDir_);
    uint64_t liveGen = 0;
    std::string genErr;
    if (!txMgr.readLiveGenerationFromDiskStrict(liveGen, genErr)) {
        ++commitFailCount_;
        if (outError) *outError = "GEN_READ_FAILED:" + genErr;
        return false;
    }

    ns3unified::TransactionRequest req;
    req.txId = "fg_" + tag + "_" + std::to_string(liveGen + 1);
    req.expectedCurrentGeneration = liveGen;
    req.nextGeneration = liveGen + 1;
    req.files.push_back(std::move(payload));
    req.fault = activeFault;

    auto res = txMgr.execute(req, liveGen);
    if (!res.success) {
        ++commitFailCount_;
        if (outError) *outError = res.errorMessage.empty() ? "B3_TX_COMMIT_FAILED" : res.errorMessage;
        return false;
    }

    ++commitSuccessCount_;
    return true;
}

bool FgStorageAdapter::loadRawState(FgLinkState& outState, std::string* outError) const {
    std::vector<uint8_t> raw;
    const std::string path = saveRootDir_ + "/" + FG_STATE_FILENAME;
    if (!ns3unified::readFileFully(path, raw) || raw.empty()) {
        if (outError) *outError = "FG_STATE_NOT_FOUND";
        return false;
    }
    std::string text(raw.begin(), raw.end());
    std::string err;
    if (!deserializeStateJson(text, outState, err)) {
        if (outError) *outError = err;
        return false;
    }
    return true;
}

bool FgStorageAdapter::detectLegacyHdV1ToV4Save() const {
    std::vector<uint8_t> raw;
    const std::string path = saveRootDir_ + "/" + HD_SAVE_FILENAME;
    if (!ns3unified::readFileFully(path, raw) || raw.empty()) return false;
    std::string text(raw.begin(), raw.end());
    std::string err;
    if (!ns3unified::isValidJsonObject(text, err)) return false;
    int64_t schema = 1;
    ns3unified::jsonExtractInt64(text, "schemaVersion", schema);
    return schema >= 1 && schema <= 4;
}

bool FgStorageAdapter::loadStateForJourney(const std::string& activeJourneyId,
                                           FgLinkState& outState,
                                           bool& outCreatedFresh,
                                           std::string* outError) const {
    outCreatedFresh = false;
    FgLinkState loaded;
    if (loadRawState(loaded, outError)) {
        // Strict journey A/B isolation:
        // If loaded state belongs to the SAME journey, return it intact.
        if (!activeJourneyId.empty() && loaded.journeyId == activeJourneyId) {
            outState = std::move(loaded);
            return true;
        }
        // If loaded state belongs to a DIFFERENT journey, NEVER leak progress/seal/talisman!
        // Create a completely clean isolated state for activeJourneyId.
    }

    FgLinkState fresh;
    fresh.journeyId = activeJourneyId;
    fresh.journeyIdVerified = !activeJourneyId.empty();
    // Only grant legacy HD access if B3 record marks legacy origin and valid HD v1-v4 exists.
    ns3unified::ActiveJourneyRecord rec;
    if (ns3unified::readActiveJourneyRecordForDir(saveRootDir_, rec) && rec.legacyUnverifiedOrigin) {
        fresh.hasLegacyHdAccess = detectLegacyHdV1ToV4Save();
    } else {
        fresh.hasLegacyHdAccess = false;
    }
    outState = std::move(fresh);
    outCreatedFresh = true;
    return true;
}

ns3unified::PostMumutaroLoadState FgStorageAdapter::queryB3PostMumutaro(const std::string& expectedJourneyId,
                                                                        bool map14CenterVerified) const {
    return ns3unified::PostMumutaroCompletionHandler::loadPostMumutaroState(
        saveRootDir_, map14CenterVerified, expectedJourneyId);
}

} // namespace ns3fg
