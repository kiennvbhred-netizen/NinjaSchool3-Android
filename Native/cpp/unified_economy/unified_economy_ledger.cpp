#include "unified_economy_ledger.hpp"
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace ns3economy {

namespace {

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

// Minimal strict JSON reader for our deterministic schema
struct JsonCursor {
    const std::string& s;
    size_t pos = 0;

    void skipWs() {
        while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
    }
    bool consume(char ch) {
        skipWs();
        if (pos < s.size() && s[pos] == ch) {
            ++pos;
            return true;
        }
        return false;
    }
    bool peek(char ch) {
        skipWs();
        return pos < s.size() && s[pos] == ch;
    }
    bool parseString(std::string& out) {
        skipWs();
        if (pos >= s.size() || s[pos] != '"') return false;
        ++pos;
        out.clear();
        while (pos < s.size()) {
            char c = s[pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos >= s.size()) return false;
                char e = s[pos++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    bool parseInt64(int64_t& out) {
        skipWs();
        if (pos >= s.size()) return false;
        size_t start = pos;
        if (s[pos] == '-') ++pos;
        if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
        while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        try {
            out = std::stoll(s.substr(start, pos - start));
            return true;
        } catch (...) {
            return false;
        }
    }
    bool parseUint64(uint64_t& out) {
        skipWs();
        if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return false;
        size_t start = pos;
        while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        try {
            out = std::stoull(s.substr(start, pos - start));
            return true;
        } catch (...) {
            return false;
        }
    }
    bool parseBool(bool& out) {
        skipWs();
        if (s.compare(pos, 4, "true") == 0) {
            pos += 4;
            out = true;
            return true;
        }
        if (s.compare(pos, 5, "false") == 0) {
            pos += 5;
            out = false;
            return true;
        }
        return false;
    }
    bool skipValue() {
        skipWs();
        if (pos >= s.size()) return false;
        char c = s[pos];
        if (c == '"') {
            std::string dummy;
            return parseString(dummy);
        }
        if (c == '{') {
            ++pos;
            if (consume('}')) return true;
            while (true) {
                std::string k;
                if (!parseString(k) || !consume(':') || !skipValue()) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (c == '[') {
            ++pos;
            if (consume(']')) return true;
            while (true) {
                if (!skipValue()) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        if (c == 't' && s.compare(pos, 4, "true") == 0) { pos += 4; return true; }
        if (c == 'f' && s.compare(pos, 5, "false") == 0) { pos += 5; return true; }
        if (c == 'n' && s.compare(pos, 4, "null") == 0) { pos += 4; return true; }
        int64_t num = 0;
        return parseInt64(num);
    }
};

void writeItemArray(std::ostringstream& os, const std::vector<UnifiedItemEntry>& items) {
    os << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& e = items[i];
        if (i > 0) os << ",";
        os << "{\"uid\":" << e.uid
           << ",\"itemId\":\"" << jsonEscape(e.itemId) << "\""
           << ",\"qty\":" << e.qty
           << ",\"enhanceLevel\":" << e.enhanceLevel
           << ",\"investedStones\":" << e.investedStones
           << ",\"locked\":" << (e.locked ? "true" : "false")
           << ",\"ownerJourneyId\":\"" << jsonEscape(e.ownerJourneyId) << "\""
           << ",\"pocket\":" << static_cast<int32_t>(e.pocket)
           << ",\"provenance\":\"" << jsonEscape(e.provenance) << "\""
           << ",\"unmappedRawPayload\":\"" << jsonEscape(e.unmappedRawPayload) << "\"}";
    }
    os << "]";
}

bool parseItemArray(JsonCursor& c, std::vector<UnifiedItemEntry>& out) {
    out.clear();
    if (!c.consume('[')) return false;
    if (c.consume(']')) return true;
    while (true) {
        if (!c.consume('{')) return false;
        UnifiedItemEntry e;
        if (!c.consume('}')) {
            while (true) {
                std::string k;
                if (!c.parseString(k) || !c.consume(':')) return false;
                int64_t iv = 0;
                if (k == "uid") { if (!c.parseInt64(e.uid)) return false; }
                else if (k == "itemId") { if (!c.parseString(e.itemId)) return false; }
                else if (k == "qty") { if (!c.parseInt64(iv)) return false; e.qty = static_cast<int32_t>(iv); }
                else if (k == "enhanceLevel") { if (!c.parseInt64(iv)) return false; e.enhanceLevel = static_cast<int32_t>(iv); }
                else if (k == "investedStones") { if (!c.parseInt64(iv)) return false; e.investedStones = static_cast<int32_t>(iv); }
                else if (k == "locked") { if (!c.parseBool(e.locked)) return false; }
                else if (k == "ownerJourneyId") { if (!c.parseString(e.ownerJourneyId)) return false; }
                else if (k == "pocket") { if (!c.parseInt64(iv)) return false; e.pocket = static_cast<ItemPocket>(iv); }
                else if (k == "provenance") { if (!c.parseString(e.provenance)) return false; }
                else if (k == "unmappedRawPayload") { if (!c.parseString(e.unmappedRawPayload)) return false; }
                else { if (!c.skipValue()) return false; }
                if (c.consume('}')) break;
                if (!c.consume(',')) return false;
            }
        }
        out.push_back(std::move(e));
        if (c.consume(']')) return true;
        if (!c.consume(',')) return false;
    }
}

bool parseStringArray(JsonCursor& c, std::vector<std::string>& out) {
    out.clear();
    if (!c.consume('[')) return false;
    if (c.consume(']')) return true;
    while (true) {
        std::string v;
        if (!c.parseString(v)) return false;
        out.push_back(std::move(v));
        if (c.consume(']')) return true;
        if (!c.consume(',')) return false;
    }
}

bool readFileText(const std::string& path, std::string& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    out = ss.str();
    return ifs.good() || ifs.eof();
}

} // namespace

UnifiedEconomyLedgerStorage::UnifiedEconomyLedgerStorage(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir), txMgr_(saveRootDir), recoveryMgr_(saveRootDir) {}

std::string UnifiedEconomyLedgerStorage::statePath() const {
    return (fs::path(saveRootDir_) / STATE_FILENAME).string();
}

std::string UnifiedEconomyLedgerStorage::archivePathFor(const std::string& journeyId) const {
    return (fs::path(saveRootDir_) / ARCHIVE_DIRNAME / journeyId / STATE_FILENAME).string();
}

std::string UnifiedEconomyLedgerStorage::serializeJson(const UnifiedEconomyState& st) {
    std::ostringstream os;
    os << "{";
    os << "\"schemaVersion\":" << st.schemaVersion << ",";
    os << "\"hdSaveVersion\":" << st.hdSaveVersion << ",";
    os << "\"journeyId\":\"" << jsonEscape(st.journeyId) << "\",";
    os << "\"generation\":" << st.generation << ",";
    os << "\"xuBalance\":" << st.xuBalance << ",";
    os << "\"bloodStoneBalance\":" << st.bloodStoneBalance << ",";
    os << "\"nextUid\":" << st.nextUid << ",";
    os << "\"recoveryLocked\":" << (st.recoveryLocked ? "true" : "false") << ",";
    os << "\"hoaLongKiemSeparateFromKey3Skill\":" << (st.hoaLongKiemSeparateFromKey3Skill ? "true" : "false") << ",";
    os << "\"rmsBaselineImported\":" << (st.rmsBaselineImported ? "true" : "false") << ",";
    os << "\"mergeConflictReason\":\"" << jsonEscape(st.mergeConflictReason) << "\",";
    os << "\"mainBag\":"; writeItemArray(os, st.mainBag); os << ",";
    os << "\"overflowPocket\":"; writeItemArray(os, st.overflowPocket); os << ",";
    os << "\"questPocket\":"; writeItemArray(os, st.questPocket); os << ",";

    os << "\"equipped\":[";
    for (size_t i = 0; i < st.equipped.size(); ++i) {
        const auto& eq = st.equipped[i];
        if (i > 0) os << ",";
        os << "{\"occupied\":" << (eq.occupied ? "true" : "false")
           << ",\"uid\":" << eq.uid
           << ",\"itemId\":\"" << jsonEscape(eq.itemId) << "\""
           << ",\"enhanceLevel\":" << eq.enhanceLevel
           << ",\"investedStones\":" << eq.investedStones
           << ",\"locked\":" << (eq.locked ? "true" : "false")
           << ",\"ownerJourneyId\":\"" << jsonEscape(eq.ownerJourneyId) << "\"}";
    }
    os << "],";

    os << "\"swords\":[";
    for (size_t i = 0; i < st.swords.size(); ++i) {
        const auto& sw = st.swords[i];
        if (i > 0) os << ",";
        os << "{\"swordId\":\"" << jsonEscape(sw.swordId) << "\""
           << ",\"swordIndex\":" << sw.swordIndex
           << ",\"owned\":" << (sw.owned ? "true" : "false")
           << ",\"acquiredSource\":\"" << jsonEscape(sw.acquiredSource) << "\""
           << ",\"ownerJourneyId\":\"" << jsonEscape(sw.ownerJourneyId) << "\"}";
    }
    os << "],";

    os << "\"pendingRewards\":[";
    for (size_t i = 0; i < st.pendingRewards.size(); ++i) {
        const auto& pr = st.pendingRewards[i];
        if (i > 0) os << ",";
        os << "{\"rewardId\":\"" << jsonEscape(pr.rewardId) << "\""
           << ",\"sourceTag\":\"" << jsonEscape(pr.sourceTag) << "\""
           << ",\"itemId\":\"" << jsonEscape(pr.itemId) << "\""
           << ",\"qty\":" << pr.qty
           << ",\"enhanceLevel\":" << pr.enhanceLevel
           << ",\"ownerJourneyId\":\"" << jsonEscape(pr.ownerJourneyId) << "\""
           << ",\"claimed\":" << (pr.claimed ? "true" : "false") << "}";
    }
    os << "],";

    os << "\"appliedTxIds\":[";
    for (size_t i = 0; i < st.appliedTxIds.size(); ++i) {
        if (i > 0) os << ",";
        os << "\"" << jsonEscape(st.appliedTxIds[i]) << "\"";
    }
    os << "],";

    os << "\"claimedRewardIds\":[";
    for (size_t i = 0; i < st.claimedRewardIds.size(); ++i) {
        if (i > 0) os << ",";
        os << "\"" << jsonEscape(st.claimedRewardIds[i]) << "\"";
    }
    os << "],";

    // Durable persistence of B3 ResourceSyncLedger
    os << "\"resourceLedger\":[";
    {
        bool first = true;
        for (const auto& kv : st.resourceLedger.entries()) {
            const auto& e = kv.second;
            if (!first) os << ",";
            first = false;
            os << "{\"txId\":\"" << jsonEscape(e.txId) << "\""
               << ",\"resourceKey\":\"" << jsonEscape(e.resourceKey) << "\""
               << ",\"sourceWorld\":\"" << jsonEscape(e.sourceWorld) << "\""
               << ",\"deltaOrValue\":" << e.deltaOrValue
               << ",\"isAbsoluteSnapshot\":" << (e.isAbsoluteSnapshot ? "true" : "false")
               << ",\"verified\":" << (e.verified ? "true" : "false") << "}";
        }
    }
    os << "],";

    // Durable persistence of B3 ProgressRewardLedger
    os << "\"rewardLedger\":[";
    {
        bool first = true;
        for (const auto& kv : st.rewardLedger.entries()) {
            const auto& e = kv.second;
            if (!first) os << ",";
            first = false;
            os << "{\"world\":\"" << jsonEscape(e.key.world) << "\""
               << ",\"characterKey\":\"" << jsonEscape(e.key.characterKey) << "\""
               << ",\"eventType\":\"" << jsonEscape(e.key.eventType) << "\""
               << ",\"stableId\":\"" << jsonEscape(e.key.stableId) << "\""
               << ",\"claimState\":" << static_cast<int32_t>(e.claimState)
               << ",\"sourceFlag\":\"" << jsonEscape(e.sourceFlag) << "\""
               << ",\"evidenceNote\":\"" << jsonEscape(e.evidenceNote) << "\"}";
        }
    }
    os << "]";

    os << "}";
    return os.str();
}

bool UnifiedEconomyLedgerStorage::parseJson(const std::string& json, UnifiedEconomyState& out, std::string& outErr) {
    out = UnifiedEconomyState{};
    JsonCursor c{json, 0};
    if (!c.consume('{')) {
        outErr = "Expected JSON object";
        return false;
    }
    bool sawSchema = false;
    bool sawJourney = false;
    if (!c.consume('}')) {
        while (true) {
            std::string k;
            if (!c.parseString(k) || !c.consume(':')) {
                outErr = "Malformed JSON key/colon";
                return false;
            }
            int64_t iv = 0;
            if (k == "schemaVersion") {
                if (!c.parseInt64(iv)) { outErr = "Bad schemaVersion"; return false; }
                out.schemaVersion = static_cast<int32_t>(iv);
                sawSchema = true;
            } else if (k == "hdSaveVersion") {
                if (!c.parseInt64(iv)) { outErr = "Bad hdSaveVersion"; return false; }
                out.hdSaveVersion = static_cast<int32_t>(iv);
            } else if (k == "journeyId") {
                if (!c.parseString(out.journeyId)) { outErr = "Bad journeyId"; return false; }
                sawJourney = true;
            } else if (k == "generation") {
                if (!c.parseUint64(out.generation)) { outErr = "Bad generation"; return false; }
            } else if (k == "xuBalance") {
                if (!c.parseInt64(out.xuBalance)) { outErr = "Bad xuBalance"; return false; }
            } else if (k == "bloodStoneBalance") {
                if (!c.parseInt64(out.bloodStoneBalance)) { outErr = "Bad bloodStoneBalance"; return false; }
            } else if (k == "nextUid") {
                if (!c.parseInt64(out.nextUid)) { outErr = "Bad nextUid"; return false; }
            } else if (k == "recoveryLocked") {
                if (!c.parseBool(out.recoveryLocked)) { outErr = "Bad recoveryLocked"; return false; }
            } else if (k == "hoaLongKiemSeparateFromKey3Skill") {
                if (!c.parseBool(out.hoaLongKiemSeparateFromKey3Skill)) { outErr = "Bad hoaLong flag"; return false; }
            } else if (k == "rmsBaselineImported") {
                if (!c.parseBool(out.rmsBaselineImported)) { outErr = "Bad rmsBaselineImported"; return false; }
            } else if (k == "mergeConflictReason") {
                if (!c.parseString(out.mergeConflictReason)) { outErr = "Bad mergeConflictReason"; return false; }
            } else if (k == "mainBag") {
                if (!parseItemArray(c, out.mainBag)) { outErr = "Bad mainBag"; return false; }
            } else if (k == "overflowPocket") {
                if (!parseItemArray(c, out.overflowPocket)) { outErr = "Bad overflowPocket"; return false; }
            } else if (k == "questPocket") {
                if (!parseItemArray(c, out.questPocket)) { outErr = "Bad questPocket"; return false; }
            } else if (k == "equipped") {
                if (!c.consume('[')) { outErr = "Bad equipped"; return false; }
                size_t idx = 0;
                if (!c.consume(']')) {
                    while (true) {
                        if (!c.consume('{')) { outErr = "Bad equipped entry"; return false; }
                        EquipmentSlotState eq;
                        if (!c.consume('}')) {
                            while (true) {
                                std::string ek;
                                if (!c.parseString(ek) || !c.consume(':')) { outErr = "Bad eq key"; return false; }
                                if (ek == "occupied") { if (!c.parseBool(eq.occupied)) return false; }
                                else if (ek == "uid") { if (!c.parseInt64(eq.uid)) return false; }
                                else if (ek == "itemId") { if (!c.parseString(eq.itemId)) return false; }
                                else if (ek == "enhanceLevel") { if (!c.parseInt64(iv)) return false; eq.enhanceLevel = static_cast<int32_t>(iv); }
                                else if (ek == "investedStones") { if (!c.parseInt64(iv)) return false; eq.investedStones = static_cast<int32_t>(iv); }
                                else if (ek == "locked") { if (!c.parseBool(eq.locked)) return false; }
                                else if (ek == "ownerJourneyId") { if (!c.parseString(eq.ownerJourneyId)) return false; }
                                else { if (!c.skipValue()) return false; }
                                if (c.consume('}')) break;
                                if (!c.consume(',')) return false;
                            }
                        }
                        if (idx < out.equipped.size()) out.equipped[idx] = eq;
                        ++idx;
                        if (c.consume(']')) break;
                        if (!c.consume(',')) { outErr = "Bad equipped comma"; return false; }
                    }
                }
            } else if (k == "swords") {
                if (!c.consume('[')) { outErr = "Bad swords"; return false; }
                size_t idx = 0;
                if (!c.consume(']')) {
                    while (true) {
                        if (!c.consume('{')) { outErr = "Bad sword obj"; return false; }
                        SwordOwnershipRecord sw;
                        if (!c.consume('}')) {
                            while (true) {
                                std::string sk;
                                if (!c.parseString(sk) || !c.consume(':')) return false;
                                if (sk == "swordId") { if (!c.parseString(sw.swordId)) return false; }
                                else if (sk == "swordIndex") { if (!c.parseInt64(iv)) return false; sw.swordIndex = static_cast<int32_t>(iv); }
                                else if (sk == "owned") { if (!c.parseBool(sw.owned)) return false; }
                                else if (sk == "acquiredSource") { if (!c.parseString(sw.acquiredSource)) return false; }
                                else if (sk == "ownerJourneyId") { if (!c.parseString(sw.ownerJourneyId)) return false; }
                                else { if (!c.skipValue()) return false; }
                                if (c.consume('}')) break;
                                if (!c.consume(',')) return false;
                            }
                        }
                        if (idx < out.swords.size()) out.swords[idx] = sw;
                        ++idx;
                        if (c.consume(']')) break;
                        if (!c.consume(',')) return false;
                    }
                }
            } else if (k == "pendingRewards") {
                if (!c.consume('[')) { outErr = "Bad pendingRewards"; return false; }
                if (!c.consume(']')) {
                    while (true) {
                        if (!c.consume('{')) return false;
                        PendingRewardEntry pr;
                        if (!c.consume('}')) {
                            while (true) {
                                std::string pk;
                                if (!c.parseString(pk) || !c.consume(':')) return false;
                                if (pk == "rewardId") { if (!c.parseString(pr.rewardId)) return false; }
                                else if (pk == "sourceTag") { if (!c.parseString(pr.sourceTag)) return false; }
                                else if (pk == "itemId") { if (!c.parseString(pr.itemId)) return false; }
                                else if (pk == "qty") { if (!c.parseInt64(iv)) return false; pr.qty = static_cast<int32_t>(iv); }
                                else if (pk == "enhanceLevel") { if (!c.parseInt64(iv)) return false; pr.enhanceLevel = static_cast<int32_t>(iv); }
                                else if (pk == "ownerJourneyId") { if (!c.parseString(pr.ownerJourneyId)) return false; }
                                else if (pk == "claimed") { if (!c.parseBool(pr.claimed)) return false; }
                                else { if (!c.skipValue()) return false; }
                                if (c.consume('}')) break;
                                if (!c.consume(',')) return false;
                            }
                        }
                        out.pendingRewards.push_back(std::move(pr));
                        if (c.consume(']')) break;
                        if (!c.consume(',')) return false;
                    }
                }
            } else if (k == "appliedTxIds") {
                if (!parseStringArray(c, out.appliedTxIds)) { outErr = "Bad appliedTxIds"; return false; }
            } else if (k == "claimedRewardIds") {
                if (!parseStringArray(c, out.claimedRewardIds)) { outErr = "Bad claimedRewardIds"; return false; }
            } else if (k == "resourceLedger") {
                if (!c.consume('[')) { outErr = "Bad resourceLedger"; return false; }
                if (!c.consume(']')) {
                    while (true) {
                        if (!c.consume('{')) return false;
                        ns3unified::ResourceSyncEntry re;
                        if (!c.consume('}')) {
                            while (true) {
                                std::string rk;
                                if (!c.parseString(rk) || !c.consume(':')) return false;
                                if (rk == "txId") { if (!c.parseString(re.txId)) return false; }
                                else if (rk == "resourceKey") { if (!c.parseString(re.resourceKey)) return false; }
                                else if (rk == "sourceWorld") { if (!c.parseString(re.sourceWorld)) return false; }
                                else if (rk == "deltaOrValue") { if (!c.parseInt64(re.deltaOrValue)) return false; }
                                else if (rk == "isAbsoluteSnapshot") { if (!c.parseBool(re.isAbsoluteSnapshot)) return false; }
                                else if (rk == "verified") { if (!c.parseBool(re.verified)) return false; }
                                else { if (!c.skipValue()) return false; }
                                if (c.consume('}')) break;
                                if (!c.consume(',')) return false;
                            }
                        }
                        out.resourceLedger.record(re);
                        if (c.consume(']')) break;
                        if (!c.consume(',')) return false;
                    }
                }
            } else if (k == "rewardLedger") {
                if (!c.consume('[')) { outErr = "Bad rewardLedger"; return false; }
                if (!c.consume(']')) {
                    while (true) {
                        if (!c.consume('{')) return false;
                        ns3unified::RewardLedgerEntry pe;
                        if (!c.consume('}')) {
                            while (true) {
                                std::string pk;
                                if (!c.parseString(pk) || !c.consume(':')) return false;
                                if (pk == "world") { if (!c.parseString(pe.key.world)) return false; }
                                else if (pk == "characterKey") { if (!c.parseString(pe.key.characterKey)) return false; }
                                else if (pk == "eventType") { if (!c.parseString(pe.key.eventType)) return false; }
                                else if (pk == "stableId") { if (!c.parseString(pe.key.stableId)) return false; }
                                else if (pk == "claimState") { if (!c.parseInt64(iv)) return false; pe.claimState = static_cast<ns3unified::RewardClaimState>(iv); }
                                else if (pk == "sourceFlag") { if (!c.parseString(pe.sourceFlag)) return false; }
                                else if (pk == "evidenceNote") { if (!c.parseString(pe.evidenceNote)) return false; }
                                else { if (!c.skipValue()) return false; }
                                if (c.consume('}')) break;
                                if (!c.consume(',')) return false;
                            }
                        }
                        if (!pe.key.stableId.empty()) {
                            out.rewardLedger.record(pe);
                        }
                        if (c.consume(']')) break;
                        if (!c.consume(',')) return false;
                    }
                }
            } else {
                if (!c.skipValue()) { outErr = "Bad unknown field"; return false; }
            }
            if (c.consume('}')) break;
            if (!c.consume(',')) { outErr = "Expected comma or }"; return false; }
        }
    }
    if (!sawSchema || !sawJourney) {
        outErr = "Missing required schemaVersion or journeyId";
        return false;
    }
    if (out.xuBalance < 0 || out.xuBalance > kMaxXuBalance || out.bloodStoneBalance < 0) {
        outErr = "Out-of-range currency balance";
        return false;
    }
    return true;
}

ns3unified::RecoveryReport UnifiedEconomyLedgerStorage::recoverAndLoad(
    UnifiedEconomyState& outState,
    bool& outLoaded,
    ns3unified::FaultInjectionPoint fault) {
    outLoaded = false;
    ns3unified::RecoveryReport rep = recoveryMgr_.recoverOnStartup({}, fault);
    if (!rep.recoveredCleanly || rep.recoveryBlockedWrites) {
        outState.recoveryLocked = true;
        return rep;
    }
    std::string err;
    if (fs::exists(statePath())) {
        if (loadFromDisk(outState, err)) {
            outLoaded = true;
        } else {
            rep.recoveredCleanly = false;
            rep.recoveryBlockedWrites = true;
            rep.actionSummary = "Economy state JSON corrupt: " + err;
            outState.recoveryLocked = true;
        }
    }
    return rep;
}

bool UnifiedEconomyLedgerStorage::loadFromDisk(UnifiedEconomyState& outState,
                                               std::string& outErr,
                                               const std::string& expectedJourneyId) const {
    std::string raw;
    if (!readFileText(statePath(), raw)) {
        outErr = "Economy state file unreadable";
        return false;
    }
    if (!parseJson(raw, outState, outErr)) {
        return false;
    }
    if (!expectedJourneyId.empty() && outState.journeyId != expectedJourneyId) {
        outErr = "Journey ID mismatch on disk";
        return false;
    }
    return true;
}

ns3unified::TransactionResult UnifiedEconomyLedgerStorage::commitAtomic(
    const UnifiedEconomyState& nextState,
    const std::string& txId,
    const std::vector<ns3unified::SaveFilePayload>& extraFiles,
    ns3unified::FaultInjectionPoint fault) {
    ns3unified::TransactionRequest req;
    req.txId = txId;
    uint64_t liveGen = txMgr_.readLiveGenerationFromDisk();
    req.expectedCurrentGeneration = liveGen;
    req.nextGeneration = liveGen + 1;
    req.fault = fault;

    UnifiedEconomyState stamped = nextState;
    stamped.generation = req.nextGeneration;
    std::string payload = serializeJson(stamped);

    ns3unified::SaveFilePayload mainFile;
    mainFile.logicalName = STATE_FILENAME;
    mainFile.data.assign(payload.begin(), payload.end());
    mainFile.byteSize = mainFile.data.size();
    mainFile.fnv1a64 = ns3unified::computeBytesFnv1a64(mainFile.data);
    req.files.push_back(std::move(mainFile));
    for (const auto& ef : extraFiles) {
        req.files.push_back(ef);
    }
    return txMgr_.execute(req, liveGen);
}

bool UnifiedEconomyLedgerStorage::archiveJourneyState(const std::string& journeyId,
                                                      const UnifiedEconomyState& state,
                                                      std::string& outErr) const {
    if (journeyId.empty()) {
        outErr = "Empty journeyId for archive";
        return false;
    }
    std::error_code ec;
    fs::path dir = fs::path(saveRootDir_) / ARCHIVE_DIRNAME / journeyId;
    fs::create_directories(dir, ec);
    if (ec) {
        outErr = "Failed to create archive dir: " + ec.message();
        return false;
    }
    fs::path tmp = dir / (std::string(STATE_FILENAME) + ".tmp");
    fs::path dst = dir / STATE_FILENAME;
    std::string json = serializeJson(state);
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            outErr = "Failed to open archive tmp file";
            return false;
        }
        ofs.write(json.data(), static_cast<std::streamsize>(json.size()));
        ofs.flush();
        if (!ofs.good()) {
            outErr = "Failed to write archive tmp file";
            return false;
        }
    }
    fs::rename(tmp, dst, ec);
    if (ec) {
        outErr = "Failed to rename archive file: " + ec.message();
        return false;
    }
    return true;
}

bool UnifiedEconomyLedgerStorage::restoreArchivedJourneyState(
    const std::string& journeyId,
    const std::string& txId,
    UnifiedEconomyState& outRestored,
    std::string& outErr,
    ns3unified::FaultInjectionPoint fault) {
    std::string raw;
    if (!readFileText(archivePathFor(journeyId), raw)) {
        outErr = "Archive not found for journey: " + journeyId;
        return false;
    }
    if (!parseJson(raw, outRestored, outErr)) {
        return false;
    }
    if (outRestored.journeyId != journeyId) {
        outErr = "Archived journeyId mismatch";
        return false;
    }
    auto res = commitAtomic(outRestored, txId, {}, fault);
    if (!res.success) {
        outErr = res.errorMessage;
        return false;
    }
    outRestored.generation = res.committedGeneration;
    return true;
}

} // namespace ns3economy
