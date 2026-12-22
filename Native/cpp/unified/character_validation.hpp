#pragma once

#include "expansion_hero_snapshot.hpp"
#include "original_hero_snapshot.hpp"
#include "unified_types.hpp"
#include <vector>

namespace ns3unified {

struct ValidationResult {
    bool valid = true;
    std::vector<ValidationIssue> issues;

    void addError(const std::string& src, const std::string& field, const std::string& msg) {
        valid = false;
        issues.push_back({"ERROR", src, field, msg});
    }

    void addWarning(const std::string& src, const std::string& field, const std::string& msg) {
        issues.push_back({"WARNING", src, field, msg});
    }
};

class CharacterValidation {
public:
    static constexpr int32_t MAX_SANE_HP = 10000000;
    static constexpr int32_t MAX_SANE_MP = 10000000;
    static constexpr int32_t MAX_SANE_MONEY = 2000000000;

    static ValidationResult validateOriginal(const OriginalHeroSnapshot& orig);
    static ValidationResult validateExpansion(const ExpansionHeroSnapshot& exp);

    // Safe addition checking int32_t overflow
    static bool safeAddInt32(int32_t a, int32_t b, int32_t& out);
};

} // namespace ns3unified
