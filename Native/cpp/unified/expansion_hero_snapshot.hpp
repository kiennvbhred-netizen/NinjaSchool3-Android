#pragma once

#include "unified_types.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace ns3unified {

// Read-only snapshot of Huyet Nguyet HD character state (SaveManager v1-v4 + ExpansionEngine).
struct ExpansionHeroSnapshot {
    static constexpr int32_t MIN_SCHEMA_VERSION = 1;
    static constexpr int32_t CURRENT_SCHEMA_VERSION = 4; // Verified SaveManager.java:20
    static constexpr int32_t FLOOR_MAX_HP = 120;         // Verified expansion_engine.cpp:236
    static constexpr int32_t FLOOR_MAX_MP = 80;          // Verified expansion_engine.cpp:239
    static constexpr int32_t DEFAULT_LEVEL = 10;         // Verified expansion_engine.hpp:292
    static constexpr int32_t DEFAULT_MAX_HP = 1200;      // Verified expansion_engine.hpp:294
    static constexpr int32_t DEFAULT_MAX_MP = 400;       // Verified expansion_engine.hpp:296
    static constexpr int32_t MAX_36F_QUESTS = 93;        // 45 MQ + 33 SQ + 15 HQ

    // Presence & provenance
    bool present = false;
    bool isSyntheticTestData = false;
    int32_t saveSchemaVersion = 0;     // 1..4 (SaveManager.CURRENT_SCHEMA = 4)
    int32_t rpgSchemaVersion = 0;      // Inner rpg.schemaVersion (typically 2)
    bool hasUnknownFields = false;     // Forward-compatibility signal
    std::string saveIdentifier;
    std::string verifiedLinkToken;     // Self-declared token alone NEVER proves identity!
    bool linkTokenVerified = false;    // Ignored unless ReconciliationOptions::externalLinkVerified is also true

    // A. Identity
    std::string characterName = "Hiroya Onda";
    bool hasCharacterId = false;
    std::string characterId;
    bool showEquipmentVisuals = true;
    bool hasIsNewCharacter = false;
    bool isNewCharacter = false;

    // B. Progression
    bool hasLevel = false;
    int32_t level = DEFAULT_LEVEL;
    bool hasExp = false;
    int32_t exp = 0;
    bool hasMapId = false;
    int32_t mapId = 101;
    bool hasQuestsCompleted = false;
    int32_t questsCompleted = 0;       // Strictly known 3.6F COMPLETED count (0..93)
    int32_t questsSkippedBypass = 0;   // Counted separately from COMPLETED (0..93)
    bool hasUnknownQuests = false;     // Forward-version/unknown quest IDs -> UNVERIFIED, blocks merge!
    bool hasInvalidQuestData = false;  // Null/bad state, >93 entries, duplicate IDs -> ERROR
    bool hasBossDefeated = false;
    bool bossDefeated = false;         // HD boss flag (independent of original Mumutaro!)
    bool worldProgressPresent = false;

    // C. Vitals — strictly separated into base / equipmentBonus / total!
    bool hasHp = false;
    int32_t hp = DEFAULT_MAX_HP;
    bool hasExplicitBaseHpCap = false; // True ONLY when rpg.baseHpCap is present and >= 120
    int32_t baseMaxHp = 0;
    bool hasEquipmentBonusHp = false;
    int32_t equipmentBonusHp = 0;
    bool hasTotalMaxHp = false;
    int32_t totalMaxHp = 0;

    bool hasMp = false;
    int32_t mp = DEFAULT_MAX_MP;
    bool hasExplicitBaseMpCap = false; // True ONLY when rpg.baseMpCap is present and >= 80
    int32_t baseMaxMp = 0;
    bool hasEquipmentBonusMp = false;
    int32_t equipmentBonusMp = 0;
    bool hasTotalMaxMp = false;
    int32_t totalMaxMp = 0;

    bool hasRage = false;
    int32_t rage = 0;
    bool hasAwakened = false;
    bool awakened = false;
    bool hasAliveState = false;
    bool alive = true;

    // D. Combat (HD-specific full RPG stat set)
    bool hasCombatStats = false;
    int32_t baseAtk = 0;
    int32_t equipAtk = 0;
    int32_t totalAtk = 0;
    int32_t baseDef = 0;
    int32_t equipDef = 0;
    int32_t totalDef = 0;
    float critRate = 0.16f;
    float critDamage = 1.65f;
    float attackSpeed = 1.0f;
    float moveSpeed = 116.0f;
    float dodgeRate = 0.05f;
    float lifesteal = 0.0f;
    float skillDamageBonus = 0.0f;

    // E. Equipment (8 HD slots, sparse list valid e.g. 1 item in S08)
    bool hasEquippedSlots = false;
    bool hasInvalidEquipData = false;  // Slot outside 0..7, duplicate slot, duplicate/invalid UID
    std::array<std::string, 8> equippedItemIds;
    std::array<int32_t, 8> enhanceLevels = {0, 0, 0, 0, 0, 0, 0, 0};
    int32_t bloodMoonSetCount = 0;
    bool bloodMoonSetActive = false;
    bool passiveAnhNguyetTram = false;

    // F. Resources (read-only audit in 4.0B1)
    bool hasMoney = false;
    int32_t money = 0;
    bool hasHpPotions = false;
    int32_t hpPotions = 0;
    bool hasMpPotions = false;
    int32_t mpPotions = 0;
    bool hasBloodStones = false;
    bool bloodStonesOverflow = false;  // True if inventory sum exceeded INT32_MAX or had invalid/negative qty
    int32_t bloodStones = 0;
    int32_t specialItemsCount = 0;

    // Helper: creates a clean default HD snapshot (Lv 10, 1200/400) for tests
    static ExpansionHeroSnapshot makeDefaultHd(bool synthetic = false);

    // Helper: checks if any non-zero equipment bonus exists
    bool hasAnyEquipmentStatBonus() const;
};

} // namespace ns3unified
