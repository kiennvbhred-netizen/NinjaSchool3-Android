#include "fg_story_engine.hpp"
#include <cmath>

namespace ns3fg {

namespace {
constexpr const char* kTalismanId = "qst_bua_thanh_tay";
constexpr const char* kNpcToyotomi = "npc_toyotomi_map11";
constexpr const char* kToriiEcho = "torii_echo_map11";
} // namespace

FgStoryEngine::FgStoryEngine(const FgConfig& cfg) : cfg_(cfg) {}

bool FgStoryEngine::grantRewardOnce(FgLinkState& state, const std::string& key, int32_t xu, int32_t exp) {
    if (state.rewardsGrantedKeys.count(key) > 0) return false;
    state.rewardsGrantedKeys.insert(key);
    state.stats.xu += xu;
    state.stats.exp += exp;
    return true;
}

FgActionResult FgStoryEngine::verifyBoundTalisman(const FgLinkState& state) {
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", "journeyId not verified"};
    }
    auto scan = [&](const std::vector<BoundKeyItem>& list, bool& foundValid, std::string& rejectCode) {
        for (const auto& item : list) {
            if (item.itemId != kTalismanId) continue;
            if (item.isBareStringLegacy) {
                rejectCode = "TALISMAN_UNBOUND_BARE_STRING";
                continue;
            }
            if (item.ownerJourneyId.empty()) {
                rejectCode = "TALISMAN_MISSING_OWNER";
                continue;
            }
            if (item.ownerJourneyId != state.journeyId) {
                rejectCode = "TALISMAN_WRONG_OWNER";
                continue;
            }
            if (item.qty >= 1) {
                foundValid = true;
                return;
            }
        }
    };
    bool valid = false;
    std::string rejectCode;
    scan(state.bagItems, valid, rejectCode);
    if (!valid) scan(state.keyItemPocket, valid, rejectCode);
    if (valid) return {true, "TALISMAN_VERIFIED", ""};
    if (!rejectCode.empty()) return {false, rejectCode, "invalid bound talisman"};
    return {false, "MISSING_BUA_THANH_TAY", "talisman not found"};
}

int32_t FgStoryEngine::countValidBoundTalisman(const FgLinkState& state) {
    if (!state.journeyIdVerified || state.journeyId.empty()) return 0;
    int32_t total = 0;
    auto addFrom = [&](const std::vector<BoundKeyItem>& list) {
        for (const auto& item : list) {
            if (item.itemId == kTalismanId && !item.isBareStringLegacy && item.ownerJourneyId == state.journeyId) {
                total += item.qty;
            }
        }
    };
    addFrom(state.bagItems);
    addFrom(state.keyItemPocket);
    return total;
}

bool FgStoryEngine::grantBoundTalismanOnce(FgLinkState& state) {
    if (!state.journeyIdVerified || state.journeyId.empty()) return false;
    if (state.rewardsGrantedKeys.count("rw_link_003_bua_thanh_tay") > 0) return false;
    if (countValidBoundTalisman(state) > 0) return false;

    BoundKeyItem talisman;
    talisman.itemId = kTalismanId;
    talisman.ownerJourneyId = state.journeyId;
    talisman.qty = 1;
    talisman.isBareStringLegacy = false;

    // STORE_IN_KEY_ITEM_POCKET_WITHOUT_BLOCKING_QUEST when bag is full (40/40)
    if (state.bagUsedSlots >= state.bagMaxSlots) {
        state.keyItemPocket.push_back(talisman);
    } else {
        state.bagItems.push_back(talisman);
        state.bagUsedSlots += 1;
    }
    state.rewardsGrantedKeys.insert("rw_link_003_bua_thanh_tay");
    state.setFlag("link_003_talisman_granted", true);
    return true;
}

bool FgStoryEngine::checkMap11AnchorExclusion(int32_t g76_14,
                                              const std::string& requestedAnchorId,
                                              std::string& outResolved,
                                              std::string& outErr) const {
    const std::string expected = (g76_14 == 0) ? kNpcToyotomi : kToriiEcho;
    if (!requestedAnchorId.empty() && requestedAnchorId != expected) {
        outErr = (g76_14 == 0) ? "BLOCKED_TORII_ECHO_INACTIVE_TOYOTOMI_VISIBLE"
                               : "BLOCKED_TOYOTOMI_HIDDEN_BY_G76_14";
        return false;
    }
    outResolved = expected;
    return true;
}

bool FgStoryEngine::isWithinMap14Portal(int32_t x, int32_t y, bool useBackup14) const {
    const int32_t cx = useBackup14 ? cfg_.map14BackupX : cfg_.map14PrimaryX;
    const int32_t cy = useBackup14 ? cfg_.map14BackupY : cfg_.map14PrimaryY;
    const int32_t halfW = cfg_.map14WidthPx / 2;
    return (x >= cx - halfW && x <= cx + halfW) &&
           (y >= cy - cfg_.map14FeetYTolUp && y <= cy + cfg_.map14FeetYTolDown);
}

FgActionResult FgStoryEngine::checkLink001OmenTrigger(FgLinkState& state,
                                                      const FgBaseGameSnapshot& snap,
                                                      bool skipCutscene) {
    if (snap.mapId != 0 && snap.mapId != 3) {
        return {false, "WRONG_MAP_FOR_OMEN", ""};
    }
    if (!cfg_.isG62AllowedFor("LINK_001", snap.g62)) {
        return {false, "G62_NOT_ELIGIBLE:" + std::to_string(snap.g62), ""};
    }
    if (state.getFlag("link_001_omen_seen")) {
        return {false, "OMEN_ALREADY_SEEN", ""};
    }
    state.activeCutscene = FgCutsceneId::CS_LINK_001;
    state.setFlag("link_001_omen_seen", true);
    if (state.portalSealState == PortalSealState::LOCKED) {
        state.portalSealState = PortalSealState::CLUE_DETECTED;
    }
    if (skipCutscene) {
        completeOrSkipCutscene(state, FgCutsceneId::CS_LINK_001, true);
    }
    return {true, "LINK_001_OMEN_TRIGGERED", ""};
}

FgActionResult FgStoryEngine::interactMap11Anchor(FgLinkState& state,
                                                  const FgBaseGameSnapshot& snap,
                                                  const std::string& requestedAnchorId,
                                                  bool skipCutscene) {
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", ""};
    }
    if (snap.mapId != 11) {
        return {false, "NOT_AT_MAP_11", ""};
    }
    std::string resolved, exclErr;
    if (!checkMap11AnchorExclusion(snap.g76_14, requestedAnchorId, resolved, exclErr)) {
        return {false, exclErr, ""};
    }

    // Strictly ONE milestone per normal interaction!
    if (state.completedLinkQuests.count("LINK_001") == 0) {
        if (!cfg_.isG62AllowedFor("LINK_001", snap.g62)) {
            return {false, "G62_NOT_ELIGIBLE:" + std::to_string(snap.g62), ""};
        }
        state.setFlag("link_001_omen_seen", true);
        state.setFlag("link_001_completed", true);
        state.completedLinkQuests.insert("LINK_001");
        if (state.portalSealState == PortalSealState::LOCKED) {
            state.portalSealState = PortalSealState::CLUE_DETECTED;
        }
        grantRewardOnce(state, "rw_link_001", 200, 120);
        return {true, "PROGRESSED_SINGLE_VIA:" + resolved, "LINK_001"};
    }

    if (state.completedLinkQuests.count("LINK_002") == 0) {
        if (!cfg_.isG62AllowedFor("LINK_002", snap.g62)) {
            return {false, "G62_NOT_ELIGIBLE:" + std::to_string(snap.g62), ""};
        }
        state.setFlag("link_002_book_secret", true);
        state.setFlag("link_002_completed", true);
        state.completedLinkQuests.insert("LINK_002");
        if (static_cast<int32_t>(state.portalSealState) < static_cast<int32_t>(PortalSealState::SEAL_RECOGNIZED)) {
            state.portalSealState = PortalSealState::SEAL_RECOGNIZED;
        }
        grantRewardOnce(state, "rw_link_002", 300, 180);
        return {true, "PROGRESSED_SINGLE_VIA:" + resolved, "LINK_002"};
    }

    if (state.completedLinkQuests.count("LINK_003") == 0) {
        if (!cfg_.isG62AllowedFor("LINK_003", snap.g62)) {
            return {false, "G62_NOT_ELIGIBLE:" + std::to_string(snap.g62), ""};
        }
        // IMPORTANT: NEVER consume Phoenix Feather (hasPhoenixFeather stays intact)
        // and NEVER grant 4.0D skills/swords.
        state.activeCutscene = FgCutsceneId::CS_LINK_003;
        state.setFlag("link_003_completed", true);
        state.completedLinkQuests.insert("LINK_003");
        grantBoundTalismanOnce(state);
        grantRewardOnce(state, "rw_link_003", 400, 250);
        if (skipCutscene) {
            completeOrSkipCutscene(state, FgCutsceneId::CS_LINK_003, true);
        }
        return {true, "PROGRESSED_SINGLE_VIA:" + resolved, "LINK_003"};
    }

    if (state.completedLinkQuests.count("LINK_004") > 0 && !state.getFlag("link_005_toyotomi_briefed")) {
        state.setFlag("link_005_toyotomi_briefed", true);
        return {true, "PROGRESSED_SINGLE_VIA:" + resolved, "LINK_005_S1"};
    }

    return {false, "NO_ELIGIBLE_LINK_STEP", resolved};
}

FgActionResult FgStoryEngine::interactMap11OldSaveCatchup(FgLinkState& state,
                                                          const FgBaseGameSnapshot& snap,
                                                          const std::string& requestedAnchorId,
                                                          bool skipCutscene) {
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", ""};
    }
    if (snap.mapId != 11) {
        return {false, "NOT_AT_MAP_11", ""};
    }
    std::string resolved, exclErr;
    if (!checkMap11AnchorExclusion(snap.g76_14, requestedAnchorId, resolved, exclErr)) {
        return {false, exclErr, ""};
    }
    // Require verifiable old-save milestone evidence (G[62] in {9,10} or verified Mumutaro victory)
    const bool hasEvidence = (snap.g62 == 9 || snap.g62 == 10 || (state.mumutaroVictoryVerified && state.baseGameCompleted));
    if (!hasEvidence) {
        return {false, "CATCHUP_REQUIRES_MILESTONE_EVIDENCE", ""};
    }

    int32_t caughtUp = 0;
    if (state.completedLinkQuests.count("LINK_001") == 0 && cfg_.isG62AllowedFor("LINK_001", snap.g62)) {
        state.setFlag("link_001_omen_seen", true);
        state.setFlag("link_001_completed", true);
        state.completedLinkQuests.insert("LINK_001");
        if (state.portalSealState == PortalSealState::LOCKED) state.portalSealState = PortalSealState::CLUE_DETECTED;
        grantRewardOnce(state, "rw_link_001", 200, 120);
        ++caughtUp;
    }
    if (state.completedLinkQuests.count("LINK_002") == 0 && cfg_.isG62AllowedFor("LINK_002", snap.g62)) {
        state.setFlag("link_002_book_secret", true);
        state.setFlag("link_002_completed", true);
        state.completedLinkQuests.insert("LINK_002");
        if (static_cast<int32_t>(state.portalSealState) < static_cast<int32_t>(PortalSealState::SEAL_RECOGNIZED)) {
            state.portalSealState = PortalSealState::SEAL_RECOGNIZED;
        }
        grantRewardOnce(state, "rw_link_002", 300, 180);
        ++caughtUp;
    }
    if (state.completedLinkQuests.count("LINK_003") == 0 && cfg_.isG62AllowedFor("LINK_003", snap.g62)) {
        state.activeCutscene = FgCutsceneId::CS_LINK_003;
        state.setFlag("link_003_completed", true);
        state.completedLinkQuests.insert("LINK_003");
        grantBoundTalismanOnce(state);
        grantRewardOnce(state, "rw_link_003", 400, 250);
        if (skipCutscene) completeOrSkipCutscene(state, FgCutsceneId::CS_LINK_003, true);
        ++caughtUp;
    }
    if (state.completedLinkQuests.count("LINK_004") > 0 && !state.getFlag("link_005_toyotomi_briefed")) {
        state.setFlag("link_005_toyotomi_briefed", true);
        ++caughtUp;
    }
    if (caughtUp == 0) {
        return {false, "CATCHUP_NOTHING_PENDING", resolved};
    }
    return {true, "CATCHUP_OK_VIA:" + resolved, std::to_string(caughtUp)};
}

FgActionResult FgStoryEngine::triggerLink004PostMumutaro(FgLinkState& state,
                                                         const FgBaseGameSnapshot& snap,
                                                         const FgStorageAdapter* adapter,
                                                         bool skipCutscene) {
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", ""};
    }
    if (snap.bossMumutaroAlive) {
        return {false, "BLOCKED_BOSS_MUMUTARO_ALIVE", ""};
    }
    // BUG-40FG-07: MUST read allowedG62 for LINK_004 from JSON config (never hardcode g62 != 10)
    if (!cfg_.isG62AllowedFor("LINK_004", snap.g62)) {
        return {false, "G62_NOT_ELIGIBLE:" + std::to_string(snap.g62), ""};
    }

    bool b3Verified = state.mumutaroVictoryVerified && state.baseGameCompleted;
    if (adapter != nullptr) {
        auto b3State = adapter->queryB3PostMumutaro(state.journeyId, false);
        if (b3State.found && !b3State.rejectedDifferentJourney &&
            b3State.mumutaroDefeated && b3State.baseGameCompleted) {
            state.mumutaroVictoryVerified = true;
            state.baseGameCompleted = true;
            b3Verified = true;
        }
    }
    if (!b3Verified) {
        return {false, "BLOCKED_MISSING_B3_MUMUTARO_PROOF", ""};
    }
    if (state.completedLinkQuests.count("LINK_004") > 0) {
        return {false, "LINK_004_ALREADY_COMPLETED", ""};
    }

    // Play post-Mumutaro seal collapse cutscene (earth shake, crimson sky, wolf howl, dark aura).
    // NEVER deletes save, NEVER respawns boss, NEVER auto-warps to Map 101!
    state.activeCutscene = FgCutsceneId::CS_LINK_004;
    state.setFlag("link_004_seal_broken", true);
    state.setFlag("link_004_completed", true);
    state.completedLinkQuests.insert("LINK_004");
    if (static_cast<int32_t>(state.portalSealState) < static_cast<int32_t>(PortalSealState::CRACKED)) {
        state.portalSealState = PortalSealState::CRACKED;
    }
    grantRewardOnce(state, "rw_link_004", 500, 350);
    if (skipCutscene) {
        completeOrSkipCutscene(state, FgCutsceneId::CS_LINK_004, true);
    }
    return {true, "LINK_004_SEAL_COLLAPSE_TRIGGERED", "NO_AUTO_WARP"};
}

FgActionResult FgStoryEngine::performMap14OpeningRitual(FgLinkState& state,
                                                        const FgBaseGameSnapshot& snap,
                                                        bool useBackup14,
                                                        bool skipCutscene) {
    if (!state.journeyIdVerified || state.journeyId.empty()) {
        return {false, "BLOCKED_UNVERIFIED_JOURNEY", ""};
    }
    if (snap.mapId != 14) {
        return {false, "NOT_AT_MAP_14", ""};
    }
    if (snap.bossMumutaroAlive) {
        return {false, "BLOCKED_BOSS_MUMUTARO_ALIVE", ""};
    }
    if (!state.mumutaroVictoryVerified || !state.baseGameCompleted) {
        return {false, "BLOCKED_MISSING_B3_MUMUTARO_PROOF", ""};
    }
    if (state.completedLinkQuests.count("LINK_004") == 0) {
        return {false, "BLOCKED_LINK_004_NOT_DONE", ""};
    }
    if (!state.getFlag("link_005_toyotomi_briefed")) {
        return {false, "BLOCKED_LINK_005_NOT_BRIEFED", ""};
    }
    if (!isWithinMap14Portal(snap.heroX, snap.heroY, useBackup14)) {
        return {false, "OUT_OF_PORTAL_HITBOX", ""};
    }
    auto talismanCheck = verifyBoundTalisman(state);
    if (!talismanCheck.ok) {
        return talismanCheck;
    }
    if (state.portalSealState == PortalSealState::OPEN_PERMANENT && state.getFlag("ouniPortalOpened")) {
        return {false, "PORTAL_ALREADY_OPEN_PERMANENT", ""};
    }

    state.activeCutscene = FgCutsceneId::CS_LINK_005;
    state.portalSealState = PortalSealState::OPEN_PERMANENT;
    state.setFlag("ouniPortalOpened", true);
    state.setFlag("link_005_completed", true);
    state.completedLinkQuests.insert("LINK_005");
    grantRewardOnce(state, "rw_link_005", 600, 400);
    if (skipCutscene) {
        completeOrSkipCutscene(state, FgCutsceneId::CS_LINK_005, true);
    }
    return {true, "PORTAL_OPENED_PERMANENT", "PLAYER_CHOOSES_WHEN_TO_ENTER"};
}

FgActionResult FgStoryEngine::completeOrSkipCutscene(FgLinkState& state, FgCutsceneId csId, bool skipped) {
    switch (csId) {
        case FgCutsceneId::CS_LINK_001:
            state.setFlag("link_001_omen_seen", true);
            break;
        case FgCutsceneId::CS_LINK_003:
            grantBoundTalismanOnce(state);
            state.setFlag("link_003_completed", true);
            break;
        case FgCutsceneId::CS_LINK_004:
            state.setFlag("link_004_seal_broken", true);
            state.setFlag("link_004_completed", true);
            break;
        case FgCutsceneId::CS_LINK_005:
            state.setFlag("ouniPortalOpened", true);
            state.setFlag("link_005_completed", true);
            state.portalSealState = PortalSealState::OPEN_PERMANENT;
            break;
        default:
            return {false, "NO_ACTIVE_CUTSCENE", ""};
    }
    if (state.activeCutscene == csId) {
        state.activeCutscene = FgCutsceneId::NONE;
    }
    return {true, skipped ? "CUTSCENE_SKIPPED_FLAGS_APPLIED" : "CUTSCENE_COMPLETED", fgCutsceneIdToString(csId)};
}

FgActionResult FgStoryEngine::onMap101PrologueCs00(FgLinkState& state, bool skipped) {
    if (state.world != WorldKind::EXPANSION_HD || state.mapId != 101) {
        return {false, "NOT_AT_MAP_101", ""};
    }
    if (!state.getFlag("link_006_entered_101")) {
        return {false, "LINK_006_NOT_ENTERED_101", ""};
    }
    if (state.getFlag("story_met_moc_su")) {
        return {true, "EXISTING_HD_PROLOGUE_PRESERVED", ""};
    }
    state.setFlag("cs_00_seen", true);
    state.setFlag("cs_00_skipped", skipped);
    return {true, skipped ? "CS_00_SKIPPED" : "CS_00_DONE", ""};
}

FgActionResult FgStoryEngine::onMap101CrossToriiCs01(FgLinkState& state, int32_t heroX, int32_t heroY, bool skipped) {
    if (state.world != WorldKind::EXPANSION_HD || state.mapId != 101) {
        return {false, "NOT_AT_MAP_101", ""};
    }
    if (std::abs(heroX - cfg_.map101ToriiX) > 36 || std::abs(heroY - cfg_.map101ToriiY) > 28) {
        return {false, "NOT_AT_TORII_220_192", ""};
    }
    if (state.getFlag("story_met_moc_su")) {
        return {true, "EXISTING_HD_TORII_PRESERVED", ""};
    }
    state.setFlag("cs_01_seen", true);
    state.setFlag("cs_01_skipped", skipped);
    state.setFlag("story_intro_seen", true);
    return {true, skipped ? "CS_01_SKIPPED" : "CS_01_DONE", ""};
}

FgActionResult FgStoryEngine::onMap101TalkLaoMocSu(FgLinkState& state, int32_t heroX, int32_t heroY) {
    if (state.world != WorldKind::EXPANSION_HD || state.mapId != 101) {
        return {false, "NOT_AT_MAP_101", ""};
    }
    if (std::abs(heroX - cfg_.map101LaoMocSuX) > 40 || std::abs(heroY - cfg_.map101LaoMocSuY) > 28) {
        return {false, "NOT_AT_LAO_MOC_SU_330_192", ""};
    }
    if (!state.getFlag("link_006_entered_101")) {
        return {false, "LINK_006_NOT_ENTERED_101", ""};
    }
    if (state.getFlag("story_met_moc_su")) {
        state.setFlag("link_006_completed", true);
        state.completedLinkQuests.insert("LINK_006");
        grantRewardOnce(state, "rw_link_006", 500, 300);
        return {true, "LINK_006_HANDOFF_PRESERVED_EXISTING_HD", ""};
    }
    if (!state.getFlag("cs_01_seen")) {
        return {false, "REQUIRE_CS_01_TORII_FIRST", ""};
    }

    state.setFlag("story_met_moc_su", true);
    state.setFlag("link_006_completed", true);
    state.completedLinkQuests.insert("LINK_006");
    // Hand off cleanly to existing quests_36c.json flow (MQ_001 completed on meeting Lao Moc Su, MQ_002 ready/accepted)
    state.completedHdQuests.insert("MQ_001");
    grantRewardOnce(state, "rw_link_006", 500, 300);
    return {true, "LINK_006_COMPLETED_HANDOFF_TO_HD", "MQ_001_HANDED_OFF"};
}

} // namespace ns3fg
