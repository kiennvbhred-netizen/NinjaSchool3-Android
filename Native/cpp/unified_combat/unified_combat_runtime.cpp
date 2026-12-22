#include "unified_combat_runtime.hpp"
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
#include "difficulty/difficulty_adapter.hpp"
#endif
#include <algorithm>
#include <cmath>

namespace ns3 {
namespace combat {

namespace {
struct OrigMotionStep {
    int32_t pose;
    int32_t weapon;
    float ms;
};

// Exact canonical cadence from OriginalMotion/attacks.json (Đòn đơn R/L)
constexpr OrigMotionStep kSingleSlashSeq[] = {
    {13, -1, 41.0f},
    {15,  0, 39.0f},
    {16,  1, 40.0f},
    {16,  2, 41.0f},
    {16,  2, 41.0f},
    {13,  3, 41.0f},
    {13,  4, 41.0f},
    {13,  5, 40.0f},
    {13, -1, 39.0f},
};
constexpr int32_t kSingleSlashLen = static_cast<int32_t>(sizeof(kSingleSlashSeq) / sizeof(kSingleSlashSeq[0]));

// Exact canonical cadence from OriginalMotion/attacks.json (Combo R/L)
constexpr OrigMotionStep kComboSlashSeq[] = {
    {13, -1, 39.0f},
    {15,  0, 42.0f},
    {16,  1, 41.0f},
    {16,  2, 39.0f},
    {16,  2, 40.0f},
    {17,  6, 41.0f},
    {18,  7, 40.0f},
    {19,  8, 40.0f},
    {20,  9, 40.0f},
    {20, 10, 41.0f},
    {20, 11, 40.0f},
    {13, -1, 40.0f},
};
constexpr int32_t kComboSlashLen = static_cast<int32_t>(sizeof(kComboSlashSeq) / sizeof(kComboSlashSeq[0]));

const char* originalShopIndexToItemId(int32_t originalShopIndex) {
    switch (originalShopIndex) {
        case 2: return "NS3_WPN_2"; // Lôi Thiên Kiếm (12,000 Xu) -> Arena 204
        case 3: return "NS3_WPN_3"; // Hàn Băng Kiếm (45,000 Xu) -> Arena 202
        case 4: return "NS3_WPN_4"; // Hỏa Long Kiếm (182,000 Xu) -> Arena 203
        default: return "";
    }
}
} // namespace

UnifiedCombatRuntime& UnifiedCombatRuntime::instance() {
    static UnifiedCombatRuntime inst;
    return inst;
}

UnifiedCombatRuntime::UnifiedCombatRuntime() {
    resetCombatSessionState("");
}

void UnifiedCombatRuntime::resetCombatSessionState(const std::string& newJourneyId) {
    trials_.exitOrResetArena();
    heroDeadInArena_ = false;
    hasPendingExitSync_ = false;
    lastExitHp_ = 0;
    lastExitMp_ = 0;
    lastExitHeroDead_ = false;
    bossX_ = swords::kArenaBossStartX;
    bossY_ = swords::kArenaGroundY;
    bossFacing_ = -1;
    telegraphX0_ = 0.0f;
    telegraphX1_ = 0.0f;
    bossAttackHitAppliedThisCycle_ = false;

    save_ = UnifiedCombatSaveBlob{};
    save_.journeyId = newJourneyId;
    save_.ownedSwordsMask = 0x01u; // Katana only
    save_.equippedSwordId = static_cast<int32_t>(SwordId::KATANA);

    controller_ = SharedCombatController{};
    controller_.mutablePlayer().equippedSword = SwordId::KATANA;
    syncCooldownsFromSave();

    origPoseId_ = 13;
    origWeaponFrame_ = -1;
    heroFacingDir_ = 1;
    origAttackPlaying_ = false;
    origComboChained_ = false;
    origStepIndex_ = 0;
    origStepElapsedMs_ = 0.0f;
}

void UnifiedCombatRuntime::detachAndResetRamState() {
    fileBridge_.reset();
    externalBridge_ = nullptr;
    boundJourneyId_.clear();
    resetCombatSessionState("");
}

bool UnifiedCombatRuntime::loadConfigsFromJson(
    const std::string& swordsJson,
    const std::string& trialsJson,
    const std::string& skillsJson,
    const std::string& balanceJson) {
    if (!isUnifiedCombatActive()) {
        return false;
    }
    const bool skOk = skills_.loadFromJsonText(skillsJson);
    const bool swOk = (swordsJson.find("\"weapon_phong_kiem\"") != std::string::npos);
    const bool trOk = (trialsJson.find("\"arenaId\": 201") != std::string::npos ||
                       trialsJson.find("\"arenaId\":201") != std::string::npos);
    const bool blOk = (balanceJson.find("\"fixedStepHz\"") != std::string::npos);
    configsLoaded_ = skOk && swOk && trOk && blOk;
    return configsLoaded_;
}

bool UnifiedCombatRuntime::attachDurableStorage(
    const std::string& saveRootDir,
    const std::string& journeyId,
    bool identityVerified,
    bool recoveryLocked) {
    if (!isUnifiedCombatActive()) {
        return false;
    }

    // 4.0CDE Fix5 (BUG-40CDE-F4-01):
    // Always reject empty/placeholder journeyIds and ALWAYS wipe prior RAM state
    // whenever identity is unverified, recovery is locked, or the owner changes!
    if (saveRootDir.empty() || journeyId.empty() || FilePersistenceBridge::isForbiddenPlaceholderJourneyId(journeyId)) {
        fileBridge_ = std::make_unique<FilePersistenceBridge>(saveRootDir, false, true);
        boundJourneyId_.clear();
        resetCombatSessionState("");
        return false;
    }

    const bool ownerChanged = (boundJourneyId_ != journeyId);
    fileBridge_ = std::make_unique<FilePersistenceBridge>(saveRootDir, identityVerified, recoveryLocked);

    if (!fileBridge_->isDurable()) {
        // Security gate blocked (unverified identity or recovery locked):
        // Wipe RAM state so previous character's swords/skills/SP NEVER leak into a locked session!
        boundJourneyId_.clear();
        resetCombatSessionState("");
        return false;
    }

    // Valid, verified, unlocked B3 journeyId: bind cleanly.
    // Reset RAM state first whenever owner changed (or rebinding after detach) so zero state leaks from A -> B.
    if (ownerChanged || save_.journeyId != journeyId) {
        resetCombatSessionState(journeyId);
    }
    boundJourneyId_ = journeyId;

    UnifiedCombatSaveBlob loaded;
    if (fileBridge_->loadCombatBlob(journeyId, loaded)) {
        save_ = loaded;
        save_.journeyId = journeyId;
        controller_.mutablePlayer().equippedSword = static_cast<SwordId>(
            std::clamp(save_.equippedSwordId, 0, kMaxSwords - 1));
        syncCooldownsFromSave();
    } else {
        // Clean new journey: ONLY Katana owned, 0 SP, 0 skill levels (never auto-grants points or adopts foreign data!)
        resetCombatSessionState(journeyId);
    }
    return true;
}

void UnifiedCombatRuntime::attachDurablePersistenceBridge(IUnifiedPersistenceBridge* externalBridge) {
    externalBridge_ = externalBridge;
    if (!externalBridge_) {
        return;
    }
    if (!externalBridge_->isDurable()) {
        boundJourneyId_.clear();
        resetCombatSessionState("");
        return;
    }
    if (!save_.journeyId.empty() && !FilePersistenceBridge::isForbiddenPlaceholderJourneyId(save_.journeyId)) {
        UnifiedCombatSaveBlob loaded;
        if (externalBridge_->loadCombatBlob(save_.journeyId, loaded)) {
            save_ = loaded;
            controller_.mutablePlayer().equippedSword = static_cast<SwordId>(
                std::clamp(save_.equippedSwordId, 0, kMaxSwords - 1));
            syncCooldownsFromSave();
        }
    }
}

bool UnifiedCombatRuntime::isDurableSaveAttached() const {
    if (externalBridge_ != nullptr) {
        return externalBridge_->isDurable();
    }
    if (fileBridge_ != nullptr) {
        return fileBridge_->isDurable();
    }
    return false;
}

void UnifiedCombatRuntime::syncCooldownsToSave() {
    for (int i = 0; i < 4; ++i) {
        save_.skillCooldownMs[i] = std::max(0, static_cast<int32_t>(std::lround(controller_.player().skillCooldownSec[i] * 1000.0f)));
    }
}

void UnifiedCombatRuntime::syncCooldownsFromSave() {
    for (int i = 0; i < 4; ++i) {
        controller_.mutablePlayer().skillCooldownSec[i] = std::max(0.0f, static_cast<float>(save_.skillCooldownMs[i]) / 1000.0f);
    }
}

bool UnifiedCombatRuntime::persistSave() {
    syncCooldownsToSave();
    if (externalBridge_ != nullptr) {
        if (!externalBridge_->isWritePermitted()) return false;
        return externalBridge_->saveCombatBlob(save_.journeyId, save_);
    }
    if (fileBridge_ != nullptr) {
        if (!fileBridge_->isWritePermitted()) return false;
        if (save_.journeyId.empty() || FilePersistenceBridge::isForbiddenPlaceholderJourneyId(save_.journeyId)) return false;
        return fileBridge_->saveCombatBlob(save_.journeyId, save_);
    }
    // Pure in-memory unit-test path only (no fileBridge_ attached)
    if (save_.journeyId.empty()) {
        save_.journeyId = "qa_in_memory_session";
    }
    return qaBridge_.saveCombatBlob(save_.journeyId, save_);
}

void UnifiedCombatRuntime::syncProgressionFromHost(
    uint32_t ownedSwordsMask,
    uint32_t unlockedSkillsMask,
    int32_t minSkillPoints) {
    if (!isUnifiedCombatActive()) {
        return;
    }
    // Never mutate or persist when a fileBridge_ is attached in blocked/unverified mode
    if (fileBridge_ != nullptr && !fileBridge_->isWritePermitted()) {
        return;
    }
    const UnifiedCombatSaveBlob before = save_;
    save_.ownedSwordsMask |= (ownedSwordsMask & 0x3Fu) | 0x01u;
    skills_.importLegacyUnlockedSkills(save_, unlockedSkillsMask & 0x0Fu);
    const int32_t clampedSp = std::clamp(minSkillPoints, 0, skills::kTotalMaxSkillPoints);
    if (save_.skillPointsEarned < clampedSp) {
        save_.skillPointsEarned = clampedSp;
    }
    if (save_.ownedSwordsMask != before.ownedSwordsMask ||
        save_.skillPointsEarned != before.skillPointsEarned ||
        save_.skillLevels != before.skillLevels) {
        if (!persistSave()) {
            save_ = before;
        }
    }
}

uint32_t UnifiedCombatRuntime::evaluateGameplaySkillUnlocks(
    const skills::SkillQuestContext& ctx,
    uint32_t worldMilestoneMask) {
    if (!isUnifiedCombatActive()) {
        return 0u;
    }
    if (fileBridge_ != nullptr && !fileBridge_->isWritePermitted()) {
        return 0u;
    }

    const UnifiedCombatSaveBlob before = save_;
    skills::SkillQuestContext localCtx = ctx;
    uint32_t newlyUnlockedMask = 0u;
    std::string note;

    for (int32_t slot = 0; slot < 4; ++slot) {
        if (save_.skillLevels[slot] <= 0) {
            if (skills_.unlockSkillViaQuest(slot, save_, localCtx, note)) {
                newlyUnlockedMask |= (1u << static_cast<uint32_t>(slot));
            }
        }
    }

    // Monotonic milestone Skill Point awards (anti-duplicate via skillPointMilestonesMask):
    // Bits 0..3: First-time unlock of skills 1/3/7/9 (+1 SP each)
    // Bits 4..11: Real world progression milestones passed by host (e.g. bosses defeated / seals claimed, +1 SP each)
    uint32_t candidateMilestones = 0u;
    for (int32_t slot = 0; slot < 4; ++slot) {
        if (save_.skillLevels[slot] >= 1) {
            candidateMilestones |= (1u << static_cast<uint32_t>(slot));
        }
    }
    candidateMilestones |= ((worldMilestoneMask & 0xFFu) << 4u);

    uint32_t newMilestones = candidateMilestones & ~save_.skillPointMilestonesMask;
    if (newMilestones != 0u) {
        int32_t spToGrant = 0;
        for (uint32_t bit = 0; bit < 12; ++bit) {
            if ((newMilestones & (1u << bit)) != 0u) {
                ++spToGrant;
            }
        }
        save_.skillPointMilestonesMask |= newMilestones;
        if (spToGrant > 0) {
            skills_.grantSkillPoint(save_, spToGrant);
        }
    }

    const bool changed = (newlyUnlockedMask != 0u) ||
                         (save_.skillPointMilestonesMask != before.skillPointMilestonesMask) ||
                         (save_.skillPointsEarned != before.skillPointsEarned);
    if (changed) {
        if (!persistSave()) {
            save_ = before;
            return 0u;
        }
    }
    return newlyUnlockedMask;
}

int32_t UnifiedCombatRuntime::evaluateOriginalShopWeapon(int32_t originalShopIndex, int32_t* outLinkedArenaId) const {
    if (outLinkedArenaId) {
        *outLinkedArenaId = 0;
    }
    if (!isUnifiedCombatActive()) {
        return static_cast<int32_t>(swords::ShopDisplayMode::PURCHASABLE);
    }
    const char* itemId = originalShopIndexToItemId(originalShopIndex);
    if (!itemId || itemId[0] == '\0') {
        return static_cast<int32_t>(swords::ShopDisplayMode::PURCHASABLE);
    }
    const auto view = trials_.evaluateShopItem(itemId, save_);
    if (outLinkedArenaId) {
        *outLinkedArenaId = view.linkedArenaId;
    }
    return static_cast<int32_t>(view.mode);
}

std::string UnifiedCombatRuntime::getOriginalShopWeaponHintVi(int32_t originalShopIndex) const {
    if (!isUnifiedCombatActive()) {
        return "";
    }
    const char* itemId = originalShopIndexToItemId(originalShopIndex);
    if (!itemId || itemId[0] == '\0') {
        return "";
    }
    return trials_.evaluateShopItem(itemId, save_).hintTextVi;
}

float UnifiedCombatRuntime::skillHitRange(int32_t slotIndex) {
    switch (slotIndex) {
        case 0: return 150.0f; // Lôi Đình Trảm
        case 1: return 185.0f; // Hỏa Long Kiếm
        case 2: return 115.0f; // Ảnh Phân Thân
        case 3: return 210.0f; // Huyết Nguyệt Trảm
        default: return 72.0f;
    }
}

int32_t UnifiedCombatRuntime::mapBossStateToSheetFrame() const {
    const auto& b = trials_.arena().boss;
    switch (b.actionState) {
        case swords::BossActionState::IDLE: return 0;
        case swords::BossActionState::TELEGRAPH: return 2;
        case swords::BossActionState::ACTIVE: return 3 + (b.currentSkillIndex % 3); // 3, 4, or 5
        case swords::BossActionState::RECOVERY: return 1;
        case swords::BossActionState::STAGGERED: return 6;
        case swords::BossActionState::DEFEATED: return 7;
        default: return 0;
    }
}

int32_t UnifiedCombatRuntime::computeArenaHeroAnimState() const {
    const auto& p = controller_.player();
    if (heroDeadInArena_ || p.hp <= 0) return 11; // HERO_DEATH
    if (p.dashTimerSec > 0.0f) return 9;          // HERO_DASH
    if (!p.grounded) return (p.vy < 0.0f) ? 2 : 3; // HERO_JUMP / HERO_FALL
    if (std::fabs(p.vx) > 8.0f) return 1;         // HERO_RUN
    return 0;                                     // HERO_IDLE
}

void UnifiedCombatRuntime::stepOriginalMotionAttack(float dtSeconds, float moveX, bool attackPressed) {
    if (moveX > 0.05f) heroFacingDir_ = 1;
    else if (moveX < -0.05f) heroFacingDir_ = -1;

    if (attackPressed) {
        if (!origAttackPlaying_) {
            origAttackPlaying_ = true;
            origComboChained_ = false;
            origStepIndex_ = 0;
            origStepElapsedMs_ = 0.0f;
            origPoseId_ = kSingleSlashSeq[0].pose;
            origWeaponFrame_ = kSingleSlashSeq[0].weapon;
        } else if (!origComboChained_ && origStepIndex_ >= 1 && origStepIndex_ <= 4) {
            origComboChained_ = true;
        }
    }

    if (!origAttackPlaying_) {
        origPoseId_ = 13;
        origWeaponFrame_ = -1;
        return;
    }

    const OrigMotionStep* seq = origComboChained_ ? kComboSlashSeq : kSingleSlashSeq;
    const int32_t seqLen = origComboChained_ ? kComboSlashLen : kSingleSlashLen;

    origStepElapsedMs_ += std::max(0.0f, dtSeconds) * 1000.0f;
    while (origAttackPlaying_ && origStepIndex_ < seqLen && origStepElapsedMs_ >= seq[origStepIndex_].ms) {
        origStepElapsedMs_ -= seq[origStepIndex_].ms;
        ++origStepIndex_;
        if (origStepIndex_ >= seqLen) {
            origAttackPlaying_ = false;
            origComboChained_ = false;
            origStepIndex_ = 0;
            origStepElapsedMs_ = 0.0f;
            origPoseId_ = 13;
            origWeaponFrame_ = -1;
            return;
        }
    }

    origPoseId_ = seq[origStepIndex_].pose;
    origWeaponFrame_ = seq[origStepIndex_].weapon;
}

void UnifiedCombatRuntime::stepOriginalMotionOnly(float dtSeconds, float moveX, bool attackPressed) {
    if (!isUnifiedCombatActive()) {
        return;
    }
    stepOriginalMotionAttack(std::clamp(dtSeconds, 0.0f, 0.1f), moveX, attackPressed);
}

void UnifiedCombatRuntime::stepGameplay(float dtSeconds, const CombatInputFrame& input) {
    if (!isUnifiedCombatActive()) {
        return;
    }

    const int32_t ticks = controller_.stepFrame(dtSeconds, input);
    if (ticks <= 0) {
        return;
    }

    const float fixedElapsed = static_cast<float>(ticks) * FIXED_DT;
    stepOriginalMotionAttack(fixedElapsed, input.moveX, input.attackPressed);

    // Skill cast input routing (keys 1, 3, 7, 9 -> slots 0..3) with per-skill hitbox range!
    if (input.skillSlotPressed >= 0 && input.skillSlotPressed < 4) {
        const float range = skillHitRange(input.skillSlotPressed);
        const bool inBossRange = trials_.arena().active &&
                                 trials_.arena().puzzleCompleted &&
                                 trials_.arena().boss.actionState != swords::BossActionState::DEFEATED &&
                                 std::fabs(controller_.player().x - bossX_) <= range;
        castSkillWithContactCheck(input.skillSlotPressed, inBossRange ? 1 : 0);
    }

    if (!trials_.arena().active || heroDeadInArena_) {
        return;
    }

    // Tick Boss AI inside isolated Trial Arena 201..204
    trials_.tickArena(fixedElapsed);
    const auto& arena = trials_.arena();
    const auto& b = arena.boss;

    const float dx = controller_.player().x - bossX_;
    bossFacing_ = (dx >= 0.0f) ? 1 : -1;

    // Boss pursuit during IDLE when puzzle is cleared
    if (arena.puzzleCompleted && b.actionState == swords::BossActionState::IDLE) {
        const float dist = std::fabs(dx);
        if (dist > 64.0f) {
            const float bossSpeed = (b.phase == 2) ? 95.0f : 72.0f;
            bossX_ = std::clamp(bossX_ + static_cast<float>(bossFacing_) * bossSpeed * fixedElapsed,
                                48.0f, swords::kArenaWorldWidth - 48.0f);
        }
    }

    // Real Boss telegraph & active danger zone in unified logical coordinates
    const float reach = 86.0f + static_cast<float>(b.currentSkillIndex) * 18.0f;
    if (b.actionState == swords::BossActionState::TELEGRAPH || b.actionState == swords::BossActionState::ACTIVE) {
        if (bossFacing_ >= 0) {
            telegraphX0_ = bossX_ - 12.0f;
            telegraphX1_ = std::min(swords::kArenaWorldWidth - 16.0f, bossX_ + reach);
        } else {
            telegraphX0_ = std::max(16.0f, bossX_ - reach);
            telegraphX1_ = bossX_ + 12.0f;
        }
    } else {
        telegraphX0_ = 0.0f;
        telegraphX1_ = 0.0f;
    }

    // Boss attack hitbox contact against player (respects Perfect Dodge & Invuln)
    if (b.actionState == swords::BossActionState::ACTIVE) {
        const float px = controller_.player().x;
        const bool inZone = (px >= telegraphX0_ && px <= telegraphX1_);
        if (!bossAttackHitAppliedThisCycle_ && inZone) {
            int32_t bossDmg = 28 + arena.trialIndex * 10 + (b.phase == 2 ? 12 : 0);
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
            bossDmg = ns3_diff_scale_incoming_damage_c(bossDmg, 2, 1);
#endif
            controller_.receiveIncomingHit(bossDmg, ElementType::NONE);
            bossAttackHitAppliedThisCycle_ = true;
            if (controller_.player().hp <= 0) {
                heroDeadInArena_ = true;
            }
        }
    } else {
        bossAttackHitAppliedThisCycle_ = false;
    }

    // Player basic melee attack contact against Boss (real logical melee reach = 76px)
    if (input.attackPressed && arena.puzzleCompleted && b.actionState != swords::BossActionState::DEFEATED) {
        if (std::fabs(controller_.player().x - bossX_) <= 76.0f) {
            const auto* sw = trials_.findSword(controller_.player().equippedSword);
            const int32_t atk = sw ? sw->baseAttack : 24;
            trials_.strikeBoss(atk, controller_.player().equippedSword, static_cast<uint32_t>(controller_.totalFixedTicks()));
            const UnifiedCombatSaveBlob snapshotBeforeReward = save_;
            bool dup = false;
            if (trials_.completeCurrentTrialIfDefeated(save_, dup)) {
                if (!dup) {
                    skills_.grantSkillPoint(save_, 1);
                }
                if (!persistSave()) {
                    // Never grant reward if durable commit fails!
                    save_ = snapshotBeforeReward;
                }
            }
        }
    }
}

bool UnifiedCombatRuntime::enterTrialArenaWithHeroState(
    int32_t trialIndex,
    int32_t hostMapId,
    int32_t hostX,
    int32_t hostY,
    int32_t hostHp,
    int32_t hostMaxHp,
    int32_t hostMp,
    int32_t hostMaxMp) {
    if (!isUnifiedCombatActive()) return false;
    // 4.0CDE Fix5 (BUG-40CDE-F4-02): Block arena entry when Hero is dead (HP <= 0) — NEVER pump 0 -> 1!
    if (hostHp <= 0) return false;
    if (!trials_.startTrial(trialIndex, save_)) return false;

    returnMapId_ = hostMapId;
    returnX_ = hostX;
    returnY_ = hostY;
    heroDeadInArena_ = false;
    hasPendingExitSync_ = false;

    CombatSnapshot snap = controller_.exportSnapshot();
    if (hostMaxHp > 0) {
        snap.maxHp = hostMaxHp;
        snap.hp = std::clamp(hostHp, 0, hostMaxHp); // NO free heal!
    }
    if (hostMaxMp > 0) {
        snap.maxMp = hostMaxMp;
        snap.mp = std::clamp(hostMp, 0, hostMaxMp);
    }
    controller_.importSnapshot(snap, WorldDomain::SWORD_TRIAL_ARENA, swords::kArenaWorldWidth, swords::kArenaGroundY);
    controller_.mutablePlayer().x = swords::kArenaHeroStartX;
    // 4.0CDE Fix5 (BUG-40CDE-F4-05): Physics player_.y is top-of-AABB (groundY - height = 142),
    // so foot anchor (player_.y + player_.height) sits cleanly at kArenaGroundY (206)!
    controller_.mutablePlayer().y = swords::kArenaGroundY - controller_.player().height;
    controller_.mutablePlayer().vx = 0.0f;
    controller_.mutablePlayer().vy = 0.0f;
    controller_.mutablePlayer().grounded = true;
    controller_.setWallColliders(trials_.arena().walls);

    bossX_ = swords::kArenaBossStartX;
    bossY_ = swords::kArenaGroundY;
    bossFacing_ = -1;
    telegraphX0_ = 0.0f;
    telegraphX1_ = 0.0f;
    bossAttackHitAppliedThisCycle_ = false;
    return true;
}

bool UnifiedCombatRuntime::enterTrialArena(int32_t trialIndex) {
    const auto& p = controller_.player();
    return enterTrialArenaWithHeroState(
        trialIndex, returnMapId_, returnX_, returnY_,
        p.hp, p.maxHp, p.mp, p.maxMp);
}

void UnifiedCombatRuntime::exitTrialArena() {
    const bool wasActive = trials_.arena().active;
    if (wasActive) {
        // 4.0CDE Fix5 (BUG-40CDE-F4-02): Capture exact post-arena HP (including 0) and MP (including 0)
        // for idempotent one-shot sync back to ExpansionEngine before resuming map tick & saving!
        lastExitHp_ = std::max(0, controller_.player().hp);
        lastExitMp_ = std::max(0, controller_.player().mp);
        lastExitHeroDead_ = (heroDeadInArena_ || lastExitHp_ <= 0);
        hasPendingExitSync_ = true;
    }
    trials_.exitOrResetArena();
    heroDeadInArena_ = false;
    telegraphX0_ = 0.0f;
    telegraphX1_ = 0.0f;
    CombatSnapshot snap = controller_.exportSnapshot();
    controller_.importSnapshot(snap, WorldDomain::BLOOD_MOON_WORLD, swords::kArenaWorldWidth, swords::kArenaGroundY);
    persistSave();
}

bool UnifiedCombatRuntime::consumeArenaExitHeroState(
    int32_t& outMapId,
    int32_t& outX,
    int32_t& outY,
    int32_t& outHp,
    int32_t& outMp,
    bool& outHeroDead) {
    if (!hasPendingExitSync_) {
        return false;
    }
    outMapId = returnMapId_;
    outX = returnX_;
    outY = returnY_;
    outHp = lastExitHp_;
    outMp = lastExitMp_;
    outHeroDead = lastExitHeroDead_;
    hasPendingExitSync_ = false; // Strictly once (idempotent)
    return true;
}

bool UnifiedCombatRuntime::interactPuzzle() {
    if (!isUnifiedCombatActive()) return false;
    return trials_.interactPuzzle(controller_.player().equippedSword);
}

bool UnifiedCombatRuntime::equipSword(int32_t swordId) {
    if (!isUnifiedCombatActive()) return false;
    const SwordId id = static_cast<SwordId>(swordId);
    const UnifiedCombatSaveBlob prev = save_;
    if (!trials_.equipSword(save_, id)) return false;
    if (!persistSave()) {
        save_ = prev;
        return false;
    }
    controller_.mutablePlayer().equippedSword = id;
    return true;
}

bool UnifiedCombatRuntime::upgradeSkill(int32_t slotIndex) {
    if (!isUnifiedCombatActive()) return false;
    std::string reason;
    const UnifiedCombatSaveBlob prev = save_;
    if (!skills_.upgradeSkill(slotIndex, save_, reason)) return false;
    if (!persistSave()) {
        save_ = prev;
        return false;
    }
    return true;
}

bool UnifiedCombatRuntime::unlockSkillViaQuest(int32_t slotIndex, skills::SkillQuestContext& ctx, std::string& outNote) {
    if (!isUnifiedCombatActive()) return false;
    const UnifiedCombatSaveBlob prev = save_;
    if (!skills_.unlockSkillViaQuest(slotIndex, save_, ctx, outNote)) return false;
    if (!persistSave()) {
        save_ = prev;
        return false;
    }
    return true;
}

bool UnifiedCombatRuntime::castSkillWithContactCheck(int32_t slotIndex, int32_t targetsInHitbox) {
    if (!isUnifiedCombatActive()) return false;
    auto cast = skills_.castSkill(slotIndex, save_, controller_.mutablePlayer(), false);
    if (!cast.castSucceeded) return false;
    if (targetsInHitbox > 0) {
        auto hit = skills_.resolveSkillHitContact(slotIndex, cast.level, targetsInHitbox, controller_.mutablePlayer());
        if (trials_.arena().active && trials_.arena().puzzleCompleted && hit.totalContactDamage > 0) {
            trials_.strikeBoss(hit.totalContactDamage, controller_.player().equippedSword, static_cast<uint32_t>(controller_.totalFixedTicks()));
            const UnifiedCombatSaveBlob snapshotBeforeReward = save_;
            bool dup = false;
            if (trials_.completeCurrentTrialIfDefeated(save_, dup)) {
                if (!dup) {
                    skills_.grantSkillPoint(save_, 1);
                }
                if (!persistSave()) {
                    save_ = snapshotBeforeReward;
                }
            }
        }
    }
    return true;
}

CdeRenderSnapshot UnifiedCombatRuntime::captureRenderSnapshot() const {
    CdeRenderSnapshot s;
    s.active = isUnifiedCombatActive() ? 1 : 0;
    s.arenaId = trials_.arena().active ? trials_.arena().arenaId : 0;
    s.heroX = static_cast<int32_t>(std::lround(controller_.player().x));
    // Foot-anchor Y = top-of-AABB y + height (206 when grounded, decreases smoothly on jump)
    const float heroFootY = controller_.player().y + controller_.player().height;
    s.heroY = static_cast<int32_t>(std::lround(heroFootY));
    s.equippedSwordId = static_cast<int32_t>(controller_.player().equippedSword);
    s.ownedSwordsMask = static_cast<int32_t>(save_.ownedSwordsMask);
    s.rageInt = static_cast<int32_t>(std::lround(controller_.player().rage));
    s.hp = controller_.player().hp;
    s.mp = controller_.player().mp;
    s.bossHp = trials_.arena().active ? trials_.arena().boss.hp : 0;
    s.bossMaxHp = trials_.arena().active ? trials_.arena().boss.maxHp : 0;
    s.bossPhase = trials_.arena().active ? trials_.arena().boss.phase : 1;
    s.bossAnimFrame = trials_.arena().active ? mapBossStateToSheetFrame() : 0;
    s.puzzleRemaining = trials_.arena().active ? trials_.arena().puzzleTargetsRemaining : 0;
    for (int i = 0; i < 4; ++i) s.skillLevels[i] = save_.skillLevels[i];
    s.availableSkillPoints = save_.availableSkillPoints();
    s.jsonConfigsLoaded = configsLoaded_ ? 1 : 0;
    s.durableSaveAttached = isDurableSaveAttached() ? 1 : 0;
    s.originalPoseId = origPoseId_;
    s.originalWeaponFrame = origWeaponFrame_;
    s.heroFacingDir = heroFacingDir_;
    s.originalComboActive = origComboChained_ ? 1 : 0;
    return s;
}

int32_t UnifiedCombatRuntime::fillRenderIntBuffer(int32_t* outBuf, int32_t maxLen) const {
    if (!outBuf || maxLen < 20) return 0;
    const CdeRenderSnapshot s = captureRenderSnapshot();
    outBuf[0] = s.active;
    outBuf[1] = s.arenaId;
    outBuf[2] = s.heroX;
    outBuf[3] = s.heroY;
    outBuf[4] = s.equippedSwordId;
    outBuf[5] = s.ownedSwordsMask;
    outBuf[6] = s.rageInt;
    outBuf[7] = s.hp;
    outBuf[8] = s.mp;
    outBuf[9] = s.bossHp;
    outBuf[10] = s.bossMaxHp;
    outBuf[11] = s.bossPhase;
    outBuf[12] = s.bossAnimFrame;
    outBuf[13] = s.puzzleRemaining;
    outBuf[14] = s.skillLevels[0];
    outBuf[15] = s.skillLevels[1];
    outBuf[16] = s.skillLevels[2];
    outBuf[17] = s.skillLevels[3];
    outBuf[18] = s.availableSkillPoints;
    outBuf[19] = s.jsonConfigsLoaded;
    if (maxLen >= kRenderIntBufferLenV2) {
        outBuf[20] = s.originalPoseId;
        outBuf[21] = s.originalWeaponFrame;
        outBuf[22] = s.heroFacingDir;
        outBuf[23] = s.originalComboActive;
        return kRenderIntBufferLenV2;
    }
    return 20;
}

int32_t UnifiedCombatRuntime::fillArenaSceneBuffer(int32_t* outBuf, int32_t maxLen) const {
    if (!outBuf || maxLen < kArenaSceneIntBufferLenLegacy) return 0;
    const auto& a = trials_.arena();
    // 4.0CDE Fix5 (BUG-40CDE-F4-05): Convert physics top-of-AABB (player_.y) to foot-anchor (player_.y + player_.height).
    // When grounded: 142 + 64 = 206 == kArenaGroundY. During jump: moves smoothly upward and lands cleanly at 206.
    const float heroFootY = controller_.player().y + controller_.player().height;
    outBuf[0] = a.active ? a.arenaId : 0;
    outBuf[1] = static_cast<int32_t>(std::lround(controller_.player().x));
    outBuf[2] = static_cast<int32_t>(std::lround(heroFootY));
    outBuf[3] = heroFacingDir_;
    outBuf[4] = computeArenaHeroAnimState();
    outBuf[5] = static_cast<int32_t>(std::lround(bossX_));
    outBuf[6] = static_cast<int32_t>(std::lround(bossY_));
    outBuf[7] = bossFacing_;
    outBuf[8] = static_cast<int32_t>(a.boss.actionState);
    outBuf[9] = a.boss.currentSkillIndex;
    outBuf[10] = static_cast<int32_t>(std::lround(telegraphX0_));
    outBuf[11] = static_cast<int32_t>(std::lround(telegraphX1_));
    outBuf[12] = static_cast<int32_t>(a.puzzlePositionsX.size());
    outBuf[13] = a.puzzlePositionsX.empty() ? -1 : static_cast<int32_t>(std::lround(a.puzzlePositionsX.front()));
    outBuf[14] = heroDeadInArena_ ? 1 : 0;
    outBuf[15] = (a.active && a.boss.actionState == swords::BossActionState::DEFEATED) ? 1 : 0;
    if (maxLen >= kArenaSceneIntBufferLen) {
        outBuf[16] = a.puzzleTotalCount;
        outBuf[17] = (a.puzzleInitialPositionsX.size() > 0) ? static_cast<int32_t>(std::lround(a.puzzleInitialPositionsX[0])) : -1;
        outBuf[18] = (a.puzzleInitialPositionsX.size() > 1) ? static_cast<int32_t>(std::lround(a.puzzleInitialPositionsX[1])) : -1;
        outBuf[19] = (a.puzzleInitialPositionsX.size() > 2) ? static_cast<int32_t>(std::lround(a.puzzleInitialPositionsX[2])) : -1;
        return kArenaSceneIntBufferLen;
    }
    return kArenaSceneIntBufferLenLegacy;
}

int32_t UnifiedCombatRuntime::fillSkillStatsBuffer(int32_t* outBuf, int32_t maxLen) const {
    if (!outBuf || maxLen < kSkillStatsIntBufferLen) return 0;
    for (int i = 0; i < 4; ++i) {
        const auto* def = skills_.definition(i);
        const int32_t curLv = std::clamp(save_.skillLevels[i], 0, skills::kMaxSkillLevel);
        const int32_t nextLv = std::min(skills::kMaxSkillLevel, std::max(1, curLv + 1));
        const auto curSt = skills_.statsFor(i, curLv);
        const auto nxtSt = skills_.statsFor(i, nextLv);
        const int base = i * 8;
        outBuf[base + 0] = def ? def->keyBinding : 0;
        outBuf[base + 1] = curLv;
        outBuf[base + 2] = curSt.damage;
        outBuf[base + 3] = curSt.mpCost;
        outBuf[base + 4] = static_cast<int32_t>(std::lround(curSt.cooldownSec * 10.0f));
        outBuf[base + 5] = nxtSt.damage;
        outBuf[base + 6] = nxtSt.mpCost;
        outBuf[base + 7] = static_cast<int32_t>(std::lround(nxtSt.cooldownSec * 10.0f));
    }
    return kSkillStatsIntBufferLen;
}

} // namespace combat
} // namespace ns3
