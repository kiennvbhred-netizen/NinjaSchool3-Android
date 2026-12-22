package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.ColorMatrix;
import android.graphics.ColorMatrixColorFilter;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

import org.json.JSONObject;

import java.io.InputStream;
import java.util.HashMap;
import java.util.Iterator;
import java.util.Map;

/**
 * Unified Japanese Dark Fantasy Ninja RPG UI Art Kit (Dot 3.6UI).
 * Loads the pre-packed AI artwork atlas once and provides distortion-free
 * 9-slice, icon, progress bar, button, rarity slot, and cutscene rendering.
 * Zero per-frame bitmap decoding or atlas allocations.
 */
public final class UiArtKit {
    private static final UiArtKit SHARED = new UiArtKit();

    public static UiArtKit shared() {
        return SHARED;
    }

    public static final class Region {
        public final int x, y, w, h;
        public final int l, t, r, b;
        public final boolean hasNineSlice;

        public Region(int x, int y, int w, int h, int l, int t, int r, int b, boolean hasNineSlice) {
            this.x = x;
            this.y = y;
            this.w = w;
            this.h = h;
            this.l = l;
            this.t = t;
            this.r = r;
            this.b = b;
            this.hasNineSlice = hasNineSlice;
        }
    }

    private AssetManager assetManager;
    private Bitmap atlas;
    private boolean loaded = false;
    private final Map<String, Region> regions = new HashMap<String, Region>();
    private final Map<String, Bitmap> cutsceneCache = new HashMap<String, Bitmap>();

    // Reusable drawing objects (zero GC per frame)
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint dimPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();

    private UiArtKit() {
        ColorMatrix cm = new ColorMatrix();
        cm.setSaturation(0.25f);
        dimPaint.setColorFilter(new ColorMatrixColorFilter(cm));
        dimPaint.setAlpha(155);
    }

    public void load(AssetManager am) {
        if (am == null) return;
        this.assetManager = am;
        if (loaded && atlas != null && !atlas.isRecycled()) return;
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inScaled = false;
        atlas = loadBitmap(am, "expansion/huyet_nguyet/sprites/ui/ui_art_kit.png", opts);
        String json = ItemIconAtlas.readAssetText(am, "expansion/huyet_nguyet/sprites/ui/ui_art_kit.json");
        regions.clear();
        if (json != null && !json.isEmpty()) {
            try {
                JSONObject root = new JSONObject(json);
                JSONObject regObj = root.optJSONObject("regions");
                if (regObj != null) {
                    Iterator<String> keys = regObj.keys();
                    while (keys.hasNext()) {
                        String k = keys.next();
                        JSONObject o = regObj.optJSONObject(k);
                        if (o == null) continue;
                        int x = o.optInt("x", 0);
                        int y = o.optInt("y", 0);
                        int w = o.optInt("w", 0);
                        int h = o.optInt("h", 0);
                        JSONObject ns = o.optJSONObject("nineSlice");
                        if (ns != null) {
                            regions.put(k, new Region(x, y, w, h,
                                    ns.optInt("l", 16), ns.optInt("t", 16),
                                    ns.optInt("r", 16), ns.optInt("b", 16), true));
                        } else {
                            regions.put(k, new Region(x, y, w, h, 0, 0, 0, 0, false));
                        }
                    }
                }
            } catch (Exception ignored) {
            }
        }
        loaded = (atlas != null && !regions.isEmpty());
    }

    public boolean isReady() {
        return loaded && atlas != null && !atlas.isRecycled();
    }

    public Region getRegion(String key) {
        return regions.get(key);
    }

    public boolean hasRegion(String key) {
        return regions.containsKey(key);
    }

    public Bitmap getCutsceneBitmap(String csId) {
        if (csId == null || csId.isEmpty() || assetManager == null) return null;
        String norm = csId.toLowerCase();
        Bitmap cached = cutsceneCache.get(norm);
        if (cached != null && !cached.isRecycled()) return cached;
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inScaled = false;
        opts.inPreferredConfig = Bitmap.Config.RGB_565;
        Bitmap bmp = loadBitmap(assetManager, "expansion/huyet_nguyet/sprites/ui/cutscenes/" + norm + ".png", opts);
        if (bmp != null) {
            cutsceneCache.put(norm, bmp);
        }
        return bmp;
    }

    public void drawRegion(Canvas c, String key, RectF dst, int alpha) {
        if (!isReady() || c == null || dst == null) return;
        Region reg = regions.get(key);
        if (reg == null) return;
        srcR.set(reg.x, reg.y, reg.x + reg.w, reg.y + reg.h);
        bmpPaint.setAlpha(alpha);
        c.drawBitmap(atlas, srcR, dst, bmpPaint);
        bmpPaint.setAlpha(255);
    }

    public void drawRegionDimmed(Canvas c, String key, RectF dst) {
        if (!isReady() || c == null || dst == null) return;
        Region reg = regions.get(key);
        if (reg == null) return;
        srcR.set(reg.x, reg.y, reg.x + reg.w, reg.y + reg.h);
        c.drawBitmap(atlas, srcR, dst, dimPaint);
    }

    public void drawIconFit(Canvas c, String key, float cx, float cy, float maxSize, int alpha) {
        if (!isReady() || c == null || maxSize <= 0f) return;
        Region reg = regions.get(key);
        if (reg == null || reg.w <= 0 || reg.h <= 0) return;
        float scale = Math.min(maxSize / reg.w, maxSize / reg.h);
        float dw = reg.w * scale;
        float dh = reg.h * scale;
        dstR.set(cx - dw * 0.5f, cy - dh * 0.5f, cx + dw * 0.5f, cy + dh * 0.5f);
        srcR.set(reg.x, reg.y, reg.x + reg.w, reg.y + reg.h);
        bmpPaint.setAlpha(alpha);
        c.drawBitmap(atlas, srcR, dstR, bmpPaint);
        bmpPaint.setAlpha(255);
    }

    /**
     * Distortion-free 9-slice rendering. Clamps corner scale proportionally if dst is
     * smaller than the combined border insets so corners never invert or stretch.
     */
    public void drawNineSlice(Canvas c, String key, RectF dst, int alpha) {
        if (!isReady() || c == null || dst == null) return;
        Region reg = regions.get(key);
        if (reg == null) return;
        if (!reg.hasNineSlice || dst.width() <= 2f || dst.height() <= 2f) {
            drawRegion(c, key, dst, alpha);
            return;
        }
        bmpPaint.setAlpha(alpha);

        // Compute logical display border sizes (scaled down smoothly for compact mobile elements)
        float maxScale = Math.min(0.45f, Math.min(dst.width() / Math.max(1f, reg.w), dst.height() / Math.max(1f, reg.h)) * 1.15f);
        float borderScale = Math.max(0.14f, Math.min(0.42f, maxScale));
        float dl = reg.l * borderScale;
        float dr = reg.r * borderScale;
        float dt = reg.t * borderScale;
        float db = reg.b * borderScale;
        if (dl + dr > dst.width() * 0.85f) {
            float f = (dst.width() * 0.85f) / Math.max(1f, dl + dr);
            dl *= f;
            dr *= f;
        }
        if (dt + db > dst.height() * 0.85f) {
            float f = (dst.height() * 0.85f) / Math.max(1f, dt + db);
            dt *= f;
            db *= f;
        }

        int sx0 = reg.x;
        int sx1 = reg.x + reg.l;
        int sx2 = reg.x + reg.w - reg.r;
        int sx3 = reg.x + reg.w;
        int sy0 = reg.y;
        int sy1 = reg.y + reg.t;
        int sy2 = reg.y + reg.h - reg.b;
        int sy3 = reg.y + reg.h;

        float dx0 = dst.left;
        float dx1 = dst.left + dl;
        float dx2 = dst.right - dr;
        float dx3 = dst.right;
        float dy0 = dst.top;
        float dy1 = dst.top + dt;
        float dy2 = dst.bottom - db;
        float dy3 = dst.bottom;

        // Top row
        drawPatch(c, sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1);
        drawPatch(c, sx1, sy0, sx2, sy1, dx1, dy0, dx2, dy1);
        drawPatch(c, sx2, sy0, sx3, sy1, dx2, dy0, dx3, dy1);
        // Middle row
        drawPatch(c, sx0, sy1, sx1, sy2, dx0, dy1, dx1, dy2);
        drawPatch(c, sx1, sy1, sx2, sy2, dx1, dy1, dx2, dy2);
        drawPatch(c, sx2, sy1, sx3, sy2, dx2, dy1, dx3, dy2);
        // Bottom row
        drawPatch(c, sx0, sy2, sx1, sy3, dx0, dy2, dx1, dy3);
        drawPatch(c, sx1, sy2, sx2, sy3, dx1, dy2, dx2, dy3);
        drawPatch(c, sx2, sy2, sx3, sy3, dx2, dy2, dx3, dy3);

        bmpPaint.setAlpha(255);
    }

    private void drawPatch(Canvas c, int sx0, int sy0, int sx1, int sy1,
                           float dx0, float dy0, float dx1, float dy1) {
        if (sx1 <= sx0 || sy1 <= sy0 || dx1 <= dx0 || dy1 <= dy0) return;
        srcR.set(sx0, sy0, sx1, sy1);
        dstR.set(dx0, dy0, dx1, dy1);
        c.drawBitmap(atlas, srcR, dstR, bmpPaint);
    }

    public void drawBarFill(Canvas c, String key, RectF track, float ratio, int alpha) {
        if (!isReady() || c == null || track == null) return;
        float clamped = Math.max(0f, Math.min(1f, ratio));
        if (clamped <= 0.002f) return;
        Region reg = regions.get(key);
        if (reg == null) return;
        int sw = Math.max(1, (int) Math.round(reg.w * clamped));
        srcR.set(reg.x, reg.y, reg.x + sw, reg.y + reg.h);
        dstR.set(track.left, track.top, track.left + track.width() * clamped, track.bottom);
        bmpPaint.setAlpha(alpha);
        c.drawBitmap(atlas, srcR, dstR, bmpPaint);
        bmpPaint.setAlpha(255);
    }

    public void drawWindow(Canvas c, RectF dst) {
        drawNineSlice(c, "window_lacquer", dst, 252);
    }

    public void drawScrollHoriz(Canvas c, RectF dst) {
        drawNineSlice(c, "scroll_horiz", dst, 255);
    }

    public void drawScrollVert(Canvas c, RectF dst) {
        drawNineSlice(c, "scroll_vert", dst, 255);
    }

    public void drawTitleRibbon(Canvas c, RectF dst) {
        drawNineSlice(c, "title_ribbon", dst, 255);
    }

    public void drawNameplate(Canvas c, RectF dst) {
        drawNineSlice(c, "nameplate", dst, 255);
    }

    public void drawDivider(Canvas c, float left, float right, float cy, float h) {
        dstR.set(left, cy - h * 0.5f, right, cy + h * 0.5f);
        drawRegion(c, "divider_blood", dstR, 235);
    }

    public void drawButton(Canvas c, String styleKey, RectF dst, boolean pressed, boolean locked) {
        if (!isReady() || c == null || dst == null) return;
        String key = styleKey != null ? styleKey : "btn_confirm";
        if (locked) {
            drawRegionDimmed(c, key, dst);
            drawIconFit(c, "ico_locked", dst.right - 8f, dst.top + 6f, 11f, 235);
            return;
        }
        if (pressed) {
            dstR.set(dst.left + 0.8f, dst.top + 0.8f, dst.right - 0.8f, dst.bottom - 0.8f);
            drawNineSlice(c, key, dstR, 255);
        } else {
            drawNineSlice(c, key, dst, 255);
        }
    }

    public void drawTab(Canvas c, RectF dst, boolean active) {
        drawNineSlice(c, active ? "tab_active" : "tab_normal", dst, active ? 255 : 225);
    }

    public void drawRaritySlot(Canvas c, int rarity, RectF dst, boolean selected) {
        String key;
        switch (rarity) {
            case 1: key = "slot_uncommon"; break;
            case 2: key = "slot_rare"; break;
            case 3: key = "slot_epic"; break;
            case 4:
            case 5: key = "slot_legendary"; break;
            default: key = "slot_common"; break;
        }
        drawNineSlice(c, key, dst, 255);
        if (selected) {
            drawIconFit(c, "ico_starburst", dst.right - 3.5f, dst.top + 3.5f, 11f, 245);
        }
    }

    public void drawPortraitFrame(Canvas c, RectF dst) {
        drawNineSlice(c, "portrait_frame", dst, 255);
    }

    public boolean drawCutsceneBackground(Canvas c, String csId, RectF dst, float panX, int alpha) {
        Bitmap bmp = getCutsceneBitmap(csId);
        if (bmp == null || bmp.isRecycled() || c == null || dst == null) return false;
        float dstAspect = dst.width() / Math.max(1f, dst.height());
        float srcAspect = (float) bmp.getWidth() / Math.max(1f, (float) bmp.getHeight());
        int sx0 = 0, sy0 = 0, sw = bmp.getWidth(), sh = bmp.getHeight();
        if (srcAspect > dstAspect) {
            sw = Math.max(1, Math.round(bmp.getHeight() * dstAspect));
            int slack = Math.max(0, bmp.getWidth() - sw);
            sx0 = Math.max(0, Math.min(slack, Math.round(slack * (0.5f + panX * 0.4f))));
        } else {
            sh = Math.max(1, Math.round(bmp.getWidth() / dstAspect));
            sy0 = Math.max(0, (bmp.getHeight() - sh) / 2);
        }
        srcR.set(sx0, sy0, sx0 + sw, sy0 + sh);
        bmpPaint.setAlpha(alpha);
        c.drawBitmap(bmp, srcR, dst, bmpPaint);
        bmpPaint.setAlpha(255);
        return true;
    }

    private static Bitmap loadBitmap(AssetManager am, String path, BitmapFactory.Options opts) {
        InputStream is = null;
        try {
            is = am.open(path);
            return BitmapFactory.decodeStream(is, null, opts);
        } catch (Exception ignored) {
            return null;
        } finally {
            if (is != null) {
                try { is.close(); } catch (Exception ignored) {}
            }
        }
    }
}
