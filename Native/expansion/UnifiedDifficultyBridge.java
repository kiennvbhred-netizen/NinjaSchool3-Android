package local.ns3.expansion;

import android.content.res.AssetManager;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/**
 * 4.0K JNI Bridge for Difficulty & Full-Game Balance (Android Java 8).
 * Strictly inactive (returns false / NORMAL) when compiled with UNIFIED_DIFFICULTY_QA=0.
 */
public final class UnifiedDifficultyBridge {
    public static final int DIFF_EASY = 0;
    public static final int DIFF_NORMAL = 1;
    public static final int DIFF_HARD = 2;

    public static final int CHANGE_OK = 0;
    public static final int BLOCK_FEATURE_DISABLED = 1;
    public static final int BLOCK_NOT_CONFIRMED = 2;
    public static final int BLOCK_IN_COMBAT = 3;
    public static final int BLOCK_IN_BOSS_FIGHT = 4;
    public static final int BLOCK_IN_TRIAL_ARENA = 5;
    public static final int BLOCK_WORLD_TRANSITIONING = 6;
    public static final int BLOCK_SAVE_TX_ACTIVE = 7;
    public static final int BLOCK_CUTSCENE_OR_QTE = 8;
    public static final int BLOCK_INVALID_LEVEL = 9;
    public static final int BLOCK_PERSISTENCE_FAILED = 10;

    private static volatile boolean featureActiveCached = false;
    private static volatile boolean bootstrapped = false;

    private UnifiedDifficultyBridge() {}

    public static native boolean nativeIsDifficultyFeatureActive();
    public static native void nativeBindSaveRoot(String saveRootDir);
    public static native boolean nativeLoadConfigs(String diffProfilesJson, String balanceProfilesJson);
    public static native int nativeBindActiveJourney(String journeyId);
    public static native int nativeGetActiveDifficulty();
    public static native boolean nativeRegisterNewGameJourney(String journeyId);
    public static native boolean nativeNeedsDifficultySelection(String journeyId);
    public static native boolean nativeConfirmNewGameDifficulty(String journeyId, int difficultyLevel);
    public static native int nativeRequestDifficultyChange(
        String journeyId,
        int targetLevel,
        boolean confirmed,
        boolean inCombat,
        boolean inBossFight,
        boolean inTrialArena,
        boolean worldTransitioning,
        boolean saveTxActive,
        boolean inCutsceneOrQte,
        boolean inSafeZone);
    public static native void nativeSyncWorldDomain(int worldDomain);
    public static native String nativeGetStatusSummary();

    public static boolean isFeatureActive() {
        if (!bootstrapped) {
            try {
                featureActiveCached = nativeIsDifficultyFeatureActive();
            } catch (Throwable ignored) {
                featureActiveCached = false;
            }
        }
        return featureActiveCached;
    }

    public static void bootstrap(String saveRootDir, AssetManager assets) {
        try {
            featureActiveCached = nativeIsDifficultyFeatureActive();
            bootstrapped = true;
            if (!featureActiveCached) {
                return;
            }
            if (saveRootDir != null && !saveRootDir.isEmpty()) {
                nativeBindSaveRoot(saveRootDir);
            }
            if (assets != null) {
                String diffJson = readAssetText(assets, "expansion/difficulty/difficulty_profiles.json");
                String balJson = readAssetText(assets, "expansion/difficulty/balance_profiles.json");
                if (diffJson != null && balJson != null) {
                    nativeLoadConfigs(diffJson, balJson);
                }
            }
        } catch (Throwable ignored) {
            featureActiveCached = false;
        }
    }

    public static String difficultyLabelVi(int level) {
        if (level == DIFF_EASY) return "Dễ";
        if (level == DIFF_HARD) return "Khó";
        return "Thường";
    }

    public static String blockReasonMessageVi(int code) {
        switch (code) {
            case CHANGE_OK: return "Đã đổi độ khó thành công.";
            case BLOCK_FEATURE_DISABLED: return "Hệ thống độ khó 4.0K chưa được bật.";
            case BLOCK_NOT_CONFIRMED: return "Vui lòng xác nhận trước khi đổi độ khó.";
            case BLOCK_IN_COMBAT: return "Không thể đổi độ khó khi đang giao tranh.";
            case BLOCK_IN_BOSS_FIGHT: return "Không thể đổi độ khó trong trận Boss.";
            case BLOCK_IN_TRIAL_ARENA: return "Không thể đổi độ khó trong Đấu trường 201–204.";
            case BLOCK_WORLD_TRANSITIONING: return "Không thể đổi độ khó khi đang chuyển thế giới.";
            case BLOCK_SAVE_TX_ACTIVE: return "Không thể đổi độ khó khi đang lưu dữ liệu.";
            case BLOCK_CUTSCENE_OR_QTE: return "Không thể đổi độ khó trong phân cảnh hoặc QTE.";
            case BLOCK_PERSISTENCE_FAILED: return "Lưu thay đổi thất bại, giữ nguyên độ khó cũ.";
            default: return "Mức độ khó không hợp lệ.";
        }
    }

    private static String readAssetText(AssetManager assets, String path) {
        InputStream in = null;
        try {
            in = assets.open(path);
            ByteArrayOutputStream baos = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) {
                baos.write(buf, 0, n);
            }
            return new String(baos.toByteArray(), StandardCharsets.UTF_8);
        } catch (Throwable ignored) {
            return null;
        } finally {
            if (in != null) {
                try { in.close(); } catch (Throwable ignored) {}
            }
        }
    }
}
