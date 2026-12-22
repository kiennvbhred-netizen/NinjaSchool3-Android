#include "audio40k2_queue.hpp"
#include <algorithm>
#include <sstream>

namespace ns3 {
namespace audio40k2 {

int32_t Audio40K2EventQueue::defaultCooldownMs(int32_t eventId) {
    switch (eventId) {
        case EVT_STEP_GRASS:
        case EVT_STEP_STONE:
        case EVT_STEP_SNOW:      return 210;
        case EVT_SWORD_SWING:    return 80;
        case EVT_SWORD_HIT:      return 55;  // caps AoE / shadow-clone hit overlap
        case EVT_MOB_HIT:        return 65;
        case EVT_ELITE_ATTACK:   return 140;
        case EVT_PROJECTILE_CHAIN: return 75;
        case EVT_DIALOGUE_BLIP:  return 75;
        case EVT_UI_SELECT:      return 60;
        case EVT_ITEM_PICKUP:    return 55;
        case EVT_SKILL_LV5_PROC: return 110; // caps chain/clone overlap
        case EVT_QTE_PROMPT:
        case EVT_BOSS_DANGER_WARN:
        case EVT_BOSS_PHASE_SHIFT:
        case EVT_BOSS_ROAR:
        case EVT_PORTAL_14_101:
        case EVT_ENHANCE_RESULT:
        case EVT_FORGE_BLOODMOON:
        case EVT_BGM_MAP_CHANGE:
        case EVT_BGM_BOSS_START:
        case EVT_BGM_BOSS_END:
        case EVT_BGM_POSTGAME_DAWN: return 0; // never throttle critical cues
        default:                 return 40;
    }
}

int32_t Audio40K2EventQueue::defaultPriority(int32_t eventId) {
    switch (eventId) {
        case EVT_QTE_PROMPT:
        case EVT_BOSS_DANGER_WARN:
        case EVT_BOSS_PHASE_SHIFT:
        case EVT_BOSS_ROAR:
        case EVT_PERFECT_DODGE:
        case EVT_PARRY_COUNTER:
        case EVT_PORTAL_14_101:
        case EVT_FORGE_BLOODMOON:
        case EVT_BGM_MAP_CHANGE:
        case EVT_BGM_BOSS_START:
        case EVT_BGM_BOSS_END:
        case EVT_BGM_POSTGAME_DAWN: return PRIO_DANGER_QTE;
        case EVT_SWORD_HIT:
        case EVT_SWORD_SWING:
        case EVT_COMBO_FINISHER:
        case EVT_CRIT_HIT:
        case EVT_GUARD_BLOCK:
        case EVT_ELITE_ATTACK:
        case EVT_SKILL_CAST:
        case EVT_SKILL_LV5_PROC:
        case EVT_AWAKENING_BURST:
        case EVT_HERO_HURT:
        case EVT_HERO_DEATH:     return PRIO_COMBAT;
        case EVT_STEP_GRASS:
        case EVT_STEP_STONE:
        case EVT_STEP_SNOW:
        case EVT_DIALOGUE_BLIP:  return PRIO_LOW;
        default:                 return PRIO_NORMAL;
    }
}

bool Audio40K2EventQueue::pushEvent(int32_t eventId,
                                    int32_t param1,
                                    int32_t param2,
                                    int64_t nowMs,
                                    uint64_t dedupInstanceId) {
    if (!isUnifiedAudioActive() || eventId == EVT_NONE) {
        return false;
    }
    std::lock_guard<std::mutex> lk(mu_);

    // 1. Exact instance deduplication with FIFO ring eviction (never abrupt clear)
    if (dedupInstanceId != 0) {
        if (seenInstanceIds_.find(dedupInstanceId) != seenInstanceIds_.end()) {
            droppedThrottle_++;
            return false;
        }
        if (seenInstanceOrder_.size() >= kMaxSeenInstanceRing) {
            const uint64_t oldest = seenInstanceOrder_.front();
            seenInstanceOrder_.pop_front();
            seenInstanceIds_.erase(oldest);
        }
        seenInstanceIds_.insert(dedupInstanceId);
        seenInstanceOrder_.push_back(dedupInstanceId);
    }

    // 2. Per-event anti-overlap cooldown (monotonic-safe: clock rollback never blocks valid next event)
    const int32_t cd = defaultCooldownMs(eventId);
    if (cd > 0) {
        auto it = lastEventMs_.find(eventId);
        if (it != lastEventMs_.end() && nowMs >= it->second && (nowMs - it->second) < cd) {
            droppedThrottle_++;
            return false;
        }
        lastEventMs_[eventId] = nowMs;
    }

    const int32_t prio = defaultPriority(eventId);

    // 3. Bounded capacity: if full, evict lowest-priority older item so QTE/Boss/Danger never drops
    if (queue_.size() >= kMaxQueuedAudioEvents) {
        auto minIt = std::min_element(queue_.begin(), queue_.end(),
            [](const QueuedAudioEvent& a, const QueuedAudioEvent& b) {
                return a.priority < b.priority;
            });
        if (minIt != queue_.end() && minIt->priority < prio) {
            queue_.erase(minIt);
            droppedOverflow_++;
        } else {
            droppedOverflow_++;
            return false;
        }
    }

    queue_.push_back({eventId, param1, param2, prio, nowMs});
    enqueuedTotal_++;
    enqueuedByEvent_[eventId]++;
    return true;
}

bool Audio40K2EventQueue::pushOneTimeRewardEvent(const std::string& rewardKey,
                                                 int32_t eventId,
                                                 int32_t param1,
                                                 int64_t nowMs) {
    if (!isUnifiedAudioActive() || rewardKey.empty()) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (grantedRewardKeys_.find(rewardKey) != grantedRewardKeys_.end()) {
            droppedDuplicateReward_++;
            return false; // Already played on first grant; never replay on load/save/reopen
        }
        grantedRewardKeys_.insert(rewardKey);
    }
    return pushEvent(eventId, param1, 0, nowMs, 0);
}

std::vector<QueuedAudioEvent> Audio40K2EventQueue::drainBatch(size_t maxCount) {
    std::lock_guard<std::mutex> lk(mu_);
    if (queue_.empty()) return {};
    const size_t n = std::min(maxCount, queue_.size());
    std::vector<QueuedAudioEvent> out(queue_.begin(), queue_.begin() + static_cast<std::ptrdiff_t>(n));
    queue_.erase(queue_.begin(), queue_.begin() + static_cast<std::ptrdiff_t>(n));
    return out;
}

void Audio40K2EventQueue::clearTransient() {
    std::lock_guard<std::mutex> lk(mu_);
    queue_.clear();
    lastEventMs_.clear();
    seenInstanceIds_.clear();
    seenInstanceOrder_.clear();
    // Intentionally preserves grantedRewardKeys_ so one-time rewards never replay on map change/reload
}

void Audio40K2EventQueue::resetAllForTest() {
    std::lock_guard<std::mutex> lk(mu_);
    queue_.clear();
    lastEventMs_.clear();
    seenInstanceIds_.clear();
    seenInstanceOrder_.clear();
    grantedRewardKeys_.clear();
    enqueuedByEvent_.clear();
    enqueuedTotal_ = 0;
    droppedThrottle_ = 0;
    droppedOverflow_ = 0;
    droppedDuplicateReward_ = 0;
}

size_t Audio40K2EventQueue::queuedCount() const {
    std::lock_guard<std::mutex> lk(mu_);
    return queue_.size();
}

std::string Audio40K2EventQueue::buildCompactQaSummary() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::ostringstream oss;
    oss << "enq=" << enqueuedTotal_
        << " q=" << queue_.size()
        << " thr=" << droppedThrottle_
        << " ovf=" << droppedOverflow_
        << " dupRew=" << droppedDuplicateReward_
        << " uniqEvt=" << enqueuedByEvent_.size();
    return oss.str();
}

Audio40K2EventQueue& globalAudioQueue() {
    static Audio40K2EventQueue q;
    return q;
}

} // namespace audio40k2
} // namespace ns3

extern "C" {
int32_t ns3_audio40k2_push_event_c(int32_t eventId, int32_t param1, int32_t param2, int64_t nowMs, uint64_t dedupId) {
    return ns3::audio40k2::globalAudioQueue().pushEvent(eventId, param1, param2, nowMs, dedupId) ? 1 : 0;
}
int32_t ns3_audio40k2_push_reward_c(const char* rewardKey, int32_t eventId, int32_t param1, int64_t nowMs) {
    if (!rewardKey) return 0;
    return ns3::audio40k2::globalAudioQueue().pushOneTimeRewardEvent(std::string(rewardKey), eventId, param1, nowMs) ? 1 : 0;
}
void ns3_audio40k2_clear_transient_c() {
    ns3::audio40k2::globalAudioQueue().clearTransient();
}
}
