package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Dynamic 5-Zone Weather System + Terrain-Skill Visual Reactions (v0.7 Dot 3.5B4B).
 * - Strictly visual: zero effect on physics, damage, hitboxes, or AI.
 * - Zero per-frame heap allocations (pre-allocated particle & reaction pools).
 * - Smooth cross-zone transitions & strict camera culling.
 */
public final class WeatherSystem {
    public static final int REACT_STEAM          = 0; // Fire Dragon near water
    public static final int REACT_WATER_ELECTRIC = 1; // Lightning on stream
    public static final int REACT_DEBRIS_ROCK    = 2; // Combo 3 / Boss land on rock/dirt
    public static final int REACT_WATER_SPLASH   = 3; // Dash / jump splash in stream
    public static final int REACT_DEBRIS_WOOD    = 4; // Combo 3 on wooden bridge

    private static final int MAX_WEATHER = 48;
    private static final int MAX_REACT   = 20;

    // Pre-allocated weather particle SoA (zero GC)
    private final float[] wx = new float[MAX_WEATHER];
    private final float[] wy = new float[MAX_WEATHER];
    private final float[] wvx = new float[MAX_WEATHER];
    private final float[] wvy = new float[MAX_WEATHER];
    private final float[] wAge = new float[MAX_WEATHER];
    private final float[] wMax = new float[MAX_WEATHER];
    private final float[] wPhase = new float[MAX_WEATHER];
    private final int[] wKind = new int[MAX_WEATHER]; // 0=maple, 1=rain, 2=firefly, 3=talisman, 4=ember, 5=purified, 6=mist_drop
    private final boolean[] wAlive = new boolean[MAX_WEATHER];

    // Pre-allocated terrain-skill reaction pool
    private final float[] rx = new float[MAX_REACT];
    private final float[] ry = new float[MAX_REACT];
    private final float[] rAge = new float[MAX_REACT];
    private final float[] rMax = new float[MAX_REACT];
    private final int[] rKind = new int[MAX_REACT];
    private final int[] rFacing = new int[MAX_REACT];
    private final boolean[] rAlive = new boolean[MAX_REACT];

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint sprPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();

    private float spawnAccum = 0f;
    private float rainBurstClock = 0f;
    private float windGustClock = 0f;
    private int rng = 0x5B4B1337;

    public WeatherSystem() {
        sprPaint.setDither(true);
    }

    private float rand01() {
        rng ^= (rng << 13);
        rng ^= (rng >>> 17);
        rng ^= (rng << 5);
        return (rng & 0x7FFFFFFF) / 2147483647f;
    }

    public void clear() {
        for (int i = 0; i < MAX_WEATHER; i++) wAlive[i] = false;
        for (int i = 0; i < MAX_REACT; i++) rAlive[i] = false;
        spawnAccum = 0f;
    }

    public void spawnTerrainReaction(int reactKind, float x, float y, int facing) {
        for (int i = 0; i < MAX_REACT; i++) {
            if (!rAlive[i]) {
                rAlive[i] = true;
                rx[i] = x;
                ry[i] = y;
                rAge[i] = 0f;
                rMax[i] = (reactKind == REACT_STEAM) ? 0.48f : (reactKind == REACT_WATER_ELECTRIC ? 0.36f : 0.38f);
                rKind[i] = reactKind;
                rFacing[i] = facing >= 0 ? 1 : -1;
                return;
            }
        }
    }

    /** Visual-only radial gust when Boss lands or Hero triggers Ultimate. */
    public void pushParticlesFrom(float cx, float cy, float radius, float force) {
        float r2 = radius * radius;
        for (int i = 0; i < MAX_WEATHER; i++) {
            if (!wAlive[i]) continue;
            float dx = wx[i] - cx;
            float dy = wy[i] - cy;
            float d2 = dx * dx + dy * dy;
            if (d2 > 4f && d2 < r2) {
                float d = (float) Math.sqrt(d2);
                float f = (1f - d / radius) * force;
                wvx[i] += (dx / d) * f;
                wvy[i] += (dy / d) * f - 18f;
            }
        }
    }

    public void update(float dt, int camX, int viewW, int zoneId, int bossPhase,
                       boolean bossDead, boolean weatherEnabled, int decorQuality) {
        // Always update active terrain reactions (even if ambient weather is toggled off)
        for (int i = 0; i < MAX_REACT; i++) {
            if (!rAlive[i]) continue;
            rAge[i] += dt;
            if (rAge[i] >= rMax[i]) rAlive[i] = false;
        }

        if (!weatherEnabled) {
            for (int i = 0; i < MAX_WEATHER; i++) wAlive[i] = false;
            return;
        }

        rainBurstClock += dt;
        windGustClock += dt;
        float windGust = (float) Math.sin(windGustClock * 0.9f) * 14f
                + ((Math.sin(windGustClock * 0.28f) > 0.72f) ? -34f : 0f);

        int cap = (decorQuality <= EnvironmentRenderer.QUALITY_LOW) ? 14
                : (decorQuality == EnvironmentRenderer.QUALITY_MED ? 28 : MAX_WEATHER);

        int aliveCount = 0;
        for (int i = 0; i < MAX_WEATHER; i++) {
            if (!wAlive[i]) continue;
            wAge[i] += dt;
            if (wAge[i] >= wMax[i] || wx[i] < camX - 80f || wx[i] > camX + viewW + 80f || wy[i] > 236f || wy[i] < -40f) {
                wAlive[i] = false;
                continue;
            }
            aliveCount++;
            wPhase[i] += dt * 3.8f;
            int k = wKind[i];
            if (k == 0 || k == 3) { // Maple leaf or talisman flutter
                wx[i] += (wvx[i] + windGust * 0.55f + (float) Math.sin(wPhase[i]) * 14f) * dt;
                wy[i] += wvy[i] * dt;
            } else if (k == 1) { // Drizzle rain
                wx[i] += wvx[i] * dt;
                wy[i] += wvy[i] * dt;
            } else if (k == 2 || k == 5) { // Firefly / purified mote
                wx[i] += (wvx[i] + (float) Math.cos(wPhase[i]) * 10f) * dt;
                wy[i] += (wvy[i] + (float) Math.sin(wPhase[i] * 1.3f) * 7f) * dt;
            } else { // Ash / ember / mist droplet
                wx[i] += (wvx[i] + windGust * 0.35f) * dt;
                wy[i] += wvy[i] * dt;
            }
        }

        // Spawn rate scaled by quality
        float rate = (decorQuality <= 0) ? 7f : (decorQuality == 1 ? 15f : 26f);
        if (zoneId == 5 && bossPhase >= 3 && !bossDead) rate *= 1.35f;
        spawnAccum += dt * rate;
        while (spawnAccum >= 1f && aliveCount < cap) {
            spawnAccum -= 1f;
            if (spawnZoneParticle(camX, viewW, zoneId, bossPhase, bossDead)) {
                aliveCount++;
            } else {
                break;
            }
        }
    }

    private boolean spawnZoneParticle(int camX, int viewW, int zoneId, int bossPhase, boolean bossDead) {
        int slot = -1;
        for (int i = 0; i < MAX_WEATHER; i++) {
            if (!wAlive[i]) { slot = i; break; }
        }
        if (slot < 0) return false;

        float sx = camX - 16f + rand01() * (viewW + 48f);
        float sy = -8f;
        int kind = 0;
        float vx = -14f, vy = 22f, life = 4.2f;

        if (zoneId == 1) { // Cổng Rừng: crimson maple leaves & light dust
            kind = (rand01() < 0.78f) ? 0 : 2;
            sy = (kind == 0) ? -8f : (70f + rand01() * 110f);
            vx = (kind == 0) ? (-18f - rand01() * 16f) : (rand01() * 12f - 6f);
            vy = (kind == 0) ? (18f + rand01() * 14f) : (-6f - rand01() * 6f);
            life = 4.5f;
        } else if (zoneId == 2) { // Con Đường Lãng Quên: periodic drizzle + emerald fireflies + branch drops
            boolean raining = Math.sin(rainBurstClock * 0.25f) > -0.25f;
            if (raining && rand01() < 0.65f) {
                kind = 1; // Drizzle streak
                sy = -6f;
                vx = -32f;
                vy = 185f + rand01() * 45f;
                life = 1.4f;
            } else {
                kind = 2; // Emerald firefly
                sy = 82f + rand01() * 105f;
                vx = rand01() * 14f - 7f;
                vy = -5f - rand01() * 8f;
                life = 3.8f;
            }
        } else if (zoneId == 3) { // Suối Linh Hồn: cyan fireflies + waterfall mist spray
            kind = (rand01() < 0.55f) ? 2 : 6;
            sy = (kind == 2) ? (64f + rand01() * 124f) : (155f + rand01() * 48f);
            vx = (kind == 2) ? (rand01() * 16f - 8f) : (-10f - rand01() * 18f);
            vy = (kind == 2) ? (-8f - rand01() * 8f) : (-14f - rand01() * 12f);
            life = 3.4f;
        } else if (zoneId == 4) { // Phế Tích Cổ Đại: fluttering paper talismans + violet wisps
            kind = (rand01() < 0.45f) ? 3 : 2;
            sy = (kind == 3) ? -8f : (78f + rand01() * 112f);
            vx = (kind == 3) ? (-22f - rand01() * 14f) : (rand01() * 12f - 6f);
            vy = (kind == 3) ? (20f + rand01() * 12f) : (-7f - rand01() * 7f);
            life = 4.2f;
        } else { // Zone 5: Boss Arena (P1/P2/P3/Victory)
            if (bossDead) {
                kind = 5; // Purified white-gold spirit motes rising gently
                sy = 160f + rand01() * 52f;
                vx = rand01() * 14f - 7f;
                vy = -18f - rand01() * 14f;
                life = 4.2f;
            } else {
                kind = 4; // Red embers / ash rain
                boolean ashRain = (bossPhase >= 3 && rand01() < 0.55f);
                sy = ashRain ? -8f : (165f + rand01() * 44f);
                vx = (bossPhase >= 3 ? -38f : (bossPhase == 2 ? -22f : -10f)) - rand01() * 14f;
                vy = ashRain ? (44f + rand01() * 28f) : (-22f - rand01() * 24f);
                life = 3.2f;
            }
        }

        wAlive[slot] = true;
        wx[slot] = sx;
        wy[slot] = sy;
        wvx[slot] = vx;
        wvy[slot] = vy;
        wAge[slot] = 0f;
        wMax[slot] = life;
        wPhase[slot] = rand01() * 6.28f;
        wKind[slot] = kind;
        return true;
    }

    /** Draw world-space weather particles & terrain-skill reactions (strictly culled). */
    public void renderWorld(Canvas c, VfxRegistry vfx, int camX, int viewW,
                            int zoneId, boolean chestOpen, int chestX, int chestY,
                            boolean weatherEnabled, int decorQuality, long nowMs) {
        Bitmap sheet = (vfx != null && vfx.weatherEnvHd != null && !vfx.weatherEnvHd.isRecycled()) ? vfx.weatherEnvHd : null;
        Bitmap bossSheet = (vfx != null && vfx.bossAuraUltHd != null && !vfx.bossAuraUltHd.isRecycled()) ? vfx.bossAuraUltHd : null;

        // Zone 4 unopened chest soft spirit glow (disappears when chestOpen == true)
        if (zoneId == 4 && !chestOpen && chestX >= camX - 40 && chestX <= camX + viewW + 40) {
            float pulse = (float) Math.sin(nowMs * 0.006) * 3f;
            p.setColor(0x2ea78bfa);
            c.drawCircle(chestX, chestY - 14f, 20f + pulse, p);
        }

        // Terrain-skill visual reactions (Row 1 of vfx_weather_env_hd.png: 4 cells of 64x64)
        for (int i = 0; i < MAX_REACT; i++) {
            if (!rAlive[i]) continue;
            if (rx[i] < camX - 60f || rx[i] > camX + viewW + 60f) continue;
            float t = Math.min(1f, rAge[i] / Math.max(0.05f, rMax[i]));
            int alpha = (int) ((1f - t) * 235f);
            if (alpha <= 8) continue;

            int cellCol = (rKind[i] == REACT_DEBRIS_WOOD) ? 2 : Math.min(3, rKind[i]);
            float sz = (rKind[i] == REACT_WATER_ELECTRIC ? 44f : 34f) * (0.78f + t * 0.45f);
            if (sheet != null) {
                srcR.set(cellCol * 64, 64, (cellCol + 1) * 64, 128);
                sprPaint.setAlpha(alpha);
                c.save();
                c.translate(rx[i], ry[i] - sz * 0.36f);
                if (rFacing[i] < 0) c.scale(-1f, 1f);
                dstR.set(-sz * 0.5f, -sz * 0.5f, sz * 0.5f, sz * 0.5f);
                c.drawBitmap(sheet, srcR, dstR, sprPaint);
                c.restore();
                sprPaint.setAlpha(255);
            }
        }

        if (!weatherEnabled) return;

        // Ambient weather particles
        for (int i = 0; i < MAX_WEATHER; i++) {
            if (!wAlive[i]) continue;
            float x = wx[i], y = wy[i];
            if (x < camX - 24f || x > camX + viewW + 24f) continue;
            float t = wAge[i] / Math.max(0.1f, wMax[i]);
            float fade = (t < 0.15f) ? (t / 0.15f) : ((t > 0.78f) ? ((1f - t) / 0.22f) : 1f);
            int a = (int) (Math.max(0f, Math.min(1f, fade)) * 225f);
            if (a <= 8) continue;

            int k = wKind[i];
            if (k == 1) { // Zone 2 drizzle streak + tiny ground splash
                p.setColor((Math.min(165, a) << 24) | 0x00a5f3fc);
                p.setStrokeWidth(1.0f);
                c.drawLine(x, y, x - 3.5f, y + 11f, p);
                if (y > 192f && decorQuality > 0) {
                    p.setColor((Math.min(120, a) << 24) | 0x00cffafe);
                    c.drawOval(x - 3f, 204f, x + 3f, 206.5f, p);
                }
            } else if (k == 6) { // Zone 3 waterfall mist spray
                p.setColor((Math.min(110, a) << 24) | 0x00bae6fd);
                c.drawCircle(x, y, 2.2f + (i % 2), p);
            } else if (k == 5 && bossSheet != null) { // Zone 5 post-victory purified motes
                srcR.set(3 * 128, 2 * 128, 4 * 128, 3 * 128);
                sprPaint.setAlpha(a);
                dstR.set(x - 10f, y - 10f, x + 10f, y + 10f);
                c.drawBitmap(bossSheet, srcR, dstR, sprPaint);
                sprPaint.setAlpha(255);
            } else if (sheet != null) {
                int col = (k == 0) ? 0 : (k == 3 ? 1 : (k == 2 ? 2 : 3));
                float sz = (k == 0) ? 14f : (k == 3 ? 13f : (k == 2 ? 11f : 12f));
                srcR.set(col * 64, 0, (col + 1) * 64, 64);
                sprPaint.setAlpha(a);
                dstR.set(x - sz * 0.5f, y - sz * 0.5f, x + sz * 0.5f, y + sz * 0.5f);
                c.drawBitmap(sheet, srcR, dstR, sprPaint);
                sprPaint.setAlpha(255);
            }
        }
    }
}
