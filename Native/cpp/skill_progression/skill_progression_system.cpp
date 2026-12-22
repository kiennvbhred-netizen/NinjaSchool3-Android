#include "skill_progression_system.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#include <algorithm>
#include <cstdlib>

namespace ns3 {
namespace skills {

namespace {
bool extractIntAfter(const std::string& s, size_t start, const char* key, int32_t& out, size_t& outPos) {
    const size_t k = s.find(key, start);
    if (k == std::string::npos) return false;
    const size_t c = s.find(':', k);
    if (c == std::string::npos) return false;
    size_t p = c + 1;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
    char* endPtr = nullptr;
    const long v = std::strtol(s.c_str() + p, &endPtr, 10);
    if (endPtr == s.c_str() + p) return false;
    out = static_cast<int32_t>(v);
    outPos = static_cast<size_t>(endPtr - s.c_str());
    return true;
}

bool extractFloatAfter(const std::string& s, size_t start, const char* key, float& out, size_t& outPos) {
    const size_t k = s.find(key, start);
    if (k == std::string::npos) return false;
    const size_t c = s.find(':', k);
    if (c == std::string::npos) return false;
    size_t p = c + 1;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
    char* endPtr = nullptr;
    const float v = std::strtof(s.c_str() + p, &endPtr);
    if (endPtr == s.c_str() + p) return false;
    out = v;
    outPos = static_cast<size_t>(endPtr - s.c_str());
    return true;
}
} // namespace

SkillProgressionSystem::SkillProgressionSystem() {
    defs_[0] = {
        kSkillSlotLoiDinh, 1, "skill_loi_dinh_tram", "Lôi Đình Trảm",
        "quest_loi_an_so_khai", "Lôi Ấn Sơ Khai",
        "cde/icons/icon_skill1_loi_dinh.png", combat::ElementType::THUNDER,
        {{
            {0, 0,   0, 0.0f, false, ""},
            {1, 65,  24, 5.5f, false, ""},
            {2, 85,  24, 5.5f, false, ""},
            {3, 85,  19, 5.5f, false, ""},
            {4, 85,  19, 4.2f, false, ""},
            {5, 95,  19, 4.2f, true,  "cde/vfx/vfx_skill1_loi_dinh_lv5.png"}
        }}
    };

    defs_[1] = {
        kSkillSlotHoaLong, 3, "skill_hoa_long_kiem", "Hỏa Long Kiếm",
        "quest_long_hoa_truyen_thua", "Long Hỏa Truyền Thừa",
        "cde/icons/icon_skill3_hoa_long.png", combat::ElementType::FIRE,
        {{
            {0, 0,   0, 0.0f, false, ""},
            {1, 80,  30, 7.0f, false, ""},
            {2, 105, 30, 7.0f, false, ""},
            {3, 105, 24, 7.0f, false, ""},
            {4, 105, 24, 5.5f, false, ""},
            {5, 118, 24, 5.5f, true,  "cde/vfx/vfx_skill3_hoa_long_lv5.png"}
        }}
    };

    defs_[2] = {
        kSkillSlotAnhPhanThan, 7, "skill_anh_phan_than", "Ảnh Phân Thân",
        "quest_bong_duoi_trang", "Bóng Dưới Trăng",
        "cde/icons/icon_skill7_anh_phan_than.png", combat::ElementType::WIND,
        {{
            {0, 0,   0, 0.0f, false, ""},
            {1, 45,  32, 9.0f, false, ""},
            {2, 62,  32, 9.0f, false, ""},
            {3, 62,  25, 9.0f, false, ""},
            {4, 62,  25, 7.2f, false, ""},
            {5, 72,  25, 7.2f, true,  "cde/vfx/vfx_skill7_anh_phan_than_lv5.png"}
        }}
    };

    defs_[3] = {
        kSkillSlotHuyetNguyet, 9, "skill_huyet_nguyet_tram", "Huyết Nguyệt Trảm",
        "quest_tam_an_hop_nhat", "Tam Ấn Hợp Nhất",
        "cde/icons/icon_skill9_huyet_nguyet.png", combat::ElementType::BLOOD_MOON,
        {{
            {0, 0,   0, 0.0f, false, ""},
            {1, 110, 42, 11.0f, false, ""},
            {2, 140, 42, 11.0f, false, ""},
            {3, 140, 34, 11.0f, false, ""},
            {4, 140, 34, 8.8f,  false, ""},
            {5, 160, 34, 8.8f,  true,  "cde/vfx/vfx_skill9_huyet_nguyet_lv5.png"}
        }}
    };
}

bool SkillProgressionSystem::loadFromJsonText(const std::string& jsonText) {
    if (jsonText.empty()) return false;
    size_t cursor = 0;
    int slotsParsed = 0;
    for (int s = 0; s < 4; ++s) {
        int32_t slotIdx = -1;
        size_t pos = 0;
        if (!extractIntAfter(jsonText, cursor, "\"slot\"", slotIdx, pos)) break;
        if (slotIdx < 0 || slotIdx >= 4) break;
        cursor = pos;
        for (int lv = 0; lv <= 5; ++lv) {
            int32_t parsedLv = 0, dmg = 0, mp = 0;
            float cd = 0.0f;
            if (!extractIntAfter(jsonText, cursor, "\"lv\"", parsedLv, pos)) return false;
            cursor = pos;
            if (!extractIntAfter(jsonText, cursor, "\"dmg\"", dmg, pos)) return false;
            cursor = pos;
            if (!extractIntAfter(jsonText, cursor, "\"mp\"", mp, pos)) return false;
            cursor = pos;
            if (!extractFloatAfter(jsonText, cursor, "\"cdSec\"", cd, pos)) return false;
            cursor = pos;
            if (parsedLv >= 0 && parsedLv <= 5) {
                defs_[slotIdx].levels[parsedLv].level = parsedLv;
                defs_[slotIdx].levels[parsedLv].damage = dmg;
                defs_[slotIdx].levels[parsedLv].mpCost = mp;
                defs_[slotIdx].levels[parsedLv].cooldownSec = cd;
                defs_[slotIdx].levels[parsedLv].hasLv5Special = (parsedLv == 5);
            }
        }
        slotsParsed++;
    }
    jsonLoaded_ = (slotsParsed == 4);
    return jsonLoaded_;
}

const SkillDefinition* SkillProgressionSystem::definition(int32_t slotIndex) const {
    if (slotIndex < 0 || slotIndex >= 4) return nullptr;
    return &defs_[slotIndex];
}

SkillLevelStats SkillProgressionSystem::statsFor(int32_t slotIndex, int32_t level) const {
    const auto* d = definition(slotIndex);
    if (!d) return {};
    const int32_t lv = std::clamp(level, 0, kMaxSkillLevel);
    return d->levels[lv];
}

void SkillProgressionSystem::importLegacyUnlockedSkills(combat::UnifiedCombatSaveBlob& save, uint32_t legacySkillMask) const {
    for (int i = 0; i < 4; ++i) {
        if ((legacySkillMask & (1u << static_cast<uint32_t>(i))) != 0u) {
            if (save.skillLevels[i] < 1) {
                save.skillLevels[i] = 1;
            }
        }
    }
}

bool SkillProgressionSystem::unlockSkillViaQuest(
    int32_t slotIndex,
    combat::UnifiedCombatSaveBlob& save,
    SkillQuestContext& ctx,
    std::string& outNote) const {
    if (slotIndex < 0 || slotIndex >= 4) {
        outNote = "INVALID_SLOT";
        return false;
    }
    if (save.skillLevels[slotIndex] >= 1) {
        outNote = "ALREADY_UNLOCKED";
        return true;
    }
    if (slotIndex == kSkillSlotLoiDinh) {
        if (ctx.toyotomiTrialCleared || ctx.oshinVisitedOrPassed) {
            save.skillLevels[slotIndex] = 1;
            outNote = ctx.toyotomiTrialCleared ? "UNLOCKED_TOYOTOMI" : "UNLOCKED_OSHIN_CATCHUP";
            return true;
        }
        outNote = "NEEDS_OSHIN_TOYOTOMI";
        return false;
    }
    if (slotIndex == kSkillSlotHoaLong) {
        if (ctx.dragonFlameTrialCleared) {
            save.skillLevels[slotIndex] = 1;
            outNote = "UNLOCKED_LONG_HOA_NO_FEATHER_CONSUMED";
            return true;
        }
        outNote = "NEEDS_DRAGON_FLAME_TRIAL";
        return false;
    }
    if (slotIndex == kSkillSlotAnhPhanThan) {
        if (ctx.phongNguyetMasterCleared) {
            save.skillLevels[slotIndex] = 1;
            outNote = "UNLOCKED_LAO_MOC_SU";
            return true;
        }
        outNote = "NEEDS_LAO_MOC_SU_TRIAL";
        return false;
    }
    if (ctx.atMap109 && ctx.sealsOwned >= 3) {
        save.skillLevels[slotIndex] = 1;
        outNote = "UNLOCKED_TAM_AN_SEALS_PRESERVED";
        return true;
    }
    outNote = "NEEDS_MAP109_AND_3_SEALS";
    return false;
}

bool SkillProgressionSystem::grantSkillPoint(combat::UnifiedCombatSaveBlob& save, int32_t amount) const {
    if (amount <= 0) return false;
    const int32_t next = std::min(kTotalMaxSkillPoints, save.skillPointsEarned + amount);
    if (next == save.skillPointsEarned) return false;
    save.skillPointsEarned = next;
    return true;
}

bool SkillProgressionSystem::upgradeSkill(int32_t slotIndex, combat::UnifiedCombatSaveBlob& save, std::string& outReason) const {
    if (slotIndex < 0 || slotIndex >= 4) {
        outReason = "INVALID_SLOT";
        return false;
    }
    if (save.skillLevels[slotIndex] <= 0) {
        outReason = "SKILL_NOT_LEARNED";
        return false;
    }
    if (save.skillLevels[slotIndex] >= kMaxSkillLevel) {
        outReason = "ALREADY_MAX_LEVEL";
        return false;
    }
    if (save.availableSkillPoints() <= 0) {
        outReason = "NO_SKILL_POINTS";
        return false;
    }
    save.skillLevels[slotIndex]++;
    save.skillPointsSpent++;
    outReason = "UPGRADED";
    return true;
}

SkillCastResult SkillProgressionSystem::castSkill(
    int32_t slotIndex,
    const combat::UnifiedCombatSaveBlob& save,
    combat::CombatActorState& player,
    bool isTrialPreviewMode) const {
    SkillCastResult res;
    res.slotIndex = slotIndex;
    res.cloneDuplicatesExpOrLoot = false;

    if (!combat::isUnifiedCombatActive()) {
        res.failReason = "UNIFIED_COMBAT_OFF";
        return res;
    }
    if (slotIndex < 0 || slotIndex >= 4) {
        res.failReason = "INVALID_SLOT";
        return res;
    }

    const int32_t effectiveLv = isTrialPreviewMode ? std::max(1, save.skillLevels[slotIndex]) : save.skillLevels[slotIndex];
    if (effectiveLv <= 0) {
        res.failReason = "SKILL_LOCKED_LV0";
        return res;
    }
    if (player.skillCooldownSec[slotIndex] > 0.0f) {
        res.failReason = "ON_COOLDOWN";
        return res;
    }

    // FIX1 (CodexAudit P0): Skill 9 (Huyết Nguyệt Trảm) MUST require full Rage (100) and consume it ONCE.
    if (slotIndex == kSkillSlotHuyetNguyet && !isTrialPreviewMode) {
        if (player.rage + 1e-4f < kSkill9RequiredRage) {
            res.failReason = "INSUFFICIENT_RAGE";
            return res;
        }
    }

    const SkillLevelStats st = statsFor(slotIndex, effectiveLv);
    if (!isTrialPreviewMode && player.mp < st.mpCost) {
        res.failReason = "INSUFFICIENT_MP";
        return res;
    }

    if (!isTrialPreviewMode) {
        player.mp -= st.mpCost;
        if (slotIndex == kSkillSlotHuyetNguyet) {
            player.rage = 0.0f; // Consumed exactly once!
            res.rageConsumed = true;
        }
    }
    player.skillCooldownSec[slotIndex] = st.cooldownSec;

    res.castSucceeded = true;
    res.level = effectiveLv;
    res.damageDealt = st.damage;
    res.mpSpent = isTrialPreviewMode ? 0 : st.mpCost;
    res.cooldownAppliedSec = st.cooldownSec;
    res.lv5SpecialTriggered = st.hasLv5Special;
    res.vfxAsset = st.lv5VfxAsset;

    // Multi-hit cadence per skill (actual damage & lifesteal resolved ONLY on target contact!)
    if (slotIndex == kSkillSlotLoiDinh) {
        res.plannedHitCount = st.hasLv5Special ? 2 : 1;
        res.lv5ChainOrEchoCount = st.hasLv5Special ? 2 : 0;
    } else if (slotIndex == kSkillSlotHoaLong) {
        res.plannedHitCount = st.hasLv5Special ? 3 : 2;
        res.lv5ChainOrEchoCount = st.hasLv5Special ? 1 : 0;
    } else if (slotIndex == kSkillSlotAnhPhanThan) {
        res.plannedHitCount = st.hasLv5Special ? 2 : 1;
        res.lv5ChainOrEchoCount = st.hasLv5Special ? 2 : 0;
    } else if (slotIndex == kSkillSlotHuyetNguyet) {
        // NEVER heal here! Healing happens strictly in resolveSkillHitContact() when hitting live targets.
        res.plannedHitCount = st.hasLv5Special ? 3 : 2;
        res.lv5ChainOrEchoCount = st.hasLv5Special ? 1 : 0;
    }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    {
        static int64_t sSkillAudioTick = 1000;
        sSkillAudioTick += 120;
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SKILL_CAST, slotIndex, effectiveLv, sSkillAudioTick, 0);
        if (res.lv5SpecialTriggered && slotIndex != kSkillSlotHuyetNguyet) {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SKILL_LV5_PROC, slotIndex, effectiveLv, sSkillAudioTick + 1, 0);
        }
    }
#endif
    return res;
}

SkillHitContactResult SkillProgressionSystem::resolveSkillHitContact(
    int32_t slotIndex,
    int32_t level,
    int32_t actualTargetHits,
    combat::CombatActorState& player) const {
    SkillHitContactResult out;
    if (slotIndex < 0 || slotIndex >= 4 || level <= 0 || actualTargetHits <= 0) {
        return out; // Miss or invalid -> ZERO damage, ZERO healing!
    }
    const SkillLevelStats st = statsFor(slotIndex, level);
    const int32_t clampedHits = std::min(actualTargetHits, (slotIndex == kSkillSlotHuyetNguyet && st.hasLv5Special) ? 3 : 2);
    out.contactsConfirmed = clampedHits;
    // Distribute total skill damage across hits + Lv5 Eclipse Echo bonus on final hit
    int32_t perHit = std::max(1, st.damage / std::max(1, clampedHits));
    out.totalContactDamage = perHit * clampedHits;

    if (slotIndex == kSkillSlotHuyetNguyet && st.hasLv5Special) {
        out.lv5EchoTriggered = true;
        const int32_t echoBonus = std::max(1, st.damage / 4); // Single capped echo
        out.totalContactDamage += echoBonus;
        // 10% lifesteal strictly on confirmed target contact damage
        out.lifestealHealed = std::max(1, out.totalContactDamage / 10);
        player.hp = std::min(player.maxHp, player.hp + out.lifestealHealed);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        {
            static int64_t sLv5HitTick = 2000;
            sLv5HitTick += 120;
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SKILL_LV5_PROC, slotIndex, level, sLv5HitTick, 0);
        }
#endif
    }
    return out;
}

} // namespace skills
} // namespace ns3
