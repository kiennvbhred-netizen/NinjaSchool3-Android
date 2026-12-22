package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.io.InputStream;

/**
 * 4.0J Tetsuya Blood Moon Sword Forging Animation Overlay (Java 8 Android Canvas, logical 240p).
 * Plays the real 8-frame hand-painted forging animation (forge_tetsuya_anim_sheet.png),
 * reveals the existing Blood Moon Sword sprite (sword_5_huyet_nguyet.png) on completion,
 * and offers explicit player choice ("Trang bị ngay" vs "Để trong Túi") — NEVER auto-equips!
 */
public final class PostGameForgeOverlay {
    public interface Listener {
        void onForgeAnimationFinished();
        void onPlayerChooseEquipBloodMoonSword();
        void onPlayerKeepInBag();
    }

    private static final int FRAME_COUNT = 8;
    private static final long[] FRAME_DURATIONS_MS = { 420L, 280L, 260L, 320L, 520L, 480L, 460L, 900L };
    private static final String[] FRAME_CAPTIONS = {
        "Nung đỏ phôi thép trên đe lò rèn Tetsuya...",
        "Tetsuya vung búa rèn lấy đà!",
        "Giáng búa — tia lửa và kim loại nóng bùng sáng!",
        "Tàn lửa đỏ rực bay khắp lò rèn...",
        "Tôi kiếm vào máng nước — hơi trắng bốc nghi ngút!",
        "Linh khí Tân Ước Bạch Lang tụ quanh lưỡi kiếm...",
        "Năng lượng Huyết Nguyệt hội tụ rực sáng!",
        "Kiếm Huyết Nguyệt đã hoàn thiện!"
    };

    private Bitmap forgeSheet;
    private Bitmap bloodMoonSwordBmp;
    private boolean loaded = false;

    private boolean visible = false;
    private boolean animDone = false;
    private boolean bagFullQueued = false;
    private int currentFrame = 0;
    private long frameStartMs = 0L;

    private final Rect srcRect = new Rect();
    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF stageRect = new RectF();
    private final RectF swordDstRect = new RectF();
    private final RectF btnLeftRect = new RectF();
    private final RectF btnRightRect = new RectF();

    private final Paint dimPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint captionPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public PostGameForgeOverlay() {
        dimPaint.setStyle(Paint.Style.FILL);
        dimPaint.setColor(0xC8080A12);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.2f);

        captionPaint.setTypeface(Typeface.DEFAULT_BOLD);
        captionPaint.setTextAlign(Paint.Align.CENTER);
        captionPaint.setColor(0xFFF3E7D0);
        captionPaint.setTextSize(7.4f);
    }

    public void loadIfNeeded(AssetManager assets) {
        if (loaded || assets == null) return;
        forgeSheet = decode(assets, "expansion/postgame40j/forge_tetsuya_anim_sheet.png");
        bloodMoonSwordBmp = decode(assets, "expansion/cde/swords/sword_5_huyet_nguyet.png");
        loaded = true;
    }

    public boolean isVisible() { return visible; }

    public void startForgingSequence(boolean queuedBecauseBagFull) {
        this.visible = true;
        this.animDone = false;
        this.bagFullQueued = queuedBecauseBagFull;
        this.currentFrame = 0;
        this.frameStartMs = System.currentTimeMillis();
    }

    public void close() {
        this.visible = false;
    }

    /** 4.0BK Fix1 (BUG-40BK-01/04): Strict 1-layer Back handling (never auto-equips). */
    public boolean onBackPressed(Listener listener) {
        if (!visible) return false;
        if (!animDone) {
            currentFrame = FRAME_COUNT - 1;
            animDone = true;
            if (listener != null) listener.onForgeAnimationFinished();
            return true;
        }
        close();
        if (listener != null) listener.onPlayerKeepInBag();
        return true;
    }

    public void layout(int vw, int vh) {
        float pw = Math.min(340f, vw - 24f);
        float ph = Math.min(206f, vh - 18f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.22f, py - 5f, px + pw * 0.78f, py + 15f);

        float stageSize = 122f;
        stageRect.set(px + (pw - stageSize) * 0.5f, py + 22f, px + (pw + stageSize) * 0.5f, py + 22f + stageSize);
        swordDstRect.set(stageRect.right + 12f, stageRect.top + 16f, stageRect.right + 56f, stageRect.bottom - 16f);

        float by = py + ph - 26f;
        float bw = 112f;
        btnLeftRect.set(px + (pw * 0.5f) - bw - 8f, by, px + (pw * 0.5f) - 8f, by + 18f);
        btnRightRect.set(px + (pw * 0.5f) + 8f, by, px + (pw * 0.5f) + bw + 8f, by + 18f);
    }

    public void update(Listener listener) {
        if (!visible || animDone) return;
        long now = System.currentTimeMillis();
        if (now - frameStartMs >= FRAME_DURATIONS_MS[currentFrame]) {
            if (currentFrame + 1 < FRAME_COUNT) {
                currentFrame++;
                frameStartMs = now;
            } else {
                animDone = true;
                if (listener != null) listener.onForgeAnimationFinished();
            }
        }
    }

    public void draw(Canvas c, int vw, int vh) {
        if (!visible || c == null) return;
        layout(vw, vh);

        c.drawRect(0f, 0f, vw, vh, dimPaint);
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
        }
        c.drawText("RÈN KIẾM HUYẾT NGUYỆT", ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        if (forgeSheet != null && !forgeSheet.isRecycled()) {
            srcRect.set(currentFrame * 256, 0, (currentFrame + 1) * 256, 256);
            c.drawBitmap(forgeSheet, srcRect, stageRect, bmpPaint);
        }
        if (animDone && bloodMoonSwordBmp != null && !bloodMoonSwordBmp.isRecycled()) {
            srcRect.set(0, 0, bloodMoonSwordBmp.getWidth(), bloodMoonSwordBmp.getHeight());
            c.drawBitmap(bloodMoonSwordBmp, srcRect, swordDstRect, bmpPaint);
        }

        String cap = (animDone && bagFullQueued)
                ? "Túi đầy 40/40 — Kiếm đã lưu an toàn vào Thưởng Chờ!"
                : FRAME_CAPTIONS[currentFrame];
        c.drawText(cap, panelRect.centerX(), stageRect.bottom + 15f, captionPaint);

        if (!animDone) {
            if (kit.isReady()) kit.drawButton(c, "btn_cancel", btnRightRect, false, false);
            titlePaint.setTextSize(7.2f);
            c.drawText("Bỏ qua", btnRightRect.centerX(), btnRightRect.centerY() + 2.4f, titlePaint);
            titlePaint.setTextSize(9.2f);
        } else if (bagFullQueued) {
            if (kit.isReady()) kit.drawButton(c, "btn_confirm", btnRightRect, false, false);
            titlePaint.setTextSize(7.2f);
            c.drawText("Đóng", btnRightRect.centerX(), btnRightRect.centerY() + 2.4f, titlePaint);
            titlePaint.setTextSize(9.2f);
        } else {
            if (kit.isReady()) {
                kit.drawButton(c, "btn_confirm", btnLeftRect, false, false);
                kit.drawButton(c, "btn_cancel", btnRightRect, false, false);
            }
            titlePaint.setTextSize(7.2f);
            c.drawText("Trang bị ngay", btnLeftRect.centerX(), btnLeftRect.centerY() + 2.4f, titlePaint);
            c.drawText("Để trong Túi", btnRightRect.centerX(), btnRightRect.centerY() + 2.4f, titlePaint);
            titlePaint.setTextSize(9.2f);
        }
    }

    /** Consumes all touches while visible (zero click-through). */
    public boolean handleTouchUp(float x, float y, Listener listener) {
        if (!visible) return false;
        if (!animDone) {
            if (btnRightRect.contains(x, y)) {
                currentFrame = FRAME_COUNT - 1;
                animDone = true;
                if (listener != null) listener.onForgeAnimationFinished();
            }
            return true;
        }
        if (bagFullQueued) {
            if (btnRightRect.contains(x, y)) {
                close();
                if (listener != null) listener.onPlayerKeepInBag();
            }
            return true;
        }
        if (btnLeftRect.contains(x, y)) {
            close();
            if (listener != null) listener.onPlayerChooseEquipBloodMoonSword();
            return true;
        }
        if (btnRightRect.contains(x, y)) {
            close();
            if (listener != null) listener.onPlayerKeepInBag();
            return true;
        }
        return true;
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
