package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;

/**
 * Combat HUD renderer (Dot 3.6UI Japanese Dark Fantasy Art Overhaul):
 * - Top-left Hero HP, MP, Rage / Awakening plaque using AI-painted hud_hero_frame & bar fills
 * - Top-right Combo Hit Counter with crimson-gold ink styling
 * - Top-center / Bottom-center Boss HP bars (Wolf, Spider Queen, Ancient Guardian, Wolf God)
 *   using AI-painted hud_boss_frame, Oni boss emblem & textured bar fills while strictly
 *   preserving all Codex 3.5B6 / 3.6C safe-zone coordinates and phase threshold tick marks
 * - Animated "NÉ HOÀN HẢO!" ribbon banner
 * - Lacquered Defeat Screen overlay with forged action buttons
 */
public final class CombatHud {
    private final RectF rTmp = new RectF();
    private final RectF rBar = new RectF();
    private final RectF rRibbon = new RectF();

    public void drawHeroBars(Canvas c, Paint p, int[] d) {
        int hp = d[4], maxHp = Math.max(1, d[5]);
        int mp = d[6], maxMp = Math.max(1, d[7]);
        int lv = d[8];
        int rage = d[25];
        int awakenMs = d[26];
        UiArtKit kit = UiArtKit.shared();

        // Outer forged dark-iron & crimson lacquer status frame (keeps exact top-left footprint)
        rTmp.set(4f, 4f, 134f, 47f);
        if (kit.isReady()) {
            kit.drawRegion(c, "hud_hero_frame", rTmp, 250);
            if (awakenMs > 0) {
                kit.drawIconFit(c, "ico_starburst", 131f, 8f, 13f, 240);
            }
        } else {
            p.setColor(0xB80A0C16);
            c.drawRoundRect(rTmp, 5f, 5f, p);
        }

        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.1f);
        int awTenths = awakenMs / 100;
        String title = awakenMs > 0
                ? ("LV." + lv + " THỨC TỈNH " + (awTenths / 10) + "." + (awTenths % 10) + "s")
                : ("LV." + lv + "  HP " + hp + "/" + maxHp);
        p.setColor(0xD8080406);
        c.drawText(title, 22.6f, 12.6f, p);
        p.setColor(awakenMs > 0 ? 0xFFFF9DB0 : 0xFFF5E6C8);
        c.drawText(title, 22f, 12.0f, p);

        // HP bar (AI lacquer blood fill)
        drawTexturedBar(c, p, kit, "bar_fill_hp", 20.0f, 16.5f, 106f, 6.0f,
                hp / (float) maxHp, 0xFFDC2626, 0xCC240A0E);
        // MP bar (AI spirit azure fill)
        drawTexturedBar(c, p, kit, "bar_fill_mp", 20.0f, 24.5f, 106f, 5.2f,
                mp / (float) maxMp, 0xFF38BDF8, 0xCC0D1E30);

        // Rage bar (0-100) OR smooth animated Awakening 8s countdown bar
        if (awakenMs > 0) {
            float awRatio = Math.max(0f, Math.min(1f, awakenMs / 8000f));
            int pulseCol = ((awakenMs / 180) % 2 == 0) ? 0xFFFF244C : 0xFFFF6B81;
            drawTexturedBar(c, p, kit, "bar_fill_awaken", 20.0f, 32.0f, 106f, 5.0f,
                    awRatio, pulseCol, 0xCC280A18);
            p.setTextAlign(Paint.Align.RIGHT);
            p.setTextSize(6.0f);
            p.setColor(0xFFFFD6E0);
            c.drawText("THỨC TỈNH " + (awTenths / 10) + "." + (awTenths % 10) + "s", 124.5f, 43.2f, p);
        } else {
            int rageCol = (rage >= 100) ? 0xFFFF2E55 : 0xFFF59E0B;
            drawTexturedBar(c, p, kit, rage >= 100 ? "bar_fill_awaken" : "bar_fill_rage",
                    20.0f, 32.0f, 106f, 5.0f, rage / 100f, rageCol, 0xCC24120C);
            p.setTextAlign(Paint.Align.RIGHT);
            p.setTextSize(6.0f);
            p.setColor(rage >= 100 ? 0xFFFFE699 : 0xFFE2D3B8);
            c.drawText("NỘ " + rage + "%", 124.5f, 43.2f, p);
        }
    }

    private void drawTexturedBar(Canvas c, Paint p, UiArtKit kit, String fillKey,
                                 float x, float y, float w, float h, float ratio, int fallbackFg, int bg) {
        float clamped = Math.max(0f, Math.min(1f, ratio));
        p.setStyle(Paint.Style.FILL);
        p.setColor(bg);
        c.drawRect(x, y, x + w, y + h, p);
        if (clamped > 0.002f) {
            if (kit.isReady() && kit.hasRegion(fillKey)) {
                rBar.set(x, y, x + w, y + h);
                kit.drawBarFill(c, fillKey, rBar, clamped, 255);
            } else {
                p.setColor(fallbackFg);
                c.drawRect(x, y, x + w * clamped, y + h, p);
            }
        }
    }

    public void drawComboCounter(Canvas c, Paint p, int w, int comboHits) {
        if (comboHits < 2) return;
        float x = w - 14f;
        float y = 78f;
        int col = comboHits >= 20 ? 0xFFFF4D6D : (comboHits >= 10 ? 0xFFFBBF24 : (comboHits >= 5 ? 0xFF7CE8FF : 0xFFFDF5E6));
        p.setTextAlign(Paint.Align.RIGHT);
        p.setTextSize(comboHits >= 10 ? 15f : 12.5f);
        p.setColor(0xE00A050A);
        c.drawText(comboHits + " HIT", x + 1.1f, y + 1.1f, p);
        p.setColor(col);
        c.drawText(comboHits + " HIT", x, y, p);
    }

    public void drawPerfectDodgeBanner(Canvas c, Paint p, int w, int bannerMs) {
        if (bannerMs <= 0) return;
        float t = Math.min(1f, bannerMs / 900f);
        float popScale = (t > 0.82f) ? (1.16f - (1f - t) * 0.85f) : 1.0f;
        int alpha = (t < 0.25f) ? (int) (t / 0.25f * 255f) : 255;
        float cx = w * 0.5f;
        float cy = 52.5f - (1f - t) * 4f;
        UiArtKit kit = UiArtKit.shared();

        c.save();
        c.translate(cx, cy);
        c.scale(popScale, popScale);
        rRibbon.set(-66f, -12f, 66f, 12f);
        if (kit.isReady()) {
            kit.drawNineSlice(c, "title_ribbon", rRibbon, alpha);
        } else {
            p.setColor(((int) (alpha * 0.82f) << 24) | 0x000D2338);
            c.drawRoundRect(rRibbon, 6f, 6f, p);
        }
        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(9.2f);
        p.setColor((alpha << 24) | 0x001A080C);
        c.drawText("NÉ HOÀN HẢO!", 0.6f, 3.6f, p);
        p.setColor((alpha << 24) | 0x00FFF2CC);
        c.drawText("NÉ HOÀN HẢO!", 0f, 3.1f, p);
        c.restore();
    }

    private void drawBossFrameBase(Canvas c, Paint p, float x0, float y0, float bw, float h,
                                   String label, String hpText, float ratio,
                                   String barKey, int fallbackFg, int bg, int titleCol,
                                   boolean drawTicks) {
        UiArtKit kit = UiArtKit.shared();
        rTmp.set(x0 - 10f, y0 - 6f, x0 + bw + 10f, y0 + h + 4f);
        if (kit.isReady()) {
            kit.drawRegion(c, "hud_boss_frame", rTmp, 252);
            kit.drawIconFit(c, "ico_boss_oni", x0 + 5.5f, y0 + 2.5f, 12.5f, 245);
        } else {
            p.setColor(0xD8140A14);
            c.drawRoundRect(rTmp, 5f, 5f, p);
        }

        float textLeft = kit.isReady() ? (x0 + 13.5f) : x0;
        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.RIGHT);
        p.setTextSize(7.1f);
        float hpW = p.measureText(hpText);
        p.setColor(0xE0080406);
        c.drawText(hpText, x0 + bw + 0.5f, y0 + 5.9f, p);
        p.setColor(0xFFF5E6C8);
        c.drawText(hpText, x0 + bw, y0 + 5.5f, p);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.9f);
        float available = Math.max(24f, (x0 + bw - hpW - 5f) - textLeft);
        float lblW = Math.max(1f, p.measureText(label));
        p.setTextSize(7.9f * Math.min(1f, available / lblW));
        p.setColor(0xE0080406);
        c.drawText(label, textLeft + 0.5f, y0 + 5.9f, p);
        p.setColor(titleCol);
        c.drawText(label, textLeft, y0 + 5.5f, p);

        drawTexturedBar(c, p, kit, barKey, x0, y0 + 9.5f, bw, 8.6f, ratio, fallbackFg, bg);

        if (drawTicks) {
            p.setColor(0xE6FEF08A);
            float markP2 = x0 + bw * 0.70f;
            float markP3 = x0 + bw * 0.35f;
            c.drawRect(markP2 - 0.8f, y0 + 9.0f, markP2 + 0.8f, y0 + 18.6f, p);
            c.drawRect(markP3 - 0.8f, y0 + 9.0f, markP3 + 0.8f, y0 + 18.6f, p);
        }
    }

    // Use the gap between hero status and the Menu button, including both frames.
    private static float bossWidth(int w, float heroRight) {
        return Math.min(232f, w - 161f - (heroRight + 14f));
    }

    public void drawBossHud(Canvas c, Paint p, int w, float galleryRight, int bossHp, int bossMaxHp, int bossPhase, int bossWeakMs) {
        if (bossMaxHp <= 0 || bossHp <= 0) return;
        float bw = bossWidth(w, galleryRight);
        boolean narrow = bw < 95f;
        if (narrow) bw = Math.min(208f, w - 36f);
        float x0 = narrow ? (w - bw) * 0.5f : galleryRight + 14f + Math.max(0f, (w - 161f - galleryRight - 14f - bw) * 0.5f);
        float y0 = narrow ? 55f : 12f;

        String label = "SÓI HUYẾT NGUYỆT [P" + bossPhase + "]" + (bossWeakMs > 0 ? " - SUY YẾU!" : "");
        String hpText = bossHp + "/" + bossMaxHp;
        String barKey = bossWeakMs > 0 ? "bar_fill_rage" : "bar_fill_hp";
        int titleCol = bossWeakMs > 0 ? 0xFFFDE047 : 0xFFFECDD3;
        drawBossFrameBase(c, p, x0, y0, bw, 22f, label, hpText, bossHp / (float) bossMaxHp,
                barKey, bossPhase >= 3 ? 0xFFFF1E42 : 0xFFE11D48, 0xCC240B12, titleCol, false);
    }

    public static float getSpiderQueenHudBottomY(int w, float galleryRight) {
        return (bossWidth(w, galleryRight) < 95f ? 55f : 12f) + 23f;
    }

    public void drawSpiderQueenHud(Canvas c, Paint p, int w, float galleryRight, int bossHp, int bossMaxHp, int bossPhase, int bossWeakMs) {
        if (bossMaxHp <= 0 || bossHp <= 0) return;
        float bw = bossWidth(w, galleryRight);
        boolean narrow = bw < 95f;
        if (narrow) bw = Math.min(208f, w - 36f);
        float x0 = narrow ? (w - bw) * 0.5f : galleryRight + 14f + Math.max(0f, (w - 161f - galleryRight - 14f - bw) * 0.5f);
        float y0 = narrow ? 55f : 12f;

        int clampedPhase = Math.max(1, Math.min(3, bossPhase));
        String label = "JORŌGUMO – NỮ VƯƠNG TƠ ĐỘC [P" + clampedPhase + "/3]" + (bossWeakMs > 0 ? " • SUY YẾU!" : "");
        String hpText = bossHp + "/" + bossMaxHp;
        String barKey = bossWeakMs > 0 ? "bar_fill_rage" : (clampedPhase >= 3 ? "bar_fill_hp" : "bar_fill_awaken");
        int barFg = bossWeakMs > 0 ? 0xFFF59E0B : (clampedPhase == 1 ? 0xFFA855F7 : (clampedPhase == 2 ? 0xFFC026D3 : 0xFFE11D48));
        int titleCol = bossWeakMs > 0 ? 0xFFFDE047 : 0xFFF3E8FF;
        drawBossFrameBase(c, p, x0, y0, bw, 23f, label, hpText, bossHp / (float) bossMaxHp,
                barKey, barFg, 0xCC200C2C, titleCol, true);
    }

    public void drawAncientGuardianHud(Canvas c, Paint p, int w, float galleryRight,
                                       int bossHp, int bossMaxHp, int bossPhase, int bossState, int bossWeakMs) {
        if (bossMaxHp <= 0 || bossHp <= 0) return;
        // Keep the guardian's silhouette visible between the two bottom control groups.
        float bw = bossWidth(w, galleryRight);
        boolean narrow = bw < 95f;
        if (narrow) bw = Math.min(208f, w - 36f);
        float x0 = narrow ? (w - bw) * 0.5f : galleryRight + 14f + Math.max(0f, (w - 161f - galleryRight - 14f - bw) * 0.5f);
        float y0 = narrow ? 55f : 12f;

        int clampedPhase = Math.max(1, Math.min(3, bossPhase));
        boolean isUlt = (bossState == NativeExpansion.AI_ULT_CHARGE || bossState == NativeExpansion.AI_ULT_BLAST);
        boolean isGuard = (bossState == NativeExpansion.AI_GUARD);
        String statusTag = isUlt ? " • TẤT SÁT!" : (bossWeakMs > 0 ? " • SUY YẾU!" : (isGuard ? " • KIM GIÁP" : ""));
        String label = "HỘ VỆ CỔ ĐẠI [P" + clampedPhase + "/3]" + statusTag;
        String hpText = bossHp + "/" + bossMaxHp;
        String barKey = (bossWeakMs > 0 || clampedPhase == 1) ? "bar_fill_rage" : "bar_fill_hp";
        int barFg = bossWeakMs > 0 ? 0xFFF59E0B : (clampedPhase == 1 ? 0xFFD97706 : (clampedPhase == 2 ? 0xFFEA580C : 0xFFE11D48));
        int titleCol = isUlt ? 0xFFFFCDD2 : (bossWeakMs > 0 ? 0xFFFDE047 : 0xFFFEF3C7);
        drawBossFrameBase(c, p, x0, y0, bw, 23f, label, hpText, bossHp / (float) bossMaxHp,
                barKey, barFg, 0xCC260E14, titleCol, true);
    }

    // 3.5B6E2: Dedicated Boss Sói Thần HUD (Map 112 Huyết Đàn, bottom-center, never overlaps Hero HUD or map banner)
    public void drawWolfGodHud(Canvas c, Paint p, int w, float galleryRight,
                               int bossHp, int bossMaxHp, int bossPhase, int bossState, int bossWeakMs) {
        if (bossMaxHp <= 0 || bossHp <= 0) return;
        float bw = bossWidth(w, galleryRight);
        boolean narrow = bw < 95f;
        if (narrow) bw = Math.min(208f, w - 36f);
        float x0 = narrow ? (w - bw) * 0.5f : galleryRight + 14f + Math.max(0f, (w - 161f - galleryRight - 14f - bw) * 0.5f);
        float y0 = narrow ? 55f : 12f;

        int clampedPhase = Math.max(1, Math.min(3, bossPhase));
        boolean isUlt = (bossState == NativeExpansion.AI_ULT_CHARGE || bossState == NativeExpansion.AI_ULT_BLAST);
        String phaseName = (clampedPhase == 1) ? "XIỀNG XÍCH" : (clampedPhase == 2 ? "ĐỨT XÍCH" : "NGUYỆT THỰC");
        String statusTag = isUlt ? " • THIÊN THỰC!" : (bossWeakMs > 0 ? " • SUY YẾU!" : "");
        String label = "SÓI THẦN [P" + clampedPhase + "/3 · " + phaseName + "]" + statusTag;
        String hpText = bossHp + "/" + bossMaxHp;
        String barKey = bossWeakMs > 0 ? "bar_fill_rage" : "bar_fill_hp";
        int barFg = bossWeakMs > 0 ? 0xFFF59E0B : (clampedPhase == 1 ? 0xFFDC2626 : (clampedPhase == 2 ? 0xFFEF4444 : 0xFF991B1B));
        int titleCol = isUlt ? 0xFFFFCDD2 : (bossWeakMs > 0 ? 0xFFFDE047 : 0xFFFEE2E2);
        drawBossFrameBase(c, p, x0, y0, bw, 23f, label, hpText, bossHp / (float) bossMaxHp,
                barKey, barFg, 0xCC240910, titleCol, true);
    }

    public void drawDefeatScreen(Canvas c, Paint p, int w, CombatControls ctrl) {
        ctrl.layout(w);
        UiArtKit kit = UiArtKit.shared();
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xC209050C);
        c.drawRect(0f, 0f, w, 240f, p);

        float cx = w * 0.5f;
        rTmp.set(cx - 130f, 48f, cx + 130f, 186f);
        if (kit.isReady()) {
            kit.drawWindow(c, rTmp);
            rRibbon.set(cx - 72f, 54f, cx + 72f, 80f);
            kit.drawTitleRibbon(c, rRibbon);
            kit.drawDivider(c, cx - 96f, cx + 96f, 87f, 6f);
        } else {
            p.setColor(0xEE180D1C);
            c.drawRoundRect(rTmp, 10f, 10f, p);
        }

        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(13.5f);
        p.setColor(0xD8120408);
        c.drawText("THẤT BẠI", cx + 0.8f, 72.2f, p);
        p.setColor(0xFFFFD8A8);
        c.drawText("THẤT BẠI", cx, 71.5f, p);

        p.setTextSize(8.4f);
        p.setColor(0xFFF3E7D3);
        c.drawText("Trang bị và tiến trình của bạn được bảo toàn.", cx, 103f, p);
        p.setColor(0xFFD6C4A8);
        c.drawText("Hồi sinh tại Bia gần nhất với 2 giây miễn sát thương.", cx, 117f, p);

        if (kit.isReady()) {
            kit.drawButton(c, "btn_confirm", ctrl.btnRespawnRect, false, false);
            kit.drawButton(c, "btn_cancel", ctrl.btnExitBaseRect, false, false);
        } else {
            p.setColor(0xFF15803D);
            c.drawRoundRect(ctrl.btnRespawnRect, 6f, 6f, p);
            p.setColor(0xFF7F1D1D);
            c.drawRoundRect(ctrl.btnExitBaseRect, 6f, 6f, p);
        }

        p.setColor(0xFFFFF5E1);
        p.setTextSize(8.8f);
        c.drawText("Hồi sinh tại Bia", ctrl.btnRespawnRect.centerX(), ctrl.btnRespawnRect.centerY() + 3.1f, p);
        c.drawText("Về game gốc", ctrl.btnExitBaseRect.centerX(), ctrl.btnExitBaseRect.centerY() + 3.1f, p);
    }
}
