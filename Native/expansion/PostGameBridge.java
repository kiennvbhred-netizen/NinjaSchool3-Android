package local.ns3.expansion;

/**
 * 4.0J Post-Game JNI Bridge (Java 8).
 * Strictly inactive when NS3_UNIFIED_POSTGAME_QA == 0.
 */
public final class PostGameBridge {
    public static final int PHASE_PRE_ENDING = 0;
    public static final int PHASE_WOLF_GOD_DEFEATED = 1;
    public static final int PHASE_ENDING_SEEN_OR_SKIPPED = 2;
    public static final int PHASE_RETURNED_TO_VILLAGE_MQ043 = 3;
    public static final int PHASE_AFTERCREDIT_BELL_MQ044 = 4;
    public static final int PHASE_FREE_ROAM_UNLOCKED_MQ045 = 5;
    public static final int PHASE_FORGE_CHAIN_IN_PROGRESS = 6;
    public static final int PHASE_BLOOD_MOON_SWORD_OWNED = 7;

    public static final int FORGE_NONE = 0;
    public static final int FORGE_MET_TETSUYA = 1;
    public static final int FORGE_LEARNED_ORIGIN = 2;
    public static final int FORGE_MATERIALS_VERIFIED = 3;
    public static final int FORGE_TRIAL_COMPLETED = 4;
    public static final int FORGE_ANIM_COMPLETED = 5;
    public static final int FORGE_SWORD_GRANTED = 6;

    public static final int MASK_ACTIVE = 1 << 0;
    public static final int MASK_SKY_NORMAL = 1 << 1;
    public static final int MASK_DAWN_SILVER = 1 << 2;
    public static final int MASK_BARRIER_REMOVED = 1 << 3;
    public static final int MASK_PORTAL_STABLE = 1 << 4;
    public static final int MASK_PROP_STELE = 1 << 5;
    public static final int MASK_PROP_LANTERN = 1 << 6;
    public static final int MASK_PROP_BELL = 1 << 7;
    public static final int MASK_PROP_CREST = 1 << 8;
    public static final int MASK_KUROKAGE_GUARDIAN = 1 << 9;
    public static final int MASK_BOSS_NO_RESPAWN = 1 << 10;

    private PostGameBridge() {}

    public static native int nativeGetPhase();
    public static native int nativeGetForgeStep();
    public static native int nativeGetMapVisualMask(int mapId);
    public static native boolean nativeBindAndSync(
            String saveRoot, String journeyId, boolean recoveryLocked,
            boolean wolfDefeated, boolean mq043, boolean mq044, boolean mq045,
            boolean hasKazuma, boolean map110Discovered);
    public static native boolean nativeAdvanceForgeStep(int nextStep);
    public static native String nativeSelectNpcDialogue(String npcId, boolean hasUnfinishedSideQuest);
    // 4.0BK Fix1 (BUG-40BK-01): Authoritative Tetsuya forge query, crash recovery, atomic forge & sword claim/equip
    public static native String nativeQueryForgeStatusJson();
    public static native boolean nativeRecoverPendingForgeIfAny();
    public static native String nativeExecuteAtomicForge(String txId);
    public static native String nativeClaimPendingBloodMoonSword(String txId);
    public static native boolean nativeEquipBloodMoonSwordByPlayerChoice();

    public static boolean hasBit(int mask, int bit) {
        return (mask & bit) != 0;
    }
}
