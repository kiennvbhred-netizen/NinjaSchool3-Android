#include "postgame_manager.hpp"

#include <atomic>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace ns3 {
namespace postgame {

namespace {

std::atomic<int32_t> g_postgame_override{0};
thread_local std::string g_status_log_buf;

bool mkdirRecursive(const std::string& dir) {
    if (dir.empty()) return false;
    std::string cur;
    for (size_t i = 0; i < dir.size(); ++i) {
        cur.push_back(dir[i]);
        if (dir[i] == '/' || i + 1 == dir.size()) {
            if (!cur.empty() && cur != "/") {
                ::mkdir(cur.c_str(), 0755);
            }
        }
    }
    struct stat st{};
    return (::stat(dir.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

bool extractJsonInt(const std::string& src, const std::string& key, int64_t& out) {
    std::string pat = "\"" + key + "\":";
    size_t pos = src.find(pat);
    if (pos == std::string::npos) return false;
    pos += pat.size();
    while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t')) ++pos;
    char* endp = nullptr;
    long long v = std::strtoll(src.c_str() + pos, &endp, 10);
    if (endp == src.c_str() + pos) return false;
    out = static_cast<int64_t>(v);
    return true;
}

bool extractJsonBool(const std::string& src, const std::string& key, bool& out) {
    std::string pat = "\"" + key + "\":";
    size_t pos = src.find(pat);
    if (pos == std::string::npos) return false;
    pos += pat.size();
    while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t')) ++pos;
    if (src.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (src.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool extractJsonString(const std::string& src, const std::string& key, std::string& out) {
    std::string pat = "\"" + key + "\":\"";
    size_t pos = src.find(pat);
    if (pos == std::string::npos) return false;
    pos += pat.size();
    std::string val;
    while (pos < src.size()) {
        char c = src[pos++];
        if (c == '\\' && pos < src.size()) {
            val.push_back(src[pos++]);
        } else if (c == '"') {
            out = val;
            return true;
        } else {
            val.push_back(c);
        }
    }
    return false;
}

} // namespace

bool isPostGameCompileFlagOn() {
#if defined(NS3_UNIFIED_POSTGAME_QA) && (NS3_UNIFIED_POSTGAME_QA == 1)
    return true;
#else
    return false;
#endif
}

bool isPostGameActive() {
    if (!isPostGameCompileFlagOn()) {
        return false; // Hard OFF guarantee: cannot be forced ON when compiled OFF
    }
    int32_t ov = g_postgame_override.load(std::memory_order_relaxed);
    if (ov < 0) return false;
    return true;
}

void setPostGameRuntimeOverride(int32_t mode) {
    if (!isPostGameCompileFlagOn()) {
        g_postgame_override.store(0, std::memory_order_relaxed);
        return;
    }
    g_postgame_override.store(mode, std::memory_order_relaxed);
}

std::string getPostGameStatusLog() {
    std::ostringstream oss;
    oss << "[NS3-4.0J] compile_flag=" << (isPostGameCompileFlagOn() ? 1 : 0)
        << " runtime_active=" << (isPostGameActive() ? "ON" : "OFF");
    return oss.str();
}

PostGameManager::PostGameManager() = default;

PostGameOpResult PostGameManager::checkWritable() const {
    PostGameOpResult res;
    if (!isPostGameActive()) {
        res.error = PostGameError::FEATURE_DISABLED;
        res.messageVi = "Tính năng hậu truyện 4.0J đang tắt.";
        return res;
    }
    if (recoveryLocked_) {
        res.error = PostGameError::RECOVERY_LOCKED;
        res.messageVi = "Hệ thống lưu đang khóa phục hồi, không thể ghi dữ liệu hậu truyện.";
        return res;
    }
    if (state_.journeyId.empty() || state_.journeyId == "default" || state_.journeyId == "fake_default") {
        res.error = PostGameError::INVALID_JOURNEY_ID;
        res.messageVi = "Chưa xác thực mã hành trình hợp lệ.";
        return res;
    }
    res.ok = true;
    return res;
}

std::string PostGameManager::stateFilePathForJourney(const std::string& journeyId) const {
    return saveRootDir_ + "/journey_archives/" + journeyId + "/postgame_40j_state.json";
}

bool PostGameManager::writeFileAtomic(const std::string& path, const std::string& content) const {
    size_t slash = path.find_last_of('/');
    if (slash != std::string::npos) {
        if (!mkdirRecursive(path.substr(0, slash))) return false;
    }
    std::string tmp = path + ".tmp";
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        ofs.flush();
        if (!ofs.good()) return false;
    }
    if (::rename(tmp.c_str(), path.c_str()) != 0) {
        ::remove(tmp.c_str());
        return false;
    }
    return true;
}

bool PostGameManager::readFileText(const std::string& path, std::string& out) const {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

std::string PostGameManager::serializeState(const PostGameState& s) const {
    std::ostringstream o;
    o << "{"
      << "\"schema\":" << PostGameState::kSchemaVersion << ","
      << "\"journeyId\":\"" << jsonEscape(s.journeyId) << "\","
      << "\"phase\":" << static_cast<int32_t>(s.phase) << ","
      << "\"forgeStep\":" << static_cast<int32_t>(s.forgeStep) << ","
      << "\"wolfGodDefeated\":" << (s.wolfGodDefeated ? "true" : "false") << ","
      << "\"endingSeenOrSkipped\":" << (s.endingSeenOrSkipped ? "true" : "false") << ","
      << "\"mq043VillageReturned\":" << (s.mq043VillageReturned ? "true" : "false") << ","
      << "\"mq044AftercreditBellSeen\":" << (s.mq044AftercreditBellSeen ? "true" : "false") << ","
      << "\"mq045FreeRoamUnlocked\":" << (s.mq045FreeRoamUnlocked ? "true" : "false") << ","
      << "\"wolfGodFangClaimed\":" << (s.wolfGodFangClaimed ? "true" : "false") << ","
      << "\"hasKazumaAmulet\":" << (s.hasKazumaAmulet ? "true" : "false") << ","
      << "\"map110Discovered\":" << (s.map110Discovered ? "true" : "false") << ","
      << "\"legacySaveCatchupApplied\":" << (s.legacySaveCatchupApplied ? "true" : "false") << ","
      << "\"bloodMoonSwordOwned\":" << (s.bloodMoonSwordOwned ? "true" : "false") << ","
      << "\"bloodMoonSwordEquippedByChoice\":" << (s.bloodMoonSwordEquippedByChoice ? "true" : "false") << ","
      << "\"pendingSwordInQueue\":" << (s.pendingSwordInQueue ? "true" : "false") << ","
      << "\"forgeTxStage\":" << static_cast<int32_t>(s.forgeTxStage) << ","
      << "\"lastForgeTxId\":\"" << jsonEscape(s.lastForgeTxId) << "\","
      << "\"forgedCount\":" << s.forgedCount << ","
      << "\"worldSwitchCount\":" << s.worldSwitchCount << ","
      << "\"endingReplayBlocked\":" << (s.endingReplayBlocked ? "true" : "false")
      << "}";
    return o.str();
}

bool PostGameManager::deserializeState(const std::string& json, PostGameState& out) const {
    PostGameState tmp;
    int64_t iv = 0;
    if (!extractJsonString(json, "journeyId", tmp.journeyId) || tmp.journeyId.empty()) return false;
    if (extractJsonInt(json, "phase", iv)) tmp.phase = static_cast<PostGamePhase>(iv);
    if (extractJsonInt(json, "forgeStep", iv)) tmp.forgeStep = static_cast<ForgeStep>(iv);
    extractJsonBool(json, "wolfGodDefeated", tmp.wolfGodDefeated);
    extractJsonBool(json, "endingSeenOrSkipped", tmp.endingSeenOrSkipped);
    extractJsonBool(json, "mq043VillageReturned", tmp.mq043VillageReturned);
    extractJsonBool(json, "mq044AftercreditBellSeen", tmp.mq044AftercreditBellSeen);
    extractJsonBool(json, "mq045FreeRoamUnlocked", tmp.mq045FreeRoamUnlocked);
    extractJsonBool(json, "wolfGodFangClaimed", tmp.wolfGodFangClaimed);
    extractJsonBool(json, "hasKazumaAmulet", tmp.hasKazumaAmulet);
    extractJsonBool(json, "map110Discovered", tmp.map110Discovered);
    extractJsonBool(json, "legacySaveCatchupApplied", tmp.legacySaveCatchupApplied);
    extractJsonBool(json, "bloodMoonSwordOwned", tmp.bloodMoonSwordOwned);
    extractJsonBool(json, "bloodMoonSwordEquippedByChoice", tmp.bloodMoonSwordEquippedByChoice);
    extractJsonBool(json, "pendingSwordInQueue", tmp.pendingSwordInQueue);
    if (extractJsonInt(json, "forgeTxStage", iv)) tmp.forgeTxStage = static_cast<ForgeTxStage>(iv);
    extractJsonString(json, "lastForgeTxId", tmp.lastForgeTxId);
    if (extractJsonInt(json, "forgedCount", iv)) tmp.forgedCount = static_cast<int32_t>(iv);
    if (extractJsonInt(json, "worldSwitchCount", iv)) tmp.worldSwitchCount = static_cast<int32_t>(iv);
    extractJsonBool(json, "endingReplayBlocked", tmp.endingReplayBlocked);
    out = tmp;
    return true;
}

void PostGameManager::recomputePhase() {
    if (!state_.wolfGodDefeated) {
        state_.phase = PostGamePhase::PRE_ENDING;
        return;
    }
    if (state_.bloodMoonSwordOwned) {
        state_.phase = PostGamePhase::BLOOD_MOON_SWORD_OWNED;
    } else if (state_.forgeStep != ForgeStep::NONE) {
        state_.phase = PostGamePhase::FORGE_CHAIN_IN_PROGRESS;
    } else if (state_.mq045FreeRoamUnlocked) {
        state_.phase = PostGamePhase::FREE_ROAM_UNLOCKED_MQ045;
    } else if (state_.mq044AftercreditBellSeen) {
        state_.phase = PostGamePhase::AFTERCREDIT_BELL_MQ044;
    } else if (state_.mq043VillageReturned) {
        state_.phase = PostGamePhase::RETURNED_TO_VILLAGE_MQ043;
    } else if (state_.endingSeenOrSkipped) {
        state_.phase = PostGamePhase::ENDING_SEEN_OR_SKIPPED;
    } else {
        state_.phase = PostGamePhase::WOLF_GOD_DEFEATED;
    }
}

PostGameOpResult PostGameManager::bindJourney(
    const std::string& saveRootDir,
    const std::string& journeyId,
    bool recoveryLocked) {
    PostGameOpResult res;
    if (!isPostGameActive()) {
        res.error = PostGameError::FEATURE_DISABLED;
        res.messageVi = "Tính năng hậu truyện 4.0J đang tắt.";
        return res;
    }
    if (journeyId.empty() || journeyId == "default" || journeyId == "fake_default") {
        res.error = PostGameError::INVALID_JOURNEY_ID;
        res.messageVi = "Mã hành trình không hợp lệ.";
        return res;
    }
    saveRootDir_ = saveRootDir;
    recoveryLocked_ = recoveryLocked;
    state_ = PostGameState{};
    state_.journeyId = journeyId;

    std::string raw;
    if (!saveRootDir_.empty() && readFileText(stateFilePathForJourney(journeyId), raw)) {
        PostGameState loaded;
        if (deserializeState(raw, loaded) && loaded.journeyId == journeyId) {
            state_ = loaded;
            recomputePhase();
        }
    }
    res.ok = true;
    res.messageVi = "Đã gắn hành trình hậu truyện.";
    return res;
}

PostGameOpResult PostGameManager::syncFromWorldAndQuests(
    const ns3exp::WorldProgress& wp,
    bool mq043DoneOrEpilogueSeen,
    bool mq044DoneOrBellSeen,
    bool mq045DoneOrFreeRoam,
    bool hasKazumaAmulet,
    bool map110Discovered) {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;

    // Authoritative rule: NEVER infer post-game completion from item ownership alone!
    // Must have wp.isWolfGodDefeated() == true.
    state_.wolfGodDefeated = wp.isWolfGodDefeated();
    state_.wolfGodFangClaimed = wp.isWolfGodRewardGranted();
    state_.hasKazumaAmulet = hasKazumaAmulet || wp.isChestOpened(8401);
    state_.map110Discovered = map110Discovered || wp.isMapExplored(110);

    if (state_.wolfGodDefeated) {
        // Legacy completed save catch-up: if an older save already defeated Hakuro & saw MQ_043/044/045,
        // recognize it cleanly without forcing a Boss rematch!
        if (mq043DoneOrEpilogueSeen && !state_.mq043VillageReturned) {
            state_.endingSeenOrSkipped = true;
            state_.mq043VillageReturned = true;
            state_.endingReplayBlocked = true;
            state_.legacySaveCatchupApplied = true;
        }
        if (mq044DoneOrBellSeen && !state_.mq044AftercreditBellSeen) {
            state_.endingSeenOrSkipped = true;
            state_.mq043VillageReturned = true;
            state_.mq044AftercreditBellSeen = true;
            state_.endingReplayBlocked = true;
            state_.legacySaveCatchupApplied = true;
        }
        if (mq045DoneOrFreeRoam && !state_.mq045FreeRoamUnlocked) {
            state_.endingSeenOrSkipped = true;
            state_.mq043VillageReturned = true;
            state_.mq044AftercreditBellSeen = true;
            state_.mq045FreeRoamUnlocked = true;
            state_.endingReplayBlocked = true;
            state_.legacySaveCatchupApplied = true;
        }
    } else {
        // Pre-ending guard: never unlock post-game if Wolf God is not defeated
        state_.endingSeenOrSkipped = false;
        state_.mq043VillageReturned = false;
        state_.mq044AftercreditBellSeen = false;
        state_.mq045FreeRoamUnlocked = false;
    }

    recomputePhase();
    return persistNow();
}

PostGameOpResult PostGameManager::markEndingSeenOrSkipped() {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;
    if (!state_.wolfGodDefeated) {
        chk.ok = false;
        chk.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        chk.messageVi = "Chưa hạ Sói Thần Hakuro.";
        return chk;
    }
    state_.endingSeenOrSkipped = true;
    state_.endingReplayBlocked = true;
    recomputePhase();
    return persistNow();
}

PostGameOpResult PostGameManager::markReturnedToVillageMq043() {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;
    if (!state_.wolfGodDefeated) {
        chk.ok = false;
        chk.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        return chk;
    }
    state_.endingSeenOrSkipped = true;
    state_.mq043VillageReturned = true;
    state_.endingReplayBlocked = true;
    recomputePhase();
    return persistNow();
}

PostGameOpResult PostGameManager::markAftercreditBellSeenMq044() {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;
    if (!state_.wolfGodDefeated || !state_.mq043VillageReturned) {
        chk.ok = false;
        chk.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        return chk;
    }
    state_.mq044AftercreditBellSeen = true;
    recomputePhase();
    return persistNow();
}

PostGameOpResult PostGameManager::unlockFreeRoamMq045() {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;
    if (!state_.wolfGodDefeated || !state_.mq044AftercreditBellSeen) {
        chk.ok = false;
        chk.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        return chk;
    }
    state_.mq045FreeRoamUnlocked = true;
    recomputePhase();
    return persistNow();
}

bool PostGameManager::isOriginalWorldSkyRestored() const {
    return isPostGameActive() && state_.wolfGodDefeated && state_.mq043VillageReturned;
}

bool PostGameManager::isOunioPortalPermanentActive() const {
    return isPostGameActive() && state_.wolfGodDefeated;
}

bool PostGameManager::shouldTriggerEndingCutscene() const {
    return isPostGameActive() && state_.wolfGodDefeated && !state_.endingReplayBlocked && !state_.endingSeenOrSkipped;
}

bool PostGameManager::canStoryBossRespawn(int32_t mapId, const ns3exp::WorldProgress& wp) const {
    if (mapId == 112 && (wp.isWolfGodDefeated() || state_.wolfGodDefeated)) return false; // Hakuro never respawns
    if (mapId == 105 && wp.isSpiderQueenDefeated()) return false;                        // Jorogumo rests in peace
    if (mapId == 108 && state_.wolfGodDefeated) return false;                            // Kurokage is now guardian
    if (mapId == 109 && wp.isAncientGuardianDefeated()) return false;                    // Ancient Guardian rests
    if (mapId == 110 && (wp.isVaultWardenDefeated() || wp.isChestOpened(8401))) return false;
    if (mapId == 111 && wp.isBlizzardSwordsmanDefeated()) return false;                  // Blizzard Swordsman departed
    return true;
}

MapPostGameVisualState PostGameManager::queryMapVisualState(int32_t mapId) const {
    MapPostGameVisualState v;
    v.mapId = mapId;
    v.map110Accessible = true; // Never locks player out of Map 110
    if (!isPostGameActive() || !state_.wolfGodDefeated) {
        v.postGameActive = false;
        v.ambientTag = "pre_ending_default";
        return v;
    }

    v.postGameActive = true;
    v.portalOunioStabilized = true;

    if (mapId <= 14) {
        // Original NS3 world: normal sky restored, Ounio seal stable, bidirectional portal permanent
        v.skyRestoredNormal = true;
        v.ambientTag = "ns3_original_restored_sky";
        return v;
    }

    switch (mapId) {
        case 101:
            v.skyRestoredNormal = true;
            v.showOunioBellProp = state_.mq044AftercreditBellSeen || state_.mq043VillageReturned;
            v.ambientTag = "map101_warm_dawn_torii_bell";
            break;
        case 102:
            v.skyRestoredNormal = true;
            v.dawnOrSilverMoon = true;
            v.crimsonBarrierRemoved = true;
            v.showHistorySteleProp = true;
            v.showHaruLanternProp = true;
            v.showWolfCrestProp = (state_.forgeStep != ForgeStep::NONE || state_.bloodMoonSwordOwned);
            v.ambientTag = "map102_phong_nguyet_dawn_silver_moon";
            break;
        case 103:
            v.ambientTag = "map103_soft_maple_sunlight_new_talismans";
            break;
        case 104:
            v.ambientTag = "map104_fading_poison_mist_calm_mushrooms";
            break;
        case 105:
            v.bossRespawnBlocked = true;
            v.ambientTag = "map105_pure_white_silk_altar";
            break;
        case 106:
            v.seigenDeparted = true;
            v.ambientTag = "map106_clean_white_mist_three_bells";
            break;
        case 107:
            v.ambientTag = "map107_full_clear_spirit_spring";
            break;
        case 108:
            v.skyRestoredNormal = true;
            v.showKurokageGuardian = true;
            v.bossRespawnBlocked = true;
            v.ambientTag = "map108_clear_ruins_kurokage_patrol";
            break;
        case 109:
            v.seigenDeparted = true;
            v.bossRespawnBlocked = true;
            v.ambientTag = "map109_silver_three_seals_sanctuary";
            break;
        case 110:
            v.map110Accessible = true;
            v.ambientTag = "map110_warm_quartz_calm_mirror_lake";
            break;
        case 111:
            v.blizzardSwordsmanDeparted = true;
            v.bossRespawnBlocked = true;
            v.ambientTag = "map111_gentle_snow_clear_peak_portal_open";
            break;
        case 112:
            v.skyRestoredNormal = true;
            v.dawnOrSilverMoon = true;
            v.bossRespawnBlocked = true;
            v.ambientTag = "map112_pure_silver_moon_broken_chains_serene";
            break;
        default:
            v.ambientTag = "postgame_neutral";
            break;
    }
    return v;
}

std::string PostGameManager::selectNpcDialogueId(
    const std::string& npcId,
    bool npcHasUnfinishedSideQuest) const {
    if (!isPostGameActive() || !state_.wolfGodDefeated) return "";
    // Hard Rule: NEVER let post-game dialogue block an unfinished side quest!
    if (npcHasUnfinishedSideQuest) return "";

    if (npcId == "npc_tetsuya") {
        if (state_.bloodMoonSwordOwned) {
            return state_.hasKazumaAmulet ? "DLG_40J_TETSUYA_POST_FORGE_KAZUMA" : "DLG_40J_TETSUYA_POST_FORGE";
        }
        if (state_.mq045FreeRoamUnlocked) {
            return state_.hasKazumaAmulet ? "DLG_40J_TETSUYA_FORGE_OFFER_KAZUMA" : "DLG_40J_TETSUYA_FORGE_OFFER";
        }
        return "DLG_40J_TETSUYA_EPILOGUE";
    }
    if (npcId == "npc_genzo") return "DLG_40J_GENZO_HISTORIAN";
    if (npcId == "npc_haru") return "DLG_40J_HARU_LANTERN_GRATITUDE";
    if (npcId == "npc_hayate") return "DLG_40J_HAYATE_DOJO_PATROL";
    if (npcId == "npc_akane") return "DLG_40J_AKANE_HERB_TRADE";
    if (npcId == "npc_kurokage") return "DLG_40J_KUROKAGE_ATONEMENT";
    if (npcId == "npc_mizuki") return "DLG_40J_MIZUKI_SPIRIT_SPRING";
    if (npcId == "lao_moc_su") {
        return state_.mq044AftercreditBellSeen ? "DLG_40J_MOC_SU_AFTER_BELL" : "DLG_40J_MOC_SU_BELL_MOMENT";
    }
    if (npcId == "npc_toyotomi") {
        return state_.bloodMoonSwordOwned ? "DLG_40J_TOYOTOMI_BLOOD_MOON_BLADE" : "DLG_40J_TOYOTOMI_NEW_PACT";
    }
    if (npcId == "npc_kaito") return "DLG_40J_KAITO_RETURNED_HOME";
    return "";
}

bool PostGameManager::isProtectedFromForgeConsumption(const std::string& itemId) const {
    return itemId == "qst_an_doc" ||
           itemId == "qst_an_linh" ||
           itemId == "qst_an_huyet" ||
           itemId == "item_wolf_god_fang" ||
           itemId == "eq_tal_huyet_nguyet_ngoc_boi" ||
           itemId == "ns3_quest_phoenix_feather" ||
           itemId == "qst_bua_thanh_tay" ||
           itemId == "qst_kurokage_scarf" ||
           itemId == "qst_mizunoe_scroll";
}

PostGameOpResult PostGameManager::advanceForgeStep(ForgeStep nextStep) {
    PostGameOpResult chk = checkWritable();
    if (!chk.ok) return chk;
    if (!state_.wolfGodDefeated || !state_.mq045FreeRoamUnlocked) {
        chk.ok = false;
        chk.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        chk.messageVi = "Cần hoàn thành hậu truyện Tân Ước Bạch Lang trước khi rèn Kiếm Huyết Nguyệt.";
        return chk;
    }
    if (state_.bloodMoonSwordOwned) {
        chk.ok = true;
        chk.duplicatePrevented = true;
        chk.messageVi = "Kiếm Huyết Nguyệt đã được rèn cho hành trình này.";
        return chk;
    }
    int32_t cur = static_cast<int32_t>(state_.forgeStep);
    int32_t nxt = static_cast<int32_t>(nextStep);
    if (nxt < cur) {
        chk.ok = true;
        return chk; // Idempotent
    }
    if (nxt > cur + 1 || nxt >= static_cast<int32_t>(ForgeStep::SWORD_GRANTED)) {
        chk.ok = false;
        chk.error = PostGameError::FORGE_STEP_OUT_OF_ORDER;
        chk.messageVi = "Chưa hoàn thành bước rèn kiếm trước đó.";
        return chk;
    }
    state_.forgeStep = nextStep;
    recomputePhase();
    return persistNow();
}

PostGameOpResult PostGameManager::executeAtomicForge(
    const std::string& txId,
    int64_t& inOutXu,
    int32_t& inOutBloodStones,
    int32_t bagUsed,
    int32_t bagMax,
    const swords::SwordTrialSystem& trialSys,
    combat::UnifiedCombatSaveBlob& combatSave,
    PostGameFaultPoint fault) {
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;

    if (!state_.wolfGodDefeated || !state_.mq045FreeRoamUnlocked) {
        res.ok = false;
        res.error = PostGameError::NOT_ELIGIBLE_PRE_ENDING;
        res.messageVi = "Chưa mở khóa chuỗi rèn Kiếm Huyết Nguyệt hậu truyện.";
        return res;
    }

    // Strict 1-sword-per-journeyId idempotency (1,000x safe)
    if (state_.bloodMoonSwordOwned || state_.forgedCount >= 1 ||
        combatSave.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM)) {
        state_.bloodMoonSwordOwned = true;
        state_.forgedCount = 1;
        state_.forgeStep = ForgeStep::SWORD_GRANTED;
        state_.forgeTxStage = ForgeTxStage::COMMITTED;
        recomputePhase();
        res.ok = true;
        res.duplicatePrevented = true;
        res.error = PostGameError::ALREADY_OWNED_DUPLICATE_BLOCKED;
        res.messageVi = "Bạn đã sở hữu Kiếm Huyết Nguyệt trong hành trình này.";
        return res;
    }

    // Already pending in queue (full bag) -> do NOT re-charge materials
    if (state_.pendingSwordInQueue) {
        res.ok = true;
        res.queuedToPending = true;
        res.duplicatePrevented = true;
        res.error = PostGameError::BAG_FULL_QUEUED_PENDING;
        res.messageVi = "Kiếm Huyết Nguyệt đang chờ trong hàng thưởng. Hãy dọn 1 ô túi để nhận.";
        return res;
    }

    if (state_.forgeStep < ForgeStep::TRIAL_COMPLETED) {
        res.ok = false;
        res.error = PostGameError::FORGE_STEP_OUT_OF_ORDER;
        res.messageVi = "Hãy hoàn thành thử thách rèn cùng Tetsuya trước.";
        return res;
    }

    // Check materials BEFORE any deduction
    if (inOutXu < PostGameState::kRequiredXu || inOutBloodStones < PostGameState::kRequiredBloodStones) {
        res.ok = false;
        res.error = PostGameError::INSUFFICIENT_MATERIALS;
        res.messageVi = "Chưa đủ 5 Huyết Thạch và 1.500 Xu để rèn Kiếm Huyết Nguyệt.";
        return res;
    }

    if (fault == PostGameFaultPoint::CRASH_BEFORE_MATERIAL_DEDUCT) {
        res.ok = false;
        res.error = PostGameError::CRASH_INJECTED;
        res.messageVi = "Gián đoạn trước khi trừ nguyên liệu (chưa mất tài nguyên).";
        return res;
    }

    // Phase 1: Persist journal intent & deduct materials atomically
    inOutXu -= PostGameState::kRequiredXu;
    inOutBloodStones -= PostGameState::kRequiredBloodStones;
    state_.forgeTxStage = ForgeTxStage::MATERIALS_DEDUCTED_PENDING_GRANT;
    state_.lastForgeTxId = txId;
    PostGameOpResult p1 = persistNow();
    if (!p1.ok) {
        // Rollback in-memory deduction on IO failure
        inOutXu += PostGameState::kRequiredXu;
        inOutBloodStones += PostGameState::kRequiredBloodStones;
        state_.forgeTxStage = ForgeTxStage::IDLE;
        return p1;
    }

    if (fault == PostGameFaultPoint::CRASH_AFTER_MATERIAL_DEDUCT_BEFORE_GRANT) {
        res.ok = false;
        res.error = PostGameError::CRASH_INJECTED;
        res.messageVi = "Gián đoạn sau khi trừ nguyên liệu — chờ phục hồi nguyên tử khi mở lại.";
        return res;
    }

    // Phase 2: Bag-full check -> queue into persistent pendingSwordInQueue (never loses sword!)
    if (bagUsed >= bagMax) {
        state_.forgeStep = ForgeStep::FORGE_ANIM_COMPLETED;
        state_.pendingSwordInQueue = true;
        state_.forgeTxStage = ForgeTxStage::COMMITTED;
        recomputePhase();
        PostGameOpResult pq = persistNow();
        if (!pq.ok) return pq;
        res.ok = true;
        res.queuedToPending = true;
        res.error = PostGameError::BAG_FULL_QUEUED_PENDING;
        res.messageVi = "Túi đầy 40/40! Kiếm Huyết Nguyệt đã lưu an toàn vào Thưởng Chờ.";
        return res;
    }

    // Phase 3: Grant Sword ID=5 directly via official 4.0D SwordTrialSystem hook!
    // Preserves ALL existing elemental swords & NEVER auto-equips without player choice.
    const int32_t prevEquipped = combatSave.equippedSwordId;
    const bool granted = trialSys.grantBloodMoonSwordFromPostGame40J(combatSave, true);
    combatSave.equippedSwordId = prevEquipped; // Strictly preserve player's current equipped sword

    state_.forgeTxStage = ForgeTxStage::SWORD_GRANTED_PENDING_FINALIZE;
    persistNow();

    if (fault == PostGameFaultPoint::CRASH_AFTER_GRANT_BEFORE_COMMIT) {
        res.ok = false;
        res.error = PostGameError::CRASH_INJECTED;
        res.messageVi = "Gián đoạn trước khi chốt giao dịch — chờ đồng bộ khi mở lại.";
        return res;
    }

    state_.bloodMoonSwordOwned = granted || combatSave.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM);
    state_.forgedCount = state_.bloodMoonSwordOwned ? 1 : 0;
    state_.forgeStep = ForgeStep::SWORD_GRANTED;
    state_.pendingSwordInQueue = false;
    state_.forgeTxStage = ForgeTxStage::COMMITTED;
    recomputePhase();

    PostGameOpResult pFinal = persistNow();
    if (!pFinal.ok) return pFinal;

    res.ok = true;
    res.messageVi = "Đã rèn thành công Kiếm Huyết Nguyệt!";
    return res;
}

PostGameOpResult PostGameManager::claimPendingBloodMoonSword(
    const std::string& txId,
    int32_t bagUsed,
    int32_t bagMax,
    const swords::SwordTrialSystem& trialSys,
    combat::UnifiedCombatSaveBlob& combatSave,
    PostGameFaultPoint fault) {
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;

    if (state_.bloodMoonSwordOwned && !state_.pendingSwordInQueue) {
        res.ok = true;
        res.duplicatePrevented = true;
        res.error = PostGameError::ALREADY_OWNED_DUPLICATE_BLOCKED;
        return res;
    }
    if (!state_.pendingSwordInQueue) {
        res.ok = false;
        res.error = PostGameError::FORGE_STEP_OUT_OF_ORDER;
        res.messageVi = "Không có Kiếm Huyết Nguyệt đang chờ nhận.";
        return res;
    }
    if (bagUsed >= bagMax) {
        res.ok = false;
        res.queuedToPending = true;
        res.error = PostGameError::BAG_FULL_QUEUED_PENDING;
        res.messageVi = "Túi vẫn đang đầy, hãy dọn ít nhất 1 ô trống.";
        return res;
    }
    if (fault == PostGameFaultPoint::CRASH_DURING_PENDING_CLAIM) {
        res.ok = false;
        res.error = PostGameError::CRASH_INJECTED;
        return res;
    }

    const int32_t prevEquipped = combatSave.equippedSwordId;
    trialSys.grantBloodMoonSwordFromPostGame40J(combatSave, true);
    combatSave.equippedSwordId = prevEquipped; // Never auto-equip

    state_.bloodMoonSwordOwned = true;
    state_.forgedCount = 1;
    state_.pendingSwordInQueue = false;
    state_.forgeStep = ForgeStep::SWORD_GRANTED;
    state_.lastForgeTxId = txId;
    state_.forgeTxStage = ForgeTxStage::COMMITTED;
    recomputePhase();
    PostGameOpResult p = persistNow();
    if (!p.ok) return p;

    res.ok = true;
    res.messageVi = "Đã nhận Kiếm Huyết Nguyệt từ Thưởng Chờ!";
    return res;
}

PostGameOpResult PostGameManager::equipBloodMoonSwordByPlayerChoice(
    const swords::SwordTrialSystem& trialSys,
    combat::UnifiedCombatSaveBlob& combatSave) {
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;
    if (!state_.bloodMoonSwordOwned || !combatSave.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM)) {
        res.ok = false;
        res.error = PostGameError::FORGE_STEP_OUT_OF_ORDER;
        res.messageVi = "Bạn chưa sở hữu Kiếm Huyết Nguyệt.";
        return res;
    }
    if (trialSys.equipSword(combatSave, combat::SwordId::HUYET_NGUYET_KIEM)) {
        state_.bloodMoonSwordEquippedByChoice = true;
        persistNow();
        res.ok = true;
        res.messageVi = "Đã trang bị Kiếm Huyết Nguyệt.";
        return res;
    }
    res.ok = false;
    res.error = PostGameError::FORGE_STEP_OUT_OF_ORDER;
    return res;
}

PostGameOpResult PostGameManager::recoverPendingForgeIfAny(
    int64_t& inOutXu,
    int32_t& inOutBloodStones,
    int32_t bagUsed,
    int32_t bagMax,
    const swords::SwordTrialSystem& trialSys,
    combat::UnifiedCombatSaveBlob& combatSave) {
    (void)inOutXu;
    (void)inOutBloodStones;
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;

    if (state_.forgeTxStage == ForgeTxStage::MATERIALS_DEDUCTED_PENDING_GRANT ||
        state_.forgeTxStage == ForgeTxStage::SWORD_GRANTED_PENDING_FINALIZE) {
        // Materials were already durably deducted -> deterministically finish granting sword
        // (or queue if bag is full) so player NEVER loses materials and NEVER gets duplicates!
        if (bagUsed >= bagMax && !combatSave.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM)) {
            state_.pendingSwordInQueue = true;
            state_.forgeStep = ForgeStep::FORGE_ANIM_COMPLETED;
            state_.forgeTxStage = ForgeTxStage::COMMITTED;
            recomputePhase();
            persistNow();
            res.ok = true;
            res.recoveredFromCrash = true;
            res.queuedToPending = true;
            res.messageVi = "Phục hồi giao dịch rèn kiếm: chuyển vào Thưởng Chờ vì túi đầy.";
            return res;
        }
        const int32_t prevEquipped = combatSave.equippedSwordId;
        if (!combatSave.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM)) {
            trialSys.grantBloodMoonSwordFromPostGame40J(combatSave, true);
        }
        combatSave.equippedSwordId = prevEquipped;
        state_.bloodMoonSwordOwned = true;
        state_.forgedCount = 1;
        state_.pendingSwordInQueue = false;
        state_.forgeStep = ForgeStep::SWORD_GRANTED;
        state_.forgeTxStage = ForgeTxStage::COMMITTED;
        recomputePhase();
        persistNow();
        res.ok = true;
        res.recoveredFromCrash = true;
        res.messageVi = "Đã phục hồi và hoàn tất trao Kiếm Huyết Nguyệt sau sự cố gián đoạn.";
        return res;
    }

    res.ok = true;
    return res;
}

PostGameOpResult PostGameManager::recordWorldSwitch(int32_t fromMapId, int32_t toMapId) {
    (void)fromMapId;
    (void)toMapId;
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;
    state_.worldSwitchCount += 1;
    return persistNow();
}

PostGameOpResult PostGameManager::startNewJourneyIsolated(const std::string& newJourneyId) {
    PostGameOpResult res;
    if (!isPostGameActive()) {
        res.error = PostGameError::FEATURE_DISABLED;
        return res;
    }
    if (recoveryLocked_) {
        res.error = PostGameError::RECOVERY_LOCKED;
        return res;
    }
    if (newJourneyId.empty() || newJourneyId == state_.journeyId) {
        res.error = PostGameError::INVALID_JOURNEY_ID;
        return res;
    }
    // Archive current journey A first
    if (!state_.journeyId.empty()) {
        persistNow();
    }
    // Clean brand-new isolated journey B (zero inheritance from A)
    state_ = PostGameState{};
    state_.journeyId = newJourneyId;
    return persistNow();
}

PostGameOpResult PostGameManager::restoreJourney(const std::string& targetJourneyId) {
    return bindJourney(saveRootDir_, targetJourneyId, recoveryLocked_);
}

PostGameOpResult PostGameManager::persistNow() {
    PostGameOpResult res = checkWritable();
    if (!res.ok) return res;
    if (saveRootDir_.empty()) {
        res.ok = true;
        return res;
    }
    if (!writeFileAtomic(stateFilePathForJourney(state_.journeyId), serializeState(state_))) {
        res.ok = false;
        res.error = PostGameError::IO_ERROR;
        res.messageVi = "Không thể lưu trạng thái hậu truyện.";
        return res;
    }
    res.ok = true;
    return res;
}

PostGameOpResult PostGameManager::reloadFromDisk() {
    if (saveRootDir_.empty() || state_.journeyId.empty()) {
        PostGameOpResult r;
        r.error = PostGameError::INVALID_JOURNEY_ID;
        return r;
    }
    return bindJourney(saveRootDir_, state_.journeyId, recoveryLocked_);
}

} // namespace postgame
} // namespace ns3

extern "C" {

int ns3_postgame_compile_flag_c() {
    return ns3::postgame::isPostGameCompileFlagOn() ? 1 : 0;
}

int ns3_postgame_is_active_c() {
    return ns3::postgame::isPostGameActive() ? 1 : 0;
}

void ns3_postgame_set_override_c(int mode) {
    ns3::postgame::setPostGameRuntimeOverride(mode);
}

const char* ns3_postgame_status_log_c() {
    ns3::postgame::g_status_log_buf = ns3::postgame::getPostGameStatusLog();
    return ns3::postgame::g_status_log_buf.c_str();
}

} // extern "C"
