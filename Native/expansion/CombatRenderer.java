package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * High-impact HD Japanese Anime Ninja Combat VFX Renderer (v0.7 Dot 3.5B4A):
 * - Zero per-frame allocations, camera culling, 3 graphics quality tiers.
 * - Combo 1 (Hoành Trảm), Combo 2 (Nghịch Trảm), Combo 3 (Phá Sơn Trảm + ground crack/shockwave),
 *   Không Trung Trảm (Aerial Vortex + Landing shockwave / water splash in Suối Linh Hồn).
 * - Huyết Nguyệt Thức Tỉnh: 4-frame swirling crimson-black flame aura, scarf trail, crimson sword
 *   slash tint, eye/blade glints, gradual fade-out in final 1.2s.
 * - Shadow Clones: authentic HD Hero silhouette with translucent shadow-violet tint + scarf glow.
 * - Dash wind shear, Double-Jump air ring, Normal/Crit/Kill Hit Sparks, Perfect Dodge flash.
 */
public final class CombatRenderer {
    private final Paint tintPaint = new Paint();
    private final Paint hdPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint fxPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();

    private final ColorFilter cloneFilter = new PorterDuffColorFilter(0xAA7C3AED, PorterDuff.Mode.SRC_ATOP);
    private final ColorFilter dashCyanFilter = new PorterDuffColorFilter(0xAA5CE1FF, PorterDuff.Mode.SRC_ATOP);
    private final ColorFilter dashRedFilter = new PorterDuffColorFilter(0xBBFF2E55, PorterDuff.Mode.SRC_ATOP);
    private final ColorFilter awakenSlashFilter = new PorterDuffColorFilter(0xB8FF2244, PorterDuff.Mode.SRC_ATOP);
    private final ColorFilter cloneSlashFilter = new PorterDuffColorFilter(0xB88B5CF6, PorterDuff.Mode.SRC_ATOP);

    public CombatRenderer() {
        tintPaint.setFilterBitmap(false);
        tintPaint.setDither(false);
    }

    public void load(Context ctx) {
        // Sprite sheets are owned centrally by VfxRegistry to avoid duplicate decoding
    }

    public void release() {
        // Owned by VfxRegistry
    }

    public void drawAwakeningAura(Canvas c, VfxRegistry vfx, float x, float y, int facing,
                                  int awakenMs, long nowMs, int gfxQuality) {
        if (awakenMs <= 0) return;
        float fade = (awakenMs < 1200) ? Math.max(0.15f, awakenMs / 1200f) : 1.0f;
        int alpha = (int) (220 * fade);

        // 1. 4-frame swirling crimson-black spirit flame aura from vfx_awakening_hd.png (Row 0)
        Bitmap aw = (vfx != null) ? vfx.awakening : null;
        if (aw != null && !aw.isRecycled()) {
            int f = (int) ((nowMs / 85L) % 4);
            srcR.set(f * 128, 0, (f + 1) * 128, 128);
            float sc = vfx.auraScale * (gfxQuality == EnvironmentRenderer.QUALITY_LOW ? 0.88f : 1.0f);
            float dw = 128f * sc;
            float dh = 128f * sc;
            hdPaint.setAlpha(alpha);
            dstR.set(x - dw * 0.5f, y - dh * 0.88f, x + dw * 0.5f, y + dh * 0.12f);
            c.drawBitmap(aw, srcR, dstR, hdPaint);
            hdPaint.setAlpha(255);
        }

        // 2. Glowing red scarf trail & tiny eye/blade glints on Medium/High
        if (gfxQuality >= EnvironmentRenderer.QUALITY_MED) {
            float wave = (float) Math.sin(nowMs * 0.015) * 3.0f;
            fxPaint.setStyle(Paint.Style.STROKE);
            fxPaint.setStrokeWidth(2.2f);
            fxPaint.setColor(((int) (145 * fade) << 24) | 0x00FF2E55);
            c.drawLine(x - facing * 5f, y - 21f, x - facing * 19f, y - 23f + wave, fxPaint);
            fxPaint.setStrokeWidth(1.2f);
            fxPaint.setColor(((int) (185 * fade) << 24) | 0x00FF94A8);
            c.drawLine(x - facing * 6f, y - 21f, x - facing * 15f, y - 22.5f + wave * 0.7f, fxPaint);
            fxPaint.setStyle(Paint.Style.FILL);

            // Subtle eye glint
            fxPaint.setColor(((int) (210 * fade) << 24) | 0x00FF385C);
            c.drawCircle(x + facing * 3.5f, y - 25.5f, 1.5f, fxPaint);
            fxPaint.setColor(((int) (230 * fade) << 24) | 0x00FFF1F2);
            c.drawCircle(x + facing * 3.5f, y - 25.5f, 0.7f, fxPaint);
        }
    }

    public void drawDashWind(Canvas c, VfxRegistry vfx, float x, float y, int facing,
                             long nowMs, boolean awakened, int gfxQuality) {
        if (vfx == null || vfx.ninjaMotion == null || vfx.ninjaMotion.isRecycled()) return;
        if (gfxQuality == EnvironmentRenderer.QUALITY_LOW) return;
        int f = (int) ((nowMs / 65L) % 2);
        srcR.set(f * 96, 96, (f + 1) * 96, 192); // Row 1 Col 0..1: Dash Wind Shear
        float dw = 54f, dh = 54f;
        hdPaint.setAlpha(215);
        hdPaint.setColorFilter(awakened ? dashRedFilter : null);
        c.save();
        c.translate(x - facing * 10f, y - 16f);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.6f, -dh * 0.5f, dw * 0.4f, dh * 0.5f);
        c.drawBitmap(vfx.ninjaMotion, srcR, dstR, hdPaint);
        c.restore();
        hdPaint.setColorFilter(null);
        hdPaint.setAlpha(255);
    }

    public void drawAfterimage(Canvas c, AnimationRegistry reg, float x, float y, int facing,
                               int animState, int packedTintAlpha, boolean awakened) {
        AnimationRegistry.AnimClip clip = reg.getClip("hero", animState == NativeExpansion.HERO_DASH ? "dash" : "run");
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;
        int alpha = (packedTintAlpha >>> 24) & 0xFF;
        if (alpha < 12) return;
        boolean isRed = awakened || (((packedTintAlpha & 0xFF0000) >> 16) > 180);
        tintPaint.setAlpha((int) (alpha * 0.56f));
        tintPaint.setColorFilter(isRed ? dashRedFilter : dashCyanFilter);

        srcR.set(0, 0, clip.frameWidth, clip.frameHeight);
        float scale = 0.58f;
        float dw = clip.frameWidth * scale;
        float dh = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        c.save();
        c.translate(x, y);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, dw - ax, dh - ay);
        c.drawBitmap(clip.sheet, srcR, dstR, tintPaint);
        c.restore();

        tintPaint.setColorFilter(null);
        tintPaint.setAlpha(255);
    }

    public void drawShadowClone(Canvas c, AnimationRegistry reg, float x, float y, int facing,
                                int animState, long nowMs, int gfxQuality) {
        String cname = (animState == NativeExpansion.HERO_ATK1) ? "attack1"
                : (animState == NativeExpansion.HERO_RUN ? "run"
                : (animState == NativeExpansion.HERO_JUMP ? "jump" : "idle"));
        AnimationRegistry.AnimClip clip = reg.getClip("hero", cname);
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;

        int frame = (int) ((nowMs / 95L) % Math.max(1, clip.frameCount));
        srcR.set(frame * clip.frameWidth, 0, (frame + 1) * clip.frameWidth, clip.frameHeight);
        float scale = 0.56f;
        float dw = clip.frameWidth * scale;
        float dh = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        // Subtle shadow-violet aura under feet on Medium/High
        if (gfxQuality >= EnvironmentRenderer.QUALITY_MED) {
            fxPaint.setColor(0x487C3AED);
            dstR.set(x - 11f, y - 3f, x + 11f, y + 3f);
            c.drawOval(dstR, fxPaint);
        }

        tintPaint.setAlpha(175);
        tintPaint.setColorFilter(cloneFilter);
        c.save();
        c.translate(x, y);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, dw - ax, dh - ay);
        c.drawBitmap(clip.sheet, srcR, dstR, tintPaint);
        c.restore();
        tintPaint.setColorFilter(null);
        tintPaint.setAlpha(255);

        // Translucent glowing violet scarf trail for clone distinction
        if (gfxQuality >= EnvironmentRenderer.QUALITY_MED) {
            float wave = (float) Math.sin(nowMs * 0.014 + x * 0.05) * 2.5f;
            fxPaint.setStyle(Paint.Style.STROKE);
            fxPaint.setStrokeWidth(1.8f);
            fxPaint.setColor(0x99A78BFA);
            c.drawLine(x - facing * 5f, y - 20f, x - facing * 15f, y - 21f + wave, fxPaint);
            fxPaint.setStyle(Paint.Style.FILL);
        }
    }

    public boolean drawCombatVfx(Canvas c, VfxRegistry vfx, int kind, float x, float y,
                                 int facing, int progressPct, boolean awakened, int camX, int viewW, int gfxQuality) {
        if (vfx == null) return false;
        if (x < camX - 96 || x > camX + viewW + 96) return true; // Camera culled cleanly

        float t = Math.max(0f, Math.min(0.999f, progressPct / 100f));

        // 1. Combo 1/2/3 & Aerial Slashes + Clone Slash (vfx_hero_slashes_hd.png: 5x4 of 128x96)
        if (kind == NativeExpansion.VFX_SLASH_1 || kind == NativeExpansion.VFX_SLASH_2
                || kind == NativeExpansion.VFX_SLASH_3 || kind == NativeExpansion.VFX_AIR_SLASH
                || kind == NativeExpansion.VFX_LAND_SHOCK || kind == NativeExpansion.VFX_CLONE_SLASH) {
            Bitmap bmp = vfx.heroSlashes;
            if (bmp == null || bmp.isRecycled()) return false;
            int row = 0;
            float sc = vfx.slashScale1;
            float anchorXRatio = 0.35f;
            float anchorYRatio = 0.52f;
            if (kind == NativeExpansion.VFX_SLASH_2) {
                row = 1; sc = vfx.slashScale2; anchorYRatio = 0.56f;
            } else if (kind == NativeExpansion.VFX_SLASH_3 || kind == NativeExpansion.VFX_LAND_SHOCK) {
                row = 2; sc = vfx.slashScale3; anchorXRatio = 0.46f; anchorYRatio = 0.74f;
            } else if (kind == NativeExpansion.VFX_AIR_SLASH) {
                row = 3; sc = vfx.airSlashScale; anchorXRatio = 0.50f; anchorYRatio = 0.50f;
            } else if (kind == NativeExpansion.VFX_CLONE_SLASH) {
                row = 0; sc = vfx.slashScale1 * 0.82f;
            }

            int fi = Math.min(4, (int) (t * 5f));
            srcR.set(fi * 128, row * 96, (fi + 1) * 128, (row + 1) * 96);
            float dw = 128f * sc;
            float dh = 96f * sc;
            if (kind == NativeExpansion.VFX_CLONE_SLASH) {
                hdPaint.setColorFilter(cloneSlashFilter);
                hdPaint.setAlpha(200);
            } else if (awakened) {
                hdPaint.setColorFilter(awakenSlashFilter);
                hdPaint.setAlpha(245);
            } else {
                hdPaint.setColorFilter(null);
                hdPaint.setAlpha(245);
            }
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-dw * anchorXRatio, -dh * anchorYRatio, dw * (1f - anchorXRatio), dh * (1f - anchorYRatio));
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            hdPaint.setColorFilter(null);
            hdPaint.setAlpha(255);

            // Temporary ground crack line for Phá Sơn Trảm / Landing Shockwave on Med/High
            if ((kind == NativeExpansion.VFX_SLASH_3 || kind == NativeExpansion.VFX_LAND_SHOCK)
                    && gfxQuality >= EnvironmentRenderer.QUALITY_MED && t > 0.25f) {
                int ca = (int) ((1f - t) * 210f);
                fxPaint.setStyle(Paint.Style.STROKE);
                fxPaint.setStrokeWidth(1.5f);
                fxPaint.setColor((ca << 24) | (awakened ? 0x00FF385C : 0x00FDE047));
                c.drawLine(x - 22f, y + 12f, x - 6f, y + 14f, fxPaint);
                c.drawLine(x - 6f, y + 14f, x + 12f, y + 11f, fxPaint);
                c.drawLine(x + 12f, y + 11f, x + 26f, y + 13f, fxPaint);
                fxPaint.setStyle(Paint.Style.FILL);
            }
            return true;
        }

        // 2. Double Jump Air Ring (vfx_ninja_motion_hd.png Row 1 Cols 2..3)
        if (kind == NativeExpansion.VFX_AIR_RING) {
            Bitmap bmp = vfx.ninjaMotion;
            if (bmp == null || bmp.isRecycled()) return false;
            int col = 2 + Math.min(1, (int) (t * 2f));
            srcR.set(col * 96, 96, (col + 1) * 96, 192);
            float sc = 0.42f + t * 0.24f;
            float dw = 96f * sc;
            float dh = 96f * sc * 0.62f;
            hdPaint.setAlpha((int) ((1f - t * 0.75f) * 235f));
            dstR.set(x - dw * 0.5f, y - dh * 0.65f, x + dw * 0.5f, y + dh * 0.35f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            hdPaint.setAlpha(255);
            return true;
        }

        // 3. Directional Hit Sparks (Normal / Crit / Kill) & Perfect Dodge Flash (vfx_ninja_motion_hd.png Row 2)
        if (kind == NativeExpansion.VFX_HIT_NORMAL || kind == NativeExpansion.VFX_HIT_CRIT
                || kind == NativeExpansion.VFX_HIT_KILL || kind == NativeExpansion.VFX_PERFECT_DODGE_FX) {
            Bitmap bmp = vfx.ninjaMotion;
            if (bmp == null || bmp.isRecycled()) return false;
            int col = (kind == NativeExpansion.VFX_HIT_NORMAL) ? 0
                    : (kind == NativeExpansion.VFX_HIT_CRIT ? 1
                    : (kind == NativeExpansion.VFX_HIT_KILL ? 2 : 3));
            float baseSc = (kind == NativeExpansion.VFX_HIT_NORMAL) ? 0.36f
                    : (kind == NativeExpansion.VFX_HIT_CRIT ? 0.52f
                    : (kind == NativeExpansion.VFX_HIT_KILL ? 0.64f : 0.60f));
            float sc = baseSc * (0.72f + t * 0.55f);
            int alpha = (int) ((1f - t * t) * 245f);
            srcR.set(col * 96, 192, (col + 1) * 96, 288);
            float dw = 96f * sc;
            float dh = 96f * sc;
            hdPaint.setAlpha(Math.max(10, alpha));
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            hdPaint.setAlpha(255);
            return true;
        }

        // 4. Lifesteal event is handled by EffectPool homing orbs; return true so no fallback draws
        if (kind == NativeExpansion.VFX_LIFESTEAL) {
            return true;
        }

        return false;
    }

    public void drawLootOrb(Canvas c, Paint p, float x, float y, int kind) {
        p.setColor(kind == 0 ? 0xFFFACC15 : 0xFF38BDF8);
        c.drawCircle(x, y, 2.4f, p);
        p.setColor(0xFFFFFFFF);
        c.drawCircle(x - 0.5f, y - 0.5f, 1.0f, p);
    }
}
