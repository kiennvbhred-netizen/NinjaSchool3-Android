#include "unified_progress_profile.hpp"
#include <cstdio>

namespace ns3unified {

namespace {

std::string hexU64(uint64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

std::string intSetToJson(const std::set<int32_t>& s) {
    std::string out = "[";
    bool first = true;
    for (int32_t v : s) {
        if (!first) out += ",";
        out += std::to_string(v);
        first = false;
    }
    out += "]";
    return out;
}

std::string strSetToJson(const std::set<std::string>& s) {
    std::string out = "[";
    bool first = true;
    for (const auto& v : s) {
        if (!first) out += ",";
        out += "\"" + jsonEscapeProgress(v) + "\"";
        first = false;
    }
    out += "]";
    return out;
}

} // namespace

uint64_t UnifiedProgressProfile::computeDeterministicFingerprint() const {
    uint64_t h = 14695981039346656037ULL;
    h = fnv1a64Int(h, linkSchemaVersion);
    h = fnv1a64Update(h, characterKey);
    h = fnv1a64Int(h, static_cast<int64_t>(identityRelation));
    h = fnv1a64Int(h, externalLinkVerified ? 1 : 0);
    h = fnv1a64Int(h, inputsValid ? 1 : 0);
    h = fnv1a64Int(h, eligibleForComparison ? 1 : 0);
    h = fnv1a64Int(h, eligibleForMerge ? 1 : 0);
    h = fnv1a64Int(h, needsReconciliation ? 1 : 0);
    h = fnv1a64Int(h, isDryRunOnly ? 1 : 0);
    h = fnv1a64Int(h, static_cast<int64_t>(caseClass));
    h = fnv1a64Int(h, static_cast<int64_t>(activeWorld));
    h = fnv1a64Int(h, originalMapId.value);
    h = fnv1a64Int(h, static_cast<int64_t>(originalMapId.triState));
    h = fnv1a64Int(h, expansionMapId.value);
    h = fnv1a64Int(h, static_cast<int64_t>(expansionMapId.triState));
    h = fnv1a64Int(h, originalQuestStageG62.value);
    h = fnv1a64Int(h, originalHasStoryFlagsG69 ? 1 : 0);
    if (originalHasStoryFlagsG69) {
        for (size_t i = 0; i < originalStoryFlagsG69.size(); ++i) {
            h = fnv1a64Int(h, originalStoryFlagsG69[i]);
        }
    }
    h = fnv1a64Int(h, originalHasVisitedMapsG76 ? 1 : 0);
    if (originalHasVisitedMapsG76) {
        for (size_t i = 0; i < originalVisitedMapsG76.size(); ++i) {
            h = fnv1a64Int(h, originalVisitedMapsG76[i]);
        }
    }
    h = fnv1a64Int(h, originalEquippedWeaponG78);
    h = fnv1a64Int(h, static_cast<int64_t>(originalEquippedWeaponState));
    h = fnv1a64Int(h, static_cast<int64_t>(originalMumutaroDefeated));
    h = fnv1a64Int(h, hdSchemaVersion);
    h = fnv1a64Update(h, hdActiveScope);
    h = fnv1a64Update(h, hdTrackedQuestId);
    h = fnv1a64Int(h, hdQuestsCompleted);
    h = fnv1a64Int(h, hdQuestsSkippedBypass);
    h = fnv1a64Int(h, hdQuestsActive);
    h = fnv1a64Int(h, hdQuestsReadyToTurnIn);
    h = fnv1a64Int(h, hdQuestsAvailable);
    h = fnv1a64Int(h, hdQuestsLocked);
    for (const auto& kv : hdQuestEntries) {
        h = fnv1a64Update(h, kv.first);
        h = fnv1a64Update(h, kv.second.state);
        h = fnv1a64Int(h, static_cast<int64_t>(kv.second.rewardClaimedState));
        h = fnv1a64Int(h, kv.second.isCanonical36F ? 1 : 0);
        h = fnv1a64Int(h, kv.second.stateValid ? 1 : 0);
        h = fnv1a64Int(h, static_cast<int64_t>(kv.second.stepProgress.size()));
        for (int32_t sp : kv.second.stepProgress) {
            h = fnv1a64Int(h, sp);
        }
    }
    for (const auto& cs : hdSeenCutscenes) h = fnv1a64Update(h, cs);
    for (const auto& fl : hdStoryFlags) {
        h = fnv1a64Update(h, fl.first);
        h = fnv1a64Int(h, fl.second ? 1 : 0);
    }
    for (int32_t m : hdExploredMaps) h = fnv1a64Int(h, m);
    for (int32_t c : hdOpenedChests) h = fnv1a64Int(h, c);
    for (const auto& m : hdSolvedMechanisms) h = fnv1a64Update(h, m);
    for (const auto& sc : hdOpenedShortcuts) h = fnv1a64Update(h, sc);
    for (const auto& cc : hdBrokenCocoons) h = fnv1a64Update(h, cc);
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.spiderQueenDefeated));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.hasPoisonSeal));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.spiderQueenRewardGranted));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.hasSpiritSeal));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.ancientGuardianDefeated));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.hasBloodSeal));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.ancientGuardianRewardGranted));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.hasAllThreeSeals));
    h = fnv1a64Int(h, specialMechanisms.map111EnteredWithoutThreeSeals ? 1 : 0);
    h = fnv1a64Int(h, specialMechanisms.map111ThreeSealsUnverified ? 1 : 0);
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.blizzardSwordsmanDefeated));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.mountainWinchUnlocked));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.wolfGodDefeated));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.wolfGodRewardGranted));
    h = fnv1a64Int(h, static_cast<int64_t>(specialMechanisms.mq045Completed));
    h = fnv1a64Update(h, hexU64(rewardLedger.deterministicHash()));
    h = fnv1a64Update(h, hexU64(characterProfileFingerprint));
    h = fnv1a64Int(h, errorCount);
    h = fnv1a64Int(h, conflictCount);
    return h;
}

std::string UnifiedProgressProfile::exportUnifiedJourneyLinkJson() const {
    const uint64_t fp = (deterministicFingerprint != 0) ? deterministicFingerprint : computeDeterministicFingerprint();
    const auto& sm = specialMechanisms;

    std::string out = "{";
    out += "\"linkSchemaVersion\":" + std::to_string(linkSchemaVersion);
    out += ",\"isDryRunOnly\":" + std::string(isDryRunOnly ? "true" : "false");
    out += ",\"isSyntheticTestData\":" + std::string(isSyntheticTestData ? "true" : "false");
    out += ",\"characterKey\":\"" + jsonEscapeProgress(characterKey) + "\"";
    out += ",\"identityRelation\":\"" + std::string(identityRelationToString(identityRelation)) + "\"";
    out += ",\"externalLinkVerified\":" + std::string(externalLinkVerified ? "true" : "false");
    out += ",\"inputsValid\":" + std::string(inputsValid ? "true" : "false");
    out += ",\"eligibleForComparison\":" + std::string(eligibleForComparison ? "true" : "false");
    out += ",\"eligibleForMerge\":" + std::string(eligibleForMerge ? "true" : "false");
    out += ",\"needsReconciliation\":" + std::string(needsReconciliation ? "true" : "false");
    out += ",\"caseClass\":\"" + std::string(progressCaseClassToString(caseClass)) + "\"";
    out += ",\"deterministicFingerprint\":\"" + hexU64(fp) + "\"";
    out += ",\"characterProfileFingerprint\":\"" + hexU64(characterProfileFingerprint) + "\"";

    // Group 2: World position
    out += ",\"worldPosition\":{";
    out += "\"activeWorld\":\"" + std::string(activeWorldKindToString(activeWorld)) + "\"";
    out += ",\"originalMapId\":" + std::to_string(originalMapId.value);
    out += ",\"originalMapIdState\":\"" + std::string(progressTriStateToString(originalMapId.triState)) + "\"";
    out += ",\"expansionMapId\":" + std::to_string(expansionMapId.value);
    out += ",\"expansionMapIdState\":\"" + std::string(progressTriStateToString(expansionMapId.triState)) + "\"";
    out += ",\"expansionRespawnMapId\":" + std::to_string(expansionRespawnMapId.value);
    out += ",\"expansionRespawnX\":" + std::to_string(hdRespawnX);
    out += ",\"expansionRespawnY\":" + std::to_string(hdRespawnY);
    out += ",\"expansionLastPortalId\":\"" + jsonEscapeProgress(expansionLastPortalId) + "\"";
    out += "}";

    // Group 3: Original NS3 story progress
    out += ",\"originalProgress\":{";
    out += "\"valid\":" + std::string(originalValid ? "true" : "false");
    out += ",\"questStageG62\":" + std::to_string(originalQuestStageG62.value);
    out += ",\"questStageG62State\":\"" + std::string(progressTriStateToString(originalQuestStageG62.triState)) + "\"";
    out += ",\"milestonePhase\":\"" + std::string(originalMilestonePhaseToString(originalMilestonePhase)) + "\"";
    out += ",\"hasStoryFlagsG69\":" + std::string(originalHasStoryFlagsG69 ? "true" : "false");
    out += ",\"storyFlagsG69\":[";
    if (originalHasStoryFlagsG69) {
        for (size_t i = 0; i < originalStoryFlagsG69.size(); ++i) {
            if (i > 0) out += ",";
            out += std::to_string(originalStoryFlagsG69[i]);
        }
    }
    out += "]";
    out += ",\"activeStoryFlagsG69\":" + std::to_string(originalActiveStoryFlagsG69);
    out += ",\"toyotomiHiddenG69_14\":\"" + std::string(progressTriStateToString(originalToyotomiHiddenG69_14)) + "\"";
    out += ",\"hasVisitedMapsG76\":" + std::string(originalHasVisitedMapsG76 ? "true" : "false");
    out += ",\"visitedMapsG76\":[";
    if (originalHasVisitedMapsG76) {
        for (size_t i = 0; i < originalVisitedMapsG76.size(); ++i) {
            if (i > 0) out += ",";
            out += std::to_string(originalVisitedMapsG76[i]);
        }
    }
    out += "]";
    out += ",\"visitedMapSlotsG76\":" + std::to_string(originalVisitedMapSlotsG76);
    out += ",\"equippedWeaponG78\":" + std::to_string(originalEquippedWeaponG78);
    out += ",\"equippedWeaponState\":\"" + std::string(progressTriStateToString(originalEquippedWeaponState)) + "\"";
    out += ",\"mumutaroDefeated\":\"" + std::string(progressTriStateToString(originalMumutaroDefeated)) + "\"";
    out += ",\"postMumutaroRmsDeletionCandidate\":" + std::string(postMumutaroRmsDeletionCandidate ? "true" : "false");
    out += "}";

    // Group 4-9: Expansion HD progress
    out += ",\"expansionProgress\":{";
    out += "\"valid\":" + std::string(expansionValid ? "true" : "false");
    out += ",\"schemaVersion\":" + std::to_string(hdSchemaVersion);
    out += ",\"isLegacySchema\":" + std::string(hdIsLegacySchema ? "true" : "false");
    out += ",\"quests\":{";
    out += "\"canonicalTotal\":93";
    out += ",\"activeScope\":\"" + jsonEscapeProgress(hdActiveScope) + "\"";
    out += ",\"trackedQuestId\":\"" + jsonEscapeProgress(hdTrackedQuestId) + "\"";
    out += ",\"completedCount\":" + std::to_string(hdQuestsCompleted);
    out += ",\"skippedBypassCount\":" + std::to_string(hdQuestsSkippedBypass);
    out += ",\"activeCount\":" + std::to_string(hdQuestsActive);
    out += ",\"readyToTurnInCount\":" + std::to_string(hdQuestsReadyToTurnIn);
    out += ",\"availableCount\":" + std::to_string(hdQuestsAvailable);
    out += ",\"lockedCount\":" + std::to_string(hdQuestsLocked);
    out += ",\"completedIds\":" + strSetToJson(hdCompletedQuestIds);
    out += ",\"skippedBypassIds\":" + strSetToJson(hdSkippedBypassQuestIds);
    out += ",\"unknownIds\":" + strSetToJson(hdUnknownQuestIds);
    out += ",\"entries\":{";
    bool firstQ = true;
    for (const auto& kv : hdQuestEntries) {
        if (!firstQ) out += ",";
        const auto& rec = kv.second;
        out += "\"" + jsonEscapeProgress(kv.first) + "\":{";
        out += "\"state\":\"" + jsonEscapeProgress(rec.state) + "\"";
        out += ",\"rewardClaimed\":\"" + std::string(progressTriStateToString(rec.rewardClaimedState)) + "\"";
        out += ",\"isCanonical36F\":" + std::string(rec.isCanonical36F ? "true" : "false");
        out += ",\"steps\":[";
        for (size_t i = 0; i < rec.stepProgress.size(); ++i) {
            if (i > 0) out += ",";
            out += std::to_string(rec.stepProgress[i]);
        }
        out += "]}";
        firstQ = false;
    }
    out += "}}";
    out += ",\"seenCutscenes\":" + strSetToJson(hdSeenCutscenes);
    out += ",\"unknownCutscenes\":" + strSetToJson(hdUnknownCutscenes);
    out += ",\"storyFlags\":{";
    bool firstFl = true;
    for (const auto& kv : hdStoryFlags) {
        if (!firstFl) out += ",";
        out += "\"" + jsonEscapeProgress(kv.first) + "\":" + std::string(kv.second ? "true" : "false");
        firstFl = false;
    }
    out += "}";
    out += ",\"exploredMaps\":" + intSetToJson(hdExploredMaps);
    out += ",\"visitedRooms\":" + strSetToJson(hdVisitedRooms);
    out += ",\"openedChests\":" + intSetToJson(hdOpenedChests);
    out += ",\"completedInteractables\":" + strSetToJson(hdCompletedInteractables);
    out += ",\"brokenCocoons\":" + strSetToJson(hdBrokenCocoons);
    out += ",\"openedShortcuts\":" + strSetToJson(hdOpenedShortcuts);
    out += ",\"solvedMechanisms\":" + strSetToJson(hdSolvedMechanisms);
    out += ",\"caveShrineActivated\":\"" + std::string(progressTriStateToString(hdCaveShrineActivated)) + "\"";
    out += "}";

    // Group 10-11: Special mechanisms audit
    out += ",\"specialMechanisms\":{";
    out += "\"branchPoisonEntered\":\"" + std::string(progressTriStateToString(sm.branchPoisonEntered)) + "\"";
    out += ",\"branchSpiritEntered\":\"" + std::string(progressTriStateToString(sm.branchSpiritEntered)) + "\"";
    out += ",\"branchOrderAgnosticValid\":" + std::string(sm.branchOrderAgnosticValid ? "true" : "false");
    out += ",\"cocoonsBrokenCount\":" + std::to_string(sm.cocoonsBrokenCount);
    out += ",\"spiderQueenDefeated\":\"" + std::string(progressTriStateToString(sm.spiderQueenDefeated)) + "\"";
    out += ",\"hasPoisonSeal\":\"" + std::string(progressTriStateToString(sm.hasPoisonSeal)) + "\"";
    out += ",\"spiderQueenRewardGranted\":\"" + std::string(progressTriStateToString(sm.spiderQueenRewardGranted)) + "\"";
    out += ",\"spiritPillarWestSolved\":\"" + std::string(progressTriStateToString(sm.spiritPillarWestSolved)) + "\"";
    out += ",\"spiritPillarEastSolved\":\"" + std::string(progressTriStateToString(sm.spiritPillarEastSolved)) + "\"";
    out += ",\"spiritPillarOrderAgnosticValid\":" + std::string(sm.spiritPillarOrderAgnosticValid ? "true" : "false");
    out += ",\"hasSpiritSeal\":\"" + std::string(progressTriStateToString(sm.hasSpiritSeal)) + "\"";
    out += ",\"ancientGuardianDefeated\":\"" + std::string(progressTriStateToString(sm.ancientGuardianDefeated)) + "\"";
    out += ",\"hasBloodSeal\":\"" + std::string(progressTriStateToString(sm.hasBloodSeal)) + "\"";
    out += ",\"ancientGuardianRewardGranted\":\"" + std::string(progressTriStateToString(sm.ancientGuardianRewardGranted)) + "\"";
    out += ",\"hasAllThreeSeals\":\"" + std::string(progressTriStateToString(sm.hasAllThreeSeals)) + "\"";
    out += ",\"map111EnteredWithoutThreeSeals\":" + std::string(sm.map111EnteredWithoutThreeSeals ? "true" : "false");
    out += ",\"map111ThreeSealsUnverified\":" + std::string(sm.map111ThreeSealsUnverified ? "true" : "false");
    out += ",\"map110OptionalSkipped\":" + std::string(sm.map110OptionalSkipped ? "true" : "false");
    out += ",\"vaultWardenDefeated\":\"" + std::string(progressTriStateToString(sm.vaultWardenDefeated)) + "\"";
    out += ",\"chest8401Opened\":\"" + std::string(progressTriStateToString(sm.chest8401Opened)) + "\"";
    out += ",\"hasNgocBoiOrKazumaToken\":\"" + std::string(progressTriStateToString(sm.hasNgocBoiOrKazumaToken)) + "\"";
    out += ",\"sq007KazumaCompleted\":\"" + std::string(progressTriStateToString(sm.sq007KazumaCompleted)) + "\"";
    out += ",\"hq011KazumaEchoCompleted\":\"" + std::string(progressTriStateToString(sm.hq011KazumaEchoCompleted)) + "\"";
    out += ",\"blizzardSwordsmanDefeated\":\"" + std::string(progressTriStateToString(sm.blizzardSwordsmanDefeated)) + "\"";
    out += ",\"mountainWinchUnlocked\":\"" + std::string(progressTriStateToString(sm.mountainWinchUnlocked)) + "\"";
    out += ",\"winchSeparateFromBossVerified\":" + std::string(sm.winchSeparateFromBossVerified ? "true" : "false");
    out += ",\"wolfGodDefeated\":\"" + std::string(progressTriStateToString(sm.wolfGodDefeated)) + "\"";
    out += ",\"wolfGodRewardGranted\":\"" + std::string(progressTriStateToString(sm.wolfGodRewardGranted)) + "\"";
    out += ",\"mq041Completed\":\"" + std::string(progressTriStateToString(sm.mq041Completed)) + "\"";
    out += ",\"mq042Completed\":\"" + std::string(progressTriStateToString(sm.mq042Completed)) + "\"";
    out += ",\"mq045Completed\":\"" + std::string(progressTriStateToString(sm.mq045Completed)) + "\"";
    out += ",\"postGameFreeRoam\":\"" + std::string(progressTriStateToString(sm.postGameFreeRoam)) + "\"";
    out += "}";

    // Group 12: Skills & Weapons
    out += ",\"skills\":[";
    for (size_t i = 0; i < skills.size(); ++i) {
        if (i > 0) out += ",";
        const auto& s = skills[i];
        out += "{\"skillId\":\"" + jsonEscapeProgress(s.skillId) + "\""
             + ",\"world\":\"" + jsonEscapeProgress(s.world) + "\""
             + ",\"slotIndex\":" + std::to_string(s.slotIndex)
             + ",\"keyBinding\":" + std::to_string(s.keyBinding)
             + ",\"unlockedState\":\"" + std::string(progressTriStateToString(s.unlockedState)) + "\""
             + ",\"levelState\":\"" + std::string(progressTriStateToString(s.levelState)) + "\""
             + ",\"skillLevel\":" + std::to_string(s.skillLevel)
             + ",\"masteryState\":\"" + std::string(progressTriStateToString(s.masteryState)) + "\"}";
    }
    out += "],\"weapons\":[";
    for (size_t i = 0; i < weapons.size(); ++i) {
        if (i > 0) out += ",";
        const auto& w = weapons[i];
        out += "{\"weaponId\":\"" + jsonEscapeProgress(w.weaponId) + "\""
             + ",\"ns3WeaponIndex\":" + std::to_string(w.ns3WeaponIndex)
             + ",\"world\":\"" + jsonEscapeProgress(w.world) + "\""
             + ",\"ownedState\":\"" + std::string(progressTriStateToString(w.ownedState)) + "\""
             + ",\"equippedState\":\"" + std::string(progressTriStateToString(w.equippedState)) + "\""
             + ",\"distinctFromSkill\":" + std::string(w.distinctFromSkill ? "true" : "false")
             + ",\"relatedSkillId\":\"" + jsonEscapeProgress(w.relatedSkillId) + "\"}";
    }
    out += "]";

    // Group 13: Reward Ledger
    out += ",\"rewardLedger\":" + rewardLedger.toJson();

    // Group 14: Diagnostics
    out += ",\"diagnosticsSummary\":{\"errors\":" + std::to_string(errorCount)
         + ",\"conflicts\":" + std::to_string(conflictCount)
         + ",\"warnings\":" + std::to_string(warningCount) + "}";
    out += ",\"diagnostics\":[";
    for (size_t i = 0; i < diagnostics.size(); ++i) {
        if (i > 0) out += ",";
        const auto& d = diagnostics[i];
        out += "{\"severity\":\"" + jsonEscapeProgress(d.severity) + "\""
             + ",\"code\":\"" + jsonEscapeProgress(d.code) + "\""
             + ",\"field\":\"" + jsonEscapeProgress(d.field) + "\""
             + ",\"message\":\"" + jsonEscapeProgress(d.message) + "\"}";
    }
    out += "]}";
    return out;
}

} // namespace ns3unified
