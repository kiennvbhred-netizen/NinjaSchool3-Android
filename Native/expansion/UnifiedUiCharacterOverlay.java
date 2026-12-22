package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0I Unified Character & Equipment Overlay (Java 8 Android Canvas, logical 240p).
 * Displays live Hiroya preview frame (reusing original/HD hero silhouette, never redesigning Hiroya),
 * real Lv/EXP/HP/MP/ATK/DEF distinguishing base vs equipment bonus, and current vs candidate
 * equipment comparison. Zero combat stat recomputation in UI.
 */
public final class UnifiedUiCharacterOverlay {
    public static final int TAB_CHARACTER = 0;
    public static final int TAB_EQUIPMENT = 1;

    private boolean visible = false;
    private int activeTab = TAB_CHARACTER;
    private int selectedSlot = 0; // 0=Kiếm, 1=Giáp, 2=Áo choàng

    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF tabCharRect = new RectF();
    private final RectF tabEquipRect = new RectF();
    private final RectF previewRect = new RectF();
    private final RectF statsRect = new RectF();
    private final RectF compareRect = new RectF();
    private final RectF[] equipSlotRects = new RectF[3];

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint valuePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint deltaPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiCharacterOverlay() {
        for (int i = 0; i < 3; i++) equipSlotRects[i] = new RectF();
        fillPaint.setStyle(Paint.Style.FILL);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);
        labelPaint.setTextAlign(Paint.Align.LEFT);
        labelPaint.setColor(0xFFD8CCB4);
        labelPaint.setTextSize(7.2f);

        valuePaint.setTypeface(Typeface.DEFAULT_BOLD);
        valuePaint.setTextAlign(Paint.Align.RIGHT);
        valuePaint.setColor(0xFFFFF5DF);
        valuePaint.setTextSize(7.2f);

        deltaPaint.setTypeface(Typeface.DEFAULT_BOLD);
        deltaPaint.setTextAlign(Paint.Align.LEFT);
        deltaPaint.setTextSize(6.8f);
    }

    public boolean isVisible() { return visible; }

    public void open(int tab) {
        this.activeTab = (tab == TAB_EQUIPMENT) ? TAB_EQUIPMENT : TAB_CHARACTER;
        this.visible = true;
    }

    public void close() { this.visible = false; }

    public void layout(int vw, int vh) {
        float pw = Math.min(358f, vw - 24f);
        float ph = Math.min(208f, vh - 18f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.24f, py - 5f, px + pw * 0.76f, py + 15f);
        closeRect.set(px + pw - 24f, py + 4f, px + pw - 4f, py + 24f);

        float tabY = py + 20f;
        tabCharRect.set(px + 14f, tabY, px + 98f, tabY + 17f);
        tabEquipRect.set(px + 104f, tabY, px + 188f, tabY + 17f);

        float bodyTop = tabY + 22f;
        float bodyBot = py + ph - 12f;
        float leftW = pw * 0.36f;
        previewRect.set(px + 12f, bodyTop, px + 12f + leftW, bodyBot);
        statsRect.set(previewRect.right + 8f, bodyTop, px + pw - 12f,
                bodyTop + (bodyBot - bodyTop) * 0.56f);
        compareRect.set(previewRect.right + 8f, statsRect.bottom + 6f, px + pw - 12f, bodyBot);

        float slotW = (previewRect.width() - 12f) / 3f;
        float slotY = previewRect.bottom - 30f;
        for (int i = 0; i < 3; i++) {
            float sx = previewRect.left + 3f + i * (slotW + 3f);
            equipSlotRects[i].set(sx, slotY, sx + slotW, slotY + 26f);
        }
    }

    public void draw(Canvas c, UnifiedUiAdapter adapter, int vw, int vh) {
        if (!visible || c == null || adapter == null) return;
        layout(vw, vh);

        fillPaint.setColor(0xB8090B14);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        UnifiedUiArt art = UnifiedUiArt.shared();
        UnifiedUiAdapter.CharacterSnapshot ch = adapter.character;

        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 16f, 255);
            kit.drawTab(c, tabCharRect, activeTab == TAB_CHARACTER);
            kit.drawTab(c, tabEquipRect, activeTab == TAB_EQUIPMENT);
            kit.drawPortraitFrame(c, previewRect);
            kit.drawWindow(c, statsRect);
            kit.drawWindow(c, compareRect);
        }

        c.drawText(activeTab == TAB_EQUIPMENT ? "TRANG BỊ HIROYA" : "NHÂN VẬT",
                ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        drawTabLabel(c, tabCharRect, "Nhân vật", activeTab == TAB_CHARACTER);
        drawTabLabel(c, tabEquipRect, "Trang bị", activeTab == TAB_EQUIPMENT);

        // Left preview card: Hiroya name, level, bespoke character/sword emblem, and 3 gear slots
        float pcx = previewRect.centerX();
        titlePaint.setTextSize(8.2f);
        c.drawText(ch.heroNameVi + "  Lv." + ch.level, pcx, previewRect.top + 14f, titlePaint);
        titlePaint.setTextSize(9.5f);

        if (art.hasIconsSheet()) {
            int emblem = (activeTab == TAB_EQUIPMENT)
                    ? UnifiedUiArt.ICON_EQUIPMENT : UnifiedUiArt.ICON_CHARACTER;
            art.drawCustomIcon(c, emblem, pcx, previewRect.top + 52f, 54f, 255);
        }

        // EXP bar inside preview
        float expRatio = ch.expNext > 0 ? Math.min(1f, (float) ch.exp / (float) ch.expNext) : 0f;
        float barX = previewRect.left + 10f;
        float barW = previewRect.width() - 20f;
        float barY = previewRect.top + 86f;
        fillPaint.setColor(0xFF1A1E2B);
        c.drawRect(barX, barY, barX + barW, barY + 5f, fillPaint);
        fillPaint.setColor(0xFFD4A24A);
        c.drawRect(barX, barY, barX + barW * expRatio, barY + 5f, fillPaint);
        deltaPaint.setColor(0xFFCFC3AC);
        deltaPaint.setTextAlign(Paint.Align.CENTER);
        c.drawText("EXP " + ch.exp + "/" + ch.expNext, pcx, barY + 13f, deltaPaint);
        deltaPaint.setTextAlign(Paint.Align.LEFT);

        String[] slotTitles = { "Kiếm", "Giáp", "Choàng" };
        for (int i = 0; i < 3; i++) {
            RectF sr = equipSlotRects[i];
            if (kit.isReady()) {
                kit.drawRaritySlot(c, i == selectedSlot ? 3 : 1, sr, i == selectedSlot);
            }
            deltaPaint.setColor(i == selectedSlot ? 0xFFFFE7A8 : 0xFFC8BCA4);
            deltaPaint.setTextAlign(Paint.Align.CENTER);
            c.drawText(slotTitles[i], sr.centerX(), sr.centerY() + 2.5f, deltaPaint);
        }
        deltaPaint.setTextAlign(Paint.Align.LEFT);

        // Top-right: Real Base vs Bonus stats (strictly read-only from CharacterSnapshot)
        float sx = statsRect.left + 14f;
        float rx = statsRect.right - 14f;
        float sy = statsRect.top + 16f;
        float rowH = 13.0f;
        drawStatRow(c, "Sinh lực (HP)", ch.baseHp, ch.bonusHp, sx, rx, sy);
        drawStatRow(c, "Nội lực (MP)", ch.baseMp, ch.bonusMp, sx, rx, sy + rowH);
        drawStatRow(c, "Tấn công", ch.baseAtk, ch.bonusAtk, sx, rx, sy + rowH * 2f);
        drawStatRow(c, "Phòng thủ", ch.baseDef, ch.bonusDef, sx, rx, sy + rowH * 3f);
        labelPaint.setColor(0xFFD8CCB4);
        c.drawText("Bạo kích", sx, sy + rowH * 4f, labelPaint);
        valuePaint.setColor(0xFFFFE09A);
        c.drawText(ch.critPct + "%", rx, sy + rowH * 4f, valuePaint);

        // Bottom-right: Equipped item & Candidate comparison
        float cx = compareRect.left + 14f;
        float cy = compareRect.top + 16f;
        String activeName = (selectedSlot == 0) ? ch.equippedSwordNameVi
                : (selectedSlot == 1 ? ch.equippedArmorNameVi : ch.equippedCloakNameVi);
        if (activeName == null || activeName.isEmpty()) activeName = "Chưa trang bị";
        labelPaint.setColor(0xFFFFE7A8);
        c.drawText("Đang dùng: " + activeName, cx, cy, labelPaint);

        if (ch.hasComparison && ch.candidateNameVi != null && !ch.candidateNameVi.isEmpty()) {
            labelPaint.setColor(0xFFCFC3AC);
            c.drawText("So sánh: " + ch.candidateNameVi, cx, cy + 13f, labelPaint);
            drawDeltaChip(c, "ATK", ch.candidateDeltaAtk, cx, cy + 27f);
            drawDeltaChip(c, "DEF", ch.candidateDeltaDef, cx + 52f, cy + 27f);
            drawDeltaChip(c, "HP", ch.candidateDeltaHp, cx + 104f, cy + 27f);
            drawDeltaChip(c, "MP", ch.candidateDeltaMp, cx + 152f, cy + 27f);
        } else {
            deltaPaint.setColor(0xFFAFA594);
            UnifiedUiArt.drawWrappedVi(c,
                    "Chọn trang bị trong Túi đồ để xem so sánh trực tiếp trước khi đổi.",
                    cx, cy + 15f, compareRect.width() - 20f, 10.5f, 2, deltaPaint);
        }
    }

    private void drawTabLabel(Canvas c, RectF r, String text, boolean active) {
        titlePaint.setTextSize(7.4f);
        titlePaint.setColor(active ? 0xFFFFF4D6 : 0xFFB8AE9C);
        c.drawText(text, r.centerX(), r.centerY() + 2.6f, titlePaint);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);
    }

    private void drawStatRow(Canvas c, String name, int baseVal, int bonusVal, float lx, float rx, float y) {
        labelPaint.setColor(0xFFD8CCB4);
        c.drawText(name, lx, y, labelPaint);
        String txt = bonusVal > 0 ? (baseVal + " (+" + bonusVal + ")") : String.valueOf(baseVal);
        valuePaint.setColor(bonusVal > 0 ? 0xFF9BE8A8 : 0xFFFFF5DF);
        c.drawText(txt, rx, y, valuePaint);
    }

    private void drawDeltaChip(Canvas c, String tag, int delta, float x, float y) {
        if (delta > 0) {
            deltaPaint.setColor(0xFF7BE692);
            c.drawText(tag + " +" + delta, x, y, deltaPaint);
        } else if (delta < 0) {
            deltaPaint.setColor(0xFFFF7A7A);
            c.drawText(tag + " " + delta, x, y, deltaPaint);
        } else {
            deltaPaint.setColor(0xFFAFA594);
            c.drawText(tag + " 0", x, y, deltaPaint);
        }
    }

    /** Consumes all touches while visible (zero click-through). Returns true if closed. */
    public boolean handleTouchUp(float x, float y) {
        if (!visible) return false;
        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            close();
            return true;
        }
        if (tabCharRect.contains(x, y)) {
            activeTab = TAB_CHARACTER;
            return false;
        }
        if (tabEquipRect.contains(x, y)) {
            activeTab = TAB_EQUIPMENT;
            return false;
        }
        for (int i = 0; i < 3; i++) {
            if (equipSlotRects[i].contains(x, y)) {
                selectedSlot = i;
                return false;
            }
        }
        return false;
    }
}
