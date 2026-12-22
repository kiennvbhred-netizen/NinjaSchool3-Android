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
 * 4.0K New-Game Difficulty Selection Screen (Java 8 Android Canvas, logical 240p).
 * Displays 3 HD illustrated Japanese Dark Fantasy cards (EASY / NORMAL / HARD),
 * defaults to NORMAL, uses UiArtKit frames/buttons, no Hiroya character art.
 */
public final class DifficultySelectOverlay {
    public interface Listener {
        void onDifficultyConfirmed(int difficultyLevel);
    }

    private static final String[] CARD_PATHS = {
        "expansion/difficulty/card_easy_dawn.png",
        "expansion/difficulty/card_normal_moon.png",
        "expansion/difficulty/card_hard_bloodmoon.png"
    };
    private static final String[] EMBLEM_PATHS = {
        "expansion/difficulty/icon_diff_easy.png",
        "expansion/difficulty/icon_diff_normal.png",
        "expansion/difficulty/icon_diff_hard.png"
    };
    private static final String[] TITLES = { "DỄ", "THƯỜNG", "KHÓ" };
    private static final String[] SUBTITLES = {
        "Cốt truyện thanh bình",
        "Trải nghiệm tiêu chuẩn",
        "Thử thách Huyết Nguyệt"
    };
    private static final String[] DESCS = {
        "Quái yếu hơn, báo đòn rộng",
        "Cân bằng chuẩn gốc & HD",
        "Boss chủ động, né đòn chuẩn"
    };
    private static final String[] REWARDS = {
        "EXP +20% • Xu +20%",
        "EXP 100% • Xu 100%",
        "EXP +10% • Xu +15%"
    };
    private static final int[] ACCENT_COLORS = { 0xFF2DD4BF, 0xFF60A5FA, 0xFFF43F5E };

    private boolean visible = false;
    private int selectedDifficulty = UnifiedDifficultyBridge.DIFF_NORMAL; // Default NORMAL
    private boolean assetsLoaded = false;

    private final Bitmap[] cardBitmaps = new Bitmap[3];
    private final Bitmap[] emblemBitmaps = new Bitmap[3];
    private final RectF[] cardRects = { new RectF(), new RectF(), new RectF() };
    private final RectF confirmRect = new RectF();
    private final Rect srcRect = new Rect();
    private final RectF tmpRect = new RectF();

    private final Paint bgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint borderPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint subPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint descPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint rewardPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint btnPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public DifficultySelectOverlay() {
        bgPaint.setStyle(Paint.Style.FILL);
        borderPaint.setStyle(Paint.Style.STROKE);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        subPaint.setTypeface(Typeface.DEFAULT_BOLD);
        subPaint.setTextAlign(Paint.Align.CENTER);
        subPaint.setColor(0xFFE2E8F0);
        subPaint.setTextSize(6.2f);

        descPaint.setTextAlign(Paint.Align.CENTER);
        descPaint.setColor(0xFFCBD5E1);
        descPaint.setTextSize(5.8f);

        rewardPaint.setTypeface(Typeface.DEFAULT_BOLD);
        rewardPaint.setTextAlign(Paint.Align.CENTER);
        rewardPaint.setColor(0xFFFDE68A);
        rewardPaint.setTextSize(6.0f);

        btnPaint.setTypeface(Typeface.DEFAULT_BOLD);
        btnPaint.setTextAlign(Paint.Align.CENTER);
        btnPaint.setColor(0xFFFFF8E1);
        btnPaint.setTextSize(8.2f);
    }

    public void loadAssets(AssetManager assets) {
        if (assetsLoaded || assets == null) return;
        for (int i = 0; i < 3; i++) {
            cardBitmaps[i] = decodeAsset(assets, CARD_PATHS[i]);
            emblemBitmaps[i] = decodeAsset(assets, EMBLEM_PATHS[i]);
        }
        assetsLoaded = true;
    }

    public void showForNewGame() {
        selectedDifficulty = UnifiedDifficultyBridge.DIFF_NORMAL; // Always default NORMAL
        visible = true;
    }

    public void hide() {
        visible = false;
    }

    public boolean isVisible() {
        return visible;
    }

    public int getSelectedDifficulty() {
        return selectedDifficulty;
    }

    public void render(Canvas canvas, float vw, float vh) {
        if (!visible) return;
        bgPaint.setColor(0xE60B0D14);
        canvas.drawRect(0f, 0f, vw, vh, bgPaint);

        // Header
        titlePaint.setTextSize(10.5f);
        titlePaint.setColor(0xFFFFE7B3);
        canvas.drawText("CHỌN ĐỘ KHÓ HÀNH TRÌNH", vw * 0.5f, 18f, titlePaint);

        float gap = 10f;
        float marginX = Math.max(16f, (vw - 360f) * 0.5f);
        float cardW = Math.min(114f, (vw - marginX * 2f - gap * 2f) / 3f);
        float totalW = cardW * 3f + gap * 2f;
        float startX = (vw - totalW) * 0.5f;
        float cardTop = 26f;
        float cardH = vh - 64f;

        for (int i = 0; i < 3; i++) {
            float x = startX + i * (cardW + gap);
            cardRects[i].set(x, cardTop, x + cardW, cardTop + cardH);
            boolean sel = (i == selectedDifficulty);

            // Card HD artwork background
            Bitmap card = cardBitmaps[i];
            if (card != null && !card.isRecycled()) {
                srcRect.set(0, 0, card.getWidth(), card.getHeight());
                canvas.drawBitmap(card, srcRect, cardRects[i], bmpPaint);
            } else {
                bgPaint.setColor(0xFF1A1D28);
                canvas.drawRect(cardRects[i], bgPaint);
            }

            // Dark readability scrim on lower half
            tmpRect.set(cardRects[i].left, cardRects[i].top + cardH * 0.48f, cardRects[i].right, cardRects[i].bottom);
            bgPaint.setColor(sel ? 0xCC111521 : 0xD80A0C12);
            canvas.drawRect(tmpRect, bgPaint);

            // Selection glow frame
            borderPaint.setStrokeWidth(sel ? 2.4f : 1.0f);
            borderPaint.setColor(sel ? ACCENT_COLORS[i] : 0xAA8C734B);
            canvas.drawRect(cardRects[i], borderPaint);

            // Emblem medallion
            Bitmap emb = emblemBitmaps[i];
            float embSize = 32f;
            float cx = cardRects[i].centerX();
            float embTop = cardRects[i].top + cardH * 0.34f;
            if (emb != null && !emb.isRecycled()) {
                srcRect.set(0, 0, emb.getWidth(), emb.getHeight());
                tmpRect.set(cx - embSize * 0.5f, embTop, cx + embSize * 0.5f, embTop + embSize);
                canvas.drawBitmap(emb, srcRect, tmpRect, bmpPaint);
            }

            // Card text
            titlePaint.setTextSize(9.0f);
            titlePaint.setColor(sel ? ACCENT_COLORS[i] : 0xFFFFF1D0);
            canvas.drawText(TITLES[i], cx, embTop + embSize + 12f, titlePaint);
            canvas.drawText(SUBTITLES[i], cx, embTop + embSize + 22f, subPaint);
            canvas.drawText(DESCS[i], cx, embTop + embSize + 32f, descPaint);
            canvas.drawText(REWARDS[i], cx, cardRects[i].bottom - 7f, rewardPaint);
        }

        // Confirm button using UiArtKit
        float btnW = 132f;
        float btnH = 24f;
        confirmRect.set((vw - btnW) * 0.5f, vh - 30f, (vw + btnW) * 0.5f, vh - 6f);
        if (UiArtKit.shared().isReady()) UiArtKit.shared().drawButton(canvas,"btn_confirm",confirmRect,false,false); else {
            bgPaint.setColor(0xFF7F1D1D);
            canvas.drawRect(confirmRect, bgPaint);
            borderPaint.setStrokeWidth(1.4f);
            borderPaint.setColor(0xFFD9B26F);
            canvas.drawRect(confirmRect, borderPaint);
        }
        canvas.drawText("XÁC NHẬN • " + TITLES[selectedDifficulty], confirmRect.centerX(), confirmRect.centerY() + 3f, btnPaint);
    }

    public boolean handleTap(float lx, float ly, Listener listener) {
        if (!visible) return false;
        for (int i = 0; i < 3; i++) {
            if (cardRects[i].contains(lx, ly)) {
                selectedDifficulty = i;
                Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_SELECT);
                return true;
            }
        }
        if (confirmRect.contains(lx, ly)) {
            Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_CONFIRM);
            visible = false;
            if (listener != null) {
                listener.onDifficultyConfirmed(selectedDifficulty);
            }
            return true;
        }
        return true; // Modal consumes all taps (zero click-through)
    }

    private static Bitmap decodeAsset(AssetManager assets, String path) {
        InputStream in = null;
        try {
            in = assets.open(path);
            return BitmapFactory.decodeStream(in);
        } catch (Throwable ignored) {
            return null;
        } finally {
            if (in != null) {
                try { in.close(); } catch (Throwable ignored) {}
            }
        }
    }
}
