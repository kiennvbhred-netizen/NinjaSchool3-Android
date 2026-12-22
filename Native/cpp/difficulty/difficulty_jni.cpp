#include "difficulty_adapter.hpp"
#include "difficulty_flag.hpp"
#include "expansion/expansion_jni.hpp"
#include "unified_combat/unified_combat_runtime.hpp"
#include "unified/unified_save_types.hpp"

#if defined(__ANDROID__) || defined(NS3_BUILD_JNI)
#include <jni.h>
#include <android/log.h>

namespace {
std::string jstrToStd(JNIEnv* env, jstring js) {
    if (!env || !js) return {};
    const char* utf = env->GetStringUTFChars(js, nullptr);
    if (!utf) return {};
    std::string out(utf);
    env->ReleaseStringUTFChars(js, utf);
    return out;
}
} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeIsDifficultyFeatureActive(JNIEnv*, jclass) {
    const bool active = ns3::difficulty::isUnifiedDifficultyActive();
    __android_log_print(ANDROID_LOG_INFO, "NS3-40K", "%s",
                        ns3::difficulty::getUnifiedDifficultyStatusLog().c_str());
    return active ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeBindSaveRoot(JNIEnv* env, jclass, jstring saveRootDir) {
    ns3::difficulty::globalDifficultyEngine().bindSaveRootDir(jstrToStd(env, saveRootDir));
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeLoadConfigs(JNIEnv* env, jclass,
                                                                   jstring diffProfilesJson,
                                                                   jstring balanceProfilesJson) {
    auto& eng = ns3::difficulty::globalDifficultyEngine();
    const bool ok1 = eng.config().loadDifficultyProfilesJson(jstrToStd(env, diffProfilesJson), nullptr);
    const bool ok2 = eng.config().loadBalanceProfilesJson(jstrToStd(env, balanceProfilesJson), nullptr);
    return (ok1 && ok2) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeBindActiveJourney(JNIEnv* env, jclass, jstring journeyId) {
    const auto rec = ns3::difficulty::globalDifficultyEngine().bindActiveJourney(jstrToStd(env, journeyId));
    return static_cast<jint>(rec.level);
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeGetActiveDifficulty(JNIEnv*, jclass) {
    return static_cast<jint>(ns3::difficulty::globalDifficultyEngine().activeDifficulty());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeRegisterNewGameJourney(JNIEnv* env, jclass, jstring journeyId) {
    return ns3::difficulty::globalDifficultyEngine().registerNewGameJourney(jstrToStd(env, journeyId))
        ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeNeedsDifficultySelection(JNIEnv* env, jclass, jstring journeyId) {
    return ns3::difficulty::globalDifficultyEngine().needsNewGameDifficultySelection(jstrToStd(env, journeyId))
        ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeConfirmNewGameDifficulty(JNIEnv* env, jclass,
                                                                                jstring journeyId,
                                                                                jint difficultyLevel) {
    const auto lv = ns3::difficulty::difficultyFromIntSafe(static_cast<int32_t>(difficultyLevel));
    return ns3::difficulty::globalDifficultyEngine().confirmNewGameDifficulty(jstrToStd(env, journeyId), lv)
        ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeRequestDifficultyChange(
    JNIEnv* env, jclass,
    jstring journeyId,
    jint targetLevel,
    jboolean confirmed,
    jboolean inCombat,
    jboolean inBossFight,
    jboolean inTrialArena,
    jboolean worldTransitioning,
    jboolean saveTxActive,
    jboolean inCutsceneOrQte,
    jboolean inSafeZone) {
    auto& eng = ns3::difficulty::globalDifficultyEngine();
    ns3::difficulty::DifficultyChangeContext ctx;
    ctx.journeyId = jstrToStd(env, journeyId);
    ctx.confirmed = (confirmed == JNI_TRUE);
    ctx.inCombat = (inCombat == JNI_TRUE);
    ctx.inBossFight = (inBossFight == JNI_TRUE);
    ctx.inTrialArena = (inTrialArena == JNI_TRUE);
    ctx.worldTransitioning = (worldTransitioning == JNI_TRUE);
    ctx.saveTransactionActive = (saveTxActive == JNI_TRUE);
    ctx.inCutsceneOrQte = (inCutsceneOrQte == JNI_TRUE);
    ctx.inSafeZone = (inSafeZone == JNI_TRUE);

    // 4.0BK Fix1 (BUG-40BK-03): Authoritative native enforcement EVEN when JNI is called directly bypassing UI
    if (ctx.journeyId.empty()) {
        return static_cast<jint>(ns3::difficulty::DifficultyChangeBlockReason::SAVE_TRANSACTION_ACTIVE);
    }
    if (ns3unified::hasValidBoundSaveRootDir()) {
        const std::string rootDir = ns3unified::getBoundAndroidSaveRootDir();
        if (ns3unified::isRecoveryWritesBlockedForDir(rootDir)) {
            ctx.saveTransactionActive = true;
            ctx.inSafeZone = false;
        }
    }
    if (ns3::combat::UnifiedCombatRuntime::instance().trials().arena().active) {
        ctx.inTrialArena = true;
        ctx.inSafeZone = false;
    }
    const auto liveGuard = ns3exp::getLiveDifficultyGuardSnapshot();
    if (liveGuard.expansionActive) {
        if (liveGuard.heroDead) {
            ctx.inCombat = true;
            ctx.inSafeZone = false;
        }
        if (liveGuard.inCombat) {
            ctx.inCombat = true;
            ctx.inSafeZone = false;
        }
        if (liveGuard.inBossFight) {
            ctx.inBossFight = true;
            ctx.inSafeZone = false;
        }
        if (liveGuard.worldTransitioning) {
            ctx.worldTransitioning = true;
            ctx.inSafeZone = false;
        }
        if (liveGuard.inCutsceneOrQte) {
            ctx.inCutsceneOrQte = true;
            ctx.inSafeZone = false;
        }
        if (liveGuard.currentMapId != 102) {
            ctx.inSafeZone = false;
            ctx.inCombat = true; // Enforce safe village Map 102 even when UI is bypassed
        }
    }
    const auto res = eng.requestDifficultyChange(
        static_cast<ns3::difficulty::DifficultyLevel>(targetLevel), ctx);
    return res.applied ? 0 : static_cast<jint>(res.blockReason);
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeSyncWorldDomain(JNIEnv*, jclass, jint worldDomain) {
    ns3::difficulty::globalDifficultyEngine().syncWorldDomain(static_cast<int32_t>(worldDomain));
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_UnifiedDifficultyBridge_nativeGetStatusSummary(JNIEnv* env, jclass) {
    const auto& eng = ns3::difficulty::globalDifficultyEngine();
    const std::string summary = ns3::difficulty::getUnifiedDifficultyStatusLog() +
        " level=" + ns3::difficulty::difficultyCode(eng.activeDifficulty()) +
        " journey=" + eng.activeRecord().journeyId;
    return env->NewStringUTF(summary.c_str());
}

} // extern "C"
#endif
