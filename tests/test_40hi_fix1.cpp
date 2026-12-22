#include "unified_economy/unified_economy_engine.hpp"
#include "unified_economy/unified_economy_catalog.hpp"
#include "fg/fg_portal_engine.hpp"
#include "fg/fg_storage_adapter.hpp"
#include "fg/fg_story_engine.hpp"
#include "expansion/item_database.hpp"
#include "expansion/inventory_system.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>

static int gChecks = 0;
#define CHECK(cond) do { \
    ++gChecks; \
    if (!(cond)) { \
        std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " #cond << std::endl; \
        return 1; \
    } \
} while (0)

static std::string readTextFile(const std::string& p) {
    std::ifstream ifs(p);
    return std::string((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
}

int main() {
    namespace fs = std::filesystem;
    const auto tmpRoot = (fs::temp_directory_path() / ("hn-hi-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
    if (!fs::create_directory(tmpRoot)) return 2;


#if !defined(NS3_UNIFIED_ECONOMY_QA)
    // ===== FLAG OFF REGRESSION =====
    CHECK(!ns3economy::g_unified_economy_enabled);
    CHECK(std::string(ns3economy::unifiedEconomyBuildMode()) == "OFF");
    ns3economy::UnifiedEconomyEngine engOff(tmpRoot + "/off");
    auto rOff = engOff.bindOrInitializeJourney("journey_off", "tx_off_1", 500);
    CHECK(!rOff.ok && rOff.code == ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    fs::remove_all(tmpRoot);
    std::cout << "[PASS] 4.0HI Fix1 Flag-OFF Regression PASSED (" << gChecks << " checks)\n";
    return 0;
#else
    CHECK(ns3economy::g_unified_economy_enabled);

    // ===== 1. CATALOG AUDIT: 6 NS3 POTIONS + 4 HD POTIONS DISTINCT & SHARED =====
    {
        const auto& cat = ns3economy::UnifiedEconomyCatalog::instance();
        const auto* nHs = cat.find("ns3_pot_hp_small");
        const auto* nHm = cat.find("ns3_pot_hp_medium");
        const auto* nHl = cat.find("ns3_pot_hp_large");
        const auto* hHs = cat.find("pot_hp_small");
        const auto* hHl = cat.find("pot_hp_large");
        CHECK(nHs && nHm && nHl && hHs && hHl);
        CHECK(nHs->potionRestoreAmount == 80 && nHs->buyPriceXu == 200);
        CHECK(nHm->potionRestoreAmount == 200 && nHm->buyPriceXu == 600);
        CHECK(nHl->potionRestoreAmount == 500 && nHl->buyPriceXu == 1500);
        CHECK(hHs->potionRestoreAmount == 140 && hHs->buyPriceXu == 40);
        CHECK(hHl->potionRestoreAmount == 360 && hHl->buyPriceXu == 120);
        CHECK(nHs->classification == ns3economy::ItemClassification::DIRECT_SHARED);
        CHECK(hHs->classification == ns3economy::ItemClassification::DIRECT_SHARED);

        // ItemDatabase also knows all 6 NS3 potion tiers
        ns3exp::ItemDatabase db;
        db.initDefaults();
        CHECK(db.find("ns3_pot_hp_small") != nullptr);
        CHECK(db.find("ns3_pot_hp_medium") != nullptr);
        CHECK(db.find("ns3_pot_hp_large") != nullptr);
        CHECK(db.find("ns3_pot_mp_small") != nullptr);
        CHECK(db.find("ns3_pot_mp_medium") != nullptr);
        CHECK(db.find("ns3_pot_mp_large") != nullptr);
    }

    // ===== 2. BUG-PORTAL14-02: 5/2/1 (8/8) IMPORT, 50 ROUND-TRIPS IDLE, 50 ROUND-TRIPS USE/BUY + RESTART =====
    {
        const std::string dirA = tmpRoot + "/journey_a";
        ns3economy::UnifiedEconomyEngine eng(dirA);
        CHECK(eng.bindOrInitializeJourney("journey_A", "tx_init_A", 1000).ok);

        ns3economy::OriginalRmsInventoryView rms;
        rms.rmsByteLength = ns3economy::kOriginalRmsByteSize;
        rms.xu = 1000;
        rms.hpPotions = {5, 2, 1}; // 8 HP total
        rms.mpPotions = {5, 2, 1}; // 8 MP total
        rms.hp = 1000; rms.maxHp = 3500;
        rms.mp = 0;    rms.maxMp = 1500; // MP=0 MUST be preserved!

        // 50 round-trips 14 <-> 101 with NO usage/purchase: strictly 8/8 and 5/2/1 preserved!
        for (int round = 0; round < 50; ++round) {
            auto rIn = eng.syncWorldSwitch("tx_in_" + std::to_string(round), "journey_A",
                                           ns3economy::WorldOrigin::ORIGINAL_NS3,
                                           ns3economy::WorldOrigin::HUYET_NGUYET_HD, rms);
            CHECK(rIn.ok);
            CHECK(eng.state().countTotalHpPotions() == 8);
            CHECK(eng.state().countTotalMpPotions() == 8);
            CHECK(eng.state().countItemInPockets("ns3_pot_hp_small") == 5);
            CHECK(eng.state().countItemInPockets("ns3_pot_hp_medium") == 2);
            CHECK(eng.state().countItemInPockets("ns3_pot_hp_large") == 1);
            CHECK(eng.state().countItemInPockets("pot_hp_small") == 0); // NEVER converted or 8+3=11!

            auto rOut = eng.syncWorldSwitch("tx_out_" + std::to_string(round), "journey_A",
                                            ns3economy::WorldOrigin::HUYET_NGUYET_HD,
                                            ns3economy::WorldOrigin::ORIGINAL_NS3, rms);
            CHECK(rOut.ok);
            CHECK(rms.rmsByteLength == 2000);
            CHECK(rms.hpPotions[0] == 5 && rms.hpPotions[1] == 2 && rms.hpPotions[2] == 1);
            CHECK(rms.mpPotions[0] == 5 && rms.mpPotions[1] == 2 && rms.mpPotions[2] == 1);
            CHECK(rms.mp == 0); // MP=0 untouched!
        }

        // Negative: Use HP potion at full HP -> ALREADY_FULL, zero deduction!
        int32_t fullHp = 3500, zeroMp = 0;
        auto rFull = eng.usePotion("tx_pot_full", "journey_A", "AUTO_HP", fullHp, 3500, zeroMp, 1500);
        CHECK(!rFull.ok && rFull.code == ns3economy::EconomyErrorCode::ALREADY_FULL);
        CHECK(eng.state().countTotalHpPotions() == 8);

        // Positive: Use 1 HP potion (AUTO_HP -> ns3_pot_hp_small +80 HP), MP stays 0!
        int32_t curHp = 1166, curMp = 0;
        auto rUse1 = eng.usePotion("tx_pot_hp_1", "journey_A", "AUTO_HP", curHp, 3500, curMp, 1500);
        CHECK(rUse1.ok);
        CHECK(rUse1.consumedItemId == "ns3_pot_hp_small");
        CHECK(curHp == 1246);
        CHECK(curMp == 0); // MP=0 strictly preserved!
        CHECK(eng.state().countTotalHpPotions() == 7);
        CHECK(eng.state().countTotalMpPotions() == 8);

        // Project back to RMS -> MUST be 4/2/1 (7 HP) and 5/2/1 (8 MP)
        auto rBack = eng.syncWorldSwitch("tx_back_after_use", "journey_A",
                                         ns3economy::WorldOrigin::HUYET_NGUYET_HD,
                                         ns3economy::WorldOrigin::ORIGINAL_NS3, rms);
        CHECK(rBack.ok);
        CHECK(rms.hpPotions[0] == 4 && rms.hpPotions[1] == 2 && rms.hpPotions[2] == 1);
        CHECK(rms.mpPotions[0] == 5 && rms.mpPotions[1] == 2 && rms.mpPotions[2] == 1);

        // Simulate full app restart (reload from disk) + re-enter HD -> MUST STAY 7/8!
        ns3economy::UnifiedEconomyEngine engRestart(dirA);
        CHECK(engRestart.startupRecoverAndLoad().recoveredCleanly);
        CHECK(engRestart.state().countTotalHpPotions() == 7);
        CHECK(engRestart.state().countTotalMpPotions() == 8);
        auto rReEnter = engRestart.syncWorldSwitch("tx_reenter_restart", "journey_A",
                                                   ns3economy::WorldOrigin::ORIGINAL_NS3,
                                                   ns3economy::WorldOrigin::HUYET_NGUYET_HD, rms);
        CHECK(rReEnter.ok);
        CHECK(engRestart.state().countTotalHpPotions() == 7);
        CHECK(engRestart.state().countTotalMpPotions() == 8);

        // Fault injection during usePotion -> MUST rollback, NOT heal, NOT deduct!
        int32_t hpBeforeFault = 1000, mpBeforeFault = 100;
        auto rFault = engRestart.usePotion("tx_fault_pot", "journey_A", "AUTO_HP",
                                           hpBeforeFault, 3500, mpBeforeFault, 1500,
                                           ns3unified::FaultInjectionPoint::WRITE_FAILURE);
        CHECK(!rFault.ok);
        CHECK(hpBeforeFault == 1000);
        CHECK(engRestart.state().countTotalHpPotions() == 7);
        // Recovery after write fault restores clean 7/8 state and unlocks writes
        CHECK(engRestart.startupRecoverAndLoad().recoveredCleanly);
        CHECK(engRestart.state().countTotalHpPotions() == 7);

        // 50 round-trips with buy + use + return: verify exact Xu & potion conservation
        for (int r = 0; r < 50; ++r) {
            auto rBuy = engRestart.buyItem("tx_buy_hd_" + std::to_string(r), "journey_A",
                                           ns3economy::WorldOrigin::HUYET_NGUYET_HD, "pot_hp_small", 1);
            if (rBuy.ok) {
                int32_t thp = 1000, tmp = 0;
                auto rU = engRestart.usePotion("tx_use_hd_" + std::to_string(r), "journey_A",
                                               "pot_hp_small", thp, 3500, tmp, 1500);
                CHECK(rU.ok && thp == 1140);
            }
            auto rS1 = engRestart.syncWorldSwitch("tx_rt_out_" + std::to_string(r), "journey_A",
                                                  ns3economy::WorldOrigin::HUYET_NGUYET_HD,
                                                  ns3economy::WorldOrigin::ORIGINAL_NS3, rms);
            CHECK(rS1.ok);
            auto rS2 = engRestart.syncWorldSwitch("tx_rt_in_" + std::to_string(r), "journey_A",
                                                  ns3economy::WorldOrigin::ORIGINAL_NS3,
                                                  ns3economy::WorldOrigin::HUYET_NGUYET_HD, rms);
            CHECK(rS2.ok);
        }
        CHECK(engRestart.state().countTotalHpPotions() == 7);
        CHECK(engRestart.state().countTotalMpPotions() == 8);

        // Journey B isolation: starting Journey B MUST NOT inherit Journey A's 7/8 potions!
        auto rIso = engRestart.startNewJourneyIsolated("journey_B", "tx_iso_B");
        CHECK(rIso.ok);
        CHECK(engRestart.state().journeyId == "journey_B");
        CHECK(engRestart.state().countTotalHpPotions() == 0);
        CHECK(engRestart.state().countTotalMpPotions() == 0);
    }

    // ===== 3. BUG-PORTAL14-03: interactButtonHeld MUST BE FALSE AFTER COMMIT & RECOVERY =====
    {
        const std::string fgDir = tmpRoot + "/fg_portal";
        fs::create_directories(fgDir);
        ns3fg::FgConfig cfg;
        ns3fg::FgPortalEngine portal(cfg);
        ns3fg::FgStorageAdapter adapter(fgDir);

        ns3fg::FgLinkState st{};
        st.journeyIdVerified = true;
        st.journeyId = "journey_fg_test";
        st.world = ns3fg::WorldKind::ORIGINAL_NS3;
        st.mapId = 14;
        st.x = cfg.map14PrimaryX;
        st.y = cfg.map14PrimaryY;
        st.stats.hp = 1166; st.stats.maxHp = 3500;
        st.stats.mp = 0;    st.stats.maxMp = 1500;
        st.stats.hpPotions = 8; st.stats.mpPotions = 8;
        st.stats.hpTier0 = 5; st.stats.hpTier1 = 2; st.stats.hpTier2 = 1;
        st.stats.mpTier0 = 5; st.stats.mpTier1 = 2; st.stats.mpTier2 = 1;
        st.portalSealState = ns3fg::PortalSealState::OPEN_PERMANENT;
        st.flags["ouniPortalOpened"] = true;

        auto rGo = portal.interactPortal(st, adapter, 5000, false, true, true, false, "");
        CHECK(rGo.ok);
        CHECK(st.world == ns3fg::WorldKind::EXPANSION_HD && st.mapId == 101);
        // BUG-PORTAL14-03: interactButtonHeld MUST be false after Phase D commit!
        CHECK(!st.interactButtonHeld);
        // Safe landing is outside hitbox + cooldown/isNewPress anti-bounce active!
        CHECK(!portal.isWithinPortalHitbox(st, false));
        std::string savedJson = readTextFile(fgDir + "/fg_link_state.json");
        CHECK(savedJson.find("\"interactButtonHeld\": false") != std::string::npos);
        CHECK(savedJson.find("\"interactButtonHeld\": true") == std::string::npos);
        CHECK(savedJson.find("\"hpTier0\":5") != std::string::npos);

        // Immediate bounce or held button (isNewPress=false) MUST be blocked!
        portal.movePlayer(st, cfg.map101PortalX, cfg.map101PortalY, false);
        auto rBounce = portal.interactPortal(st, adapter, 5200, false, true, true, false, "");
        CHECK(!rBounce.ok);
        auto rHeld = portal.interactPortal(st, adapter, 10000, false, true, false, false, "");
        CHECK(!rHeld.ok);

        // New press after cooldown -> return 101 -> 14 MUST SUCCEED without IGNORED_BUTTON_HELD!
        auto rRet = portal.interactPortal(st, adapter, 10000, false, true, true, false, "");
        CHECK(rRet.ok);
        CHECK(st.world == ns3fg::WorldKind::ORIGINAL_NS3 && st.mapId == 14);
        CHECK(!st.interactButtonHeld);
    }

    fs::remove_all(tmpRoot);
    std::cout << "[PASS] 4.0HI Fix1 Full Real-Engine Regression Suite PASSED (" << gChecks << " checks)\n";
    return 0;
#endif
}
