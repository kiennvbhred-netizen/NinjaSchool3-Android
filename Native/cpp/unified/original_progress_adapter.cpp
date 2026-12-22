#include "original_progress_adapter.hpp"

namespace ns3unified {

namespace {

int32_t readBeInt32(const std::vector<uint8_t>& bytes, size_t intIndex) {
    const size_t off = intIndex * 4U;
    const uint32_t b0 = static_cast<uint32_t>(bytes[off + 0]);
    const uint32_t b1 = static_cast<uint32_t>(bytes[off + 1]);
    const uint32_t b2 = static_cast<uint32_t>(bytes[off + 2]);
    const uint32_t b3 = static_cast<uint32_t>(bytes[off + 3]);
    const uint32_t u = (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    return static_cast<int32_t>(u);
}

void initWeaponStatesMissing(OriginalProgressSnapshot& snap) {
    for (auto& st : snap.weaponOwnedStates) {
        st = ProgressTriState::MISSING;
    }
}

} // namespace

const char* OriginalProgressAdapter::ns3WeaponId(int32_t idx) {
    switch (idx) {
        case 0: return "NS3_WPN_0_PHI_TIEU";
        case 1: return "NS3_WPN_1_KIEM_TRE";
        case 2: return "NS3_WPN_2_LOI_THIEN_KIEM";
        case 3: return "NS3_WPN_3_HAN_BANG_KIEM";
        case 4: return "NS3_WPN_4_HOA_LONG_KIEM";
        case 5: return "NS3_WPN_5_FUKIYA";
        case 6: return "NS3_WPN_6_HEBI";
        default: return "NS3_WPN_UNKNOWN";
    }
}

const char* OriginalProgressAdapter::ns3WeaponName(int32_t idx) {
    switch (idx) {
        case 0: return "Phi Tieu";
        case 1: return "Kiem Tre";
        case 2: return "Loi Thien Kiem";
        case 3: return "Han Bang Kiem";
        case 4: return "Hoa Long Kiem";
        case 5: return "Fukiya";
        case 6: return "Hebi";
        default: return "Unknown NS3 Weapon";
    }
}

OriginalProgressSnapshot OriginalProgressAdapter::fromRmsBytes(const std::vector<uint8_t>& rmsBytes,
                                                               bool savedFlagPresent,
                                                               uint8_t savedFlagByte,
                                                               const std::string& saveIdentifier,
                                                               bool isSynthetic) {
    OriginalProgressSnapshot snap;
    initWeaponStatesMissing(snap);
    snap.saveIdentifier = saveIdentifier;
    snap.isSyntheticTestData = isSynthetic;
    snap.savedFlagPresent = savedFlagPresent;
    snap.savedFlagIsOne = savedFlagPresent && (savedFlagByte == 0x01);

    if (rmsBytes.empty()) {
        snap.present = false;
        snap.valid = false;
        snap.rmsBytesPresent = false;
        snap.mumutaroDefeated = ProgressTriState::MISSING;
        if (!savedFlagPresent || !snap.savedFlagIsOne) {
            snap.postMumutaroRmsDeletionCandidate = true;
            snap.diagnostics.push_back({
                "INFO",
                "ORIG_RMS_ABSENT",
                "original.rms",
                "Original NS3 RMS save is absent (could be fresh player OR post-Mumutaro fn302 deletion). Mumutaro defeat is NEVER inferred."
            });
        }
        return snap;
    }

    snap.present = true;
    snap.rmsBytesPresent = true;
    if (rmsBytes.size() != OriginalProgressSnapshot::RMS_EXACT_BYTES) {
        snap.valid = false;
        snap.mapIdState = ProgressTriState::INVALID;
        snap.questStageG62State = ProgressTriState::INVALID;
        snap.mumutaroDefeated = ProgressTriState::INVALID;
        snap.diagnostics.push_back({
            "ERROR",
            "ORIG_RMS_BAD_SIZE",
            "original.rms",
            "Expected exact 2000 bytes (500 x int32 BE) for rms_bmluamFzYXZl, got " +
            std::to_string(rmsBytes.size()) + " bytes."
        });
        return snap;
    }

    bool ok = true;

    // int[0] = G[750] playTimeSec
    const int32_t playTime = readBeInt32(rmsBytes, 0);
    snap.playTimeSec = playTime;
    if (playTime < 0) {
        snap.playTimeSecState = ProgressTriState::INVALID;
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "ORIG_PLAYTIME_NEGATIVE",
            "original.playTimeSec",
            "G[750] playTimeSec cannot be negative: " + std::to_string(playTime)
        });
    } else if (playTime == 0) {
        snap.playTimeSecState = ProgressTriState::ZERO_STATE;
    } else {
        snap.playTimeSecState = ProgressTriState::TRUE_STATE;
    }

    // int[1] = G[113] mapId (0..22)
    const int32_t mapId = readBeInt32(rmsBytes, 1);
    snap.mapId = mapId;
    if (mapId < 0 || mapId > OriginalProgressSnapshot::MAX_MAP_ID) {
        snap.mapIdState = ProgressTriState::INVALID;
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "ORIG_MAP_OUT_OF_RANGE",
            "original.mapId",
            "G[113] mapId out of verified range [0..22]: " + std::to_string(mapId)
        });
    } else if (mapId == 0) {
        snap.mapIdState = ProgressTriState::ZERO_STATE;
    } else {
        snap.mapIdState = ProgressTriState::TRUE_STATE;
    }

    // int[12] = G[62] questStage (0..12 non-linear)
    const int32_t g62 = readBeInt32(rmsBytes, 12);
    snap.questStageG62 = g62;
    snap.milestonePhase = classifyOriginalQuestStage(g62);
    if (g62 < 0 || g62 > OriginalProgressSnapshot::MAX_G62_STAGE) {
        snap.questStageG62State = ProgressTriState::INVALID;
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "ORIG_G62_OUT_OF_RANGE",
            "original.questStageG62",
            "G[62] quest stage out of verified range [0..12]: " + std::to_string(g62)
        });
    } else if (g62 == 0) {
        snap.questStageG62State = ProgressTriState::ZERO_STATE;
    } else {
        snap.questStageG62State = ProgressTriState::TRUE_STATE;
    }

    // int[20..119] = G[69][0..99] story_flags
    snap.hasStoryFlagsG69 = true;
    int32_t activeFlags = 0;
    for (size_t i = 0; i < 100; ++i) {
        const int32_t v = readBeInt32(rmsBytes, 20 + i);
        snap.storyFlagsG69[i] = v;
        if (v != 0) ++activeFlags;
    }
    snap.activeStoryFlagCount = activeFlags;
    snap.toyotomiHiddenFlagG69_14 = (snap.storyFlagsG69[14] != 0)
                                        ? ProgressTriState::TRUE_STATE
                                        : ProgressTriState::FALSE_STATE;

    // int[127..142] = G[76][0..15] visited_maps
    snap.hasVisitedMapsG76 = true;
    int32_t visitedCount = 0;
    for (size_t i = 0; i < 16; ++i) {
        const int32_t v = readBeInt32(rmsBytes, 127 + i);
        snap.visitedMapsG76[i] = v;
        if (v != 0) ++visitedCount;
    }
    snap.visitedMapSlotCount = visitedCount;

    // int[159] = G[78] equipped weapon index (0..6 or -1)
    const int32_t eqWpn = readBeInt32(rmsBytes, 159);
    snap.equippedWeaponIndex = eqWpn;
    if (eqWpn >= 0 && eqWpn < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT) {
        snap.equippedWeaponState = (eqWpn == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
        // Equipped weapon implies ownership of that weapon; other G[53] slots remain UNVERIFIED
        // unless decoded from verified G[53] tail offsets.
        for (int32_t i = 0; i < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT; ++i) {
            snap.weaponOwnedStates[static_cast<size_t>(i)] =
                (i == eqWpn) ? ProgressTriState::TRUE_STATE : ProgressTriState::UNVERIFIED;
        }
    } else if (eqWpn == -1) {
        snap.equippedWeaponState = ProgressTriState::FALSE_STATE;
        for (int32_t i = 0; i < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT; ++i) {
            snap.weaponOwnedStates[static_cast<size_t>(i)] = ProgressTriState::UNVERIFIED;
        }
    } else {
        snap.equippedWeaponState = ProgressTriState::INVALID;
        ok = false;
        snap.diagnostics.push_back({
            "ERROR",
            "ORIG_EQUIPPED_WEAPON_INVALID",
            "original.equippedWeaponG78",
            "G[78] equipped weapon index out of verified range [-1..6]: " + std::to_string(eqWpn)
        });
    }

    // Check saved flag validity (rms_c2F2ZWQ must be 0x01 for verified RMS evidence)
    if (!snap.savedFlagIsOne) {
        snap.diagnostics.push_back({
            "WARNING",
            "ORIG_SAVED_FLAG_UNVERIFIED",
            "original.savedFlag",
            "rms_c2F2ZWQ is missing or not 0x01; RMS progress cannot be trusted for merge."
        });
    }

    // Strict Mumutaro rule: NEVER infer Mumutaro defeat from G[62]==10 or mapId==14!
    snap.mumutaroDefeated = ProgressTriState::UNVERIFIED;
    if (g62 == 10 || mapId == 14) {
        snap.diagnostics.push_back({
            "INFO",
            "ORIG_MUMUTARO_NOT_INFERRED",
            "original.mumutaroDefeated",
            "G[62]=10 or Map 14 only indicates pre-finale/finale zone; Mumutaro defeat remains UNVERIFIED (fn302 deletes RMS on win)."
        });
    }

    snap.valid = ok;
    return snap;
}

OriginalProgressSnapshot OriginalProgressAdapter::fromHeroSnapshot(const OriginalHeroSnapshot& hero) {
    OriginalProgressSnapshot snap;
    initWeaponStatesMissing(snap);
    snap.present = hero.present;
    snap.isSyntheticTestData = hero.isSyntheticTestData;
    snap.saveIdentifier = hero.saveIdentifier;
    snap.rmsBytesPresent = hero.fromRmsFile;
    snap.savedFlagPresent = hero.savedFlagValid;
    snap.savedFlagIsOne = hero.savedFlagValid;

    if (!hero.present) {
        snap.valid = false;
        snap.mumutaroDefeated = ProgressTriState::MISSING;
        snap.postMumutaroRmsDeletionCandidate = true;
        return snap;
    }

    bool ok = true;
    if (hero.playTimeSec >= 0) {
        snap.playTimeSec = hero.playTimeSec;
        if (hero.playTimeSec < 0) {
            snap.playTimeSecState = ProgressTriState::INVALID;
            ok = false;
        } else {
            snap.playTimeSecState = (hero.playTimeSec == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
        }
    }

    if (hero.hasMapId) {
        snap.mapId = hero.mapId;
        if (hero.mapId < 0 || hero.mapId > OriginalProgressSnapshot::MAX_MAP_ID) {
            snap.mapIdState = ProgressTriState::INVALID;
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "ORIG_MAP_OUT_OF_RANGE",
                "original.mapId",
                "Original mapId out of range [0..22]: " + std::to_string(hero.mapId)
            });
        } else {
            snap.mapIdState = (hero.mapId == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
        }
    }

    if (hero.hasQuestStage) {
        snap.questStageG62 = hero.questStageG62;
        snap.milestonePhase = classifyOriginalQuestStage(hero.questStageG62);
        if (hero.questStageG62 < 0 || hero.questStageG62 > OriginalProgressSnapshot::MAX_G62_STAGE) {
            snap.questStageG62State = ProgressTriState::INVALID;
            ok = false;
            snap.diagnostics.push_back({
                "ERROR",
                "ORIG_G62_OUT_OF_RANGE",
                "original.questStageG62",
                "G[62] out of range [0..12]: " + std::to_string(hero.questStageG62)
            });
        } else {
            snap.questStageG62State = (hero.questStageG62 == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
        }
    }

    if (hero.hasEquippedWeapon) {
        snap.equippedWeaponIndex = hero.equippedWeaponG78;
        if (hero.equippedWeaponG78 >= 0 && hero.equippedWeaponG78 < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT) {
            snap.equippedWeaponState = (hero.equippedWeaponG78 == 0) ? ProgressTriState::ZERO_STATE : ProgressTriState::TRUE_STATE;
            for (int32_t i = 0; i < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT; ++i) {
                snap.weaponOwnedStates[static_cast<size_t>(i)] =
                    (i == hero.equippedWeaponG78) ? ProgressTriState::TRUE_STATE : ProgressTriState::UNVERIFIED;
            }
        } else if (hero.equippedWeaponG78 == -1) {
            snap.equippedWeaponState = ProgressTriState::FALSE_STATE;
        } else {
            snap.equippedWeaponState = ProgressTriState::INVALID;
            ok = false;
        }
    }

    snap.mumutaroDefeated = ProgressTriState::UNVERIFIED;
    snap.valid = ok;
    return snap;
}

std::vector<WeaponProgressEntry> OriginalProgressAdapter::buildWeaponProgress(const OriginalProgressSnapshot& snap) {
    std::vector<WeaponProgressEntry> out;
    out.reserve(OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT);
    for (int32_t i = 0; i < OriginalProgressSnapshot::VERIFIED_NS3_WEAPON_COUNT; ++i) {
        WeaponProgressEntry w;
        w.weaponId = ns3WeaponId(i);
        w.ns3WeaponIndex = i;
        w.world = "ORIGINAL_NS3";
        w.displayName = ns3WeaponName(i);
        w.ownedState = snap.present ? snap.weaponOwnedStates[static_cast<size_t>(i)] : ProgressTriState::MISSING;
        if (!snap.present || snap.equippedWeaponState == ProgressTriState::MISSING) {
            w.equippedState = ProgressTriState::MISSING;
        } else if (snap.equippedWeaponState == ProgressTriState::INVALID) {
            w.equippedState = ProgressTriState::INVALID;
        } else {
            w.equippedState = (snap.equippedWeaponIndex == i) ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
        }
        if (i == 4) {
            w.distinctFromSkill = true;
            w.relatedSkillId = "skill_hoa_long_kiem";
            w.evidenceNote = "Weapon NS3_WPN_4 (Hoa Long Kiem, G[53]=4 / G[27]) is strictly distinct from HD active skill skill_hoa_long_kiem (slot 1, key 3).";
        } else {
            w.evidenceNote = "Verified original NS3 weapon slot G[53][" + std::to_string(i) + "]. Phong Kiem / Katana do NOT exist in original NS3.";
        }
        out.push_back(std::move(w));
    }
    return out;
}

} // namespace ns3unified
