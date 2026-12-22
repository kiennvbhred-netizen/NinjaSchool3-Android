#pragma once
#include "difficulty_types.hpp"
#include <array>
#include <string>

namespace ns3 {
namespace difficulty {

class DifficultyConfigStore {
public:
    DifficultyConfigStore();

    void resetToDefaults();

    // Parse JSON safely: invalid/malformed/out-of-bounds values fall back cleanly to safe defaults.
    bool loadDifficultyProfilesJson(const std::string& jsonText, std::string* outError = nullptr);
    bool loadBalanceProfilesJson(const std::string& jsonText, std::string* outError = nullptr);

    const DifficultyProfile& profile(DifficultyLevel lv) const;
    const SwordBalanceProfile& swordProfile(int32_t swordId) const;
    const BalanceGuardrails& guardrails() const { return guardrails_; }
    bool isLoadedFromJson() const { return loadedFromJson_; }

private:
    std::array<DifficultyProfile, 3> profiles_;
    std::array<SwordBalanceProfile, 6> swords_;
    BalanceGuardrails guardrails_;
    bool loadedFromJson_ = false;
};

} // namespace difficulty
} // namespace ns3
