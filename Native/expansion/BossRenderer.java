package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Renders Mini Boss "Sói Huyết Nguyệt" across 3 distinct Phases with HD transparent PNG
 * phase auras, rotating Blood Moon halo, ultimate charge sphere, and zero duplicate VFX
 * (v0.7 Dot 3.5B4B: C++ owns VFX_HIT_*, VFX_BOSS_PHASE2/3, VFX_BLOOD_NOVA, VFX_BOSS_DEATH).
 */
public final class BossRenderer {
    private static final float SCALE_HD_640 = 0.2025f;
    private static final float SCALE_HD_320 = 0.405f;
    private static final float SCALE_LEGACY = 0.60f;

    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final Paint pxPaint = new Paint();
    private final Paint hdPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint fxPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint eyePaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private float afterimageCd = 0f;
    private float footstepCd = 0f;
    private int lastState = -1;
    private int lastVfxFrame = -1;

    public BossRenderer() {
        pxPaint.setFilterBitmap(false);
        pxPaint.setDither(false);
        hdPaint.setDither(true);
        fxPaint.setDither(true);
    }

    /** Legacy 13-arg overload for preview/gallery callers. */
    public void render(Canvas c, AnimationRegistry reg, SpriteAnimator anim, EffectPool fx,
                       int bx, int by, int facing, int state, int phase, boolean hurt,
                       long nowMs, float dt, int qualityLevel) {
        render(c, reg, null, null, anim, fx, bx, by, facing, state, phase, hurt, nowMs, dt, qualityLevel, true);
    }

    public void render(Canvas c, AnimationRegistry reg, VfxRegistry vfx, WeatherSystem weather,
                       SpriteAnimator anim, EffectPool fx,
                       int bx, int by, int facing, int state, int phase, boolean hurt,
                       long nowMs, float dt, int qualityLevel, boolean allowAfterimages) {
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;

        boolean highRes = clip.frameWidth >= 256;
        float scale = (clip.frameWidth >= 512) ? SCALE_HD_640 : (highRes ? SCALE_HD_320 : SCALE_LEGACY);
        float drawW = clip.frameWidth * scale;
        float drawH = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        if (state != NativeExpansion.AI_DEAD) {
            fx.drawGroundShadow(c, bx, by, 40f, 6.5f);
        }

        Bitmap bSheet = (vfx != null && vfx.bossAuraUltHd != null && !vfx.bossAuraUltHd.isRecycled())
                ? vfx.bossAuraUltHd : null;

        // 1. Persistent 3-Phase HD Auras & Rotating Blood Moon Halo BEHIND Boss
        if (qualityLevel >= 1 && state != NativeExpansion.AI_DEAD && bSheet != null) {
            boolean weak = (state == NativeExpansion.AI_WEAKENED);
            float pulse = (float) Math.sin(nowMs * 0.008) * 4.0f;

            if (phase == 1) {
                // Phase 1 Phong Ấn: silver-white spirit ring & faint golden talisman glow
                drawBossCell(c, bSheet, 0, 0, bx, by - 40f, 92f + pulse, 92f + pulse, 0f, weak ? 60 : 165);
            } else if (phase == 2) {
                // Phase 2 Cuồng Nộ: dark-crimson raging aura
                drawBossCell(c, bSheet, 1, 0, bx, by - 42f, 102f + pulse, 102f + pulse, 0f, weak ? 75 : 205);
            } else {
                // Phase 3 Huyết Nguyệt: rotating sacred Blood Moon halo behind head + blazing hellfire aura
                float haloRot = (nowMs * 0.04f) % 360f;
                drawBossCell(c, bSheet, 3, 0, bx, by - 58f, 84f + pulse * 0.6f, 84f + pulse * 0.6f,
                        haloRot, weak ? 65 : 225);
                drawBossCell(c, bSheet, 2, 0, bx, by - 44f, 108f + pulse, 108f + pulse, 0f, weak ? 70 : 200);
            }
        }

        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        int gx = (f % clip.columns) * clip.frameWidth;
        int gy = (f / clip.columns) * clip.frameHeight;

        // 2. Non-duplicated state transition & effectFrame triggers
        // (VFX_HIT_*, VFX_BOSS_PHASE2/3, VFX_BLOOD_NOVA, VFX_BOSS_DEATH are owned by C++!)
        if (qualityLevel >= 1) {
            boolean stateChanged = (state != lastState);
            boolean hitEffectFrame = (clip.effectFrame >= 0 && f == clip.effectFrame && (lastVfxFrame != f || stateChanged));

            if (stateChanged && state == NativeExpansion.AI_HOWL && reg.fxBossHowlWave != null && !reg.fxBossHowlWave.isRecycled()) {
                fx.spawnSpriteFx(reg.fxBossHowlWave, 4, 160, 160, bx + facing * 14f, by - 54f, 0.54f, false, 0.42f);
            } else if (stateChanged && state == NativeExpansion.AI_SUMMON && reg.fxBossSummonCircle != null && !reg.fxBossSummonCircle.isRecycled()) {
                fx.spawnSpriteFx(reg.fxBossSummonCircle, 4, 160, 160, bx, by - 8f, 0.58f, false, 0.55f);
            } else if (hitEffectFrame && (state == NativeExpansion.AI_ATTACK || state == NativeExpansion.AI_BITE)
                    && reg.fxBossClawSlash != null && !reg.fxBossClawSlash.isRecycled()) {
                fx.spawnSpriteFx(reg.fxBossClawSlash, 4, 160, 160, bx + facing * 34f, by - 32f,
                        phase >= 3 ? 0.56f : 0.48f, facing > 0, 0.28f);
            } else if (stateChanged && lastState == NativeExpansion.AI_ATTACK && state == NativeExpansion.AI_IDLE) {
                if (reg.fxBossLandShockwave != null && !reg.fxBossLandShockwave.isRecycled()) {
                    fx.spawnSpriteFx(reg.fxBossLandShockwave, 4, 192, 96, bx, by - 6f, 0.56f, false, 0.34f);
                }
                if (weather != null) {
                    weather.spawnTerrainReaction(WeatherSystem.REACT_DEBRIS_ROCK, bx, by, facing);
                    weather.pushParticlesFrom(bx, by - 16f, 150f, 95f);
                }
            }

            // Phase 2/3 crimson dash afterimages (gated by user setting)
            if (allowAfterimages && phase >= 2 && state != NativeExpansion.AI_DEAD &&
                (state == NativeExpansion.AI_RUN || state == NativeExpansion.AI_ATTACK || state == NativeExpansion.AI_BITE)) {
                afterimageCd -= dt;
                if (afterimageCd <= 0f) {
                    afterimageCd = (phase >= 3) ? 0.065f : 0.095f;
                    fx.spawnAfterimage(clip.sheet, f, clip.frameWidth, clip.frameHeight,
                            bx - ax, by - ay, drawW, drawH, facing > 0);
                }
            }

            // Footstep dust / Phase 3 fiery ember footprints
            if (state == NativeExpansion.AI_WALK || state == NativeExpansion.AI_RUN) {
                footstepCd -= dt;
                if (footstepCd <= 0f) {
                    footstepCd = (phase >= 3) ? 0.14f : 0.20f;
                    int dustCol = (phase >= 3) ? 0xddff5522 : (phase == 2 ? 0xaaf43f5e : 0x99cbd5e1);
                    fx.spawnDust(bx - facing * 14f, by - 2f, -facing * 28f, dustCol, phase >= 3 ? 2.6f : 2.1f, true);
                }
            }
            lastVfxFrame = f;
        }
        lastState = state;

        // 3. Draw Boss HD Sprite (preserved 100% intact)
        srcR.set(gx, gy, gx + clip.frameWidth, gy + clip.frameHeight);
        c.save();
        c.translate(bx, by);
        if (facing > 0) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, drawW - ax, drawH - ay);
        FrameRegions.draw(c, clip, f, srcR, dstR, highRes ? hdPaint : pxPaint);
        c.restore();

        // 4. Foreground telegraph eye glint & Ultimate Charge imploding sphere
        if (state == NativeExpansion.AI_TELEGRAPH) {
            float flash = 0.65f + (float) Math.sin(nowMs * 0.03) * 0.35f;
            eyePaint.setColor(((int) (flash * 235) << 24) | 0x00ff2244);
            c.drawCircle(bx + facing * 22f, by - 50f, 4.2f, eyePaint);
            eyePaint.setColor(((int) (flash * 200) << 24) | 0x00ffffff);
            c.drawCircle(bx + facing * 22f, by - 50f, 1.8f, eyePaint);
        } else if (state == NativeExpansion.AI_ULT_CHARGE || state == NativeExpansion.AI_ULT_BLAST) {
            if (state == NativeExpansion.AI_ULT_CHARGE && bSheet != null) {
                float rot = -(nowMs * 0.22f) % 360f;
                float sc = 64f + (float) Math.sin(nowMs * 0.02) * 8f;
                drawBossCell(c, bSheet, 0, 1, bx, by - 78f, sc, sc, rot, 235);
            }
            // 3.5B5 Boss Warning Fix: distinct orange/gold shockwave telegraph around Boss body (±72h x ±44v)
            float pulse = 0.55f + 0.45f * (float) Math.sin(nowMs * 0.024);
            int fillAlpha = (state == NativeExpansion.AI_ULT_BLAST) ? 115 : (int) (45 + pulse * 40);
            int strokeAlpha = (state == NativeExpansion.AI_ULT_BLAST) ? 245 : (int) (155 + pulse * 85);
            eyePaint.setStyle(Paint.Style.FILL);
            eyePaint.setColor((fillAlpha << 24) | 0x00F59E0B);
            dstR.set(bx - 72f, by - 44f, bx + 72f, by + 4f);
            c.drawRoundRect(dstR, 12f, 12f, eyePaint);
            eyePaint.setStyle(Paint.Style.STROKE);
            eyePaint.setStrokeWidth(state == NativeExpansion.AI_ULT_BLAST ? 2.4f : 1.6f);
            eyePaint.setColor((strokeAlpha << 24) | 0x00FDE047);
            c.drawRoundRect(dstR, 12f, 12f, eyePaint);
            eyePaint.setStrokeWidth(1.0f);
            eyePaint.setColor(((strokeAlpha / 2) << 24) | 0x00FB923C);
            c.drawOval(bx - 72f, by - 12f, bx + 72f, by + 6f, eyePaint);
            eyePaint.setStyle(Paint.Style.FILL);
            eyePaint.setTextAlign(Paint.Align.CENTER);
            eyePaint.setTextSize(6.6f);
            eyePaint.setColor(0xFFFFF3C4);
            c.drawText("SÓNG XUNG KÍCH ±72", bx, by - 47f, eyePaint);
        }
    }

    private void drawBossCell(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                              float dw, float dh, float rotDeg, int alpha) {
        srcR.set(col * 128, row * 128, (col + 1) * 128, (row + 1) * 128);
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (rotDeg != 0f) c.rotate(rotDeg);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    /**
     * Renders Sub-Boss Jorogumo (Nu Vuong To Doc) across 3 Phases using dedicated HD PNG sheets
     * and spider-queen phase/death/ult VFX (v0.7 Dot 3.5B6B).
     */
    public void renderSpiderQueen(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                                  SpriteAnimator anim, EffectPool fx,
                                  int bx, int by, int facing, int state, int phase, boolean hurt,
                                  long nowMs, int qualityLevel) {
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;

        float scale = (clip.frameWidth >= 512) ? 0.215f : ((clip.frameWidth >= 256) ? 0.43f : 0.62f);
        float drawW = clip.frameWidth * scale;
        float drawH = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        if (state != NativeExpansion.AI_DEAD) {
            fx.drawGroundShadow(c, bx, by, 44f, 7.0f);
        }

        if (qualityLevel >= 1 && state != NativeExpansion.AI_DEAD && vfx != null
                && vfx.queenPhase != null && !vfx.queenPhase.isRecycled()) {
            float pulse = (float) Math.sin(nowMs * 0.008) * 5.0f;
            float sz = (phase == 1 ? 86f : (phase == 2 ? 104f : 122f)) + pulse;
            srcR.set(0, 0, vfx.queenPhase.getWidth(), vfx.queenPhase.getHeight());
            dstR.set(bx - sz * 0.5f, by - drawH * 0.52f - sz * 0.5f,
                     bx + sz * 0.5f, by - drawH * 0.52f + sz * 0.5f);
            fxPaint.setAlpha(state == NativeExpansion.AI_WEAKENED ? 75 : (phase == 3 ? 210 : 155));
            c.drawBitmap(vfx.queenPhase, srcR, dstR, fxPaint);
            fxPaint.setAlpha(255);
        }

        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        int gx = (f % clip.columns) * clip.frameWidth;
        int gy = (f / clip.columns) * clip.frameHeight;
        srcR.set(gx, gy, gx + clip.frameWidth, gy + clip.frameHeight);

        c.save();
        c.translate(bx, by);
        // 3.5B6D3 Fix5 (Item 4 / P2-02): Spider Queen native sprites (p1/p2/p3) face LEFT (-1), so flip when facing > 0.
        if (facing > 0) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, drawW - ax, drawH - ay);
        Paint p = (clip.frameWidth >= 256) ? hdPaint : pxPaint;
        p.setAlpha(hurt ? 195 : 255);
        c.drawBitmap(clip.sheet, srcR, dstR, p);
        p.setAlpha(255);
        c.restore();
    }

    /** Renders 3.5B6B Spider Queen VFX (kinds 39..46) using dedicated 192x192 transparent PNGs. */
    public boolean drawSpiderQueenVfx(Canvas c, VfxRegistry vfx, int kind, float x, float y,
                                      int facing, float pct) {
        if (vfx == null) return false;
        Bitmap bmp = null;
        float size = 76f;
        switch (kind) {
            case NativeExpansion.VFX_QUEEN_WEB_BIND:     bmp = vfx.queenWebBind;     size = 64f; break;
            case NativeExpansion.VFX_QUEEN_POISON_ORB:   bmp = vfx.queenPoisonOrb;   size = 44f; break;
            case NativeExpansion.VFX_QUEEN_POISON_CLOUD: bmp = vfx.queenPoisonCloud; size = 86f; break;
            case NativeExpansion.VFX_QUEEN_CLAW_SLASH:   bmp = vfx.queenClawSlash;   size = 82f; break;
            case NativeExpansion.VFX_QUEEN_DROP_WARN:    bmp = vfx.queenDropWarn;    size = 96f; break;
            case NativeExpansion.VFX_QUEEN_ULT_WEB:      bmp = vfx.queenUltWeb;      size = 138f; break;
            case NativeExpansion.VFX_QUEEN_PHASE:        bmp = vfx.queenPhase;       size = 128f; break;
            case NativeExpansion.VFX_QUEEN_DEATH:        bmp = vfx.queenDeath;       size = 148f; break;
            default: return false;
        }
        if (bmp == null || bmp.isRecycled()) return false;
        float scale = 0.72f + pct * 0.45f;
        int alpha = (int) Math.max(0, Math.min(255, (1f - pct * 0.85f) * 255f));
        float half = size * scale * 0.5f;
        srcR.set(0, 0, bmp.getWidth(), bmp.getHeight());
        fxPaint.setAlpha(alpha);
        c.save();
        c.translate(x, y);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-half, -half, half, half);
        c.drawBitmap(bmp, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
        return true;
    }

    /**
     * Renders Boss "Ho Ve Co Dai" (Map 109 Den Phong An) across 3 Phases (100->70->35->0%).
     * Raw 320x320 strips face RIGHT (+1), so flip only when facing < 0.
     */
    public void renderAncientGuardian(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                                      SpriteAnimator anim, EffectPool fx,
                                      int bx, int by, int facing, int state, int phase, boolean hurt,
                                      long nowMs, int qualityLevel) {
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;
        int realPhase = phase & 0x0F;

        float scale = (clip.frameWidth >= 512) ? 0.23f : ((clip.frameWidth >= 256) ? 0.46f : 0.65f);
        float drawW = clip.frameWidth * scale;
        float drawH = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        if (state != NativeExpansion.AI_DEAD) {
            fx.drawGroundShadow(c, bx, by, 54f, 8.5f);
        }

        // 1. 3-Phase Sacred / Cracked / Blood-Moon HD Animated Aura behind Boss (zero raw drawCircle)
        Bitmap auraSheet = (vfx != null && vfx.guardianAuraHd != null && !vfx.guardianAuraHd.isRecycled())
                ? vfx.guardianAuraHd : null;
        if (qualityLevel >= 1 && state != NativeExpansion.AI_DEAD && auraSheet != null) {
            float pulse = (float) Math.sin(nowMs * 0.009) * 5.0f;
            int cellW = auraSheet.getWidth() / 3;
            int cellH = auraSheet.getHeight();
            int auraCell = (realPhase >= 3) ? 2 : 0;
            float rot = ((nowMs * (realPhase >= 3 ? 0.055f : 0.028f)) % 360f);
            float r = 68f + pulse;
            srcR.set(auraCell * cellW, 0, (auraCell + 1) * cellW, cellH);
            fxPaint.setAlpha(state == NativeExpansion.AI_WEAKENED ? 80 : (realPhase >= 3 ? 220 : 165));
            c.save();
            c.translate(bx, by - 58f);
            c.rotate(rot);
            dstR.set(-r, -r, r, r);
            c.drawBitmap(auraSheet, srcR, dstR, fxPaint);
            c.restore();
            fxPaint.setAlpha(255);
        }

        // 2. Draw HD Boss Sprite (Native RIGHT +1 facing!)
        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        int gx = (f % clip.columns) * clip.frameWidth;
        int gy = (f / clip.columns) * clip.frameHeight;
        srcR.set(gx, gy, gx + clip.frameWidth, gy + clip.frameHeight);
        c.save();
        c.translate(bx, by);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, drawW - ax, drawH - ay);
        FrameRegions.draw(c, clip, f, srcR, dstR, hdPaint);
        c.restore();

        // 3. Guard / Weakened / Telegraph / Ultimate HD Sprite Overlays (zero raw drawCircle)
        if (state == NativeExpansion.AI_GUARD) {
            if (auraSheet != null) {
                int cellW = auraSheet.getWidth() / 3;
                int cellH = auraSheet.getHeight();
                float pulse = (float) Math.sin(nowMs * 0.014) * 4.0f;
                float r = 64f + pulse;
                srcR.set(cellW, 0, cellW * 2, cellH);
                fxPaint.setAlpha(228);
                c.save();
                c.translate(bx, by - 58f);
                c.rotate(-((nowMs * 0.04f) % 360f));
                dstR.set(-r, -r, r, r);
                c.drawBitmap(auraSheet, srcR, dstR, fxPaint);
                c.restore();
                fxPaint.setAlpha(255);
            }
        } else if (state == NativeExpansion.AI_WEAKENED) {
            eyePaint.setStyle(Paint.Style.FILL);
            eyePaint.setTextAlign(Paint.Align.CENTER);
            eyePaint.setTextSize(7.4f);
            eyePaint.setColor(0xFFFDE047);
            c.drawText("SUY YẾU!", bx, by - drawH - 6f, eyePaint);
        } else if (state == NativeExpansion.AI_ULT_CHARGE || state == NativeExpansion.AI_ULT_BLAST) {
            float pulse = 0.55f + 0.45f * (float) Math.sin(nowMs * 0.025);
            if (auraSheet != null) {
                int cellW = auraSheet.getWidth() / 3;
                int cellH = auraSheet.getHeight();
                float r = 74f + pulse * 12f;
                srcR.set(cellW * 2, 0, cellW * 3, cellH);
                fxPaint.setAlpha((int) (185 + pulse * 65));
                c.save();
                c.translate(bx, by - 58f);
                c.rotate((nowMs * 0.12f) % 360f);
                dstR.set(-r, -r, r, r);
                c.drawBitmap(auraSheet, srcR, dstR, fxPaint);
                c.restore();
                fxPaint.setAlpha(255);
            }
            eyePaint.setStyle(Paint.Style.FILL);
            eyePaint.setTextAlign(Paint.Align.CENTER);
            eyePaint.setTextSize(7.4f);
            eyePaint.setColor(0xFFFFE4E6);
            c.drawText("TẤT SÁT PHONG ẤN!", bx, by - drawH - 8f, eyePaint);
        }
    }
}
