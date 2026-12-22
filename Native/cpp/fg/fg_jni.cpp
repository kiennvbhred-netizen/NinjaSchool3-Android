#include "fg_runtime_manager.hpp"

#if defined(__ANDROID__) || defined(NS3_BUILD_JNI)
#include <jni.h>
#include <android/log.h>
#include <string>

namespace {
std::string jstrToStd(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}
} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL Java_local_ns3_FgRuntimeBridge_nativeIsEnabled(JNIEnv*, jclass) {
    return ns3fg::g_unified_fg_enabled ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_local_ns3_FgRuntimeBridge_nativeSetEnabled(JNIEnv*, jclass, jboolean enabled) {
    ns3fg::g_unified_fg_enabled = (enabled == JNI_TRUE);
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetFG", "setEnabled=%d mode=%s",
                        ns3fg::g_unified_fg_enabled ? 1 : 0, ns3fg::unifiedFgBuildMode());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeBootstrap(
    JNIEnv* env, jclass, jstring jSaveRootDir, jstring jQuests40fJson, jlong bootNowMs) {
    std::string dir = jstrToStd(env, jSaveRootDir);
    std::string qJson = jstrToStd(env, jQuests40fJson);
    auto r = ns3fg::FgRuntimeManager::instance().bootstrap(dir, qJson, static_cast<int64_t>(bootNowMs));
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativePollBaseTriggers(
    JNIEnv* env, jclass, jlong nowMs) {
    auto r = ns3fg::FgRuntimeManager::instance().pollBaseWorldTriggers(static_cast<int64_t>(nowMs));
    std::string out = (r.ok ? "OK:" : "NONE:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeInteractBaseWorld(
    JNIEnv* env, jclass, jlong nowMs, jboolean isNewPress, jboolean useBackup14, jboolean skipCutscene) {
    auto r = ns3fg::FgRuntimeManager::instance().interactBaseWorld(
        static_cast<int64_t>(nowMs),
        isNewPress == JNI_TRUE,
        useBackup14 == JNI_TRUE,
        skipCutscene == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeInteractOldSaveCatchup(
    JNIEnv* env, jclass, jboolean skipCutscene) {
    auto r = ns3fg::FgRuntimeManager::instance().interactOldSaveCatchup(skipCutscene == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeInteractPortalFromExpansion(
    JNIEnv* env, jclass, jlong nowMs, jint expMapId, jint heroX, jint heroY,
    jint level, jint hp, jint maxHp, jint mp, jint maxMp, jint exp, jint xu,
    jint hpPot, jint mpPot, jboolean isDead, jboolean isNewPress, jboolean useBackup14, jintArray tiers) {
    ns3fg::HeroStatsSnapshot st;
    if (tiers && env->GetArrayLength(tiers)==6) {
        jint v[6]; env->GetIntArrayRegion(tiers,0,6,v);
        st.hpTier0=v[0]; st.hpTier1=v[1]; st.hpTier2=v[2];
        st.mpTier0=v[3]; st.mpTier1=v[4]; st.mpTier2=v[5];
        st.hasProjectedTiers=true;
    }
    st.level = level;
    st.hp = hp;
    st.maxHp = maxHp;
    st.mp = mp;
    st.maxMp = maxMp;
    st.exp = exp;
    st.xu = xu;
    st.hpPotions = hpPot;
    st.mpPotions = mpPot;
    st.isDead = (isDead == JNI_TRUE) || (hp <= 0);
    auto r = ns3fg::FgRuntimeManager::instance().interactPortalFromExpansion(
        static_cast<int64_t>(nowMs), expMapId, heroX, heroY, st,
        isNewPress == JNI_TRUE, useBackup14 == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT void JNICALL Java_local_ns3_FgRuntimeBridge_nativeReleaseInteractButton(JNIEnv*, jclass) {
    ns3fg::FgRuntimeManager::instance().releaseInteractButton();
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeCompleteOrSkipCutscene(
    JNIEnv* env, jclass, jint cutsceneId, jboolean skipped) {
    auto r = ns3fg::FgRuntimeManager::instance().completeOrSkipCutscene(
        static_cast<ns3fg::FgCutsceneId>(cutsceneId), skipped == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeNotifyMap101Milestone(
    JNIEnv* env, jclass, jint milestoneKind, jint heroX, jint heroY, jboolean skipped) {
    auto r = ns3fg::FgRuntimeManager::instance().notifyMap101Milestone(
        milestoneKind, heroX, heroY, skipped == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeNotifyHeroDeathNearPortal(JNIEnv* env, jclass) {
    auto r = ns3fg::FgRuntimeManager::instance().notifyHeroDeathNearPortal();
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL Java_local_ns3_FgRuntimeBridge_nativeNotifyWorldRespawn(
    JNIEnv* env, jclass, jboolean useBackup14) {
    auto r = ns3fg::FgRuntimeManager::instance().notifyWorldRespawn(useBackup14 == JNI_TRUE);
    std::string out = (r.ok ? "OK:" : "ERR:") + r.code;
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jint JNICALL Java_local_ns3_FgRuntimeBridge_nativeFillHudSnapshot(
    JNIEnv* env, jclass, jintArray outBuf) {
    if (!outBuf || env->GetArrayLength(outBuf) < 16) return 0;
    auto h = ns3fg::FgRuntimeManager::instance().buildHudSnapshot();
    jint tmp[16] = {
        h.fgEnabled, h.sealState, h.worldKind, h.mapId,
        h.heroX, h.heroY, h.g62, h.g76_14,
        h.showToriiEchoMap11, h.showOunioPortalMap14, h.canInteractAnchor,
        h.activeCutsceneId, h.hasBoundTalisman, h.completedLinkCount,
        h.recoveryBlocked, h.useBackup14
    };
    env->SetIntArrayRegion(outBuf, 0, 16, tmp);
    return 16;
}

} // extern "C"
#endif
