#include "progress_reconciliation.hpp"

namespace ns3unified {

namespace {

ProgressTriState questCompletedState(const ExpansionProgressSnapshot& exp, const std::string& qid) {
    if (!exp.present || !exp.questStatePresent) return ProgressTriState::MISSING;
    auto it = exp.quests.find(qid);
    if (it == exp.quests.end()) return ProgressTriState::FALSE_STATE;
    if (!it->second.stateValid) return ProgressTriState::INVALID;
    return (it->second.state == "COMPLETED") ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
}

ProgressTriState triOr(ProgressTriState a, ProgressTriState b) {
    if (a == ProgressTriState::INVALID || b == ProgressTriState::INVALID) return ProgressTriState::INVALID;
    if (a == ProgressTriState::TRUE_STATE || b == ProgressTriState::TRUE_STATE) return ProgressTriState::TRUE_STATE;
    if (a == ProgressTriState::FALSE_STATE || b == ProgressTriState::FALSE_STATE) return ProgressTriState::FALSE_STATE;
    return ProgressTriState::MISSING;
}

bool isValidCharacterKey(const std::string& key) {
    if (key.empty() || key == "UNVERIFIED_CHARACTER") return false;
    for (unsigned char c : key) {
        if (c > 0x20) return true;
    }
    return false;
}

} // namespace

UnifiedProgressProfile ProgressReconciliation::reconcile(const OriginalHeroSnapshot& origChar,
                                                         const ExpansionHeroSnapshot& expChar,
                                                         const OriginalProgressSnapshot& origProg,
                                                         const ExpansionProgressSnapshot& expProg,
                                                         const ProgressReconciliationOptions& opts) {
    UnifiedProgressProfile out;
    out.linkSchemaVersion = UnifiedProgressProfile::LINK_SCHEMA_VERSION;
    out.isDryRunOnly = true; // Forced read-only in 4.0B2 Fix2
    out.externalLinkVerified = opts.externalLinkVerified;
    out.isSyntheticTestData = origChar.isSyntheticTestData || expChar.isSyntheticTestData ||
                              origProg.isSyntheticTestData || expProg.isSyntheticTestData;

    // 1. Run B1 Fix2 Codex CharacterReconciliation FIRST so zero character gates are ever weakened.
    ReconciliationOptions charOpts;
    charOpts.policy = opts.balancePolicy;
    charOpts.dryRunOnly = true;
    charOpts.externalLinkVerified = opts.externalLinkVerified;
    const UnifiedCharacterProfile charProfile = CharacterReconciliation::reconcile(origChar, expChar, charOpts);

    out.characterProfileFingerprint = charProfile.deterministicFingerprint;
    out.characterEligibleForMerge = charProfile.eligibleForMerge;
    out.characterNeedsReconciliation = charProfile.needsReconciliation;
    out.identityRelation = charProfile.identityRelation;

    // Strict verified characterKey resolution: NEVER allow merge with UNVERIFIED_CHARACTER or empty key!
    if (opts.externalLinkVerified && charProfile.identityRelation == IdentityRelation::CONFIRMED_SAME &&
        isValidCharacterKey(opts.verifiedCharacterKey)) {
        out.characterKey = opts.verifiedCharacterKey;
    } else if (opts.externalLinkVerified && charProfile.identityRelation == IdentityRelation::CONFIRMED_SAME &&
               isValidCharacterKey(origChar.verifiedLinkToken) &&
               origChar.verifiedLinkToken == expChar.verifiedLinkToken) {
        out.characterKey = origChar.verifiedLinkToken;
    } else {
        out.characterKey = "UNVERIFIED_CHARACTER";
        if (opts.externalLinkVerified && origProg.present && expProg.present) {
            out.identityRelation = IdentityRelation::UNVERIFIED_RELATION;
            out.diagnostics.push_back({
                "CONFLICT",
                "IDENTITY_KEY_MISSING",
                "characterKey",
                "externalLinkVerified=true but no valid verified characterKey was provided; refusing merge with UNVERIFIED_CHARACTER."
            });
        }
    }

    // Collect upstream adapter diagnostics
    for (const auto& d : origProg.diagnostics) out.diagnostics.push_back(d);
    for (const auto& d : expProg.diagnostics) out.diagnostics.push_back(d);

    // 1b. Cross-check Character Snapshot vs Progress Snapshot consistency (same source & identity!)
    if (origChar.present != origProg.present) {
        out.diagnostics.push_back({
            "CONFLICT",
            "ORIG_SNAPSHOT_PRESENCE_MISMATCH",
            "original.present",
            "Original character snapshot presence differs from original progress snapshot presence."
        });
    }
    if (expChar.present != expProg.present) {
        out.diagnostics.push_back({
            "CONFLICT",
            "HD_SNAPSHOT_PRESENCE_MISMATCH",
            "expansion.present",
            "Expansion character snapshot presence differs from expansion progress snapshot presence."
        });
    }
    if (origChar.present && origProg.present) {
        if (origChar.hasMapId &&
            (origProg.mapIdState == ProgressTriState::ZERO_STATE || origProg.mapIdState == ProgressTriState::TRUE_STATE) &&
            origChar.mapId != origProg.mapId) {
            out.diagnostics.push_back({
                "CONFLICT",
                "ORIG_CHAR_VS_PROGRESS_MAP_MISMATCH",
                "original.mapId",
                "Original character mapId (" + std::to_string(origChar.mapId) +
                ") differs from original progress mapId (" + std::to_string(origProg.mapId) + ")."
            });
        }
        if (origChar.hasQuestStage &&
            (origProg.questStageG62State == ProgressTriState::ZERO_STATE || origProg.questStageG62State == ProgressTriState::TRUE_STATE) &&
            origChar.questStageG62 != origProg.questStageG62) {
            out.diagnostics.push_back({
                "CONFLICT",
                "ORIG_CHAR_VS_PROGRESS_G62_MISMATCH",
                "original.questStageG62",
                "Original character G[62] (" + std::to_string(origChar.questStageG62) +
                ") differs from original progress G[62] (" + std::to_string(origProg.questStageG62) + ")."
            });
        }
        if (origProg.rmsBytesPresent && origChar.savedFlagValid != origProg.savedFlagIsOne) {
            out.diagnostics.push_back({
                "CONFLICT",
                "ORIG_CHAR_VS_PROGRESS_SAVED_FLAG_MISMATCH",
                "original.savedFlag",
                "Original character savedFlagValid disagrees with RMS savedFlagIsOne."
            });
        }
    }
    if (expChar.present && expProg.present) {
        if (expChar.hasMapId && expProg.mapIdState == ProgressTriState::TRUE_STATE &&
            expChar.mapId != expProg.mapId) {
            out.diagnostics.push_back({
                "CONFLICT",
                "HD_CHAR_VS_PROGRESS_MAP_MISMATCH",
                "expansion.mapId",
                "Expansion character mapId (" + std::to_string(expChar.mapId) +
                ") differs from expansion progress mapId (" + std::to_string(expProg.mapId) + ")."
            });
        }
        if (expChar.saveSchemaVersion > 0 && expProg.schemaVersion > 0 &&
            expChar.saveSchemaVersion != expProg.schemaVersion) {
            out.diagnostics.push_back({
                "CONFLICT",
                "HD_CHAR_VS_PROGRESS_SCHEMA_MISMATCH",
                "expansion.schemaVersion",
                "Expansion character schemaVersion (" + std::to_string(expChar.saveSchemaVersion) +
                ") differs from expansion progress schemaVersion (" + std::to_string(expProg.schemaVersion) + ")."
            });
        }
        if (expChar.hasQuestsCompleted && expProg.questStatePresent &&
            expChar.questsCompleted != expProg.completedCount) {
            out.diagnostics.push_back({
                "CONFLICT",
                "HD_CHAR_VS_PROGRESS_QUEST_COUNT_MISMATCH",
                "expansion.questsCompleted",
                "Expansion character questsCompleted (" + std::to_string(expChar.questsCompleted) +
                ") differs from expansion progress completedCount (" + std::to_string(expProg.completedCount) + ")."
            });
        }
    }

    // Determine active world
    if (origProg.present && expProg.present) {
        out.activeWorld = ActiveWorldKind::BOTH_PRESENT;
    } else if (origProg.present) {
        out.activeWorld = ActiveWorldKind::ORIGINAL_NS3;
    } else if (expProg.present) {
        out.activeWorld = ActiveWorldKind::EXPANSION_HD;
    } else {
        out.activeWorld = ActiveWorldKind::UNKNOWN;
    }

    // 2. Populate Group 2 & 3 (Original NS3)
    out.originalValid = origProg.present && origProg.valid;
    out.postMumutaroRmsDeletionCandidate = origProg.postMumutaroRmsDeletionCandidate || opts.originalPostMumutaroDeletionObserved;
    if (origProg.present) {
        out.originalMapId.value = origProg.mapId;
        out.originalMapId.triState = origProg.mapIdState;
        out.originalMapId.status = (origProg.mapIdState == ProgressTriState::INVALID) ? FieldStatus::INVALID : FieldStatus::BASE_ONLY;
        out.originalMapId.source = FieldSource::ORIGINAL_GAME;

        out.originalQuestStageG62.value = origProg.questStageG62;
        out.originalQuestStageG62.triState = origProg.questStageG62State;
        out.originalQuestStageG62.status = (origProg.questStageG62State == ProgressTriState::INVALID) ? FieldStatus::INVALID : FieldStatus::BASE_ONLY;
        out.originalQuestStageG62.source = FieldSource::ORIGINAL_GAME;
        out.originalMilestonePhase = origProg.milestonePhase;

        out.originalHasStoryFlagsG69 = origProg.hasStoryFlagsG69;
        out.originalStoryFlagsG69 = origProg.storyFlagsG69;
        out.originalActiveStoryFlagsG69 = origProg.activeStoryFlagCount;
        out.originalToyotomiHiddenG69_14 = origProg.toyotomiHiddenFlagG69_14;
        out.originalHasVisitedMapsG76 = origProg.hasVisitedMapsG76;
        out.originalVisitedMapsG76 = origProg.visitedMapsG76;
        out.originalVisitedMapSlotsG76 = origProg.visitedMapSlotCount;
        out.originalEquippedWeaponG78 = origProg.equippedWeaponIndex;
        out.originalEquippedWeaponState = origProg.equippedWeaponState;
        // Strict invariant: NEVER infer Mumutaro defeat!
        out.originalMumutaroDefeated = ProgressTriState::UNVERIFIED;
    } else {
        out.originalMumutaroDefeated = ProgressTriState::MISSING;
    }

    // 3. Populate Groups 4..9 (Expansion HD)
    out.expansionValid = expProg.present && expProg.valid;
    if (expProg.present) {
        out.hdSchemaVersion = expProg.schemaVersion;
        out.hdIsLegacySchema = expProg.isLegacySchema;
        out.hdActiveScope = expProg.activeScope;
        out.hdTrackedQuestId = expProg.trackedQuestId;

        out.expansionMapId.value = expProg.mapId;
        out.expansionMapId.triState = expProg.mapIdState;
        out.expansionMapId.status = (expProg.mapIdState == ProgressTriState::INVALID) ? FieldStatus::INVALID : FieldStatus::EXPANSION_ONLY;
        out.expansionMapId.source = FieldSource::EXPANSION_HD;

        out.expansionRespawnMapId.value = expProg.respawnMapId;
        out.expansionRespawnMapId.triState = expProg.respawnMapIdState;
        out.expansionRespawnMapId.status = (expProg.respawnMapIdState == ProgressTriState::INVALID) ? FieldStatus::INVALID : FieldStatus::EXPANSION_ONLY;
        out.expansionRespawnMapId.source = FieldSource::EXPANSION_HD;
        out.hdRespawnX = expProg.respawnX;
        out.hdRespawnY = expProg.respawnY;
        out.expansionLastPortalId = expProg.lastPortalId;

        out.hdQuestsCompleted = expProg.completedCount;
        out.hdQuestsSkippedBypass = expProg.skippedBypassCount;
        out.hdQuestsActive = expProg.activeCount;
        out.hdQuestsReadyToTurnIn = expProg.readyToTurnInCount;
        out.hdQuestsAvailable = expProg.availableCount;
        out.hdQuestsLocked = expProg.lockedCount;
        out.hdQuestEntries = expProg.quests;
        for (const auto& kv : expProg.quests) {
            if (kv.second.isCanonical36F && kv.second.stateValid) {
                if (kv.second.state == "COMPLETED") out.hdCompletedQuestIds.insert(kv.first);
                else if (kv.second.state == "SKIPPED_BYPASS") out.hdSkippedBypassQuestIds.insert(kv.first);

                // Contradictory quest state checks
                if ((kv.second.state == "LOCKED" || kv.second.state == "AVAILABLE") &&
                    kv.second.rewardClaimedState == ProgressTriState::TRUE_STATE) {
                    out.diagnostics.push_back({
                        "CONFLICT",
                        "QUEST_REWARD_BEFORE_COMPLETION",
                        "questState.quests." + kv.first,
                        "Quest " + kv.first + " is " + kv.second.state + " but rewardClaimed=true."
                    });
                }
                if (kv.second.state == "LOCKED") {
                    for (int32_t sp : kv.second.stepProgress) {
                        if (sp > 0) {
                            out.diagnostics.push_back({
                                "CONFLICT",
                                "QUEST_LOCKED_WITH_STEP_PROGRESS",
                                "questState.quests." + kv.first,
                                "Quest " + kv.first + " is LOCKED but has non-zero step progress."
                            });
                            break;
                        }
                    }
                }
            }
        }
        out.hdUnknownQuestIds = expProg.unknownQuestIds;
        out.hdSeenCutscenes = expProg.seenCutscenes;
        out.hdUnknownCutscenes = expProg.unknownCutscenes;
        out.hdStoryFlags = expProg.storyFlags;
        out.hdExploredMaps = expProg.exploredMaps;
        out.hdVisitedRooms = expProg.visitedRooms;
        out.hdCaveShrineActivated = expProg.caveShrineActivated;
        out.hdOpenedChests = expProg.openedChests;
        out.hdCompletedInteractables = expProg.completedInteractables;
        out.hdBrokenCocoons = expProg.brokenCocoons;
        out.hdOpenedShortcuts = expProg.openedShortcuts;
        out.hdSolvedMechanisms = expProg.solvedMechanisms;

        // Cross-check top-level mapId vs worldProgress.currentMapId if both present
        if (expProg.mapIdState == ProgressTriState::TRUE_STATE &&
            expProg.wpCurrentMapIdState == ProgressTriState::TRUE_STATE &&
            expProg.mapId != expProg.wpCurrentMapId) {
            out.diagnostics.push_back({
                "CONFLICT",
                "HD_MAP_MISMATCH_TOP_VS_WP",
                "worldProgress.currentMapId",
                "Top-level mapId (" + std::to_string(expProg.mapId) +
                ") differs from worldProgress.currentMapId (" + std::to_string(expProg.wpCurrentMapId) + ")."
            });
        }
    }

    // 4. Populate Group 10 & 11 (Special Mechanisms Audit)
    auto& sm = out.specialMechanisms;
    if (expProg.present) {
        // 1. Map 103 dual branch (104 vs 106 free order)
        const bool in104 = expProg.exploredMaps.count(104) > 0 || expProg.exploredMaps.count(105) > 0 ||
                           expProg.mapId == 104 || expProg.mapId == 105 ||
                           expProg.spiderQueenDefeated == ProgressTriState::TRUE_STATE;
        const bool in106 = expProg.exploredMaps.count(106) > 0 || expProg.exploredMaps.count(107) > 0 ||
                           expProg.mapId == 106 || expProg.mapId == 107 ||
                           expProg.hasSpiritSeal == ProgressTriState::TRUE_STATE;
        sm.branchPoisonEntered = expProg.worldProgressPresent
                                     ? (in104 ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE)
                                     : ProgressTriState::MISSING;
        sm.branchSpiritEntered = expProg.worldProgressPresent
                                     ? (in106 ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE)
                                     : ProgressTriState::MISSING;
        sm.branchOrderAgnosticValid = true;

        // 2. Map 104-105 Spider Cave + Jorogumo + Poison Seal
        sm.cocoonsBrokenCount = static_cast<int32_t>(expProg.brokenCocoons.size());
        sm.spiderQueenDefeated = expProg.spiderQueenDefeated;
        sm.hasPoisonSeal = expProg.hasPoisonSeal;
        sm.spiderQueenRewardGranted = expProg.spiderQueenRewardGranted;

        // 3. Map 107 Spirit Pillars (free order) + Spirit Seal
        if (expProg.worldProgressPresent) {
            sm.spiritPillarWestSolved = (expProg.solvedMechanisms.count("spirit_pillar_west") > 0)
                                            ? ProgressTriState::TRUE_STATE
                                            : ProgressTriState::FALSE_STATE;
            sm.spiritPillarEastSolved = (expProg.solvedMechanisms.count("spirit_pillar_east") > 0)
                                            ? ProgressTriState::TRUE_STATE
                                            : ProgressTriState::FALSE_STATE;
        }
        sm.spiritPillarOrderAgnosticValid = true;
        sm.hasSpiritSeal = expProg.hasSpiritSeal;

        // 4. Map 109 Ancient Guardian + Blood Seal
        sm.ancientGuardianDefeated = expProg.ancientGuardianDefeated;
        sm.hasBloodSeal = expProg.hasBloodSeal;
        sm.ancientGuardianRewardGranted = expProg.ancientGuardianRewardGranted;

        // Seal-before-boss-defeat contradictions
        if (sm.hasPoisonSeal == ProgressTriState::TRUE_STATE &&
            sm.spiderQueenDefeated == ProgressTriState::FALSE_STATE) {
            out.diagnostics.push_back({
                "CONFLICT",
                "SEAL_BEFORE_BOSS_DEFEAT",
                "worldProgress.hasPoisonSeal",
                "hasPoisonSeal=true while spiderQueenDefeated=false."
            });
        }
        if (sm.hasBloodSeal == ProgressTriState::TRUE_STATE &&
            sm.ancientGuardianDefeated == ProgressTriState::FALSE_STATE) {
            out.diagnostics.push_back({
                "CONFLICT",
                "SEAL_BEFORE_BOSS_DEFEAT",
                "worldProgress.hasBloodSeal",
                "hasBloodSeal=true while ancientGuardianDefeated=false."
            });
        }

        // 5. Three Seals Gate before Map 111/112 (BOTH FALSE and MISSING block auto-merge!)
        if (sm.hasPoisonSeal == ProgressTriState::TRUE_STATE &&
            sm.hasSpiritSeal == ProgressTriState::TRUE_STATE &&
            sm.hasBloodSeal == ProgressTriState::TRUE_STATE) {
            sm.hasAllThreeSeals = ProgressTriState::TRUE_STATE;
        } else if (sm.hasPoisonSeal == ProgressTriState::INVALID ||
                   sm.hasSpiritSeal == ProgressTriState::INVALID ||
                   sm.hasBloodSeal == ProgressTriState::INVALID) {
            sm.hasAllThreeSeals = ProgressTriState::INVALID;
        } else if (sm.hasPoisonSeal == ProgressTriState::MISSING ||
                   sm.hasSpiritSeal == ProgressTriState::MISSING ||
                   sm.hasBloodSeal == ProgressTriState::MISSING) {
            sm.hasAllThreeSeals = ProgressTriState::MISSING;
        } else {
            sm.hasAllThreeSeals = ProgressTriState::FALSE_STATE;
        }

        const bool enteredMountainOrSummit =
            expProg.mapId == 111 || expProg.mapId == 112 ||
            expProg.wpCurrentMapId == 111 || expProg.wpCurrentMapId == 112 ||
            expProg.exploredMaps.count(111) > 0 || expProg.exploredMaps.count(112) > 0;
        if (enteredMountainOrSummit && sm.hasAllThreeSeals != ProgressTriState::TRUE_STATE) {
            if (sm.hasAllThreeSeals == ProgressTriState::FALSE_STATE) {
                sm.map111EnteredWithoutThreeSeals = true;
                out.diagnostics.push_back({
                    "CONFLICT",
                    "HD_MAP111_WITHOUT_THREE_SEALS",
                    "specialMechanisms.hasAllThreeSeals",
                    "Player state shows Map 111/112 entered while Three Seals (Poison/Spirit/Blood) are incomplete."
                });
            } else {
                sm.map111ThreeSealsUnverified = true;
                out.diagnostics.push_back({
                    "CONFLICT",
                    "HD_MAP111_MISSING_THREE_SEALS_EVIDENCE",
                    "specialMechanisms.hasAllThreeSeals",
                    "Map 111/112 reached without Three Seals evidence (MISSING/INVALID); blocking auto-merge and preserving existing save."
                });
            }
        }

        // 6. Map 110 Secret Cave (Optional) + Chest 8401 + Ngoc Boi / Kazuma
        sm.vaultWardenDefeated = expProg.vaultWardenDefeated;
        sm.caveShrineActivated = expProg.caveShrineActivated;
        sm.hasCaveMirrorAngles = expProg.hasCaveMirrorAngles;
        sm.caveMirrorAngles = expProg.caveMirrorAngles;
        if (expProg.worldProgressPresent) {
            sm.chest8401Opened = (expProg.openedChests.count(8401) > 0)
                                     ? ProgressTriState::TRUE_STATE
                                     : ProgressTriState::FALSE_STATE;
        }
        if (sm.chest8401Opened == ProgressTriState::TRUE_STATE &&
            sm.vaultWardenDefeated == ProgressTriState::FALSE_STATE) {
            out.diagnostics.push_back({
                "CONFLICT",
                "CHEST8401_BEFORE_VAULT_WARDEN",
                "worldProgress.openedChests",
                "Chest 8401 opened while vaultWardenDefeated=false."
            });
        }
        const bool hasNgocBoiItem =
            (expProg.itemQuantities.count("eq_tal_huyet_nguyet_ngoc_boi") > 0 &&
             expProg.itemQuantities.at("eq_tal_huyet_nguyet_ngoc_boi") > 0) ||
            expProg.equippedItemIds.count("eq_tal_huyet_nguyet_ngoc_boi") > 0;
        const bool hasBloodMoonBlade =
            (expProg.itemQuantities.count("eq_wpn_blood_moon_blade") > 0 &&
             expProg.itemQuantities.at("eq_wpn_blood_moon_blade") > 0) ||
            expProg.equippedItemIds.count("eq_wpn_blood_moon_blade") > 0;
        if (hasNgocBoiItem || hasBloodMoonBlade || sm.chest8401Opened == ProgressTriState::TRUE_STATE) {
            sm.hasNgocBoiOrKazumaToken = ProgressTriState::TRUE_STATE;
        } else if (expProg.worldProgressPresent) {
            sm.hasNgocBoiOrKazumaToken = ProgressTriState::FALSE_STATE;
        }
        sm.sq007KazumaCompleted = questCompletedState(expProg, "SQ_007");
        sm.hq011KazumaEchoCompleted = questCompletedState(expProg, "HQ_011");

        const bool map110Touched = (expProg.mapId == 110) || (expProg.exploredMaps.count(110) > 0) ||
                                   (sm.vaultWardenDefeated == ProgressTriState::TRUE_STATE) ||
                                   (sm.chest8401Opened == ProgressTriState::TRUE_STATE);
        if (enteredMountainOrSummit && !map110Touched) {
            sm.map110OptionalSkipped = true; // Valid optional skip!
        }

        // 7. Map 111 Blizzard Swordsman SEPARATE from mech_111_winch
        sm.blizzardSwordsmanDefeated = expProg.blizzardSwordsmanDefeated;
        ProgressTriState winchMechState = ProgressTriState::MISSING;
        if (expProg.worldProgressPresent) {
            const bool winchViaSet = (expProg.solvedMechanisms.count("mountain_winch_unlocked") > 0) ||
                                     (expProg.openedShortcuts.count("mech_111_winch") > 0);
            winchMechState = winchViaSet ? ProgressTriState::TRUE_STATE : ProgressTriState::FALSE_STATE;
        }
        sm.mountainWinchUnlocked = triOr(expProg.mountainWinchUnlocked, winchMechState);
        sm.winchSeparateFromBossVerified = true;
        if (sm.mountainWinchUnlocked == ProgressTriState::TRUE_STATE &&
            sm.blizzardSwordsmanDefeated == ProgressTriState::FALSE_STATE) {
            out.diagnostics.push_back({
                "CONFLICT",
                "WINCH_UNLOCKED_BEFORE_BLIZZARD_BOSS",
                "worldProgress.mountainWinchUnlocked",
                "mountainWinchUnlocked=true while blizzardSwordsmanDefeated=false."
            });
        }

        // 8. Map 112 Wolf God Hakuro + Fang reward (MQ_041 vs MQ_042)
        sm.wolfGodDefeated = expProg.wolfGodDefeated;
        sm.wolfGodRewardGranted = expProg.wolfGodRewardGranted;
        sm.mq041Completed = questCompletedState(expProg, "MQ_041");
        sm.mq042Completed = questCompletedState(expProg, "MQ_042");

        // 9. Post-game free roam (MQ_045)
        sm.mq045Completed = questCompletedState(expProg, "MQ_045");
        if (sm.mq045Completed == ProgressTriState::TRUE_STATE) {
            sm.postGameFreeRoam = ProgressTriState::TRUE_STATE;
        } else if (sm.mq045Completed == ProgressTriState::FALSE_STATE) {
            sm.postGameFreeRoam = ProgressTriState::FALSE_STATE;
        }
    }

    // 5. Group 12: Skills & Weapons Progress
    out.skills = ExpansionProgressAdapter::buildSkillProgress(expProg);
    auto origWeapons = OriginalProgressAdapter::buildWeaponProgress(origProg);
    auto expWeapons = ExpansionProgressAdapter::buildWeaponProgress(expProg);
    out.weapons.insert(out.weapons.end(), origWeapons.begin(), origWeapons.end());
    out.weapons.insert(out.weapons.end(), expWeapons.begin(), expWeapons.end());

    // 6. Group 13: Reward Ledger (strictly non-duplicating, boss dead != reward claimed, reward-before-win -> CONFLICT)
    if (expProg.present) {
        // 6a. Canonical quests
        for (const auto& kv : expProg.quests) {
            if (!kv.second.isCanonical36F || !kv.second.stateValid) continue;
            if (kv.second.state == "COMPLETED") {
                RewardLedgerEntry e;
                e.key = {"EXPANSION_HD", out.characterKey, "QUEST_REWARD", kv.first};
                e.sourceFlag = "questState.quests." + kv.first + ".rewardClaimed";
                if (kv.second.rewardClaimedState == ProgressTriState::TRUE_STATE) {
                    e.claimState = RewardClaimState::CLAIMED;
                    e.evidenceNote = "Quest COMPLETED with explicit rewardClaimed=true.";
                } else if (kv.second.rewardClaimedState == ProgressTriState::FALSE_STATE) {
                    e.claimState = RewardClaimState::NOT_CLAIMED;
                    e.evidenceNote = "Quest COMPLETED with explicit rewardClaimed=false.";
                } else if (kv.second.rewardClaimedState == ProgressTriState::INVALID) {
                    e.claimState = RewardClaimState::INVALID;
                    e.evidenceNote = "Quest COMPLETED with invalid rewardClaimed type -> INVALID.";
                } else {
                    e.claimState = RewardClaimState::UNVERIFIED;
                    e.evidenceNote = "Quest COMPLETED without rewardClaimed evidence -> UNVERIFIED (never auto-granted).";
                }
                out.rewardLedger.record(e);
            } else if (kv.second.state == "SKIPPED_BYPASS") {
                RewardLedgerEntry e;
                e.key = {"EXPANSION_HD", out.characterKey, "QUEST_REWARD", kv.first};
                e.sourceFlag = "questState.quests." + kv.first + ".state=SKIPPED_BYPASS";
                if (kv.second.rewardClaimedState == ProgressTriState::TRUE_STATE) {
                    e.claimState = RewardClaimState::CLAIMED;
                    e.evidenceNote = "Quest SKIPPED_BYPASS with explicit rewardClaimed=true -> CLAIMED.";
                } else if (kv.second.rewardClaimedState == ProgressTriState::FALSE_STATE) {
                    e.claimState = RewardClaimState::NOT_CLAIMED;
                    e.evidenceNote = "Quest SKIPPED_BYPASS with explicit rewardClaimed=false -> NOT_CLAIMED (never auto-grants).";
                } else if (kv.second.rewardClaimedState == ProgressTriState::INVALID) {
                    e.claimState = RewardClaimState::INVALID;
                    e.evidenceNote = "Quest SKIPPED_BYPASS with invalid rewardClaimed type -> INVALID.";
                } else {
                    e.claimState = RewardClaimState::UNVERIFIED;
                    e.evidenceNote = "Quest SKIPPED_BYPASS without rewardClaimed evidence -> UNVERIFIED (never auto-grants).";
                }
                out.rewardLedger.record(e);
            }
        }

        // 6b. Boss rewards (STRICT separation + contradiction check!)
        auto recordBossReward = [&](const std::string& bossId,
                                    ProgressTriState defeated,
                                    ProgressTriState rewardGranted,
                                    const std::string& flagName) {
            if (defeated != ProgressTriState::TRUE_STATE && rewardGranted != ProgressTriState::TRUE_STATE) {
                return;
            }
            RewardLedgerEntry e;
            e.key = {"EXPANSION_HD", out.characterKey, "BOSS_REWARD", bossId};
            e.sourceFlag = flagName;
            if (rewardGranted == ProgressTriState::TRUE_STATE) {
                // Keep CLAIMED in ledger so reward is NEVER re-granted, while flagging contradiction!
                e.claimState = RewardClaimState::CLAIMED;
                if (defeated == ProgressTriState::FALSE_STATE) {
                    e.evidenceNote = "CONFLICT: " + flagName + "=true while boss defeated=false. Preserving CLAIMED lock to prevent re-grant.";
                    out.diagnostics.push_back({
                        "CONFLICT",
                        "BOSS_REWARD_BEFORE_DEFEAT",
                        flagName,
                        "Boss " + bossId + " has " + flagName + "=true while boss defeated=false."
                    });
                } else if (defeated == ProgressTriState::MISSING) {
                    e.evidenceNote = "CONFLICT: " + flagName + "=true without boss defeat evidence. Preserving CLAIMED lock to prevent re-grant.";
                    out.diagnostics.push_back({
                        "CONFLICT",
                        "BOSS_REWARD_WITHOUT_DEFEAT_EVIDENCE",
                        flagName,
                        "Boss " + bossId + " has " + flagName + "=true while boss defeated flag is missing."
                    });
                } else {
                    e.evidenceNote = "Explicit " + flagName + "=true with boss defeated=true.";
                }
            } else if (rewardGranted == ProgressTriState::FALSE_STATE) {
                e.claimState = RewardClaimState::NOT_CLAIMED;
                e.evidenceNote = "Boss defeated but explicit " + flagName + "=false (separate from defeat).";
            } else if (rewardGranted == ProgressTriState::INVALID) {
                e.claimState = RewardClaimState::INVALID;
                e.evidenceNote = "Boss " + bossId + " has invalid " + flagName + " type -> INVALID.";
            } else {
                e.claimState = RewardClaimState::UNVERIFIED;
                e.evidenceNote = "Boss defeated without explicit " + flagName + " evidence -> UNVERIFIED (never auto-granted).";
                out.diagnostics.push_back({
                    "WARNING",
                    "BOSS_REWARD_EVIDENCE_MISSING",
                    flagName,
                    "Boss " + bossId + " is defeated but " + flagName + " is missing -> marked UNVERIFIED."
                });
            }
            out.rewardLedger.record(e);
        };

        recordBossReward("boss_spider_queen", sm.spiderQueenDefeated, sm.spiderQueenRewardGranted, "worldProgress.spiderQueenRewardGranted");
        recordBossReward("boss_ancient_guardian", sm.ancientGuardianDefeated, sm.ancientGuardianRewardGranted, "worldProgress.ancientGuardianRewardGranted");
        recordBossReward("boss_wolf_god", sm.wolfGodDefeated, sm.wolfGodRewardGranted, "worldProgress.wolfGodRewardGranted");

        // 6c. Three Seals (quest items - never duplicated)
        auto recordSeal = [&](const std::string& sealId, ProgressTriState st, const std::string& flagName) {
            if (st == ProgressTriState::TRUE_STATE) {
                RewardLedgerEntry e;
                e.key = {"EXPANSION_HD", out.characterKey, "SEAL_GRANT", sealId};
                e.sourceFlag = flagName;
                e.claimState = RewardClaimState::CLAIMED;
                e.evidenceNote = "One-time seal " + sealId + " granted (non-duplicating).";
                out.rewardLedger.record(e);
            }
        };
        recordSeal("qst_an_doc", sm.hasPoisonSeal, "worldProgress.hasPoisonSeal");
        recordSeal("qst_an_linh", sm.hasSpiritSeal, "worldProgress.hasSpiritSeal");
        recordSeal("qst_an_huyet", sm.hasBloodSeal, "worldProgress.hasBloodSeal");

        // 6d. Opened chests (including 8401)
        for (int32_t chestId : expProg.openedChests) {
            RewardLedgerEntry e;
            e.key = {"EXPANSION_HD", out.characterKey, "CHEST", "chest_" + std::to_string(chestId)};
            e.sourceFlag = "worldProgress.openedChests";
            e.claimState = RewardClaimState::CLAIMED;
            e.evidenceNote = (chestId == 8401)
                ? "Chest 8401 (Huyet Nguyet Ngoc Boi) already opened -> non-duplicating."
                : "One-time chest already opened.";
            out.rewardLedger.record(e);
        }

        // Propagate any ledger conflicts into diagnostics
        for (const auto& lc : out.rewardLedger.conflicts()) {
            out.diagnostics.push_back(lc);
        }
    }

    // 7. Count severities & compute strict boolean gates
    for (const auto& d : out.diagnostics) {
        if (d.severity == "ERROR") ++out.errorCount;
        else if (d.severity == "CONFLICT") ++out.conflictCount;
        else if (d.severity == "WARNING") ++out.warningCount;
    }

    const bool anyPresent = origProg.present || expProg.present;
    const bool allPresentProgValid = (!origProg.present || origProg.valid) &&
                                     (!expProg.present || expProg.valid);
    out.inputsValid = anyPresent && allPresentProgValid && charProfile.inputsValid && (out.errorCount == 0);
    out.eligibleForComparison = out.inputsValid;

    const bool bothPresent = origProg.present && expProg.present;
    const bool hasValidKey = isValidCharacterKey(out.characterKey);
    const bool progressNeedsRecon =
        (out.conflictCount > 0) ||
        (expProg.hasUnknownQuestIds) ||
        (bothPresent && (!opts.externalLinkVerified || out.identityRelation != IdentityRelation::CONFIRMED_SAME || !hasValidKey)) ||
        (bothPresent && origProg.rmsBytesPresent && !origProg.savedFlagIsOne);

    out.needsReconciliation = charProfile.needsReconciliation || progressNeedsRecon;

    // STRICT merge gate: NEVER weaker than B1 Fix2 Codex, NEVER allows UNVERIFIED_CHARACTER!
    out.eligibleForMerge =
        out.inputsValid &&
        charProfile.eligibleForMerge &&
        origProg.present && origProg.valid &&
        (!origProg.rmsBytesPresent || origProg.savedFlagIsOne) &&
        expProg.present && expProg.valid &&
        opts.externalLinkVerified &&
        hasValidKey &&
        (out.identityRelation == IdentityRelation::CONFIRMED_SAME) &&
        !expProg.hasUnknownQuestIds &&
        !expProg.hasInvalidQuestEntries &&
        !expProg.hasDuplicateJsonKeys &&
        (out.errorCount == 0) &&
        (out.conflictCount == 0) &&
        (out.rewardLedger.conflictCount() == 0) &&
        !out.needsReconciliation;

    // 8. Classify Cases A..J deterministically
    if (!out.inputsValid) {
        if (opts.originalPostMumutaroDeletionObserved && !origProg.present && !expProg.present) {
            out.caseClass = ProgressCaseClass::CASE_E_ORIG_POST_MUMUTARO_RMS_DELETED;
        } else {
            out.caseClass = ProgressCaseClass::CASE_H_CORRUPT_OR_OUT_OF_RANGE;
        }
    } else if (opts.originalPostMumutaroDeletionObserved && !origProg.present) {
        out.caseClass = ProgressCaseClass::CASE_E_ORIG_POST_MUMUTARO_RMS_DELETED;
    } else if (origProg.present && !expProg.present) {
        out.caseClass = ProgressCaseClass::CASE_A_ORIG_ONLY_NOT_ENTERED_HD;
    } else if (!origProg.present && expProg.present) {
        if (expProg.isLegacySchema) {
            out.caseClass = ProgressCaseClass::CASE_I_LEGACY_SCHEMA_V1_V3;
        } else {
            out.caseClass = ProgressCaseClass::CASE_B_HD_ONLY_NO_ORIG;
        }
    } else {
        if (expProg.isLegacySchema) {
            out.caseClass = ProgressCaseClass::CASE_I_LEGACY_SCHEMA_V1_V3;
        } else if (!opts.externalLinkVerified || out.identityRelation != IdentityRelation::CONFIRMED_SAME || !hasValidKey) {
            out.caseClass = ProgressCaseClass::CASE_F_UNVERIFIED_LINK;
        } else if ((sm.wolfGodDefeated == ProgressTriState::TRUE_STATE ||
                    sm.mq045Completed == ProgressTriState::TRUE_STATE) &&
                   origProg.questStageG62 >= 0 && origProg.questStageG62 < 10) {
            out.caseClass = ProgressCaseClass::CASE_D_HD_DONE_ORIG_INCOMPLETE;
        } else if (opts.reentryWithClaimedRewardsCheck && out.rewardLedger.claimedCount() > 0 && out.eligibleForMerge) {
            out.caseClass = ProgressCaseClass::CASE_G_REWARD_ALREADY_CLAIMED;
        } else if (out.eligibleForMerge) {
            out.caseClass = ProgressCaseClass::CASE_J_RECONCILED_IDEMPOTENT_LINK;
        } else {
            out.caseClass = ProgressCaseClass::CASE_C_BOTH_ACTIVE_DIFFERENT_WORLDS;
        }
    }

    out.deterministicFingerprint = out.computeDeterministicFingerprint();
    return out;
}

} // namespace ns3unified
