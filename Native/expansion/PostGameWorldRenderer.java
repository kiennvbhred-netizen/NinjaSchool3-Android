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
 * 4.0J Post-Game World Art & Prop Renderer (Java 8 Android Canvas, logical 240p).
 * - Renders bespoke painted dawn backdrop on Map 102 (postgame_village_dawn_bg.png).
 * - Renders bespoke transparent HD props (postgame_world_props_sheet.png):
 *   Historical Truth Stele, Haru's Wolf Lantern, Ounio Bronze Bell & Seal, Tetsuya Wolf Crest.
 * - Never uses a flat tint overlay to fake world changes; never modifies colliders or portals.
 * - Zero per-frame allocations.
 */
public final class PostGameWorldRenderer {
    public static final int PROP_HISTORY_STELE = 0;
    public static final int PROP_HARU_LANTERN = 1;
    public static final int PROP_OUNIO_BELL_SEAL = 2;
    public static final int PROP_WOLF_CREST_PLAQUE = 3;

    private Bitmap dawnBg102;
    private Bitmap propsSheet;
    private boolean loaded = false;

    private final Rect srcRect = new Rect();
    private final RectF dstRect = new RectF();
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);

    public void loadIfNeeded(AssetManager assets) {
        if (loaded || assets == null) return;
        dawnBg102 = decode(assets, "expansion/postgame40j/postgame_village_dawn_bg.png");
        propsSheet = decode(assets, "expansion/postgame40j/postgame_world_props_sheet.png");
        loaded = true;
    }

    /** Draws the painted dawn sky/village backdrop for Map 102 when post-game is active. */
    public void drawMapDawnBackdrop(Canvas c, int mapId, int visualMask, int vw, int vh) {
        if (c == null || mapId != 102 || !PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_DAWN_SILVER)) {
            return;
        }
        if (dawnBg102 == null || dawnBg102.isRecycled()) return;
        srcRect.set(0, 0, dawnBg102.getWidth(), dawnBg102.getHeight());
        dstRect.set(0f, 0f, vw, vh);
        c.drawBitmap(dawnBg102, srcRect, dstRect, bmpPaint);
    }

    /** Draws post-game world props in world-space offset by cameraX/cameraY without altering colliders. */
    public void drawPostGameProps(Canvas c, int mapId, int visualMask, float camX, float camY) {
        if (c == null || propsSheet == null || propsSheet.isRecycled()) return;
        if (!PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_ACTIVE)) return;

        if (mapId == 101 && PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_PROP_BELL)) {
            drawProp(c, PROP_OUNIO_BELL_SEAL, 318f - camX, 118f - camY, 46f, 46f);
        } else if (mapId == 102) {
            if (PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_PROP_STELE)) {
                drawProp(c, PROP_HISTORY_STELE, 546f - camX, 146f - camY, 44f, 48f);
            }
            if (PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_PROP_LANTERN)) {
                drawProp(c, PROP_HARU_LANTERN, 622f - camX, 124f - camY, 32f, 38f);
            }
            if (PostGameBridge.hasBit(visualMask, PostGameBridge.MASK_PROP_CREST)) {
                drawProp(c, PROP_WOLF_CREST_PLAQUE, 748f - camX, 144f - camY, 36f, 36f);
            }
        }
    }

    private void drawProp(Canvas c, int propIdx, float x, float y, float w, float h) {
        srcRect.set(propIdx * 256, 0, (propIdx + 1) * 256, 256);
        dstRect.set(x, y, x + w, y + h);
        c.drawBitmap(propsSheet, srcRect, dstRect, bmpPaint);
    }

    private static Bitmap decode(AssetManager assets, String path) {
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
