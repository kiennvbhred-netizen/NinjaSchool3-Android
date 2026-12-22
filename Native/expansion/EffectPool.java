package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Fixed-size, zero-allocation Object Pool for visual effects (v0.7 Dot 3.5B4A optimized):
 * - Quality-scaled caps for particles & afterimages (Low/Med/High) to protect 60 FPS target.
 * - Preserves Codex B2_ANDROID.md multi-row/col afterimage indexing & recycled-bitmap checks.
 * - Pooled homing Lifesteal Orbs (only spawned when Awakening actually heals HP).
 * - Pooled floating Higanbana petals for Huyet Nguyet Tram finale.
 */
public final class EffectPool {
    private static final int MAX_PARTICLES = 72;
    private static final int MAX_AFTERIMAGES = 14;
    private static final int MAX_SPRITE_FX = 12;
    private static final int MAX_LIFESTEAL_ORBS = 10;
    private static final int MAX_PETALS = 16;

    // Pooled simple particles (dust, rocks, splashes, embers, leaves)
    private final float[] px = new float[MAX_PARTICLES];
    private final float[] py = new float[MAX_PARTICLES];
    private final float[] pvx = new float[MAX_PARTICLES];
    private final float[] pvy = new float[MAX_PARTICLES];
    private final float[] plife = new float[MAX_PARTICLES];
    private final float[] pmax = new float[MAX_PARTICLES];
    private final float[] psize = new float[MAX_PARTICLES];
    private final int[] pcol = new int[MAX_PARTICLES];
    private final boolean[] pgrav = new boolean[MAX_PARTICLES];
    private int pCursor = 0;

    // Pooled motion afterimages (Codex B2_ANDROID.md multi-row/col safe)
    private final Bitmap[] aiBmp = new Bitmap[MAX_AFTERIMAGES];
    private final int[] aiSy = new int[MAX_AFTERIMAGES];
    private final int[] aiSx = new int[MAX_AFTERIMAGES];
    private final int[] aiSw = new int[MAX_AFTERIMAGES];
    private final int[] aiSh = new int[MAX_AFTERIMAGES];
    private final float[] aiX = new float[MAX_AFTERIMAGES];
    private final float[] aiY = new float[MAX_AFTERIMAGES];
    private final float[] aiW = new float[MAX_AFTERIMAGES];
    private final float[] aiH = new float[MAX_AFTERIMAGES];
    private final boolean[] aiFlip = new boolean[MAX_AFTERIMAGES];
    private final float[] aiLife = new float[MAX_AFTERIMAGES];
    private int aiCursor = 0;

    // Pooled animated sprite effects
    private final Bitmap[] fxBmp = new Bitmap[MAX_SPRITE_FX];
    private final int[] fxFrames = new int[MAX_SPRITE_FX];
    private final int[] fxFw = new int[MAX_SPRITE_FX];
    private final int[] fxFh = new int[MAX_SPRITE_FX];
    private final float[] fxX = new float[MAX_SPRITE_FX];
    private final float[] fxY = new float[MAX_SPRITE_FX];
    private final float[] fxScale = new float[MAX_SPRITE_FX];
    private final boolean[] fxFlip = new boolean[MAX_SPRITE_FX];
    private final float[] fxAge = new float[MAX_SPRITE_FX];
    private final float[] fxDur = new float[MAX_SPRITE_FX];
    private int fxCursor = 0;

    // Pooled Awakening Lifesteal Orbs flying from enemy to Hero
    private final float[] loX = new float[MAX_LIFESTEAL_ORBS];
    private final float[] loY = new float[MAX_LIFESTEAL_ORBS];
    private final float[] loVx = new float[MAX_LIFESTEAL_ORBS];
    private final float[] loVy = new float[MAX_LIFESTEAL_ORBS];
    private final float[] loLife = new float[MAX_LIFESTEAL_ORBS];
    private int loCursor = 0;

    // Pooled Higanbana petals for Ultimate finale
    private final float[] ptX = new float[MAX_PETALS];
    private final float[] ptY = new float[MAX_PETALS];
    private final float[] ptVx = new float[MAX_PETALS];
    private final float[] ptVy = new float[MAX_PETALS];
    private final float[] ptLife = new float[MAX_PETALS];
    private int ptCursor = 0;

    private int qualityTier = EnvironmentRenderer.QUALITY_MED;
    private float targetHeroX = 0f;
    private float targetHeroY = 0f;

    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final Paint paint = new Paint();
    private final Paint alphaPaint = new Paint();

    public EffectPool() {
        paint.setFilterBitmap(false);
        alphaPaint.setFilterBitmap(false);
    }

    public void setQualityTier(int q) {
        this.qualityTier = Math.max(0, Math.min(2, q));
    }

    public void setHeroTarget(float hx, float hy) {
        this.targetHeroX = hx;
        this.targetHeroY = hy - 18f;
    }

    private int activeParticleBudget() {
        if (qualityTier == EnvironmentRenderer.QUALITY_LOW) return 24;
        if (qualityTier == EnvironmentRenderer.QUALITY_MED) return 48;
        return MAX_PARTICLES;
    }

    private int activeAfterimageBudget() {
        if (qualityTier == EnvironmentRenderer.QUALITY_LOW) return 5;
        if (qualityTier == EnvironmentRenderer.QUALITY_MED) return 10;
        return MAX_AFTERIMAGES;
    }

    public void clear() {
        for (int i = 0; i < MAX_PARTICLES; i++) plife[i] = 0f;
        for (int i = 0; i < MAX_AFTERIMAGES; i++) { aiLife[i] = 0f; aiBmp[i] = null; }
        for (int i = 0; i < MAX_SPRITE_FX; i++) { fxAge[i] = 99f; fxBmp[i] = null; }
        for (int i = 0; i < MAX_LIFESTEAL_ORBS; i++) loLife[i] = 0f;
        for (int i = 0; i < MAX_PETALS; i++) ptLife[i] = 0f;
    }

    public void spawnDust(float x, float y, float vx, int col, float sz, boolean gravity) {
        int cap = activeParticleBudget();
        int i = pCursor % cap;
        pCursor = (pCursor + 1) % cap;
        px[i] = x; py[i] = y;
        pvx[i] = vx; pvy[i] = gravity ? -32f : -12f;
        plife[i] = 0.34f; pmax[i] = 0.34f;
        psize[i] = sz; pcol[i] = col; pgrav[i] = gravity;
    }

    public void spawnLifestealOrb(float startX, float startY) {
        int i = loCursor;
        loCursor = (loCursor + 1) % MAX_LIFESTEAL_ORBS;
        loX[i] = startX;
        loY[i] = startY;
        loVx[i] = (i % 2 == 0 ? 1f : -1f) * 28f;
        loVy[i] = -52f - (i % 3) * 14f;
        loLife[i] = 0.48f;
    }

    public void spawnHiganbanaBurst(float cx, float cy) {
        int count = qualityTier == EnvironmentRenderer.QUALITY_LOW ? 4
                : (qualityTier == EnvironmentRenderer.QUALITY_MED ? 8 : 14);
        for (int k = 0; k < count; k++) {
            int i = ptCursor;
            ptCursor = (ptCursor + 1) % MAX_PETALS;
            float angle = (k / (float) count) * 6.28318f;
            ptX[i] = cx + (float) Math.cos(angle) * 12f;
            ptY[i] = cy - 12f + (float) Math.sin(angle) * 10f;
            ptVx[i] = (float) Math.cos(angle) * (28f + (k % 3) * 14f);
            ptVy[i] = -36f - (k % 4) * 10f;
            ptLife[i] = 0.72f + (k % 3) * 0.14f;
        }
    }

    public void spawnAfterimage(Bitmap sheet, int frameIdx, int fw, int fh,
                                float worldLeft, float worldTop, float drawW, float drawH, boolean flip) {
        if (sheet == null || sheet.isRecycled() || fw <= 0 || fh <= 0 || frameIdx < 0) return;
        int cols = sheet.getWidth() / fw;
        if (cols == 0 || frameIdx / cols >= sheet.getHeight() / fh) return;
        int cap = activeAfterimageBudget();
        int i = aiCursor % cap;
        aiCursor = (aiCursor + 1) % cap;
        aiBmp[i] = sheet;
        aiSx[i] = (frameIdx % cols) * fw;
        aiSy[i] = (frameIdx / cols) * fh;
        aiSw[i] = fw;
        aiSh[i] = fh;
        aiX[i] = worldLeft;
        aiY[i] = worldTop;
        aiW[i] = drawW;
        aiH[i] = drawH;
        aiFlip[i] = flip;
        aiLife[i] = 0.22f;
    }

    public void spawnSpriteFx(Bitmap sheet, int frames, int fw, int fh,
                              float cx, float cy, float scale, boolean flip, float duration) {
        if (sheet == null || sheet.isRecycled()) return;
        int i = fxCursor;
        fxCursor = (fxCursor + 1) % MAX_SPRITE_FX;
        fxBmp[i] = sheet;
        fxFrames[i] = Math.max(1, frames);
        fxFw[i] = fw;
        fxFh[i] = fh;
        fxX[i] = cx;
        fxY[i] = cy;
        fxScale[i] = scale;
        fxFlip[i] = flip;
        fxAge[i] = 0f;
        fxDur[i] = Math.max(0.08f, duration);
    }

    public void update(float dt) {
        for (int i = 0; i < MAX_PARTICLES; i++) {
            if (plife[i] <= 0f) continue;
            plife[i] -= dt;
            px[i] += pvx[i] * dt;
            py[i] += pvy[i] * dt;
            if (pgrav[i]) pvy[i] += 180f * dt;
        }
        for (int i = 0; i < MAX_AFTERIMAGES; i++) {
            if (aiLife[i] > 0f) aiLife[i] -= dt;
        }
        for (int i = 0; i < MAX_SPRITE_FX; i++) {
            if (fxBmp[i] != null && fxAge[i] < fxDur[i]) fxAge[i] += dt;
        }
        for (int i = 0; i < MAX_LIFESTEAL_ORBS; i++) {
            if (loLife[i] <= 0f) continue;
            loLife[i] -= dt;
            float dx = targetHeroX - loX[i];
            float dy = targetHeroY - loY[i];
            float pull = 12f * dt;
            loVx[i] += dx * pull;
            loVy[i] += dy * pull;
            loVx[i] *= 0.88f;
            loVy[i] *= 0.88f;
            loX[i] += loVx[i] * dt + dx * (4.2f * dt);
            loY[i] += loVy[i] * dt + dy * (4.2f * dt);
            if (dx * dx + dy * dy < 36f) loLife[i] = 0f;
        }
        for (int i = 0; i < MAX_PETALS; i++) {
            if (ptLife[i] <= 0f) continue;
            ptLife[i] -= dt;
            ptX[i] += ptVx[i] * dt;
            ptY[i] += ptVy[i] * dt;
            ptVx[i] *= 0.96f;
            ptVy[i] += 48f * dt;
        }
    }

    public void drawGroundShadow(Canvas c, float cx, float groundY, float rx, float ry) {
        paint.setColor(0x6606040c);
        dstR.set(cx - rx, groundY - ry, cx + rx, groundY + ry);
        c.drawOval(dstR, paint);
    }

    public void renderAfterimages(Canvas c, int camX, int viewW) {
        for (int i = 0; i < MAX_AFTERIMAGES; i++) {
            if (aiLife[i] <= 0f || aiBmp[i] == null || aiBmp[i].isRecycled()) continue;
            if (aiX[i] + aiW[i] < camX - 32 || aiX[i] > camX + viewW + 32) continue;
            int a = Math.max(12, Math.min(130, (int) (aiLife[i] / 0.22f * 130f)));
            alphaPaint.setAlpha(a);
            srcR.set(aiSx[i], aiSy[i], aiSx[i] + aiSw[i], aiSy[i] + aiSh[i]);
            c.save();
            float cx = aiX[i] + aiW[i] * 0.5f;
            c.translate(cx, aiY[i]);
            if (aiFlip[i]) c.scale(-1f, 1f);
            dstR.set(-aiW[i] * 0.5f, 0f, aiW[i] * 0.5f, aiH[i]);
            c.drawBitmap(aiBmp[i], srcR, dstR, alphaPaint);
            c.restore();
        }
        alphaPaint.setAlpha(255);
    }

    public void renderForegroundFx(Canvas c, int camX, int viewW) {
        renderForegroundFx(c, null, camX, viewW);
    }

    public void renderForegroundFx(Canvas c, VfxRegistry vfx, int camX, int viewW) {
        for (int i = 0; i < MAX_PARTICLES; i++) {
            if (plife[i] <= 0f) continue;
            if (px[i] < camX - 16 || px[i] > camX + viewW + 16) continue;
            int a = Math.max(0, Math.min(255, (int) ((plife[i] / pmax[i]) * 220f)));
            paint.setColor((a << 24) | (pcol[i] & 0x00ffffff));
            c.drawRect(px[i], py[i], px[i] + psize[i], py[i] + psize[i], paint);
        }
        // Awakening Lifesteal Orbs
        Bitmap awBmp = (vfx != null && vfx.awakening != null && !vfx.awakening.isRecycled()) ? vfx.awakening : null;
        for (int i = 0; i < MAX_LIFESTEAL_ORBS; i++) {
            if (loLife[i] <= 0f) continue;
            if (loX[i] < camX - 24 || loX[i] > camX + viewW + 24) continue;
            if (awBmp != null) {
                srcR.set(256, 128, 384, 256); // Row 1 Col 2: Lifesteal Spirit Orb
                dstR.set(loX[i] - 9f, loY[i] - 9f, loX[i] + 9f, loY[i] + 9f);
                c.drawBitmap(awBmp, srcR, dstR, paint);
            } else {
                paint.setColor(0xFFFF385C);
                c.drawCircle(loX[i], loY[i], 3.2f, paint);
                paint.setColor(0xFFFFE4A0);
                c.drawCircle(loX[i], loY[i], 1.4f, paint);
            }
        }
        // Ultimate Higanbana Petals
        for (int i = 0; i < MAX_PETALS; i++) {
            if (ptLife[i] <= 0f) continue;
            if (ptX[i] < camX - 16 || ptX[i] > camX + viewW + 16) continue;
            int a = Math.max(30, Math.min(245, (int) (ptLife[i] * 280f)));
            paint.setColor((a << 24) | ((i % 2 == 0) ? 0x00F43F5E : 0x00FB7185));
            c.drawRect(ptX[i], ptY[i], ptX[i] + 3.4f, ptY[i] + 1.8f, paint);
        }
        for (int i = 0; i < MAX_SPRITE_FX; i++) {
            if (fxBmp[i] == null || fxBmp[i].isRecycled() || fxAge[i] >= fxDur[i]) continue;
            if (fxX[i] < camX - 48 || fxX[i] > camX + viewW + 48) continue;
            int f = Math.min(fxFrames[i] - 1, (int) ((fxAge[i] / fxDur[i]) * fxFrames[i]));
            srcR.set(f * fxFw[i], 0, (f + 1) * fxFw[i], fxFh[i]);
            float hw = fxFw[i] * fxScale[i] * 0.5f;
            float hh = fxFh[i] * fxScale[i] * 0.5f;
            c.save();
            c.translate(fxX[i], fxY[i]);
            if (fxFlip[i]) c.scale(-1f, 1f);
            dstR.set(-hw, -hh, hw, hh);
            c.drawBitmap(fxBmp[i], srcR, dstR, paint);
            c.restore();
        }
    }
}
