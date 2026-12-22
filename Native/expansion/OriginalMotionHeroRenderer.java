package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.os.SystemClock;
import java.io.InputStream;

/**
 * 4.0CDE Fix3 — OriginalMotion G[381] Hiroya HD Renderer for Huyet Nguyet HD.
 *
 * Uses the exact 52-pose G[381] body-part table from Ninja School 3 (OriginalMotion/frames/poses.csv),
 * loading original cp/ch*.png, cp/cl*.png, cp/cb*.png enhanced through Remaster.enlarge + Hero.part,
 * and compositing ONLY the single synchronized HD weapon layer from OriginalMotionWeaponRenderer.
 * Never uses OriginalHeroArt.sheet for attack motion and never draws two swords simultaneously.
 */
public final class OriginalMotionHeroRenderer {
    public interface PartEnhancer {
        Bitmap enhanceAndRegister(int partId, String assetPath, Bitmap raw);
        void beginHeroPass(Canvas canvas, int wx, int wy, int dirFlag, int poseId);
        Bitmap resolveHeroPart(int partId, Bitmap hdBitmap, int left, int top, int width, int height);
        float getHeadBobOffset(int headPartId);
        void endHeroPass();
    }

    private static final int HEAD_BASE_ID = 9100;
    private static final int LEG_BASE_ID = 9200;
    private static final int BODY_BASE_ID = 9300;
    private static final int HEAD_COUNT = 11; // cp/ch0..10
    private static final int LEG_COUNT = 10;  // cp/cl1..9 (0 = none)
    private static final int BODY_COUNT = 22; // cp/cb1..21 (0 = none)

    // Exact 52-pose G[381] table from OriginalMotion/frames/poses.csv:
    // { headId, headDx, headDy, legId, legDx, legDy, bodyId, bodyDx, bodyDy }
    private static final int[][] G381_POSES = {
        { 0, -10, 32,  1,  -7,  7,  1, -11, 15 }, // 0  idle A
        { 0, -10, 33,  1,  -7,  7,  1, -11, 16 }, // 1  idle B
        { 1, -10, 33,  2, -10, 11,  2,  -9, 16 }, // 2  run 1
        { 1, -10, 32,  3, -11,  9,  3, -11, 16 }, // 3  run 2
        { 1, -10, 34,  4,  -9,  9,  4,  -8, 16 }, // 4  run 3
        { 1, -10, 34,  5, -11, 11,  5, -10, 17 }, // 5  run 4
        { 1, -10, 33,  6,  -9,  9,  6,  -8, 16 }, // 6  run 5
        { 0,  -9, 36,  7,  -5, 15,  7, -10, 21 }, // 7  jump
        { 4, -13, 26,  0,   0,  0,  0,   0,  0 }, // 8  roll 1
        { 5, -13, 25,  0,   0,  0,  0,   0,  0 }, // 9  roll 2
        { 6, -12, 26,  0,   0,  0,  0,   0,  0 }, // 10 roll 3
        { 7, -13, 25,  0,   0,  0,  0,   0,  0 }, // 11 roll 4
        { 0,  -9, 35,  8,  -4, 13,  8, -14, 27 }, // 12 fall
        { 0,  -9, 32,  9, -11,  9, 10, -10, 18 }, // 13 stance / follow-through
        { 2,  -7, 34,  9, -11,  9, 11,  -8, 16 }, // 14 attack prep
        { 2,  -8, 33,  9, -11,  9, 12,  -8, 15 }, // 15 attack w0
        { 2,  -7, 33,  9, -11,  9, 13, -12, 16 }, // 16 attack w1/w2
        { 0, -11, 32,  9, -11,  9, 14, -15, 19 }, // 17 combo w6
        { 2,  -9, 33,  9, -11,  9, 15, -13, 20 }, // 18 combo w7
        { 2,  -9, 32,  9, -11,  9, 16,  -7, 23 }, // 19 combo w8
        { 2,  -9, 33,  9, -11,  9, 17, -11, 19 }, // 20 combo w9/w10/w11
        { 3, -12, 34,  8,  -4, 13,  8, -15, 25 }, // 21 dash / air lean
        { 0, -10, 28,  0,   0,  0, 19,  -8, 12 }, // 22 crouch / hurt
        { 0,  -9, 35,  8,  -4, 13,  9,  -9, 22 }, // 23
        { 0, -10, 33,  0,   0,  0,  0,   0,  0 }, // 24
        { 9,  -4, 24,  0,   0,  0,  0,   0,  0 }, // 25
        {10,  -4, 22,  0,   0,  0,  0,   0,  0 }, // 26
        { 0,  -9, 32,  8,  -4,  9, 10, -10, 18 }, // 27
        { 2,  -7, 34,  8,  -4,  9, 11,  -8, 16 }, // 28
        { 2,  -8, 33,  8,  -4,  9, 12,  -8, 15 }, // 29
        { 2,  -7, 33,  8,  -4,  9, 13, -12, 16 }, // 30
        { 0, -11, 32,  7,  -5,  9, 14, -15, 19 }, // 31
        { 2,  -9, 33,  7,  -5,  9, 15, -13, 20 }, // 32
        { 2,  -9, 32,  7,  -5,  9, 16,  -7, 23 }, // 33
        { 2,  -9, 33,  7,  -5,  9, 17, -11, 19 }, // 34
        { 0,  -9, 32,  2, -10, 11, 10, -10, 18 }, // 35
        { 2,  -7, 34,  3, -11,  9, 11,  -8, 16 }, // 36
        { 2,  -8, 33,  4,  -9,  9, 12,  -8, 15 }, // 37
        { 2,  -7, 33,  5, -11, 11, 13, -12, 16 }, // 38
        { 0, -11, 32,  2, -10, 11, 14, -15, 19 }, // 39
        { 2,  -9, 33,  3, -11,  9, 15, -13, 20 }, // 40
        { 2,  -9, 32,  4,  -9,  9, 16,  -7, 23 }, // 41
        { 2,  -9, 33,  5, -11, 11, 17, -11, 19 }, // 42
        { 1,  -8, 38,  0,   0,  0, 18,  -8, 21 }, // 43
        { 1,  -8, 39,  0,   0,  0, 18,  -8, 22 }, // 44
        { 1, -10, 43,  0,   0,  0, 18, -11, 26 }, // 45
        { 2, -11, 36,  9, -11,  9, 20,  -8, 19 }, // 46
        { 2, -10, 13,  8,  -4,-12, 16,  -7,  3 }, // 47
        { 2, -11, 13,  8,  -5,-12, 16,  -6,  3 }, // 48
        { 2,   0, 34,  2,   0,  9, 15,  -4, 20 }, // 49
        { 2,  -1, 34,  6,   0,  9, 15,  -5, 20 }, // 50
        { 2,  -9, 31,  9, -11,  9, 21,  -7, 19 }  // 51
    };

    private final Bitmap[] headHd = new Bitmap[HEAD_COUNT];
    private final int[] headW = new int[HEAD_COUNT];
    private final int[] headH = new int[HEAD_COUNT];

    private final Bitmap[] legHd = new Bitmap[LEG_COUNT];
    private final int[] legW = new int[LEG_COUNT];
    private final int[] legH = new int[LEG_COUNT];

    private final Bitmap[] bodyHd = new Bitmap[BODY_COUNT];
    private final int[] bodyW = new int[BODY_COUNT];
    private final int[] bodyH = new int[BODY_COUNT];

    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final RectF dstR = new RectF();
    private boolean loaded = false;

    public void loadIfNeeded(AssetManager assets, PartEnhancer enhancer) {
        if (loaded || assets == null) return;
        for (int i = 0; i < HEAD_COUNT; i++) {
            String path = "cp/ch" + i + ".png";
            Bitmap raw = decodeAsset(assets, path);
            if (raw != null) {
                headW[i] = raw.getWidth();
                headH[i] = raw.getHeight();
                headHd[i] = (enhancer != null) ? enhancer.enhanceAndRegister(HEAD_BASE_ID + i, path, raw) : raw;
            }
        }
        for (int i = 1; i < LEG_COUNT; i++) {
            String path = "cp/cl" + i + ".png";
            Bitmap raw = decodeAsset(assets, path);
            if (raw != null) {
                legW[i] = raw.getWidth();
                legH[i] = raw.getHeight();
                legHd[i] = (enhancer != null) ? enhancer.enhanceAndRegister(LEG_BASE_ID + i, path, raw) : raw;
            }
        }
        for (int i = 1; i < BODY_COUNT; i++) {
            String path = "cp/cb" + i + ".png";
            Bitmap raw = decodeAsset(assets, path);
            if (raw != null) {
                bodyW[i] = raw.getWidth();
                bodyH[i] = raw.getHeight();
                bodyHd[i] = (enhancer != null) ? enhancer.enhanceAndRegister(BODY_BASE_ID + i, path, raw) : raw;
            }
        }
        loaded = true;
    }

    public boolean isReady() {
        return loaded && headHd[0] != null && bodyHd[1] != null;
    }

    /**
     * Resolves the canonical G[381] pose index:
     * - When attacking (weaponFrame >= 0), strictly uses UnifiedCombatBridge.getOriginalPoseId() (fn146 / attacks.json).
     * - When not attacking, maps live movement state cleanly to original G[381] poses (0/1 idle, 2..6 run, 7 jump, 12 fall, 21 dash, 22 hurt).
     */
    public int resolvePoseId(int bridgeOriginalPoseId, int weaponFrame, int heroAnimState, long nowMs) {
        if (weaponFrame >= 0 && bridgeOriginalPoseId >= 0 && bridgeOriginalPoseId < G381_POSES.length) {
            return bridgeOriginalPoseId;
        }
        if (heroAnimState == NativeExpansion.HERO_RUN) {
            return 2 + (int) ((nowMs / 85L) % 5L);
        }
        if (heroAnimState == NativeExpansion.HERO_JUMP) {
            return 7;
        }
        if (heroAnimState == NativeExpansion.HERO_FALL) {
            return 12;
        }
        if (heroAnimState == NativeExpansion.HERO_DASH) {
            return 21;
        }
        if (heroAnimState == NativeExpansion.HERO_HURT) {
            return 22;
        }
        return ((nowMs / 360L) % 2L == 0L) ? 0 : 1;
    }

    /**
     * Renders Hiroya in world space (canvas already translated by -camX, -camY)
     * using exact G[381] head/legs/body sprites + single synchronized HD weapon layer.
     */
    public boolean render(
            Canvas canvas,
            UnifiedCombatBridge bridge,
            PartEnhancer enhancer,
            int px,
            int py,
            int facing,
            int heroAnimState,
            boolean invuln,
            long nowMs) {
        if (canvas == null || bridge == null || !isReady()) return false;
        if (invuln && ((SystemClock.uptimeMillis() / 70L) % 2L == 0L)) return true;

        int weaponFrame = bridge.getOriginalWeaponFrame();
        int swordId = bridge.getEquippedSwordId();
        int poseId = resolvePoseId(bridge.getOriginalPoseId(), weaponFrame, heroAnimState, nowMs);
        if (poseId < 0 || poseId >= G381_POSES.length) poseId = 0;

        int[] row = G381_POSES[poseId];
        int hId = row[0], hDx = row[1], hDy = row[2];
        int lId = row[3], lDx = row[4], lDy = row[5];
        int bId = row[6], bDx = row[7], bDy = row[8];

        boolean facingRight = facing >= 0;
        OriginalMotionWeaponRenderer weaponRenderer = bridge.getWeaponRenderer();

        // Pass 1: Behind-body HD weapon (w1, w2)
        if (weaponFrame >= 0 && weaponRenderer != null && weaponRenderer.isBehindBodyFrame(weaponFrame)) {
            weaponRenderer.drawForExpansionWorld(canvas, (float) px, (float) py, 1.0f, facingRight, weaponFrame, swordId, true);
        }

        // Pass 2: Original Hiroya HD body parts (G[381]: legs -> body -> head + scarf)
        // Note: pass weapon = -1 into Hero.start so Hero.java never draws a second blade.
        if (enhancer != null) {
            enhancer.beginHeroPass(canvas, px, py, facingRight ? 1 : 0, poseId);
        }

        Bitmap legBmp = (lId > 0 && lId < LEG_COUNT) ? legHd[lId] : null;
        Bitmap bodyBmp = (bId > 0 && bId < BODY_COUNT) ? bodyHd[bId] : null;
        Bitmap headBmp = (hId >= 0 && hId < HEAD_COUNT) ? headHd[hId] : null;

        float headBob = 0f;
        if (enhancer != null) {
            if (legBmp != null) {
                legBmp = enhancer.resolveHeroPart(LEG_BASE_ID + lId, legBmp, px + lDx, py - lDy, legW[lId], legH[lId]);
            }
            if (bodyBmp != null) {
                bodyBmp = enhancer.resolveHeroPart(BODY_BASE_ID + bId, bodyBmp, px + bDx, py - bDy, bodyW[bId], bodyH[bId]);
            }
            if (headBmp != null) {
                headBmp = enhancer.resolveHeroPart(HEAD_BASE_ID + hId, headBmp, px + hDx, py - hDy, headW[hId], headH[hId]);
                headBob = enhancer.getHeadBobOffset(HEAD_BASE_ID + hId);
            }
        }

        canvas.save();
        canvas.translate(px, py);
        if (!facingRight) {
            canvas.scale(-1f, 1f);
        }
        if (legBmp != null && legW[lId] > 0 && legH[lId] > 0) {
            dstR.set(lDx, -lDy, lDx + legW[lId], -lDy + legH[lId]);
            canvas.drawBitmap(legBmp, null, dstR, paint);
        }
        if (bodyBmp != null && bodyW[bId] > 0 && bodyH[bId] > 0) {
            dstR.set(bDx, -bDy + headBob, bDx + bodyW[bId], -bDy + bodyH[bId] + headBob);
            canvas.drawBitmap(bodyBmp, null, dstR, paint);
        }
        if (headBmp != null && headW[hId] > 0 && headH[hId] > 0) {
            dstR.set(hDx, -hDy + headBob, hDx + headW[hId], -hDy + headH[hId] + headBob);
            canvas.drawBitmap(headBmp, null, dstR, paint);
        }
        canvas.restore();

        if (enhancer != null) {
            enhancer.endHeroPass();
        }

        // Pass 3: Front-body HD weapon (w0, w3..w14)
        if (weaponFrame >= 0 && weaponRenderer != null && !weaponRenderer.isBehindBodyFrame(weaponFrame)) {
            weaponRenderer.drawForExpansionWorld(canvas, (float) px, (float) py, 1.0f, facingRight, weaponFrame, swordId, false);
        }
        return true;
    }

    private static Bitmap decodeAsset(AssetManager assets, String path) {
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
}
