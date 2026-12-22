#include "difficulty_balance_engine.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace ns3 {
namespace difficulty {

namespace {
constexpr int64_t kMaxSafeInt32 = 2000000000LL;
constexpr int64_t kMaxSafeXu = 2000000000LL;

struct RawSkillRow {
    int32_t dmg;
    int32_t mp;
    float cd;
    bool lv5Special;
};

// Exact table aligned with Base/Native/expansion_assets/cde/skills_40e.json
constexpr RawSkillRow kSkillTable[4][6] = {
    // Slot 0: Key 1 - Loi Dinh Tram
    {{0,0,0.0f,false}, {65,24,5.5f,false}, {85,24,5.5f,false}, {85,19,5.5f,false}, {85,19,4.2f,false}, {95,19,4.2f,true}},
    // Slot 1: Key 3 - Hoa Long Kiem (Skill)
    {{0,0,0.0f,false}, {80,30,7.0f,false}, {105,30,7.0f,false}, {105,24,7.0f,false}, {105,24,5.5f,false}, {118,24,5.5f,true}},
    // Slot 2: Key 7 - Anh Phan Than
    {{0,0,0.0f,false}, {45,32,9.0f,false}, {62,32,9.0f,false}, {62,25,9.0f,false}, {62,25,7.2f,false}, {72,25,7.2f,true}},
    // Slot 3: Key 9 - Huyet Nguyet Tram (Requires 100 Rage)
    {{0,0,0.0f,false}, {110,42,11.0f,false}, {140,42,11.0f,false}, {140,34,11.0f,false}, {140,34,8.8f,false}, {160,34,8.8f,true}}
};

} // namespace

DifficultyBalanceEngine::DifficultyBalanceEngine() {
    activeRecord_.level = DifficultyLevel::NORMAL;
}

int32_t DifficultyBalanceEngine::safeScaleInt32(int32_t baseVal, int32_t pct) {
    if (baseVal <= 0 || pct <= 0) return std::max(0, baseVal <= 0 ? 0 : 1);
    const int64_t scaled = (static_cast<int64_t>(baseVal) * static_cast<int64_t>(pct) + 50LL) / 100LL;
    return static_cast<int32_t>(std::clamp<int64_t>(scaled, 1LL, kMaxSafeInt32));
}

int64_t DifficultyBalanceEngine::safeScaleInt64(int64_t baseVal, int32_t pct) {
    if (baseVal <= 0) return 0;
    if (pct <= 0) return baseVal;
    // Overflow-safe multiplication
    if (baseVal > (std::numeric_limits<int64_t>::max() / 250LL)) {
        return kMaxSafeXu;
    }
    const int64_t scaled = (baseVal * static_cast<int64_t>(pct) + 50LL) / 100LL;
    return std::clamp<int64_t>(scaled, 0LL, kMaxSafeXu);
}

void DifficultyBalanceEngine::bindSaveRootDir(const std::string& saveRootDir) {
    persistence_.bindSaveRootDir(saveRootDir);
    persistence_.recoverOnStartup(nullptr);
}

DifficultyStateRecord DifficultyBalanceEngine::bindActiveJourney(const std::string& journeyId) {
    clearEncounterRewardLock();
    resetHitDeduplicationWindow();
    activeRecord_ = persistence_.loadForJourney(journeyId);
    return activeRecord_;
}

DifficultyLevel DifficultyBalanceEngine::activeDifficulty() const {
    if (!isUnifiedDifficultyActive()) {
        return DifficultyLevel::NORMAL;
    }
    return activeRecord_.level;
}

bool DifficultyBalanceEngine::registerNewGameJourney(const std::string& journeyId) {
    clearEncounterRewardLock();
    resetHitDeduplicationWindow();
    if (!persistence_.registerNewJourney(journeyId)) {
        return false;
    }
    activeRecord_ = persistence_.loadForJourney(journeyId);
    return true;
}

bool DifficultyBalanceEngine::needsNewGameDifficultySelection(const std::string& journeyId) const {
    if (!isUnifiedDifficultyActive()) return false;
    return persistence_.needsNewGameSelection(journeyId);
}

bool DifficultyBalanceEngine::confirmNewGameDifficulty(const std::string& journeyId,
                                                       DifficultyLevel chosen,
                                                       PersistenceFaultPoint fault) {
    if (journeyId.empty()) return false;
    DifficultyStateRecord rec = persistence_.loadForJourney(journeyId);
    rec.journeyId = journeyId;
    rec.level = difficultyFromIntSafe(static_cast<int32_t>(chosen));
    rec.userExplicitlySelected = true;
    rec.revision += 1;
    std::string err;
    if (!persistence_.saveForJourney(rec, fault, &err)) {
        return false;
    }
    activeRecord_ = rec;
    return true;
}

void DifficultyBalanceEngine::syncWorldDomain(int32_t worldDomain) {
    if (worldDomain < 0 || worldDomain > 2) return;
    if (activeRecord_.worldDomain == worldDomain) return;
    activeRecord_.worldDomain = worldDomain;
    // Never changes difficulty level during world switch; only updates synced world metadata if active journey bound
    if (!activeRecord_.journeyId.empty() && !persistence_.saveRootDir().empty() && activeRecord_.userExplicitlySelected) {
        activeRecord_.revision += 1;
        persistence_.saveForJourney(activeRecord_, PersistenceFaultPoint::NONE, nullptr);
    }
}

DifficultyChangeResult DifficultyBalanceEngine::requestDifficultyChange(
    DifficultyLevel targetLevel,
    const DifficultyChangeContext& ctx,
    PersistenceFaultPoint fault) {
    DifficultyChangeResult res;
    res.previousLevel = activeRecord_.level;
    res.currentLevel = activeRecord_.level;

    if (!isUnifiedDifficultyActive()) {
        res.blockReason = DifficultyChangeBlockReason::FEATURE_DISABLED;
        res.messageVi = "Hệ thống độ khó 4.0K đang tắt (UNIFIED_DIFFICULTY_QA=0).";
        return res;
    }
    if (!isValidDifficultyInt(static_cast<int32_t>(targetLevel))) {
        res.blockReason = DifficultyChangeBlockReason::INVALID_LEVEL;
        res.messageVi = "Mức độ khó không hợp lệ.";
        return res;
    }
    if (!ctx.confirmed) {
        res.blockReason = DifficultyChangeBlockReason::NOT_CONFIRMED;
        res.messageVi = "Cần xác nhận trước khi đổi độ khó.";
        return res;
    }
    if (ctx.inCombat) {
        res.blockReason = DifficultyChangeBlockReason::IN_COMBAT;
        res.messageVi = "Không thể đổi độ khó khi đang giao tranh.";
        return res;
    }
    if (ctx.inBossFight) {
        res.blockReason = DifficultyChangeBlockReason::IN_BOSS_FIGHT;
        res.messageVi = "Không thể đổi độ khó trong trận Boss.";
        return res;
    }
    if (ctx.inTrialArena) {
        res.blockReason = DifficultyChangeBlockReason::IN_TRIAL_ARENA;
        res.messageVi = "Không thể đổi độ khó trong Đấu trường 201–204.";
        return res;
    }
    if (ctx.worldTransitioning) {
        res.blockReason = DifficultyChangeBlockReason::WORLD_TRANSITIONING;
        res.messageVi = "Không thể đổi độ khó khi đang chuyển thế giới.";
        return res;
    }
    if (ctx.saveTransactionActive) {
        res.blockReason = DifficultyChangeBlockReason::SAVE_TRANSACTION_ACTIVE;
        res.messageVi = "Không thể đổi độ khó khi đang lưu dữ liệu.";
        return res;
    }
    if (ctx.inCutsceneOrQte) {
        res.blockReason = DifficultyChangeBlockReason::IN_CUTSCENE_OR_QTE;
        res.messageVi = "Không thể đổi độ khó trong phân cảnh hoặc QTE.";
        return res;
    }

    const std::string jid = ctx.journeyId.empty() ? activeRecord_.journeyId : ctx.journeyId;
    DifficultyStateRecord nextRec = activeRecord_;
    nextRec.journeyId = jid;
    nextRec.level = targetLevel;
    nextRec.userExplicitlySelected = true;
    nextRec.revision += 1;

    if (!jid.empty() && !persistence_.saveRootDir().empty()) {
        std::string err;
        if (!persistence_.saveForJourney(nextRec, fault, &err)) {
            res.blockReason = DifficultyChangeBlockReason::PERSISTENCE_FAILED;
            res.messageVi = "Lưu thay đổi độ khó thất bại, đã khôi phục trạng thái cũ.";
            return res;
        }
    }

    activeRecord_ = nextRec;
    res.applied = true;
    res.currentLevel = targetLevel;
    res.nonSafeZoneAdvisory = !ctx.inSafeZone;
    // Strict zero-side-effect guarantees
    res.healedHero = false;
    res.respawnedBoss = false;
    res.resetChests = false;
    res.resetQuests = false;
    res.changedHeroLevel = false;
    res.duplicatedItems = false;
    res.messageVi = std::string("Đã chuyển độ khó sang ") + difficultyNameVi(targetLevel) +
                    (ctx.inSafeZone ? "." : " (khuyến nghị đổi tại làng hoặc miếu thờ).");
    return res;
}

ScaledEntityStats DifficultyBalanceEngine::applyEntityDifficultyOnce(
    int32_t baseMaxHp,
    int32_t baseAtk,
    EnemyTier tier,
    ScalingOrigin origin,
    bool alreadyDifficultyScaled) const {
    ScaledEntityStats out;
    out.maxHp = std::max(1, baseMaxHp);
    out.atk = std::max(1, baseAtk);
    out.origin = origin;

    if (!isUnifiedDifficultyActive()) {
        return out;
    }
    if (alreadyDifficultyScaled) {
        // Strict anti-double-scaling guard
        out.difficultyApplied = true;
        out.skippedDoubleScaling = true;
        return out;
    }

    const DifficultyProfile& prof = config_.profile(activeDifficulty());
    const int32_t hpPct = (tier == EnemyTier::BOSS) ? prof.bossHpPct : prof.mobHpPct;
    const int32_t dmgPct = (tier == EnemyTier::BOSS) ? prof.bossDamagePct : prof.mobDamagePct;

    out.maxHp = safeScaleInt32(out.maxHp, hpPct);
    out.atk = safeScaleInt32(out.atk, dmgPct);
    out.difficultyApplied = true;
    out.skippedDoubleScaling = false;
    return out;
}

int32_t DifficultyBalanceEngine::clampBossPhaseDamage(
    int32_t currentHp,
    int32_t maxHp,
    int32_t incomingDamage,
    int32_t totalPhases,
    int32_t currentPhase) const {
    if (incomingDamage <= 0 || currentHp <= 0 || maxHp <= 0) return 0;
    if (!isUnifiedDifficultyActive() || !config_.guardrails().bossPhaseClampEnabled) {
        return std::min(currentHp, incomingDamage);
    }

    int32_t clamped = incomingDamage;
    if (totalPhases >= 3) {
        const int32_t p2Threshold = std::max(1, static_cast<int32_t>(std::lround(maxHp * 0.70)));
        const int32_t p3Threshold = std::max(1, static_cast<int32_t>(std::lround(maxHp * 0.30)));
        if (currentPhase <= 1 && currentHp > p2Threshold && (currentHp - clamped) < p2Threshold) {
            clamped = currentHp - p2Threshold;
        } else if (currentPhase <= 2 && currentHp > p3Threshold && (currentHp - clamped) < p3Threshold) {
            clamped = currentHp - p3Threshold;
        }
    } else if (totalPhases == 2) {
        const int32_t p2Threshold = std::max(1, static_cast<int32_t>(std::lround(maxHp * 0.50)));
        if (currentPhase <= 1 && currentHp > p2Threshold && (currentHp - clamped) < p2Threshold) {
            clamped = currentHp - p2Threshold;
        }
    }
    return std::max(0, std::min(currentHp, clamped));
}

float DifficultyBalanceEngine::computeTelegraphDuration(float baseTelegraphSec) const {
    const float safeBase = std::max(0.10f, baseTelegraphSec);
    if (!isUnifiedDifficultyActive()) {
        return safeBase;
    }
    const DifficultyProfile& prof = config_.profile(activeDifficulty());
    const float scaled = safeBase * prof.telegraphTimeMult;
    return std::max(config_.guardrails().minTelegraphSecFloor, scaled);
}

int32_t DifficultyBalanceEngine::maxSimultaneousMobAttackers() const {
    if (!isUnifiedDifficultyActive()) return 3;
    return config_.profile(activeDifficulty()).maxSimultaneousMobAttackers;
}

float DifficultyBalanceEngine::bossAggressionMultiplier() const {
    if (!isUnifiedDifficultyActive()) return 1.0f;
    return config_.profile(activeDifficulty()).bossAggressionMult;
}

HeroComputedStats DifficultyBalanceEngine::recomputeHeroStatsIdempotent(
    int32_t heroLevel,
    int32_t swordId,
    int32_t weaponEnhanceLv,
    int32_t armorAtkBonus,
    int32_t armorDefBonus,
    int32_t armorHpBonus,
    int32_t armorMpBonus,
    bool bloodMoonSet2pc) const {
    const int32_t lv = std::clamp(heroLevel, 1, 99);
    const int32_t enh = std::clamp(weaponEnhanceLv, 0, 10);
    const SwordBalanceProfile& sw = config_.swordProfile(swordId);

    // Pure recompute from base + active sword + enhance (+5% per level, max +50%) + armor
    // Switching swords repeatedly NEVER accumulates/stacks old sword bonuses.
    const float enhMult = 1.0f + 0.05f * static_cast<float>(enh);
    const int32_t scaledSwordAtk = static_cast<int32_t>(std::lround(sw.baseAtk * enhMult));

    HeroComputedStats st;
    st.atk = std::max(1, static_cast<int32_t>(std::lround(24.0 + lv * 5.5)) + scaledSwordAtk + std::max(0, armorAtkBonus));
    st.def = std::max(1, static_cast<int32_t>(std::lround(8.0 + lv * 1.6)) + std::max(0, armorDefBonus));
    st.maxHp = std::max(120, 200 + lv * 28 + std::max(0, armorHpBonus));
    st.maxMp = std::max(60, 100 + lv * 10 + std::max(0, armorMpBonus));
    st.critRate = std::clamp(0.16f + static_cast<float>(sw.critBonusPct) * 0.01f, 0.05f, 0.75f);
    st.critDamage = 1.65f;
    st.armorPenPct = std::clamp(sw.armorPenPct, 0, 40);
    st.atkSpeedMult = sw.atkSpeedMult;
    st.moveSpeedMult = (sw.id == 1) ? 1.12f : ((sw.id == 4) ? 1.04f : ((sw.id == 5) ? 1.02f : 1.0f));
    st.skillDamageBonusPct = bloodMoonSet2pc ? 0.08f : 0.0f;
    return st;
}

void DifficultyBalanceEngine::beginEncounterRewardLock(uint64_t encounterId) {
    encounterLock_.encounterId = encounterId;
    encounterLock_.active = true;
    encounterLock_.lockedLevel = activeDifficulty();
}

void DifficultyBalanceEngine::clearEncounterRewardLock() {
    encounterLock_.active = false;
    encounterLock_.encounterId = 0;
    encounterLock_.lockedLevel = activeDifficulty();
}

int64_t DifficultyBalanceEngine::computeScaledReward(int64_t baseAmount, RewardCategory category) const {
    if (baseAmount <= 0) return 0;
    if (!isUnifiedDifficultyActive()) return baseAmount;

    // Never scale shop trades, refunds, save conversions, or unique progression rewards
    if (category == RewardCategory::SHOP_TRADE_XU ||
        category == RewardCategory::REFUND_XU ||
        category == RewardCategory::SAVE_CONVERSION_XU ||
        category == RewardCategory::UNIQUE_REWARD) {
        return baseAmount;
    }

    const DifficultyLevel effectiveLv = encounterLock_.active ? encounterLock_.lockedLevel : activeDifficulty();
    const DifficultyProfile& prof = config_.profile(effectiveLv);
    const bool isExp = (category == RewardCategory::COMBAT_MOB_EXP ||
                        category == RewardCategory::COMBAT_BOSS_EXP ||
                        category == RewardCategory::QUEST_EXP);
    const int32_t pct = isExp ? prof.expPct : prof.xuPct;
    return safeScaleInt64(baseAmount, pct);
}

SwordHitEvalResult DifficultyBalanceEngine::evaluateSwordHit(
    const SwordHitEvalInput& in,
    BossCcState* bossCcState) {
    SwordHitEvalResult res;
    if (in.heroAtk <= 0) return res;

    // Anti multi-trigger deduplication for same hitInstanceId
    if (in.hitInstanceId != 0) {
        if (seenHitIds_.find(in.hitInstanceId) != seenHitIds_.end()) {
            res.deduplicatedHit = true;
            return res;
        }
        if (seenHitIds_.size() > 512) {
            seenHitIds_.clear();
        }
        seenHitIds_.insert(in.hitInstanceId);
    }

    // Mumutaro normal sword immunity preserved; Blood Moon Sword (5) or Awakening bypasses
    if (in.isMumutaro && in.mumutaroNormalSwordImmune) {
        if (in.swordId != 5 && !in.awakeningActive) {
            res.blockedByImmunity = true;
            res.finalDamage = 0;
            return res;
        }
    }

    const SwordBalanceProfile& sw = config_.swordProfile(in.swordId);
    // Armor penetration reduces effective target DEF safely (never divides by 0)
    const float effectiveDef = std::max(0.0f, static_cast<float>(std::max(0, in.targetDef)) *
                                              (1.0f - static_cast<float>(sw.armorPenPct) * 0.01f));
    const float mit = 100.0f / (100.0f + effectiveDef);

    // Direction symmetry: facingDir (+1 or -1) NEVER biases damage
    float dmg = static_cast<float>(in.heroAtk) * mit;
    dmg *= (in.targetCount > 1) ? sw.multiTargetMult : sw.singleTargetMult;

    if (in.isComboFinisher) dmg *= 1.30f;
    if (in.perfectDodgeBuff) dmg *= 1.30f;
    if (in.awakeningActive) dmg *= 1.25f;

    const int32_t critPct = std::clamp(10 + sw.critBonusPct + (in.awakeningActive ? 12 : 0), 5, 75);
    const int32_t roll = static_cast<int32_t>(in.rollSeed % 100u);
    if (roll < critPct) {
        res.isCrit = true;
        dmg *= 1.50f;
    }

    res.finalDamage = std::max(1, static_cast<int32_t>(std::lround(dmg)));
    if (sw.dotDpsRatio > 0.0f) {
        res.dotDamageTotal = std::max(1, static_cast<int32_t>(std::lround(res.finalDamage * sw.dotDpsRatio)));
    }

    // CC with Diminishing Returns on Bosses (prevents permanent stunlock/freeze-lock)
    if (sw.ccDurationSec > 0.0f) {
        if (in.targetIsBoss && bossCcState != nullptr) {
            const auto& dr = config_.guardrails().bossCcDr;
            if (bossCcState->immune || bossCcState->consecutiveApplications >= 3) {
                res.appliedCcSec = 0.0f;
                res.ccBlockedByDr = true;
                bossCcState->immune = true;
            } else {
                const float mult = dr[static_cast<size_t>(bossCcState->consecutiveApplications)];
                res.appliedCcSec = sw.ccDurationSec * mult;
                bossCcState->consecutiveApplications += 1;
                bossCcState->resetTimerSec = config_.guardrails().bossCcImmunityResetSec;
                if (bossCcState->consecutiveApplications >= 3) {
                    bossCcState->immune = true;
                }
            }
        } else {
            res.appliedCcSec = sw.ccDurationSec;
        }
    }

    // Capped Lifesteal (Blood Moon Sword + Awakening cannot create infinite sustain loop)
    const float rawLsPct = sw.lifestealPct + (in.awakeningActive ? 0.05f : 0.0f);
    if (rawLsPct > 0.0f && in.heroMaxHp > 0) {
        const auto& gr = config_.guardrails();
        const bool cdReady = (in.elapsedSec - lastBloodMoonHealTimeSec_) >= gr.bloodMoonLifestealInternalCdSec;
        const float capPct = in.awakeningActive ? gr.maxTotalLifestealPctMaxHpPerSec
                                                : gr.bloodMoonLifestealPctMaxHpPerSec;
        const int32_t maxWindowHeal = std::max(1, static_cast<int32_t>(std::lround(in.heroMaxHp * capPct)));
        const int32_t remainingBudget = std::max(0, maxWindowHeal - lifestealHealedInWindow_);

        if (cdReady && remainingBudget > 0) {
            const int32_t desired = std::max(1, static_cast<int32_t>(std::lround(res.finalDamage * rawLsPct)));
            res.lifestealHealed = std::min(desired, remainingBudget);
            lifestealHealedInWindow_ += res.lifestealHealed;
            lastBloodMoonHealTimeSec_ = in.elapsedSec;
        }
    }

    return res;
}

void DifficultyBalanceEngine::tickCombatTimers(float dtSec, BossCcState* bossCcState) {
    if (dtSec <= 0.0f) return;
    lifestealWindowAccumSec_ += dtSec;
    if (lifestealWindowAccumSec_ >= 1.0f) {
        lifestealWindowAccumSec_ = 0.0f;
        lifestealHealedInWindow_ = 0;
    }
    if (bossCcState != nullptr && bossCcState->resetTimerSec > 0.0f) {
        bossCcState->resetTimerSec = std::max(0.0f, bossCcState->resetTimerSec - dtSec);
        if (bossCcState->resetTimerSec <= 0.0f) {
            bossCcState->consecutiveApplications = 0;
            bossCcState->immune = false;
        }
    }
}

void DifficultyBalanceEngine::resetHitDeduplicationWindow() {
    seenHitIds_.clear();
    lifestealWindowAccumSec_ = 0.0f;
    lifestealHealedInWindow_ = 0;
    lastBloodMoonHealTimeSec_ = -10.0f;
}

SkillBalanceEvalResult DifficultyBalanceEngine::evaluateSkillCast(const SkillBalanceEvalInput& in) const {
    SkillBalanceEvalResult out;
    out.cloneDuplicatesExpOrLoot = false; // Strict invariant

    if (in.slotIndex < 0 || in.slotIndex >= 4) {
        out.blockReason = "INVALID_SKILL_SLOT";
        return out;
    }
    if (in.skillLevel <= 0 || in.skillLevel > 5) {
        out.blockReason = "SKILL_NOT_UNLOCKED";
        return out;
    }
    if (in.currentCooldownSec > 0.0f) {
        out.blockReason = "ON_COOLDOWN";
        return out;
    }

    const RawSkillRow& row = kSkillTable[in.slotIndex][in.skillLevel];
    if (in.currentMp < row.mp) {
        out.blockReason = "INSUFFICIENT_MP";
        return out;
    }
    if (in.slotIndex == 3 && in.currentRage < 100.0f) {
        out.blockReason = "INSUFFICIENT_RAGE";
        return out;
    }

    const SwordBalanceProfile& sw = config_.swordProfile(in.swordId);
    // Modest elemental synergy (+8%) when sword element matches skill theme, never broken
    float synergy = 1.0f;
    if ((in.slotIndex == 0 && sw.id == 4) ||  // Key 1 Loi Dinh + Loi Thien Kiem
        (in.slotIndex == 1 && sw.id == 3) ||  // Key 3 Hoa Long + Hoa Long Kiem
        (in.slotIndex == 3 && sw.id == 5)) {  // Key 9 Huyet Nguyet + Kiem Huyet Nguyet
        synergy = 1.08f;
    }
    const float setMult = in.hasBloodMoonSet2pc ? 1.08f : 1.0f;
    const int32_t safeTargets = std::clamp(in.targetCount, 1, 5);
    // Controlled AoE scaling (Lv5 Key 1 chains max 2 targets, Key 3 hits group with 0.85 per extra target)
    float multiFactor = 1.0f;
    if (in.slotIndex == 0 && row.lv5Special && safeTargets > 1) {
        multiFactor = 1.35f; // max 2 targets chain, anti-loop
    } else if (in.slotIndex == 1 && safeTargets > 1) {
        multiFactor = 1.0f + 0.25f * static_cast<float>(std::min(safeTargets - 1, 3));
    }

    out.allowed = true;
    out.finalDamage = std::max(1, static_cast<int32_t>(std::lround(row.dmg * synergy * setMult * multiFactor)));
    out.mpSpent = row.mp;
    out.cooldownAppliedSec = row.cd;
    out.rageConsumed = (in.slotIndex == 3);
    out.lv5SpecialActive = row.lv5Special;
    out.cloneDuplicatesExpOrLoot = false;
    return out;
}

} // namespace difficulty
} // namespace ns3
