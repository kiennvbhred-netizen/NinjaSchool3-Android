package local.ns3.expansion;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * Compact Graphics & VFX Settings + opt-in Adaptive Quality + optional FPS overlay.
 * Persisted in dedicated SharedPreferences ("hn_exp_gfx_prefs"), strictly isolated
 * from base-game rms_* storage.
 */
public final class GraphicsSettings {
    private static final String PREFS_NAME = "hn_exp_gfx_prefs";

    public int gfxQuality = EnvironmentRenderer.QUALITY_MED; // 0=Thap, 1=TB, 2=Cao
    public boolean weatherEnabled = true;
    public boolean screenShakeEnabled = true;
    public boolean afterimagesEnabled = true;
    public boolean skillVfxFull = true;
    public boolean damagePopupsEnabled = true;
    public boolean adaptiveQuality = false; // Default OFF per spec
    public boolean showFps = false;

    public boolean open = false;

    // Adaptive quality rolling frame-time EMA (zero allocation)
    private float emaDt = 1f / 60f;
    private int adaptiveDrop = 0; // 0 = none, 1 = -1 decor tier, 2 = -2 decor tier
    private int lowFpsFrames = 0;
    private int highFpsFrames = 0;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF panelRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF resetRect = new RectF();
    private final RectF[] rowRects = new RectF[8];

    private static final String[] Q_NAMES = { "Thấp", "Trung bình", "Cao" };
    private static final String[] Q_SHORT = { "ĐH:Thấp", "ĐH:TB", "ĐH:Cao" };

    public GraphicsSettings() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
        for (int i = 0; i < rowRects.length; i++) rowRects[i] = new RectF();
    }

    public void load(Context ctx) {
        if (ctx == null) return;
        SharedPreferences sp = ctx.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        gfxQuality = Math.max(0, Math.min(2, sp.getInt("gfxQuality", EnvironmentRenderer.QUALITY_MED)));
        weatherEnabled = sp.getBoolean("weatherEnabled", true);
        screenShakeEnabled = sp.getBoolean("screenShakeEnabled", true);
        afterimagesEnabled = sp.getBoolean("afterimagesEnabled", true);
        skillVfxFull = sp.getBoolean("skillVfxFull", true);
        damagePopupsEnabled = sp.getBoolean("damagePopupsEnabled", true);
        adaptiveQuality = sp.getBoolean("adaptiveQuality", false);
        showFps = sp.getBoolean("showFps", false);
    }

    public void save(Context ctx) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE).edit()
                .putInt("gfxQuality", gfxQuality)
                .putBoolean("weatherEnabled", weatherEnabled)
                .putBoolean("screenShakeEnabled", screenShakeEnabled)
                .putBoolean("afterimagesEnabled", afterimagesEnabled)
                .putBoolean("skillVfxFull", skillVfxFull)
                .putBoolean("damagePopupsEnabled", damagePopupsEnabled)
                .putBoolean("adaptiveQuality", adaptiveQuality)
                .putBoolean("showFps", showFps)
                .apply();
    }

    public void resetDefaults(Context ctx) {
        gfxQuality = EnvironmentRenderer.QUALITY_MED;
        weatherEnabled = true;
        screenShakeEnabled = true;
        afterimagesEnabled = true;
        skillVfxFull = true;
        damagePopupsEnabled = true;
        adaptiveQuality = false;
        showFps = false;
        adaptiveDrop = 0;
        save(ctx);
    }

    public String getShortLabel() {
        return Q_SHORT[Math.max(0, Math.min(2, gfxQuality))];
    }

    public void recordFrameDt(float dt) {
        if (dt <= 0.0005f || dt > 0.25f) return;
        emaDt = emaDt * 0.90f + dt * 0.10f;
        if (!adaptiveQuality) {
            adaptiveDrop = 0;
            lowFpsFrames = 0;
            highFpsFrames = 0;
            return;
        }
        if (emaDt > 0.0235f) { // < ~42.5 FPS
            lowFpsFrames++;
            highFpsFrames = 0;
            if (lowFpsFrames >= 45 && adaptiveDrop < 2) {
                adaptiveDrop++;
                lowFpsFrames = 0;
            }
        } else if (emaDt < 0.0185f) { // > ~54 FPS
            highFpsFrames++;
            lowFpsFrames = 0;
            if (highFpsFrames >= 90 && adaptiveDrop > 0) {
                adaptiveDrop--;
                highFpsFrames = 0;
            }
        }
    }

    public int getCurrentFps() {
        return Math.max(1, Math.min(120, Math.round(1f / Math.max(0.008f, emaDt))));
    }

    /**
     * Effective tier for decorative VFX (weather, fog, embers, afterimages).
     * Never hides danger zones, telegraphs, projectiles, or hit feedback.
     */
    public int effectiveDecorQuality() {
        return Math.max(0, gfxQuality - (adaptiveQuality ? adaptiveDrop : 0));
    }

    public boolean allowShake() {
        return screenShakeEnabled && gfxQuality > EnvironmentRenderer.QUALITY_LOW;
    }

    public boolean allowAfterimages() {
        return afterimagesEnabled && effectiveDecorQuality() > EnvironmentRenderer.QUALITY_LOW;
    }

    public boolean onTouch(Context ctx, float lx, float ly, boolean down) {
        if (!open) return false;
        if (!down) return true;
        if (closeRect.contains(lx, ly) || !panelRect.contains(lx, ly)) {
            open = false;
            return true;
        }
        if (resetRect.contains(lx, ly)) {
            resetDefaults(ctx);
            return true;
        }
        for (int i = 0; i < rowRects.length; i++) {
            if (rowRects[i].contains(lx, ly)) {
                switch (i) {
                    case 0: gfxQuality = (gfxQuality + 1) % 3; break;
                    case 1: weatherEnabled = !weatherEnabled; break;
                    case 2: screenShakeEnabled = !screenShakeEnabled; break;
                    case 3: afterimagesEnabled = !afterimagesEnabled; break;
                    case 4: skillVfxFull = !skillVfxFull; break;
                    case 5: damagePopupsEnabled = !damagePopupsEnabled; break;
                    case 6: adaptiveQuality = !adaptiveQuality; adaptiveDrop = 0; break;
                    case 7: showFps = !showFps; break;
                }
                save(ctx);
                return true;
            }
        }
        return true;
    }

    public void renderPanel(Canvas c, int w, int h) {
        if (!open) return;
        p.setColor(0x99060812);
        c.drawRect(0f, 0f, w, h, p);

        float pw = Math.min(286f, w - 28f);
        float ph = 188f;
        float left = (w - pw) * 0.5f;
        float top = (h - ph) * 0.5f;
        panelRect.set(left, top, left + pw, top + ph);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawDivider(c, left + 14f, left + pw - 14f, top + 22f, 5f);
            kit.drawIconFit(c, "ico_settings", left + 16f, top + 13.5f, 12f, 245);
        } else {
            p.setColor(0xf20e1526);
            c.drawRoundRect(panelRect, 10f, 10f, p);
        }
        p.setStyle(Paint.Style.FILL);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(9.0f);
        p.setColor(0xffffe6a8);
        c.drawText("CÀI ĐẶT ĐỒ HỌA & HIỆU ỨNG", left + (kit.isReady() ? 25f : 10f), top + 16.5f, p);

        closeRect.set(left + pw - 24f, top + 5f, left + pw - 6f, top + 23f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", closeRect, 248);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 11f, 245);
        } else {
            p.setColor(0xff7f1d1d);
            c.drawRoundRect(closeRect, 4f, 4f, p);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.4f);
            p.setColor(0xffffffff);
            c.drawText("✕", closeRect.centerX(), closeRect.centerY() + 3f, p);
        }

        // 2-column compact grid of 8 toggles
        String[] labels = {
            "Chất lượng", "Thời tiết", "Rung màn hình", "Tàn ảnh",
            "Hiệu ứng kỹ năng", "Số sát thương", "Tự động tối ưu", "Hiển thị FPS"
        };
        String[] vals = {
            Q_NAMES[gfxQuality],
            weatherEnabled ? "Bật" : "Tắt",
            screenShakeEnabled ? "Bật" : "Tắt",
            afterimagesEnabled ? "Bật" : "Tắt",
            skillVfxFull ? "Đầy đủ" : "Giản lược",
            damagePopupsEnabled ? "Bật" : "Tắt",
            adaptiveQuality ? "Bật" : "Tắt",
            showFps ? "Bật" : "Tắt"
        };
        boolean[] on = {
            gfxQuality > 0, weatherEnabled, screenShakeEnabled, afterimagesEnabled,
            skillVfxFull, damagePopupsEnabled, adaptiveQuality, showFps
        };

        float colW = (pw - 24f) * 0.5f;
        float rowH = 29f;
        float startY = top + 26f;
        for (int i = 0; i < 8; i++) {
            int col = i % 2;
            int row = i / 2;
            float rx = left + 8f + col * (colW + 8f);
            float ry = startY + row * (rowH + 4f);
            rowRects[i].set(rx, ry, rx + colW, ry + rowH);
            if (kit.isReady()) {
                kit.drawTab(c, rowRects[i], on[i]);
            } else {
                p.setColor(on[i] ? 0xe0172b45 : 0xe01a1f2c);
                c.drawRoundRect(rowRects[i], 6f, 6f, p);
            }
            p.setStyle(Paint.Style.FILL);

            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(7.1f);
            p.setColor(0xffcbd5e1);
            c.drawText(labels[i], rx + 6f, ry + 11.5f, p);

            p.setTextSize(7.6f);
            p.setColor(on[i] ? 0xff7dd3fc : 0xff94a3b8);
            c.drawText(vals[i], rx + 6f, ry + 23f, p);
        }

        // Bottom reset button
        resetRect.set(left + pw * 0.5f - 62f, top + ph - 25f, left + pw * 0.5f + 62f, top + ph - 6f);
        if (kit.isReady()) {
            kit.drawButton(c, "btn_cancel", resetRect, false, false);
        } else {
            p.setColor(0xe0334155);
            c.drawRoundRect(resetRect, 5f, 5f, p);
        }
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(7.5f);
        p.setColor(0xffffe4a0);
        c.drawText("Khôi phục mặc định", resetRect.centerX(), resetRect.centerY() + 2.6f, p);
    }

    public void drawFpsCounter(Canvas c, int w) {
        if (!showFps) return;
        int fps = getCurrentFps();
        float x = w - 44f;
        float y = 42f;
        p.setColor(0xb80b1220);
        c.drawRoundRect(x - 2f, y - 9f, x + 40f, y + 3f, 4f, 4f, p);
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.5f);
        p.setColor(fps >= 52 ? 0xff4ade80 : (fps >= 38 ? 0xfffacc15 : 0xfff87171));
        c.drawText(fps + " FPS", x + 2f, y, p);
    }
}
