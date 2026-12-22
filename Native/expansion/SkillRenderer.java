package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.io.InputStream;

/**
 * Renders HD Japanese Anime Ninja Sprite Sheets for all 4 Active Skills & Boss Danger Zones (v0.7 Dot 3.5B4A):
 * - [1] Lôi Đình Trảm: Electric slash surge (Row 0) + Vertical thunderbolt & ground lightning web (Row 1)
 * - [3] Hỏa Long Kiếm: 4-frame Detailed Japanese Fire Dragon (Row 0) + Blazing impact explosion (Row 1)
 * - [7] Ảnh Phân Thân: Swirling indigo-violet ninja smoke + glowing purple kanji seal (vfx_ninja_motion_hd Row 0)
 * - [9] Huyết Nguyệt Trảm (Ultimate): Floor Blood Moon Seal + Japanese Calligraphy Banner +
 *       5 distinct crimson-black slashes synced 1-to-1 to C++ damage hits + Crescent Wave + Higanbana Finisher!
 * - Boss Danger Zone telegraphs ALWAYS remain clearly visible even during Hero Ultimate!
 */
public final class SkillRenderer {
    private static final String EFF_DIR = "expansion/huyet_nguyet/sprites/effects/";

    private Bitmap bossClawBmp, bossNovaBmp;
    private final Paint hdPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint fxPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private boolean loaded = false;

    public SkillRenderer() {
        fxPaint.setTypeface(Typeface.DEFAULT_BOLD);
    }

    public void load(Context ctx) {
        if (loaded) return;
        bossClawBmp = decode(ctx, EFF_DIR + "boss_claw_wave.png");
        bossNovaBmp = decode(ctx, EFF_DIR + "boss_blood_nova.png");
        loaded = true;
    }

    public void release() {
        recycle(bossClawBmp); bossClawBmp = null;
        recycle(bossNovaBmp); bossNovaBmp = null;
        loaded = false;
    }

    private void recycle(Bitmap b) {
        if (b != null && !b.isRecycled()) b.recycle();
    }

    private Bitmap decode(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    public boolean drawSkillProjectile(Canvas c, VfxRegistry vfx, Paint pxPaint, int kind,
                                       float x, float y, int vx, long nowMs, int camX, int viewW, int gfxQuality) {
        if (x < camX - 120 || x > camX + viewW + 120) return true; // Camera culled

        if (kind == NativeExpansion.PROJ_FIRE_DRAGON) {
            Bitmap bmp = (vfx != null) ? vfx.hoaLongKiem : null;
            if (bmp == null || bmp.isRecycled()) return false;
            // Row 0 (4 frames, 160x96): Detailed Japanese Fire Dragon!
            int fi = (int) ((nowMs / 70L) % 4);
            srcR.set(fi * 160, 0, (fi + 1) * 160, 96);
            float sc = vfx.hoaLongScale;
            float dw = 160f * sc;
            float dh = 96f * sc;
            // Warm flame trail glow behind dragon on Med/High
            if (gfxQuality >= EnvironmentRenderer.QUALITY_MED) {
                fxPaint.setColor(0x36FF6B1A);
                c.drawOval(x - dw * 0.45f, y - dh * 0.25f, x + dw * 0.45f, y + dh * 0.25f, fxPaint);
            }
            c.save();
            c.translate(x, y);
            if (vx < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.52f, -dh * 0.52f, dw * 0.48f, dh * 0.48f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            return true;
        }

        if (kind == NativeExpansion.PROJ_BLOOD_CRESCENT) {
            Bitmap bmp = (vfx != null) ? vfx.huyetNguyet : null;
            if (bmp == null || bmp.isRecycled()) return false;
            // Row 1 (5 frames, 160x128): Massive Blazing Blood Moon Crescent Wave!
            int fi = (int) ((nowMs / 65L) % 5);
            srcR.set(fi * 160, 128, (fi + 1) * 160, 256);
            float sc = vfx.ultScale;
            float dw = 160f * sc;
            float dh = 128f * sc;
            c.save();
            c.translate(x, y);
            if (vx < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            return true;
        }

        if (kind == NativeExpansion.PROJ_BOSS_CLAW || kind == NativeExpansion.PROJ_BOSS_WAVE) {
            if (vfx != null && vfx.bossAuraUltHd != null && !vfx.bossAuraUltHd.isRecycled()) {
                srcR.set(3 * 128, 128, 4 * 128, 256);
                float dw = (kind == NativeExpansion.PROJ_BOSS_CLAW) ? 62f : 52f;
                float dh = (kind == NativeExpansion.PROJ_BOSS_CLAW) ? 54f : 44f;
                c.save();
                c.translate(x, y);
                if (vx > 0) c.scale(-1f, 1f);
                dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
                c.drawBitmap(vfx.bossAuraUltHd, srcR, dstR, hdPaint);
                c.restore();
                return true;
            }
            if (bossClawBmp == null || bossClawBmp.isRecycled()) return false;
            int fi = (int) ((nowMs / 70L) % 4);
            srcR.set(fi * 64, 0, (fi + 1) * 64, 48);
            float dw = 64f * 0.72f;
            float dh = 48f * 0.72f;
            c.save();
            c.translate(x, y);
            if (vx < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
            c.drawBitmap(bossClawBmp, srcR, dstR, pxPaint);
            c.restore();
            return true;
        }

        return false;
    }

    public boolean drawSkillVfx(Canvas c, VfxRegistry vfx, Paint pxPaint, int kind,
                                float x, float y, int facing, int progressPct,
                                int camX, int viewW, int gfxQuality) {
        if (x < camX - 130 || x > camX + viewW + 130) return true; // Camera culled
        float t = Math.max(0f, Math.min(0.999f, progressPct / 100f));

        // 1. [1] Lôi Đình Trảm: Cast slash surge (Row 0) & Vertical Thunderbolt strike (Row 1)
        if (kind == NativeExpansion.VFX_LIGHTNING_CAST || kind == NativeExpansion.VFX_LIGHTNING) {
            Bitmap bmp = (vfx != null) ? vfx.loiDinhTram : null;
            if (bmp == null || bmp.isRecycled()) return false;
            int row = (kind == NativeExpansion.VFX_LIGHTNING_CAST) ? 0 : 1;
            int fi = Math.min(3, (int) (t * 4f));
            srcR.set(fi * 128, row * 128, (fi + 1) * 128, (row + 1) * 128);
            float sc = (row == 0) ? 0.68f : vfx.loiDinhScale;
            float dw = 128f * sc;
            float dh = 128f * sc;

            // Blue-violet electric ground reflection on Med/High
            if (row == 1 && gfxQuality >= EnvironmentRenderer.QUALITY_MED) {
                int ga = (int) ((1f - t) * 115f);
                fxPaint.setColor((ga << 24) | 0x00818CF8);
                dstR.set(x - 38f, y - 5f, x + 38f, y + 6f);
                c.drawOval(dstR, fxPaint);
            }

            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            float ay = (row == 0) ? 0.58f : 0.90f;
            dstR.set(-dw * 0.5f, -dh * ay, dw * 0.5f, dh * (1f - ay));
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            return true;
        }

        // 2. [3] Hỏa Long Kiếm: Fire Dragon Impact Explosion (Row 1, 4 frames 160x96)
        if (kind == NativeExpansion.VFX_FIRE_EXPLODE || kind == NativeExpansion.VFX_FIRE_HIT) {
            Bitmap bmp = (vfx != null) ? vfx.hoaLongKiem : null;
            if (bmp == null || bmp.isRecycled()) return false;
            int fi = Math.min(3, (int) (t * 4f));
            srcR.set(fi * 160, 96, (fi + 1) * 160, 192);
            float sc = (kind == NativeExpansion.VFX_FIRE_EXPLODE) ? 0.72f : 0.56f;
            float dw = 160f * sc;
            float dh = 96f * sc;
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.66f, dw * 0.5f, dh * 0.34f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            return true;
        }

        // 3. [7] Ảnh Phân Thân: Ninja Smoke & Shadow Kanji Seal (vfx_ninja_motion_hd Row 0)
        if (kind == NativeExpansion.VFX_CLONE_SMOKE || kind == NativeExpansion.VFX_CLONE_EXPIRE) {
            Bitmap bmp = (vfx != null) ? vfx.ninjaMotion : null;
            if (bmp == null || bmp.isRecycled()) return false;
            int fi = Math.min(3, (int) (t * 4f));
            srcR.set(fi * 96, 0, (fi + 1) * 96, 96);
            float dw = 62f, dh = 62f;
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.78f, dw * 0.5f, dh * 0.22f);
            c.drawBitmap(bmp, srcR, dstR, hdPaint);
            c.restore();
            return true;
        }

        // 4. [9] Huyết Nguyệt Trảm: Cast Seal & Gather Vortex
        if (kind == NativeExpansion.VFX_ULT_CAST) {
            // Perspective Blood Moon floor seal from vfx_awakening_hd Row 1 Col 0
            if (vfx != null && vfx.awakening != null && !vfx.awakening.isRecycled()) {
                srcR.set(0, 128, 128, 256);
                float sealW = 92f * (0.75f + t * 0.35f);
                float sealH = 54f * (0.75f + t * 0.35f);
                hdPaint.setAlpha((int) ((1f - t * 0.65f) * 240f));
                dstR.set(x - sealW * 0.5f, y - sealH * 0.72f, x + sealW * 0.5f, y + sealH * 0.28f);
                c.drawBitmap(vfx.awakening, srcR, dstR, hdPaint);
                hdPaint.setAlpha(255);
            }
            // Crimson-black gather vortex from huyet_nguyet_tram Row 0 Col 0
            if (vfx != null && vfx.huyetNguyet != null && !vfx.huyetNguyet.isRecycled()) {
                srcR.set(0, 0, 160, 128);
                float vw = 104f * (1.15f - t * 0.45f);
                float vh = 84f * (1.15f - t * 0.45f);
                hdPaint.setAlpha((int) ((1f - t) * 235f));
                dstR.set(x - vw * 0.5f, y - vh * 0.75f, x + vw * 0.5f, y + vh * 0.25f);
                c.drawBitmap(vfx.huyetNguyet, srcR, dstR, hdPaint);
                hdPaint.setAlpha(255);
            }
            return true;
        }

        // 5. [9] Huyết Nguyệt Trảm: 5 Distinct Slashes synced 1-to-1 with 5 C++ damage hits!
        if (kind >= NativeExpansion.VFX_ULT_SLASH_1 && kind <= NativeExpansion.VFX_ULT_SLASH_5) {
            Bitmap bmp = (vfx != null) ? vfx.huyetNguyet : null;
            if (bmp == null || bmp.isRecycled()) return false;
            if (kind == NativeExpansion.VFX_ULT_SLASH_5) {
                // Slash 5: 5-frame Grand Blood Moon Finisher Explosion + Higanbana Petals (Row 2)
                int fi = Math.min(4, (int) (t * 5f));
                srcR.set(fi * 160, 256, (fi + 1) * 160, 384);
                float sc = 0.88f;
                float dw = 160f * sc;
                float dh = 128f * sc;
                c.save();
                c.translate(x, y);
                if (facing < 0) c.scale(-1f, 1f);
                dstR.set(-dw * 0.5f, -dh * 0.62f, dw * 0.5f, dh * 0.38f);
                c.drawBitmap(bmp, srcR, dstR, hdPaint);
                c.restore();
            } else {
                // Slashes 1..4 (Row 0 Cols 1..4: Hoành trảm đỏ, Nghịch trảm, Song trảm X, Vòng kiếm khí xoáy)
                int col = 1 + (kind - NativeExpansion.VFX_ULT_SLASH_1);
                srcR.set(col * 160, 0, (col + 1) * 160, 128);
                float sc = 0.70f + t * 0.24f;
                float dw = 160f * sc;
                float dh = 128f * sc;
                hdPaint.setAlpha((int) ((1f - t * t) * 250f));
                c.save();
                c.translate(x, y);
                if (facing < 0) c.scale(-1f, 1f);
                dstR.set(-dw * 0.5f, -dh * 0.55f, dw * 0.5f, dh * 0.45f);
                c.drawBitmap(bmp, srcR, dstR, hdPaint);
                c.restore();
                hdPaint.setAlpha(255);
            }
            return true;
        }

        // 6. Boss Blood Nova (preserved cleanly)
        if (kind == NativeExpansion.VFX_BLOOD_NOVA) {
            if (bossNovaBmp == null || bossNovaBmp.isRecycled()) return false;
            int fi = Math.min(5, (int) (t * 6f));
            srcR.set(fi * 144, 0, (fi + 1) * 144, 96);
            float dw = 144f * 0.85f;
            float dh = 96f * 0.85f;
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh * 0.78f, dw * 0.5f, dh * 0.22f);
            c.drawBitmap(bossNovaBmp, srcR, dstR, pxPaint);
            c.restore();
            return true;
        }

        // 7. v0.7 Dot 3.5B4B: 4 Monsters HD VFX (vfx_monsters_hd.png 4x4 of 96x96)
        Bitmap mSheet = (vfx != null && vfx.monstersHd != null && !vfx.monstersHd.isRecycled()) ? vfx.monstersHd : null;
        if (mSheet != null && kind >= NativeExpansion.VFX_WOLF_CLAW && kind <= NativeExpansion.VFX_SPIDER_DEATH) {
            int col = 0, row = 0;
            float sz = 48f;
            if (kind == NativeExpansion.VFX_WOLF_CLAW) {
                col = (t < 0.45f) ? 0 : 1; row = 0; sz = 52f;
            } else if (kind == NativeExpansion.VFX_WOLF_DEATH) {
                col = 3; row = 0; sz = 44f + t * 18f;
            } else if (kind == NativeExpansion.VFX_WISP_EXPLODE) {
                col = 2; row = 1; sz = 42f + t * 18f;
            } else if (kind == NativeExpansion.VFX_WISP_DEATH) {
                col = (t < 0.5f) ? 0 : 3; row = 1; sz = 46f + t * 16f;
            } else if (kind == NativeExpansion.VFX_NINJA_SLASH) {
                col = (t < 0.7f) ? 1 : 3; row = 2; sz = 48f;
            } else if (kind == NativeExpansion.VFX_NINJA_SMOKE) {
                col = 2; row = 2; sz = 44f + t * 16f;
            } else if (kind == NativeExpansion.VFX_SPIDER_WEB_HIT) {
                col = 1; row = 3; sz = 46f + t * 10f;
            } else {
                col = 3; row = 3; sz = 44f + t * 16f;
            }
            srcR.set(col * 96, row * 96, (col + 1) * 96, (row + 1) * 96);
            hdPaint.setAlpha((int) ((1f - t * t) * 245f));
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-sz * 0.5f, -sz * 0.5f, sz * 0.5f, sz * 0.5f);
            c.drawBitmap(mSheet, srcR, dstR, hdPaint);
            c.restore();
            hdPaint.setAlpha(255);
            return true;
        }

        // 8. v0.7 Dot 3.5B4B: Boss Phase 2/3 Transition, Summon Wolf, Ult Pillar & Boss Death Sequence
        Bitmap bSheet = (vfx != null && vfx.bossAuraUltHd != null && !vfx.bossAuraUltHd.isRecycled()) ? vfx.bossAuraUltHd : null;
        if (bSheet != null && kind >= NativeExpansion.VFX_BOSS_PHASE2 && kind <= NativeExpansion.VFX_BOSS_SUMMON_WOLF) {
            if (kind == NativeExpansion.VFX_BOSS_PHASE2) {
                float sc = 86f + t * 62f;
                drawBossCell(c, bSheet, 1, 0, x, y - 38f, sc, sc, 0f, (int) ((1f - t) * 245f));
                drawBossCell(c, bSheet, 0, 2, x, y - 42f, 76f + t * 48f, 76f + t * 48f, t * 45f, (int) ((1f - t) * 230f));
                return true;
            }
            if (kind == NativeExpansion.VFX_BOSS_PHASE3) {
                float sc = 96f + t * 76f;
                drawBossCell(c, bSheet, 2, 0, x, y - 44f, sc, sc, 0f, (int) ((1f - t) * 250f));
                drawBossCell(c, bSheet, 3, 0, x, y - 52f, 84f + t * 66f, 84f + t * 66f, t * 90f, (int) ((1f - t) * 235f));
                return true;
            }
            if (kind == NativeExpansion.VFX_BOSS_ULT_PILLAR) {
                int col = (t < 0.42f) ? 1 : 2;
                float pw = (col == 1) ? 92f : (104f + t * 4f); // Stay inside the 108-unit danger zone.
                float ph = 152f;
                int a = (t > 0.72f) ? (int) (((1f - t) / 0.28f) * 245f) : 245;
                drawBossCell(c, bSheet, col, 1, x, y - ph * 0.46f, pw, ph, 0f, a);
                return true;
            }
            if (kind == NativeExpansion.VFX_BOSS_DEATH) {
                if (t < 0.36f) {
                    float u = t / 0.36f;
                    drawBossCell(c, bSheet, 0, 2, x, y - 46f, 88f + u * 44f, 88f + u * 44f, u * 40f, (int) ((1f - u * 0.6f) * 245f));
                }
                if (t >= 0.22f && t < 0.78f) {
                    float u = (t - 0.22f) / 0.56f;
                    int a = (u < 0.25f) ? (int) (u / 0.25f * 235f) : (int) ((1f - (u - 0.25f) / 0.75f) * 235f);
                    drawBossCell(c, bSheet, 1, 2, x, y - 44f - u * 42f, 76f, 76f, 0f, a);
                }
                if (t >= 0.50f) {
                    float u = (t - 0.50f) / 0.50f;
                    int a = (int) ((1f - u) * 225f);
                    drawBossCell(c, bSheet, 2, 2, x, y - 54f - u * 46f, 68f, 68f, 0f, a);
                    drawBossCell(c, bSheet, 3, 2, x, y - 34f - u * 36f, 82f + u * 24f, 82f + u * 24f, 0f, a);
                }
                return true;
            }
            if (kind == NativeExpansion.VFX_BOSS_SUMMON_WOLF) {
                float sc = 56f + t * 22f;
                drawBossCell(c, bSheet, 1, 0, x, y - 16f, sc, sc * 0.75f, 0f, (int) ((1f - t) * 225f));
                return true;
            }
        }

        // 3.5B6C Fix3: 4 Dedicated HD 4x4 Monster Combat VFX Sprite Sheets (Mist / Earth / Water / Crystal)
        if (vfx != null && kind >= NativeExpansion.VFX_MIST_BELL_WAVE && kind <= NativeExpansion.VFX_FOX_POUNCE) {
            Bitmap sheet = null;
            int row = 0;
            float dw = 68f, dh = 68f;
            if (kind == NativeExpansion.VFX_MIST_CLAW) {
                sheet = vfx.mistCombatHd; row = 0; dw = 72f; dh = 64f;
            } else if (kind == NativeExpansion.VFX_MIST_BLINK || kind == NativeExpansion.VFX_MIST_BELL_WAVE) {
                sheet = vfx.mistCombatHd; row = 1; dw = (kind == NativeExpansion.VFX_MIST_BELL_WAVE) ? 92f : 66f; dh = dw;
            } else if (kind == NativeExpansion.VFX_MIST_COMBO) {
                sheet = vfx.mistCombatHd; row = 2; dw = 84f; dh = 70f;
            } else if (kind == NativeExpansion.VFX_MIST_CLONE || kind == NativeExpansion.VFX_FOX_POUNCE) {
                sheet = vfx.mistCombatHd; row = 3; dw = 74f; dh = 60f;
            } else if (kind == NativeExpansion.VFX_GROUND_SLAM) {
                sheet = vfx.earthCombatHd; row = 0; dw = 86f; dh = 68f;
            } else if (kind == NativeExpansion.VFX_EARTH_CRACK) {
                sheet = vfx.earthCombatHd; row = 1; dw = 92f; dh = 64f;
            } else if (kind == NativeExpansion.VFX_WEAK_CORE) {
                sheet = vfx.earthCombatHd; row = 3; dw = 60f; dh = 60f;
            } else if (kind == NativeExpansion.VFX_WATER_SPLASH || kind == NativeExpansion.VFX_WATER_SWEEP) {
                sheet = vfx.waterCombatHd; row = 1; dw = (kind == NativeExpansion.VFX_WATER_SWEEP) ? 84f : 68f; dh = 62f;
            } else if (kind == NativeExpansion.VFX_WATER_PILLAR) {
                sheet = vfx.waterCombatHd; row = 2; dw = 72f; dh = 112f;
            } else if (kind == NativeExpansion.VFX_WATER_ARMOR) {
                sheet = vfx.waterCombatHd; row = 3; dw = 70f; dh = 70f;
            } else if (kind == NativeExpansion.VFX_CRYSTAL_BEAM) {
                sheet = vfx.crystalCombatHd; row = 1; dw = 88f; dh = 54f;
            } else if (kind == NativeExpansion.VFX_CRYSTAL_SHIELD) {
                sheet = vfx.crystalCombatHd; row = 2; dw = 72f; dh = 72f;
            } else if (kind == NativeExpansion.VFX_CRYSTAL_SPIKE || kind == NativeExpansion.VFX_CRYSTAL_SHATTER) {
                sheet = vfx.crystalCombatHd; row = 3; dw = 80f; dh = 76f;
            }
            if (sheet != null && !sheet.isRecycled()) {
                int col = Math.min(3, (int) (t * 4f));
                int alpha = (int) ((1f - t * 0.45f) * 245f);
                drawGrid4x4(c, sheet, col, row, x, y, dw, dh, facing, alpha);
                return true;
            }
        }

        // 3.5B6D1: Map 108 Dedicated HD 4x4 Combat VFX Atlas (vfx_ruins_combat_hd.png)
        if (vfx != null && kind >= NativeExpansion.VFX_EXILE_SLASH && kind <= NativeExpansion.VFX_TRAITOR_LANCE
                && vfx.ruinsCombatHd != null && !vfx.ruinsCombatHd.isRecycled()) {
            int col = 0, row = 0;
            float dw = 74f, dh = 74f;
            switch (kind) {
                case NativeExpansion.VFX_EXILE_SLASH:   col = 0; row = 0; dw = 74f; dh = 66f; break;
                case NativeExpansion.VFX_ARROW_RAIN:    col = 2; row = 0; dw = 88f; dh = 76f; break;
                case NativeExpansion.VFX_STONE_CLEAVE:  col = 0; row = 1; dw = 90f; dh = 76f; break;
                case NativeExpansion.VFX_STONE_STOMP:   col = 1; row = 1; dw = 96f; dh = 64f; break;
                case NativeExpansion.VFX_STONE_AWAKEN:  col = 2; row = 3; dw = 84f; dh = 70f; break;
                case NativeExpansion.VFX_PUPPET_SPIN:   col = 2; row = 1; dw = 82f; dh = 82f; break;
                case NativeExpansion.VFX_PUPPET_STEAM:  col = 0; row = 2; dw = 72f; dh = 72f; break;
                case NativeExpansion.VFX_TRAITOR_CROSS: col = 1; row = 2; dw = 92f; dh = 84f; break;
                case NativeExpansion.VFX_TRAITOR_STEP:  col = 2; row = 2; dw = 80f; dh = 74f; break;
                case NativeExpansion.VFX_TRAITOR_CLONE: col = 2; row = 2; dw = 86f; dh = 78f; break;
                case NativeExpansion.VFX_TRAITOR_PARRY: col = 0; row = 3; dw = 76f; dh = 76f; break;
                case NativeExpansion.VFX_TRAITOR_LANCE: col = 1; row = 3; dw = 98f; dh = 54f; break;
                default: break;
            }
            int alpha = (int) ((1f - t * 0.42f) * 245f);
            drawGrid4x4(c, vfx.ruinsCombatHd, col, row, x, y, dw, dh, facing, alpha);
            return true;
        }

        // 3.5B6D2: Map 109 Dedicated HD 4x4 Temple & Boss Combat VFX Atlas (vfx_temple_combat_hd.png)
        if (vfx != null && kind >= NativeExpansion.VFX_FOX_CLAW && kind <= NativeExpansion.VFX_GUARDIAN_WEAK
                && vfx.templeCombatHd != null && !vfx.templeCombatHd.isRecycled()) {
            int idx = kind - NativeExpansion.VFX_FOX_CLAW;
            int col = idx % 4;
            int row = idx / 4;
            float dw = (kind >= NativeExpansion.VFX_GUARDIAN_SLASH) ? 108f : 82f;
            float dh = (kind == NativeExpansion.VFX_GUARDIAN_PILLAR) ? 148f
                     : ((kind >= NativeExpansion.VFX_GUARDIAN_SLASH) ? 98f : 78f);
            int alpha = (int) ((1f - t * 0.40f) * 248f);
            drawGrid4x4(c, vfx.templeCombatHd, col, row, x, y, dw, dh, facing, alpha);
            return true;
        }

        // 3.5B6E2 Fix1: Map 112 Boss Sói Thần — 10 Distinct 4-Frame HD Animated VFX across 3 Atlases
        if (kind >= NativeExpansion.VFX_WOLF_GOD_BITE && kind <= NativeExpansion.VFX_WOLF_GOD_ECLIPSE) {
            boolean useSkillsSheet = (kind == NativeExpansion.VFX_WOLF_GOD_DASH
                    || kind == NativeExpansion.VFX_WOLF_GOD_ECLIPSE);
            boolean useProjSheet = (kind == NativeExpansion.VFX_WOLF_GOD_FANG
                    || kind == NativeExpansion.VFX_WOLF_GOD_HOWL
                    || kind == NativeExpansion.VFX_WOLF_GOD_CLONE
                    || kind == NativeExpansion.VFX_WOLF_GOD_CHAIN);
            Bitmap sheet = useSkillsSheet ? vfx.wolfGodSkillsHd : (useProjSheet ? vfx.wolfGodProjHd : vfx.wolfGodCombatHd);
            if (sheet != null && !sheet.isRecycled()) {
                int row = 0;
                float dw = 148f, dh = 128f;
                switch (kind) {
                    // wolfGodCombatHd (4x4): Row 0=BITE, Row 1=CLAW, Row 2=POUNCE, Row 3=FISSURE
                    case NativeExpansion.VFX_WOLF_GOD_BITE:    row = 0; dw = 152f; dh = 132f; break;
                    case NativeExpansion.VFX_WOLF_GOD_CLAW:    row = 1; dw = 162f; dh = 138f; break;
                    case NativeExpansion.VFX_WOLF_GOD_POUNCE:  row = 2; dw = 168f; dh = 136f; break;
                    case NativeExpansion.VFX_WOLF_GOD_FISSURE: row = 3; dw = 164f; dh = 148f; break;
                    // wolfGodProjHd (4x4): Row 0=FANG, Row 1=HOWL, Row 2=CLONE, Row 3=CHAIN
                    case NativeExpansion.VFX_WOLF_GOD_FANG:    row = 0; dw = 138f; dh = 124f; break;
                    case NativeExpansion.VFX_WOLF_GOD_HOWL:    row = 1; dw = 172f; dh = 134f; break;
                    case NativeExpansion.VFX_WOLF_GOD_CLONE:   row = 2; dw = 168f; dh = 112f; break;
                    case NativeExpansion.VFX_WOLF_GOD_CHAIN:   row = 3; dw = 166f; dh = 90f; break;
                    // wolfGodSkillsHd (4x2): Row 0=DASH, Row 1=ECLIPSE
                    case NativeExpansion.VFX_WOLF_GOD_DASH:    row = 0; dw = 184f; dh = 122f; break;
                    case NativeExpansion.VFX_WOLF_GOD_ECLIPSE: row = 1; dw = 142f; dh = 228f; break;
                    default: row = 0; break;
                }
                int col = Math.max(0, Math.min(3, (int) (t * 4f)));
                boolean ground = (kind == NativeExpansion.VFX_WOLF_GOD_POUNCE
                        || kind == NativeExpansion.VFX_WOLF_GOD_FISSURE
                        || kind == NativeExpansion.VFX_WOLF_GOD_ECLIPSE);
                int alpha = Math.min(255, Math.max(0, (int) ((1f - t) * 255f / 0.22f)));
                float drawY = ground ? (y + 10f - dh * 0.5f) : y;
                int drawFace = (kind == NativeExpansion.VFX_WOLF_GOD_ECLIPSE || kind == NativeExpansion.VFX_WOLF_GOD_FISSURE) ? 1 : facing;
                if (useSkillsSheet) {
                    drawGrid4x2(c, sheet, col, row, x, drawY, dw, dh, drawFace, alpha);
                } else {
                    drawGrid4x4(c, sheet, col, row, x, drawY, dw, dh, drawFace, alpha);
                }
                return true;
            }
        }
        // 3.5B6E1 Fix1 (BUG-E1-04): Dedicated per-ID HD Animated VFX for all 10 Map 111 skills (VFX 106..115)
        if (kind >= NativeExpansion.VFX_HAWK_DIVE && kind <= NativeExpansion.VFX_BLIZZARD_GALE) {
            if (vfx != null) {
                int col = Math.min(3, (int) (t * 4f));
                int alpha = (int) Math.max(0f, Math.min(255f, (1f - t * 0.30f) * 252f));
                Bitmap sheet = null;
                int rows = 4;
                int row = 0;
                float ox = x + facing * 14f, oy = y - 4f, dw = 116f, dh = 96f;
                switch (kind) {
                    case NativeExpansion.VFX_HAWK_DIVE:
                        sheet = vfx.mountainCombatHd; rows = 4; row = 0;
                        ox = x + facing * (12f + t * 10f); oy = y - 6f + t * 8f; dw = 122f; dh = 98f;
                        break;
                    case NativeExpansion.VFX_HAWK_SWOOP:
                        sheet = vfx.mountainSkillsAHd; rows = 4; row = 0;
                        ox = x + facing * 16f; oy = y - 4f; dw = 126f; dh = 100f;
                        break;
                    case NativeExpansion.VFX_MWOLF_POUNCE:
                        sheet = vfx.mountainCombatHd; rows = 4; row = 1;
                        ox = x + facing * (16f + t * 8f); oy = y - 6f; dw = 118f; dh = 92f;
                        break;
                    case NativeExpansion.VFX_MWOLF_BITE:
                        sheet = vfx.mountainSkillsAHd; rows = 4; row = 1;
                        ox = x + facing * 14f; oy = y - 6f; dw = 116f; dh = 96f;
                        break;
                    case NativeExpansion.VFX_MONK_GUARD:
                        sheet = vfx.mountainSkillsAHd; rows = 4; row = 2;
                        float pulse = 0.94f + 0.08f * (float) Math.sin(t * Math.PI);
                        ox = x; oy = y - 2f; dw = 108f * pulse; dh = 108f * pulse;
                        break;
                    case NativeExpansion.VFX_MONK_SWEEP:
                        sheet = vfx.mountainSkillsAHd; rows = 4; row = 3;
                        ox = x + facing * 14f; oy = y + 6f; dw = 128f; dh = 86f;
                        break;
                    case NativeExpansion.VFX_MONK_SLAM:
                        // Floor-anchored seismic snow/stone shockwave erupting upward (zero overhead guard ring)
                        sheet = vfx.mountainCombatHd; rows = 4; row = 2;
                        ox = x + facing * 10f; oy = y - 32f; dw = 138f; dh = 104f;
                        break;
                    case NativeExpansion.VFX_BLIZZARD_IAI:
                        sheet = vfx.mountainCombatHd; rows = 4; row = 3;
                        ox = x + facing * 22f; oy = y - 4f; dw = 138f; dh = 84f;
                        break;
                    case NativeExpansion.VFX_BLIZZARD_PARRY:
                        sheet = vfx.mountainSkillsBHd; rows = 2; row = 0;
                        ox = x + facing * 10f; oy = y - 4f; dw = 96f; dh = 96f;
                        break;
                    case NativeExpansion.VFX_BLIZZARD_GALE:
                        sheet = vfx.mountainSkillsBHd; rows = 2; row = 1;
                        ox = x + facing * (18f + t * 22f); oy = y - 4f; dw = 136f; dh = 108f;
                        break;
                }
                if (sheet != null && !sheet.isRecycled()) {
                    if (rows == 4) {
                        drawGrid4x4(c, sheet, col, row, ox, oy, dw, dh, facing, alpha);
                    } else {
                        int cw = sheet.getWidth() / 4;
                        int ch = sheet.getHeight() / rows;
                        srcR.set(col * cw, row * ch, (col + 1) * cw, (row + 1) * ch);
                        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
                        c.save();
                        c.translate(ox, oy);
                        if (facing < 0) c.scale(-1f, 1f);
                        hdPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
                        c.drawBitmap(sheet, srcR, dstR, hdPaint);
                        hdPaint.setAlpha(255);
                        c.restore();
                    }
                }
            }
            return true;
        }

        // 3.5B6D3 Fix2: Map 110 Dedicated HD Animated Sprite Sheet VFX (VFX_BAT_SONIC..VFX_WARDEN_CHAIN_CAST)
        // Rendered purely via multi-frame RGBA sprite sheets across all graphics qualities (zero geometric shapes).
        if (kind >= NativeExpansion.VFX_BAT_SONIC && kind <= NativeExpansion.VFX_WARDEN_CHAIN_CAST) {
            int col = Math.min(3, (int) (t * 4f));
            int alpha = (int) Math.max(0f, Math.min(255f, (1f - t * 0.35f) * 252f));
            if (kind == NativeExpansion.VFX_BAT_DIVE || kind == NativeExpansion.VFX_BAT_SONIC
                    || kind == NativeExpansion.VFX_BAT_SCATTER) {
                if (vfx != null && vfx.caveBatHd != null && !vfx.caveBatHd.isRecycled()) {
                    int row = (kind == NativeExpansion.VFX_BAT_DIVE) ? 0
                            : (kind == NativeExpansion.VFX_BAT_SONIC ? 1 : 2);
                    float dw = (kind == NativeExpansion.VFX_BAT_DIVE) ? 118f
                            : (kind == NativeExpansion.VFX_BAT_SONIC ? 108f : 112f);
                    float dh = (kind == NativeExpansion.VFX_BAT_DIVE) ? 76f
                            : (kind == NativeExpansion.VFX_BAT_SONIC ? 92f : 88f);
                    float ox = (kind == NativeExpansion.VFX_BAT_DIVE) ? facing * (12f + t * 14f) : facing * 18f;
                    drawGrid4x4(c, vfx.caveBatHd, col, row, x + ox, y, dw, dh, facing, alpha);
                    return true;
                }
            } else if (kind == NativeExpansion.VFX_SHELL_GUARD || kind == NativeExpansion.VFX_SHELL_RAM
                    || kind == NativeExpansion.VFX_SHELL_SLAM || kind == NativeExpansion.VFX_WARDEN_RING) {
                if (vfx != null && vfx.caveRingSlamHd != null && !vfx.caveRingSlamHd.isRecycled()) {
                    if (kind == NativeExpansion.VFX_WARDEN_RING) {
                        // Scaled to C++ hit annulus (42 <= |dx| <= 156) with completely open inner safe center
                        float grow = 0.88f + t * 0.16f;
                        drawGrid4x4(c, vfx.caveRingSlamHd, col, 0, x, y + 6f, 304f * grow, 112f * grow, 1, alpha);
                    } else if (kind == NativeExpansion.VFX_SHELL_SLAM) {
                        drawGrid4x4(c, vfx.caveRingSlamHd, col, 1, x, y - 6f, 148f, 94f, facing, alpha);
                    } else if (kind == NativeExpansion.VFX_SHELL_GUARD) {
                        int gAlpha = (int) Math.max(0f, Math.min(255f, (t < 0.72f ? 0.96f : (1f - t) / 0.28f) * 245f));
                        drawGrid4x4(c, vfx.caveRingSlamHd, col, 2, x, y - 4f, 104f, 96f, facing, gAlpha);
                    } else {
                        // VFX_SHELL_RAM: low-shoulder directional shock cone + gravel/dust
                        drawGrid4x4(c, vfx.caveRingSlamHd, col, 3, x + facing * (14f + t * 10f), y - 2f, 128f, 84f, facing, alpha);
                    }
                    return true;
                }
            } else if (kind == NativeExpansion.VFX_WARDEN_SLASH || kind == NativeExpansion.VFX_WARDEN_SLASH_2
                    || kind == NativeExpansion.VFX_WARDEN_LUNGE || kind == NativeExpansion.VFX_WARDEN_CHAIN_CAST) {
                if (vfx != null && vfx.caveWardenSlashesHd != null && !vfx.caveWardenSlashesHd.isRecycled()) {
                    if (kind == NativeExpansion.VFX_WARDEN_SLASH) {
                        // 3.5B6D3 Fix5 (Item 1): attack_double_1 already bakes the horizontal blade slash;
                        // draw only a compact blade-adhering crimson glint burst (row 3) without a second curved arc.
                        drawGrid4x4(c, vfx.caveWardenSlashesHd, col, 3, x + facing * 6f, y - 4f, 46f, 38f, facing, (int) (alpha * 0.56f));
                    } else if (kind == NativeExpansion.VFX_WARDEN_SLASH_2) {
                        // 3.5B6D3 Fix5 (Item 1): attack_double_2 already bakes the follow-up blade slash;
                        // draw only a compact blade-adhering glint burst (row 3) without a detached arc.
                        drawGrid4x4(c, vfx.caveWardenSlashesHd, col, 3, x + facing * 8f, y - 4f, 52f, 42f, facing, (int) (alpha * 0.60f));
                    } else if (kind == NativeExpansion.VFX_WARDEN_LUNGE) {
                        // Short fading afterimage behind thrust on traversed trajectory (only while lunging)
                        if (col >= 1 && col <= 2) {
                            drawGrid4x4(c, vfx.caveWardenSlashesHd, col - 1, 2, x - facing * 14f, y - 2f, 136f, 66f, facing, (int) (alpha * 0.32f));
                        }
                        drawGrid4x4(c, vfx.caveWardenSlashesHd, col, 2, x + facing * (24f + t * 14f), y - 2f, 156f, 78f, facing, alpha);
                    } else {
                        // VFX_WARDEN_CHAIN_CAST: metallic crimson spark burst at launch hand
                        drawGrid4x4(c, vfx.caveWardenSlashesHd, col, 3, x + facing * 10f, y, 96f, 86f, facing, alpha);
                    }
                    return true;
                }
            }
            return true;
        }

        // 3.5B6D3 Fix4 (BUG-06 & BUG-03): Seal Puppet dedicated blade slashes + Oni Sword Wave impact shatter
        if ((kind == NativeExpansion.VFX_PUPPET_TWIN_SLASH || kind == NativeExpansion.VFX_PUPPET_WHIRL_SLASH)
                && vfx != null && vfx.puppetBladesHd != null && !vfx.puppetBladesHd.isRecycled()) {
            Bitmap sheet = vfx.puppetBladesHd;
            int halfW = sheet.getWidth() / 2;
            int h = sheet.getHeight();
            int alpha = (int) Math.max(0f, Math.min(255f, (1f - t * 0.42f) * 250f));
            hdPaint.setAlpha(alpha);
            c.save();
            c.translate(x, y);
            if (kind == NativeExpansion.VFX_PUPPET_TWIN_SLASH) {
                srcR.set(0, 0, halfW, h);
                if (facing < 0) c.scale(-1f, 1f);
                float sc = 0.85f + t * 0.25f;
                dstR.set(-48f * sc, -44f * sc, 48f * sc, 44f * sc);
            } else {
                srcR.set(halfW, 0, sheet.getWidth(), h);
                c.rotate(t * 210f * facing);
                float sc = 0.82f + t * 0.30f;
                dstR.set(-54f * sc, -54f * sc, 54f * sc, 54f * sc);
            }
            c.drawBitmap(sheet, srcR, dstR, hdPaint);
            c.restore();
            hdPaint.setAlpha(255);
            return true;
        }
        if (kind == NativeExpansion.VFX_ONI_WAVE_IMPACT
                && vfx != null && vfx.templeProjB != null && !vfx.templeProjB.isRecycled()) {
            Bitmap sheet = vfx.templeProjB;
            int cellW = sheet.getWidth() / 4;
            int cellH = sheet.getHeight() / 2;
            srcR.set(3 * cellW, 0, 4 * cellW, cellH);
            int alpha = (int) Math.max(0f, Math.min(255f, (1f - t * 0.55f) * 252f));
            float sc = 0.90f + t * 0.35f;
            hdPaint.setAlpha(alpha);
            c.save();
            c.translate(x, y);
            if (facing < 0) c.scale(-1f, 1f);
            dstR.set(-34f * sc, -34f * sc, 34f * sc, 34f * sc);
            c.drawBitmap(sheet, srcR, dstR, hdPaint);
            c.restore();
            hdPaint.setAlpha(255);
            return true;
        }

        return false;
    }

    private void drawGrid4x4(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                             float dw, float dh, int facing, int alpha) {
        int cellW = sheet.getWidth() / 4;
        int cellH = sheet.getHeight() / 4;
        srcR.set(col * cellW, row * cellH, (col + 1) * cellW, (row + 1) * cellH);
        hdPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, hdPaint);
        c.restore();
        hdPaint.setAlpha(255);
    }

    private void drawGrid4x2(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                             float dw, float dh, int facing, int alpha) {
        int cellW = sheet.getWidth() / 4;
        int cellH = sheet.getHeight() / 2;
        srcR.set(col * cellW, row * cellH, (col + 1) * cellW, (row + 1) * cellH);
        hdPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, hdPaint);
        c.restore();
        hdPaint.setAlpha(255);
    }

    private void drawBossCell(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                              float dw, float dh, float rotDeg, int alpha) {
        srcR.set(col * 128, row * 128, (col + 1) * 128, (row + 1) * 128);
        hdPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (rotDeg != 0f) c.rotate(rotDeg);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, hdPaint);
        c.restore();
        hdPaint.setAlpha(255);
    }

    /**
     * Japanese-style short Boss Event Banner: 1="CUỒNG NỘ", 2="HUYẾT NGUYỆT THỨC TỈNH", 3="CHIẾN THẮNG".
     */
    public void drawBossEventBanner(Canvas c, int viewW, int bannerKind, float progress01) {
        if (bannerKind <= 0 || progress01 <= 0f || progress01 >= 1f) return;
        float fade = (progress01 < 0.18f) ? (progress01 / 0.18f) : ((progress01 > 0.75f) ? ((1f - progress01) / 0.25f) : 1f);
        int alpha = (int) (Math.max(0f, Math.min(1f, fade)) * 240f);
        if (alpha <= 10) return;

        float cx = viewW * 0.5f;
        float cy = 68f;
        String text = (bannerKind == 1) ? "「 狂怒  •  CUỒNG NỘ 」"
                : (bannerKind == 2 ? "「 血月覚醒  •  HUYẾT NGUYỆT THỨC TỈNH 」"
                : "「 勝利  •  CHIẾN THẮNG 」");
        int borderCol = (bannerKind == 3) ? 0x00FDE047 : 0x00FF2E55;
        int txtCol = (bannerKind == 3) ? 0x00FEF08A : 0x00FFD1DC;
        float halfW = (bannerKind == 2) ? 124f : 96f;

        fxPaint.setColor(((int) (alpha * 0.80f) << 24) | 0x0010050E);
        dstR.set(cx - halfW, cy - 11f, cx + halfW, cy + 11f);
        c.drawRoundRect(dstR, 5f, 5f, fxPaint);
        fxPaint.setStyle(Paint.Style.STROKE);
        fxPaint.setStrokeWidth(1.2f);
        fxPaint.setColor((alpha << 24) | borderCol);
        c.drawLine(cx - halfW + 6f, cy - 10f, cx + halfW - 6f, cy - 10f, fxPaint);
        c.drawLine(cx - halfW + 6f, cy + 10f, cx + halfW - 6f, cy + 10f, fxPaint);
        fxPaint.setStyle(Paint.Style.FILL);

        fxPaint.setTextAlign(Paint.Align.CENTER);
        fxPaint.setTextSize(10.0f);
        fxPaint.setColor((alpha << 24) | txtCol);
        c.drawText(text, cx, cy + 3.6f, fxPaint);
    }

    /**
     * Japanese Calligraphy Ultimate Skill Banner ("血月斬 — HUYẾT NGUYỆT TRẢM") drawn on HUD layer.
     */
    public void drawUltimateCalligraphyBanner(Canvas c, int viewW, int ultDarkenPct) {
        if (ultDarkenPct <= 8) return;
        float ratio = Math.min(1f, ultDarkenPct / 60f);
        int alpha = (int) (ratio * 235f);
        float cx = viewW * 0.5f;
        float cy = 46f;

        // Brush-stroke ink ribbon backdrop
        fxPaint.setColor(((int) (alpha * 0.78f) << 24) | 0x0014040C);
        dstR.set(cx - 104f, cy - 11f, cx + 104f, cy + 11f);
        c.drawRoundRect(dstR, 4f, 4f, fxPaint);

        fxPaint.setStyle(Paint.Style.STROKE);
        fxPaint.setStrokeWidth(1.2f);
        fxPaint.setColor((alpha << 24) | 0x00FF2E55);
        c.drawLine(cx - 98f, cy - 10f, cx + 98f, cy - 10f, fxPaint);
        c.drawLine(cx - 98f, cy + 10f, cx + 98f, cy + 10f, fxPaint);
        fxPaint.setStyle(Paint.Style.FILL);

        // Calligraphy Japanese Kanji + Vietnamese Ultimate Title
        fxPaint.setTextAlign(Paint.Align.CENTER);
        fxPaint.setTextSize(10.5f);
        fxPaint.setColor((alpha << 24) | 0x00FFD1DC);
        c.drawText("「 血月斬  •  HUYẾT NGUYỆT TRẢM 」", cx, cy + 3.8f, fxPaint);
    }

    /**
     * Draws Boss ground danger zone telegraph (1.5s warning with visible fill ramp & safe gaps).
     * Always drawn with high contrast even during Hero Ultimate!
     */
    public void drawDangerZone(Canvas c, Paint p, float x0, float x1, float groundY, int progressPct, boolean isUlt) {
        drawDangerZone(c, p, null, x0, x1, groundY, progressPct, isUlt);
    }

    public void drawDangerZone(Canvas c, Paint p, VfxRegistry vfx, float x0, float x1, float groundY, int progressPct, boolean isUlt) {
        float w = Math.max(24f, x1 - x0);
        float cx = (x0 + x1) * 0.5f;
        float ratio = Math.max(0f, Math.min(1f, progressPct / 100f));
        if (vfx != null && vfx.telegraphHd != null && !vfx.telegraphHd.isRecycled()) {
            // 3x2 HD pixel-art telegraph atlas (256x256/cell):
            // (2,0)=Ground Rune Circle, (2,1)=Cracking Stone Fissures, (1,0)=Dash Lance Lane, (0,1)=Gathering Energy Glow
            int cellCol = isUlt ? 2 : (w > 130f ? 1 : 2);
            int cellRow = isUlt ? 1 : 0;
            srcR.set(cellCol * 256, cellRow * 256, (cellCol + 1) * 256, (cellRow + 1) * 256);
            int alpha = (int) (135 + 115 * ratio);
            fxPaint.setAlpha(Math.min(255, alpha));
            float drawH = isUlt ? Math.min(44f, w * 0.42f) : Math.min(30f, w * 0.30f);
            dstR.set(x0 - 6f, groundY - drawH * 0.72f, x1 + 6f, groundY + drawH * 0.28f);
            c.drawBitmap(vfx.telegraphHd, srcR, dstR, fxPaint);

            if (ratio > 0.35f) {
                srcR.set(0, 256, 256, 512);
                fxPaint.setAlpha(Math.min(255, (int) ((ratio - 0.35f) * 320f)));
                float rCore = (isUlt ? 34f : 20f) * (0.65f + 0.5f * ratio);
                dstR.set(cx - rCore, groundY - rCore * 1.15f, cx + rCore, groundY + rCore * 0.25f);
                c.drawBitmap(vfx.telegraphHd, srcR, dstR, fxPaint);
            }
            fxPaint.setAlpha(255);
            return;
        }
        p.setStyle(Paint.Style.FILL);
        p.setColor(isUlt ? 0x52FF1E42 : 0x42F43F5E);
        c.drawOval(x0, groundY - 8f, x1, groundY + 4f, p);
        p.setStyle(Paint.Style.FILL);
    }
}
