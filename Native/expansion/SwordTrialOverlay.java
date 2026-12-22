package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0CDE Fix5 — Sword Arsenal (6 Swords) & Trial Arena (201..204) Overlay + Non-Overlapping Arena HUD.
 * BUG-40CDE-F4-08: Arena HUD is strictly bounded inside [safeLeft, safeRight] between the left Hero HUD
 * and the top-right Menu button at both 1280x720 (427x240) and 1600x720 (533x240).
 */
public final class SwordTrialOverlay {
    public static final int SWORD_COUNT = 6;
    public static final int ARENA_COUNT = 4;
    private static final String[] ARENA_BOSS_NAMES_VI = {
        "Thiên Phong Kiếm Linh",
        "Băng Hồn Đại Đế",
        "Hỏa Ngục Cự Long",
        "Lôi Ảnh Thủ Vệ"
    };

    public static String getArenaBossNameVi(int arenaId) {
        int idx = arenaId - 201;
        if (idx >= 0 && idx < ARENA_BOSS_NAMES_VI.length) return ARENA_BOSS_NAMES_VI[idx];
        return "Thủ Vệ Đấu Trường";
    }

    public static final int ACT_NONE = -1;
    public static final int ACT_CLOSE = -2;
    public static final int ACT_EQUIP_BASE = 10;       // 10..15 -> sword 0..5
    public static final int ACT_ENTER_ARENA_BASE = 20; // 20..23 -> trial 0..3 (arena 201..204)
    public static final int ACT_EXIT_ARENA = 30;
    public static final int ACT_INTERACT_PUZZLE = 31;

    private static final String[] SWORD_NAMES = {
        "Kiếm Katana",
        "Phong Kiếm",
        "Hàn Băng Kiếm",
        "Hỏa Long Kiếm",
        "Lôi Thiên Kiếm",
        "Kiếm Huyết Nguyệt"
    };

    private static final int[] SWORD_RARITIES = { 0, 1, 2, 3, 3, 4 };

    private static final String[] ARENA_NAMES = {
        "201 · Thung Lũng Thanh Phong",
        "202 · Động Băng Vĩnh Cửu",
        "203 · Lò Rèn Hỏa Long",
        "204 · Đỉnh Thiên Lôi"
    };

    private static final String[] ARENA_REQS = {
        "Yêu cầu: Katana → Phong Kiếm",
        "Yêu cầu: Phong Kiếm → Hàn Băng",
        "Yêu cầu: Hàn Băng → Hỏa Long",
        "Yêu cầu: Hỏa Long → Lôi Thiên"
    };

    private boolean visible = false;
    private int equippedSwordId = 0;
    private int ownedSwordsMask = 1;
    private int activeArenaId = 0;
    private int bossHp = 0;
    private int bossMaxHp = 0;
    private int bossPhase = 1;
    private int puzzleRemaining = 0;

    private final RectF panelRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF iconSlotRect = new RectF();
    private final RectF iconImgRect = new RectF();
    private final RectF badgeRect = new RectF();
    private final RectF[] swordRects = new RectF[SWORD_COUNT];
    private final RectF[] arenaRects = new RectF[ARENA_COUNT];

    private final RectF hudBgRect = new RectF();
    private final RectF hudHpTrack = new RectF();
    private final RectF hudPuzzleBtn = new RectF();
    private final RectF hudExitBtn = new RectF();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bodyPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint subPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint btnPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public SwordTrialOverlay() {
        for (int i = 0; i < SWORD_COUNT; i++) swordRects[i] = new RectF();
        for (int i = 0; i < ARENA_COUNT; i++) arenaRects[i] = new RectF();

        fillPaint.setStyle(Paint.Style.FILL);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        bodyPaint.setTypeface(Typeface.DEFAULT_BOLD);
        bodyPaint.setColor(0xFFFFF7ED);
        bodyPaint.setTextSize(7.4f);

        subPaint.setColor(0xFFD6C8B0);
        subPaint.setTextSize(6.3f);

        btnPaint.setTypeface(Typeface.DEFAULT_BOLD);
        btnPaint.setColor(0xFFFFFBEB);
        btnPaint.setTextSize(6.4f);
        btnPaint.setTextAlign(Paint.Align.CENTER);
    }

    public boolean isVisible() {
        return visible;
    }

    public void setVisible(boolean v) {
        this.visible = v;
    }

    public void updateState(int equippedSwordId, int ownedSwordsMask, int activeArenaId,
                            int bossHp, int bossMaxHp, int bossPhase, int puzzleRemaining) {
        this.equippedSwordId = equippedSwordId;
        this.ownedSwordsMask = ownedSwordsMask;
        this.activeArenaId = activeArenaId;
        this.bossHp = bossHp;
        this.bossMaxHp = bossMaxHp;
        this.bossPhase = bossPhase;
        this.puzzleRemaining = puzzleRemaining;
    }

    private void layout(int vw, int vh) {
        float pw = Math.min(392f, vw - 18f);
        float ph = Math.min(216f, vh - 16f);
        float px0 = (vw - pw) * 0.5f;
        float py0 = (vh - ph) * 0.5f;
        panelRect.set(px0, py0, px0 + pw, py0 + ph);

        closeRect.set(panelRect.right - 24f, panelRect.top + 6f, panelRect.right - 6f, panelRect.top + 24f);

        float innerW = panelRect.width() - 20f;
        float colW = (innerW - 10f) / 3f;
        float swTop = panelRect.top + 32f;
        float swH = 34f;
        for (int i = 0; i < SWORD_COUNT; i++) {
            int col = i % 3;
            int row = i / 3;
            float l = panelRect.left + 10f + col * (colW + 5f);
            float t = swTop + row * (swH + 5f);
            swordRects[i].set(l, t, l + colW, t + swH);
        }

        float arColW = (innerW - 6f) / 2f;
        float arTop = swTop + 2 * (swH + 5f) + 18f;
        float arH = 38f;
        for (int i = 0; i < ARENA_COUNT; i++) {
            int col = i % 2;
            int row = i / 2;
            float l = panelRect.left + 10f + col * (arColW + 6f);
            float t = arTop + row * (arH + 5f);
            arenaRects[i].set(l, t, l + arColW, t + arH);
        }
    }

    public void draw(Canvas canvas, int vw, int vh) {
        draw(canvas, vw, vh, null);
    }

    public void draw(Canvas canvas, int vw, int vh, Bitmap[] swordIcons) {
        if (!visible || canvas == null) return;
        layout(vw, vh);

        fillPaint.setColor(0xB806030A);
        canvas.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(canvas, panelRect);
            kit.drawDivider(canvas, panelRect.left + 12f, panelRect.right - 12f, panelRect.top + 27f, 4f);
        } else {
            fillPaint.setColor(0xF51A1019);
            canvas.drawRoundRect(panelRect, 8f, 8f, fillPaint);
        }

        titlePaint.setTextAlign(Paint.Align.LEFT);
        titlePaint.setColor(0xFFFFF1D0);
        canvas.drawText("KHO THẦN KIẾM & ĐẤU TRƯỜNG THỬ KIẾM", panelRect.left + 12f, panelRect.top + 19f, titlePaint);

        if (kit.isReady()) {
            kit.drawRegion(canvas, "btn_round_frame", closeRect, 248);
            kit.drawIconFit(canvas, "ico_close", closeRect.centerX(), closeRect.centerY(), 11f, 248);
        } else {
            fillPaint.setColor(0xFF7F1D1D);
            canvas.drawRoundRect(closeRect, 5f, 5f, fillPaint);
            canvas.drawText("X", closeRect.centerX(), closeRect.centerY() + 2.5f, btnPaint);
        }

        for (int i = 0; i < SWORD_COUNT; i++) {
            RectF card = swordRects[i];
            boolean owned = (ownedSwordsMask & (1 << i)) != 0;
            boolean equipped = (equippedSwordId == i);

            if (kit.isReady()) {
                kit.drawTab(canvas, card, equipped);
            } else {
                fillPaint.setColor(equipped ? 0xFF2D4A35 : 0xD8241724);
                canvas.drawRoundRect(card, 5f, 5f, fillPaint);
            }

            iconSlotRect.set(card.left + 4f, card.top + 4f, card.left + 30f, card.top + 30f);
            if (kit.isReady()) {
                kit.drawRaritySlot(canvas, owned ? SWORD_RARITIES[i] : 0, iconSlotRect, equipped);
            }
            if (swordIcons != null && i < swordIcons.length && swordIcons[i] != null && !swordIcons[i].isRecycled()) {
                iconImgRect.set(iconSlotRect.left + 3f, iconSlotRect.top + 2f, iconSlotRect.right - 3f, iconSlotRect.bottom - 2f);
                bmpPaint.setAlpha(owned ? 255 : 95);
                canvas.drawBitmap(swordIcons[i], null, iconImgRect, bmpPaint);
                bmpPaint.setAlpha(255);
            } else if (!owned && kit.isReady()) {
                kit.drawIconFit(canvas, "ico_locked", iconSlotRect.centerX(), iconSlotRect.centerY(), 12f, 200);
            }

            float tx = iconSlotRect.right + 5f;
            bodyPaint.setTextAlign(Paint.Align.LEFT);
            bodyPaint.setColor(owned ? 0xFFFFF7ED : 0xFF94A3B8);
            canvas.drawText(SWORD_NAMES[i], tx, card.top + 14f, bodyPaint);

            subPaint.setTextAlign(Paint.Align.LEFT);
            subPaint.setColor(equipped ? 0xFF86EFAC : (owned ? 0xFFFDE68A : 0xFF94A3B8));
            String status = equipped ? "Đang trang bị" : (owned ? "Chạm để cầm" : (i == 5 ? "Rèn hậu kết 4.0J" : "Chưa mở khóa"));
            canvas.drawText(status, tx, card.top + 25.5f, subPaint);
        }

        float arLabelY = arenaRects[0].top - 5f;
        if (kit.isReady()) {
            kit.drawDivider(canvas, panelRect.left + 12f, panelRect.right - 12f, arLabelY - 10f, 3.5f);
        }
        titlePaint.setTextSize(8.2f);
        titlePaint.setColor(0xFFFDE68A);
        canvas.drawText("BỐN ĐẤU TRƯỜNG THỬ KIẾM" + (activeArenaId >= 201 ? "  ·  Đang ở " + activeArenaId : ""),
                panelRect.left + 12f, arLabelY, titlePaint);
        titlePaint.setTextSize(9.5f);

        for (int i = 0; i < ARENA_COUNT; i++) {
            RectF card = arenaRects[i];
            int arenaId = 201 + i;
            boolean active = (activeArenaId == arenaId);
            boolean unlocked = (i == 0) || ((ownedSwordsMask & (1 << i)) != 0);

            if (kit.isReady()) {
                kit.drawTab(canvas, card, active);
            } else {
                fillPaint.setColor(active ? 0xFF5A2A1E : 0xD8241724);
                canvas.drawRoundRect(card, 5f, 5f, fillPaint);
            }

            bodyPaint.setTextAlign(Paint.Align.LEFT);
            bodyPaint.setColor(unlocked ? 0xFFFFF7ED : 0xFF94A3B8);
            canvas.drawText(ARENA_NAMES[i], card.left + 7f, card.top + 14f, bodyPaint);

            subPaint.setTextAlign(Paint.Align.LEFT);
            subPaint.setColor(unlocked ? 0xFFD6C8B0 : 0xFF788496);
            canvas.drawText(ARENA_REQS[i], card.left + 7f, card.top + 27f, subPaint);

            badgeRect.set(card.right - 48f, card.top + 8f, card.right - 6f, card.bottom - 8f);
            if (kit.isReady()) {
                kit.drawButton(canvas, active ? "btn_confirm" : (unlocked ? "btn_reward" : "btn_cancel"),
                        badgeRect, false, !unlocked);
            } else {
                fillPaint.setColor(active ? 0xFFB45309 : (unlocked ? 0xFF15803D : 0xFF475569));
                canvas.drawRoundRect(badgeRect, 4f, 4f, fillPaint);
            }
            btnPaint.setColor(unlocked ? 0xFFFFFBEB : 0xFFCBD5E1);
            canvas.drawText(active ? "Đang đấu" : (unlocked ? "Vào" : "Khóa"),
                    badgeRect.centerX(), badgeRect.centerY() + 2.4f, btnPaint);
        }
    }

    public int handleTouch(float x, float y) {
        if (!visible) return ACT_NONE;
        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            visible = false;
            return ACT_CLOSE;
        }
        for (int i = 0; i < SWORD_COUNT; i++) {
            if (swordRects[i].contains(x, y)) {
                return ACT_EQUIP_BASE + i;
            }
        }
        for (int i = 0; i < ARENA_COUNT; i++) {
            if (arenaRects[i].contains(x, y)) {
                return ACT_ENTER_ARENA_BASE + i;
            }
        }
        return ACT_NONE;
    }

    public void drawArenaHud(Canvas canvas, int vw) {
        drawArenaHud(canvas, vw, 138f, vw - 145f);
    }

    /**
     * Compact non-overlapping UiArtKit HUD strictly bounded inside [safeLeft, safeRight].
     * Guarantees zero overlap with left Hero HUD (0..134) and top-right Menu button at both
     * 1280x720 (427x240, safeLeft=138..safeRight=278) and 1600x720 (533x240, safeLeft=138..safeRight=384).
     */
    public void drawArenaHud(Canvas canvas, int vw, float safeLeft, float safeRight) {
        drawArenaHud(canvas, vw, safeLeft, safeRight, false);
    }

    public void drawArenaHud(Canvas canvas, int vw, float safeLeft, float safeRight, boolean suppressBossBar) {
        if (canvas == null || activeArenaId < 201 || activeArenaId > 204) return;
        float clampedLeft = Math.max(4f, safeLeft);
        float clampedRight = Math.min(vw - 4f, Math.max(clampedLeft + 116f, safeRight));
        float availW = clampedRight - clampedLeft;
        float boxW = Math.min(186f, availW);
        float boxLeft = clampedLeft + (availW - boxW) * 0.5f;
        float barW = Math.max(96f, boxW - 10f);
        float left = boxLeft + 5f;
        float top = 4f;
        UiArtKit kit = UiArtKit.shared();

        if (!suppressBossBar) {
            hudBgRect.set(boxLeft, top, boxLeft + boxW, top + 27f);
            if (kit.isReady()) {
                kit.drawTab(canvas, hudBgRect, false);
            } else {
                fillPaint.setColor(0xD8140E1A);
                canvas.drawRoundRect(hudBgRect, 6f, 6f, fillPaint);
            }

            bodyPaint.setTextAlign(Paint.Align.CENTER);
            bodyPaint.setColor(0xFFFFE4A0);
            bodyPaint.setTextSize(boxW < 150f ? 6.1f : 6.8f);
            String bossName = getArenaBossNameVi(activeArenaId);
            String status = bossName + " · P" + bossPhase
                    + (puzzleRemaining > 0 ? (" · Cơ quan: " + puzzleRemaining) : (" · " + bossHp + "/" + bossMaxHp));
            canvas.drawText(status, hudBgRect.centerX(), top + 11.5f, bodyPaint);
            bodyPaint.setTextSize(7.4f);

            float ratio = (bossMaxHp > 0) ? Math.max(0f, Math.min(1f, (float) bossHp / (float) bossMaxHp)) : 0f;
            hudHpTrack.set(left, top + 16f, left + barW, top + 22.5f);
            fillPaint.setColor(0xFF2A141C);
            canvas.drawRoundRect(hudHpTrack, 2.5f, 2.5f, fillPaint);
            if (kit.isReady() && puzzleRemaining <= 0) {
                kit.drawBarFill(canvas, "bar_fill_hp", hudHpTrack, ratio, 255);
            } else {
                iconImgRect.set(hudHpTrack.left, hudHpTrack.top, hudHpTrack.left + hudHpTrack.width() * ratio, hudHpTrack.bottom);
                fillPaint.setColor(puzzleRemaining > 0 ? 0xFF38BDF8 : 0xFFDC2626);
                canvas.drawRoundRect(iconImgRect, 2.5f, 2.5f, fillPaint);
            }
        }

        float btnTop = suppressBossBar ? (top + 34f) : (top + 30f);
        float btnH = 18f;
        float btnGap = 4f;
        float btnW = Math.min(76f, (boxW - btnGap) * 0.5f);
        btnPaint.setTextSize(btnW < 68f ? 5.9f : 6.4f);
        if (puzzleRemaining > 0) {
            hudPuzzleBtn.set(boxLeft, btnTop, boxLeft + btnW, btnTop + btnH);
            if (kit.isReady()) {
                kit.drawButton(canvas, "btn_confirm", hudPuzzleBtn, false, false);
            } else {
                fillPaint.setColor(0xFF1D4ED8);
                canvas.drawRoundRect(hudPuzzleBtn, 4f, 4f, fillPaint);
            }
            btnPaint.setColor(0xFFFFFBEB);
            canvas.drawText("Giải Đố (" + puzzleRemaining + ")", hudPuzzleBtn.centerX(), hudPuzzleBtn.centerY() + 2.2f, btnPaint);
        } else {
            hudPuzzleBtn.setEmpty();
        }

        hudExitBtn.set(boxLeft + boxW - btnW, btnTop, boxLeft + boxW, btnTop + btnH);
        if (kit.isReady()) {
            kit.drawButton(canvas, "btn_cancel", hudExitBtn, false, false);
        } else {
            fillPaint.setColor(0xFF991B1B);
            canvas.drawRoundRect(hudExitBtn, 4f, 4f, fillPaint);
        }
        btnPaint.setColor(0xFFFFFBEB);
        canvas.drawText("Rời Đấu Trường", hudExitBtn.centerX(), hudExitBtn.centerY() + 2.2f, btnPaint);
    }

    public int handleArenaHudTouch(float x, float y) {
        if (activeArenaId < 201 || activeArenaId > 204) return ACT_NONE;
        if (!hudPuzzleBtn.isEmpty() && hudPuzzleBtn.contains(x, y)) return ACT_INTERACT_PUZZLE;
        if (!hudExitBtn.isEmpty() && hudExitBtn.contains(x, y)) return ACT_EXIT_ARENA;
        return ACT_NONE;
    }
}
