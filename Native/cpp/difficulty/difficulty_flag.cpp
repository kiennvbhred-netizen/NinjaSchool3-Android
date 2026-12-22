#include "difficulty_flag.hpp"
#include <atomic>

namespace ns3 {
namespace difficulty {

namespace {
std::atomic<int32_t> g_diffRuntimeOverride{0};
}

bool isUnifiedDifficultyCompileFlagOn() {
#if NS3_UNIFIED_DIFFICULTY_QA == 1
    return true;
#else
    return false;
#endif
}

bool isUnifiedDifficultyActive() {
#if NS3_UNIFIED_DIFFICULTY_QA == 1
    const int32_t ov = g_diffRuntimeOverride.load(std::memory_order_relaxed);
    return (ov >= 0);
#else
    return false;
#endif
}

void setUnifiedDifficultyRuntimeOverride(int32_t mode) {
    g_diffRuntimeOverride.store(mode, std::memory_order_relaxed);
}

std::string getUnifiedDifficultyStatusLog() {
#if NS3_UNIFIED_DIFFICULTY_QA == 1
    return isUnifiedDifficultyActive()
        ? "[NS3-4.0K] compile_flag=1 runtime_active=ON"
        : "[NS3-4.0K] compile_flag=1 runtime_active=OFF_OVERRIDE";
#else
    return "[NS3-4.0K] compile_flag=0 runtime_active=OFF";
#endif
}

} // namespace difficulty
} // namespace ns3

extern "C" {

int ns3_unified_difficulty_is_active_c() {
    return ns3::difficulty::isUnifiedDifficultyActive() ? 1 : 0;
}

int ns3_unified_difficulty_compile_flag_c() {
    return ns3::difficulty::isUnifiedDifficultyCompileFlagOn() ? 1 : 0;
}

void ns3_unified_difficulty_set_override_c(int mode) {
    ns3::difficulty::setUnifiedDifficultyRuntimeOverride(mode);
}

const char* ns3_unified_difficulty_status_log_c() {
    static std::string cached;
    cached = ns3::difficulty::getUnifiedDifficultyStatusLog();
    return cached.c_str();
}

} // extern "C"
