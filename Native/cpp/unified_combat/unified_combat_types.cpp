#include "unified_combat_types.hpp"
#include <atomic>
#include <sstream>

namespace ns3 {
namespace combat {

namespace {
std::atomic<int32_t> g_runtimeOverride{-1};
} // namespace

bool isUnifiedCombatCompileFlagOn() {
#if NS3_UNIFIED_COMBAT_QA == 1
    return true;
#else
    return false;
#endif
}

bool isUnifiedCombatActive() {
    const int32_t ov = g_runtimeOverride.load(std::memory_order_relaxed);
    if (ov == 0) {
        return false;
    }
    if (ov == 1) {
        return isUnifiedCombatCompileFlagOn();
    }
    return isUnifiedCombatCompileFlagOn();
}

void setUnifiedCombatRuntimeOverride(int32_t mode) {
    if (mode < -1 || mode > 1) {
        mode = -1;
    }
    g_runtimeOverride.store(mode, std::memory_order_relaxed);
}

std::string getUnifiedCombatStatusLog() {
    std::ostringstream oss;
    oss << "[NS3-4.0CDE] compile_flag=" << (isUnifiedCombatCompileFlagOn() ? "1" : "0")
        << " runtime_active=" << (isUnifiedCombatActive() ? "ON" : "OFF");
    return oss.str();
}

} // namespace combat
} // namespace ns3
