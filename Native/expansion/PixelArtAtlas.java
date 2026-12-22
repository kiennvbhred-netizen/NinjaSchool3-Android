package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.InputStream;

/**
 * Lazy-loads pixel art PNG sprite sheets & 6-layer parallax textures for the active
 * expansion map and recycles bitmaps cleanly on unload to prevent memory leaks.
 */
public final class PixelArtAtlas {
    private static final String BASE = "expansion/huyet_nguyet/sprites/";

    // Entities & interactive props
    public Bitmap mobWolf;
    public Bitmap mobWisp;
    public Bitmap bossBloodWolf;
    public Bitmap npcElder;
    public Bitmap props;

    // v0.7 Đợt 1: 6-Layer Dark Fantasy Japanese Pixel Art environment & tileset
    public Bitmap bgMoon;
    public Bitmap bgMountains;
    public Bitmap bgForest;
    public Bitmap fgBranches;
    public Bitmap propsBig;
    public Bitmap tiles;

    public boolean loaded = false;

    public void loadBloodForest(Context ctx) {
        if (loaded) return;
        mobWolf = decode(ctx, BASE + "mob_wolf.png");
        mobWisp = decode(ctx, BASE + "mob_wisp.png");
        bossBloodWolf = decode(ctx, BASE + "boss_blood_wolf.png");
        npcElder = decode(ctx, BASE + "npc_elder.png");
        props = decode(ctx, BASE + "props.png");

        bgMoon = decode(ctx, BASE + "bg_moon.png");
        bgMountains = decode(ctx, BASE + "bg_mountains.png");
        bgForest = decode(ctx, BASE + "bg_forest.png");
        fgBranches = decode(ctx, BASE + "fg_branches.png");
        propsBig = decode(ctx, BASE + "props_blood_forest.png");
        tiles = decode(ctx, BASE + "tiles_blood_forest.png");
        loaded = true;
    }

    public void release() {
        recycle(mobWolf); mobWolf = null;
        recycle(mobWisp); mobWisp = null;
        recycle(bossBloodWolf); bossBloodWolf = null;
        recycle(npcElder); npcElder = null;
        recycle(props); props = null;

        recycle(bgMoon); bgMoon = null;
        recycle(bgMountains); bgMountains = null;
        recycle(bgForest); bgForest = null;
        recycle(fgBranches); fgBranches = null;
        recycle(propsBig); propsBig = null;
        recycle(tiles); tiles = null;
        loaded = false;
    }

    private static Bitmap decode(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    private static void recycle(Bitmap b) {
        if (b != null && !b.isRecycled()) b.recycle();
    }
}
