#pragma once
#include "audio40k2_flag.hpp"
#include <array>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ns3 {
namespace audio40k2 {

constexpr size_t kMaxQueuedAudioEvents = 64;
constexpr size_t kMaxSeenInstanceRing = 512;

// Stable event IDs shared between C++17 runtime and Android Java 8 Audio40K2Manager
enum AudioEventId : int32_t {
    EVT_NONE = 0,
    // Movement & Defense (1..15)
    EVT_STEP_GRASS = 1,
    EVT_STEP_STONE = 2,
    EVT_STEP_SNOW = 3,
    EVT_JUMP = 4,
    EVT_LAND = 5,
    EVT_DASH = 6,
    EVT_PERFECT_DODGE = 7,
    EVT_GUARD_BLOCK = 8,
    EVT_PARRY_COUNTER = 9,
    // 6 Swords Swing vs Confirmed Hit (10..29) — NEVER fire hit on miss!
    EVT_SWORD_SWING = 10,       // param1 = swordId (0..5), param2 = facing (-1/+1)
    EVT_SWORD_HIT = 11,         // param1 = swordId (0..5), param2 = isCrit (0/1)
    EVT_COMBO_FINISHER = 12,
    EVT_CRIT_HIT = 13,
    EVT_AWAKENING_BURST = 14,
    EVT_HERO_HURT = 15,
    EVT_HERO_DEATH = 16,
    // 4 Skills & Lv5 (20..29)
    EVT_SKILL_CAST = 20,        // param1 = slot (0..3), param2 = level (1..5)
    EVT_SKILL_LV5_PROC = 21,    // param1 = slot (0..3)
    // Monsters, Elites, Bosses, Warnings, Puzzles & QTE (30..39)
    EVT_MOB_HIT = 30,
    EVT_ELITE_ATTACK = 31,
    EVT_BOSS_ROAR = 32,
    EVT_BOSS_PHASE_SHIFT = 33,  // param1 = bossId, param2 = newPhase (1..3)
    EVT_BOSS_DANGER_WARN = 34,
    EVT_PROJECTILE_CHAIN = 35,
    EVT_PUZZLE_ACTIVATE = 36,
    EVT_QTE_PROMPT = 37,
    // UI, Quest, Economy, Forge, Portal & Cutscene (40..59)
    EVT_UI_SELECT = 40,
    EVT_UI_CONFIRM = 41,
    EVT_UI_BACK = 42,
    EVT_DIALOGUE_BLIP = 43,
    EVT_QUEST_ACCEPT = 44,
    EVT_QUEST_COMPLETE = 45,
    EVT_ITEM_PICKUP = 46,
    EVT_CHEST_OPEN = 47,
    EVT_SHOP_BUY_SELL = 48,
    EVT_ENHANCE_RESULT = 49,    // param1 = 1 success / 0 fail
    EVT_FORGE_BLOODMOON = 50,
    EVT_SEAL_BELL = 51,
    EVT_PORTAL_14_101 = 52,
    EVT_SCENE_TRANSITION = 53,
    EVT_CUTSCENE_SKIP = 54,
    // BGM & Context state commands (60..69)
    EVT_BGM_MAP_CHANGE = 60,    // param1 = mapId, param2 = worldDomain/dawn
    EVT_BGM_BOSS_START = 61,    // param1 = bossId, param2 = phase
    EVT_BGM_BOSS_END = 62,      // param1 = victory (1) / defeat (0)
    EVT_BGM_POSTGAME_DAWN = 63
};

enum AudioPriority : int32_t {
    PRIO_LOW = 0,
    PRIO_NORMAL = 1,
    PRIO_COMBAT = 2,
    PRIO_DANGER_QTE = 3
};

struct QueuedAudioEvent {
    int32_t eventId = EVT_NONE;
    int32_t param1 = 0;
    int32_t param2 = 0;
    int32_t priority = PRIO_NORMAL;
    int64_t timestampMs = 0;
};

class Audio40K2EventQueue {
public:
    Audio40K2EventQueue() = default;

    // Enqueue with strict anti-spam cooldown, AoE/clone overlap cap, and unique hitInstanceId deduplication.
    // Returns false if feature is OFF, throttled, or duplicate hit.
    bool pushEvent(int32_t eventId,
                   int32_t param1,
                   int32_t param2,
                   int64_t nowMs,
                   uint64_t dedupInstanceId = 0);

    // One-time reward audio guard (prevents replaying chest/quest/forge sound on save reload or menu reopen)
    bool pushOneTimeRewardEvent(const std::string& rewardKey,
                                int32_t eventId,
                                int32_t param1,
                                int64_t nowMs);

    // Drain up to maxCount events in FIFO order (called in batch from Java via JNI once per frame)
    std::vector<QueuedAudioEvent> drainBatch(size_t maxCount = 32);

    // Clear transient queue + transient dedup/cooldowns on world/map transition / Skip / pause
    // Preserves grantedRewardKeys_ so one-time rewards NEVER replay on reload/transition.
    void clearTransient();
    void resetAllForTest();

    size_t queuedCount() const;
    uint64_t enqueuedTotalCount() const { return enqueuedTotal_; }
    uint64_t droppedThrottleCount() const { return droppedThrottle_; }
    uint64_t droppedOverflowCount() const { return droppedOverflow_; }
    uint64_t droppedDuplicateRewardCount() const { return droppedDuplicateReward_; }
    std::string buildCompactQaSummary() const;

private:
    static int32_t defaultCooldownMs(int32_t eventId);
    static int32_t defaultPriority(int32_t eventId);

    mutable std::mutex mu_;
    std::vector<QueuedAudioEvent> queue_;
    std::unordered_map<int32_t, int64_t> lastEventMs_;
    std::unordered_set<uint64_t> seenInstanceIds_;
    std::deque<uint64_t> seenInstanceOrder_;
    std::unordered_set<std::string> grantedRewardKeys_;
    std::unordered_map<int32_t, uint64_t> enqueuedByEvent_;
    uint64_t enqueuedTotal_ = 0;
    uint64_t droppedThrottle_ = 0;
    uint64_t droppedOverflow_ = 0;
    uint64_t droppedDuplicateReward_ = 0;
};

Audio40K2EventQueue& globalAudioQueue();

} // namespace audio40k2
} // namespace ns3

extern "C" {
int32_t ns3_audio40k2_push_event_c(int32_t eventId, int32_t param1, int32_t param2, int64_t nowMs, uint64_t dedupId);
int32_t ns3_audio40k2_push_reward_c(const char* rewardKey, int32_t eventId, int32_t param1, int64_t nowMs);
void ns3_audio40k2_clear_transient_c();
}
