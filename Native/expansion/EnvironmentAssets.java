package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffXfermode;
import android.graphics.Shader;
import java.io.InputStream;

/**
 * Per-zone lazy-loading & recycling environment asset manager for v0.7 Dot 3.5B3B.
 *
 * Memory policy (strictly never loads all 5 zones simultaneously):
 * - Shared sky + 8 ancient trees + foreground branches (~2.69 MB RGBA) loaded once.
 * - Active zone + at most 1 adjacent preload zone loaded (Zone 1/2/4/5 = 1.36 MB each,
 *   Zone 3 with 8f waterfall + 8f water + moon reflection = 2.67 MB).
 * - Distant zones (> 1 zone away from camera) are recycled immediately.
 * - Preserves Codex B3A_ANDROID.md decode-time soft-edge feathering for forests & waterfall.
 */
public final class EnvironmentAssets {
    private static final String BASE = "expansion/huyet_nguyet/sprites/env/";

    public static final class ZonePack {
        public Bitmap mountains;
        public Bitmap forest;
        public Bitmap terrainTiles;
        public Bitmap props;
        public boolean loaded = false;

        void release() {
            if (!loaded) return;
            recycle(mountains); mountains = null;
            recycle(forest); forest = null;
            recycle(terrainTiles); terrainTiles = null;
            recycle(props); props = null;
            loaded = false;
        }

        long rgbaBytes() {
            if (!loaded) return 0L;
            return bmpBytes(mountains) + bmpBytes(forest) + bmpBytes(terrainTiles) + bmpBytes(props);
        }
    }

    private Context appCtx;

    // Shared Sky, 8 Distinct Ancient Trees & Foreground Branches (~2.69 MB RGBA)
    public Bitmap skyMoon;
    public Bitmap skyClouds;
    public Bitmap treesA;
    public Bitmap treesB;
    public Bitmap fgBranches;
    private boolean sharedLoaded = false;

    // Per-zone packs (1-indexed: zones[1]..zones[5])
    public final ZonePack[] zones = new ZonePack[6];

    // Zone 3 water & waterfall extras (loaded/released strictly alongside zones[3])
    public Bitmap z3Waterfall;      // 8-frame 1280x192 (0.938 MB)
    public Bitmap z3WaterSurface;   // 8-frame 1024x64 pure jade water (0.250 MB)
    public Bitmap moonReflection;   // 4-frame 512x64 isolated Blood Moon reflection (0.125 MB)

    // Compatibility alias for quick checks
    public boolean z3Loaded = false;

    public EnvironmentAssets() {
        for (int i = 1; i <= 5; i++) zones[i] = new ZonePack();
    }

    public void init(Context ctx) {
        this.appCtx = ctx.getApplicationContext();
        ensureSharedLoaded();
    }

    public void ensureSharedLoaded() {
        if (sharedLoaded || appCtx == null) return;
        skyMoon = decode(appCtx, BASE + "env_sky_moon.png", false, false);
        skyClouds = decode(appCtx, BASE + "env_sky_clouds.png", false, false);
        treesA = decode(appCtx, BASE + "z3_trees_a.png", false, false);
        treesB = decode(appCtx, BASE + "z3_trees_b.png", false, false);
        fgBranches = decode(appCtx, BASE + "z3_fg_branches.png", false, false);
        sharedLoaded = true;
    }

    public boolean isZoneLoaded(int z) {
        return z >= 1 && z <= 5 && zones[z].loaded;
    }

    public ZonePack getZone(int z) {
        return (z >= 1 && z <= 5) ? zones[z] : null;
    }

    public void ensureZoneLoaded(int z) {
        if (z < 1 || z > 5 || appCtx == null) return;
        ZonePack pack = zones[z];
        if (pack.loaded) return;
        String p = "z" + z + "_";
        pack.mountains = decode(appCtx, BASE + p + "mountains.png", false, false);
        pack.forest = decode(appCtx, BASE + p + "forest.png", true, false);
        pack.terrainTiles = decode(appCtx, BASE + p + "terrain_tiles.png", false, false);
        pack.props = decode(appCtx, BASE + p + "props.png", false, false);
        pack.loaded = true;

        if (z == 3) {
            z3Waterfall = decode(appCtx, BASE + "z3_waterfall.png", false, true);
            z3WaterSurface = decode(appCtx, BASE + "z3_water_surface.png", false, false);
            moonReflection = decode(appCtx, BASE + "env_moon_reflection.png", false, false);
            z3Loaded = true;
        }
    }

    public void releaseZone(int z) {
        if (z < 1 || z > 5) return;
        zones[z].release();
        if (z == 3) {
            recycle(z3Waterfall); z3Waterfall = null;
            recycle(z3WaterSurface); z3WaterSurface = null;
            recycle(moonReflection); moonReflection = null;
            z3Loaded = false;
        }
    }

    /**
     * Lazy-loads active zone + preloads only the nearest adjacent zone when approaching
     * a boundary (max 2 zones resident in RAM at any instant), recycling distant zones.
     */
    private int lastCamBand = -1;
    private int lastForceZone = -1;

    public void updateForCamera(int camX, int viewW, int forceZone) {
        // Boundary hysteresis (128u band) prevents rapid load/unload churn at zone borders
        int camBand = (camX + viewW / 2) / 128;
        if (forceZone == 0 && lastForceZone == 0 && camBand == lastCamBand) {
            return;
        }
        lastCamBand = camBand;
        lastForceZone = forceZone;
        ensureSharedLoaded();
        int centerX = camX + viewW / 2;
        int primary = (forceZone >= 1 && forceZone <= 5) ? forceZone : zoneAtX(centerX);
        int secondary = 0;

        if (forceZone >= 1 && forceZone <= 5) {
            // Also keep adjacent zone if camera overlaps its boundary
            int zLeft = zoneAtX(camX - 40);
            int zRight = zoneAtX(camX + viewW + 40);
            if (zLeft != primary) secondary = zLeft;
            else if (zRight != primary) secondary = zRight;
        } else {
            int localX = centerX - (primary - 1) * 840;
            if (localX > 520 && primary < 5) secondary = primary + 1;
            else if (localX < 320 && primary > 1) secondary = primary - 1;
        }

        // Release distant zones first so peak RAM never spikes above 2 zones
        for (int z = 1; z <= 5; z++) {
            if (z != primary && z != secondary && zones[z].loaded) {
                releaseZone(z);
            }
        }
        ensureZoneLoaded(primary);
        if (secondary >= 1 && secondary <= 5) {
            ensureZoneLoaded(secondary);
        }
    }

    public static int zoneAtX(int x) {
        if (x < 840) return 1;
        if (x < 1680) return 2;
        if (x < 2520) return 3;
        if (x < 3360) return 4;
        return 5;
    }

    public void releaseAll() {
        lastCamBand = -1;
        lastForceZone = -1;
        for (int z = 1; z <= 5; z++) releaseZone(z);
        recycle(skyMoon); skyMoon = null;
        recycle(skyClouds); skyClouds = null;
        recycle(treesA); treesA = null;
        recycle(treesB); treesB = null;
        recycle(fgBranches); fgBranches = null;
        sharedLoaded = false;
    }

    public long getActiveRgbaBytes() {
        long bytes = bmpBytes(skyMoon) + bmpBytes(skyClouds)
                + bmpBytes(treesA) + bmpBytes(treesB) + bmpBytes(fgBranches);
        for (int z = 1; z <= 5; z++) bytes += zones[z].rgbaBytes();
        if (z3Loaded) {
            bytes += bmpBytes(z3Waterfall) + bmpBytes(z3WaterSurface) + bmpBytes(moonReflection);
        }
        return bytes;
    }

    private static long bmpBytes(Bitmap b) {
        if (b == null || b.isRecycled()) return 0L;
        return (long) b.getWidth() * b.getHeight() * 4L;
    }

    private static Bitmap decode(Context ctx, String path, boolean softForestTop, boolean softWaterfallSides) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            opt.inMutable = softForestTop || softWaterfallSides;
            Bitmap sheet = BitmapFactory.decodeStream(in, null, opt);
            if (sheet != null && opt.inMutable) {
                // Preserved Codex B3A_ANDROID.md optimization: fade straight edges ONCE on load.
                Canvas canvas = new Canvas(sheet);
                Paint mask = new Paint();
                mask.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.DST_IN));
                if (softForestTop) {
                    mask.setShader(new LinearGradient(0, 12, 0, 46,
                            0x00ffffff, 0xffffffff, Shader.TileMode.CLAMP));
                    canvas.drawRect(0, 0, sheet.getWidth(), 46, mask);
                } else {
                    for (int x = 0; x < sheet.getWidth(); x += 160) {
                        mask.setShader(new LinearGradient(x + 34, 0, x + 126, 0,
                                new int[]{0x00ffffff, 0xffffffff, 0xffffffff, 0x00ffffff},
                                new float[]{0f, 0.16f, 0.84f, 1f}, Shader.TileMode.CLAMP));
                        canvas.drawRect(x, 0, x + 160, sheet.getHeight(), mask);
                    }
                }
            }
            return sheet;
        } catch (Exception ignored) {
            return null;
        }
    }

    private static void recycle(Bitmap b) {
        if (b != null && !b.isRecycled()) b.recycle();
    }
}
