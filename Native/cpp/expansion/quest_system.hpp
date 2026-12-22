#pragma once
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif

#include "inventory_system.hpp"
#include "item_database.hpp"
#include "world_progress.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ns3exp {

namespace qjson {

struct Value {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ };
    Type type = NUL;
    bool b = false;
    double n = 0.0;
    std::string s;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    bool isNull() const { return type == NUL; }
    bool isBool() const { return type == BOOL; }
    bool isNum() const { return type == NUM; }
    bool isStr() const { return type == STR; }
    bool isArr() const { return type == ARR; }
    bool isObj() const { return type == OBJ; }

    const Value* get(const std::string& k) const {
        if (type != OBJ) return nullptr;
        auto it = obj.find(k);
        return (it != obj.end()) ? &it->second : nullptr;
    }
    std::string str(const std::string& k, const std::string& def = "") const {
        const Value* v = get(k);
        return (v && v->isStr()) ? v->s : def;
    }
    int32_t i32(const std::string& k, int32_t def = 0) const {
        const Value* v = get(k);
        return (v && v->isNum()) ? static_cast<int32_t>(v->n) : def;
    }
    bool boolean(const std::string& k, bool def = false) const {
        const Value* v = get(k);
        return (v && v->isBool()) ? v->b : def;
    }
};

class Parser {
public:
    explicit Parser(const std::string& src) : src_(src), pos_(0) {}

    bool parse(Value& out) {
        skipWs();
        if (!parseValue(out)) return false;
        skipWs();
        return true;
    }

private:
    const std::string& src_;
    size_t pos_;

    void skipWs() {
        while (pos_ < src_.size() && (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\r' || src_[pos_] == '\n')) {
            ++pos_;
        }
    }

    bool parseValue(Value& out) {
        skipWs();
        if (pos_ >= src_.size()) return false;
        char c = src_[pos_];
        if (c == '{') return parseObj(out);
        if (c == '[') return parseArr(out);
        if (c == '"') {
            out.type = Value::STR;
            return parseString(out.s);
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4; out.type = Value::BOOL; out.b = true; return true;
        }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5; out.type = Value::BOOL; out.b = false; return true;
        }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4; out.type = Value::NUL; return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNum(out);
        }
        return false;
    }

    bool parseString(std::string& out) {
        if (pos_ >= src_.size() || src_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= src_.size()) return false;
                char e = src_[pos_++];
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
                        if (pos_ + 4 > src_.size()) return false;
                        unsigned int cp = static_cast<unsigned int>(std::strtoul(src_.substr(pos_, 4).c_str(), nullptr, 16));
                        pos_ += 4;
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
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseNum(Value& out) {
        size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        while (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.' || src_[pos_] == 'e' || src_[pos_] == 'E' || src_[pos_] == '+' || src_[pos_] == '-')) {
            if ((src_[pos_] == '+' || src_[pos_] == '-') && pos_ > start && src_[pos_ - 1] != 'e' && src_[pos_ - 1] != 'E') break;
            ++pos_;
        }
        out.type = Value::NUM;
        out.n = std::strtod(src_.substr(start, pos_ - start).c_str(), nullptr);
        return true;
    }

    bool parseArr(Value& out) {
        ++pos_; // '['
        out.type = Value::ARR;
        out.arr.clear();
        skipWs();
        if (pos_ < src_.size() && src_[pos_] == ']') { ++pos_; return true; }
        while (pos_ < src_.size()) {
            Value elem;
            if (!parseValue(elem)) return false;
            out.arr.push_back(std::move(elem));
            skipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') { ++pos_; continue; }
            if (pos_ < src_.size() && src_[pos_] == ']') { ++pos_; return true; }
            return false;
        }
        return false;
    }

    bool parseObj(Value& out) {
        ++pos_; // '{'
        out.type = Value::OBJ;
        out.obj.clear();
        skipWs();
        if (pos_ < src_.size() && src_[pos_] == '}') { ++pos_; return true; }
        while (pos_ < src_.size()) {
            skipWs();
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (pos_ >= src_.size() || src_[pos_] != ':') return false;
            ++pos_;
            Value val;
            if (!parseValue(val)) return false;
            out.obj[std::move(key)] = std::move(val);
            skipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') { ++pos_; continue; }
            if (pos_ < src_.size() && src_[pos_] == '}') { ++pos_; return true; }
            return false;
        }
        return false;
    }
};

inline std::string escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

} // namespace qjson

enum QuestState : int32_t {
    QSTATE_LOCKED = 0,
    QSTATE_AVAILABLE = 1,
    QSTATE_ACTIVE = 2,
    QSTATE_READY_TO_TURN_IN = 3,
    QSTATE_COMPLETED = 4,
    QSTATE_SKIPPED_BYPASS = 5
};

inline const char* questStateToString(QuestState s) {
    switch (s) {
        case QSTATE_LOCKED: return "LOCKED";
        case QSTATE_AVAILABLE: return "AVAILABLE";
        case QSTATE_ACTIVE: return "ACTIVE";
        case QSTATE_READY_TO_TURN_IN: return "READY_TO_TURN_IN";
        case QSTATE_COMPLETED: return "COMPLETED";
        case QSTATE_SKIPPED_BYPASS: return "SKIPPED_BYPASS";
    }
    return "LOCKED";
}

inline QuestState questStateFromString(const std::string& s) {
    if (s == "AVAILABLE") return QSTATE_AVAILABLE;
    if (s == "ACTIVE") return QSTATE_ACTIVE;
    if (s == "READY_TO_TURN_IN") return QSTATE_READY_TO_TURN_IN;
    if (s == "COMPLETED") return QSTATE_COMPLETED;
    if (s == "SKIPPED_BYPASS") return QSTATE_SKIPPED_BYPASS;
    return QSTATE_LOCKED;
}

struct QuestRewardItemDef {
    std::string itemId;
    int32_t qty = 1;
};

struct QuestStepDef {
    std::string stepId;
    std::string action;
    std::string confirmEvent;
    int32_t progressTarget = 1;
    int32_t mapId = 0;
    int32_t coordX = 0;
    int32_t coordY = 0;
    bool optional = false;
    std::string setsFlagOnTrigger;
    std::string retroactiveExpr;
    std::string deliveryMode;
    std::string deliveryItemId;
    int32_t deliveryQty = 0;
    std::string deliveryNpcId;
    bool requiresEngineTransaction = false;
};

struct QuestConditionDef {
    std::vector<std::string> all;
    std::vector<std::string> any;
};

struct QuestDef {
    std::string id;
    std::string type; // MAIN, SIDE, HIDDEN
    std::string name;
    std::string chapter;
    std::string arc;
    std::string giver;
    int32_t mapId = 0;
    int32_t coordX = 0;
    int32_t coordY = 0;
    QuestConditionDef openCondition;
    std::vector<QuestStepDef> steps;
    std::string hudText;
    std::string journalActive;
    std::string journalCompleted;
    int32_t rewardXu = 0;
    int32_t rewardExpProposed = 0; // Metadata only; NEVER added to engine exp_ in 3.6C
    std::vector<QuestRewardItemDef> rewardItems;
    std::vector<std::string> nextQuests;
    std::vector<std::string> cutsceneIds;
    std::string dialogueId;
};

struct CutsceneDef {
    std::string id;
    std::string name;
    int32_t mapId = 0;
    bool skippable = true;
    std::string playOnceFlag;
    QuestConditionDef triggerCondition;
    std::vector<std::pair<std::string, bool>> onSkipFlags;
    std::string linkedQuestId;
};

struct QuestRuntimeEntry {
    QuestState state = QSTATE_LOCKED;
    bool rewardClaimed = false;
    std::vector<int32_t> stepProgress;
    std::vector<std::set<std::string>> stepSubIds;
};

struct QuestActionResult {
    bool ok = false;
    std::string code;
    std::string message;
    std::string questId;
    int32_t grantedXu = 0;
    std::vector<QuestRewardItemDef> grantedItems;
};

class QuestSystem {
public:
    QuestSystem() = default;

    void resetRuntime() {
        runtime_.clear();
        flags_.clear();
        seenCutscenes_.clear();
        pendingCutsceneId_.clear();
        trackedQuestId_.clear();
        unsupportedConditions_.clear();
        for (const auto& q : defs_) {
            QuestRuntimeEntry rt;
            rt.state = QSTATE_LOCKED;
            rt.rewardClaimed = false;
            rt.stepProgress.assign(q.steps.size(), 0);
            rt.stepSubIds.assign(q.steps.size(), {});
            runtime_[q.id] = std::move(rt);
        }
    }

    bool isLoaded() const { return !defs_.empty(); }

    bool loadQuestsJson(const std::string& jsonText) {
        qjson::Value root;
        qjson::Parser parser(jsonText);
        if (!parser.parse(root) || !root.isObj()) return false;
        const qjson::Value* arr = root.get("quests");
        if (!arr || !arr->isArr()) return false;

        defs_.clear();
        defIndex_.clear();
        for (const auto& qv : arr->arr) {
            if (!qv.isObj()) continue;
            QuestDef q;
            q.id = qv.str("id");
            if (q.id.empty()) continue;
            q.type = qv.str("type", "MAIN");
            q.name = qv.str("name");
            q.chapter = qv.str("chapter");
            q.arc = qv.str("arc");
            q.giver = qv.str("giver");
            q.mapId = qv.i32("mapId", 0);
            if (const qjson::Value* c = qv.get("coord"); c && c->isArr() && c->arr.size() >= 2) {
                q.coordX = static_cast<int32_t>(c->arr[0].n);
                q.coordY = static_cast<int32_t>(c->arr[1].n);
            }
            parseCondition(qv.get("openCondition"), q.openCondition);
            if (const qjson::Value* st = qv.get("steps"); st && st->isArr()) {
                for (const auto& sv : st->arr) {
                    if (!sv.isObj()) continue;
                    QuestStepDef s;
                    s.stepId = sv.str("stepId");
                    s.action = sv.str("action");
                    s.confirmEvent = sv.str("confirmEvent");
                    s.progressTarget = std::max(1, sv.i32("progressTarget", 1));
                    s.mapId = sv.i32("mapId", q.mapId);
                    if (const qjson::Value* sc = sv.get("coord"); sc && sc->isArr() && sc->arr.size() >= 2) {
                        s.coordX = static_cast<int32_t>(sc->arr[0].n);
                        s.coordY = static_cast<int32_t>(sc->arr[1].n);
                    }
                    s.optional = sv.boolean("optional", false);
                    s.setsFlagOnTrigger = sv.str("setsFlagOnTrigger");
                    s.retroactiveExpr = sv.str("retroactiveExpr");
                    s.deliveryMode = sv.str("deliveryMode");
                    s.deliveryItemId = sv.str("deliveryItemId");
                    s.deliveryQty = sv.i32("deliveryQty", 0);
                    s.deliveryNpcId = sv.str("deliveryNpcId");
                    s.requiresEngineTransaction = sv.boolean("requiresEngineTransaction", false);
                    q.steps.push_back(std::move(s));
                }
            }
            q.hudText = qv.str("hudText");
            q.journalActive = qv.str("journalActive");
            q.journalCompleted = qv.str("journalCompleted");
            if (const qjson::Value* rw = qv.get("reward"); rw && rw->isObj()) {
                q.rewardXu = rw->i32("xu", 0);
                q.rewardExpProposed = rw->i32("expProposed", 0);
                if (const qjson::Value* ri = rw->get("items"); ri && ri->isArr()) {
                    for (const auto& iv : ri->arr) {
                        if (!iv.isObj()) continue;
                        QuestRewardItemDef item;
                        item.itemId = iv.str("itemId");
                        item.qty = std::max(1, iv.i32("qty", 1));
                        if (!item.itemId.empty()) q.rewardItems.push_back(std::move(item));
                    }
                }
            }
            if (const qjson::Value* nq = qv.get("nextQuests"); nq && nq->isArr()) {
                for (const auto& nv : nq->arr) if (nv.isStr()) q.nextQuests.push_back(nv.s);
            }
            if (const qjson::Value* cs = qv.get("cutsceneIds"); cs && cs->isArr()) {
                for (const auto& cv : cs->arr) if (cv.isStr()) q.cutsceneIds.push_back(cv.s);
            }
            q.dialogueId = qv.str("dialogueId");
            defIndex_[q.id] = defs_.size();
            defs_.push_back(std::move(q));
        }
        resetRuntime();
        return !defs_.empty();
    }

    bool loadCutscenesJson(const std::string& jsonText) {
        qjson::Value root;
        qjson::Parser parser(jsonText);
        if (!parser.parse(root) || !root.isObj()) return false;
        const qjson::Value* arr = root.get("cutscenes");
        if (!arr || !arr->isArr()) return false;

        cutscenes_.clear();
        cutsceneIndex_.clear();
        for (const auto& cv : arr->arr) {
            if (!cv.isObj()) continue;
            CutsceneDef c;
            c.id = cv.str("id");
            if (c.id.empty()) continue;
            c.name = cv.str("name");
            c.mapId = cv.i32("mapId", 0);
            c.skippable = cv.boolean("skippable", true);
            c.playOnceFlag = cv.str("playOnceFlag");
            parseCondition(cv.get("triggerCondition"), c.triggerCondition);
            if (const qjson::Value* sf = cv.get("onSkipFlags"); sf && sf->isArr()) {
                for (const auto& fv : sf->arr) {
                    if (!fv.isStr()) continue;
                    auto eq = fv.s.find('=');
                    if (eq != std::string::npos) {
                        std::string k = trim(fv.s.substr(0, eq));
                        std::string v = trim(fv.s.substr(eq + 1));
                        c.onSkipFlags.push_back({k, v == "true"});
                    }
                }
            }
            c.linkedQuestId = cv.str("linkedQuestId");
            cutsceneIndex_[c.id] = cutscenes_.size();
            cutscenes_.push_back(std::move(c));
        }
        return !cutscenes_.empty();
    }

    // 3.6D Additive loader: appends new quests without wiping 3.6C or creating duplicates
    bool appendQuestsJson(const std::string& jsonText) {
        qjson::Value root;
        qjson::Parser parser(jsonText);
        if (!parser.parse(root) || !root.isObj()) return false;
        const qjson::Value* arr = root.get("quests");
        if (!arr || !arr->isArr()) return false;
        std::string scope = root.str("activeScope");
        if (!scope.empty()) activeScope_ = scope;

        size_t added = 0;
        for (const auto& qv : arr->arr) {
            if (!qv.isObj()) continue;
            std::string qid = qv.str("id");
            if (qid.empty() || defIndex_.find(qid) != defIndex_.end()) continue;
            QuestDef q;
            q.id = qid;
            q.type = qv.str("type", "MAIN");
            q.name = qv.str("name");
            q.chapter = qv.str("chapter");
            q.arc = qv.str("arc");
            q.giver = qv.str("giver");
            q.mapId = qv.i32("mapId", 0);
            if (const qjson::Value* c = qv.get("coord"); c && c->isArr() && c->arr.size() >= 2) {
                q.coordX = static_cast<int32_t>(c->arr[0].n);
                q.coordY = static_cast<int32_t>(c->arr[1].n);
            }
            parseCondition(qv.get("openCondition"), q.openCondition);
            if (const qjson::Value* st = qv.get("steps"); st && st->isArr()) {
                for (const auto& sv : st->arr) {
                    if (!sv.isObj()) continue;
                    QuestStepDef s;
                    s.stepId = sv.str("stepId");
                    s.action = sv.str("action");
                    s.confirmEvent = sv.str("confirmEvent");
                    s.progressTarget = std::max(1, sv.i32("progressTarget", 1));
                    s.mapId = sv.i32("mapId", q.mapId);
                    if (const qjson::Value* sc = sv.get("coord"); sc && sc->isArr() && sc->arr.size() >= 2) {
                        s.coordX = static_cast<int32_t>(sc->arr[0].n);
                        s.coordY = static_cast<int32_t>(sc->arr[1].n);
                    }
                    s.optional = sv.boolean("optional", false);
                    s.setsFlagOnTrigger = sv.str("setsFlagOnTrigger");
                    s.retroactiveExpr = sv.str("retroactiveExpr");
                    s.deliveryMode = sv.str("deliveryMode");
                    s.deliveryItemId = sv.str("deliveryItemId");
                    s.deliveryQty = sv.i32("deliveryQty", 0);
                    s.deliveryNpcId = sv.str("deliveryNpcId");
                    s.requiresEngineTransaction = sv.boolean("requiresEngineTransaction", false);
                    q.steps.push_back(std::move(s));
                }
            }
            q.hudText = qv.str("hudText");
            q.journalActive = qv.str("journalActive");
            q.journalCompleted = qv.str("journalCompleted");
            if (const qjson::Value* rw = qv.get("reward"); rw && rw->isObj()) {
                q.rewardXu = rw->i32("xu", 0);
                q.rewardExpProposed = rw->i32("expProposed", 0);
                if (const qjson::Value* ri = rw->get("items"); ri && ri->isArr()) {
                    for (const auto& iv : ri->arr) {
                        if (!iv.isObj()) continue;
                        QuestRewardItemDef item;
                        item.itemId = iv.str("itemId");
                        item.qty = std::max(1, iv.i32("qty", 1));
                        if (!item.itemId.empty()) q.rewardItems.push_back(std::move(item));
                    }
                }
            }
            if (const qjson::Value* nq = qv.get("nextQuests"); nq && nq->isArr()) {
                for (const auto& nv : nq->arr) if (nv.isStr()) q.nextQuests.push_back(nv.s);
            }
            if (const qjson::Value* cs = qv.get("cutsceneIds"); cs && cs->isArr()) {
                for (const auto& cv : cs->arr) if (cv.isStr()) q.cutsceneIds.push_back(cv.s);
            }
            q.dialogueId = qv.str("dialogueId");
            QuestRuntimeEntry rt;
            rt.state = QSTATE_LOCKED;
            rt.rewardClaimed = false;
            rt.stepProgress.assign(q.steps.size(), 0);
            rt.stepSubIds.assign(q.steps.size(), {});
            runtime_[q.id] = std::move(rt);
            defIndex_[q.id] = defs_.size();
            defs_.push_back(std::move(q));
            ++added;
        }
        return added > 0 || !defs_.empty();
    }

    bool appendCutscenesJson(const std::string& jsonText) {
        qjson::Value root;
        qjson::Parser parser(jsonText);
        if (!parser.parse(root) || !root.isObj()) return false;
        const qjson::Value* arr = root.get("cutscenes");
        if (!arr || !arr->isArr()) return false;

        for (const auto& cv : arr->arr) {
            if (!cv.isObj()) continue;
            std::string cid = cv.str("id");
            if (cid.empty() || cutsceneIndex_.find(cid) != cutsceneIndex_.end()) continue;
            CutsceneDef c;
            c.id = cid;
            c.name = cv.str("name");
            c.mapId = cv.i32("mapId", 0);
            c.skippable = cv.boolean("skippable", true);
            c.playOnceFlag = cv.str("playOnceFlag");
            parseCondition(cv.get("triggerCondition"), c.triggerCondition);
            if (const qjson::Value* sf = cv.get("onSkipFlags"); sf && sf->isArr()) {
                for (const auto& fv : sf->arr) {
                    if (!fv.isStr()) continue;
                    auto eq = fv.s.find('=');
                    if (eq != std::string::npos) {
                        std::string k = trim(fv.s.substr(0, eq));
                        std::string v = trim(fv.s.substr(eq + 1));
                        c.onSkipFlags.push_back({k, v == "true"});
                    }
                }
            }
            c.linkedQuestId = cv.str("linkedQuestId");
            cutsceneIndex_[c.id] = cutscenes_.size();
            cutscenes_.push_back(std::move(c));
        }
        return !cutscenes_.empty();
    }

    // Strict condition evaluator: NEVER defaults unknown expressions to true!
    bool evaluateExpr(const std::string& rawExpr, int32_t currentMapId, const WorldProgress& wp,
                      const std::string& liveEvent = "") const {
        std::string expr = trim(rawExpr);
        if (expr.empty()) return false;

        // Strip outer balanced parentheses
        while (expr.size() >= 2 && expr.front() == '(' && expr.back() == ')') {
            int depth = 0;
            bool wrapsAll = true;
            for (size_t i = 0; i < expr.size(); ++i) {
                if (expr[i] == '(') ++depth;
                else if (expr[i] == ')') --depth;
                if (depth == 0 && i + 1 < expr.size()) { wrapsAll = false; break; }
            }
            if (!wrapsAll) break;
            expr = trim(expr.substr(1, expr.size() - 2));
        }
        // Top-level disjunction || (respecting parentheses)
        {
            int depth = 0;
            for (size_t i = 0; i + 1 < expr.size(); ++i) {
                if (expr[i] == '(') ++depth;
                else if (expr[i] == ')') --depth;
                else if (depth == 0 && expr[i] == '|' && expr[i + 1] == '|') {
                    return evaluateExpr(expr.substr(0, i), currentMapId, wp, liveEvent) ||
                           evaluateExpr(expr.substr(i + 2), currentMapId, wp, liveEvent);
                }
            }
        }
        // Top-level conjunction && (respecting parentheses)
        {
            int depth = 0;
            for (size_t i = 0; i + 1 < expr.size(); ++i) {
                if (expr[i] == '(') ++depth;
                else if (expr[i] == ')') --depth;
                else if (depth == 0 && expr[i] == '&' && expr[i + 1] == '&') {
                    return evaluateExpr(expr.substr(0, i), currentMapId, wp, liveEvent) &&
                           evaluateExpr(expr.substr(i + 2), currentMapId, wp, liveEvent);
                }
            }
        }

        // mapId == N
        if (expr.rfind("mapId ==", 0) == 0) {
            int32_t target = std::atoi(trim(expr.substr(8)).c_str());
            return currentMapId == target;
        }
        // q_done:QID
        if (expr.rfind("q_done:", 0) == 0) {
            std::string qid = trim(expr.substr(7));
            auto it = runtime_.find(qid);
            return (it != runtime_.end() && it->second.state == QSTATE_COMPLETED);
        }
        // interact:TARGET or reach:TARGET (matched against liveEvent)
        if (expr.rfind("interact:", 0) == 0 || expr.rfind("reach:", 0) == 0) {
            return !liveEvent.empty() && liveEvent == expr;
        }
        // hasItem('ID') — backed by WorldProgress evidence (e.g. chest 8401 for eq_tal_huyet_nguyet_ngoc_boi) or live flag
        if (expr.rfind("hasItem(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(8, expr.size() - 9));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            if (inner == "eq_tal_huyet_nguyet_ngoc_boi") {
                return wp.isChestOpened(8401) || getFlag("has_item_" + inner);
            }
            return getFlag("has_item_" + inner);
        }
        // exploredMaps.has(N)
        if (expr.rfind("exploredMaps.has(", 0) == 0 && expr.back() == ')') {
            int32_t mid = std::atoi(expr.substr(17, expr.size() - 18).c_str());
            return wp.isMapExplored(mid);
        }
        // openedChests.has(N)
        if (expr.rfind("openedChests.has(", 0) == 0 && expr.back() == ')') {
            int32_t cid = std::atoi(expr.substr(17, expr.size() - 18).c_str());
            return wp.isChestOpened(cid);
        }
        // completedInteractables.has('ID') or ("ID")
        if (expr.rfind("completedInteractables.has(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(27, expr.size() - 28));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            return wp.isInteractableCompleted(inner);
        }
        // solvedMechanisms.has('ID') (also checks openedShortcuts for shortcut levers like sc_107_upper_drop)
        if (expr.rfind("solvedMechanisms.has(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(21, expr.size() - 22));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            return wp.solvedMechanisms().count(inner) > 0 || wp.openedShortcuts().count(inner) > 0;
        }
        // solved:ID shorthand (used in CS_07 triggerCondition)
        if (expr.rfind("solved:", 0) == 0) {
            std::string inner = trim(expr.substr(7));
            return wp.solvedMechanisms().count(inner) > 0 || wp.openedShortcuts().count(inner) > 0;
        }
        // openedShortcuts.has('ID')
        if (expr.rfind("openedShortcuts.has(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(20, expr.size() - 21));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            return wp.openedShortcuts().count(inner) > 0;
        }
        // brokenCocoons.size() >= N
        if (expr.rfind("brokenCocoons.size()", 0) == 0) {
            size_t ge = expr.find(">=");
            if (ge != std::string::npos) {
                int32_t need = std::atoi(trim(expr.substr(ge + 2)).c_str());
                return static_cast<int32_t>(wp.brokenCocoons().size()) >= need;
            }
        }
        // brokenCocoons.has('ID')
        if (expr.rfind("brokenCocoons.has(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(18, expr.size() - 19));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            return wp.brokenCocoons().count(inner) > 0;
        }
        // flag == true / flag == false
        size_t eqPos = expr.find("==");
        if (eqPos != std::string::npos) {
            std::string lhs = trim(expr.substr(0, eqPos));
            std::string rhs = trim(expr.substr(eqPos + 2));
            if (rhs == "true" || rhs == "false") {
                bool want = (rhs == "true");
                if (lhs == "wolfGodDefeated") return wp.isWolfGodDefeated() == want;
                if (lhs == "spiderQueenDefeated") return wp.isSpiderQueenDefeated() == want;
                if (lhs == "ancientGuardianDefeated") return wp.isAncientGuardianDefeated() == want;
                if (lhs == "vaultWardenDefeated") return wp.isVaultWardenDefeated() == want;
                if (lhs == "templeGateOpen") {
                    bool gateOpen = wp.isAncientGuardianDefeated() ||
                        (wp.solvedMechanisms().count("mech_109_lantern_1") > 0 &&
                         wp.solvedMechanisms().count("mech_109_lantern_2") > 0 &&
                         wp.solvedMechanisms().count("mech_109_lantern_3") > 0 &&
                         wp.solvedMechanisms().count("mech_109_bell") > 0 &&
                         wp.solvedMechanisms().count("mech_109_rune_1") > 0 &&
                         wp.solvedMechanisms().count("mech_109_rune_2") > 0 &&
                         wp.solvedMechanisms().count("mech_109_rune_3") > 0);
                    return gateOpen == want;
                }
                if (lhs == "hasPoisonSeal") return wp.hasPoisonSeal() == want;
                if (lhs == "hasSpiritSeal") return wp.hasSpiritSeal() == want;
                if (lhs == "hasBloodSeal") return wp.hasBloodSeal() == want;
                if (lhs == "hasAllThreeSeals") return wp.hasAllThreeSeals() == want;
                if (lhs == "blizzardSwordsmanDefeated") return wp.isBlizzardSwordsmanDefeated() == want;
                if (lhs == "mountainWinchUnlocked") return wp.isMountainWinchUnlocked() == want;
                if (lhs == "wolfGodRewardGranted") return wp.isWolfGodRewardGranted() == want;
                if (lhs == "postgame_unlock") return (getFlag("postgame_unlock") || getFlag("story_aftercredit_bell_seen")) == want;
                if (lhs == "hasKazumaRelic") return (getFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi") || getFlag("has_item_eq_wpn_blood_moon_blade")) == want;
                if (lhs.rfind("story_", 0) == 0) {
                    return getFlag(lhs) == want;
                }
            }
        }

        if (expr.rfind("hasItem(", 0) == 0 && expr.back() == ')') {
            std::string inner = trim(expr.substr(8, expr.size() - 9));
            if (inner.size() >= 2 && ((inner.front() == '\'' && inner.back() == '\'') || (inner.front() == '"' && inner.back() == '"'))) {
                inner = inner.substr(1, inner.size() - 2);
            }
            if (inner == "eq_tal_huyet_nguyet_ngoc_boi" && wp.isChestOpened(8401)) return true;
            return getFlag("has_item_" + inner);
        }

        // Unsupported condition: explicitly record and return FALSE (never default true!)
        unsupportedConditions_.insert(expr);
        return false;
    }

    bool evaluateCondition(const QuestConditionDef& cond, int32_t currentMapId, const WorldProgress& wp,
                           const std::string& liveEvent = "") const {
        if (cond.all.empty() && cond.any.empty()) return false;
        for (const auto& e : cond.all) {
            if (!evaluateExpr(e, currentMapId, wp, liveEvent)) return false;
        }
        if (!cond.any.empty()) {
            bool anyOk = false;
            for (const auto& e : cond.any) {
                if (evaluateExpr(e, currentMapId, wp, liveEvent)) { anyOk = true; break; }
            }
            if (!anyOk) return false;
        }
        return true;
    }

    void refreshAvailability(int32_t currentMapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        for (const auto& q : defs_) {
            auto& rt = runtime_[q.id];
            if (rt.state == QSTATE_LOCKED) {
                // HIDDEN quests NEVER unlock into AVAILABLE merely by entering a map (anti-spoiler rule)
                if (q.type != "HIDDEN" && evaluateCondition(q.openCondition, currentMapId, wp)) {
                    rt.state = QSTATE_AVAILABLE;
                }
            }
            // Auto-activate AUTO_EVENT quests when on their map (or MQ_001 on Map 101)
            if (rt.state == QSTATE_AVAILABLE && q.giver.rfind("AUTO_EVENT:", 0) == 0) {
                if (q.mapId == currentMapId || (q.id == "MQ_004" && (currentMapId == 101 || currentMapId == 102))) {
                    activateQuestInternal(q, currentMapId, wp);
                }
            }
        }
        syncThreeSealsProgress(currentMapId, wp);
        ensureValidTrackedQuest();
    }

    QuestActionResult acceptQuest(const std::string& qid, int32_t currentMapId, const WorldProgress& wp) {
        QuestActionResult res;
        res.questId = qid;
        const QuestDef* q = findDef(qid);
        if (!q) { res.code = "NOT_FOUND"; res.message = "Không tìm thấy nhiệm vụ."; return res; }
        refreshAvailability(currentMapId, wp);
        auto& rt = runtime_[qid];
        if (rt.state != QSTATE_AVAILABLE) {
            res.code = "NOT_AVAILABLE";
            res.message = "Nhiệm vụ chưa sẵn sàng để nhận.";
            return res;
        }
        activateQuestInternal(*q, currentMapId, wp);
        if (trackedQuestId_.empty() || q->type == "MAIN") {
            trackedQuestId_ = qid;
        }
        res.ok = true;
        res.code = "ACCEPTED";
        res.message = "Đã nhận nhiệm vụ: " + q->name;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_reward_c(("qacc_" + qid).c_str(), ns3::audio40k2::EVT_QUEST_ACCEPT, currentMapId, 0);
#endif
        return res;
    }

    // Triggered when player enters a map
    void onEnterMap(int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);

        // If entering 104 or 106 while MQ_010 is AVAILABLE (skipping Genzo), auto-activate MQ_010 so step S2 can complete without forcing Genzo!
        if (mapId == 104 || mapId == 106) {
            auto it10 = runtime_.find("MQ_010");
            if (it10 != runtime_.end() && it10->second.state == QSTATE_AVAILABLE) {
                if (const QuestDef* q10 = findDef("MQ_010")) {
                    activateQuestInternal(*q10, mapId, wp);
                }
            }
        }

        dispatchEvent("enter_map:" + std::to_string(mapId), mapId, wp);
        if (mapId == 104 || mapId == 106) {
            dispatchEvent("enter_any_map:104|106", mapId, wp);
        }
        // 3.6E: Entering Map 111 directly without attending Village Meeting marks MQ_034 & MQ_035 as SKIPPED_BYPASS!
        // NEVER sets story_genzo_confessed, NEVER grants rewards, NEVER replays CS_10B on return to Map 102!
        if (mapId == 111 && !getFlag("story_genzo_confessed")) {
            setFlag("story_village_meeting_bypassed", true);
            for (const char* bqid : {"MQ_034", "MQ_035"}) {
                auto it = runtime_.find(bqid);
                if (it != runtime_.end() && it->second.state != QSTATE_COMPLETED) {
                    it->second.state = QSTATE_SKIPPED_BYPASS;
                    it->second.rewardClaimed = false;
                }
            }
        }

        // Queue map-entry cutscenes (CS_00 on 101; CS_01 on 101 if CS_00 already seen)
        if (mapId == 101) {
            tryQueueCutscene("CS_00", mapId, wp);
            if (pendingCutsceneId_.empty()) {
                tryQueueCutscene("CS_01", mapId, wp);
            }
        }
    }

    // Triggered during gameplay movement (e.g. approaching east gate 102 for CS_04 or Genzo 102 for CS_03)
    void onPlayerPosition(int32_t mapId, float px, float /*py*/, const WorldProgress& wp) {
        if (defs_.empty() || !pendingCutsceneId_.empty()) return;
        if (mapId == 101 && px >= 165.0f && getFlag("story_prologue_flashback_seen") && !getFlag("story_intro_seen")) {
            tryQueueCutscene("CS_01", mapId, wp);
        } else if (mapId == 102) {
            // 3.6F: CS_14 Epilogue triggers upon returning to Village Monument after Wolf God defeated (even if bag was full!)
            if (wp.isWolfGodDefeated() && !getFlag("story_epilogue_seen") && px >= 420.0f && px <= 740.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_043", mapId, wp);
                tryQueueCutscene("CS_14", mapId, wp);
            }
            // CS_03 triggers near Genzo plaza (x in 410..530) — player can still run past or interact with shrine_102_village first!
            if (!getFlag("story_met_village") && px >= 410.0f && px <= 530.0f) {
                tryQueueCutscene("CS_03", mapId, wp);
            }
            // CS_04 triggers near east gate (x >= 1800) after CS_03
            if (getFlag("story_met_village") && !getFlag("story_forest_incident") && px >= 1800.0f) {
                tryQueueCutscene("CS_04", mapId, wp);
            }
        } else if (mapId == 105) {
            // CS_05 triggers upon approaching Jorogumo arena (x >= 900) if Spider Queen still alive
            if (!wp.isSpiderQueenDefeated() && !getFlag("story_jorogumo_intro_seen") && px >= 900.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_014", mapId, wp);
                tryQueueCutscene("CS_05", mapId, wp);
            }
            // CS_06 triggers near Poison Seal Altar (x >= 1620) after Spider Queen is defeated
            if (wp.isSpiderQueenDefeated() && !getFlag("story_poison_truth_seen") && px >= 1620.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_015", mapId, wp);
                tryQueueCutscene("CS_06", mapId, wp);
            }
        } else if (mapId == 108) {
            // CS_08 triggers at Grand Hall Kurokage confrontation (x >= 5550)
            if (!getFlag("story_traitor_duel_seen") && px >= 5550.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_027", mapId, wp);
                tryQueueCutscene("CS_08", mapId, wp, "reach:anchor_108_traitor_duel");
            }
        } else if (mapId == 109) {
            // CS_09 triggers entering Ancient Guardian arena (x >= 6250) when templeGateOpen && !ancientGuardianDefeated
            if (!wp.isAncientGuardianDefeated() && !getFlag("story_guardian_acknowledged") && px >= 6250.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_031", mapId, wp);
                tryQueueCutscene("CS_09", mapId, wp);
            }
            // CS_10A triggers at Tam An Ritual anchor (x=5140..5360) when hasAllThreeSeals == true
            if (wp.hasAllThreeSeals() && !getFlag("story_tam_an_united") && px >= 5140.0f && px <= 5360.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_033", mapId, wp);
                tryQueueCutscene("CS_10A", mapId, wp, "reach:anchor_109_tam_an_ritual");
            }
        } else if (mapId == 111) {
            // 3.6F: CS_11 triggers at Am Da Tuyet Phong (x >= 4500) before Blizzard Swordsman defeat
            if (!wp.isBlizzardSwordsmanDefeated() && !getFlag("story_met_blizzard") && px >= 4500.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_037", mapId, wp);
                tryQueueCutscene("CS_11", mapId, wp);
            }
        } else if (mapId == 112) {
            // 3.6F: CS_12 triggers at Blood Altar (x >= 2240) before Wolf God defeat
            if (!wp.isWolfGodDefeated() && !getFlag("story_wolf_god_intro_seen") && px >= 2240.0f) {
                refreshAvailability(mapId, wp);
                autoActivateIfAvailable("MQ_040", mapId, wp);
                tryQueueCutscene("CS_12", mapId, wp);
            }
            // 3.6F: HQ_011 Kazuma bonus line when entering Blood Altar holding Kazuma relic
            if (px >= 2240.0f && (getFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi") || getFlag("has_item_eq_wpn_blood_moon_blade") || wp.isChestOpened(8401))) {
                setFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi", getFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi") || wp.isChestOpened(8401));
                refreshAvailability(mapId, wp);
                activateHiddenQuest("HQ_011", mapId, wp);
                dispatchEvent("trigger_hakuro_kazuma_line", mapId, wp);
            }
        }
    }

    // Triggered on NPC interaction (returns true if a cutscene was queued)
    bool onNpcInteract(const std::string& npcId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return false;
        refreshAvailability(mapId, wp);

        // CS_02 on first talk with lao_moc_su
        if (npcId == "lao_moc_su" && !getFlag("story_met_moc_su")) {
            if (const QuestDef* q2 = findDef("MQ_002")) {
                if (runtime_["MQ_002"].state == QSTATE_AVAILABLE) {
                    activateQuestInternal(*q2, mapId, wp);
                }
            }
            tryQueueCutscene("CS_02", mapId, wp, "interact:lao_moc_su");
        }

        // CS_03 on first talk with npc_genzo on Map 102
        if (npcId == "npc_genzo" && mapId == 102 && !getFlag("story_met_village") && !wp.isWolfGodDefeated()) {
            if (const QuestDef* q5 = findDef("MQ_005")) {
                if (runtime_["MQ_005"].state == QSTATE_AVAILABLE) {
                    activateQuestInternal(*q5, mapId, wp);
                }
            }
            tryQueueCutscene("CS_03", mapId, wp);
        }

        // Genuine Genzo confrontation for MQ_010 (ONLY when actually talking to npc_genzo at Map 102 after MQ_009!)
        if (npcId == "npc_genzo" && mapId == 102) {
            auto it10 = runtime_.find("MQ_010");
            if (it10 != runtime_.end()) {
                if (it10->second.state == QSTATE_AVAILABLE) {
                    if (const QuestDef* q10 = findDef("MQ_010")) {
                        activateQuestInternal(*q10, mapId, wp);
                    }
                }
                if (it10->second.state == QSTATE_ACTIVE || it10->second.state == QSTATE_READY_TO_TURN_IN) {
                    dispatchEvent("interact:npc_genzo_question_103", mapId, wp);
                }
            }
        }

        // 3.6D: Linh Nu Mizuki on Map 107 (sets story_met_mizuki, advances MQ_020 and SQ_011 step 1)
        if (npcId == "npc_mizuki" && mapId == 107) {
            setFlag("story_met_mizuki", true);
            autoActivateIfAvailable("MQ_020", mapId, wp);
            auto it11 = runtime_.find("SQ_011");
            if (it11 != runtime_.end() && it11->second.state == QSTATE_ACTIVE && !it11->second.stepProgress.empty() && it11->second.stepProgress[0] < 1) {
                dispatchEvent("interact:npc_mizuki_trade_charm", mapId, wp);
            }
        }
        // 3.6D: Akane on Map 102 finishes SQ_011 step 2 ONLY after Mizuki received the charm (step 0 done)
        if (npcId == "npc_akane" && mapId == 102) {
            auto it11 = runtime_.find("SQ_011");
            if (it11 != runtime_.end() && it11->second.state == QSTATE_ACTIVE && it11->second.stepProgress.size() >= 2 && it11->second.stepProgress[0] >= 1) {
                dispatchEvent("interact:npc_akane_trade_reply", mapId, wp);
            }
        }

        // 3.6E: Trinh Sat Kaito on Map 108
        if (npcId == "npc_kaito" && mapId == 108) {
            setFlag("story_met_kaito", true);
            autoActivateIfAvailable("MQ_023", mapId, wp);
        }
        // 3.6E: Genzo on Map 102 (CS_10B if all 3 seals & CS_10A done & NOT bypassed; SQ_017 history)
        if (npcId == "npc_genzo" && mapId == 102) {
            if (wp.hasAllThreeSeals() && getFlag("story_tam_an_united") &&
                !getFlag("story_genzo_confessed") && !getFlag("story_village_meeting_bypassed") &&
                !wp.isWolfGodDefeated()) {
                autoActivateIfAvailable("MQ_034", mapId, wp);
                tryQueueCutscene("CS_10B", mapId, wp, "interact:npc_genzo");
            }
            dispatchEvent("interact:npc_genzo_history", mapId, wp);
        }
        // 3.6E: Hayate on Map 102 (MQ_035 confirm_village_plan & SQ_015 Kurokage scarf)
        if (npcId == "npc_hayate" && mapId == 102) {
            auto it35 = runtime_.find("MQ_035");
            if (it35 != runtime_.end() && (it35->second.state == QSTATE_ACTIVE || it35->second.state == QSTATE_AVAILABLE)) {
                autoActivateIfAvailable("MQ_035", mapId, wp);
                setFlag("story_village_plan_ready", true);
                dispatchEvent("confirm_village_plan", mapId, wp);
            }
            if (getFlag("story_kurokage_scarf")) {
                dispatchEvent("interact:npc_hayate_scarf", mapId, wp);
            }
        }
        // 3.6E: Tetsuya on Map 102 (SQ_007 Kazuma hammer mark) & 3.6F Post-Game (SQ_008)
        if (npcId == "npc_tetsuya" && mapId == 102) {
            dispatchEvent("interact:npc_tetsuya_kazuma", mapId, wp);
            if (wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
                dispatchEvent("interact:npc_tetsuya_epilogue", mapId, wp);
            }
        }
        // 3.6F: Genzo Epilogue (CS_14 if not yet seen; SQ_019 chronicle in post-game)
        if (npcId == "npc_genzo" && mapId == 102 && wp.isWolfGodDefeated()) {
            if (!getFlag("story_epilogue_seen")) {
                autoActivateIfAvailable("MQ_043", mapId, wp);
                tryQueueCutscene("CS_14", mapId, wp);
            } else {
                dispatchEvent("interact:npc_genzo_chronicle", mapId, wp);
            }
        }
        // 3.6F: Lao Moc Su on Map 101 (SQ_020, SQ_021, MQ_044 after-credit bell, SQ_022 post-game)
        if (npcId == "lao_moc_su" && mapId == 101) {
            dispatchEvent("interact:lao_moc_su_water", mapId, wp);
            dispatchEvent("interact:lao_moc_su_bell", mapId, wp);
            if (wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
                if (!getFlag("story_aftercredit_bell_seen")) {
                    autoActivateIfAvailable("MQ_044", mapId, wp);
                    setFlag("story_aftercredit_bell_seen", true);
                    dispatchEvent("interact:lao_moc_su_epilogue", mapId, wp);
                } else {
                    dispatchEvent("interact:lao_moc_su_postgame", mapId, wp);
                }
            }
        }
        // 3.6F: Akane Post-Game (SQ_012)
        if (npcId == "npc_akane" && mapId == 102 && wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
            dispatchEvent("interact:npc_akane_epilogue", mapId, wp);
        }
        // 3.6F: Hayate (SQ_014 armband & SQ_028 Kaito post-game memorial)
        if (npcId == "npc_hayate" && mapId == 102) {
            dispatchEvent("interact:npc_hayate_armband", mapId, wp);
            if (wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
                dispatchEvent("interact:npc_kaito_epilogue", mapId, wp);
            }
        }
        // 3.6F: Mizuki Post-Game (SQ_025)
        if (npcId == "npc_mizuki" && mapId == 107 && wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
            dispatchEvent("interact:npc_mizuki_epilogue", mapId, wp);
        }
        // 3.6F: Kurokage Post-Game Patrol on Map 108 (SQ_016)
        if ((npcId == "npc_kurokage_postgame" || npcId == "npc_kaito") && mapId == 108 && wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
            dispatchEvent("interact:npc_kurokage_postgame", mapId, wp);
        }

        // Regular NPC interact step (e.g. SQ_001_S1 interact:npc_haru, MQ_002_S1 interact:lao_moc_su, MQ_020_S1 interact:npc_mizuki, MQ_023_S1 interact:npc_kaito)
        dispatchEvent("interact:" + npcId, mapId, wp);
        refreshAvailability(mapId, wp);
        return !pendingCutsceneId_.empty();
    }

    // Triggered on shrine / discovery / chest interaction
    void onInteract(const std::string& targetId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);

        // Auto-activate discovery-driven main quests on their map if player walks straight to the discovery
        if (targetId == "disc_101_rift_stone") autoActivateIfAvailable("MQ_004", mapId, wp);
        else if (targetId == "shrine_102_village") autoActivateIfAvailable("MQ_005", mapId, wp);
        else if (targetId == "disc_102_dojo_crest") autoActivateIfAvailable("MQ_006", mapId, wp);
        else if (targetId == "disc_103_tree_hollow") autoActivateIfAvailable("MQ_008", mapId, wp);
        else if (targetId == "disc_103_seal_shrine") {
            setFlag("story_found_cut_talisman", true);
            autoActivateIfAvailable("MQ_009", mapId, wp);
        }
        // 3.6D Branch A & B discoveries / shrines
        else if (targetId == "shrine_104_mid") autoActivateIfAvailable("MQ_011", mapId, wp);
        else if (targetId == "disc_104_lore_stele") autoActivateIfAvailable("MQ_012", mapId, wp);
        else if (targetId == "disc_106_torii") autoActivateIfAvailable("MQ_017", mapId, wp);
        else if (targetId == "disc_106_overlook" || targetId == "mist_bamboo_shrine") {
            setFlag("story_seigen_hint_106", true);
            autoActivateIfAvailable("MQ_019", mapId, wp);
            if (targetId == "disc_106_overlook") {
                dispatchEvent("interact:mist_bamboo_shrine", mapId, wp);
            }
        }
        // 3.6D Hidden quests: reveal ONLY upon real environmental discovery!
        else if (targetId == "disc_104_secret_west") activateHiddenQuest("HQ_001", mapId, wp);
        else if (targetId == "disc_104_waterfall") activateHiddenQuest("HQ_002", mapId, wp);
        else if (targetId == "disc_107_upper_shrine") activateHiddenQuest("HQ_005", mapId, wp);
        // 3.6E Map 108/109 discoveries & hidden quests
        else if (targetId == "disc_108_gate_inscription") autoActivateIfAvailable("MQ_024", mapId, wp);
        else if (targetId == "disc_108_clockwork_bell") autoActivateIfAvailable("MQ_026", mapId, wp);
        else if (targetId == "disc_108_crypt_shrine") {
            setFlag("story_found_mizunoe_scroll", true);
            activateHiddenQuest("HQ_006", mapId, wp);
        }
        else if (targetId == "disc_109_talisman_wall") {
            autoActivateIfAvailable("MQ_029", mapId, wp);
            auto it29 = runtime_.find("MQ_029");
            if (it29 != runtime_.end() && it29->second.state == QSTATE_COMPLETED) {
                activateHiddenQuest("HQ_010", mapId, wp);
                dispatchEvent("interact:disc_109_talisman_wall_2", mapId, wp);
            }
        }
        else if (targetId == "disc_109_talisman_wall_2") {
            activateHiddenQuest("HQ_010", mapId, wp);
        }
        else if (targetId == "disc_109_tam_an" && wp.hasAllThreeSeals() && !getFlag("story_tam_an_united")) {
            autoActivateIfAvailable("MQ_033", mapId, wp);
            tryQueueCutscene("CS_10A", mapId, wp, "reach:anchor_109_tam_an_ritual");
        }
        else if (targetId == "am_da_sword_mark" && mapId == 111 && wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
            activateHiddenQuest("HQ_013", mapId, wp);
        }
        else if (targetId == "altar_105_mizunoe" && mapId == 105 && getFlag("story_found_mizunoe_scroll") && wp.isSpiderQueenDefeated()) {
            activateHiddenQuest("HQ_015", mapId, wp);
        }
        else if (targetId == "lao_moc_su_epilogue" && mapId == 101 && wp.isWolfGodDefeated() && getFlag("story_epilogue_seen")) {
            autoActivateIfAvailable("MQ_044", mapId, wp);
            setFlag("story_aftercredit_bell_seen", true);
        }
        else if (targetId == "confirm_postgame_free_roam") {
            autoActivateIfAvailable("MQ_045", mapId, wp);
            setFlag("postgame_unlock", true);
            dispatchEvent("confirm_postgame_free_roam", mapId, wp);
            refreshAvailability(mapId, wp);
            return;
        }

        dispatchEvent("interact:" + targetId, mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6D: Mechanism event (cocoons, mist bells, crystal prism, fake walls, shortcuts, spirit pillars)
    void onMechanism(const std::string& mechId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty() || mechId.empty()) return;
        refreshAvailability(mapId, wp);

        // Reveal hidden quests ONLY when their real environmental trigger fires
        if (mechId == "fw_secret_west") activateHiddenQuest("HQ_001", mapId, wp);
        else if (mechId == "fw_106_tree_hollow" || mechId == "fw_106_cliff_cave") activateHiddenQuest("HQ_003", mapId, wp);
        else if (mechId == "fw_107_crystal_wall") activateHiddenQuest("HQ_004", mapId, wp);
        else if (mechId == "sc_107_upper_drop") activateHiddenQuest("HQ_005", mapId, wp);
        else if (mechId == "mech_ruins_wall_crypt") activateHiddenQuest("HQ_006", mapId, wp);
        else if (mechId == "mech_ruins_wall_street") activateHiddenQuest("HQ_007", mapId, wp);
        else if (mechId == "mech_109_secret_wall_c") activateHiddenQuest("HQ_008", mapId, wp);
        else if (mechId == "mech_109_secret_wall_e") activateHiddenQuest("HQ_009", mapId, wp);
        else if (mechId == "mech_109_cave_lantern") autoActivateIfAvailable("SQ_029", mapId, wp);

        // Auto-activate MQ_022 if player lights a Spirit Pillar directly
        if (mechId == "spirit_pillar_west" || mechId == "spirit_pillar_east") {
            autoActivateIfAvailable("MQ_022", mapId, wp);
        }

        // Match single or multi-target mechanism steps across active quests
        for (const auto& q : defs_) {
            auto& rt = runtime_[q.id];
            if (rt.state != QSTATE_ACTIVE && rt.state != QSTATE_READY_TO_TURN_IN) continue;
            if (rt.stepSubIds.size() != q.steps.size()) rt.stepSubIds.assign(q.steps.size(), {});
            bool changed = false;
            for (size_t i = 0; i < q.steps.size(); ++i) {
                const auto& st = q.steps[i];
                if (st.deliveryMode == "CONSUME") continue;
                if (st.mapId > 0 && st.mapId != mapId) continue;
                if (rt.stepProgress[i] >= st.progressTarget) continue;

                const std::string& ce = st.confirmEvent;
                bool matched = false;
                if (ce == "break_cocoon:" + mechId || ce == "solve_mechanism:" + mechId) {
                    matched = true;
                } else if (ce.rfind("break_cocoons:", 0) == 0 ||
                           ce.rfind("solve_mechanisms:", 0) == 0 ||
                           ce.rfind("solve_mechanisms_any_order:", 0) == 0) {
                    size_t colon = ce.find(':');
                    if (colon != std::string::npos && csvContains(ce.substr(colon + 1), mechId)) {
                        matched = true;
                    }
                }
                if (matched) {
                    if (rt.stepSubIds[i].insert(mechId).second) {
                        rt.stepProgress[i] = std::min(st.progressTarget, static_cast<int32_t>(rt.stepSubIds[i].size()));
                        if (!st.setsFlagOnTrigger.empty()) setFlag(st.setsFlagOnTrigger, true);
                        changed = true;
                    }
                }
            }
            if (changed) checkQuestReady(q, rt, mapId, wp);
        }
        refreshAvailability(mapId, wp);
    }

    // 3.6D/3.6E: Elite/Guardian defeat event (spider_guardian_cocoon3, water_guardian_107, kurokage_108)
    void onDefeat(const std::string& targetId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty() || targetId.empty()) return;
        refreshAvailability(mapId, wp);
        if (targetId == "kurokage_108") {
            setFlag("story_kurokage_scarf", true); // ONLY on real combat victory, NEVER on CS_08 play/skip!
            autoActivateIfAvailable("MQ_027", mapId, wp);
        }
        dispatchEvent("defeat:" + targetId, mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6D/3.6E: Boss defeat event (spiderQueenDefeated, ancientGuardianDefeated, vaultWardenDefeated)
    void onBossDefeat(const std::string& bossFlag, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty() || bossFlag.empty()) return;
        refreshAvailability(mapId, wp);
        if (bossFlag == "spiderQueenDefeated") autoActivateIfAvailable("MQ_014", mapId, wp);
        else if (bossFlag == "ancientGuardianDefeated") autoActivateIfAvailable("MQ_031", mapId, wp);
        else if (bossFlag == "vaultWardenDefeated") autoActivateIfAvailable("SQ_032", mapId, wp);
        else if (bossFlag == "blizzardSwordsmanDefeated") autoActivateIfAvailable("MQ_037", mapId, wp);
        else if (bossFlag == "wolfGodDefeated") {
            autoActivateIfAvailable("MQ_041", mapId, wp);
            tryQueueCutscene("CS_13", mapId, wp);
        }
        dispatchEvent("boss_defeat:" + bossFlag, mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6E: Map 110 3-mirror puzzle solved (SQ_031)
    void onMirrorsSolved(int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);
        autoActivateIfAvailable("SQ_031", mapId, wp);
        auto it = runtime_.find("SQ_031");
        if (it != runtime_.end() && it->second.state == QSTATE_ACTIVE && !it->second.stepProgress.empty()) {
            it->second.stepProgress[0] = 3;
            if (const QuestDef* q = findDef("SQ_031")) checkQuestReady(*q, it->second, mapId, wp);
        }
        refreshAvailability(mapId, wp);
    }

    // 3.6E: Chest opened (e.g. chest 8401 for SQ_033 + SQ_007)
    void onOpenChest(int32_t chestId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        if (chestId == 8401) {
            setFlag("story_kazuma_truth_seen", true);
            setFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi", true);
            autoActivateIfAvailable("SQ_033", mapId, wp);
        } else if (chestId == 8503) {
            activateHiddenQuest("HQ_012", mapId, wp);
        } else if (chestId == 8601 && wp.isWolfGodDefeated()) {
            activateHiddenQuest("HQ_014", mapId, wp);
        }
        dispatchEvent("open_chest:" + std::to_string(chestId), mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6F: Wolf God Fang claim (strictly 1x via engine tryGrantWolfGodReward; never blocks MQ_043)
    void onClaimWolfGodFang(int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty() || !wp.isWolfGodRewardGranted()) return;
        refreshAvailability(mapId, wp);
        autoActivateIfAvailable("MQ_042", mapId, wp);
        dispatchEvent("claim_wolf_god_fang", mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6F: Post-game free roam confirmation (MQ_045)
    void confirmPostgameFreeRoam(int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);
        autoActivateIfAvailable("MQ_045", mapId, wp);
        setFlag("postgame_unlock", true);
        dispatchEvent("confirm_postgame_free_roam", mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6D: Spirit Seal altar claim on Map 107 (triggers CS_07 & completes MQ_022_S2)
    void onClaimSpiritSeal(const std::string& altarId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);
        autoActivateIfAvailable("MQ_022", mapId, wp);
        tryQueueCutscene("CS_07", mapId, wp, "interact:" + altarId);
        dispatchEvent("claim_spirit_seal:" + altarId, mapId, wp);
        refreshAvailability(mapId, wp);
    }

    // 3.6D: Portal use event (e.g. MQ_016 use_portal:p105_to_108|p105_shortcut_104)
    void onUsePortal(const std::string& portalId, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty() || portalId.empty()) return;
        refreshAvailability(mapId, wp);
        for (const auto& q : defs_) {
            auto& rt = runtime_[q.id];
            if (rt.state != QSTATE_ACTIVE && rt.state != QSTATE_READY_TO_TURN_IN) continue;
            bool changed = false;
            for (size_t i = 0; i < q.steps.size(); ++i) {
                const auto& st = q.steps[i];
                if (rt.stepProgress[i] >= st.progressTarget) continue;
                if (st.confirmEvent.rfind("use_portal:", 0) == 0) {
                    if (pipeContains(st.confirmEvent.substr(11), portalId)) {
                        rt.stepProgress[i] = st.progressTarget;
                        changed = true;
                    }
                }
            }
            if (changed) checkQuestReady(q, rt, mapId, wp);
        }
        refreshAvailability(mapId, wp);
    }

    // Triggered on real monster kill
    void onKill(const std::string& enemyKey, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);
        dispatchEvent("kill:" + enemyKey, mapId, wp);
    }

    // Triggered on real engine action (e.g. double_jump_dojo_102)
    void onAction(const std::string& actionKey, int32_t mapId, const WorldProgress& wp) {
        if (defs_.empty()) return;
        refreshAvailability(mapId, wp);
        dispatchEvent("action:" + actionKey, mapId, wp);
    }

    // Complete or Skip currently active cutscene
    QuestActionResult completeCutscene(const std::string& csId, bool skipped, int32_t currentMapId, const WorldProgress& wp) {
        QuestActionResult res;
        res.questId = csId;
        const CutsceneDef* cs = findCutscene(csId);
        if (!cs) { res.code = "NOT_FOUND"; res.message = "Không tìm thấy phân cảnh."; return res; }

        if (!cs->playOnceFlag.empty() && getFlag(cs->playOnceFlag)) {
            if (pendingCutsceneId_ == csId) pendingCutsceneId_.clear();
            res.code = "ALREADY_SEEN";
            res.message = "Phân cảnh đã được xem trước đó.";
            return res;
        }

        for (const auto& kv : cs->onSkipFlags) {
            setFlag(kv.first, kv.second);
        }
        if (!cs->playOnceFlag.empty()) {
            setFlag(cs->playOnceFlag, true);
        }
        seenCutscenes_.insert(csId);
        if (pendingCutsceneId_ == csId) pendingCutsceneId_.clear();

        // Auto-activate linked main quest if AVAILABLE (e.g., CS_03 -> MQ_005, CS_04 -> MQ_007)
        if (!cs->linkedQuestId.empty()) {
            autoActivateIfAvailable(cs->linkedQuestId, currentMapId, wp);
        }

        dispatchEvent("cutscene:" + csId, currentMapId, wp);
        refreshAvailability(currentMapId, wp);

        // 3.6E -> 4.0 milestone preparation: Tam An united unlocks future Huyet Nguyet Tram cross-world skill milestone
        if (csId == "CS_10A") {
            setFlag("story_three_seals_united", true);
        }
        // Chain CS_00 -> CS_01 smoothly on Map 101
        if (csId == "CS_00" && currentMapId == 101 && !getFlag("story_intro_seen")) {
            tryQueueCutscene("CS_01", currentMapId, wp);
        }

        res.ok = true;
        res.code = skipped ? "SKIPPED" : "COMPLETED";
        res.message = skipped ? ("Đã bỏ qua phân cảnh: " + cs->name) : ("Hoàn thành phân cảnh: " + cs->name);
        return res;
    }

    // Scoped delivery transaction (bound strictly to qid + stepId + npcId)
    QuestActionResult requestDeliverItem(const std::string& qid, const std::string& stepId,
                                         const std::string& npcId, int32_t currentMapId,
                                         InventorySystem& inv, const ItemDatabase& /*db*/,
                                         const WorldProgress& wp) {
        QuestActionResult res;
        res.questId = qid;
        const QuestDef* q = findDef(qid);
        if (!q) { res.code = "NOT_FOUND"; res.message = "Không tìm thấy nhiệm vụ."; return res; }
        auto& rt = runtime_[qid];
        if (rt.state != QSTATE_ACTIVE) {
            res.code = "NOT_ACTIVE";
            res.message = "Nhiệm vụ không ở trạng thái đang làm.";
            return res;
        }
        size_t idx = q->steps.size();
        for (size_t i = 0; i < q->steps.size(); ++i) {
            if (q->steps[i].stepId == stepId) { idx = i; break; }
        }
        if (idx >= q->steps.size()) {
            res.code = "STEP_NOT_FOUND";
            res.message = "Không tìm thấy bước giao vật phẩm.";
            return res;
        }
        const auto& st = q->steps[idx];
        if (st.deliveryMode != "CONSUME" || st.deliveryItemId.empty() || st.deliveryQty <= 0) {
            res.code = "NOT_DELIVERY_STEP";
            res.message = "Bước này không phải giao vật phẩm.";
            return res;
        }
        if (rt.stepProgress[idx] >= st.progressTarget) {
            res.code = "ALREADY_DELIVERED";
            res.message = "Vật phẩm đã được giao trước đó.";
            return res;
        }
        if (!st.deliveryNpcId.empty() && st.deliveryNpcId != npcId) {
            res.code = "WRONG_NPC";
            res.message = "Sai NPC nhận vật phẩm.";
            return res;
        }
        if (st.mapId > 0 && st.mapId != currentMapId) {
            res.code = "WRONG_MAP";
            res.message = "Cần giao vật phẩm tại đúng bản đồ.";
            return res;
        }
        int32_t have = inv.countById(st.deliveryItemId);
        if (have < st.deliveryQty) {
            res.code = "INSUFFICIENT_ITEMS";
            res.message = "Chưa đủ vật phẩm (" + std::to_string(have) + "/" + std::to_string(st.deliveryQty) + ").";
            return res;
        }
        if (!inv.consumeById(st.deliveryItemId, st.deliveryQty)) {
            res.code = "CONSUME_FAILED";
            res.message = "Không thể trừ vật phẩm trong túi.";
            return res;
        }
        rt.stepProgress[idx] = st.progressTarget;
        checkQuestReady(*q, rt, currentMapId, wp);
        res.ok = true;
        res.code = "DELIVERED_CONFIRMED";
        res.message = "Đã giao vật phẩm cho nhiệm vụ: " + q->name;
        return res;
    }

    // Atomic, full-bag safe, anti-duplicate reward claim
    QuestActionResult claimQuestReward(const std::string& qid, int32_t currentMapId,
                                       InventorySystem& inv, const ItemDatabase& db,
                                       int32_t& moneyRef, const WorldProgress& wp,
                                       std::vector<DroppedItem>& recentRewardsOut,
                                       std::string& recentSourceOut) {
        QuestActionResult res;
        res.questId = qid;
        const QuestDef* q = findDef(qid);
        if (!q) { res.code = "NOT_FOUND"; res.message = "Không tìm thấy nhiệm vụ."; return res; }
        auto& rt = runtime_[qid];
        if (rt.rewardClaimed || rt.state == QSTATE_COMPLETED) {
            res.code = "ALREADY_CLAIMED";
            res.message = "Phần thưởng nhiệm vụ này đã được nhận.";
            return res;
        }
        if (rt.state != QSTATE_READY_TO_TURN_IN) {
            res.code = "NOT_READY";
            res.message = "Nhiệm vụ chưa đủ điều kiện hoàn thành.";
            return res;
        }

        // Verify bag capacity for all non-CAT_QUEST reward items before mutating anything
        int32_t neededSlots = countNeededSlotsForRewards(q->rewardItems, inv, db);
        if (inv.freeSlots() < neededSlots) {
            res.code = "BAG_FULL";
            res.message = "Túi đồ đầy (cần " + std::to_string(neededSlots) + " ô trống) — hãy dọn túi rồi nhận thưởng!";
            return res;
        }

        // Atomic grant: Xu + items (NEVER add expProposed in 3.6C!)
        rt.state = QSTATE_COMPLETED;
        rt.rewardClaimed = true;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_reward_c(("qcmp_" + q->id).c_str(), ns3::audio40k2::EVT_QUEST_COMPLETE, currentMapId, 0);
#endif
        moneyRef += q->rewardXu;
        res.grantedXu = q->rewardXu;
        recentRewardsOut.clear();
        recentSourceOut = "quest_" + q->id;

        for (const auto& ri : q->rewardItems) {
            const ItemDef* def = db.find(ri.itemId);
            bool isQuestCat = (def && def->category == CAT_QUEST);
            int32_t added = inv.addItem(db, ri.itemId, ri.qty, 0, isQuestCat, false);
            if (added > 0) {
                DroppedItem di;
                di.itemId = ri.itemId;
                di.qty = added;
                recentRewardsOut.push_back(di);
                res.grantedItems.push_back({ri.itemId, added});
            }
        }

        refreshAvailability(currentMapId, wp);
        ensureValidTrackedQuest();

        res.ok = true;
        res.code = "COMPLETED";
        res.message = "Hoàn thành: " + q->name + " (+" + std::to_string(q->rewardXu) + " Xu)";
        return res;
    }

    bool setTrackedQuest(const std::string& qid) {
        auto it = runtime_.find(qid);
        if (it == runtime_.end()) return false;
        if (it->second.state == QSTATE_ACTIVE || it->second.state == QSTATE_READY_TO_TURN_IN || it->second.state == QSTATE_AVAILABLE) {
            trackedQuestId_ = qid;
            return true;
        }
        return false;
    }

    // Returns true if an NPC has an available/active/turn-in quest interaction in 3.6C
    bool npcHasQuestAction(const std::string& npcId, int32_t mapId) const {
        for (const auto& q : defs_) {
            auto it = runtime_.find(q.id);
            if (it == runtime_.end()) continue;
            const auto& rt = it->second;
            if (rt.state == QSTATE_AVAILABLE && q.giver == npcId) return true;
            if (rt.state == QSTATE_READY_TO_TURN_IN && (q.giver == npcId || (q.id == "MQ_001" && npcId == "lao_moc_su"))) return true;
            if (rt.state == QSTATE_ACTIVE) {
                if (q.giver == npcId) return true;
                for (size_t i = 0; i < q.steps.size(); ++i) {
                    if (rt.stepProgress[i] < q.steps[i].progressTarget) {
                        if (q.steps[i].deliveryNpcId == npcId) return true;
                        if (q.steps[i].confirmEvent == "interact:" + npcId) return true;
                        if (q.id == "MQ_010" && npcId == "npc_genzo" && mapId == 102) return true;
                        if (q.id == "SQ_011" && npcId == "npc_mizuki" && mapId == 107 && i == 0) return true;
                        if (q.id == "SQ_011" && npcId == "npc_akane" && mapId == 102 && i == 1 && !rt.stepProgress.empty() && rt.stepProgress[0] >= 1) return true;
                    }
                }
            }
        }
        return false;
    }

    // Legacy v1-v4 save reconciliation: ONLY from verified world evidence!
    void reconcileFromWorldEvidence(const WorldProgress& wp, int32_t currentMapId) {
        if (defs_.empty()) return;
        bool passed101 = wp.isMapExplored(102) || wp.isMapExplored(103) || wp.isMapExplored(104) || wp.isMapExplored(106);
        bool passed102 = wp.isMapExplored(103) || wp.isMapExplored(104) || wp.isMapExplored(106);
        bool enteredBranch = wp.isMapExplored(104) || wp.isMapExplored(106);

        if (passed101) {
            setFlag("story_prologue_flashback_seen", true);
            setFlag("story_intro_seen", true);
            setFlag("story_met_moc_su", true);
            seenCutscenes_.insert("CS_00");
            seenCutscenes_.insert("CS_01");
            seenCutscenes_.insert("CS_02");
            markRetroCompletedNoReward("MQ_001");
            markRetroCompletedNoReward("MQ_002");
            if (wp.isInteractableCompleted("disc_101_rift_stone") && wp.isMapExplored(102)) {
                markRetroCompletedNoReward("MQ_004");
            }
        }
        if (passed102) {
            setFlag("story_met_village", true);
            setFlag("story_kurokage_hint_102", true);
            setFlag("story_forest_incident", true);
            seenCutscenes_.insert("CS_03");
            seenCutscenes_.insert("CS_04");
            markRetroCompletedNoReward("MQ_004");
            markRetroCompletedNoReward("MQ_005");
            markRetroCompletedNoReward("MQ_007");
        }
        if (wp.isInteractableCompleted("disc_102_dojo_crest")) {
            markRetroCompletedNoReward("MQ_006");
        }
        if (wp.isInteractableCompleted("disc_103_tree_hollow")) {
            markRetroCompletedNoReward("MQ_008");
        }
        if (wp.isInteractableCompleted("disc_103_seal_shrine")) {
            setFlag("story_found_cut_talisman", true);
            markRetroCompletedNoReward("MQ_009");
        }
        // If legacy save already entered Map 104 or 106 AND examined Miếu Hoang, mark MQ_010 step 2 only — NEVER fabricate story_questioned_genzo_103!
        if (enteredBranch && wp.isInteractableCompleted("disc_103_seal_shrine")) {
            auto& rt10 = runtime_["MQ_010"];
            if (rt10.state != QSTATE_COMPLETED && rt10.stepProgress.size() >= 2) {
                rt10.state = QSTATE_READY_TO_TURN_IN;
                rt10.stepProgress[1] = 1;
            }
        }
        // 3.6D Legacy v1-v4 & 3.6C Save Reconciliation (never force re-killing dead Boss or duplicating Seals/Xu!)
        if (wp.isSpiderQueenDefeated() || wp.hasPoisonSeal()) {
            setFlag("story_jorogumo_intro_seen", true);
            seenCutscenes_.insert("CS_05");
            markRetroCompletedNoReward("MQ_011");
            markRetroCompletedNoReward("MQ_012");
            markRetroCompletedNoReward("MQ_013");
            markRetroCompletedNoReward("MQ_014");
            if (getFlag("story_poison_truth_seen")) {
                seenCutscenes_.insert("CS_06");
                markRetroCompletedNoReward("MQ_015");
                if (wp.isMapExplored(108)) {
                    markRetroCompletedNoReward("MQ_016");
                }
            }
        }
        if (wp.hasSpiritSeal()) {
            setFlag("story_met_mizuki", true);
            setFlag("story_seigen_hint_106", true);
            setFlag("story_spirit_ritual_done", true);
            seenCutscenes_.insert("CS_07");
            markRetroCompletedNoReward("MQ_017");
            markRetroCompletedNoReward("MQ_018");
            markRetroCompletedNoReward("MQ_019");
            markRetroCompletedNoReward("MQ_020");
            markRetroCompletedNoReward("MQ_021");
            markRetroCompletedNoReward("MQ_022");
        } else if (wp.isMapExplored(107)) {
            if (wp.isInteractableCompleted("disc_106_torii")) markRetroCompletedNoReward("MQ_017");
            if (wp.solvedMechanisms().count("bell_106_bamboo") > 0) markRetroCompletedNoReward("MQ_018");
            setFlag("story_seigen_hint_106", true);
            markRetroCompletedNoReward("MQ_019");
        }
        // 3.6E Legacy Save Reconciliation (Map 108-110 ahead-of-progress without duplicating Seals/Ngoc Boi/Xu)
        if (wp.isAncientGuardianDefeated() || wp.hasBloodSeal()) {
            setFlag("story_guardian_acknowledged", true);
            seenCutscenes_.insert("CS_09");
            markRetroCompletedNoReward("MQ_029");
            markRetroCompletedNoReward("MQ_030");
            markRetroCompletedNoReward("MQ_031");
        }
        if (wp.isVaultWardenDefeated()) {
            markRetroCompletedNoReward("SQ_029");
            markRetroCompletedNoReward("SQ_030");
            markRetroCompletedNoReward("SQ_031");
            markRetroCompletedNoReward("SQ_032");
        }
        if (wp.isChestOpened(8401)) {
            setFlag("story_kazuma_truth_seen", true);
            setFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi", true);
        }
        if (wp.isMapExplored(111) && !getFlag("story_genzo_confessed")) {
            setFlag("story_village_meeting_bypassed", true);
            for (const char* bqid : {"MQ_034", "MQ_035"}) {
                auto it = runtime_.find(bqid);
                if (it != runtime_.end() && it->second.state != QSTATE_COMPLETED) {
                    it->second.state = QSTATE_SKIPPED_BYPASS;
                    it->second.rewardClaimed = false;
                }
            }
        }
        // 3.6F Legacy Save Reconciliation (Map 111-112 ahead-of-progress without duplicating Fang/Rewards)
        if (wp.isBlizzardSwordsmanDefeated()) {
            setFlag("story_met_blizzard", true);
            seenCutscenes_.insert("CS_11");
            markRetroCompletedNoReward("MQ_036");
            markRetroCompletedNoReward("MQ_037");
        }
        if (wp.isMountainWinchUnlocked()) {
            markRetroCompletedNoReward("MQ_038");
        }
        if (wp.isMapExplored(112)) {
            markRetroCompletedNoReward("MQ_039");
        }
        if (wp.isWolfGodDefeated()) {
            setFlag("story_wolf_god_intro_seen", true);
            setFlag("story_wolf_god_freed", true);
            seenCutscenes_.insert("CS_12");
            seenCutscenes_.insert("CS_13");
            markRetroCompletedNoReward("MQ_040");
            markRetroCompletedNoReward("MQ_041");
        }
        if (wp.isWolfGodRewardGranted()) {
            markRetroCompletedNoReward("MQ_042");
        }
        if (getFlag("story_aftercredit_bell_seen")) {
            setFlag("postgame_unlock", true);
        }
        // Restore partial mechanism progress from WorldProgress (e.g. 1/2 Spirit Pillars or 2/3 Mist Bells)
        syncPartialMechanismsFromWorld(wp);
        syncThreeSealsProgress(currentMapId, wp);
        refreshAvailability(currentMapId, wp);
    }

    // Export persisted quest save state JSON
    std::string exportSaveJson() const {
        std::string out = "{\"schemaVersion\":1,\"activeScope\":\"" + qjson::escape(activeScope_) + "\"";
        out += ",\"trackedQuestId\":\"" + qjson::escape(trackedQuestId_) + "\"";
        out += ",\"flags\":{";
        bool first = true;
        for (const auto& kv : flags_) {
            if (!first) out += ",";
            out += "\"" + qjson::escape(kv.first) + "\":" + (kv.second ? "true" : "false");
            first = false;
        }
        out += "},\"seenCutscenes\":[";
        first = true;
        for (const auto& cs : seenCutscenes_) {
            if (!first) out += ",";
            out += "\"" + qjson::escape(cs) + "\"";
            first = false;
        }
        out += "],\"quests\":{";
        first = true;
        for (const auto& q : defs_) {
            auto it = runtime_.find(q.id);
            if (it == runtime_.end()) continue;
            const auto& rt = it->second;
            if (!first) out += ",";
            out += "\"" + qjson::escape(q.id) + "\":{\"state\":\"" + questStateToString(rt.state) + "\""
                 + ",\"rewardClaimed\":" + (rt.rewardClaimed ? "true" : "false")
                 + ",\"steps\":[";
            for (size_t i = 0; i < rt.stepProgress.size(); ++i) {
                if (i > 0) out += ",";
                out += std::to_string(rt.stepProgress[i]);
            }
            out += "]}";
            first = false;
        }
        out += "}}";
        return out;
    }

    bool importSaveJson(const std::string& jsonText, const WorldProgress& wp, int32_t currentMapId) {
        if (defs_.empty()) return false;
        resetRuntime();
        if (jsonText.empty()) {
            reconcileFromWorldEvidence(wp, currentMapId);
            return true;
        }
        qjson::Value root;
        qjson::Parser parser(jsonText);
        if (!parser.parse(root) || !root.isObj()) {
            reconcileFromWorldEvidence(wp, currentMapId);
            return false;
        }
        trackedQuestId_ = root.str("trackedQuestId");
        if (const qjson::Value* fl = root.get("flags"); fl && fl->isObj()) {
            for (const auto& kv : fl->obj) {
                if (kv.second.isBool()) flags_[kv.first] = kv.second.b;
            }
        }
        if (const qjson::Value* sc = root.get("seenCutscenes"); sc && sc->isArr()) {
            for (const auto& v : sc->arr) if (v.isStr()) seenCutscenes_.insert(v.s);
        }
        if (const qjson::Value* qs = root.get("quests"); qs && qs->isObj()) {
            for (const auto& kv : qs->obj) {
                auto it = runtime_.find(kv.first);
                if (it == runtime_.end() || !kv.second.isObj()) continue;
                it->second.state = questStateFromString(kv.second.str("state", "LOCKED"));
                it->second.rewardClaimed = kv.second.boolean("rewardClaimed", false);
                if (const qjson::Value* st = kv.second.get("steps"); st && st->isArr()) {
                    for (size_t i = 0; i < st->arr.size() && i < it->second.stepProgress.size(); ++i) {
                        it->second.stepProgress[i] = static_cast<int32_t>(st->arr[i].n);
                    }
                }
            }
        }
        syncPartialMechanismsFromWorld(wp);
        refreshAvailability(currentMapId, wp);
        ensureValidTrackedQuest();
        return true;
    }

    // Export rich UI snapshot JSON for Java HUD / Journal / Dialogue / Cutscene overlays
    std::string exportUiSnapshotJson(int32_t currentMapId, const InventorySystem& inv, const WorldProgress* wp = nullptr) const {
        std::string out = "{\"activeScope\":\"" + qjson::escape(activeScope_) + "\",\"currentMapId\":" + std::to_string(currentMapId)
                        + ",\"pendingCutsceneId\":\"" + qjson::escape(pendingCutsceneId_) + "\""
                        + ",\"trackedQuestId\":\"" + qjson::escape(trackedQuestId_) + "\""
                        + ",\"flags\":{";
        bool first = true;
        for (const auto& kv : flags_) {
            if (!first) out += ",";
            out += "\"" + qjson::escape(kv.first) + "\":" + (kv.second ? "true" : "false");
            first = false;
        }
        if (wp) {
            if (!first) out += ",";
            out += "\"hasPoisonSeal\":" + std::string(wp->hasPoisonSeal() ? "true" : "false");
            out += ",\"hasSpiritSeal\":" + std::string(wp->hasSpiritSeal() ? "true" : "false");
            out += ",\"spiderQueenDefeated\":" + std::string(wp->isSpiderQueenDefeated() ? "true" : "false");
            out += ",\"hasBloodSeal\":" + std::string(wp->hasBloodSeal() ? "true" : "false");
            out += ",\"hasAllThreeSeals\":" + std::string(wp->hasAllThreeSeals() ? "true" : "false");
            out += ",\"blizzardSwordsmanDefeated\":" + std::string(wp->isBlizzardSwordsmanDefeated() ? "true" : "false");
            out += ",\"mountainWinchUnlocked\":" + std::string(wp->isMountainWinchUnlocked() ? "true" : "false");
            out += ",\"wolfGodDefeated\":" + std::string(wp->isWolfGodDefeated() ? "true" : "false");
            out += ",\"wolfGodRewardGranted\":" + std::string(wp->isWolfGodRewardGranted() ? "true" : "false");
            out += ",\"postgame_unlock\":" + std::string((getFlag("postgame_unlock") || getFlag("story_aftercredit_bell_seen")) ? "true" : "false");
            bool hasKaz = getFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi") || getFlag("has_item_eq_wpn_blood_moon_blade") || wp->isChestOpened(8401);
            out += ",\"hasKazumaRelic\":" + std::string(hasKaz ? "true" : "false");
            first = false;
        }
        out += "},\"quests\":[";
        first = true;
        for (const auto& q : defs_) {
            auto it = runtime_.find(q.id);
            if (it == runtime_.end()) continue;
            const auto& rt = it->second;
            if (!first) out += ",";
            out += "{\"id\":\"" + qjson::escape(q.id) + "\""
                 + ",\"type\":\"" + qjson::escape(q.type) + "\""
                 + ",\"name\":\"" + qjson::escape(q.name) + "\""
                 + ",\"chapter\":\"" + qjson::escape(q.chapter) + "\""
                 + ",\"arc\":\"" + qjson::escape(q.arc) + "\""
                 + ",\"giver\":\"" + qjson::escape(q.giver) + "\""
                 + ",\"mapId\":" + std::to_string(q.mapId)
                 + ",\"state\":\"" + questStateToString(rt.state) + "\""
                 + ",\"rewardClaimed\":" + (rt.rewardClaimed ? "true" : "false")
                 + ",\"hudText\":\"" + qjson::escape(q.hudText) + "\""
                 + ",\"journalActive\":\"" + qjson::escape(q.journalActive) + "\""
                 + ",\"journalCompleted\":\"" + qjson::escape(q.journalCompleted) + "\""
                 + ",\"dialogueId\":\"" + qjson::escape(q.dialogueId) + "\""
                 + ",\"rewardXu\":" + std::to_string(q.rewardXu)
                 + ",\"rewardItems\":[";
            for (size_t i = 0; i < q.rewardItems.size(); ++i) {
                if (i > 0) out += ",";
                out += "{\"itemId\":\"" + qjson::escape(q.rewardItems[i].itemId) + "\",\"qty\":" + std::to_string(q.rewardItems[i].qty) + "}";
            }
            out += "],\"steps\":[";
            for (size_t i = 0; i < q.steps.size(); ++i) {
                if (i > 0) out += ",";
                const auto& st = q.steps[i];
                int32_t prog = (i < rt.stepProgress.size()) ? rt.stepProgress[i] : 0;
                int32_t haveQty = (!st.deliveryItemId.empty()) ? inv.countById(st.deliveryItemId) : 0;
                out += "{\"stepId\":\"" + qjson::escape(st.stepId) + "\""
                     + ",\"action\":\"" + qjson::escape(st.action) + "\""
                     + ",\"progress\":" + std::to_string(prog)
                     + ",\"target\":" + std::to_string(st.progressTarget)
                     + ",\"optional\":" + (st.optional ? "true" : "false")
                     + ",\"deliveryNpcId\":\"" + qjson::escape(st.deliveryNpcId) + "\""
                     + ",\"deliveryItemId\":\"" + qjson::escape(st.deliveryItemId) + "\""
                     + ",\"deliveryQty\":" + std::to_string(st.deliveryQty)
                     + ",\"haveQty\":" + std::to_string(haveQty) + "}";
            }
            out += "]}";
            first = false;
        }
        out += "]}";
        return out;
    }

    // Accessors for C++ tests & engine
    const std::string& pendingCutsceneId() const { return pendingCutsceneId_; }
    const std::string& trackedQuestId() const { return trackedQuestId_; }
    bool getFlag(const std::string& k) const {
        auto it = flags_.find(k);
        return (it != flags_.end()) ? it->second : false;
    }
    void setFlag(const std::string& k, bool v) { if (!k.empty()) flags_[k] = v; }
    bool isCutsceneSeen(const std::string& cid) const { return seenCutscenes_.find(cid) != seenCutscenes_.end(); }
    QuestState getQuestState(const std::string& qid) const {
        auto it = runtime_.find(qid);
        return (it != runtime_.end()) ? it->second.state : QSTATE_LOCKED;
    }
    bool isRewardClaimed(const std::string& qid) const {
        auto it = runtime_.find(qid);
        return (it != runtime_.end()) ? it->second.rewardClaimed : false;
    }
    int32_t getStepProgress(const std::string& qid, size_t stepIdx) const {
        auto it = runtime_.find(qid);
        if (it == runtime_.end() || stepIdx >= it->second.stepProgress.size()) return 0;
        return it->second.stepProgress[stepIdx];
    }
    const std::set<std::string>& unsupportedConditions() const { return unsupportedConditions_; }
    size_t questCount() const { return defs_.size(); }
    size_t cutsceneCount() const { return cutscenes_.size(); }

private:
    std::vector<QuestDef> defs_;
    std::map<std::string, size_t> defIndex_;
    std::vector<CutsceneDef> cutscenes_;
    std::map<std::string, size_t> cutsceneIndex_;

    std::map<std::string, QuestRuntimeEntry> runtime_;
    std::map<std::string, bool> flags_;
    std::set<std::string> seenCutscenes_;
    std::string activeScope_ = "3.6C";
    std::string pendingCutsceneId_;
    std::string trackedQuestId_;
    mutable std::set<std::string> unsupportedConditions_;

    static std::string trim(const std::string& s) {
        size_t a = 0;
        while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        size_t b = s.size();
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    static void parseCondition(const qjson::Value* v, QuestConditionDef& out) {
        out.all.clear();
        out.any.clear();
        if (!v || !v->isObj()) return;
        if (const qjson::Value* a = v->get("all"); a && a->isArr()) {
            for (const auto& e : a->arr) if (e.isStr()) out.all.push_back(e.s);
        }
        if (const qjson::Value* y = v->get("any"); y && y->isArr()) {
            for (const auto& e : y->arr) if (e.isStr()) out.any.push_back(e.s);
        }
    }

    const QuestDef* findDef(const std::string& qid) const {
        auto it = defIndex_.find(qid);
        return (it != defIndex_.end()) ? &defs_[it->second] : nullptr;
    }

    const CutsceneDef* findCutscene(const std::string& cid) const {
        auto it = cutsceneIndex_.find(cid);
        return (it != cutsceneIndex_.end()) ? &cutscenes_[it->second] : nullptr;
    }

    void markRetroCompletedNoReward(const std::string& qid) {
        const QuestDef* q = findDef(qid);
        if (!q) return;
        auto& rt = runtime_[qid];
        rt.state = QSTATE_COMPLETED;
        rt.rewardClaimed = true;
        for (size_t i = 0; i < q->steps.size() && i < rt.stepProgress.size(); ++i) {
            rt.stepProgress[i] = q->steps[i].progressTarget;
        }
    }

    void autoActivateIfAvailable(const std::string& qid, int32_t currentMapId, const WorldProgress& wp) {
        const QuestDef* q = findDef(qid);
        if (!q) return;
        auto it = runtime_.find(qid);
        if (it != runtime_.end() && it->second.state == QSTATE_AVAILABLE) {
            activateQuestInternal(*q, currentMapId, wp);
        }
    }

    void activateHiddenQuest(const std::string& qid, int32_t currentMapId, const WorldProgress& wp) {
        const QuestDef* q = findDef(qid);
        if (!q || q->type != "HIDDEN") return;
        auto it = runtime_.find(qid);
        if (it != runtime_.end() && (it->second.state == QSTATE_LOCKED || it->second.state == QSTATE_AVAILABLE)) {
            activateQuestInternal(*q, currentMapId, wp);
        }
    }

    static bool csvContains(const std::string& csv, const std::string& token) {
        size_t start = 0;
        while (start <= csv.size()) {
            size_t comma = csv.find(',', start);
            std::string part = (comma == std::string::npos) ? csv.substr(start) : csv.substr(start, comma - start);
            if (trim(part) == token) return true;
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        return false;
    }

    static bool pipeContains(const std::string& list, const std::string& token) {
        size_t start = 0;
        while (start <= list.size()) {
            size_t bar = list.find('|', start);
            std::string part = (bar == std::string::npos) ? list.substr(start) : list.substr(start, bar - start);
            if (trim(part) == token) return true;
            if (bar == std::string::npos) break;
            start = bar + 1;
        }
        return false;
    }

    void syncPartialMechanismsFromWorld(const WorldProgress& wp) {
        for (const auto& q : defs_) {
            auto it = runtime_.find(q.id);
            if (it == runtime_.end()) continue;
            auto& rt = it->second;
            if (rt.stepSubIds.size() != q.steps.size()) rt.stepSubIds.assign(q.steps.size(), {});
            for (size_t i = 0; i < q.steps.size(); ++i) {
                const std::string& ce = q.steps[i].confirmEvent;
                if (ce.rfind("break_cocoons:", 0) == 0) {
                    std::string list = ce.substr(14);
                    for (const auto& cid : wp.brokenCocoons()) {
                        if (csvContains(list, cid)) rt.stepSubIds[i].insert(cid);
                    }
                    rt.stepProgress[i] = std::max(rt.stepProgress[i], std::min(q.steps[i].progressTarget, static_cast<int32_t>(rt.stepSubIds[i].size())));
                } else if (ce.rfind("solve_mechanisms:", 0) == 0 || ce.rfind("solve_mechanisms_any_order:", 0) == 0) {
                    size_t colon = ce.find(':');
                    std::string list = ce.substr(colon + 1);
                    for (const auto& mid : wp.solvedMechanisms()) {
                        if (csvContains(list, mid)) rt.stepSubIds[i].insert(mid);
                    }
                    for (const auto& sid : wp.openedShortcuts()) {
                        if (csvContains(list, sid)) rt.stepSubIds[i].insert(sid);
                    }
                    rt.stepProgress[i] = std::max(rt.stepProgress[i], std::min(q.steps[i].progressTarget, static_cast<int32_t>(rt.stepSubIds[i].size())));
                }
            }
        }
    }


    void syncThreeSealsProgress(int32_t currentMapId, const WorldProgress& wp) {
        auto it = runtime_.find("MQ_032");
        if (it == runtime_.end()) return;
        const QuestDef* q = findDef("MQ_032");
        if (!q || it->second.stepProgress.empty()) return;
        int32_t seals = (wp.hasPoisonSeal() ? 1 : 0) + (wp.hasSpiritSeal() ? 1 : 0) + (wp.hasBloodSeal() ? 1 : 0);
        if (it->second.state == QSTATE_AVAILABLE && wp.hasBloodSeal()) {
            it->second.state = QSTATE_ACTIVE;
        }
        if (it->second.state == QSTATE_ACTIVE || it->second.state == QSTATE_READY_TO_TURN_IN) {
            it->second.stepProgress[0] = seals;
            if (seals >= 3) {
                checkQuestReady(*q, it->second, currentMapId, wp);
            }
        }
    }

    void activateQuestInternal(const QuestDef& q, int32_t currentMapId, const WorldProgress& wp) {
        auto& rt = runtime_[q.id];
        rt.state = QSTATE_ACTIVE;
        if (rt.stepProgress.size() != q.steps.size()) {
            rt.stepProgress.assign(q.steps.size(), 0);
        }
        if (rt.stepSubIds.size() != q.steps.size()) {
            rt.stepSubIds.assign(q.steps.size(), {});
        }
        syncPartialMechanismsFromWorld(wp);
        // Apply retroactive evidence ONLY for steps backed by real world/story flags (never skip shrine_102_village merely because map 102 is explored!)
        for (size_t i = 0; i < q.steps.size(); ++i) {
            const auto& st = q.steps[i];
            if (rt.stepProgress[i] >= st.progressTarget) continue;
            if (st.stepId == "MQ_005_S1") {
                if (wp.isInteractableCompleted("shrine_102_village")) {
                    rt.stepProgress[i] = st.progressTarget;
                }
                continue;
            }
            if (st.stepId == "MQ_003_S1") {
                // Do not auto-complete killing 3 wolves merely on activating MQ_003; require real wolf kills
                continue;
            }
            if (!st.retroactiveExpr.empty() && evaluateExpr(st.retroactiveExpr, currentMapId, wp)) {
                rt.stepProgress[i] = st.progressTarget;
            }
        }
        checkQuestReady(q, rt, currentMapId, wp);
        if (trackedQuestId_.empty() || q.type == "MAIN") {
            trackedQuestId_ = q.id;
        }
    }

    void dispatchEvent(const std::string& eventStr, int32_t currentMapId, const WorldProgress& wp) {
        for (const auto& q : defs_) {
            auto& rt = runtime_[q.id];
            if (rt.state != QSTATE_ACTIVE && rt.state != QSTATE_READY_TO_TURN_IN) continue;
            bool changed = false;
            for (size_t i = 0; i < q.steps.size(); ++i) {
                const auto& st = q.steps[i];
                if (st.deliveryMode == "CONSUME") continue; // Strictly handled by requestDeliverItem()!
                if (rt.stepProgress[i] >= st.progressTarget) continue;
                if (st.confirmEvent == eventStr) {
                    // Enforce map match for kills/actions/interacts when step specifies mapId (except enter_any_map)
                    if (eventStr.rfind("enter_any_map:", 0) != 0 && eventStr.rfind("cutscene:", 0) != 0 && eventStr != "claim_wolf_god_fang" && eventStr != "confirm_postgame_free_roam" && st.mapId > 0 && st.mapId != currentMapId) {
                        continue;
                    }
                    rt.stepProgress[i] = std::min(st.progressTarget, rt.stepProgress[i] + 1);
                    if (!st.setsFlagOnTrigger.empty()) {
                        setFlag(st.setsFlagOnTrigger, true);
                    }
                    changed = true;
                }
            }
            if (changed) {
                checkQuestReady(q, rt, currentMapId, wp);
            }
        }
    }

    void checkQuestReady(const QuestDef& q, QuestRuntimeEntry& rt, int32_t /*currentMapId*/, const WorldProgress& /*wp*/) {
        if (rt.state != QSTATE_ACTIVE) return;
        bool allRequiredDone = true;
        for (size_t i = 0; i < q.steps.size(); ++i) {
            if (q.steps[i].optional) continue;
            if (rt.stepProgress[i] < q.steps[i].progressTarget) {
                allRequiredDone = false;
                break;
            }
        }
        if (allRequiredDone) {
            rt.state = QSTATE_READY_TO_TURN_IN;
        }
    }

    void tryQueueCutscene(const std::string& csId, int32_t currentMapId, const WorldProgress& wp,
                          const std::string& liveEvent = "") {
        if (!pendingCutsceneId_.empty()) return;
        const CutsceneDef* cs = findCutscene(csId);
        if (!cs) return;
        if (!cs->playOnceFlag.empty() && getFlag(cs->playOnceFlag)) return;
        if (seenCutscenes_.find(csId) != seenCutscenes_.end()) return;
        if (evaluateCondition(cs->triggerCondition, currentMapId, wp, liveEvent)) {
            pendingCutsceneId_ = csId;
        }
    }

    void ensureValidTrackedQuest() {
        auto isTrackable = [this](const std::string& qid) {
            auto it = runtime_.find(qid);
            return it != runtime_.end() &&
                   (it->second.state == QSTATE_ACTIVE || it->second.state == QSTATE_READY_TO_TURN_IN || it->second.state == QSTATE_AVAILABLE);
        };
        if (!trackedQuestId_.empty() && isTrackable(trackedQuestId_)) return;
        // Prefer READY_TO_TURN_IN MAIN -> ACTIVE MAIN -> AVAILABLE MAIN -> READY/ACTIVE SIDE
        for (const char* pass : {"MAIN_READY", "MAIN_ACTIVE", "MAIN_AVAIL", "SIDE_READY", "SIDE_ACTIVE", "SIDE_AVAIL"}) {
            std::string p(pass);
            for (const auto& q : defs_) {
                auto it = runtime_.find(q.id);
                if (it == runtime_.end()) continue;
                if (q.type == "HIDDEN") continue;
                bool isMain = (q.type == "MAIN");
                if (p == "MAIN_READY" && isMain && it->second.state == QSTATE_READY_TO_TURN_IN) { trackedQuestId_ = q.id; return; }
                if (p == "MAIN_ACTIVE" && isMain && it->second.state == QSTATE_ACTIVE) { trackedQuestId_ = q.id; return; }
                if (p == "MAIN_AVAIL" && isMain && it->second.state == QSTATE_AVAILABLE) { trackedQuestId_ = q.id; return; }
                if (p == "SIDE_READY" && !isMain && it->second.state == QSTATE_READY_TO_TURN_IN) { trackedQuestId_ = q.id; return; }
                if (p == "SIDE_ACTIVE" && !isMain && it->second.state == QSTATE_ACTIVE) { trackedQuestId_ = q.id; return; }
                if (p == "SIDE_AVAIL" && !isMain && it->second.state == QSTATE_AVAILABLE) { trackedQuestId_ = q.id; return; }
            }
        }
        trackedQuestId_.clear();
    }

    static int32_t countNeededSlotsForRewards(const std::vector<QuestRewardItemDef>& rewards,
                                              const InventorySystem& inv, const ItemDatabase& db) {
        // Compute exact additional bag slots needed considering existing partial stacks and CAT_QUEST bypass
        std::map<std::string, int32_t> stackRoom;
        for (const auto& it : inv.items()) {
            const ItemDef* def = db.find(it.itemId);
            if (def && def->stackable && def->maxStack > it.qty) {
                stackRoom[it.itemId] += (def->maxStack - it.qty);
            }
        }
        int32_t slots = 0;
        for (const auto& r : rewards) {
            const ItemDef* def = db.find(r.itemId);
            if (!def) continue;
            if (def->category == CAT_QUEST) continue; // CAT_QUEST bypasses 40-slot bag cap
            if (def->stackable) {
                int32_t rem = r.qty;
                int32_t fit = std::min(rem, stackRoom[r.itemId]);
                stackRoom[r.itemId] -= fit;
                rem -= fit;
                if (rem > 0) {
                    int32_t ms = std::max(1, def->maxStack);
                    slots += (rem + ms - 1) / ms;
                }
            } else {
                slots += r.qty;
            }
        }
        return slots;
    }
};

} // namespace ns3exp
