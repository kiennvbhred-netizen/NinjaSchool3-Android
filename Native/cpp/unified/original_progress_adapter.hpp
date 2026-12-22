#pragma once

#include "original_hero_snapshot.hpp"
#include "progress_types.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ns3unified {

struct OriginalProgressSnapshot {
    static constexpr size_t RMS_EXACT_BYTES = 2000;
    static constexpr size_t RMS_INT32_COUNT = 500;
    static constexpr int32_t MAX_MAP_ID = 22;
    static constexpr int32_t MAX_G62_STAGE = 12;
    static constexpr int32_t VERIFIED_NS3_WEAPON_COUNT = 7; // 0..6 in G[53]

    bool present = false;
    bool valid = false;
    bool isSyntheticTestData = false;
    bool rmsBytesPresent = false;
    bool savedFlagPresent = false;
    bool savedFlagIsOne = false;
    bool postMumutaroRmsDeletionCandidate = false; // True ONLY as an observational flag when both RMS files are absent; NEVER infers defeat!
    std::string saveIdentifier;

    // Core verified RMS progress fields
    ProgressTriState mapIdState = ProgressTriState::MISSING;
    int32_t mapId = -1;                              // G[113] (int[1], 0..22)
    ProgressTriState playTimeSecState = ProgressTriState::MISSING;
    int32_t playTimeSec = 0;                         // G[750] (int[0])
    ProgressTriState questStageG62State = ProgressTriState::MISSING;
    int32_t questStageG62 = -1;                      // G[62] (int[12], 0..12 non-linear)
    OriginalMilestonePhase milestonePhase = OriginalMilestonePhase::INVALID_STAGE;

    // G[69][0..99] story_flags (int[20..119])
    bool hasStoryFlagsG69 = false;
    std::array<int32_t, 100> storyFlagsG69{};
    int32_t activeStoryFlagCount = 0;
    ProgressTriState toyotomiHiddenFlagG69_14 = ProgressTriState::MISSING;

    // G[76][0..15] visited_maps (int[127..142])
    bool hasVisitedMapsG76 = false;
    std::array<int32_t, 16> visitedMapsG76{};
    int32_t visitedMapSlotCount = 0;

    // Weapons: G[78] equipped (int[159]), G[53][0..6] verified NS3 weapon table
    ProgressTriState equippedWeaponState = ProgressTriState::MISSING;
    int32_t equippedWeaponIndex = -1;                // G[78] (0..6)
    std::array<ProgressTriState, VERIFIED_NS3_WEAPON_COUNT> weaponOwnedStates{};

    // Post-Mumutaro invariant: NEVER inferred from G[62]==10, mapId==14, or missing RMS!
    ProgressTriState mumutaroDefeated = ProgressTriState::MISSING;

    std::vector<ProgressDiagnostic> diagnostics;
};

class OriginalProgressAdapter {
public:
    static const char* ns3WeaponId(int32_t idx);
    static const char* ns3WeaponName(int32_t idx);

    // Parses raw 2,000-byte big-endian rms_bmluamFzYXZl + optional rms_c2F2ZWQ byte.
    static OriginalProgressSnapshot fromRmsBytes(const std::vector<uint8_t>& rmsBytes,
                                                 bool savedFlagPresent,
                                                 uint8_t savedFlagByte,
                                                 const std::string& saveIdentifier = "",
                                                 bool isSynthetic = false);

    // Builds an OriginalProgressSnapshot from an already-validated B1 Fix2 OriginalHeroSnapshot.
    static OriginalProgressSnapshot fromHeroSnapshot(const OriginalHeroSnapshot& hero);

    // Produces verified weapon progress entries for original NS3 (0..6 only).
    static std::vector<WeaponProgressEntry> buildWeaponProgress(const OriginalProgressSnapshot& snap);
};

} // namespace ns3unified
