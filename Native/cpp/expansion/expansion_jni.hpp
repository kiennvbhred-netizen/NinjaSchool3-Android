#pragma once

#include "expansion_engine.hpp"
#include <atomic>
#include <string>

namespace ns3exp {

// True while the player is inside the Expansion world; pauses base J2ME tick().
extern std::atomic<bool> g_expansion_active;

// Thread-safe read-only snapshot captured from base game G[] in both Classic & HD modes.
void updateBaseHeroSnapshot(
    int32_t level, int32_t hp, int32_t maxHp, int32_t mp, int32_t maxMp,
    int32_t exp, int32_t money, int32_t weaponIdx, int32_t hpPot, int32_t mpPot, int32_t mapId);

HeroSnapshot readBaseHeroSnapshot();

// 4.0BK Fix1 (BUG-40BK-01): Live 4.0J forge resource snapshot & atomic delta hooks
struct LiveForgeResourceSnapshot {
    int64_t xu = 0;
    int32_t bloodStones = 0;
    int32_t bagUsed = 0;
    int32_t bagMax = 40;
    bool hasKazumaAmulet = false;
    bool wolfDefeated = false;
    bool map110Discovered = false;
};
LiveForgeResourceSnapshot getLiveForgeResourceSnapshot();
bool applyLiveForgeMaterialDeltaHook(int64_t newXu, int32_t bloodStonesConsumed);

// 4.0BK Fix1 (BUG-40BK-03): Live 4.0K difficulty guard snapshot (enforced even if UI bypassed)
struct LiveDifficultyGuardSnapshot {
    bool expansionActive = false;
    bool inCombat = false;
    bool inBossFight = false;
    bool worldTransitioning = false;
    bool inCutsceneOrQte = false;
    bool heroDead = false;
    int32_t currentMapId = 100;
};
LiveDifficultyGuardSnapshot getLiveDifficultyGuardSnapshot();

// 4.0BK Fix1 (BUG-40BK-02): Live ExpansionEngine shop offer/bag precheck & verified apply
bool previewLiveShopOfferHook(const std::string& itemId, int32_t& outPrice, int32_t& outQty, std::string& outReason);
bool canAcceptLiveShopItemHook(const std::string& itemId, int32_t qty, std::string& outReason);
ShopBuyResult applyVerifiedLiveShopPurchaseHook(const std::string& itemId, int32_t qty, int32_t pricePaid, int64_t authoritativeNewXu);

} // namespace ns3exp
