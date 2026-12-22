#include "unified_combat_runtime.hpp"
#include <algorithm>
#include <cstdint>
#include <string>

extern "C" {

int ns3_unified_combat_is_active_c() {
    return ns3::combat::isUnifiedCombatActive() ? 1 : 0;
}

int ns3_unified_combat_compile_flag_c() {
    return ns3::combat::isUnifiedCombatCompileFlagOn() ? 1 : 0;
}

void ns3_unified_combat_set_override_c(int mode) {
    ns3::combat::setUnifiedCombatRuntimeOverride(mode);
}

const char* ns3_unified_combat_status_log_c() {
    static std::string cached;
    cached = ns3::combat::getUnifiedCombatStatusLog();
    return cached.c_str();
}

int32_t ns3_unified_combat_fill_state_c(int32_t* outBuf, int32_t maxLen) {
    if (!outBuf || maxLen < 20) return 0;
    const int32_t cap = (maxLen >= ns3::combat::kRenderIntBufferLenV2)
        ? ns3::combat::kRenderIntBufferLenV2
        : 20;
    return ns3::combat::UnifiedCombatRuntime::instance().fillRenderIntBuffer(outBuf, cap);
}

int32_t ns3_unified_combat_fill_arena_scene_c(int32_t* outBuf, int32_t maxLen) {
    return ns3::combat::UnifiedCombatRuntime::instance().fillArenaSceneBuffer(outBuf, maxLen);
}

int32_t ns3_unified_combat_fill_skill_stats_c(int32_t* outBuf, int32_t maxLen) {
    return ns3::combat::UnifiedCombatRuntime::instance().fillSkillStatsBuffer(outBuf, maxLen);
}

// 4.0CDE Fix5 (BUG-40CDE-F4-04): Original Echigo/Oshin shop hooks for game.cpp / game.inc
// Returns ShopDisplayMode: 0 = PURCHASABLE (or flag OFF), 1 = QUEST_HINT, 2 = ALREADY_OWNED_HINT
int32_t ns3_unified_combat_eval_original_shop_weapon_c(int32_t originalShopIndex, int32_t* outLinkedArenaId) {
    return ns3::combat::UnifiedCombatRuntime::instance().evaluateOriginalShopWeapon(originalShopIndex, outLinkedArenaId);
}

const char* ns3_unified_combat_original_shop_hint_c(int32_t originalShopIndex) {
    static std::string cachedHint;
    cachedHint = ns3::combat::UnifiedCombatRuntime::instance().getOriginalShopWeaponHintVi(originalShopIndex);
    return cachedHint.c_str();
}

} // extern "C"

#ifdef __ANDROID__
#include <jni.h>
#include <android/log.h>

namespace {
std::string jstrToStd(JNIEnv* env, jstring js) {
    if (!js) return "";
    const char* raw = env->GetStringUTFChars(js, nullptr);
    if (!raw) return "";
    std::string out(raw);
    env->ReleaseStringUTFChars(js, raw);
    return out;
}
} // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_Game_nativeIsUnifiedCombatActive(JNIEnv* /*env*/, jclass /*cls*/) {
    const bool active = ns3::combat::isUnifiedCombatActive();
    __android_log_print(ANDROID_LOG_INFO, "NS3-40CDE", "%s durableSave=%d stateBufLen=%d",
                        ns3::combat::getUnifiedCombatStatusLog().c_str(),
                        ns3::combat::UnifiedCombatRuntime::instance().isDurableSaveAttached() ? 1 : 0,
                        ns3::combat::kRenderIntBufferLenV2);
    return active ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeLoadConfigs(
    JNIEnv* env, jclass /*cls*/,
    jstring swordsJson, jstring trialsJson, jstring skillsJson, jstring balanceJson) {
    const bool ok = ns3::combat::UnifiedCombatRuntime::instance().loadConfigsFromJson(
        jstrToStd(env, swordsJson),
        jstrToStd(env, trialsJson),
        jstrToStd(env, skillsJson),
        jstrToStd(env, balanceJson));
    __android_log_print(ANDROID_LOG_INFO, "NS3-40CDE", "loadConfigsFromJson ok=%d", ok ? 1 : 0);
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeAttachDurableStorage(
    JNIEnv* env, jclass /*cls*/,
    jstring saveRootDir, jstring journeyId, jboolean identityVerified, jboolean recoveryLocked) {
    const bool ok = ns3::combat::UnifiedCombatRuntime::instance().attachDurableStorage(
        jstrToStd(env, saveRootDir),
        jstrToStd(env, journeyId),
        identityVerified == JNI_TRUE,
        recoveryLocked == JNI_TRUE);
    __android_log_print(ANDROID_LOG_INFO, "NS3-40CDE", "attachDurableStorage ok=%d durableSave=%d",
                        ok ? 1 : 0,
                        ns3::combat::UnifiedCombatRuntime::instance().isDurableSaveAttached() ? 1 : 0);
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeDetachAndReset(JNIEnv* /*env*/, jclass /*cls*/) {
    ns3::combat::UnifiedCombatRuntime::instance().detachAndResetRamState();
}

extern "C" JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeSyncProgression(
    JNIEnv* /*env*/, jclass /*cls*/,
    jint ownedSwordsMask, jint unlockedSkillsMask, jint minSkillPoints) {
    ns3::combat::UnifiedCombatRuntime::instance().syncProgressionFromHost(
        static_cast<uint32_t>(ownedSwordsMask),
        static_cast<uint32_t>(unlockedSkillsMask),
        static_cast<int32_t>(minSkillPoints));
}

extern "C" JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeEvaluateGameplaySkillUnlocks(
    JNIEnv* /*env*/, jclass /*cls*/,
    jboolean oshinVisitedOrPassed,
    jboolean toyotomiTrialCleared,
    jboolean hasPhoenixFeather,
    jboolean dragonFlameTrialCleared,
    jboolean phongNguyetMasterCleared,
    jboolean atMap109,
    jint sealsOwned,
    jboolean wolfGodDefeated,
    jint worldMilestoneMask) {
    ns3::skills::SkillQuestContext ctx;
    ctx.oshinVisitedOrPassed = (oshinVisitedOrPassed == JNI_TRUE);
    ctx.toyotomiTrialCleared = (toyotomiTrialCleared == JNI_TRUE);
    ctx.hasPhoenixFeather = (hasPhoenixFeather == JNI_TRUE);
    ctx.dragonFlameTrialCleared = (dragonFlameTrialCleared == JNI_TRUE);
    ctx.phongNguyetMasterCleared = (phongNguyetMasterCleared == JNI_TRUE);
    ctx.atMap109 = (atMap109 == JNI_TRUE);
    ctx.sealsOwned = static_cast<int32_t>(sealsOwned);
    ctx.wolfGodDefeated = (wolfGodDefeated == JNI_TRUE);
    return static_cast<jint>(ns3::combat::UnifiedCombatRuntime::instance().evaluateGameplaySkillUnlocks(
        ctx, static_cast<uint32_t>(worldMilestoneMask)));
}

extern "C" JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeStepOriginalMotionOnly(
    JNIEnv* /*env*/, jclass /*cls*/,
    jfloat dt, jfloat moveX, jboolean attack) {
    ns3::combat::UnifiedCombatRuntime::instance().stepOriginalMotionOnly(
        dt, moveX, attack == JNI_TRUE);
}

extern "C" JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeStepInput(
    JNIEnv* /*env*/, jclass /*cls*/,
    jfloat dt, jfloat moveX, jboolean jump, jboolean dash, jboolean attack, jint skillSlot) {
    ns3::combat::CombatInputFrame in;
    in.moveX = moveX;
    in.jumpPressed = (jump == JNI_TRUE);
    in.dashPressed = (dash == JNI_TRUE);
    in.attackPressed = (attack == JNI_TRUE);
    in.skillSlotPressed = skillSlot;
    ns3::combat::UnifiedCombatRuntime::instance().stepGameplay(dt, in);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeEnterTrialArenaWithHero(
    JNIEnv* /*env*/, jclass /*cls*/,
    jint trialIndex, jint hostMapId, jint hostX, jint hostY,
    jint hostHp, jint hostMaxHp, jint hostMp, jint hostMaxMp) {
    return ns3::combat::UnifiedCombatRuntime::instance().enterTrialArenaWithHeroState(
        trialIndex, hostMapId, hostX, hostY, hostHp, hostMaxHp, hostMp, hostMaxMp) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeEnterTrialArena(JNIEnv* /*env*/, jclass /*cls*/, jint trialIndex) {
    return ns3::combat::UnifiedCombatRuntime::instance().enterTrialArena(trialIndex) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeExitTrialArena(JNIEnv* /*env*/, jclass /*cls*/) {
    ns3::combat::UnifiedCombatRuntime::instance().exitTrialArena();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeConsumeArenaExitHeroState(
    JNIEnv* env, jclass /*cls*/, jintArray outArr) {
    if (!outArr || env->GetArrayLength(outArr) < ns3::combat::kArenaExitSyncIntBufferLen) {
        return JNI_FALSE;
    }
    int32_t mapId = 101, x = 112, y = 206, hp = 0, mp = 0;
    bool dead = false;
    if (!ns3::combat::UnifiedCombatRuntime::instance().consumeArenaExitHeroState(mapId, x, y, hp, mp, dead)) {
        return JNI_FALSE;
    }
    jint tmp[ns3::combat::kArenaExitSyncIntBufferLen] = {
        mapId, x, y, hp, mp, dead ? 1 : 0
    };
    env->SetIntArrayRegion(outArr, 0, ns3::combat::kArenaExitSyncIntBufferLen, tmp);
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeInteractPuzzle(JNIEnv* /*env*/, jclass /*cls*/) {
    return ns3::combat::UnifiedCombatRuntime::instance().interactPuzzle() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeEquipSword(JNIEnv* /*env*/, jclass /*cls*/, jint swordId) {
    return ns3::combat::UnifiedCombatRuntime::instance().equipSword(swordId) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeUpgradeSkill(JNIEnv* /*env*/, jclass /*cls*/, jint slotIndex) {
    return ns3::combat::UnifiedCombatRuntime::instance().upgradeSkill(slotIndex) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeFillState(JNIEnv* env, jclass /*cls*/, jintArray outArr) {
    if (!outArr) return 0;
    const jsize len = env->GetArrayLength(outArr);
    if (len < 20) return 0;
    int32_t tmp[ns3::combat::kRenderIntBufferLenV2];
    const int32_t cap = (len >= ns3::combat::kRenderIntBufferLenV2)
        ? ns3::combat::kRenderIntBufferLenV2
        : 20;
    const int32_t count = ns3_unified_combat_fill_state_c(tmp, cap);
    if (count > 0) {
        env->SetIntArrayRegion(outArr, 0, count, reinterpret_cast<const jint*>(tmp));
    }
    return count;
}

extern "C" JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeFillArenaScene(JNIEnv* env, jclass /*cls*/, jintArray outArr) {
    if (!outArr) return 0;
    const jsize len = env->GetArrayLength(outArr);
    if (len < ns3::combat::kArenaSceneIntBufferLenLegacy) return 0;
    int32_t tmp[ns3::combat::kArenaSceneIntBufferLen];
    const int32_t cap = (len >= ns3::combat::kArenaSceneIntBufferLen)
        ? ns3::combat::kArenaSceneIntBufferLen
        : ns3::combat::kArenaSceneIntBufferLenLegacy;
    const int32_t count = ns3_unified_combat_fill_arena_scene_c(tmp, cap);
    if (count > 0) {
        env->SetIntArrayRegion(outArr, 0, count, reinterpret_cast<const jint*>(tmp));
    }
    return count;
}

extern "C" JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedCombatBridge_nativeFillSkillStats(JNIEnv* env, jclass /*cls*/, jintArray outArr) {
    if (!outArr) return 0;
    const jsize len = env->GetArrayLength(outArr);
    if (len < ns3::combat::kSkillStatsIntBufferLen) return 0;
    int32_t tmp[ns3::combat::kSkillStatsIntBufferLen];
    const int32_t count = ns3_unified_combat_fill_skill_stats_c(tmp, ns3::combat::kSkillStatsIntBufferLen);
    if (count > 0) {
        env->SetIntArrayRegion(outArr, 0, count, reinterpret_cast<const jint*>(tmp));
    }
    return count;
}
#endif
