#include "sword_trial_system.hpp"
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
#include "../difficulty/difficulty_adapter.hpp"
#endif
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>

namespace ns3 {
namespace swords {

SwordTrialSystem::SwordTrialSystem() {
    swords_ = {
        {combat::SwordId::KATANA, "weapon_katana", "Kiếm Katana", combat::ElementType::NONE, "#D8DEE9", 24, 5, 1.00f,
         "Cân bằng, phá Trụ Ấn Phong ở Đấu trường 201", "expansion/cde/swords/sword_0_katana.png"},
        {combat::SwordId::PHONG_KIEM, "weapon_phong_kiem", "Phong Kiếm", combat::ElementType::WIND, "#34D399", 30, 8, 1.12f,
         "Cơ động +12% tốc chạy, phá Tường Tuyết & Khiên Bão Tuyết ở 202", "expansion/cde/swords/sword_1_wind.png"},
        {combat::SwordId::HAN_BANG_KIEM, "weapon_han_bang_kiem", "Hàn Băng Kiếm", combat::ElementType::ICE, "#38BDF8", 34, 8, 1.00f,
         "Khống chế làm chậm, làm nguội dung nham & dập Quá Nhiệt ở 203", "expansion/cde/swords/sword_2_ice.png"},
        {combat::SwordId::HOA_LONG_KIEM, "weapon_hoa_long_kiem", "Hỏa Long Kiếm", combat::ElementType::FIRE, "#FB923C", 38, 10, 1.00f,
         "Thiêu đốt DoT theo thời gian, đốt Cổng Rễ Khô ở 204 (tách biệt chiêu phím 3)", "expansion/cde/swords/sword_3_fire.png"},
        {combat::SwordId::LOI_THIEN_KIEM, "weapon_loi_thien_kiem", "Lôi Thiên Kiếm", combat::ElementType::THUNDER, "#C084FC", 40, 18, 1.04f,
         "Chí mạng & dồn sát thương đơn mục tiêu, gây Tê Liệt", "expansion/cde/swords/sword_4_thunder.png"},
        {combat::SwordId::HUYET_NGUYET_KIEM, "weapon_huyet_nguyet_kiem", "Kiếm Huyết Nguyệt", combat::ElementType::BLOOD_MOON, "#DC2626", 42, 12, 1.02f,
         "Rèn hậu truyện (4.0J): hút máu bền bỉ và xuyên miễn nhiễm kiếm thường của Mumutaro", "expansion/cde/swords/sword_5_huyet_nguyet.png"}
    };
}

const SwordSpec* SwordTrialSystem::findSword(combat::SwordId id) const {
    for (const auto& s : swords_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

bool SwordTrialSystem::equipSword(combat::UnifiedCombatSaveBlob& save, combat::SwordId id) const {
    if (!save.ownsSword(id)) {
        return false;
    }
    save.equippedSwordId = static_cast<int32_t>(id);
    return true;
}

bool SwordTrialSystem::grantBloodMoonSwordFromPostGame40J(
    combat::UnifiedCombatSaveBlob& save,
    bool postGameForgeVerified) const {
    if (!postGameForgeVerified) {
        return false;
    }
    if (save.ownsSword(combat::SwordId::HUYET_NGUYET_KIEM)) {
        return false;
    }
    save.grantSword(combat::SwordId::HUYET_NGUYET_KIEM);
    return true;
}

void SwordTrialSystem::importLegacySwordOwnership(combat::UnifiedCombatSaveBlob& save, uint32_t legacyOwnedMask) const {
    save.ownedSwordsMask |= (legacyOwnedMask & 0x3Fu) | 0x01u;
    // Original shop sold NS3_WPN_2 (Loi Thien=bit 4), NS3_WPN_3 (Han Bang=bit 2), NS3_WPN_4 (Hoa Long=bit 3)
    if ((legacyOwnedMask & ((1u << 2) | (1u << 3) | (1u << 4))) != 0u) {
        save.legacyShopOwnershipPreserved = true;
    }
}

ShopItemView SwordTrialSystem::evaluateShopItem(const std::string& itemId, const combat::UnifiedCombatSaveBlob& save) const {
    ShopItemView view;
    view.itemId = itemId;

    // Exact 3 elemental swords sold in original NS3 shop (Reference/05_ORIGINAL_ITEM_DATABASE.csv):
    // 1. NS3_WPN_2 (Lôi Thiên Kiếm, 12,000 Xu) -> Trial Arena 204
    if (itemId == "NS3_WPN_2" || itemId == "shop_sword_thunder" || itemId == "loi_thien_kiem") {
        const bool owned = save.ownsSword(combat::SwordId::LOI_THIEN_KIEM);
        view.mode = owned ? ShopDisplayMode::ALREADY_OWNED_HINT : ShopDisplayMode::QUEST_HINT;
        view.linkedArenaId = kArenaIdThunder;
        view.hintTextVi = owned
            ? "Đã sở hữu Lôi Thiên Kiếm (bảo toàn từ hành trình). Có thể tái đấu Đỉnh Lôi Đình (204)."
            : "Vũ khí truyền thuyết: Chinh phục Đỉnh Lôi Đình (204) với Hỏa Long Kiếm để nhận Lôi Thiên Kiếm.";
        return view;
    }
    // 2. NS3_WPN_3 (Hàn Băng Kiếm, 45,000 Xu) -> Trial Arena 202
    if (itemId == "NS3_WPN_3" || itemId == "shop_sword_ice" || itemId == "han_bang_kiem") {
        const bool owned = save.ownsSword(combat::SwordId::HAN_BANG_KIEM);
        view.mode = owned ? ShopDisplayMode::ALREADY_OWNED_HINT : ShopDisplayMode::QUEST_HINT;
        view.linkedArenaId = kArenaIdIce;
        view.hintTextVi = owned
            ? "Đã sở hữu Hàn Băng Kiếm (bảo toàn từ hành trình). Có thể tái đấu Động Băng Vĩnh Cửu (202)."
            : "Vũ khí truyền thuyết: Dùng Phong Kiếm vượt Động Băng Vĩnh Cửu (202) để nhận Hàn Băng Kiếm.";
        return view;
    }
    // 3. NS3_WPN_4 (Hỏa Long Kiếm — vũ khí, tách biệt chiêu phím 3, 182,000 Xu) -> Trial Arena 203
    if (itemId == "NS3_WPN_4" || itemId == "shop_sword_fire" || itemId == "hoa_long_kiem") {
        const bool owned = save.ownsSword(combat::SwordId::HOA_LONG_KIEM);
        view.mode = owned ? ShopDisplayMode::ALREADY_OWNED_HINT : ShopDisplayMode::QUEST_HINT;
        view.linkedArenaId = kArenaIdFire;
        view.hintTextVi = owned
            ? "Đã sở hữu vũ khí Hỏa Long Kiếm (khác chiêu phím 3). Có thể tái đấu Lò Rèn Hỏa Long (203)."
            : "Vũ khí truyền thuyết: Mang Hàn Băng Kiếm chinh phục Lò Rèn Hỏa Long (203) để nhận vũ khí Hỏa Long Kiếm.";
        return view;
    }

    // NOTE: Phong Kiếm (NS3_WPN_NONE) is NOT sold in the original NS3 shop; it is unlocked via Trial 201 only.
    // All other shop items (potions, Fukiya NS3_WPN_5, Hebi NS3_WPN_6, consumables, Blood Stones) remain PURCHASABLE!
    view.mode = ShopDisplayMode::PURCHASABLE;
    return view;
}

bool SwordTrialSystem::canEnterTrial(int32_t trialIndex, const combat::UnifiedCombatSaveBlob& save, std::string& outReason) const {
    if (trialIndex < 0 || trialIndex >= 4) {
        outReason = "INVALID_TRIAL_INDEX";
        return false;
    }
    if (trialIndex == 0) {
        return true; // Katana is always owned
    }
    if (trialIndex == 1 && !save.ownsSword(combat::SwordId::PHONG_KIEM)) {
        outReason = "REQUIRES_PHONG_KIEM";
        return false;
    }
    if (trialIndex == 2 && !save.ownsSword(combat::SwordId::HAN_BANG_KIEM)) {
        outReason = "REQUIRES_HAN_BANG_KIEM";
        return false;
    }
    if (trialIndex == 3 && !save.ownsSword(combat::SwordId::HOA_LONG_KIEM)) {
        outReason = "REQUIRES_HOA_LONG_KIEM";
        return false;
    }
    return true;
}

bool SwordTrialSystem::startTrial(int32_t trialIndex, combat::UnifiedCombatSaveBlob& save) {
    std::string reason;
    if (!canEnterTrial(trialIndex, save, reason)) {
        return false;
    }

    arena_ = ArenaRuntime{};
    arena_.trialIndex = trialIndex;
    arena_.active = true;
    // Unified 480x240 logical arena boundary walls (ground Y = 206)
    arena_.walls = {
        {-16.0f, 0.0f, 32.0f, 240.0f},
        {kArenaWorldWidth - 16.0f, 0.0f, 32.0f, 240.0f}
    };

    if (trialIndex == 0) {
        arena_.arenaId = kArenaIdWind;
        arena_.puzzleTotalCount = 3;
        arena_.puzzleTargetsRemaining = 3; // 3 Wind Seal Pillars
        arena_.puzzleInitialPositionsX = {185.0f, 225.0f, 265.0f};
        arena_.puzzlePositionsX = arena_.puzzleInitialPositionsX;
        arena_.requiredPuzzleSword = combat::SwordId::KATANA;
        arena_.rewardSword = combat::SwordId::PHONG_KIEM;
        arena_.boss = {kArenaIdWind, "boss_wind_guardian", "Phong Ảnh Thủ Hộ", 420, 420, 1,
                       BossActionState::IDLE, 0, 1.0f, false,
                       {"Phong Trảm", "Tật Phong Lướt", "Hộ Thuẫn Bão Gió"}};
    } else if (trialIndex == 1) {
        arena_.arenaId = kArenaIdIce;
        arena_.puzzleTotalCount = 3;
        arena_.puzzleTargetsRemaining = 3; // 3 Snow Walls
        arena_.puzzleInitialPositionsX = {185.0f, 225.0f, 265.0f};
        arena_.puzzlePositionsX = arena_.puzzleInitialPositionsX;
        arena_.requiredPuzzleSword = combat::SwordId::PHONG_KIEM;
        arena_.rewardSword = combat::SwordId::HAN_BANG_KIEM;
        arena_.boss = {kArenaIdIce, "boss_ice_guardian", "Thủ Lĩnh Băng Tinh", 640, 640, 1,
                       BossActionState::IDLE, 0, 1.0f, true,
                       {"Mưa Thương Băng", "Khiên Bão Tuyết", "Băng Hà Đập"}};
    } else if (trialIndex == 2) {
        arena_.arenaId = kArenaIdFire;
        arena_.puzzleTotalCount = 2;
        arena_.puzzleTargetsRemaining = 2; // Cool lava + cut copper wire
        arena_.puzzleInitialPositionsX = {195.0f, 250.0f};
        arena_.puzzlePositionsX = arena_.puzzleInitialPositionsX;
        arena_.requiredPuzzleSword = combat::SwordId::HAN_BANG_KIEM;
        arena_.rewardSword = combat::SwordId::HOA_LONG_KIEM;
        arena_.boss = {kArenaIdFire, "boss_fire_guardian", "Hỏa Long Thủ Vệ", 860, 860, 1,
                       BossActionState::IDLE, 0, 1.0f, true,
                       {"Sóng Dung Nham", "Lõi Quá Nhiệt", "Long Hỏa Phách"}};
    } else {
        arena_.arenaId = kArenaIdThunder;
        arena_.puzzleTotalCount = 1;
        arena_.puzzleTargetsRemaining = 1; // Burn Dry Root Gate
        arena_.puzzleInitialPositionsX = {215.0f};
        arena_.puzzlePositionsX = arena_.puzzleInitialPositionsX;
        arena_.requiredPuzzleSword = combat::SwordId::HOA_LONG_KIEM;
        arena_.rewardSword = combat::SwordId::LOI_THIEN_KIEM;
        arena_.boss = {kArenaIdThunder, "boss_thunder_guardian", "Lôi Ảnh Thủ Vệ", 1120, 1120, 1,
                       BossActionState::IDLE, 0, 1.0f, false,
                       {"Thiên Lôi Chỉ Định", "Lôi Ảnh Dịch Chuyển", "Lôi Bạo Trảm"}};
    }

#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
    {
        ns3_diff_scale_entity_once_c(&arena_.boss.maxHp, nullptr, 2, 0, 0);
        arena_.boss.hp = arena_.boss.maxHp;
        ns3_diff_begin_encounter_lock_c(static_cast<uint64_t>(arena_.arenaId));
    }
#endif
    if (save.trialStates[trialIndex] < static_cast<int32_t>(TrialState::COMPLETED)) {
        save.trialStates[trialIndex] = static_cast<int32_t>(TrialState::IN_PROGRESS);
    }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    ns3_audio40k2_clear_transient_c();
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BGM_BOSS_START, arena_.arenaId, 1, 0, 0);
    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_ROAR, arena_.arenaId, 0, 0, 0);
#endif
    return true;
}

bool SwordTrialSystem::interactPuzzle(combat::SwordId equippedSword) {
    if (!arena_.active || arena_.puzzleCompleted) {
        return false;
    }
    if (equippedSword != arena_.requiredPuzzleSword) {
        return false;
    }
    if (arena_.puzzleTargetsRemaining > 0) {
        arena_.puzzleTargetsRemaining--;
        if (!arena_.puzzlePositionsX.empty()) {
            arena_.puzzlePositionsX.erase(arena_.puzzlePositionsX.begin());
        }
    }
    if (arena_.arenaId == kArenaIdFire && arena_.puzzleTargetsRemaining == 0) {
        arena_.copperWireCut = true;
    }
    if (arena_.puzzleTargetsRemaining <= 0) {
        arena_.puzzleCompleted = true;
    }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    {
        static int64_t sPuzMs = 1000;
        sPuzMs += 100;
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PUZZLE_ACTIVATE, arena_.arenaId, arena_.puzzleTargetsRemaining, sPuzMs, 0);
    }
#endif
    return true;
}

void SwordTrialSystem::tickArena(float dtSeconds) {
    if (!arena_.active || arena_.boss.actionState == BossActionState::DEFEATED) {
        return;
    }
    if (!arena_.puzzleCompleted) {
        return;
    }

    auto& b = arena_.boss;
    b.stateTimerSec -= std::max(0.0f, dtSeconds);
    if (b.stateTimerSec > 0.0f) {
        return;
    }

    switch (b.actionState) {
        case BossActionState::IDLE:
            b.actionState = BossActionState::TELEGRAPH;
            b.stateTimerSec = (b.phase == 2) ? 0.55f : 0.75f;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_DANGER_WARN, arena_.arenaId, b.currentSkillIndex, 0, 0);
#endif
            break;
        case BossActionState::TELEGRAPH:
            b.actionState = BossActionState::ACTIVE;
            b.stateTimerSec = 0.45f;
            break;
        case BossActionState::ACTIVE:
            b.actionState = BossActionState::RECOVERY;
            b.stateTimerSec = (b.phase == 2) ? 0.65f : 0.90f;
            b.currentSkillIndex = (b.currentSkillIndex + 1) % 3;
            break;
        case BossActionState::RECOVERY:
        case BossActionState::STAGGERED:
            b.actionState = BossActionState::IDLE;
            b.stateTimerSec = (b.phase == 2) ? 0.40f : 0.65f;
            break;
        case BossActionState::DEFEATED:
            break;
    }
}

combat::HitResult SwordTrialSystem::strikeBoss(int32_t rawDamage, combat::SwordId equippedSword, uint32_t rollSeed) {
    combat::HitResult res;
    if (!arena_.active || arena_.boss.actionState == BossActionState::DEFEATED) {
        res.note = "NO_ACTIVE_BOSS";
        return res;
    }
    if (!arena_.puzzleCompleted) {
        res.blockedByImmunity = true;
        res.note = "PUZZLE_GATE_NOT_CLEARED";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_GUARD_BLOCK, arena_.arenaId, 0, 0, 0);
#endif
        return res;
    }

    auto& b = arena_.boss;
    int32_t dmg = std::max(1, rawDamage);

    // Counter-element shield/overheat break mechanics
    if (b.shieldOrOverheatActive) {
        const bool isCounter = (equippedSword == arena_.requiredPuzzleSword);
        if (isCounter) {
            b.shieldOrOverheatActive = false;
            b.actionState = BossActionState::STAGGERED;
            b.stateTimerSec = 1.4f;
            dmg = static_cast<int32_t>(dmg * 1.35f);
            res.note = "COUNTER_SHIELD_BROKEN";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PARRY_COUNTER, arena_.arenaId, 1, 0, 0);
#endif
        } else {
            dmg = std::max(1, dmg / 3);
            res.note = "REDUCED_BY_SHIELD";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_GUARD_BLOCK, arena_.arenaId, 1, 0, 0);
#endif
        }
    }

    const SwordSpec* sw = findSword(equippedSword);
    const int32_t critPct = sw ? sw->critBonusPct : 5;
    if ((rollSeed % 100u) < static_cast<uint32_t>(critPct)) {
        res.isCrit = true;
        dmg = static_cast<int32_t>(dmg * 1.5f);
    }

    b.hp = std::max(0, b.hp - dmg);
    res.finalDamage = dmg;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    {
        static int64_t sTrialHitMs = 1000;
        sTrialHitMs += 60;
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SWORD_HIT, static_cast<int32_t>(equippedSword),
                                   res.isCrit ? 1 : 0, sTrialHitMs, rollSeed);
    }
#endif

    if (b.hp <= b.maxHp / 2 && b.phase == 1 && b.hp > 0) {
        b.phase = 2;
        if (arena_.arenaId == kArenaIdIce || arena_.arenaId == kArenaIdFire) {
            b.shieldOrOverheatActive = true;
        }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_PHASE_SHIFT, arena_.arenaId, 2, 0, 0);
#endif
    }
    if (b.hp <= 0) {
        b.actionState = BossActionState::DEFEATED;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BGM_BOSS_END, 1, arena_.arenaId, 0, 0);
#endif
    }
    return res;
}

bool SwordTrialSystem::completeCurrentTrialIfDefeated(combat::UnifiedCombatSaveBlob& save, bool& outDuplicatePrevented) {
    outDuplicatePrevented = false;
    if (!arena_.active || arena_.boss.actionState != BossActionState::DEFEATED || arena_.trialIndex < 0) {
        return false;
    }

    const uint32_t claimBit = (1u << static_cast<uint32_t>(arena_.trialIndex));
    const bool alreadyOwned = save.ownsSword(arena_.rewardSword) || ((save.trialRewardClaimedMask & claimBit) != 0u);
    if (alreadyOwned) {
        outDuplicatePrevented = true;
    } else {
        save.grantSword(arena_.rewardSword);
        save.trialRewardClaimedMask |= claimBit;
    }
    save.trialStates[arena_.trialIndex] = static_cast<int32_t>(TrialState::COMPLETED);
    return true;
}

void SwordTrialSystem::exitOrResetArena() {
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
    ns3_diff_clear_encounter_lock_c();
#endif
    arena_ = ArenaRuntime{};
}

} // namespace swords
} // namespace ns3
