package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.io.InputStream;

/**
 * 4.0CDE Fix5 Java 8 Runtime Bridge.
 * Connects native UnifiedCombatRuntime (SharedCombatController + SwordTrialSystem + SkillProgressionSystem
 * + FilePersistenceBridge + OriginalMotion attacks.json cadence) to BOTH Original NS3 (Game.java / Hero.java)
 * and Huyet Nguyet HD (ExpansionHost.java / OriginalMotionHeroRenderer / SwordTrialOverlay / SkillBookOverlay / ShopOverlay).
 */
public final class UnifiedCombatBridge {
    public static final int STATE_LEN = 24;
    public static final int ARENA_SCENE_LEN = 20;
    public static final int SKILL_STATS_LEN = 32;
    public static final int ARENA_EXIT_SYNC_LEN = 6;
    public static final int ARENA_WIDTH = 480;
    public static final int ARENA_GROUND_Y = 206;

    public static native boolean nativeLoadConfigs(String swordsJson, String trialsJson, String skillsJson, String balanceJson);
    public static native boolean nativeAttachDurableStorage(String saveRootDir, String journeyId, boolean identityVerified, boolean recoveryLocked);
    public static native void nativeDetachAndReset();
    public static native void nativeSyncProgression(int ownedSwordsMask, int unlockedSkillsMask, int minSkillPoints);
    public static native int nativeEvaluateGameplaySkillUnlocks(
            boolean oshinVisitedOrPassed,
            boolean toyotomiTrialCleared,
            boolean hasPhoenixFeather,
            boolean dragonFlameTrialCleared,
            boolean phongNguyetMasterCleared,
            boolean atMap109,
            int sealsOwned,
            boolean wolfGodDefeated,
            int worldMilestoneMask);
    public static native void nativeStepOriginalMotionOnly(float dt, float moveX, boolean attack);
    public static native void nativeStepInput(float dt, float moveX, boolean jump, boolean dash, boolean attack, int skillSlot);
    public static native boolean nativeEnterTrialArenaWithHero(
            int trialIndex, int hostMapId, int hostX, int hostY,
            int hostHp, int hostMaxHp, int hostMp, int hostMaxMp);
    public static native boolean nativeEnterTrialArena(int trialIndex);
    public static native void nativeExitTrialArena();
    public static native boolean nativeConsumeArenaExitHeroState(int[] outExit6);
    public static native boolean nativeInteractPuzzle();
    public static native boolean nativeEquipSword(int swordId);
    public static native boolean nativeUpgradeSkill(int slotIndex);
    public static native int nativeFillState(int[] outState);
    public static native int nativeFillArenaScene(int[] outScene);
    public static native int nativeFillSkillStats(int[] outStats);

    private static volatile UnifiedCombatBridge sharedInstance;

    private final int[] state = new int[STATE_LEN];
    private final int[] arenaScene = new int[ARENA_SCENE_LEN];
    private final int[] skillStats = new int[SKILL_STATS_LEN];
    private final OriginalMotionWeaponRenderer weaponRenderer = new OriginalMotionWeaponRenderer();
    private final Bitmap[] skillIcons = new Bitmap[4];
    private final Bitmap[] bossSheets = new Bitmap[4];
    private final Bitmap[] arenaBgs = new Bitmap[4];
    private final Bitmap[] arenaFloors = new Bitmap[4];
    private final Bitmap[] puzzleSheets = new Bitmap[4];
    private final Bitmap[] swordIcons = new Bitmap[6];
    private Bitmap skillBookScrollBg;
    private boolean initialized = false;
    private boolean durableStorageAttached = false;

    // Reusable drawing primitives (zero per-frame allocations)
    private final Rect srcRect = new Rect();
    private final RectF dstRect = new RectF();
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint shapePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private static final String[] SKILL_NAMES = {
        "Lôi Đình Trảm",
        "Hỏa Long Kiếm",
        "Ảnh Phân Thân",
        "Huyết Nguyệt Trảm"
    };
    private static final String[] SKILL_QUEST_HINTS = {
        "Toyotomi - Làng Oshin / Catch-up",
        "Long Hỏa Truyền Thừa (không mất Lông Phượng)",
        "Lão Mộc Sư - Phong Nguyệt",
        "Map 109 + 3 Ấn (Nộ 100%, không mất Ấn)"
    };
    private static final String[] SKILL_LV5_EFFECTS = {
        "Chuỗi Sét Nối (tối đa 2 mục tiêu)",
        "Vệt Dung Nham Thiêu Đốt 3s",
        "Song Ảnh Độc Lập 6s (không nhân đôi EXP/vật phẩm)",
        "Huyết Nguyệt Trùng Kích + Hút Máu 10% khi trúng đích"
    };
    private static final String[] PUZZLE_LABELS = {
        "Trụ Ấn Phong",
        "Tường Tuyết",
        "Lõi Dung Nham",
        "Cổng Rễ Khô"
    };

    public UnifiedCombatBridge() {
        resetOriginalMotionFields();
        shapePaint.setStyle(Paint.Style.FILL);
        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);
        labelPaint.setTextAlign(Paint.Align.CENTER);
        labelPaint.setTextSize(7.2f);
    }

    private void resetOriginalMotionFields() {
        state[20] = 13; // G[43] stance pose
        state[21] = -1; // G[78] hidden/idle — NEVER default to 0!
        state[22] = 1;  // facing right
        state[23] = 0;  // combo inactive
    }

    public static UnifiedCombatBridge getSharedInstance() {
        return sharedInstance;
    }

    public boolean isInitialized() {
        return initialized;
    }

    public boolean isDurableStorageAttached() {
        return durableStorageAttached;
    }

    public void initIfActive(boolean unifiedCombatActive, AssetManager assets, String swordsJ, String trialsJ, String skillsJ, String balanceJ) {
        if (!unifiedCombatActive || initialized) return;
        nativeLoadConfigs(swordsJ, trialsJ, skillsJ, balanceJ);
        if (assets != null) {
            weaponRenderer.loadIfNeeded(assets);
            skillBookScrollBg = loadBmp(assets, "expansion/cde/ui/skillbook_scroll_bg.png");
            String[] icPaths = {
                "expansion/cde/icons/icon_skill1_loi_dinh.png",
                "expansion/cde/icons/icon_skill3_hoa_long.png",
                "expansion/cde/icons/icon_skill7_anh_phan_than.png",
                "expansion/cde/icons/icon_skill9_huyet_nguyet.png"
            };
            for (int i = 0; i < 4; i++) skillIcons[i] = loadBmp(assets, icPaths[i]);
            String[] bPaths = {
                "expansion/cde/bosses/boss_201_wind_guardian_sheet.png",
                "expansion/cde/bosses/boss_202_ice_guardian_sheet.png",
                "expansion/cde/bosses/boss_203_fire_guardian_sheet.png",
                "expansion/cde/bosses/boss_204_thunder_guardian_sheet.png"
            };
            for (int i = 0; i < 4; i++) bossSheets[i] = loadBmp(assets, bPaths[i]);
            String[] bgPaths = {
                "expansion/cde/arenas/arena_201_wind_valley.png",
                "expansion/cde/arenas/arena_202_ice_cavern.png",
                "expansion/cde/arenas/arena_203_flame_forge.png",
                "expansion/cde/arenas/arena_204_thunder_summit.png"
            };
            for (int i = 0; i < 4; i++) arenaBgs[i] = loadBmp(assets, bgPaths[i]);
            String[] floorPaths = {
                "expansion/cde/arenas/arena_201_floor.png",
                "expansion/cde/arenas/arena_202_floor.png",
                "expansion/cde/arenas/arena_203_floor.png",
                "expansion/cde/arenas/arena_204_floor.png"
            };
            for (int i = 0; i < 4; i++) arenaFloors[i] = loadBmp(assets, floorPaths[i]);
            String[] puzzlePaths = {
                "expansion/cde/arenas/puzzle_201_wind_pillar.png",
                "expansion/cde/arenas/puzzle_202_snow_wall.png",
                "expansion/cde/arenas/puzzle_203_lava_core.png",
                "expansion/cde/arenas/puzzle_204_dry_root_gate.png"
            };
            for (int i = 0; i < 4; i++) puzzleSheets[i] = loadBmp(assets, puzzlePaths[i]);
            String[] swPaths = {
                "expansion/cde/swords/sword_0_katana.png",
                "expansion/cde/swords/sword_1_wind.png",
                "expansion/cde/swords/sword_2_ice.png",
                "expansion/cde/swords/sword_3_fire.png",
                "expansion/cde/swords/sword_4_thunder.png",
                "expansion/cde/swords/sword_5_huyet_nguyet.png"
            };
            for (int i = 0; i < 6; i++) swordIcons[i] = loadBmp(assets, swPaths[i]);
        }
        initialized = true;
        sharedInstance = this;
        refreshState(true);
    }

    public boolean attachDurableStorage(String saveRootDir, String journeyId, boolean identityVerified, boolean recoveryLocked) {
        if (!initialized) {
            return false;
        }
        if (saveRootDir == null || saveRootDir.isEmpty() || journeyId == null || journeyId.isEmpty()) {
            nativeDetachAndReset();
            durableStorageAttached = false;
            refreshState(true);
            return false;
        }
        boolean ok = nativeAttachDurableStorage(saveRootDir, journeyId, identityVerified, recoveryLocked);
        durableStorageAttached = ok;
        refreshState(true);
        return ok;
    }

    public void detachAndReset() {
        if (!initialized) return;
        nativeDetachAndReset();
        durableStorageAttached = false;
        refreshState(true);
    }

    private static Bitmap loadBmp(AssetManager assets, String path) {
        try {
            InputStream is = assets.open(path);
            try {
                return BitmapFactory.decodeStream(is);
            } finally {
                is.close();
            }
        } catch (Exception ignored) {
            return null;
        }
    }

    public int[] refreshState(boolean unifiedCombatActive) {
        if (!unifiedCombatActive) {
            resetOriginalMotionFields();
            return state;
        }
        int count = nativeFillState(state);
        if (count < STATE_LEN) {
            resetOriginalMotionFields();
        }
        if (state[1] >= 201 && state[1] <= 204) {
            nativeFillArenaScene(arenaScene);
        } else {
            arenaScene[0] = 0;
        }
        return state;
    }

    public boolean isTrialArenaActive() {
        return initialized && state[1] >= 201 && state[1] <= 204;
    }

    public int getActiveArenaId() { return state[1]; }
    public int getHeroHp() { return state[7]; }
    public int getHeroMp() { return state[8]; }
    public int getEquippedSwordId() { return state[4]; }
    public int getOwnedSwordsMask() { return state[5]; }
    public int getBossHp() { return state[9]; }
    public int getBossMaxHp() { return state[10]; }
    public int getBossPhase() { return state[11]; }
    public int getPuzzleRemaining() { return state[13]; }
    public int getOriginalPoseId() { return state[20]; }
    public int getOriginalWeaponFrame() { return state[21]; }
    public int getHeroFacingDir() { return state[22] < 0 ? -1 : 1; }
    public boolean isFacingRight() { return state[22] >= 0; }
    public boolean isOriginalComboActive() { return state[23] != 0; }
    public boolean isHeroDeadInArena() { return arenaScene[0] >= 201 && arenaScene[14] != 0; }
    public boolean isBossDefeatedInArena() { return arenaScene[0] >= 201 && arenaScene[15] != 0; }

    public OriginalMotionWeaponRenderer getWeaponRenderer() {
        return weaponRenderer;
    }

    public boolean shouldReplaceOriginalBlade(int weaponFrame) {
        return initialized && weaponRenderer.hasValidFrame(weaponFrame) && weaponRenderer.hasAtlasForSword(state[4]);
    }

    public boolean shouldReplaceOriginalBlade() {
        return initialized && weaponRenderer.hasAtlasForSword(state[4]);
    }

    public boolean drawOriginalGameWeapon(Canvas canvas, int wx, int wy, int dir, int weaponFrame, int tx, int ty, boolean behindPass) {
        if (!initialized) return false;
        return weaponRenderer.drawForOriginalGame(canvas, wx, wy, dir, weaponFrame, tx, ty, state[4], behindPass);
    }

    public void syncSkillBook(SkillBookOverlay overlay) {
        if (overlay == null) return;
        int filled = nativeFillSkillStats(skillStats);
        SkillBookOverlay.SkillUiEntry[] entries = new SkillBookOverlay.SkillUiEntry[4];
        for (int i = 0; i < 4; i++) {
            int base = i * 8;
            int keyBinding = (filled >= SKILL_STATS_LEN && skillStats[base] > 0)
                    ? skillStats[base] : (i == 0 ? 1 : (i == 1 ? 3 : (i == 2 ? 7 : 9)));
            int lv = (filled >= SKILL_STATS_LEN) ? skillStats[base + 1] : state[14 + i];
            int curDmg = (filled >= SKILL_STATS_LEN) ? skillStats[base + 2] : 0;
            int curMp = (filled >= SKILL_STATS_LEN) ? skillStats[base + 3] : 0;
            float curCd = (filled >= SKILL_STATS_LEN) ? (skillStats[base + 4] / 10.0f) : 0f;
            int nxtDmg = (filled >= SKILL_STATS_LEN) ? skillStats[base + 5] : 0;
            int nxtMp = (filled >= SKILL_STATS_LEN) ? skillStats[base + 6] : 0;
            float nxtCd = (filled >= SKILL_STATS_LEN) ? (skillStats[base + 7] / 10.0f) : 0f;
            entries[i] = new SkillBookOverlay.SkillUiEntry(
                    i, keyBinding, SKILL_NAMES[i], SKILL_QUEST_HINTS[i],
                    lv, curDmg, curMp, curCd, nxtDmg, nxtMp, nxtCd, SKILL_LV5_EFFECTS[i]);
        }
        overlay.updateData(state[18], entries);
    }

    public void drawSkillBook(Canvas canvas, int vw, int vh, SkillBookOverlay overlay) {
        if (overlay == null || !overlay.isVisible()) return;
        syncSkillBook(overlay);
        overlay.draw(canvas, vw, vh, skillBookScrollBg, skillIcons);
    }

    public void syncSwordTrialOverlay(SwordTrialOverlay overlay) {
        if (overlay == null) return;
        overlay.updateState(state[4], state[5], state[1], state[9], state[10], state[11], state[13]);
    }

    public void drawSwordTrialOverlay(Canvas canvas, int vw, int vh, SwordTrialOverlay overlay) {
        drawSwordTrialOverlay(canvas, vw, vh, overlay, 138f, vw - 145f);
    }

    public void drawSwordTrialOverlay(Canvas canvas, int vw, int vh, SwordTrialOverlay overlay, float safeHudLeft, float safeHudRight) {
        drawSwordTrialOverlay(canvas, vw, vh, overlay, safeHudLeft, safeHudRight, false);
    }

    public void drawSwordTrialOverlay(Canvas canvas, int vw, int vh, SwordTrialOverlay overlay, float safeHudLeft, float safeHudRight, boolean suppressDuplicateBossBar) {
        if (overlay == null) return;
        syncSwordTrialOverlay(overlay);
        if (overlay.isVisible()) {
            overlay.draw(canvas, vw, vh, swordIcons);
        } else if (state[1] >= 201 && state[1] <= 204) {
            overlay.drawArenaHud(canvas, vw, safeHudLeft, safeHudRight, suppressDuplicateBossBar);
        }
    }

    /**
     * Renders the completely isolated Trial Arena scene (201..204) in logical 240p coordinates.
     * 4.0CDE Fix5:
     * - BUG-40CDE-F4-05: heroY is now authoritative foot-anchor (206 when grounded, smooth jump arc).
     * - BUG-40CDE-F4-06: Uses dedicated HD floor sprites (arena_201..204_floor.png) and 2-state HD
     *   puzzle sprites (puzzle_201..204_*.png) — ZERO geometric placeholder rectangles/ovals!
     * - BUG-40CDE-F4-08: Frames Hero, Puzzle, and Boss cleanly inside the safe combat zone clear of
     *   left joystick/HUD and right-side CombatControls skill buttons (1/3/7/9).
     */
    public void drawIsolatedTrialArenaScene(
            Canvas canvas,
            int vw,
            int vh,
            OriginalMotionHeroRenderer heroRenderer,
            OriginalMotionHeroRenderer.PartEnhancer enhancer,
            long nowMs) {
        drawIsolatedTrialArenaScene(canvas, vw, vh, heroRenderer, enhancer, nowMs, 97f);
    }

    public static float computeSafeArenaCamX(int vw, float heroX, float bossX, boolean bossDefeated, float joyRightScreenX) {
        float maxCam = Math.max(0f, (float) (ARENA_WIDTH - vw));
        float safeCombatCenter = (vw - 136f) * 0.52f;
        float focusX = bossDefeated ? heroX : (heroX * 0.55f + bossX * 0.45f);
        float camX = Math.max(0f, Math.min(maxCam, focusX - safeCombatCenter));
        // 4.0BI Fix1 (BUG-40BI-04): Guarantee Hero screen X >= 125 logical units (joyRight + sprite half-width 18 + 10)
        float minHeroScreenX = Math.max(125f, joyRightScreenX + 18f + 10f);
        if (heroX >= minHeroScreenX) {
            float maxCamForHero = Math.max(0f, heroX - minHeroScreenX);
            if (camX > maxCamForHero) {
                camX = maxCamForHero;
            }
        }
        return camX;
    }

    public void drawIsolatedTrialArenaScene(
            Canvas canvas,
            int vw,
            int vh,
            OriginalMotionHeroRenderer heroRenderer,
            OriginalMotionHeroRenderer.PartEnhancer enhancer,
            long nowMs,
            float joyRightScreenX) {
        int arenaId = state[1];
        if (canvas == null || arenaId < 201 || arenaId > 204) return;
        if (arenaScene[0] != arenaId) {
            nativeFillArenaScene(arenaScene);
        }
        int idx = arenaId - 201;
        int heroX = arenaScene[1];
        int heroY = arenaScene[2];
        int heroFacing = arenaScene[3];
        int heroAnimState = arenaScene[4];
        int bossX = arenaScene[5];
        int bossY = arenaScene[6];
        int bossFacing = arenaScene[7];
        int bossAction = arenaScene[8];
        int teleX0 = arenaScene[10];
        int teleX1 = arenaScene[11];
        int puzzleCount = arenaScene[12];
        int nextPuzzleX = arenaScene[13];
        boolean heroDead = arenaScene[14] != 0;
        boolean bossDefeated = arenaScene[15] != 0;
        int puzzleTotal = arenaScene[16];

        // Camera framing: reserve right-side CombatControls band (~136px) AND keep Hero clear of left Joystick (>=125 screen X)
        float camX = computeSafeArenaCamX(vw, heroX, bossX, bossDefeated, joyRightScreenX);

        // 1. Arena background (parallax-fitted to 240p viewport)
        Bitmap bg = arenaBgs[idx];
        if (bg != null && !bg.isRecycled()) {
            float bgW = Math.max(vw, ARENA_WIDTH);
            float parallaxX = -camX * 0.35f;
            dstRect.set(parallaxX, 0f, parallaxX + bgW, vh);
            canvas.drawBitmap(bg, null, dstRect, bmpPaint);
        } else {
            shapePaint.setColor(0xFF14111D);
            canvas.drawRect(0f, 0f, vw, vh, shapePaint);
        }

        // 2. World-space floor & actors (camera translated)
        canvas.save();
        canvas.translate(-camX, 0f);

        // 2a. Dedicated HD Arena Floor sprite (1024x128 -> mapped cleanly across arena width)
        Bitmap floorBmp = arenaFloors[idx];
        if (floorBmp != null && !floorBmp.isRecycled()) {
            float floorTop = ARENA_GROUND_Y - 12f;
            float floorBottom = vh + 2f;
            float floorW = Math.max(ARENA_WIDTH + 64f, vw + 64f);
            dstRect.set(-16f, floorTop, -16f + floorW, floorBottom);
            canvas.drawBitmap(floorBmp, null, dstRect, bmpPaint);
        }

        // 2b. Dedicated 2-state HD Puzzle Mechanisms (frame 0 = locked, frame 1 = activated)
        Bitmap puzzleSheet = puzzleSheets[idx];
        if (puzzleSheet != null && !puzzleSheet.isRecycled()) {
            int frameW = puzzleSheet.getWidth() / 2;
            int frameH = puzzleSheet.getHeight();
            int activatedCount = Math.max(0, puzzleTotal - puzzleCount);
            float drawW = 46f;
            float drawH = 46f;
            for (int p = 0; p < puzzleTotal && p < 3; p++) {
                int px = arenaScene[17 + p];
                if (px < 0) continue;
                boolean activated = (p < activatedCount);
                int fIdx = activated ? 1 : 0;
                srcRect.set(fIdx * frameW, 0, (fIdx + 1) * frameW, frameH);
                dstRect.set(px - drawW * 0.5f, ARENA_GROUND_Y - drawH + 4f, px + drawW * 0.5f, ARENA_GROUND_Y + 4f);
                canvas.drawBitmap(puzzleSheet, srcRect, dstRect, bmpPaint);
            }
            if (puzzleCount > 0 && nextPuzzleX >= 0) {
                labelPaint.setColor(0xFFFFF1D0);
                canvas.drawText(PUZZLE_LABELS[idx] + " (" + puzzleCount + ")", nextPuzzleX, ARENA_GROUND_Y - drawH - 2f, labelPaint);
            }
        }

        // 2c. Boss telegraph danger indicator (gameplay hitbox telegraph)
        if (!bossDefeated && (bossAction == 1 || bossAction == 2) && teleX1 > teleX0) {
            shapePaint.setColor(bossAction == 1 ? 0x66F59E0B : 0x99EF4444);
            dstRect.set(teleX0, ARENA_GROUND_Y - 10f, teleX1, ARENA_GROUND_Y + 2f);
            canvas.drawRoundRect(dstRect, 3f, 3f, shapePaint);
        }

        // 2d. Trial Boss sprite at real world (bossX, bossY)
        drawActiveTrialBossOriented(canvas, bossX, bossY, 84f, bossFacing, bossDefeated);

        // 2e. Hiroya HD via OriginalMotionHeroRenderer (foot-anchored cleanly at heroY)
        if (heroRenderer != null && heroRenderer.isReady()) {
            heroRenderer.render(canvas, this, enhancer, heroX, heroY, heroFacing, heroAnimState, heroDead, nowMs);
        }

        canvas.restore();

        // 3. Victory / Defeat banner inside isolated arena
        if (bossDefeated || heroDead) {
            dstRect.set(vw * 0.5f - 115f, vh * 0.5f - 22f, vw * 0.5f + 115f, vh * 0.5f + 22f);
            UiArtKit kit = UiArtKit.shared();
            if (kit.isReady()) {
                kit.drawWindow(canvas, dstRect);
            } else {
                shapePaint.setColor(0xE6181220);
                canvas.drawRoundRect(dstRect, 6f, 6f, shapePaint);
            }
            labelPaint.setTextSize(9.0f);
            labelPaint.setColor(bossDefeated ? 0xFF86EFAC : 0xFFFCA5A5);
            canvas.drawText(bossDefeated ? "CHIẾN THẮNG ĐẤU TRƯỜNG!" : "HIROYA ĐÃ GỤC NGÃ",
                    vw * 0.5f, dstRect.top + 18f, labelPaint);
            labelPaint.setTextSize(7.0f);
            labelPaint.setColor(0xFFFFF1D0);
            canvas.drawText("Chạm [Rời Đấu Trường] để trở về bản đồ chính.",
                    vw * 0.5f, dstRect.top + 33f, labelPaint);
            labelPaint.setTextSize(7.2f);
        }
    }

    private void drawActiveTrialBossOriented(Canvas canvas, float bossX, float bossY, float drawSize, int facing, boolean defeated) {
        int arenaId = state[1];
        if (canvas == null || arenaId < 201 || arenaId > 204) return;
        Bitmap sheet = bossSheets[arenaId - 201];
        if (sheet == null || sheet.isRecycled()) return;
        int frame = Math.max(0, Math.min(7, state[12]));
        int cols = (sheet.getHeight() >= 512 && sheet.getWidth() >= 1024) ? 4 : 8;
        int cellW = Math.max(1, sheet.getWidth() / cols);
        int cellH = (cols == 4) ? Math.max(1, sheet.getHeight() / 2) : sheet.getHeight();
        int col = frame % cols;
        int row = frame / cols;
        srcRect.set(col * cellW, row * cellH, (col + 1) * cellW, (row + 1) * cellH);
        dstRect.set(bossX - drawSize * 0.5f, bossY - drawSize, bossX + drawSize * 0.5f, bossY);
        bmpPaint.setAlpha(defeated ? 110 : 255);
        if (facing < 0) {
            canvas.save();
            canvas.scale(-1f, 1f, bossX, bossY);
            canvas.drawBitmap(sheet, srcRect, dstRect, bmpPaint);
            canvas.restore();
        } else {
            canvas.drawBitmap(sheet, srcRect, dstRect, bmpPaint);
        }
        bmpPaint.setAlpha(255);
    }

    public void drawActiveTrialBoss(Canvas canvas, float bossScreenX, float bossScreenY, float drawSize) {
        drawActiveTrialBossOriented(canvas, bossScreenX, bossScreenY, drawSize, -1, false);
    }
}
