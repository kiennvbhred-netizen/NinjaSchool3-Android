#pragma once

#include "unified_character_profile.hpp"
#include <string>
#include <vector>

namespace ns3unified {

struct FieldMappingEntry {
    std::string fieldName;
    std::string category;
    std::string originalSource;
    std::string expansionSource;
    std::string originalValue;
    std::string expansionValue;
    std::string proposedValue;
    FieldSource chosenSource = FieldSource::NONE;
    FieldStatus status = FieldStatus::MISSING;
    std::string note;
};

class CharacterFieldMapper {
public:
    // Produces a full structured attribute mapping report across all groups A..F.
    static std::vector<FieldMappingEntry> buildFieldMapping(const OriginalHeroSnapshot& orig,
                                                            const ExpansionHeroSnapshot& exp,
                                                            const UnifiedCharacterProfile& unified);
};

} // namespace ns3unified
