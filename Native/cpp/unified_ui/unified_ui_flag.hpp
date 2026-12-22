#pragma once
#include <cstdint>
#include <string>

#ifndef NS3_UNIFIED_UI_QA
#define NS3_UNIFIED_UI_QA 0
#endif

namespace ns3 {
namespace ui40i {

// Compile-time feature gate: strictly active ONLY when NS3_UNIFIED_UI_QA == 1.
bool isUnifiedUiCompileFlagOn();
bool isUnifiedUiActive();
void setUnifiedUiRuntimeOverride(int32_t mode); // 0=default, 1=force on (ignored if compile flag OFF), -1=force off
std::string getUnifiedUiStatusLog();

} // namespace ui40i
} // namespace ns3

extern "C" {
int ns3_unified_ui_is_active_c();
int ns3_unified_ui_compile_flag_c();
void ns3_unified_ui_set_override_c(int mode);
const char* ns3_unified_ui_status_log_c();
}
