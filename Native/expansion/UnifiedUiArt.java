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
 * 4.0I Unified UI Art & Icon Atlas Wrapper (Java 8).
 * Reuses UiArtKit.shared() for nine-slice dark-lacquer frames, ribbons, tabs, rarity slots, and buttons,
 * and adds the 4.0I bespoke HD icons (ui_40i_icons_sheet.png) + dual-world painted scroll map
 * (dual_world_map_scroll.png). Zero per-frame allocations.
 */
public final class UnifiedUiArt {
    public static final int ICON_CHARACTER = 0;
    public static final int ICON_EQUIPMENT = 1;
    public static final int ICON_SWORDS_ARENA = 2;
    public static final int ICON_SKILLBOOK = 3;

    public static final int STATE_NORMAL = 0;
    public static final int STATE_PRESSED = 1;
    public static final int STATE_SELECTED = 2;
    public static final int STATE_LOCKED = 3;
    public static final int STATE_DISABLED = 4;

    private static final UnifiedUiArt SHARED = new UnifiedUiArt();

    private Bitmap iconsSheet;
    private Bitmap dualWorldMapScroll;
    private boolean loaded = false;

    private final Rect srcTmp = new Rect();
    private final RectF dstTmp = new RectF();
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);

    public static UnifiedUiArt shared() {
        return SHARED;
    }

    public void loadIfNeeded(AssetManager assets) {
        if (loaded || assets == null) return;
        iconsSheet = decode(assets, "expansion/ui40i/ui_40i_icons_sheet.png");
        dualWorldMapScroll = decode(assets, "expansion/ui40i/dual_world_map_scroll.png");
        loaded = true;
    }

    public boolean hasIconsSheet() {
        return iconsSheet != null && !iconsSheet.isRecycled();
    }

    public Bitmap getDualWorldMapScroll() {
        return (dualWorldMapScroll != null && !dualWorldMapScroll.isRecycled()) ? dualWorldMapScroll : null;
    }

    public void drawCustomIcon(Canvas c, int iconIndex, float cx, float cy, float size, int alpha) {
        if (c == null || !hasIconsSheet() || iconIndex < 0 || iconIndex > 3) return;
        srcTmp.set(iconIndex * 256, 0, (iconIndex + 1) * 256, 256);
        float half = size * 0.5f;
        dstTmp.set(cx - half, cy - half, cx + half, cy + half);
        bmpPaint.setAlpha(alpha);
        c.drawBitmap(iconsSheet, srcTmp, dstTmp, bmpPaint);
        bmpPaint.setAlpha(255);
    }

    /**
     * Draws a state-aware UI button using UiArtKit nine-slice artwork (no crude flat boxes).
     */
    public void drawStateButton(Canvas c, RectF dst, String primaryStyle, int state) {
        UiArtKit kit = UiArtKit.shared();
        if (!kit.isReady()) return;
        boolean pressed = (state == STATE_PRESSED);
        boolean locked = (state == STATE_LOCKED || state == STATE_DISABLED);
        String style = locked ? "btn_cancel" : primaryStyle;
        kit.drawButton(c, style, dst, pressed, locked);
    }

    /**
     * Zero-allocation Vietnamese word-wrapping helper using Paint.breakText.
     */
    public static float drawWrappedVi(Canvas c, String text, float x, float y, float maxW,
                                      float lineH, int maxLines, Paint paint) {
        if (text == null || text.isEmpty() || maxW <= 8f) return y;
        int len = text.length();
        int start = 0;
        int lines = 0;
        while (start < len && lines < maxLines) {
            while (start < len && text.charAt(start) == ' ') start++;
            if (start >= len) break;
            int count = paint.breakText(text, start, len, true, maxW, null);
            if (count <= 0) break;
            int end = start + count;
            if (end < len) {
                int lastSpace = text.lastIndexOf(' ', end);
                if (lastSpace > start) end = lastSpace;
            }
            c.drawText(text, start, end, x, y, paint);
            y += lineH;
            lines++;
            start = end;
        }
        return y;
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
