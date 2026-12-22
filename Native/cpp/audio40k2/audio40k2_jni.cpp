#include "audio40k2_flag.hpp"
#include "audio40k2_queue.hpp"

#ifdef __ANDROID__
#include <jni.h>
#include <android/log.h>

extern "C" {

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativeIsAudioFeatureActive(JNIEnv*, jclass) {
    const bool active = ns3::audio40k2::isUnifiedAudioActive();
    __android_log_print(ANDROID_LOG_INFO, "NS3-40K2", "%s",
                        ns3::audio40k2::getUnifiedAudioStatusLog().c_str());
    return active ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativePushEvent(
    JNIEnv*, jclass, jint eventId, jint param1, jint param2, jlong nowMs, jlong dedupId) {
    return ns3::audio40k2::globalAudioQueue().pushEvent(
        static_cast<int32_t>(eventId),
        static_cast<int32_t>(param1),
        static_cast<int32_t>(param2),
        static_cast<int64_t>(nowMs),
        static_cast<uint64_t>(dedupId)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativePushOneTimeRewardEvent(
    JNIEnv* env, jclass, jstring rewardKey, jint eventId, jint param1, jlong nowMs) {
    if (!env || !rewardKey) return JNI_FALSE;
    const char* utf = env->GetStringUTFChars(rewardKey, nullptr);
    if (!utf) return JNI_FALSE;
    std::string key(utf);
    env->ReleaseStringUTFChars(rewardKey, utf);
    return ns3::audio40k2::globalAudioQueue().pushOneTimeRewardEvent(
        key, static_cast<int32_t>(eventId), static_cast<int32_t>(param1), static_cast<int64_t>(nowMs))
        ? JNI_TRUE : JNI_FALSE;
}

// Returns packed int[] = [eventId, param1, param2, priority, ...] for zero-allocation batch polling
JNIEXPORT jintArray JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativeDrainEventBatch(JNIEnv* env, jclass, jint maxEvents) {
    if (!env || !ns3::audio40k2::isUnifiedAudioActive()) {
        return env ? env->NewIntArray(0) : nullptr;
    }
    const auto batch = ns3::audio40k2::globalAudioQueue().drainBatch(
        maxEvents > 0 ? static_cast<size_t>(maxEvents) : 32u);
    jintArray arr = env->NewIntArray(static_cast<jsize>(batch.size() * 4));
    if (!arr || batch.empty()) return arr;
    std::vector<jint> flat;
    flat.reserve(batch.size() * 4);
    for (const auto& ev : batch) {
        flat.push_back(ev.eventId);
        flat.push_back(ev.param1);
        flat.push_back(ev.param2);
        flat.push_back(ev.priority);
    }
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(flat.size()), flat.data());
    return arr;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativeClearTransientQueue(JNIEnv*, jclass) {
    ns3::audio40k2::globalAudioQueue().clearTransient();
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_Audio40K2Bridge_nativeGetStatusLog(JNIEnv* env, jclass) {
    std::string s = ns3::audio40k2::getUnifiedAudioStatusLog();
    if (ns3::audio40k2::isUnifiedAudioActive()) { s += " | " + ns3::audio40k2::globalAudioQueue().buildCompactQaSummary(); }
    return env->NewStringUTF(s.c_str());
}

} // extern "C"
#endif
