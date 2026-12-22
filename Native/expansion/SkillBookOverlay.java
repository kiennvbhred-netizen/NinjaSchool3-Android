package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0CDE Fix5 — Skill Book Overlay (Java 8 Android Canvas).
 * Designed for the game's logical 240p landscape canvas (427x240 at 1280x720, 533x240 at 1600x720).
 * BUG-40CDE-F4-07: Strict inner parchment safe-zone padding clears left/right wooden scroll rollers
 * (14.5% of detail width) and top/bottom ornamental borders (15.5% of detail height), keeping both
 * text and the upgrade button hitbox cleanly inside the scroll parchment.
 */
public class SkillBookOverlay {
    public static final int SKILL_COUNT = 4;
    public static final int MAX_LEVEL = 5;

    public static final class SkillUiEntry {
        public final int slotIndex;
        public final int keyBinding;
        public final String nameVi;
        public final String questHintVi;
        public final int level;
        public final int damage;
        public final int mpCost;
        public final float cooldownSec;
        public final int nextDamage;
        public final int nextMpCost;
        public final float nextCooldownSec;
        public final String lv5EffectVi;

        public SkillUiEntry(
                int slotIndex,
                int keyBinding,
                String nameVi,
                String questHintVi,
                int level,
                int damage,
                int mpCost,
                float cooldownSec,
                int nextDamage,
                int nextMpCost,
                float nextCooldownSec,
                String lv5EffectVi) {
            this.slotIndex = slotIndex;
            this.keyBinding = keyBinding;
            this.nameVi = nameVi;
            this.questHintVi = questHintVi;
            this.level = level;
            this.damage = damage;
            this.mpCost = mpCost;
            this.cooldownSec = cooldownSec;
            this.nextDamage = nextDamage;
            this.nextMpCost = nextMpCost;
            this.nextCooldownSec = nextCooldownSec;
            this.lv5EffectVi = lv5EffectVi;
        }
    }

    private boolean visible = false;
    private int selectedSlot = 0;
    private int availablePoints = 0;
    private final SkillUiEntry[] entries = new SkillUiEntry[SKILL_COUNT];

    private final RectF panelRect = new RectF();
    private final RectF detailRect = new RectF();
    private final RectF upgradeButtonRect = new RectF();
    private final RectF closeButtonRect = new RectF();
    private final RectF iconDst = new RectF();
    private final RectF[] slotRects = new RectF[SKILL_COUNT];

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint subTitlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bodyPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint btnTextPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public SkillBookOverlay() {
        for (int i = 0; i < SKILL_COUNT; i++) {
            slotRects[i] = new RectF();
        }
        fillPaint.setStyle(Paint.Style.FILL);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(10.0f);

        subTitlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        subTitlePaint.setColor(0xFF3A1E12);
        subTitlePaint.setTextSize(8.4f);

        bodyPaint.setColor(0xFF2D1B12);
        bodyPaint.setTextSize(6.9f);

        badgePaint.setTypeface(Typeface.DEFAULT_BOLD);
        badgePaint.setTextSize(6.6f);
        badgePaint.setTextAlign(Paint.Align.CENTER);

        btnTextPaint.setTypeface(Typeface.DEFAULT_BOLD);
        btnTextPaint.setTextSize(7.4f);
        btnTextPaint.setTextAlign(Paint.Align.CENTER);
    }

    public boolean isVisible() {
        return visible;
    }

    public void setVisible(boolean visible) {
        this.visible = visible;
    }

    public int getSelectedSlot() {
        return selectedSlot;
    }

    public void updateData(int availablePoints, SkillUiEntry[] newEntries) {
        this.availablePoints = Math.max(0, Math.min(16, availablePoints));
        if (newEntries != null) {
            for (int i = 0; i < SKILL_COUNT && i < newEntries.length; i++) {
                this.entries[i] = newEntries[i];
            }
        }
    }

    // 4.0BK Fix1 (BUG-40BK-04): +16 logical units left padding ensures "Phím 1:" completely clears left shuriken tip at 1280x720
    private float scrollPadLeft() {
        return Math.max(54f, detailRect.width() * 0.165f + 12f);
    }

    private float scrollPadRight() {
        return Math.max(40f, detailRect.width() * 0.145f + 4f);
    }

    private float scrollPadTop() {
        return Math.max(24f, detailRect.height() * 0.155f + 2f);
    }

    private float scrollPadBottom() {
        return Math.max(20f, detailRect.height() * 0.145f);
    }

    public void layoutForViewport(int viewportW, int viewportH) {
        float pw = Math.min(380f, viewportW - 20f);
        float ph = Math.min(214f, viewportH - 16f);
        float px0 = (viewportW - pw) * 0.5f;
        float py0 = (viewportH - ph) * 0.5f;
        panelRect.set(px0, py0, px0 + pw, py0 + ph);

        closeButtonRect.set(panelRect.right - 25f, panelRect.top + 6f, panelRect.right - 7f, panelRect.top + 24f);

        // Left column: 4 skill icon slots
        float listLeft = panelRect.left + 12f;
        float listTop = panelRect.top + 38f;
        float slotSize = 35f;
        float gap = 6f;
        for (int i = 0; i < SKILL_COUNT; i++) {
            float y = listTop + i * (slotSize + gap);
            slotRects[i].set(listLeft, y, listLeft + slotSize, y + slotSize);
        }

        // Right detail scroll panel
        detailRect.set(listLeft + slotSize + 8f, panelRect.top + 34f, panelRect.right - 10f, panelRect.bottom - 10f);

        // Upgrade button anchored cleanly inside the parchment inner bottom-right safe zone
        float padLeft = scrollPadLeft();
        float padRight = scrollPadRight();
        float padBottom = scrollPadBottom();
        float btnW = Math.min(98f, Math.max(78f, detailRect.width() - padLeft - padRight));
        float btnH = 20f;
        upgradeButtonRect.set(
                detailRect.right - padRight - btnW,
                detailRect.bottom - padBottom - btnH,
                detailRect.right - padRight,
                detailRect.bottom - padBottom);
    }

    public void draw(Canvas canvas, int viewportW, int viewportH, Bitmap scrollBg, Bitmap[] skillIcons) {
        if (!visible || canvas == null) {
            return;
        }
        layoutForViewport(viewportW, viewportH);

        // Dim backdrop
        fillPaint.setColor(0xB806030A);
        canvas.drawRect(0f, 0f, viewportW, viewportH, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(canvas, panelRect);
            kit.drawDivider(canvas, panelRect.left + 12f, panelRect.right - 12f, panelRect.top + 30f, 4f);
        } else {
            fillPaint.setColor(0xF51A1019);
            canvas.drawRoundRect(panelRect, 8f, 8f, fillPaint);
        }

        // Header (zero dev/version text)
        titlePaint.setTextAlign(Paint.Align.LEFT);
        titlePaint.setColor(0xFFFFF1D0);
        canvas.drawText("SỔ CHIÊU THỨC", panelRect.left + 14f, panelRect.top + 20f, titlePaint);

        titlePaint.setTextAlign(Paint.Align.RIGHT);
        titlePaint.setColor(0xFFFDE68A);
        titlePaint.setTextSize(8.2f);
        canvas.drawText("Điểm kỹ năng: " + availablePoints + "/16", closeButtonRect.left - 8f, panelRect.top + 19f, titlePaint);
        titlePaint.setTextSize(10.0f);

        // Close X button
        if (kit.isReady()) {
            kit.drawRegion(canvas, "btn_round_frame", closeButtonRect, 248);
            kit.drawIconFit(canvas, "ico_close", closeButtonRect.centerX(), closeButtonRect.centerY(), 11f, 248);
        } else {
            fillPaint.setColor(0xFF7F1D1D);
            canvas.drawRoundRect(closeButtonRect, 5f, 5f, fillPaint);
            btnTextPaint.setColor(Color.WHITE);
            canvas.drawText("X", closeButtonRect.centerX(), closeButtonRect.centerY() + 2.8f, btnTextPaint);
        }

        // 4 Skill slots on the left
        for (int i = 0; i < SKILL_COUNT; i++) {
            SkillUiEntry e = entries[i];
            int lv = (e != null) ? e.level : 0;
            int rarity = (lv >= MAX_LEVEL) ? 4 : (lv >= 1 ? 2 : 0);
            if (kit.isReady()) {
                kit.drawRaritySlot(canvas, rarity, slotRects[i], i == selectedSlot);
            } else {
                fillPaint.setColor(i == selectedSlot ? 0xFF4A3520 : 0xFF231826);
                canvas.drawRoundRect(slotRects[i], 5f, 5f, fillPaint);
            }
            if (skillIcons != null && i < skillIcons.length && skillIcons[i] != null && !skillIcons[i].isRecycled()) {
                iconDst.set(slotRects[i].left + 4f, slotRects[i].top + 4f, slotRects[i].right - 4f, slotRects[i].bottom - 4f);
                canvas.drawBitmap(skillIcons[i], null, iconDst, bmpPaint);
            }
            // Key & level badge
            fillPaint.setColor(0xCC120A14);
            iconDst.set(slotRects[i].left + 1f, slotRects[i].bottom - 9f, slotRects[i].right - 1f, slotRects[i].bottom - 1f);
            canvas.drawRect(iconDst, fillPaint);
            badgePaint.setColor(lv > 0 ? 0xFFFDE68A : 0xFF94A3B8);
            int keyNum = (e != null) ? e.keyBinding : (i == 0 ? 1 : (i == 1 ? 3 : (i == 2 ? 7 : 9)));
            canvas.drawText("P" + keyNum + " Lv" + lv, slotRects[i].centerX(), slotRects[i].bottom - 2.2f, badgePaint);
        }

        // Right detail scroll card
        boolean hasScroll = (scrollBg != null && !scrollBg.isRecycled());
        if (hasScroll) {
            canvas.drawBitmap(scrollBg, null, detailRect, bmpPaint);
        } else if (kit.isReady()) {
            kit.drawTab(canvas, detailRect, false);
        } else {
            fillPaint.setColor(0xE8241926);
            canvas.drawRoundRect(detailRect, 6f, 6f, fillPaint);
        }

        // Text colors adapt cleanly to parchment vs dark fallback
        int headColor = hasScroll ? 0xFF3E1C10 : 0xFFFFF1D0;
        int mainColor = hasScroll ? 0xFF2B1B12 : 0xFFE2E8F0;
        int accentColor = hasScroll ? 0xFF7C2D12 : 0xFFFDE68A;
        int nextColor = hasScroll ? 0xFF166534 : 0xFF86EFAC;

        // 4.0BI Fix1 (BUG-40BI-05): Strict asymmetric inner parchment margins clear left/right rollers & ornaments
        float padLeft = hasScroll ? scrollPadLeft() : 16f;
        float padRight = hasScroll ? scrollPadRight() : 14f;
        float padTop = hasScroll ? scrollPadTop() : 14f;
        float textLeft = detailRect.left + padLeft;
        float textRight = detailRect.right - padRight;
        float maxTextW = Math.max(72f, textRight - textLeft);

        SkillUiEntry cur = entries[selectedSlot];
        if (cur != null) {
            float y = detailRect.top + padTop + 8f;
            subTitlePaint.setTextAlign(Paint.Align.LEFT);
            subTitlePaint.setColor(headColor);
            y = drawWrappedText(canvas, "Phím " + cur.keyBinding + ": " + cur.nameVi + " (Cấp " + cur.level + "/5)",
                    textLeft, y, maxTextW, 10.2f, 2, subTitlePaint);
            y += 3f;

            bodyPaint.setTextAlign(Paint.Align.LEFT);
            if (cur.level <= 0) {
                bodyPaint.setColor(accentColor);
                y = drawWrappedText(canvas, "Trạng thái: Chưa mở khóa", textLeft, y, maxTextW, 9.5f, 2, bodyPaint);
                bodyPaint.setColor(mainColor);
                y = drawWrappedText(canvas, "Cách học: " + cur.questHintVi, textLeft, y, maxTextW, 9.2f, 3, bodyPaint);
            } else {
                bodyPaint.setColor(mainColor);
                String statNow = "Hiện tại: ST " + cur.damage + "  |  MP " + cur.mpCost + "  |  Hồi " + formatSec(cur.cooldownSec) + "s";
                y = drawWrappedText(canvas, statNow, textLeft, y, maxTextW, 9.2f, 2, bodyPaint);
                y += 2f;

                if (cur.level < MAX_LEVEL) {
                    bodyPaint.setColor(nextColor);
                    String statNext = "Cấp " + (cur.level + 1) + ": ST " + cur.nextDamage
                            + "  |  MP " + cur.nextMpCost + "  |  Hồi " + formatSec(cur.nextCooldownSec) + "s";
                    y = drawWrappedText(canvas, statNext, textLeft, y, maxTextW, 9.2f, 2, bodyPaint);
                    y += 2.5f;
                } else {
                    bodyPaint.setColor(nextColor);
                    y = drawWrappedText(canvas, "Đã đạt cấp tối đa — Hiệu ứng Cấp 5 đang kích hoạt!", textLeft, y, maxTextW, 9.5f, 2, bodyPaint);
                }

                bodyPaint.setColor(accentColor);
                drawWrappedText(canvas, "Cấp 5: " + cur.lv5EffectVi, textLeft, y, maxTextW, 9.2f, 3, bodyPaint);
            }

            boolean canUpgrade = (cur.level >= 1 && cur.level < MAX_LEVEL && availablePoints > 0);
            if (kit.isReady()) {
                kit.drawButton(canvas, canUpgrade ? "btn_reward" : "btn_cancel", upgradeButtonRect, false, !canUpgrade);
            } else {
                fillPaint.setColor(canUpgrade ? 0xFF15803D : 0xFF475569);
                canvas.drawRoundRect(upgradeButtonRect, 5f, 5f, fillPaint);
            }
            btnTextPaint.setColor(canUpgrade ? 0xFFFFFBEB : 0xFFCBD5E1);
            String label = (cur.level >= MAX_LEVEL) ? "ĐÃ TỐI ĐA"
                    : (cur.level <= 0 ? "CHƯA MỞ KHÓA" : "NÂNG CẤP (-1 Đ)");
            canvas.drawText(label, upgradeButtonRect.centerX(), upgradeButtonRect.centerY() + 2.6f, btnTextPaint);
        }
    }

    private static float drawWrappedText(Canvas c, String text, float x, float y, float maxW,
                                         float lineH, int maxLines, Paint paint) {
        if (text == null || text.isEmpty()) return y;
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
                if (lastSpace > start) {
                    end = lastSpace;
                }
            }
            c.drawText(text, start, end, x, y, paint);
            y += lineH;
            lines++;
            start = end;
        }
        return y;
    }

    private static String formatSec(float sec) {
        int tenths = Math.round(sec * 10f);
        int whole = tenths / 10;
        int frac = Math.abs(tenths % 10);
        return frac == 0 ? String.valueOf(whole) : (whole + "." + frac);
    }

    /**
     * Returns: -2=close, -1=none, 0..3=selected slot changed, 100=upgrade requested on selectedSlot.
     */
    public int handleTouch(float x, float y) {
        if (!visible) return -1;
        if (closeButtonRect.contains(x, y) || !panelRect.contains(x, y)) {
            visible = false;
            return -2;
        }
        for (int i = 0; i < SKILL_COUNT; i++) {
            if (slotRects[i].contains(x, y)) {
                selectedSlot = i;
                return i;
            }
        }
        if (upgradeButtonRect.contains(x, y)) {
            SkillUiEntry cur = entries[selectedSlot];
            if (cur != null && cur.level >= 1 && cur.level < MAX_LEVEL && availablePoints > 0) {
                return 100;
            }
        }
        return -1;
    }
}
