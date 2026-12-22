#include "unified_ui_flag.hpp"
#include <atomic>

namespace ns3 {
namespace ui40i {

namespace {
std::atomic<int32_t> g_runtimeOverride{0};
}

bool isUnifiedUiCompileFlagOn() {
#if NS3_UNIFIED_UI_QA == 1
    return true;
#else
    return false;
#endif
}

bool isUnifiedUiActive() {
#if NS3_UNIFIED_UI_QA == 1
    const int32_t ov = g_runtimeOverride.load(std::memory_order_relaxed);
    return (ov >= 0);
#else
    return false;
#endif
}

void setUnifiedUiRuntimeOverride(int32_t mode) {
    g_runtimeOverride.store(mode, std::memory_order_relaxed);
}

std::string getUnifiedUiStatusLog() {
#if NS3_UNIFIED_UI_QA == 1
    return isUnifiedUiActive()
        ? "[NS3-4.0I] compile_flag=1 runtime_active=ON"
        : "[NS3-4.0I] compile_flag=1 runtime_active=OFF_OVERRIDE";
#else
    return "[NS3-4.0I] compile_flag=0 runtime_active=OFF";
#endif
}

} // namespace ui40i
} // namespace ns3

extern "C" {

int ns3_unified_ui_is_active_c() {
    return ns3::ui40i::isUnifiedUiActive() ? 1 : 0;
}

int ns3_unified_ui_compile_flag_c() {
    return ns3::ui40i::isUnifiedUiCompileFlagOn() ? 1 : 0;
}

void ns3_unified_ui_set_override_c(int mode) {
    ns3::ui40i::setUnifiedUiRuntimeOverride(mode);
}

const char* ns3_unified_ui_status_log_c() {
    static std::string cached;
    cached = ns3::ui40i::getUnifiedUiStatusLog();
    return cached.c_str();
}

} // extern "C"

#ifdef __ANDROID__
#include <jni.h>
#include <android/log.h>

extern "C" JNIEXPORT jboolean JNICALL
Java_local_ns3_Game_nativeIsUnifiedUiActive(JNIEnv* /*env*/, jclass /*cls*/) {
    const bool active = ns3::ui40i::isUnifiedUiActive();
    __android_log_print(ANDROID_LOG_INFO, "NS3-40I", "%s",
                        ns3::ui40i::getUnifiedUiStatusLog().c_str());
    return active ? JNI_TRUE : JNI_FALSE;
}
#endif
