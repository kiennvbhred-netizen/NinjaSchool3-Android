package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;

/**
 * Full 5-Zone HD Environment Renderer for v0.7 Dot 3.5B3B – Huyet Nguyet HD Remastered.
 *
 * - Smooth cross-zone sky/parallax/terrain transitions across all 4200 units (Zones 1..5).
 * - Zone 3 fixes: 8-frame pure jade water, single dynamic moon-aligned reflection, 8-frame waterfall.
 * - Zone 5 Boss Arena: distinct visual states for Phase 1, Phase 2, Phase 3, and Post-Boss Defeated.
 * - Zero per-frame Java allocations, cached RGB_565 sky, strict camera culling, 3 graphics tiers.
 * - Preserves Codex B3A_ANDROID.md high-FPS water ripple threshold (> 0.1f).
 */
public final class EnvironmentRenderer {
    public static final int QUALITY_LOW = 0;
    public static final int QUALITY_MED = 1;
    public static final int QUALITY_HIGH = 2;

    public static final int WORLD_W = 4200;
    public static final int Z3_X0 = 1680;
    public static final int Z3_X1 = 2520;
    public static final int Z3_WATER_X0 = 1824;
    public static final int Z3_WATER_X1 = 2376;

    private static final int TRANSITION_HALF = 130;

    // Curated 8 distinct ancient trees distributed across Zones 1-4 (zero adjacent repeats!)
    // { worldX, groundY, treeIdx (0..7), drawW, drawH, flip }
    private static final int[][] WORLD_TREES = {
        // Zone 1: Autumn Crimson Maple Entrance (0..840)
        {   84, 194, 0, 114, 114, 0 }, // Gnarled Red Maple
        {  290, 194, 6, 116, 116, 1 }, // Wide Crimson Umbrella Maple behind Lao Moc Su
        {  452, 194, 4, 108, 108, 0 }, // Twisted Japanese Red Pine
        {  588, 194, 2, 104, 104, 1 }, // Cliffside Pine-Maple
        {  720, 194, 0, 112, 112, 1 }, // Gnarled Red Maple
        {  812, 194, 3, 108, 108, 0 }, // Hollow Cedar transitioning to Zone 2
        // Zone 2: Forgotten Dark Forest (840..1680)
        {  892, 194, 5, 116, 116, 0 }, // Dead Spirit Tree
        {  998, 170, 7, 112, 112, 0 }, // Twin-Trunk Glowing Cedar on plateau
        { 1128, 170, 3, 118, 118, 1 }, // Hollow Spirit Cedar on plateau
        { 1252, 170, 1, 114, 114, 0 }, // Weeping Spirit Willow on plateau
        { 1388, 194, 4, 116, 116, 1 }, // Towering Twisted Pine
        { 1510, 194, 5, 112, 112, 1 }, // Ancient Spirit Wisp Tree
        { 1632, 194, 7, 114, 114, 0 }, // Twin-Trunk Cedar leading into Zone 3
        // Zone 3: Suoi Linh Hon (1680..2520)
        { 1705, 194, 0, 114, 114, 0 },
        { 1782, 194, 1, 108, 108, 0 },
        { 1868, 192, 4,  94,  94, 0 },
        { 1948, 190, 7,  96,  96, 1 },
        { 2178, 192, 2,  98,  98, 0 },
        { 2290, 192, 5,  94,  94, 0 },
        { 2402, 194, 3, 106, 106, 0 },
        { 2486, 194, 6, 112, 112, 1 },
        // Zone 4: Ancient Ruins (2520..3360 — sparse dead/gnarled trees framing ruins)
        { 2556, 194, 5, 104, 104, 0 },
        { 2890, 182, 3, 100, 100, 1 },
        { 3228, 182, 5, 102, 102, 1 },
    };

    // Zone 1 Props (z1_props.png: 0=Torii, 1=Lantern, 2=BambooFence, 3=Shrine, 4=Steps, 5=ElderCamp, 6=Portal, 7=MapleBush)
    // { worldX, groundY, propIdx, drawW, drawH }
    private static final int[][] Z1_PROPS = {
        {   48, 194, 6, 60, 68 }, // Entry Spirit Portal (x=48)
        {  144, 194, 0, 86, 86 }, // Grand Crimson Torii Gate with Shimenawa & Shide
        {  202, 194, 4, 44, 34 }, // Stone Entry Steps
        {  268, 194, 1, 36, 46 }, // Glowing Stone Lantern
        {  342, 194, 5, 58, 42 }, // Lao Moc Su Tea Camp & Glowing Brazier
        {  410, 194, 2, 56, 44 }, // Bamboo Fence & Wooden Signpost
        {  472, 194, 7, 46, 38 }, // Crimson Maple Shrub Cluster
        {  546, 194, 3, 52, 52 }, // Mossy Roadside Shinto Shrine
        {  634, 194, 1, 36, 46 }, // Glowing Stone Lantern
        {  760, 194, 2, 54, 42 }, // Bamboo Fence & Signpost near Zone 2
        {  816, 194, 7, 44, 36 }, // Autumn Maple Bush
    };

    // Zone 2 Props (z2_props.png: 0=BrokenCart, 1=WarnSign, 2=GlowMushrooms, 3=RootArch, 4=SealedBoulder, 5=Ferns, 6=TealLantern, 7=Jizo)
    private static final int[][] Z2_PROPS = {
        {  896, 194, 0, 66, 48 }, // Broken Weathered Wooden Cart
        {  946, 194, 5, 38, 30 }, // Wild Forest Ferns
        { 1012, 170, 1, 42, 50 }, // Crooked Warning Signpost with Talismans
        { 1084, 170, 2, 36, 30 }, // Glowing Emerald & Amber Mushrooms
        { 1178, 170, 3, 76, 56 }, // Gnarled Arched Roots & Vines
        { 1280, 170, 4, 48, 44 }, // Cracked Boulder with Sacred Rope & Talismans
        { 1384, 194, 5, 42, 32 }, // Wild Ferns & Flowers
        { 1442, 194, 2, 36, 30 }, // Glowing Mushrooms
        { 1528, 194, 7, 36, 42 }, // Ancient Mossy Jizo Milepost
        { 1584, 194, 6, 38, 48 }, // Abandoned Teal-Flame Stone Lantern
        { 1648, 194, 5, 38, 30 }, // Forest Ferns approaching Zone 3
    };

    // Zone 3 Props (z3_props.png: 0=Lantern, 1=Komainu, 2=RunePillar, 3=Shrine, 4=SpiritLotus, 5=SpiderLilies, 6=Boulders, 7=Log)
    private static final int[][] Z3_PROPS = {
        { 1712, 193, 5, 34, 30 },
        { 1742, 193, 0, 38, 46 },
        { 1786, 193, 1, 36, 40 },
        { 1812, 195, 6, 36, 26 },
        { 1864, 206, 4, 34, 24 },
        { 1998, 131, 2, 34, 44 },
        { 2076, 131, 4, 28, 20 },
        { 2196, 206, 4, 36, 25 },
        { 2348, 206, 4, 32, 23 },
        { 2394, 195, 6, 38, 28 },
        { 2430, 193, 0, 38, 46 },
        { 2462, 193, 3, 44, 46 },
        { 2496, 193, 7, 42, 28 },
        { 2412, 193, 5, 30, 26 },
    };

    // Zone 4 Props (z4_props.png: 0=MainHall, 1=SealedStatue, 2=NinjaArch, 3=TalismanRope, 4=GhostLantern, 5=ShrineStele, 6=SecretCave, 7=ClosedChest)
    private static final int[][] Z4_PROPS = {
        { 2588, 194, 2, 74, 72 }, // Ancient Carved Ninja Stone Archway (entrance)
        { 2690, 182, 4, 36, 48 }, // Blue-Violet Ghost Lantern
        { 2750, 182, 1, 46, 52 }, // Sealed Guardian Deity Statue
        { 2846, 182, 0, 118, 92 }, // Ruined Multi-Tier Japanese Main Hall
        { 2946, 110, 6, 68, 56 }, // Secret Cave Entrance with Stalactites & Inner Glow (y=108!)
        { 3032, 182, 3, 62, 52 }, // Hanging Sealing Talismans on Rope
        { 3148, 182, 4, 36, 48 }, // Blue-Violet Ghost Lantern (hinting upward toward Secret Cave!)
        { 3198, 182, 1, 44, 50 }, // Sealed Guardian Statue
        { 3290, 194, 5, 44, 54 }, // HD Respawn Shrine Stele (matches Shrine x=3290!)
    };

    // Zone 5 Props (z5_props.png: 0=BloodAltar, 1=IntactPillar, 2=BrokenPillar, 3=Chains, 4=WolfStatue, 5=ScorchedLilies, 6=TeleportGate, 7=MagmaRock)
    // Special flag: propIdx 1 automatically upgrades to propIdx 2 (Shattered Blazing Pillar) when bossPhase >= 2 && !bossDead!
    private static final int[][] Z5_PROPS = {
        { 3416, 194, 5, 36, 30 }, // Scorched Crimson Spider Lilies
        { 3452, 194, 1, 44, 68 }, // Sealing Pillar Left Outer
        { 3516, 194, 4, 52, 56 }, // Ancient Wolf Deity Statue Left
        { 3578, 194, 3, 54, 42 }, // Iron Chains & Sealing Talismans
        { 3648, 194, 1, 42, 64 }, // Sealing Pillar Left Inner
        { 3780, 195, 0, 108, 62 }, // Grand Ancient Blood Altar (Huyet Dan) center arena
        { 3912, 194, 1, 42, 64 }, // Sealing Pillar Right Inner
        { 3978, 194, 3, 54, 42 }, // Iron Chains & Sealing Talismans
        { 4034, 194, 4, 52, 56 }, // Ancient Wolf Deity Statue Right
        { 4076, 194, 5, 36, 30 }, // Scorched Spider Lilies
        { 4120, 194, 6, 72, 74 }, // Return-to-Village Teleport Gate (x=4120)
    };

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint pxPaint = new Paint();
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();

    // Cached static sky backdrop (RGB_565 -> ~182 KB, zero per-frame gradient/star loop!)
    private Bitmap skyCache;
    private int skyCacheW = -1;
    private int skyCacheKey = -1;

    // Interactive water ripple ring buffer (zero allocation)
    private static final int MAX_RIPPLES = 12;
    private final float[] ripX = new float[MAX_RIPPLES];
    private final float[] ripY = new float[MAX_RIPPLES];
    private final float[] ripAge = new float[MAX_RIPPLES];
    private final float[] ripMax = new float[MAX_RIPPLES];
    private final boolean[] ripSplash = new boolean[MAX_RIPPLES];
    private int ripCursor = 0;

    private boolean prevInWater = false;
    private float prevHeroX = -1f;
    private float wadeRippleCd = 0f;

    public EnvironmentRenderer() {
        pxPaint.setFilterBitmap(false);
        pxPaint.setDither(false);
        bmpPaint.setDither(true);
        for (int i = 0; i < MAX_RIPPLES; i++) ripAge[i] = 99f;
    }

    public static String qualityLabel(int q) {
        if (q == QUALITY_LOW) return "Thấp";
        if (q == QUALITY_HIGH) return "Cao";
        return "TB";
    }

    public void release() {
        if (skyCache != null && !skyCache.isRecycled()) {
            skyCache.recycle();
        }
        skyCache = null;
        skyCacheW = -1;
        skyCacheKey = -1;
    }

    /**
     * Updates interactive Spirit Stream ripples (landing splash + high-FPS wading wake).
     * Preserves Codex B3A_ANDROID.md threshold (> 0.1f) and Low-quality reset.
     */
    public void updateWaterInteraction(float heroX, float heroY, float dt, int quality) {
        for (int i = 0; i < MAX_RIPPLES; i++) {
            if (ripAge[i] < ripMax[i]) ripAge[i] += dt;
        }
        if (quality == QUALITY_LOW) {
            prevInWater = false;
            prevHeroX = heroX;
            return;
        }
        if (wadeRippleCd > 0f) wadeRippleCd -= dt;

        boolean inWater = (heroX >= Z3_WATER_X0 && heroX <= Z3_WATER_X1 && heroY >= 200f);
        if (inWater && !prevInWater) {
            spawnRipple(heroX, 206f, 0.70f, true);
        } else if (inWater && wadeRippleCd <= 0f && Math.abs(heroX - prevHeroX) > 0.1f) {
            spawnRipple(heroX, 207f, 0.50f, false);
            wadeRippleCd = 0.13f;
        }
        prevInWater = inWater;
        prevHeroX = heroX;
    }

    private void spawnRipple(float x, float y, float maxAge, boolean splash) {
        int i = ripCursor;
        ripCursor = (ripCursor + 1) % MAX_RIPPLES;
        ripX[i] = x;
        ripY[i] = y;
        ripAge[i] = 0f;
        ripMax[i] = maxAge;
        ripSplash[i] = splash;
    }

    private static int lerpColor(int a, int b, float t) {
        if (t <= 0f) return a;
        if (t >= 1f) return b;
        int aa = (a >>> 24) & 0xff, ar = (a >>> 16) & 0xff, ag = (a >>> 8) & 0xff, ab = a & 0xff;
        int ba = (b >>> 24) & 0xff, br = (b >>> 16) & 0xff, bg = (b >>> 8) & 0xff, bb = b & 0xff;
        int ra = (int) (aa + (ba - aa) * t);
        int rr = (int) (ar + (br - ar) * t);
        int rg = (int) (ag + (bg - ag) * t);
        int rb = (int) (ab + (bb - ab) * t);
        return (ra << 24) | (rr << 16) | (rg << 8) | rb;
    }

    // Zero-allocation pre-baked sky palettes (v0.7 Dot 3.5B4B perf fix)
    private static final int[] PAL_Z1      = { 0xff0d0718, 0xff28112a, 0xff5a1e2e, 0x489a3412 };
    private static final int[] PAL_Z2      = { 0xff040812, 0xff0b1724, 0xff162934, 0x40115e59 };
    private static final int[] PAL_Z3      = { 0xff060612, 0xff160d28, 0xff2b1630, 0x44145369 };
    private static final int[] PAL_Z4      = { 0xff090616, 0xff1c1030, 0xff361842, 0x464c1d95 };
    private static final int[] PAL_Z5_DEAD = { 0xff090918, 0xff1b1834, 0xff33264a, 0x401e40af };
    private static final int[] PAL_Z5_P3   = { 0xff12020c, 0xff3b061d, 0xff6b0d2c, 0x66be123c };
    private static final int[] PAL_Z5_P2   = { 0xff0e030c, 0xff2d071a, 0xff540d22, 0x589f1239 };
    private static final int[] PAL_Z5_P1   = { 0xff09040e, 0xff1e081c, 0xff420d20, 0x4c881337 };

    private static int[] zoneSkyPalette(int z, int bossPhase, boolean bossDead, boolean surge) {
        if (z == 1) return PAL_Z1;
        if (z == 2) return PAL_Z2;
        if (z == 3) return PAL_Z3;
        if (z == 4) return PAL_Z4;
        if (bossDead) return PAL_Z5_DEAD;
        if (surge || bossPhase >= 3) return PAL_Z5_P3;
        if (bossPhase == 2) return PAL_Z5_P2;
        return PAL_Z5_P1;
    }

    private void ensureSkyCache(int w, int camX, int bossPhase, boolean bossDead, boolean bloodMoonSurge) {
        int centerX = camX + w / 2;
        int z = EnvironmentAssets.zoneAtX(centerX);
        // Quantize transition blend into 5 smooth steps so cache rebuilds rarely & smoothly
        int step = 0;
        int nextZ = z;
        int boundary = z * 840;
        if (z < 5 && centerX > boundary - TRANSITION_HALF) {
            float t = (centerX - (boundary - TRANSITION_HALF)) / (float) (TRANSITION_HALF * 2);
            step = Math.max(0, Math.min(4, (int) (t * 4.99f)));
            nextZ = z + 1;
        } else if (z > 1 && centerX < (z - 1) * 840 + TRANSITION_HALF) {
            int prevB = (z - 1) * 840;
            float t = (prevB + TRANSITION_HALF - centerX) / (float) (TRANSITION_HALF * 2);
            step = Math.max(0, Math.min(4, (int) (t * 4.99f)));
            nextZ = z - 1;
        }

        int key = (z << 12) | (nextZ << 8) | (step << 5) | ((bossPhase & 3) << 2)
                | (bossDead ? 2 : 0) | (bloodMoonSurge ? 1 : 0);
        if (skyCache != null && !skyCache.isRecycled() && skyCacheW == w && skyCacheKey == key) {
            return;
        }
        int cw = Math.max(1, w);
        if (skyCache == null || skyCache.isRecycled() || skyCache.getWidth() != cw) {
            if (skyCache != null && !skyCache.isRecycled()) skyCache.recycle();
            skyCache = Bitmap.createBitmap(cw, 214, Bitmap.Config.RGB_565);
        }
        Canvas sc = new Canvas(skyCache);

        int[] pA = zoneSkyPalette(z, bossPhase, bossDead, bloodMoonSurge);
        int[] pB = (nextZ != z) ? zoneSkyPalette(nextZ, bossPhase, bossDead, bloodMoonSurge) : pA;
        float blend = step * 0.25f;
        int cTop = lerpColor(pA[0], pB[0], blend);
        int cMid = lerpColor(pA[1], pB[1], blend);
        int cBot = lerpColor(pA[2], pB[2], blend);
        int hCol = lerpColor(pA[3], pB[3], blend);

        Paint sp = new Paint(Paint.ANTI_ALIAS_FLAG);
        sp.setShader(new LinearGradient(0, 0, 0, 214,
                new int[]{cTop, cMid, cBot},
                new float[]{0f, 0.54f, 1f}, Shader.TileMode.CLAMP));
        sc.drawRect(0, 0, cw, 214, sp);
        sp.setShader(null);

        for (int i = 0; i < 48; i++) {
            int sx = Math.floorMod(i * 97 + 19, cw);
            int sy = 6 + ((i * 37 + 11) % 96);
            int col = (i % 5 == 0) ? 0xffffd2dc : ((i % 3 == 0) ? 0xffbae6fd : 0xffe2e8f0);
            sp.setColor(col);
            float sz = (i % 6 == 0) ? 1.6f : 1.0f;
            sc.drawRect(sx, sy, sx + sz, sy + sz, sp);
        }

        sp.setShader(new LinearGradient(0, 128, 0, 214, 0x00000000, hCol, Shader.TileMode.CLAMP));
        sc.drawRect(0, 128, cw, 214, sp);
        sp.setShader(null);

        skyCacheW = cw;
        skyCacheKey = key;
    }

    /**
     * Computes consistent Blood Moon screen X so sky Moon and Spirit Stream water reflection match 1-to-1!
     */
    public static float computeMoonScreenX(int viewW, int camX, int zoneId) {
        if (zoneId == 5) {
            // Centered grandly behind the Blood Altar in Zone 5 Boss Arena!
            float cx = viewW * 0.52f - (camX - 3580) * 0.06f;
            return Math.max(72f, Math.min(viewW - 72f, cx));
        }
        float cx = viewW * 0.66f - (camX % 840) * 0.03f;
        return Math.max(68f, Math.min(viewW - 64f, cx));
    }

    /**
     * Layer 1-4: Cached HD Sky, Detailed Blood Moon (scales up in Zone 5 & Phase 3!),
     * Drifting Pixel-Art Clouds, Smoothly Cross-Faded Zone Mountains & Layered Forest.
     */
    public void drawSkyAndParallax(Canvas c, EnvironmentAssets env, PixelArtAtlas legacyAtlas,
                                   int w, int camX, long now, boolean hd,
                                   int zoneId, int bossPhase, boolean bossDead,
                                   boolean bloodMoonSurge, int quality) {
        ensureSkyCache(w, camX, bossPhase, bossDead, bloodMoonSurge);
        if (skyCache != null && !skyCache.isRecycled()) {
            c.drawBitmap(skyCache, 0f, 0f, pxPaint);
        }

        if (hd && quality >= QUALITY_MED) {
            int twinkleCount = (quality == QUALITY_HIGH) ? 12 : 6;
            for (int i = 0; i < twinkleCount; i++) {
                int sx = Math.floorMod(i * 131 + 29 - (int) (camX * 0.015f), w);
                int sy = 10 + ((i * 43 + 7) % 78);
                int phase = (int) ((now / 220L + i * 5) % 8);
                if (phase < 4) {
                    p.setColor(phase == 0 ? 0xffffffff : 0x99ffd6e0);
                    c.drawRect(sx, sy, sx + 1.5f, sy + 1.5f, p);
                }
            }
        }

        // Blood Moon (giant blazing Blood Moon in Zone 5, softens after Boss defeated!)
        float moonCx = computeMoonScreenX(w, camX, zoneId);
        float moonCy = (zoneId == 5) ? 54f : 46f;
        boolean p3Blaze = (zoneId == 5 && bossPhase >= 3 && !bossDead) || bloodMoonSurge;
        if (hd && quality >= QUALITY_MED) {
            float pulse = p3Blaze ? (float) Math.sin(now * 0.005) * 4f : 0f;
            int outerCol = bossDead ? 0x1693c5fd : (p3Blaze ? 0x36e11d48 : 0x1ce11d48);
            p.setColor(outerCol);
            c.drawCircle(moonCx, moonCy, (zoneId == 5 ? 68f : 50f) + pulse, p);
            if (quality == QUALITY_HIGH) {
                p.setColor(bossDead ? 0x1ebae6fd : (p3Blaze ? 0x34fb7185 : 0x22fb7185));
                c.drawCircle(moonCx, moonCy, (zoneId == 5 ? 52f : 38f) + pulse * 0.6f, p);
            }
        }
        Bitmap moonBmp = (hd && env.skyMoon != null && !env.skyMoon.isRecycled()) ? env.skyMoon : legacyAtlas.bgMoon;
        if (moonBmp != null && !moonBmp.isRecycled()) {
            float r = (zoneId == 5) ? (p3Blaze ? 45f : 41f) : 31f;
            dstR.set(moonCx - r, moonCy - r, moonCx + r, moonCy + r);
            bmpPaint.setAlpha(bossDead ? 195 : 255);
            c.drawBitmap(moonBmp, null, dstR, bmpPaint);
            bmpPaint.setAlpha(255);
        }

        // Drifting HD Pixel-Art Clouds
        if (hd && quality >= QUALITY_MED && env.skyClouds != null && !env.skyClouds.isRecycled()) {
            int cloudCount = (quality == QUALITY_HIGH) ? 4 : 2;
            float windMul = (zoneId == 5 && bossPhase >= 2 && !bossDead) ? 0.65f : 1.0f;
            for (int i = 0; i < cloudCount; i++) {
                int ci = i % 3;
                long speed = (long) (((i % 2 == 0) ? 95f : 145f) * windMul);
                float cx = Math.floorMod((int) (i * 150 - now / Math.max(20L, speed) - camX * (0.04f + ci * 0.015f)), w + 160) - 90f;
                float cy = 14f + (i % 3) * 18f;
                srcR.set(ci * 192, 0, (ci + 1) * 192, 128);
                dstR.set(cx, cy, cx + 104f, cy + 56f);
                bmpPaint.setAlpha(i % 2 == 0 ? 200 : 155);
                c.drawBitmap(env.skyClouds, srcR, dstR, bmpPaint);
            }
            bmpPaint.setAlpha(255);
        }

        // Layer 3 & 4: Smoothly Cross-Faded Per-Zone Mountains & Layered Forest
        if (!hd) {
            if (legacyAtlas.bgMountains != null) drawTiledLayer(c, legacyAtlas.bgMountains, w, camX * 0.16f, 34f, legacyAtlas.bgMountains.getWidth(), 180f, pxPaint);
            if (legacyAtlas.bgForest != null) drawTiledLayer(c, legacyAtlas.bgForest, w, camX * 0.36f, 16f, legacyAtlas.bgForest.getWidth(), 200f, pxPaint);
            return;
        }

        int centerX = camX + w / 2;
        int zPrimary = EnvironmentAssets.zoneAtX(centerX);
        int zSecondary = 0;
        float secAlpha = 0f;

        if (zPrimary < 5 && centerX > zPrimary * 840 - TRANSITION_HALF) {
            zSecondary = zPrimary + 1;
            secAlpha = (centerX - (zPrimary * 840 - TRANSITION_HALF)) / (float) (TRANSITION_HALF * 2);
        } else if (zPrimary > 1 && centerX < (zPrimary - 1) * 840 + TRANSITION_HALF) {
            zSecondary = zPrimary - 1;
            secAlpha = ((zPrimary - 1) * 840 + TRANSITION_HALF - centerX) / (float) (TRANSITION_HALF * 2);
        }
        secAlpha = Math.max(0f, Math.min(1f, secAlpha));

        // Keep the drawing order stable at the seam, even when the camera reverses.
        EnvironmentAssets.ZonePack other = zSecondary > 0 ? env.getZone(zSecondary) : null;
        if (other == null || !other.loaded || secAlpha < 0.002f) {
            drawZoneBackdropPair(c, env.getZone(zPrimary), w, camX, 255);
        } else {
            int left = Math.min(zPrimary, zSecondary);
            float t = left == zPrimary ? secAlpha : 1f - secAlpha;
            drawZoneBackdropPair(c, env.getZone(left), w, camX, Math.round(255f * Math.min(1f, 2f * (1f - t))));
            drawZoneBackdropPair(c, env.getZone(left + 1), w, camX, Math.round(t * 255f));
        }

        // Zone-specific atmospheric mist & Zone 2 moonlight shafts (Med/High)
        if (quality >= QUALITY_MED) {
            if (zPrimary == 2) {
                // Angled moonlight shafts piercing through canopy leaves
                p.setColor(quality == QUALITY_HIGH ? 0x16d1fae5 : 0x0ed1fae5);
                for (int i = 0; i < 3; i++) {
                    float rx = Math.floorMod(i * 165 - (int) (camX * 0.42f), w + 120) - 40f;
                    c.save();
                    c.skew(-0.26f, 0f);
                    c.drawRect(rx, 0f, rx + 34f, 198f, p);
                    c.restore();
                }
                p.setColor(0x200f766e);
                float mx = Math.floorMod((int) (-now / 65L - camX * 0.48f), w + 160) - 80f;
                c.drawOval(mx, 146f, mx + 200f, 202f, p);
            } else if (zPrimary == 3) {
                p.setColor(quality == QUALITY_HIGH ? 0x1c2dd4bf : 0x122dd4bf);
                float mx = Math.floorMod((int) (-now / 75L - camX * 0.45f), w + 160) - 80f;
                c.drawOval(mx, 144f, mx + 190f, 198f, p);
            } else if (zPrimary == 5 && !bossDead) {
                int mistCol = (bossPhase >= 3) ? 0x28e11d48 : (bossPhase == 2 ? 0x1cbe123c : 0x12881337);
                p.setColor(mistCol);
                float mx = Math.floorMod((int) (-now / (bossPhase >= 2 ? 42L : 70L) - camX * 0.42f), w + 160) - 80f;
                c.drawOval(mx, 148f, mx + 220f, 202f, p);
            }
        }
    }

    private void drawZoneBackdropPair(Canvas c, EnvironmentAssets.ZonePack pack, int w, int camX, int alpha) {
        if (pack == null || !pack.loaded || alpha <= 0) return;
        bmpPaint.setAlpha(alpha);
        if (pack.mountains != null && !pack.mountains.isRecycled()) {
            drawTiledLayer(c, pack.mountains, w, camX * 0.16f, 68f, 460f, 116f, bmpPaint);
        }
        if (pack.forest != null && !pack.forest.isRecycled()) {
            drawTiledLayer(c, pack.forest, w, camX * 0.36f, 94f, 460f, 108f, bmpPaint);
        }
        bmpPaint.setAlpha(255);
    }

    /**
     * Layer 4.5 (World space): 8 Distinct Ancient Trees across Zones 1-4 + 8-Frame HD Waterfall in Zone 3.
     */
    public void drawMidgroundWorld(Canvas c, EnvironmentAssets env, MapContent map,
                                   int camX, int viewW, long now, int quality) {
        // 1. Curated Ancient Trees with subtle wind sway & strict camera culling
        for (int i = 0; i < WORLD_TREES.length; i++) {
            int[] t = WORLD_TREES[i];
            int wx = t[0], gy = t[1], tid = t[2], dw = t[3], dh = t[4], flip = t[5];
            if (wx + dw * 0.6f < camX - 24 || wx - dw * 0.6f > camX + viewW + 24) continue;

            Bitmap sheet = (tid < 4) ? env.treesA : env.treesB;
            if (sheet == null || sheet.isRecycled()) continue;
            int localIdx = tid & 3;
            int col = localIdx & 1;
            int row = localIdx >> 1;
            srcR.set(col * 256, row * 256, (col + 1) * 256, (row + 1) * 256);

            float sway = (quality == QUALITY_HIGH) ? (float) Math.sin(now * 0.0014 + i * 1.7) * 1.5f : 0f;
            c.save();
            c.translate(wx, gy);
            if (sway != 0f) c.skew(sway * 0.011f, 0f);
            if (flip != 0) c.scale(-1f, 1f);
            dstR.set(-dw * 0.5f, -dh + 6f, dw * 0.5f, 6f);
            c.drawBitmap(sheet, srcR, dstR, bmpPaint);
            c.restore();
        }

        // 2. Continuous 8-Frame Animated HD Waterfall (Zone 3)
        if (env.z3Loaded && env.z3Waterfall != null && !env.z3Waterfall.isRecycled()) {
            int wfFrames = Math.max(1, env.z3Waterfall.getWidth() / 160);
            int wfFrame = (int) ((now / 72L) % wfFrames);
            srcR.set(wfFrame * 160, 0, (wfFrame + 1) * 160, 192);
            for (int i = 0; i < map.waterfalls.size(); i++) {
                MapContent.WaterfallDef wf = map.waterfalls.get(i);
                if (wf.x + wf.w + 48 < camX || wf.x - 48 > camX + viewW) continue;
                float cx = wf.x + wf.w * 0.5f;
                float drawW = 114f;
                dstR.set(cx - drawW * 0.5f, wf.yTop - 16f, cx + drawW * 0.5f, wf.yBot + 14f);
                c.drawBitmap(env.z3Waterfall, srcR, dstR, bmpPaint);

                // Foam, mist & rising water spray at waterfall base
                if (quality >= QUALITY_MED) {
                    float pulse = (float) Math.sin(now * 0.0065) * 4.5f;
                    p.setColor(0x3699f6e4);
                    c.drawOval(cx - 40f - pulse, wf.yBot - 10f, cx + 40f + pulse, wf.yBot + 8f, p);
                    p.setColor(0x48ecfeff);
                    c.drawOval(cx - 24f + pulse * 0.5f, wf.yBot - 6f, cx + 24f - pulse * 0.5f, wf.yBot + 5f, p);
                    if (quality == QUALITY_HIGH) {
                        p.setColor(0x66ecfeff);
                        for (int s = 0; s < 8; s++) {
                            float ang = (now * 0.0042f + s * 0.85f);
                            float sx = cx + (float) Math.cos(ang) * (12f + (s % 4) * 7f);
                            float sy = wf.yBot - 3f - Math.abs((float) Math.sin(ang * 1.5f)) * 14f;
                            c.drawRect(sx, sy, sx + 1.8f, sy + 1.8f, p);
                        }
                    }
                }
            }
        }
    }

    /**
     * Layer 5 Terrain: All 5 Zones HD Modular Tilesets matching MapContent collision 100%,
     * plus Zone 3 8-frame pure jade Spirit Stream with SINGLE dynamic Moon-aligned crimson reflection
     * and Zone 5 Phase 2/3 glowing crimson-cracked obsidian flagstones!
     */
    public void drawAllZonesTerrainAndWater(Canvas c, EnvironmentAssets env, MapContent map,
                                            int camX, int viewW, long now,
                                            int bossPhase, boolean bossDead, int quality) {
        int ts = map.tileSize; // 24px logical tile -> exact collision match!

        // 1. Zone 3 Spirit Stream (8-frame pure jade-teal water + SINGLE moon-aligned crimson reflection!)
        if (env.z3Loaded && env.z3WaterSurface != null && !env.z3WaterSurface.isRecycled()) {
            int wx0 = Math.max(Z3_WATER_X0, camX - 24);
            int wx1 = Math.min(Z3_WATER_X1, camX + viewW + 24);
            if (wx0 < wx1) {
                int wFrames = Math.max(1, env.z3WaterSurface.getWidth() / 128);
                int wFrame = (int) ((now / 95L) % wFrames);
                int tileW = 96;
                int startX = Z3_WATER_X0 + ((wx0 - Z3_WATER_X0) / tileW) * tileW;
                for (int x = startX; x < wx1; x += tileW) {
                    int drawEnd = Math.min(x + tileW, Z3_WATER_X1);
                    float frac = (drawEnd - x) / (float) tileW;
                    srcR.set(wFrame * 128, 0, wFrame * 128 + Math.max(1, (int) (128 * frac)), 64);
                    dstR.set(x, 198f, drawEnd, 240f);
                    c.drawBitmap(env.z3WaterSurface, srcR, dstR, bmpPaint);
                }

                // SINGLE Blood Moon reflection aligned directly beneath the sky Moon!
                if (env.moonReflection != null && !env.moonReflection.isRecycled()) {
                    float moonWorldX = camX + computeMoonScreenX(viewW, camX, 3);
                    if (moonWorldX > Z3_WATER_X0 - 40 && moonWorldX < Z3_WATER_X1 + 40) {
                        int rFrame = (int) ((now / 160L) % 4);
                        srcR.set(rFrame * 128, 0, (rFrame + 1) * 128, 64);
                        float rw = 92f;
                        c.save();
                        c.clipRect(Z3_WATER_X0, 198f, Z3_WATER_X1, 240f);
                        dstR.set(moonWorldX - rw * 0.5f, 199f, moonWorldX + rw * 0.5f, 239f);
                        bmpPaint.setAlpha(205);
                        c.drawBitmap(env.moonReflection, srcR, dstR, bmpPaint);
                        bmpPaint.setAlpha(255);
                        c.restore();
                    }
                }

                // Luminous jade surface shimmer + interactive splashes/wakes
                p.setColor(0x465eead4);
                c.drawRect(wx0, 198f, wx1, 199.5f, p);

                if (quality >= QUALITY_MED) {
                    p.setStyle(Paint.Style.STROKE);
                    for (int i = 0; i < MAX_RIPPLES; i++) {
                        if (ripAge[i] >= ripMax[i]) continue;
                        float t = ripAge[i] / ripMax[i];
                        int alpha = (int) ((1f - t) * (ripSplash[i] ? 210 : 145));
                        float rx = (ripSplash[i] ? 6f : 4f) + t * (ripSplash[i] ? 28f : 18f);
                        float ry = 2.2f + t * 4.8f;
                        p.setStrokeWidth(ripSplash[i] ? 1.4f : 1.0f);
                        p.setColor((alpha << 24) | 0x00a5f3fc);
                        dstR.set(ripX[i] - rx, ripY[i] - ry, ripX[i] + rx, ripY[i] + ry);
                        c.drawOval(dstR, p);
                        if (ripSplash[i] && t < 0.55f) {
                            p.setStyle(Paint.Style.FILL);
                            p.setColor((alpha << 24) | 0x00ecfeff);
                            float up = (float) Math.sin(t * 5.7f) * 12f;
                            c.drawRect(ripX[i] - rx * 0.5f, ripY[i] - up, ripX[i] - rx * 0.5f + 2f, ripY[i] - up + 2f, p);
                            c.drawRect(ripX[i] + rx * 0.45f, ripY[i] - up * 0.85f, ripX[i] + rx * 0.45f + 2f, ripY[i] - up * 0.85f + 2f, p);
                            p.setStyle(Paint.Style.STROKE);
                        }
                    }
                    p.setStyle(Paint.Style.FILL);
                }
            }
        }

        // 2. Solid Terrain Segments across ALL 5 Zones
        for (int s = 0; s < map.terrainSegments.size(); s++) {
            MapContent.TerrainDef seg = map.terrainSegments.get(s);
            if (seg.water) continue;
            int xStart = Math.max(seg.x0, ((camX / ts) - 1) * ts);
            int xEnd = Math.min(seg.x1, ((camX + viewW) / ts + 2) * ts);
            if (xStart >= xEnd) continue;

            for (int tx = xStart; tx < xEnd; tx += ts) {
                int z = EnvironmentAssets.zoneAtX(tx + ts / 2);
                EnvironmentAssets.ZonePack pack = env.getZone(z);
                if (pack == null || !pack.loaded || pack.terrainTiles == null || pack.terrainTiles.isRecycled()) continue;
                Bitmap tiles = pack.terrainTiles;

                int col, row;
                boolean isLeftSlope = (tx == seg.x0 && s > 0 && seg.y < map.terrainSegments.get(s - 1).y);
                boolean isRightSlope = (tx + ts >= seg.x1 && s + 1 < map.terrainSegments.size() && seg.y < map.terrainSegments.get(s + 1).y);

                if (z == 5 && !bossDead && bossPhase >= 2) {
                    // Zone 5 Phase 2 & 3: glowing crimson-cracked obsidian arena flagstones!
                    int h = Math.floorMod((tx / ts) * 5 + 1, 4);
                    if (bossPhase >= 3 || h < 2) {
                        row = 1;
                        col = (bossPhase >= 3 && h == 0) ? 1 : 0;
                    } else {
                        row = 0;
                        col = Math.floorMod((tx / ts) * 7 + 3, 3);
                    }
                } else if (isLeftSlope) {
                    col = 0; row = 1;
                } else if (isRightSlope) {
                    col = 1; row = 1;
                } else {
                    col = Math.floorMod((tx / ts) * 7 + 3, 3);
                    row = 0;
                }

                float topOverhang = (z <= 3) ? 3f : 1f;
                srcR.set(col * 48, row * 48, (col + 1) * 48, (row + 1) * 48);
                dstR.set(tx, seg.y - topOverhang, tx + ts, seg.y + ts);
                c.drawBitmap(tiles, srcR, dstR, bmpPaint);

                // Deep underground fill
                for (int ty = seg.y + ts; ty < 240; ty += ts) {
                    int subCol = (z == 5 && !bossDead && bossPhase >= 2)
                            ? ((((tx / ts) + (ty / ts)) % 2 == 0) ? 3 : 2)
                            : ((((tx / ts) + (ty / ts)) % 2 == 0) ? 2 : 3);
                    srcR.set(subCol * 48, 48, (subCol + 1) * 48, 96);
                    dstR.set(tx, ty, tx + ts, ty + ts);
                    c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                }
            }
        }

        // 3. Platforms & Wooden/Stone Bridges across ALL 5 Zones
        for (int i = 0; i < map.platforms.size(); i++) {
            MapContent.PlatformDef pl = map.platforms.get(i);
            if (pl.x + pl.w < camX - ts || pl.x > camX + viewW + ts) continue;
            int z = EnvironmentAssets.zoneAtX(pl.x + pl.w / 2);
            EnvironmentAssets.ZonePack pack = env.getZone(z);
            if (pack == null || !pack.loaded || pack.terrainTiles == null || pack.terrainTiles.isRecycled()) continue;
            Bitmap tiles = pack.terrainTiles;

            if (pl.tile == 2) {
                // Bridges / Wooden or Rune-Trimmed Combat Platforms (Row 2 col 0/1/2 + support pilings if over water)
                if (z == 3 && pl.y >= 170) {
                    srcR.set(3 * 48, 2 * 48, 4 * 48, 3 * 48);
                    dstR.set(pl.x + 4f, pl.y + 8f, pl.x + 30f, 212f);
                    c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                    dstR.set(pl.x + pl.w - 30f, pl.y + 8f, pl.x + pl.w - 4f, 212f);
                    c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                    if (pl.w >= 200) {
                        float midX = pl.x + pl.w * 0.5f - 13f;
                        dstR.set(midX, pl.y + 8f, midX + 26f, 212f);
                        c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                    }
                }
                for (int x = pl.x; x < pl.x + pl.w; x += ts) {
                    int bCol = (x == pl.x) ? 0 : ((x + ts >= pl.x + pl.w) ? 2 : 1);
                    srcR.set(bCol * 48, 2 * 48, (bCol + 1) * 48, 3 * 48);
                    float yOff = (z == 5) ? -2f : -10f;
                    float hDraw = (z == 5) ? 24f : 27f;
                    dstR.set(x, pl.y + yOff, x + ts, pl.y + yOff + hDraw);
                    c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                }
            } else {
                // Stone Cliff Ledge / Ancient Temple Balcony Platform
                for (int x = pl.x; x < pl.x + pl.w; x += ts) {
                    int cCol = (x == pl.x || x + ts >= pl.x + pl.w) ? 3 : Math.floorMod(x / ts, 3);
                    srcR.set(cCol * 48, 0, (cCol + 1) * 48, 48);
                    dstR.set(x, pl.y - 3f, x + ts, pl.y + ts + 2f);
                    c.drawBitmap(tiles, srcR, dstR, bmpPaint);
                }
            }
        }
    }

    /**
     * Draws curated HD Props, Architecture, Interactables (Shrines, Portals, Secret Cave,
     * Blood Moon Treasure Chest closed/open, Zone 5 Boss Phase Pillars & Blood Altar) across ALL 5 Zones.
     */
    public void drawAllZonesProps(Canvas c, EnvironmentAssets env, MapContent map,
                                  int camX, int viewW, boolean chestOpen, long now,
                                  int bossPhase, boolean bossDead, int quality) {
        float flicker = (float) Math.sin(now * 0.007) * 2.2f;

        // Zone 1 Props + Respawn Shrine #1 (x=220) + Komainu pair flanking Torii
        EnvironmentAssets.ZonePack p1 = env.getZone(1);
        if (p1 != null && p1.loaded && p1.props != null && !p1.props.isRecycled() && camX < 880) {
            drawPropTable(c, p1.props, Z1_PROPS, 1, camX, viewW, now, flicker, bossPhase, bossDead, quality);
            // Shrine #1 at x=220 using clean HD stele silhouette / glowing aura
            if (220 + 36 >= camX && 220 - 36 <= camX + viewW && quality >= QUALITY_MED) {
                p.setColor(0x3038bdf8);
                c.drawCircle(220f, 174f, 16f + flicker * 0.6f, p);
            }
        }

        // Zone 2 Props
        EnvironmentAssets.ZonePack p2 = env.getZone(2);
        if (p2 != null && p2.loaded && p2.props != null && !p2.props.isRecycled() && camX + viewW > 800 && camX < 1720) {
            drawPropTable(c, p2.props, Z2_PROPS, 2, camX, viewW, now, flicker, bossPhase, bossDead, quality);
        }

        // Zone 3 Props
        EnvironmentAssets.ZonePack p3 = env.getZone(3);
        if (p3 != null && p3.loaded && p3.props != null && !p3.props.isRecycled() && camX + viewW > 1640 && camX < 2560) {
            drawPropTable(c, p3.props, Z3_PROPS, 3, camX, viewW, now, flicker, bossPhase, bossDead, quality);
        }

        // Zone 4 Props + Secret Cave Blood Moon Treasure Chest (closed vs open glowing state!)
        EnvironmentAssets.ZonePack p4 = env.getZone(4);
        if (p4 != null && p4.loaded && p4.props != null && !p4.props.isRecycled() && camX + viewW > 2480 && camX < 3400) {
            drawPropTable(c, p4.props, Z4_PROPS, 4, camX, viewW, now, flicker, bossPhase, bossDead, quality);
            // Draw Blood Moon Treasure Chest at (map.chestX, map.chestY) = (2970, 108)
            if (map.chestX + 32 >= camX && map.chestX - 32 <= camX + viewW) {
                if (!chestOpen) {
                    // Closed glowing chest (z4_props tile col=3, row=1)
                    if (quality >= QUALITY_MED) {
                        p.setColor(0x36f59e0b);
                        c.drawCircle(map.chestX, map.chestY - 12f, 18f + flicker, p);
                    }
                    srcR.set(3 * 128, 128, 4 * 128, 256);
                    dstR.set(map.chestX - 16f, map.chestY - 26f, map.chestX + 16f, map.chestY + 2f);
                    c.drawBitmap(p4.props, srcR, dstR, bmpPaint);
                } else {
                    // Open radiant chest (from z5_terrain_tiles col=3, row=2 if loaded, else bright golden aura + z4 chest)
                    EnvironmentAssets.ZonePack p5 = env.getZone(5);
                    if (quality >= QUALITY_MED) {
                        p.setColor(0x46fde047);
                        c.drawCircle(map.chestX, map.chestY - 14f, 22f + flicker, p);
                    }
                    if (p5 != null && p5.loaded && p5.terrainTiles != null && !p5.terrainTiles.isRecycled()) {
                        srcR.set(3 * 48, 2 * 48, 4 * 48, 3 * 48);
                        dstR.set(map.chestX - 18f, map.chestY - 28f, map.chestX + 18f, map.chestY + 2f);
                        c.drawBitmap(p5.terrainTiles, srcR, dstR, bmpPaint);
                    } else {
                        srcR.set(3 * 128, 128, 4 * 128, 256);
                        dstR.set(map.chestX - 16f, map.chestY - 26f, map.chestX + 16f, map.chestY + 2f);
                        c.drawBitmap(p4.props, srcR, dstR, bmpPaint);
                    }
                }
            }
        }

        // Zone 5 Boss Arena Props (react dynamically to Boss Phase 1 / 2 / 3 & Boss Defeated!)
        EnvironmentAssets.ZonePack p5 = env.getZone(5);
        if (p5 != null && p5.loaded && p5.props != null && !p5.props.isRecycled() && camX + viewW > 3320) {
            drawPropTable(c, p5.props, Z5_PROPS, 5, camX, viewW, now, flicker, bossPhase, bossDead, quality);
            // Extra glowing magma fissures flanking arena in Phase 2 & Phase 3
            if (!bossDead && bossPhase >= 2) {
                srcR.set(3 * 128, 128, 4 * 128, 256);
                int[] magX = { 3484, 3706, 3854, 4082 };
                for (int mx : magX) {
                    if (mx + 30 < camX || mx - 30 > camX + viewW) continue;
                    dstR.set(mx - 20f, 166f, mx + 20f, 196f);
                    c.drawBitmap(p5.props, srcR, dstR, bmpPaint);
                    if (quality >= QUALITY_MED) {
                        p.setColor(bossPhase >= 3 ? 0x3cf43f5e : 0x24e11d48);
                        c.drawCircle(mx, 184f, (bossPhase >= 3 ? 20f : 14f) + flicker, p);
                    }
                }
            }
        }
    }

    private void drawPropTable(Canvas c, Bitmap sheet, int[][] table, int zoneId,
                               int camX, int viewW, long now, float flicker,
                               int bossPhase, boolean bossDead, int quality) {
        for (int i = 0; i < table.length; i++) {
            int[] pr = table[i];
            int wx = pr[0], gy = pr[1], pid = pr[2], dw = pr[3], dh = pr[4];
            if (wx + dw < camX - 24 || wx - dw > camX + viewW + 24) continue;

            // Zone 5 Sealing Pillars crack & burst into blood fire on Phase 2 & 3!
            if (zoneId == 5 && pid == 1 && !bossDead && bossPhase >= 2) {
                if (bossPhase >= 3 || (i % 2 == 1)) pid = 2;
            }

            // Ground contact shadow (ensures zero floating appearance!)
            if (quality >= QUALITY_MED && !(zoneId == 3 && pid == 4)) {
                p.setColor(0x4a040812);
                c.drawOval(wx - dw * 0.42f, gy - 3f, wx + dw * 0.42f, gy + 3f, p);
            }

            int col = pid & 3;
            int row = pid >> 2;
            srcR.set(col * 128, row * 128, (col + 1) * 128, (row + 1) * 128);
            dstR.set(wx - dw * 0.5f, gy - dh + 3f, wx + dw * 0.5f, gy + 3f);
            c.drawBitmap(sheet, srcR, dstR, bmpPaint);

            if (quality < QUALITY_MED) continue;

            // Curated dynamic lighting per zone prop
            if (zoneId == 1) {
                if (pid == 1) { // Stone Lantern warm flicker
                    p.setColor(0x36ffaa44); c.drawCircle(wx, gy - dh * 0.62f, 18f + flicker, p);
                    p.setColor(0x55ffe082); c.drawCircle(wx, gy - dh * 0.62f, 7f, p);
                } else if (pid == 5) { // Elder incense brazier warm glow
                    p.setColor(0x2cf97316); c.drawCircle(wx + 6f, gy - 16f, 12f + flicker * 0.5f, p);
                } else if (pid == 6) { // Village Spirit Portal glow
                    p.setColor(0x3238bdf8); c.drawCircle(wx, gy - dh * 0.5f, 24f + flicker, p);
                }
            } else if (zoneId == 2) {
                if (pid == 2) { // Glowing forest mushrooms
                    p.setColor(0x2c34d399); c.drawCircle(wx, gy - 12f, 14f + flicker * 0.5f, p);
                } else if (pid == 6) { // Eerie teal lantern
                    p.setColor(0x342dd4bf); c.drawCircle(wx, gy - dh * 0.62f, 16f + flicker, p);
                }
            } else if (zoneId == 3) {
                if (pid == 0) {
                    p.setColor(0x34ffaa44); c.drawCircle(wx, gy - dh * 0.62f, 18f + flicker, p);
                    p.setColor(0x55ffe082); c.drawCircle(wx, gy - dh * 0.62f, 7f, p);
                } else if (pid == 2) {
                    p.setColor(0x2c2dd4bf); c.drawCircle(wx, gy - dh * 0.52f, 16f + flicker * 0.8f, p);
                } else if (pid == 4) {
                    p.setColor(0x2c5eead4); c.drawCircle(wx, gy - dh * 0.45f, 13f + flicker * 0.6f, p);
                }
            } else if (zoneId == 4) {
                if (pid == 4) { // Blue-violet ghost lantern
                    p.setColor(0x368b5cf6); c.drawCircle(wx, gy - dh * 0.62f, 18f + flicker, p);
                    p.setColor(0x52c4b5fd); c.drawCircle(wx, gy - dh * 0.62f, 7f, p);
                } else if (pid == 5) { // HD Respawn Shrine Stele spirit aura
                    p.setColor(0x3438bdf8); c.drawCircle(wx, gy - dh * 0.56f, 20f + flicker, p);
                } else if (pid == 6) { // Secret Cave mysterious inner glow
                    p.setColor(0x2c67e8f9); c.drawCircle(wx, gy - dh * 0.42f, 22f + flicker * 0.7f, p);
                }
            } else if (zoneId == 5) {
                if (pid == 0 && !bossDead) { // Blood Altar sealing glow
                    int colA = (bossPhase >= 3) ? 0x38f43f5e : (bossPhase == 2 ? 0x28e11d48 : 0x1cbe123c);
                    p.setColor(colA);
                    c.drawOval(wx - 44f, gy - 26f, wx + 44f, gy + 4f, p);
                } else if (pid == 1 || pid == 2) { // Sealing pillar crimson glow
                    if (!bossDead) {
                        int pCol = (pid == 2) ? 0x44f97316 : 0x2ae11d48;
                        p.setColor(pCol);
                        c.drawCircle(wx, gy - dh * 0.55f, (pid == 2 ? 22f : 14f) + flicker, p);
                    }
                } else if (pid == 6) { // Return-to-Village Teleport Gate (brighter after Boss defeated!)
                    p.setColor(bossDead ? 0x4c38bdf8 : 0x2638bdf8);
                    c.drawCircle(wx, gy - dh * 0.48f, (bossDead ? 30f : 20f) + flicker, p);
                }
            }
        }
    }

    /**
     * Layer 6: Foreground Hanging Maple Branches (HD PNG), Falling Maple Leaves,
     * and Zone-Specific Atmospheric Motes (Fireflies / Violet Spirit Dust / Rising Boss Embers).
     */
    public void drawForeground(Canvas c, EnvironmentAssets env, PixelArtAtlas legacyAtlas,
                               int w, int camX, long now, boolean hd,
                               int zoneId, int bossPhase, boolean bossDead, int quality) {
        // Keep Zone 5 Boss Arena top sightlines crisp (lighter branches in Zone 5)
        Bitmap fgBmp = (hd && env.fgBranches != null && !env.fgBranches.isRecycled())
                ? env.fgBranches : legacyAtlas.fgBranches;
        if (fgBmp != null && !fgBmp.isRecycled()) {
            bmpPaint.setAlpha(zoneId == 5 ? 150 : 255);
            drawTiledLayer(c, fgBmp, w, camX * 1.24f, 0f, 340f, 40f, hd ? bmpPaint : pxPaint);
            bmpPaint.setAlpha(255);
        }

        if (quality == QUALITY_LOW) return;

        // Falling crimson maple leaves (stronger wind in Zone 5 Phase 2/3)
        int leafCount = (quality == QUALITY_HIGH) ? 14 : 7;
        if (zoneId == 5 && bossDead) leafCount = 4;
        int windBoost = (zoneId == 5 && !bossDead && bossPhase >= 2) ? 14 : 0;
        for (int i = 0; i < leafCount; i++) {
            int drift = 16 + (i % 13) + windBoost;
            float lx = Math.floorMod(i * 97 - (int) (now * drift / 840L) - (int) (camX * 1.18f), w);
            float ly = Math.floorMod(i * 53 + (int) (now * (14 + (i % 11)) / 1380L), 198);
            p.setColor((i % 2 == 0) ? 0xccf43f5e : 0xccfb7185);
            c.drawRect(lx, ly, lx + 3.0f, ly + 1.6f, p);
        }

        if (!hd) return;

        // Zone-specific atmospheric particles (zero allocations!)
        int moteCount = (quality == QUALITY_HIGH) ? 16 : 8;
        if (zoneId == 5 && !bossDead && bossPhase >= 2) {
            moteCount = (quality == QUALITY_HIGH) ? (bossPhase >= 3 ? 24 : 18) : 12;
        } else if (zoneId == 5 && bossDead) {
            moteCount = 5;
        }

        for (int i = 0; i < moteCount; i++) {
            float fx = Math.floorMod(i * 113 + (int) (Math.sin(now * 0.0017 + i) * 15) - (int) (camX * 1.08f), w);
            float fy;
            int col;
            if (zoneId == 5 && !bossDead) {
                long speedDiv = (bossPhase >= 3) ? 24L : (bossPhase == 2 ? 32L : 46L);
                fy = Math.floorMod(200 - i * 29 - (int) (now / speedDiv), 192);
                col = (bossPhase >= 3 && i % 2 == 0) ? 0xe0fb923c : 0xd8f43f5e;
            } else if (zoneId == 4) {
                fy = 64f + ((i * 31) % 122) + (float) Math.cos(now * 0.0021 + i) * 7f;
                col = (i % 2 == 0) ? 0xd8c4b5fd : 0xcc67e8f9;
            } else if (zoneId == 3) {
                fy = 76f + ((i * 29) % 116) + (float) Math.cos(now * 0.0023 + i) * 7f;
                col = (i % 2 == 0) ? 0xe067e8f9 : 0xd8a7f3d0;
            } else if (zoneId == 2) {
                fy = 72f + ((i * 33) % 118) + (float) Math.cos(now * 0.0019 + i) * 6f;
                col = (i % 2 == 0) ? 0xd86ee7b7 : 0xccbae6fd;
            } else {
                fy = 68f + ((i * 27) % 120) + (float) Math.cos(now * 0.0020 + i) * 6f;
                col = (i % 2 == 0) ? 0xccfde68a : 0xccfdba74;
            }
            if (quality == QUALITY_HIGH && (i % 3 == 0)) {
                p.setColor((col & 0x00ffffff) | 0x34000000);
                c.drawCircle(fx + 1f, fy + 1f, 5.2f, p);
            }
            p.setColor(col);
            c.drawRect(fx, fy, fx + 2.0f, fy + 2.0f, p);
        }
    }

    private void drawTiledLayer(Canvas c, Bitmap bmp, int viewW, float scrollX, float topY,
                                float tileW, float drawH, Paint paint) {
        if (tileW <= 1f) return;
        int tw = (int) tileW;
        int offset = Math.floorMod((int) scrollX, tw);
        for (int x = -offset; x < viewW; x += tw) {
            dstR.set(x, topY, x + tileW, topY + drawH);
            c.drawBitmap(bmp, null, dstR, paint);
        }
    }
}
