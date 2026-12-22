package local.ns3.expansion;

/**
 * 4.0K2 JNI Bridge for Unified Dual-World HD Audio (Android Java 8).
 * Inactive (returns false / empty batch) when UNIFIED_AUDIO_QA=0.
 */
public final class Audio40K2Bridge {
    // Event IDs matching Native/cpp/audio40k2/audio40k2_queue.hpp
    public static final int EVT_STEP_GRASS = 1;
    public static final int EVT_STEP_STONE = 2;
    public static final int EVT_STEP_SNOW = 3;
    public static final int EVT_JUMP = 4;
    public static final int EVT_LAND = 5;
    public static final int EVT_DASH = 6;
    public static final int EVT_PERFECT_DODGE = 7;
    public static final int EVT_GUARD_BLOCK = 8;
    public static final int EVT_PARRY_COUNTER = 9;
    public static final int EVT_SWORD_SWING = 10;
    public static final int EVT_SWORD_HIT = 11;
    public static final int EVT_COMBO_FINISHER = 12;
    public static final int EVT_CRIT_HIT = 13;
    public static final int EVT_AWAKENING_BURST = 14;
    public static final int EVT_HERO_HURT = 15;
    public static final int EVT_HERO_DEATH = 16;
    public static final int EVT_SKILL_CAST = 20;
    public static final int EVT_SKILL_LV5_PROC = 21;
    public static final int EVT_MOB_HIT = 30;
    public static final int EVT_ELITE_ATTACK = 31;
    public static final int EVT_BOSS_ROAR = 32;
    public static final int EVT_BOSS_PHASE_SHIFT = 33;
    public static final int EVT_BOSS_DANGER_WARN = 34;
    public static final int EVT_PROJECTILE_CHAIN = 35;
    public static final int EVT_PUZZLE_ACTIVATE = 36;
    public static final int EVT_QTE_PROMPT = 37;
    public static final int EVT_UI_SELECT = 40;
    public static final int EVT_UI_CONFIRM = 41;
    public static final int EVT_UI_BACK = 42;
    public static final int EVT_DIALOGUE_BLIP = 43;
    public static final int EVT_QUEST_ACCEPT = 44;
    public static final int EVT_QUEST_COMPLETE = 45;
    public static final int EVT_ITEM_PICKUP = 46;
    public static final int EVT_CHEST_OPEN = 47;
    public static final int EVT_SHOP_BUY_SELL = 48;
    public static final int EVT_ENHANCE_RESULT = 49;
    public static final int EVT_FORGE_BLOODMOON = 50;
    public static final int EVT_SEAL_BELL = 51;
    public static final int EVT_PORTAL_14_101 = 52;
    public static final int EVT_SCENE_TRANSITION = 53;
    public static final int EVT_CUTSCENE_SKIP = 54;
    public static final int EVT_BGM_MAP_CHANGE = 60;
    public static final int EVT_BGM_BOSS_START = 61;
    public static final int EVT_BGM_BOSS_END = 62;
    public static final int EVT_BGM_POSTGAME_DAWN = 63;

    private static volatile boolean cachedActive = false;
    private static volatile boolean checked = false;

    private Audio40K2Bridge() {}

    public static native boolean nativeIsAudioFeatureActive();
    public static native boolean nativePushEvent(int eventId, int param1, int param2, long nowMs, long dedupId);
    public static native boolean nativePushOneTimeRewardEvent(String rewardKey, int eventId, int param1, long nowMs);
    public static native int[] nativeDrainEventBatch(int maxEvents);
    public static native void nativeClearTransientQueue();
    public static native String nativeGetStatusLog();

    public static boolean isFeatureActive() {
        if (!checked) {
            try {
                cachedActive = nativeIsAudioFeatureActive();
            } catch (Throwable ignored) {
                cachedActive = false;
            }
            checked = true;
        }
        return cachedActive;
    }
}
