#pragma once

#include "unified_types.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace ns3unified {

// Read-only snapshot of Original Ninja School 3 character state (G[1000] / rms_bmluamFzYXZl).
struct OriginalHeroSnapshot {
    // 4.0A contract (rms_inspector.py:129 & 06_CHARACTER_STATS_MAPPING.csv:3):
    // Verified playable character level range is 24..78.
    static constexpr int32_t MIN_LEVEL = 24;
    static constexpr int32_t MAX_LEVEL = 78;
    // Raw G[377] table in Native/cpp/game.inc:33660-33930 has 67 entries (idx 0..66 -> lv 24..90).
    // Levels 79..90 exist only as raw table slots without runtime verification -> treated as UNVERIFIED!
    static constexpr int32_t EXP_TABLE_SIZE = 67;
    static constexpr int32_t EXP_TABLE_MAX_LEVEL = 90;
    static constexpr int32_t MAX_MAP_ID = 22;
    static constexpr int32_t MAX_G62_STAGE = 12;

    // Presence & provenance
    bool present = false;                    // True if an original snapshot or RMS save was supplied
    bool fromRmsFile = false;                // True if decoded from 2000-byte rms_bmluamFzYXZl
    bool savedFlagValid = false;             // True ONLY if rms_c2F2ZWQ == [0x01] is verified
    bool eligibleForMergeEvidence = true;    // Respects 4.0A eligible_for_merge_evidence (false blocks merge)
    bool isSyntheticTestData = false;        // Explicitly marks SYNTHETIC_UNIT_TEST_ONLY
    OriginalSourceKind sourceKind = OriginalSourceKind::MISSING;
    std::string saveIdentifier;              // e.g., SHA-256 prefix or explicit label (never fabricated)
    std::string verifiedLinkToken;           // Self-declared token alone NEVER proves identity!
    bool linkTokenVerified = false;          // Ignored unless ReconciliationOptions::externalLinkVerified is also true

    // A. Identity
    std::string characterName = "Hiroya Onda";
    bool hasCharacterId = false;             // Original NS3 has no persistent unique character ID
    std::string characterId;
    int32_t appearanceCode = 0;              // Fixed sprite in NS3
    int32_t costumeCode = 0;                 // No separate costume system in NS3
    bool hasIsNewCharacter = false;
    bool isNewCharacter = false;             // Estimated from G[62] in {0,1} && playTimeSec < 120

    // B. Progression
    bool hasLevel = false;
    int32_t level = 0;                       // G[46] (verified contract 24..78)
    bool hasExp = false;
    int32_t exp = 0;                         // G[47]
    bool hasExpThreshold = false;            // True ONLY when lv is in verified 24..78 & read from G[377][lv-24]
    int64_t expNextThreshold = 0;            // Exact G[377][lv-24] threshold
    bool hasExpToNext = false;               // True ONLY when hasExpThreshold && hasExp && exp >= 0
    int64_t expToNext = 0;                   // Remaining EXP = max(0, expNextThreshold - exp)
    bool hasQuestStage = false;
    int32_t questStageG62 = -1;              // G[62] (0..12, non-linear: 11 & 12 precede 5/6)
    int32_t playTimeSec = 0;                 // G[750]
    bool hasMapId = false;
    int32_t mapId = -1;                      // G[113] (0..22)
    int32_t visitedMapsCount = 0;
    int32_t activeStoryFlagsCount = 0;

    // C. Vitals (strictly distinguishes missing vs explicit 0!)
    bool hasHp = false;
    int32_t hp = 0;                          // G[30]
    bool hasMaxHp = false;
    int32_t maxHp = 0;                       // G[29]
    bool hasMp = false;
    int32_t mp = 0;                          // G[32]
    bool hasMaxMp = false;
    int32_t maxMp = 0;                       // G[31]
    bool hasAliveState = false;
    bool alive = true;                       // Derived from G[40] != 6 and hp > 0

    // D. Combat (5 weapon ATK channels in original NS3; no DEF/crit/dodge/rage)
    bool hasWeaponAtks = false;
    int32_t atkSwordG23 = 0;                 // Kiem tre
    int32_t atkShurikenG24 = 0;              // Phi tieu
    int32_t atkThunderG25 = 0;               // Loi thien kiem
    int32_t atkIceG26 = 0;                   // Han Bang Kiem
    int32_t atkFireG27 = 0;                  // Hoa Long Kiem
    int32_t moveSpeedG37 = 5;
    int32_t jumpPowerG38 = 2;

    // E. Equipment (single active weapon + 7 weapon ownership flags)
    bool hasEquippedWeapon = false;
    int32_t equippedWeaponG78 = 0;
    int32_t weaponIconG79 = 0;
    int32_t weaponTypeG22 = 0;
    std::array<bool, 7> ownedWeapons = {false, false, false, false, false, false, false};

    // F. Resources (read-only audit in 4.0B1; inventory merge belongs to 4.0H)
    bool hasMoney = false;
    int32_t money = 0;                       // G[61]
    bool hasHpPotions = false;
    int32_t hpPotions = 0;                   // Sum of G[374][0][0..2]
    bool hpPotionsOverflow = false;          // True if 3-slot sum exceeded INT32_MAX or had negative slot
    bool hasMpPotions = false;
    int32_t mpPotions = 0;                   // Sum of G[374][0][3..5]
    bool mpPotionsOverflow = false;          // True if 3-slot sum exceeded INT32_MAX or had negative slot
    std::array<int32_t, 6> supportItems = {0, 0, 0, 0, 0, 0};
    bool supportItemsOverflow = false;       // True if any supportItem < 0 or 6-slot sum exceeded INT32_MAX
    std::array<int32_t, 2> pets = {0, 0};

    // Construct read-only snapshot from decoded 500-int RMS array (fn242/fn243 layout)
    static OriginalHeroSnapshot fromRmsInts(const int32_t ints[500],
                                            bool savedFlagOk,
                                            const std::string& saveId,
                                            bool synthetic = false);

    // Construct read-only snapshot from live game.cpp:156-164 bridge values
    static OriginalHeroSnapshot fromLiveBridge(int32_t lv, int32_t curHp, int32_t curMaxHp,
                                               int32_t curMp, int32_t curMaxMp,
                                               int32_t curExp, int32_t curMoney,
                                               int32_t curWeaponIcon,
                                               int32_t curHpPot, int32_t curMpPot,
                                               int32_t curMapId,
                                               bool synthetic = false);

    // Exact verified G[377][lv - 24] threshold for verified character levels [24..78].
    // Returns -1 (UNVERIFIED) for lv < 24 or lv > 78 (including raw table slots 79..90).
    static int64_t expThresholdForLevel(int32_t lv);

    // Raw table lookup for G[377][idx] (idx 0..66 -> lv 24..90) from game.inc:33660-33930.
    // Distinct from verified character level range [24..78].
    static int64_t rawG377TableAt(int32_t idx);

    // Backward-compatible alias returning expThresholdForLevel(lv).
    static int64_t expRequiredForLevel(int32_t lv);

    // Computes remaining EXP to next level (max(0, threshold - curExp)) for verified lv [24..78].
    // Returns -1 (UNVERIFIED) if threshold is unverified or curExp < 0.
    static int64_t expRemainingToNext(int32_t lv, int32_t curExp);
};

} // namespace ns3unified
