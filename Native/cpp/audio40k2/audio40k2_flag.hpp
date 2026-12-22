#pragma once
#include <cstdint>
#include <string>

#ifndef NS3_UNIFIED_AUDIO_QA
#define NS3_UNIFIED_AUDIO_QA 0
#endif

namespace ns3 {
namespace audio40k2 {

bool isUnifiedAudioCompileFlagOn();
bool isUnifiedAudioActive();
void setUnifiedAudioRuntimeOverride(int32_t mode); // 0=default, 1=on (ignored if compile flag OFF), -1=force off
std::string getUnifiedAudioStatusLog();

} // namespace audio40k2
} // namespace ns3

extern "C" {
int ns3_unified_audio_is_active_c();
int ns3_unified_audio_compile_flag_c();
void ns3_unified_audio_set_override_c(int mode);
const char* ns3_unified_audio_status_log_c();
}
