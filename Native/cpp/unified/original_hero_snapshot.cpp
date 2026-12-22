#include "original_hero_snapshot.hpp"
#include <limits>

namespace ns3unified {

namespace {

// Exact verified G[377] EXP threshold table extracted from Native/cpp/game.inc lines 33660-33930.
// Raw array length = 67 (indices 0..66 -> lv 24..90). Used by Native/cpp/game.cpp:110 drawMeters: G[377]->at(lv - 24).
// NOTE: Per 4.0A contract (rms_inspector.py:129), verified playable character level is 24..78 (indices 0..54).
// Slots 55..66 (lv 79..90) exist in the raw table but lack runtime verification and are NEVER treated as verified player levels.
constexpr std::array<int32_t, OriginalHeroSnapshot::EXP_TABLE_SIZE> kVerifiedG377ExpTable = {
    100,    // idx 0  -> lv 24
    500,    // idx 1  -> lv 25
    1000,   // idx 2  -> lv 26
    1800,   // idx 3  -> lv 27
    3000,   // idx 4  -> lv 28
    5000,   // idx 5  -> lv 29
    9000,   // idx 6  -> lv 30
    11000,  // idx 7  -> lv 31
    14000,  // idx 8  -> lv 32
    18000,  // idx 9  -> lv 33
    24000,  // idx 10 -> lv 34
    30000,  // idx 11 -> lv 35
    38000,  // idx 12 -> lv 36
    50000,  // idx 13 -> lv 37
    60000,  // idx 14 -> lv 38
    // idx 15..66 -> lv 39..90 (52 entries, all 100000 in game.inc:33722-33929)
    100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000,
    100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000,
    100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000,
    100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000,
    100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000, 100000,
    100000, 100000
};

bool sumNonNegSlotsSafe(const int32_t* slots, size_t count, int32_t& out) {
    int64_t acc = 0;
    for (size_t i = 0; i < count; ++i) {
        if (slots[i] < 0) return false;
        acc += static_cast<int64_t>(slots[i]);
        if (acc > static_cast<int64_t>(std::numeric_limits<int32_t>::max())) {
            return false;
        }
    }
    out = static_cast<int32_t>(acc);
    return true;
}

} // namespace

int64_t OriginalHeroSnapshot::rawG377TableAt(int32_t idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= kVerifiedG377ExpTable.size()) {
        return -1;
    }
    return static_cast<int64_t>(kVerifiedG377ExpTable[static_cast<size_t>(idx)]);
}

int64_t OriginalHeroSnapshot::expThresholdForLevel(int32_t lv) {
    // Strictly enforce verified 4.0A character level range [24..78].
    // Levels 79..90 are NOT promoted to verified character levels just because G[377] has 67 slots.
    if (lv < MIN_LEVEL || lv > MAX_LEVEL) {
        return -1; // UNVERIFIED / out of verified character level contract
    }
    return rawG377TableAt(lv - MIN_LEVEL);
}

int64_t OriginalHeroSnapshot::expRequiredForLevel(int32_t lv) {
    return expThresholdForLevel(lv);
}

int64_t OriginalHeroSnapshot::expRemainingToNext(int32_t lv, int32_t curExp) {
    if (curExp < 0) return -1;
    const int64_t threshold = expThresholdForLevel(lv);
    if (threshold <= 0) return -1;
    const int64_t diff = threshold - static_cast<int64_t>(curExp);
    return diff > 0 ? diff : 0;
}

OriginalHeroSnapshot OriginalHeroSnapshot::fromRmsInts(const int32_t ints[500],
                                                       bool savedFlagOk,
                                                       const std::string& saveId,
                                                       bool synthetic) {
    OriginalHeroSnapshot s;
    if (!ints) return s;

    s.present = true;
    s.fromRmsFile = true;
    s.savedFlagValid = savedFlagOk;
    s.sourceKind = savedFlagOk ? OriginalSourceKind::RMS_VERIFIED : OriginalSourceKind::RMS_UNVERIFIED;
    s.isSyntheticTestData = synthetic;
    s.saveIdentifier = saveId;

    s.playTimeSec = ints[0];
    s.mapId = ints[1];
    s.hasMapId = true;
    s.money = ints[3];
    s.hasMoney = true;

    s.weaponTypeG22 = ints[7];
    s.questStageG62 = ints[12];
    s.hasQuestStage = true;

    int32_t flags = 0;
    for (int i = 20; i < 120; ++i) {
        if (ints[i] != 0) ++flags;
    }
    s.activeStoryFlagsCount = flags;

    int32_t visited = 0;
    for (int i = 127; i < 143; ++i) {
        if (ints[i] != 0) ++visited;
    }
    s.visitedMapsCount = visited;

    // Safe int64_t potion & support item summation before casting to int32_t
    int32_t hpPot = 0;
    if (sumNonNegSlotsSafe(&ints[143], 3, hpPot)) {
        s.hpPotions = hpPot;
        s.hasHpPotions = true;
        s.hpPotionsOverflow = false;
    } else {
        s.hpPotions = 0;
        s.hasHpPotions = true;
        s.hpPotionsOverflow = true;
    }

    int32_t mpPot = 0;
    if (sumNonNegSlotsSafe(&ints[146], 3, mpPot)) {
        s.mpPotions = mpPot;
        s.hasMpPotions = true;
        s.mpPotionsOverflow = false;
    } else {
        s.mpPotions = 0;
        s.hasMpPotions = true;
        s.mpPotionsOverflow = true;
    }

    int32_t supSum = 0;
    for (int i = 0; i < 6; ++i) s.supportItems[i] = ints[149 + i];
    s.supportItemsOverflow = !sumNonNegSlotsSafe(&ints[149], 6, supSum);

    for (int i = 0; i < 2; ++i) s.pets[i] = ints[155 + i];

    s.equippedWeaponG78 = ints[159];
    s.weaponIconG79 = ints[160];
    s.hasEquippedWeapon = true;

    s.atkSwordG23 = ints[177];
    s.atkShurikenG24 = ints[178];
    s.atkThunderG25 = ints[179];
    s.atkIceG26 = ints[180];
    s.atkFireG27 = ints[181];
    s.hasWeaponAtks = true;

    s.hp = ints[182];
    s.hasHp = true;
    s.maxHp = ints[183];
    s.hasMaxHp = true;
    s.mp = ints[184];
    s.hasMp = true;
    s.maxMp = ints[185];
    s.hasMaxMp = true;

    s.moveSpeedG37 = ints[186] > 0 ? ints[186] : 5;
    s.jumpPowerG38 = ints[187] > 0 ? ints[187] : 2;

    s.level = ints[193];
    s.hasLevel = true;
    s.exp = ints[194];
    s.hasExp = true;

    const int64_t threshold = expThresholdForLevel(s.level);
    if (threshold > 0) {
        s.expNextThreshold = threshold;
        s.hasExpThreshold = true;
        const int64_t rem = expRemainingToNext(s.level, s.exp);
        if (rem >= 0) {
            s.expToNext = rem;
            s.hasExpToNext = true;
        }
    }

    s.hasAliveState = true;
    s.alive = (s.hp > 0);
    s.hasIsNewCharacter = true;
    s.isNewCharacter = (s.questStageG62 == 0 || s.questStageG62 == 1) && (s.playTimeSec >= 0 && s.playTimeSec < 120);
    return s;
}

OriginalHeroSnapshot OriginalHeroSnapshot::fromLiveBridge(int32_t lv, int32_t curHp, int32_t curMaxHp,
                                                          int32_t curMp, int32_t curMaxMp,
                                                          int32_t curExp, int32_t curMoney,
                                                          int32_t curWeaponIcon,
                                                          int32_t curHpPot, int32_t curMpPot,
                                                          int32_t curMapId,
                                                          bool synthetic) {
    OriginalHeroSnapshot s;
    s.present = true;
    s.fromRmsFile = false;
    s.savedFlagValid = false; // Live bridge is NOT a verified RMS file!
    s.sourceKind = OriginalSourceKind::LIVE_BRIDGE_SNAPSHOT;
    s.isSyntheticTestData = synthetic;
    s.saveIdentifier = synthetic ? "SYNTHETIC_UNIT_TEST_ONLY:live_bridge" : "live_bridge_snapshot";

    s.level = lv;
    s.hasLevel = true;
    s.hp = curHp;
    s.hasHp = true;
    s.maxHp = curMaxHp;
    s.hasMaxHp = true;
    s.mp = curMp;
    s.hasMp = true;
    s.maxMp = curMaxMp;
    s.hasMaxMp = true;
    s.exp = curExp;
    s.hasExp = true;

    const int64_t threshold = expThresholdForLevel(lv);
    if (threshold > 0) {
        s.expNextThreshold = threshold;
        s.hasExpThreshold = true;
        const int64_t rem = expRemainingToNext(lv, curExp);
        if (rem >= 0) {
            s.expToNext = rem;
            s.hasExpToNext = true;
        }
    }

    s.money = curMoney;
    s.hasMoney = true;
    s.weaponIconG79 = curWeaponIcon;
    s.hasEquippedWeapon = true;
    s.hpPotions = curHpPot;
    s.hasHpPotions = true;
    s.mpPotions = curMpPot;
    s.hasMpPotions = true;
    s.mapId = curMapId;
    s.hasMapId = true;
    s.hasAliveState = true;
    s.alive = (curHp > 0);
    return s;
}

} // namespace ns3unified
