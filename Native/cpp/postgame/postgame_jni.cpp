#include "postgame_manager.hpp"
#include "expansion/expansion_jni.hpp"
#include "unified_combat/unified_combat_runtime.hpp"
#include "unified/unified_save_types.hpp"
#include <mutex>

#if defined(__ANDROID__) || defined(NS3_BUILD_JNI)
#include <jni.h>
#include <android/log.h>

namespace {
std::mutex g_postGameMutex;

ns3::postgame::PostGameManager& sharedPostGame() {
    static ns3::postgame::PostGameManager mgr;
    return mgr;
}

std::string jstrToStd(JNIEnv* env, jstring s) {
    if (!env || !s) return "";
    const char* raw = env->GetStringUTFChars(s, nullptr);
    if (!raw) return "";
    std::string out(raw);
    env->ReleaseStringUTFChars(s, raw);
    return out;
}
} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_local_ns3_Game_nativeIsPostGameActive(JNIEnv*, jclass) {
    const bool active = ns3::postgame::isPostGameActive();
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyet40J", "%s",
                        ns3::postgame::getPostGameStatusLog().c_str());
    return active ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeGetPhase(JNIEnv*, jclass) {
    if (!ns3::postgame::isPostGameActive()) return 0;
    return static_cast<jint>(sharedPostGame().state().phase);
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeGetForgeStep(JNIEnv*, jclass) {
    if (!ns3::postgame::isPostGameActive()) return 0;
    return static_cast<jint>(sharedPostGame().state().forgeStep);
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeGetMapVisualMask(JNIEnv*, jclass, jint mapId) {
    if (!ns3::postgame::isPostGameActive()) return 0;
    const auto v = sharedPostGame().queryMapVisualState(static_cast<int32_t>(mapId));
    int32_t mask = 0;
    if (v.postGameActive) mask |= (1 << 0);
    if (v.skyRestoredNormal) mask |= (1 << 1);
    if (v.dawnOrSilverMoon) mask |= (1 << 2);
    if (v.crimsonBarrierRemoved) mask |= (1 << 3);
    if (v.portalOunioStabilized) mask |= (1 << 4);
    if (v.showHistorySteleProp) mask |= (1 << 5);
    if (v.showHaruLanternProp) mask |= (1 << 6);
    if (v.showOunioBellProp) mask |= (1 << 7);
    if (v.showWolfCrestProp) mask |= (1 << 8);
    if (v.showKurokageGuardian) mask |= (1 << 9);
    if (v.bossRespawnBlocked) mask |= (1 << 10);
    return static_cast<jint>(mask);
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeBindAndSync(
    JNIEnv* env, jclass,
    jstring saveRoot, jstring journeyId, jboolean recoveryLocked,
    jboolean wolfDefeated, jboolean mq043, jboolean mq044, jboolean mq045,
    jboolean hasKazuma, jboolean map110Discovered) {
    if (!ns3::postgame::isPostGameActive()) return JNI_FALSE;
    auto& mgr = sharedPostGame();
    auto b = mgr.bindJourney(jstrToStd(env, saveRoot), jstrToStd(env, journeyId), recoveryLocked == JNI_TRUE);
    if (!b.ok) return JNI_FALSE;
    ns3exp::WorldProgress wp;
    wp.setWolfGodDefeated(wolfDefeated == JNI_TRUE);
    if (map110Discovered == JNI_TRUE) wp.markMapExplored(110);
    auto s = mgr.syncFromWorldAndQuests(
        wp,
        mq043 == JNI_TRUE,
        mq044 == JNI_TRUE,
        mq045 == JNI_TRUE,
        hasKazuma == JNI_TRUE,
        map110Discovered == JNI_TRUE);
    return s.ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeAdvanceForgeStep(JNIEnv*, jclass, jint nextStep) {
    if (!ns3::postgame::isPostGameActive()) return JNI_FALSE;
    auto r = sharedPostGame().advanceForgeStep(static_cast<ns3::postgame::ForgeStep>(nextStep));
    return r.ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeSelectNpcDialogue(
    JNIEnv* env, jclass, jstring npcId, jboolean hasUnfinishedSideQuest) {
    if (!ns3::postgame::isPostGameActive()) return env->NewStringUTF("");
    std::string dlg = sharedPostGame().selectNpcDialogueId(
        jstrToStd(env, npcId), hasUnfinishedSideQuest == JNI_TRUE);
    return env->NewStringUTF(dlg.c_str());
}


JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeQueryForgeStatusJson(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lk(g_postGameMutex);
    if (!ns3::postgame::isPostGameActive()) {
        return env->NewStringUTF("{\"active\":false}");
    }
    auto& mgr = sharedPostGame();
    const auto& st = mgr.state();
    auto res = ns3exp::getLiveForgeResourceSnapshot();
    auto& combatRt = ns3::combat::UnifiedCombatRuntime::instance();
    const bool sword5Owned = st.bloodMoonSwordOwned
        || ((combatRt.save().ownedSwordsMask & (1u << 5)) != 0u);
    const bool recLocked = mgr.isRecoveryLocked()
        || (ns3unified::hasValidBoundSaveRootDir()
            && ns3unified::isRecoveryWritesBlockedForDir(ns3unified::getBoundAndroidSaveRootDir()));
    const bool eligible = !recLocked && !st.journeyId.empty()
        && static_cast<int32_t>(st.phase) >= static_cast<int32_t>(ns3::postgame::PostGamePhase::FREE_ROAM_UNLOCKED_MQ045);
    std::string out = "{\"active\":true"
        ",\"phase\":" + std::to_string(static_cast<int32_t>(st.phase)) +
        ",\"forgeStep\":" + std::to_string(static_cast<int32_t>(st.forgeStep)) +
        ",\"bloodMoonSwordOwned\":" + std::string(sword5Owned ? "true" : "false") +
        ",\"pendingSwordInQueue\":" + std::string(st.pendingSwordInQueue ? "true" : "false") +
        ",\"hasPendingForgeTx\":" + std::string((st.forgeTxStage != ns3::postgame::ForgeTxStage::IDLE && st.forgeTxStage != ns3::postgame::ForgeTxStage::COMMITTED) ? "true" : "false") +
        ",\"xu\":" + std::to_string(res.xu) +
        ",\"bloodStones\":" + std::to_string(res.bloodStones) +
        ",\"reqXu\":1500,\"reqBloodStones\":5" +
        ",\"bagUsed\":" + std::to_string(res.bagUsed) +
        ",\"bagMax\":" + std::to_string(res.bagMax) +
        ",\"hasKazumaAmulet\":" + std::string(res.hasKazumaAmulet ? "true" : "false") +
        ",\"recoveryLocked\":" + std::string(recLocked ? "true" : "false") +
        ",\"eligible\":" + std::string(eligible ? "true" : "false") + "}";
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeRecoverPendingForgeIfAny(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_postGameMutex);
    if (!ns3::postgame::isPostGameActive()) return JNI_FALSE;
    auto& mgr = sharedPostGame();
    if (ns3unified::hasValidBoundSaveRootDir()
        && ns3unified::isRecoveryWritesBlockedForDir(ns3unified::getBoundAndroidSaveRootDir())) {
        mgr.setRecoveryLocked(true);
        return JNI_FALSE;
    }
    auto snap = ns3exp::getLiveForgeResourceSnapshot();
    int64_t xu = snap.xu;
    int32_t stones = snap.bloodStones;
    auto& combatRt = ns3::combat::UnifiedCombatRuntime::instance();
    auto r = mgr.recoverPendingForgeIfAny(
        xu, stones, snap.bagUsed, snap.bagMax,
        combatRt.trials(), combatRt.mutableSave());
    if (r.ok) {
        int32_t consumedStones = snap.bloodStones - stones;
        if (consumedStones > 0 || xu != snap.xu) {
            ns3exp::applyLiveForgeMaterialDeltaHook(xu, consumedStones > 0 ? consumedStones : 0);
        }
        combatRt.persistSaveNow();
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeExecuteAtomicForge(JNIEnv* env, jclass, jstring txId) {
    std::lock_guard<std::mutex> lk(g_postGameMutex);
    auto makeJson = [](bool ok, const std::string& code, bool queued, bool owned, int64_t xu, int32_t stones) {
        return std::string("{\"succeeded\":") + (ok ? "true" : "false")
             + ",\"error\":\"" + code + "\""
             + ",\"queuedPending\":" + (queued ? "true" : "false")
             + ",\"bloodMoonSwordOwned\":" + (owned ? "true" : "false")
             + ",\"xu\":" + std::to_string(xu)
             + ",\"bloodStones\":" + std::to_string(stones) + "}";
    };
    if (!ns3::postgame::isPostGameActive()) {
        return env->NewStringUTF(makeJson(false, "POSTGAME_DISABLED", false, false, 0, 0).c_str());
    }
    auto& mgr = sharedPostGame();
    if (ns3unified::hasValidBoundSaveRootDir()
        && ns3unified::isRecoveryWritesBlockedForDir(ns3unified::getBoundAndroidSaveRootDir())) {
        mgr.setRecoveryLocked(true);
        return env->NewStringUTF(makeJson(false, "RECOVERY_LOCKED", false, false, 0, 0).c_str());
    }
    auto snap = ns3exp::getLiveForgeResourceSnapshot();
    int64_t xu = snap.xu;
    int32_t stones = snap.bloodStones;
    auto& combatRt = ns3::combat::UnifiedCombatRuntime::instance();
    const std::string sTx = jstrToStd(env, txId);

    // Recover any interrupted forge tx BEFORE accepting a new request
    if (mgr.state().forgeTxStage != ns3::postgame::ForgeTxStage::IDLE && mgr.state().forgeTxStage != ns3::postgame::ForgeTxStage::COMMITTED) {
        mgr.recoverPendingForgeIfAny(xu, stones, snap.bagUsed, snap.bagMax,
                                     combatRt.trials(), combatRt.mutableSave());
    }

    auto r = mgr.executeAtomicForge(
        sTx, xu, stones, snap.bagUsed, snap.bagMax,
        combatRt.trials(), combatRt.mutableSave());
    if (!r.ok) {
        return env->NewStringUTF(makeJson(false, std::to_string(static_cast<int32_t>(r.error)), mgr.state().pendingSwordInQueue,
                                          mgr.state().bloodMoonSwordOwned, snap.xu, snap.bloodStones).c_str());
    }

    // Apply exact consumed Blood Stones & Xu to live ExpansionEngine (never touches unique/quest items)
    const int32_t consumedStones = snap.bloodStones - stones;
    if (consumedStones > 0 || xu != snap.xu) {
        ns3exp::applyLiveForgeMaterialDeltaHook(xu, consumedStones > 0 ? consumedStones : 0);
    }
    // Persist Sword 5 ownership to real CDE durable save
    combatRt.persistSaveNow();

    return env->NewStringUTF(makeJson(true, std::to_string(static_cast<int32_t>(r.error)), mgr.state().pendingSwordInQueue,
                                      mgr.state().bloodMoonSwordOwned, xu, stones).c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeClaimPendingBloodMoonSword(JNIEnv* env, jclass, jstring txId) {
    std::lock_guard<std::mutex> lk(g_postGameMutex);
    auto makeJson = [](bool ok, const std::string& code, bool owned) {
        return std::string("{\"succeeded\":") + (ok ? "true" : "false")
             + ",\"error\":\"" + code + "\""
             + ",\"bloodMoonSwordOwned\":" + (owned ? "true" : "false") + "}";
    };
    if (!ns3::postgame::isPostGameActive()) {
        return env->NewStringUTF(makeJson(false, "POSTGAME_DISABLED", false).c_str());
    }
    auto& mgr = sharedPostGame();
    if (ns3unified::hasValidBoundSaveRootDir()
        && ns3unified::isRecoveryWritesBlockedForDir(ns3unified::getBoundAndroidSaveRootDir())) {
        mgr.setRecoveryLocked(true);
        return env->NewStringUTF(makeJson(false, "RECOVERY_LOCKED", false).c_str());
    }
    auto snap = ns3exp::getLiveForgeResourceSnapshot();
    auto& combatRt = ns3::combat::UnifiedCombatRuntime::instance();
    auto r = mgr.claimPendingBloodMoonSword(
        jstrToStd(env, txId), snap.bagUsed, snap.bagMax,
        combatRt.trials(), combatRt.mutableSave());
    if (r.ok) {
        combatRt.persistSaveNow();
    }
    return env->NewStringUTF(makeJson(r.ok, std::to_string(static_cast<int32_t>(r.error)), mgr.state().bloodMoonSwordOwned).c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_PostGameBridge_nativeEquipBloodMoonSwordByPlayerChoice(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_postGameMutex);
    if (!ns3::postgame::isPostGameActive()) return JNI_FALSE;
    auto& mgr = sharedPostGame();
    auto& combatRt = ns3::combat::UnifiedCombatRuntime::instance();
    auto r = mgr.equipBloodMoonSwordByPlayerChoice(combatRt.trials(), combatRt.mutableSave());
    if (r.ok) {
        combatRt.persistSaveNow();
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

} // extern "C"
#endif
