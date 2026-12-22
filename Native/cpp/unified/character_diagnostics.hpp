#pragma once

#include "character_field_mapper.hpp"
#include "unified_character_profile.hpp"
#include <string>
#include <vector>

namespace ns3unified {

class CharacterDiagnostics {
public:
    static std::string escapeJson(const std::string& s);
    static std::string toProfileJson(const UnifiedCharacterProfile& u);
    static std::string toConflictsJson(const UnifiedCharacterProfile& u);
    static std::string toValidationReportJson(const UnifiedCharacterProfile& u);
    static std::string toFieldMappingCsv(const std::vector<FieldMappingEntry>& rows);
};

} // namespace ns3unified
