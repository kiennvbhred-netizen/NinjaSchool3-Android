#include "character_diagnostics.hpp"
#include <sstream>

namespace ns3unified {

std::string CharacterDiagnostics::escapeJson(const std::string& s) {
    std::ostringstream oss;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\n': oss << "\\n"; break;
            case '\r': oss << "\\r"; break;
            case '\t': oss << "\\t"; break;
            default:   oss << static_cast<char>(c); break;
        }
    }
    return oss.str();
}

namespace {

std::string csvEscape(const std::string& s) {
    if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += "\"";
    return out;
}

template <typename T>
void writeTrackedIntJson(std::ostringstream& oss, const std::string& key, const TrackedField<T>& f, bool comma) {
    oss << "    \"" << key << "\": {"
        << "\"hasValue\": " << (f.hasValue ? "true" : "false") << ", "
        << "\"value\": " << (f.hasValue ? std::to_string(static_cast<int64_t>(f.value)) : "null") << ", "
        << "\"source\": \"" << fieldSourceToString(f.source) << "\", "
        << "\"status\": \"" << fieldStatusToString(f.status) << "\", "
        << "\"note\": \"" << CharacterDiagnostics::escapeJson(f.note) << "\""
        << "}" << (comma ? ",\n" : "\n");
}

void writeTrackedBoolJson(std::ostringstream& oss, const std::string& key, const TrackedField<bool>& f, bool comma) {
    oss << "    \"" << key << "\": {"
        << "\"hasValue\": " << (f.hasValue ? "true" : "false") << ", "
        << "\"value\": " << (f.hasValue ? (f.value ? "true" : "false") : "null") << ", "
        << "\"source\": \"" << fieldSourceToString(f.source) << "\", "
        << "\"status\": \"" << fieldStatusToString(f.status) << "\", "
        << "\"note\": \"" << CharacterDiagnostics::escapeJson(f.note) << "\""
        << "}" << (comma ? ",\n" : "\n");
}

void writeTrackedStrJson(std::ostringstream& oss, const std::string& key, const TrackedField<std::string>& f, bool comma) {
    oss << "    \"" << key << "\": {"
        << "\"hasValue\": " << (f.hasValue ? "true" : "false") << ", "
        << "\"value\": " << (f.hasValue ? ("\"" + CharacterDiagnostics::escapeJson(f.value) + "\"") : "null") << ", "
        << "\"source\": \"" << fieldSourceToString(f.source) << "\", "
        << "\"status\": \"" << fieldStatusToString(f.status) << "\", "
        << "\"note\": \"" << CharacterDiagnostics::escapeJson(f.note) << "\""
        << "}" << (comma ? ",\n" : "\n");
}

} // namespace

std::string CharacterDiagnostics::toProfileJson(const UnifiedCharacterProfile& u) {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"mode\": \"READ_ONLY_DRY_RUN\",\n";
    oss << "  \"isDryRunOnly\": " << (u.isDryRunOnly ? "true" : "false") << ",\n";
    oss << "  \"identityRelation\": \"" << identityRelationToString(u.identityRelation) << "\",\n";
    oss << "  \"inputsValid\": " << (u.inputsValid ? "true" : "false") << ",\n";
    oss << "  \"eligibleForComparison\": " << (u.eligibleForComparison ? "true" : "false") << ",\n";
    oss << "  \"eligibleForMerge\": " << (u.eligibleForMerge ? "true" : "false") << ",\n";
    oss << "  \"needsReconciliation\": " << (u.needsReconciliation ? "true" : "false") << ",\n";
    oss << "  \"originalValid\": " << (u.originalValid ? "true" : "false") << ",\n";
    oss << "  \"expansionValid\": " << (u.expansionValid ? "true" : "false") << ",\n";
    oss << "  \"conflictCount\": " << u.conflicts.size() << ",\n";
    oss << "  \"validationIssueCount\": " << u.validationIssues.size() << ",\n";
    oss << "  \"deterministicFingerprint\": \"" << u.deterministicFingerprint << "\",\n";
    oss << "  \"fields\": {\n";
    writeTrackedStrJson(oss, "character_name", u.characterName, true);
    writeTrackedStrJson(oss, "character_id", u.characterId, true);
    writeTrackedBoolJson(oss, "is_new_character", u.isNewCharacter, true);
    writeTrackedIntJson(oss, "level", u.level, true);
    writeTrackedIntJson(oss, "exp", u.exp, true);
    writeTrackedIntJson(oss, "original_exp_threshold", u.originalExpThreshold, true);
    writeTrackedIntJson(oss, "original_exp_remaining", u.originalExpRemaining, true);
    writeTrackedIntJson(oss, "original_quest_stage_G62", u.originalQuestStageG62, true);
    writeTrackedBoolJson(oss, "original_base_game_completed", u.originalBaseGameCompleted, true);
    writeTrackedIntJson(oss, "expansion_quests_completed", u.expansionQuestsCompleted, true);
    writeTrackedIntJson(oss, "expansion_quests_skipped_bypass", u.expansionQuestsSkippedBypass, true);
    writeTrackedBoolJson(oss, "expansion_boss_defeated", u.expansionBossDefeated, true);
    writeTrackedIntJson(oss, "original_map_id", u.originalMapId, true);
    writeTrackedIntJson(oss, "expansion_map_id", u.expansionMapId, true);
    writeTrackedIntJson(oss, "hp", u.hp, true);
    writeTrackedIntJson(oss, "base_max_hp", u.baseMaxHp, true);
    writeTrackedIntJson(oss, "equipment_bonus_hp", u.equipmentBonusHp, true);
    writeTrackedIntJson(oss, "total_max_hp", u.totalMaxHp, true);
    writeTrackedIntJson(oss, "mp", u.mp, true);
    writeTrackedIntJson(oss, "base_max_mp", u.baseMaxMp, true);
    writeTrackedIntJson(oss, "equipment_bonus_mp", u.equipmentBonusMp, true);
    writeTrackedIntJson(oss, "total_max_mp", u.totalMaxMp, true);
    writeTrackedIntJson(oss, "rage", u.rage, true);
    writeTrackedBoolJson(oss, "awakened", u.awakened, true);
    writeTrackedBoolJson(oss, "alive", u.alive, true);
    writeTrackedIntJson(oss, "original_equipped_weapon", u.originalEquippedWeaponG78, true);
    writeTrackedIntJson(oss, "money", u.money, true);
    writeTrackedIntJson(oss, "hp_potions", u.hpPotions, true);
    writeTrackedIntJson(oss, "mp_potions", u.mpPotions, true);
    writeTrackedIntJson(oss, "blood_stones", u.bloodStones, false);
    oss << "  }\n";
    oss << "}\n";
    return oss.str();
}

std::string CharacterDiagnostics::toConflictsJson(const UnifiedCharacterProfile& u) {
    std::ostringstream oss;
    oss << "{\n  \"inputsValid\": " << (u.inputsValid ? "true" : "false")
        << ",\n  \"eligibleForComparison\": " << (u.eligibleForComparison ? "true" : "false")
        << ",\n  \"eligibleForMerge\": " << (u.eligibleForMerge ? "true" : "false")
        << ",\n  \"needsReconciliation\": " << (u.needsReconciliation ? "true" : "false")
        << ",\n  \"conflictCount\": " << u.conflicts.size() << ",\n  \"conflicts\": [\n";
    for (size_t i = 0; i < u.conflicts.size(); ++i) {
        const auto& c = u.conflicts[i];
        oss << "    {\"field\": \"" << escapeJson(c.fieldName)
            << "\", \"category\": \"" << escapeJson(c.category)
            << "\", \"originalValue\": \"" << escapeJson(c.originalValue)
            << "\", \"expansionValue\": \"" << escapeJson(c.expansionValue)
            << "\", \"status\": \"" << fieldStatusToString(c.status)
            << "\", \"reason\": \"" << escapeJson(c.reason)
            << "\", \"policyRule\": \"" << escapeJson(c.policyRule) << "\"}"
            << (i + 1 < u.conflicts.size() ? ",\n" : "\n");
    }
    oss << "  ]\n}\n";
    return oss.str();
}

std::string CharacterDiagnostics::toValidationReportJson(const UnifiedCharacterProfile& u) {
    std::ostringstream oss;
    oss << "{\n  \"inputsValid\": " << (u.inputsValid ? "true" : "false")
        << ",\n  \"eligibleForComparison\": " << (u.eligibleForComparison ? "true" : "false")
        << ",\n  \"eligibleForMerge\": " << (u.eligibleForMerge ? "true" : "false")
        << ",\n  \"originalValid\": " << (u.originalValid ? "true" : "false")
        << ",\n  \"expansionValid\": " << (u.expansionValid ? "true" : "false")
        << ",\n  \"hasBlockingErrors\": " << (u.hasBlockingErrors() ? "true" : "false")
        << ",\n  \"issues\": [\n";
    for (size_t i = 0; i < u.validationIssues.size(); ++i) {
        const auto& iss = u.validationIssues[i];
        oss << "    {\"severity\": \"" << escapeJson(iss.severity)
            << "\", \"source\": \"" << escapeJson(iss.source)
            << "\", \"field\": \"" << escapeJson(iss.fieldName)
            << "\", \"message\": \"" << escapeJson(iss.message) << "\"}"
            << (i + 1 < u.validationIssues.size() ? ",\n" : "\n");
    }
    oss << "  ]\n}\n";
    return oss.str();
}

std::string CharacterDiagnostics::toFieldMappingCsv(const std::vector<FieldMappingEntry>& rows) {
    std::ostringstream oss;
    oss << "field_name,category,original_source,expansion_source,original_value,expansion_value,proposed_value,chosen_source,status,note\n";
    for (const auto& r : rows) {
        oss << csvEscape(r.fieldName) << ","
            << csvEscape(r.category) << ","
            << csvEscape(r.originalSource) << ","
            << csvEscape(r.expansionSource) << ","
            << csvEscape(r.originalValue) << ","
            << csvEscape(r.expansionValue) << ","
            << csvEscape(r.proposedValue) << ","
            << fieldSourceToString(r.chosenSource) << ","
            << fieldStatusToString(r.status) << ","
            << csvEscape(r.note) << "\n";
    }
    return oss.str();
}

} // namespace ns3unified
