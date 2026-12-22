#pragma once

#include "fg_storage_adapter.hpp"
#include "fg_types.hpp"
#include <string>

namespace ns3fg {

class FgStoryEngine {
public:
    explicit FgStoryEngine(const FgConfig& cfg);

    void setConfig(const FgConfig& cfg) { cfg_ = cfg; }
    const FgConfig& config() const { return cfg_; }

    // Bound key item helpers (BUG-40FG-06)
    static FgActionResult verifyBoundTalisman(const FgLinkState& state);
    static int32_t countValidBoundTalisman(const FgLinkState& state);
    static bool grantBoundTalismanOnce(FgLinkState& state);

    // LINK_001 omen trigger on Map 0 or Map 3 after saving Khoi (G[62] in allowedG62, rejecting 11 & 12)
    FgActionResult checkLink001OmenTrigger(FgLinkState& state,
                                           const FgBaseGameSnapshot& snap,
                                           bool skipCutscene = false);

    // Map 11 Toyotomi / Torii Echo interaction:
    // - Mutually exclusive: G[76][14] == 0 -> ONLY npc_toyotomi_map11 (696,336); G[76][14] != 0 -> ONLY torii_echo_map11 (688,336)
    // - Advances AT MOST ONE milestone per normal interaction (LINK_001 -> LINK_002 -> LINK_003 -> LINK_005_S1)
    FgActionResult interactMap11Anchor(FgLinkState& state,
                                       const FgBaseGameSnapshot& snap,
                                       const std::string& requestedAnchorId,
                                       bool skipCutscene = false);

    // Dedicated old-save catch-up flow (requires valid milestone evidence G[62] in {9,10} or verified post-Mumutaro)
    FgActionResult interactMap11OldSaveCatchup(FgLinkState& state,
                                               const FgBaseGameSnapshot& snap,
                                               const std::string& requestedAnchorId,
                                               bool skipCutscene = false);

    // LINK_004 post-Mumutaro seal collapse event (reads allowedG62 from JSON, requires B3 verified victory & !bossAlive)
    // Never deletes save, never respawns boss, never auto-warps to Map 101.
    FgActionResult triggerLink004PostMumutaro(FgLinkState& state,
                                              const FgBaseGameSnapshot& snap,
                                              const FgStorageAdapter* adapter = nullptr,
                                              bool skipCutscene = false);

    // LINK_005 opening ritual at Map 14 using bound qst_bua_thanh_tay (never auto-warps)
    FgActionResult performMap14OpeningRitual(FgLinkState& state,
                                             const FgBaseGameSnapshot& snap,
                                             bool useBackup14 = false,
                                             bool skipCutscene = false);

    // Cutscene completion/skip handler (ensures all onSkipFlags set cleanly without softlock)
    FgActionResult completeOrSkipCutscene(FgLinkState& state, FgCutsceneId csId, bool skipped);

    // LINK_006 real gameplay handoff on Map 101 (never auto-completes MQ_001/MQ_002 at spawn x=116!)
    FgActionResult onMap101PrologueCs00(FgLinkState& state, bool skipped = false);
    FgActionResult onMap101CrossToriiCs01(FgLinkState& state, int32_t heroX, int32_t heroY, bool skipped = false);
    FgActionResult onMap101TalkLaoMocSu(FgLinkState& state, int32_t heroX, int32_t heroY);

private:
    bool grantRewardOnce(FgLinkState& state, const std::string& key, int32_t xu, int32_t exp);
    bool checkMap11AnchorExclusion(int32_t g76_14, const std::string& requestedAnchorId, std::string& outResolved, std::string& outErr) const;
    bool isWithinMap14Portal(int32_t x, int32_t y, bool useBackup14) const;

    FgConfig cfg_;
};

} // namespace ns3fg
