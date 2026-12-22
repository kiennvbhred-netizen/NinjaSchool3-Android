#pragma once
#include "difficulty_types.hpp"
#include <string>

namespace ns3 {
namespace difficulty {

bool isUnifiedDifficultyCompileFlagOn();
bool isUnifiedDifficultyActive();
void setUnifiedDifficultyRuntimeOverride(int32_t mode); // 0=default, 1=on (only if compile flag ON), -1=force off
std::string getUnifiedDifficultyStatusLog();

} // namespace difficulty
} // namespace ns3

extern "C" {
int ns3_unified_difficulty_is_active_c();
int ns3_unified_difficulty_compile_flag_c();
void ns3_unified_difficulty_set_override_c(int mode);
const char* ns3_unified_difficulty_status_log_c();
}
