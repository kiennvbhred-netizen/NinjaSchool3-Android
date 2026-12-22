package local.ns3.expansion;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0I Unified Settings & Controls Overlay (Java 8 Android Canvas, logical 240p).
 * Controls: Classic/HD, SFX, BGM, Graphics Quality, VFX, HUD Opacity (50..100%),
 * Control Scale (85..120%), and Restore Defaults.
 * Persists via UnifiedUiPrefs without ever modifying character save data.
 */
public final class UnifiedUiSettingsOverlay {
    public interface Listener {
        void onPrefsChanged(UnifiedUiPrefs prefs);
        default void onOpenDifficultySettings() {}
    }

    private static final int ROW_COUNT = 7;
    private static final String[] ROW_LABELS = {
        "Chế độ hình ảnh",
        "Âm lượng hiệu ứng (SFX)",
        "Âm lượng nhạc nền (BGM)",
        "Chất lượng đồ họa",
        "Hiệu ứng chiến đấu (VFX)",
        "Độ mờ HUD",
        "Kích thước nút điều khiển"
    };
    private static final String[] QUALITY_LABELS = { "Thấp", "Trung bình", "Cao" };

    private boolean visible = false;
    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF[] minusRects = new RectF[ROW_COUNT];
    private final RectF[] plusRects = new RectF[ROW_COUNT];
    private final RectF[] valueRects = new RectF[ROW_COUNT];
    private final RectF diffRect = new RectF();
    private final RectF restoreRect = new RectF();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint valPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiSettingsOverlay() {
        for (int i = 0; i < ROW_COUNT; i++) {
            minusRects[i] = new RectF();
            plusRects[i] = new RectF();
            valueRects[i] = new RectF();
        }
        fillPaint.setStyle(Paint.Style.FILL);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);
        labelPaint.setTextAlign(Paint.Align.LEFT);
        labelPaint.setColor(0xFFE5DAC4);
        labelPaint.setTextSize(7.4f);

        valPaint.setTypeface(Typeface.DEFAULT_BOLD);
        valPaint.setTextAlign(Paint.Align.CENTER);
        valPaint.setColor(0xFFFFEAB5);
        valPaint.setTextSize(7.4f);
    }

    public boolean isVisible() { return visible; }
    public void open() { this.visible = true; }
    public void close() { this.visible = false; }

    public void layout(int vw, int vh) {
        float pw = Math.min(344f, vw - 26f);
        float ph = Math.min(208f, vh - 16f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.25f, py - 5f, px + pw * 0.75f, py + 15f);
        closeRect.set(px + pw - 24f, py + 4f, px + pw - 4f, py + 24f);

        float top = py + 22f;
        float rowH = 21.5f;
        float ctrlRight = px + pw - 16f;
        for (int i = 0; i < ROW_COUNT; i++) {
            float ry = top + i * rowH;
            plusRects[i].set(ctrlRight - 22f, ry, ctrlRight, ry + 16.5f);
            valueRects[i].set(ctrlRight - 92f, ry, ctrlRight - 26f, ry + 16.5f);
            minusRects[i].set(ctrlRight - 118f, ry, ctrlRight - 96f, ry + 16.5f);
        }
        diffRect.setEmpty();
        if (UnifiedDifficultyBridge.isFeatureActive()) {
            diffRect.set(px+24,py+ph-26,px+pw/2-4,py+ph-8);
            restoreRect.set(px+pw/2+4,py+ph-26,px+pw-24,py+ph-8);
        } else restoreRect.set(px + (pw - 132f) * 0.5f, py + ph - 26f, px + (pw + 132f) * 0.5f, py + ph - 8f);
    }

    public void draw(Canvas c, UnifiedUiPrefs prefs, int vw, int vh) {
        if (!visible || c == null || prefs == null) return;
        layout(vw, vh);

        fillPaint.setColor(0xB8090B14);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 16f, 255);
        }
        c.drawText("CÀI ĐẶT & ĐIỀU KHIỂN", ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        for (int i = 0; i < ROW_COUNT; i++) {
            float cy = minusRects[i].centerY();
            c.drawText(ROW_LABELS[i], panelRect.left + 16f, cy + 2.6f, labelPaint);
            if (kit.isReady()) {
                kit.drawButton(c, "btn_cancel", minusRects[i], false, false);
                kit.drawButton(c, "btn_confirm", plusRects[i], false, false);
                kit.drawNameplate(c, valueRects[i]);
            }
            valPaint.setColor(0xFFFFF5DF);
            c.drawText("-", minusRects[i].centerX(), cy + 2.6f, valPaint);
            c.drawText("+", plusRects[i].centerX(), cy + 2.6f, valPaint);
            valPaint.setColor(0xFFFFEAB5);
            c.drawText(formatValue(prefs, i), valueRects[i].centerX(), cy + 2.6f, valPaint);
        }

        if (kit.isReady()) kit.drawButton(c, "btn_cancel", restoreRect, false, false);
        titlePaint.setTextSize(7.4f);
        if (!diffRect.isEmpty()) {
            kit.drawButton(c,"btn_confirm",diffRect,false,false);
            int level=UnifiedDifficultyBridge.nativeGetActiveDifficulty();
            c.drawText(level==0?"Độ khó · Dễ":level==2?"Độ khó · Khó":"Độ khó · Thường",diffRect.centerX(),diffRect.centerY()+2.5f,titlePaint);
        }
        c.drawText("Khôi phục mặc định", restoreRect.centerX(), restoreRect.centerY() + 2.5f, titlePaint);
        titlePaint.setTextSize(9.5f);
    }

    private String formatValue(UnifiedUiPrefs p, int row) {
        switch (row) {
            case 0: return p.hdMode ? "HD" : "Classic";
            case 1: return p.sfxVolume + "%";
            case 2: return p.bgmVolume + "%";
            case 3: return QUALITY_LABELS[Math.max(0, Math.min(2, p.graphicsQuality))];
            case 4: return p.vfxEnabled ? "Bật" : "Tắt";
            case 5: return p.hudOpacityPct + "%";
            case 6: return p.controlScalePct + "%";
            default: return "";
        }
    }

    public boolean handleTouchUp(float x, float y, Context ctx, UnifiedUiPrefs prefs, Listener listener) {
        if (!visible || prefs == null) return false;
        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            close();
            return true;
        }
        if(diffRect.contains(x,y) && listener!=null){listener.onOpenDifficultySettings(); return false;}
        if (restoreRect.contains(x, y)) {
            prefs.restoreDefaults(ctx);
            if (listener != null) listener.onPrefsChanged(prefs);
            return false;
        }
        for (int i = 0; i < ROW_COUNT; i++) {
            int dir = 0;
            if (minusRects[i].contains(x, y)) dir = -1;
            else if (plusRects[i].contains(x, y)) dir = 1;
            else if (valueRects[i].contains(x, y) && (i == 0 || i == 4)) dir = 1;
            if (dir != 0) {
                applyStep(prefs, i, dir);
                prefs.save(ctx);
                if (listener != null) listener.onPrefsChanged(prefs);
                return false;
            }
        }
        return false;
    }

    private static void applyStep(UnifiedUiPrefs p, int row, int dir) {
        switch (row) {
            case 0: p.hdMode = !p.hdMode; break;
            case 1: p.sfxVolume = clamp(p.sfxVolume + dir * 10, 0, 100); break;
            case 2: p.bgmVolume = clamp(p.bgmVolume + dir * 10, 0, 100); break;
            case 3: p.graphicsQuality = clamp(p.graphicsQuality + dir, 0, 2); break;
            case 4: p.vfxEnabled = !p.vfxEnabled; break;
            case 5: p.hudOpacityPct = clamp(p.hudOpacityPct + dir * 5, 50, 100); break;
            case 6: p.controlScalePct = clamp(p.controlScalePct + dir * 5, 85, 120); break;
            default: break;
        }
    }

    private static int clamp(int v, int lo, int hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
}
