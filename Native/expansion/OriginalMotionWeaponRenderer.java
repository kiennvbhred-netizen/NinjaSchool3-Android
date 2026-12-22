package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import java.io.InputStream;

/**
 * 4.0CDE Fix3 — OriginalMotion Synchronized Weapon Layer Renderer (Java 8 Android Canvas).
 *
 * Replaces ONLY the G[504] weapon sprite per G[78] attack frame (0..14) using 6 dedicated
 * 12-frame hand-painted HD weapon animation sheets (1536x512, 6x2 grid of 256x256 cells),
 * keeping 100% of original Hiroya HD body (fn146 / G[381] / G[382] / G[383]), camera transform,
 * facing direction, hitbox, and combat balance intact across BOTH Original NS3 and Huyet Nguyet HD.
 */
public final class OriginalMotionWeaponRenderer {
    public static final int SWORD_COUNT = 6;
    public static final int CELL_SIZE = 256;
    public static final int GRID_COLS = 6;

    private static final String[] ATLAS_PATHS = {
        "expansion/cde/swords/sword_0_katana_anim_sheet.png",
        "expansion/cde/swords/sword_1_wind_anim_sheet.png",
        "expansion/cde/swords/sword_2_ice_anim_sheet.png",
        "expansion/cde/swords/sword_3_fire_anim_sheet.png",
        "expansion/cde/swords/sword_4_thunder_anim_sheet.png",
        "expansion/cde/swords/sword_5_huyet_nguyet_anim_sheet.png"
    };

    private static final class FrameMetric {
        final int atlasFrame;
        final float gripX;       // 0..256 inside cell
        final float gripY;       // 0..256 inside cell
        final float handOffX;    // game units relative to foot anchor (facing right)
        final float handOffY;    // game units relative to foot anchor
        final float drawSize;    // game units (cell width/height in game space)
        final float rotCcwDeg;   // small CCW angle adjustment
        final boolean behindBody;

        FrameMetric(int atlasFrame, float gripX, float gripY, float handOffX, float handOffY,
                    float drawSize, float rotCcwDeg, boolean behindBody) {
            this.atlasFrame = atlasFrame;
            this.gripX = gripX;
            this.gripY = gripY;
            this.handOffX = handOffX;
            this.handOffY = handOffY;
            this.drawSize = drawSize;
            this.rotCcwDeg = rotCcwDeg;
            this.behindBody = behindBody;
        }
    }

    // Exact 1-to-1 match with expansion/cde/original_motion_weapons.json (G[78] frames 0..14)
    private static final FrameMetric[] METRICS = {
        new FrameMetric(0,  68.9f, 194.5f,  -2.0f,  -6.5f, 36.0f, -20.0f, false), // w0  (p15)
        new FrameMetric(1, 206.2f, 152.6f,  -7.0f, -14.5f, 34.0f,   0.0f, true),  // w1  (p16)
        new FrameMetric(2, 181.5f, 200.0f,  -8.0f, -13.0f, 35.0f,   0.0f, true),  // w2  (p16)
        new FrameMetric(3,  52.3f, 134.2f,   5.5f,  -8.5f, 39.0f,   0.0f, false), // w3  (p13)
        new FrameMetric(4,  52.3f, 134.2f,   5.5f,  -8.5f, 38.0f,   0.0f, false), // w4  (p13)
        new FrameMetric(5,  52.3f, 134.2f,   4.0f,  -8.0f, 36.0f,   0.0f, false), // w5  (p13)
        new FrameMetric(6, 175.4f, 200.0f, -12.5f,  -8.5f, 35.0f,   0.0f, false), // w6  (p17)
        new FrameMetric(7, 172.3f, 200.0f, -11.0f, -15.5f, 37.0f,   0.0f, false), // w7  (p18)
        new FrameMetric(8, 181.5f, 203.1f,   1.5f, -23.0f, 42.0f,   0.0f, false), // w8  (p19)
        new FrameMetric(9,  56.6f, 179.7f,  11.0f,  -9.5f, 41.0f,   0.0f, false), // w9  (p20)
        new FrameMetric(10, 56.6f, 161.2f,  11.5f,  -9.0f, 38.0f,   0.0f, false), // w10 (p20)
        new FrameMetric(11, 54.2f, 132.3f,  10.0f,  -9.0f, 36.0f,   0.0f, false), // w11 (p20)
        new FrameMetric(3,  52.3f, 134.2f,   7.0f,  -9.0f, 39.0f,   0.0f, false), // w12 (thrust)
        new FrameMetric(4,  52.3f, 134.2f,   8.0f,  -9.0f, 38.0f,   0.0f, false), // w13 (thrust)
        new FrameMetric(5,  52.3f, 134.2f,   6.0f,  -8.5f, 36.0f,   0.0f, false)  // w14 (thrust)
    };

    private final Bitmap[] atlases = new Bitmap[SWORD_COUNT];
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect srcRect = new Rect();
    private final RectF dstRect = new RectF();
    private boolean loaded = false;

    public void loadIfNeeded(AssetManager assets) {
        if (loaded || assets == null) return;
        for (int i = 0; i < SWORD_COUNT; i++) {
            atlases[i] = decodeAsset(assets, ATLAS_PATHS[i]);
        }
        loaded = true;
    }

    public boolean hasValidFrame(int weaponFrame) {
        return weaponFrame >= 0 && weaponFrame < METRICS.length;
    }

    public boolean hasAtlasForSword(int swordId) {
        return swordId >= 0 && swordId < SWORD_COUNT && atlases[swordId] != null;
    }

    public boolean isBehindBodyFrame(int weaponFrame) {
        return weaponFrame >= 0 && weaponFrame < METRICS.length && METRICS[weaponFrame].behindBody;
    }

    /**
     * Original NS3 game path (called from Hero.start / Hero.finish in Game.java).
     * Uses exact camera-transformed foot anchor (wx + cameraX, wy + cameraY) and facing dir (+1 / -1).
     */
    public boolean drawForOriginalGame(
            Canvas canvas,
            int worldX,
            int worldY,
            int dir,
            int weaponFrame,
            int cameraX,
            int cameraY,
            int swordId,
            boolean behindPass) {
        if (canvas == null || !hasValidFrame(weaponFrame)) return false;
        if (!hasAtlasForSword(swordId)) return false;
        FrameMetric m = METRICS[weaponFrame];
        if (m.behindBody != behindPass) return false;

        float footScreenX = (float) (worldX + cameraX);
        float footScreenY = (float) (worldY + cameraY);
        drawWeaponAtFoot(canvas, atlases[swordId], m, footScreenX, footScreenY, 1.0f, dir >= 0);
        return true;
    }

    /**
     * Huyet Nguyet HD expansion path (world-space pass, called by OriginalMotionHeroRenderer).
     */
    public boolean drawForExpansionWorld(
            Canvas canvas,
            float heroFootX,
            float heroFootY,
            float worldScale,
            boolean facingRight,
            int weaponFrame,
            int swordId,
            boolean behindPass) {
        if (canvas == null || !hasValidFrame(weaponFrame)) return false;
        if (!hasAtlasForSword(swordId)) return false;
        FrameMetric m = METRICS[weaponFrame];
        if (m.behindBody != behindPass) return false;
        drawWeaponAtFoot(canvas, atlases[swordId], m, heroFootX, heroFootY, worldScale, facingRight);
        return true;
    }

    /**
     * Legacy overload drawing regardless of behindPass.
     */
    public boolean drawForExpansionWorld(
            Canvas canvas,
            float heroFootX,
            float heroFootY,
            float worldScale,
            boolean facingRight,
            int weaponFrame,
            int swordId) {
        if (canvas == null || !hasValidFrame(weaponFrame)) return false;
        if (!hasAtlasForSword(swordId)) return false;
        FrameMetric m = METRICS[weaponFrame];
        drawWeaponAtFoot(canvas, atlases[swordId], m, heroFootX, heroFootY, worldScale, facingRight);
        return true;
    }

    private void drawWeaponAtFoot(
            Canvas canvas,
            Bitmap atlas,
            FrameMetric m,
            float footX,
            float footY,
            float scale,
            boolean facingRight) {
        int col = m.atlasFrame % GRID_COLS;
        int row = m.atlasFrame / GRID_COLS;
        srcRect.set(col * CELL_SIZE, row * CELL_SIZE, (col + 1) * CELL_SIZE, (row + 1) * CELL_SIZE);

        float drawSz = m.drawSize * scale;
        float ratio = drawSz / (float) CELL_SIZE;
        float gx = m.gripX * ratio;
        float gy = m.gripY * ratio;

        canvas.save();
        canvas.translate(footX, footY);
        if (!facingRight) {
            canvas.scale(-1.0f, 1.0f);
        }
        canvas.translate(m.handOffX * scale, m.handOffY * scale);
        if (Math.abs(m.rotCcwDeg) > 0.01f) {
            // Android Canvas.rotate() is clockwise, so negate CCW degrees
            canvas.rotate(-m.rotCcwDeg);
        }
        dstRect.set(-gx, -gy, drawSz - gx, drawSz - gy);
        canvas.drawBitmap(atlas, srcRect, dstRect, paint);
        canvas.restore();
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
