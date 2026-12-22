#include "audio40k2_flag.hpp"
#include <atomic>

namespace ns3 {
namespace audio40k2 {

namespace {
std::atomic<int32_t> g_audioRuntimeOverride{0};
}

bool isUnifiedAudioCompileFlagOn() {
#if NS3_UNIFIED_AUDIO_QA == 1
    return true;
#else
    return false;
#endif
}

bool isUnifiedAudioActive() {
#if NS3_UNIFIED_AUDIO_QA == 1
    return g_audioRuntimeOverride.load(std::memory_order_relaxed) >= 0;
#else
    return false;
#endif
}

void setUnifiedAudioRuntimeOverride(int32_t mode) {
    g_audioRuntimeOverride.store(mode, std::memory_order_relaxed);
}

std::string getUnifiedAudioStatusLog() {
#if NS3_UNIFIED_AUDIO_QA == 1
    return isUnifiedAudioActive()
        ? "[NS3-4.0K2] compile_flag=1 runtime_active=ON"
        : "[NS3-4.0K2] compile_flag=1 runtime_active=OFF_OVERRIDE";
#else
    return "[NS3-4.0K2] compile_flag=0 runtime_active=OFF";
#endif
}

} // namespace audio40k2
} // namespace ns3

extern "C" {
int ns3_unified_audio_is_active_c() { return ns3::audio40k2::isUnifiedAudioActive() ? 1 : 0; }
int ns3_unified_audio_compile_flag_c() { return ns3::audio40k2::isUnifiedAudioCompileFlagOn() ? 1 : 0; }
void ns3_unified_audio_set_override_c(int mode) { ns3::audio40k2::setUnifiedAudioRuntimeOverride(mode); }
const char* ns3_unified_audio_status_log_c() {
    static std::string s;
    s = ns3::audio40k2::getUnifiedAudioStatusLog();
    return s.c_str();
}
}
