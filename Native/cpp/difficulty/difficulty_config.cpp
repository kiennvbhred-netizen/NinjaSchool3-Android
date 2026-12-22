#include "difficulty_config.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ns3 {
namespace difficulty {

namespace {

bool extractNumberInSlice(const std::string& slice, const char* key, double& outVal) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = slice.find(needle);
    if (pos == std::string::npos) return false;
    pos = slice.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < slice.size() && (slice[pos] == ' ' || slice[pos] == '\t' || slice[pos] == '\n' || slice[pos] == '\r')) {
        pos++;
    }
    if (pos >= slice.size()) return false;
    char* endPtr = nullptr;
    const double v = std::strtod(slice.c_str() + pos, &endPtr);
    if (endPtr == slice.c_str() + pos || !std::isfinite(v)) return false;
    outVal = v;
    return true;
}

bool extractObjectBlockByCode(const std::string& json, const char* codeVal, std::string& outBlock) {
    const std::string needle = std::string("\"code\"") ;
    size_t pos = 0;
    while ((pos = json.find(needle, pos)) != std::string::npos) {
        size_t qPos = json.find(std::string("\"") + codeVal + "\"", pos + needle.size());
        size_t nlPos = json.find('\n', pos);
        if (qPos != std::string::npos && (nlPos == std::string::npos || qPos < nlPos)) {
            // Walk back to '{' and forward to matching '}'
            size_t open = json.rfind('{', pos);
            if (open == std::string::npos) return false;
            int depth = 0;
            for (size_t i = open; i < json.size(); ++i) {
                if (json[i] == '{') depth++;
                else if (json[i] == '}') {
                    depth--;
                    if (depth == 0) {
                        outBlock = json.substr(open, i - open + 1);
                        return true;
                    }
                }
            }
            return false;
        }
        pos += needle.size();
    }
    return false;
}

int32_t clampPct(double v, int32_t lo, int32_t hi, int32_t fallback) {
    if (!std::isfinite(v) || v < lo || v > hi) return fallback;
    return static_cast<int32_t>(std::lround(v));
}

float clampFloat(double v, float lo, float hi, float fallback) {
    if (!std::isfinite(v) || v < lo || v > hi) return fallback;
    return static_cast<float>(v);
}

} // namespace

DifficultyConfigStore::DifficultyConfigStore() {
    resetToDefaults();
}

void DifficultyConfigStore::resetToDefaults() {
    profiles_[0] = {
        DifficultyLevel::EASY, "EASY", "DỄ", "Hành trình cốt truyện",
        "Khám phá cốt truyện nhẹ nhàng, báo đòn rộng và phần thưởng dồi dào.",
        "EXP +20% • Xu thưởng +20%",
        75, 70, 80, 70, 120, 120, 1.28f, 0.65f, 0.85f, 2, true
    };
    profiles_[1] = {
        DifficultyLevel::NORMAL, "NORMAL", "THƯỜNG", "Trải nghiệm tiêu chuẩn",
        "Cân bằng chuẩn giữa cốt truyện, né đòn và thử thách của Huyết Nguyệt.",
        "EXP 100% • Xu thưởng 100%",
        100, 100, 100, 100, 100, 100, 1.00f, 1.00f, 1.00f, 3, true
    };
    profiles_[2] = {
        DifficultyLevel::HARD, "HARD", "KHÓ", "Thử thách nhẫn giả thành thạo",
        "Boss chủ động, đòn đánh hiểm hóc, đòi hỏi né hoàn hảo và chọn kiếm chuẩn.",
        "EXP +10% • Xu thưởng +15%",
        130, 135, 125, 140, 110, 115, 0.85f, 1.25f, 1.22f, 4, true
    };

    swords_[0] = {0, "weapon_katana", "Kiếm Katana", 24, 1.00f, 48.0f, 5, 5, 0.00f, 0.00f, 0.00f, 1.00f, 1.00f};
    swords_[1] = {1, "weapon_phong_kiem", "Phong Kiếm", 30, 1.14f, 52.0f, 8, 6, 0.00f, 0.20f, 0.00f, 1.02f, 1.12f};
    swords_[2] = {2, "weapon_han_bang_kiem", "Hàn Băng Kiếm", 34, 0.98f, 52.0f, 8, 8, 0.05f, 1.80f, 0.00f, 1.00f, 1.08f};
    swords_[3] = {3, "weapon_hoa_long_kiem", "Hỏa Long Kiếm", 38, 0.96f, 56.0f, 10, 10, 0.22f, 3.00f, 0.00f, 1.04f, 1.24f};
    swords_[4] = {4, "weapon_loi_thien_kiem", "Lôi Thiên Kiếm", 40, 1.06f, 50.0f, 18, 18, 0.06f, 0.70f, 0.00f, 1.18f, 0.96f};
    swords_[5] = {5, "weapon_huyet_nguyet_kiem", "Kiếm Huyết Nguyệt", 44, 1.04f, 58.0f, 12, 14, 0.14f, 2.50f, 0.06f, 1.12f, 1.14f};

    guardrails_ = BalanceGuardrails{};
    loadedFromJson_ = false;
}

bool DifficultyConfigStore::loadDifficultyProfilesJson(const std::string& jsonText, std::string* outError) {
    if (jsonText.empty() || jsonText.find('{') == std::string::npos || jsonText.find("\"profiles\"") == std::string::npos) {
        if (outError) *outError = "INVALID_OR_EMPTY_DIFFICULTY_JSON";
        return false;
    }

    // Validate brace balance to reject truncated/malformed JSON
    int depth = 0;
    for (char c : jsonText) {
        if (c == '{') depth++;
        else if (c == '}') {
            depth--;
            if (depth < 0) {
                if (outError) *outError = "MALFORMED_JSON_BRACES";
                return false;
            }
        }
    }
    if (depth != 0) {
        if (outError) *outError = "TRUNCATED_JSON";
        return false;
    }

    std::array<DifficultyProfile, 3> parsed = profiles_;
    const char* codes[3] = {"EASY", "NORMAL", "HARD"};
    int foundCount = 0;
    for (int i = 0; i < 3; ++i) {
        std::string block;
        if (!extractObjectBlockByCode(jsonText, codes[i], block)) {
            continue;
        }
        foundCount++;
        double v = 0.0;
        if (extractNumberInSlice(block, "mobHpPct", v))
            parsed[i].mobHpPct = clampPct(v, 50, 200, parsed[i].mobHpPct);
        if (extractNumberInSlice(block, "mobDamagePct", v))
            parsed[i].mobDamagePct = clampPct(v, 50, 200, parsed[i].mobDamagePct);
        if (extractNumberInSlice(block, "bossHpPct", v))
            parsed[i].bossHpPct = clampPct(v, 50, 200, parsed[i].bossHpPct);
        if (extractNumberInSlice(block, "bossDamagePct", v))
            parsed[i].bossDamagePct = clampPct(v, 50, 200, parsed[i].bossDamagePct);
        if (extractNumberInSlice(block, "expPct", v))
            parsed[i].expPct = clampPct(v, 50, 200, parsed[i].expPct);
        if (extractNumberInSlice(block, "xuPct", v))
            parsed[i].xuPct = clampPct(v, 50, 200, parsed[i].xuPct);
        if (extractNumberInSlice(block, "telegraphTimeMult", v))
            parsed[i].telegraphTimeMult = clampFloat(v, 0.75f, 1.50f, parsed[i].telegraphTimeMult);
        if (extractNumberInSlice(block, "mobGroupAggressionMult", v))
            parsed[i].mobGroupAggressionMult = clampFloat(v, 0.50f, 1.50f, parsed[i].mobGroupAggressionMult);
        if (extractNumberInSlice(block, "bossAggressionMult", v))
            parsed[i].bossAggressionMult = clampFloat(v, 0.70f, 1.40f, parsed[i].bossAggressionMult);
        if (extractNumberInSlice(block, "maxSimultaneousMobAttackers", v))
            parsed[i].maxSimultaneousMobAttackers = clampPct(v, 1, 6, parsed[i].maxSimultaneousMobAttackers);
        parsed[i].preserveAllBossPhases = true;
    }

    if (foundCount != 3) {
        if (outError) *outError = "MISSING_DIFFICULTY_PROFILE_ENTRIES";
        return false;
    }

    double floorVal = 0.0;
    if (extractNumberInSlice(jsonText, "minTelegraphSecFloor", floorVal)) {
        guardrails_.minTelegraphSecFloor = clampFloat(floorVal, 0.35f, 0.80f, 0.38f);
    }
    // Physics Hz & animation speed are strict invariants
    guardrails_.physicsStepHzInvariant = 60;
    guardrails_.animationSpeedInvariant = 1.0f;

    profiles_ = parsed;
    loadedFromJson_ = true;
    return true;
}

bool DifficultyConfigStore::loadBalanceProfilesJson(const std::string& jsonText, std::string* outError) {
    if (jsonText.empty() || jsonText.find("\"swords\"") == std::string::npos) {
        if (outError) *outError = "INVALID_OR_EMPTY_BALANCE_JSON";
        return false;
    }
    int depth = 0;
    for (char c : jsonText) {
        if (c == '{') depth++;
        else if (c == '}') {
            depth--;
            if (depth < 0) {
                if (outError) *outError = "MALFORMED_BALANCE_JSON";
                return false;
            }
        }
    }
    if (depth != 0) {
        if (outError) *outError = "TRUNCATED_BALANCE_JSON";
        return false;
    }

    double v = 0.0;
    if (extractNumberInSlice(jsonText, "maxTotalLifestealPctMaxHpPerSec", v))
        guardrails_.maxTotalLifestealPctMaxHpPerSec = clampFloat(v, 0.01f, 0.10f, 0.065f);
    if (extractNumberInSlice(jsonText, "bloodMoonSwordLifestealPctMaxHpPerSec", v))
        guardrails_.bloodMoonLifestealPctMaxHpPerSec = clampFloat(v, 0.01f, 0.08f, 0.045f);
    if (extractNumberInSlice(jsonText, "bloodMoonLifestealInternalCdSec", v))
        guardrails_.bloodMoonLifestealInternalCdSec = clampFloat(v, 0.15f, 2.0f, 0.35f);
    if (extractNumberInSlice(jsonText, "bossCcImmunityResetSec", v))
        guardrails_.bossCcImmunityResetSec = clampFloat(v, 4.0f, 20.0f, 8.0f);
    guardrails_.cloneDuplicatesExpOrLoot = false;
    return true;
}

const DifficultyProfile& DifficultyConfigStore::profile(DifficultyLevel lv) const {
    const int idx = static_cast<int>(lv);
    if (idx < 0 || idx > 2) return profiles_[1];
    return profiles_[idx];
}

const SwordBalanceProfile& DifficultyConfigStore::swordProfile(int32_t swordId) const {
    if (swordId < 0 || swordId >= 6) return swords_[0];
    return swords_[swordId];
}

} // namespace difficulty
} // namespace ns3
