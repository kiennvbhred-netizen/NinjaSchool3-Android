package local.ns3;

import android.content.Context;
import android.os.SystemClock;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;

/**
 * Android Java 8 JNI bridge for 4.0F + 4.0G Runtime (Huyet Nguyet HD).
 * Guarded by UNIFIED_FG_QA=1 (default OFF in production builds).
 */
public final class FgRuntimeBridge {
    public static final int HUD_LEN = 16;

    // Milestone kinds for Map 101 real gameplay handoff (LINK_006)
    public static final int MILESTONE_MAP101_CS00_PROLOGUE = 1;
    public static final int MILESTONE_MAP101_TORII_CS01    = 2;
    public static final int MILESTONE_MAP101_PROLOGUE_CS00 = MILESTONE_MAP101_CS00_PROLOGUE;
    public static final int MILESTONE_MAP101_CROSS_TORII_CS01 = MILESTONE_MAP101_TORII_CS01;
    public static final int MILESTONE_MAP101_LAO_MOC_SU    = 3;

    // Interact anchor codes packed in hud[10]
    public static final int ANCHOR_NONE             = 0;
    public static final int ANCHOR_TOYOTOMI_MAP11   = 1;
    public static final int ANCHOR_TORII_ECHO_MAP11 = 2;
    public static final int ANCHOR_RITUAL_MAP14     = 3;
    public static final int ANCHOR_PORTAL_14_TO_101 = 4;
    public static final int ANCHOR_PORTAL_101_TO_14 = 5;

    private static volatile boolean bootstrapped = false;

    private FgRuntimeBridge() {}

    public static native boolean nativeIsEnabled();
    public static native void nativeSetEnabled(boolean enabled);
    public static native String nativeBootstrap(String saveRootDir, String quests40fJson, long bootNowMs);
    public static native String nativePollBaseTriggers(long nowMs);
    public static native String nativeInteractBaseWorld(long nowMs, boolean isNewPress, boolean useBackup14, boolean skipCutscene);
    public static native String nativeInteractOldSaveCatchup(boolean skipCutscene);
    public static native String nativeInteractPortalFromExpansion(
        long nowMs, int expMapId, int heroX, int heroY,
        int level, int hp, int maxHp, int mp, int maxMp, int exp, int xu,
        int hpPot, int mpPot, boolean isDead, boolean isNewPress, boolean useBackup14, int[] tiers);
    public static native void nativeReleaseInteractButton();
    public static native String nativeCompleteOrSkipCutscene(int cutsceneId, boolean skipped);
    public static native String nativeNotifyMap101Milestone(int milestoneKind, int heroX, int heroY, boolean skipped);
    public static native String nativeNotifyHeroDeathNearPortal();
    public static native String nativeNotifyWorldRespawn(boolean useBackup14);
    public static native int nativeFillHudSnapshot(int[] outBuf);

    public static boolean isEnabled() {
        try {
            return nativeIsEnabled();
        } catch (Throwable ignored) {
            return false;
        }
    }

    public static String bootstrap(Context ctx) {
        if (ctx == null) return "ERR:NULL_CONTEXT";
        if (!isEnabled()) return "OK:FG_DISABLED";
        try {
            String dir = ctx.getFilesDir().getAbsolutePath();
            String questsJson = readAssetUtf8(ctx, "expansion/huyet_nguyet/config/fg/quests_40f_link.json");
            String res = nativeBootstrap(dir, questsJson, SystemClock.uptimeMillis());
            bootstrapped = true;
            android.util.Log.i("HuyetNguyetFG", "bootstrap=" + res);
            return res;
        } catch (Throwable t) {
            android.util.Log.e("HuyetNguyetFG", "bootstrap failed", t);
            return "ERR:EXCEPTION";
        }
    }

    public static boolean isBootstrapped() {
        return bootstrapped;
    }

    private static String readAssetUtf8(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) {
                bos.write(buf, 0, n);
            }
            return bos.toString("UTF-8");
        } catch (Exception ignored) {
            return "";
        }
    }
}
