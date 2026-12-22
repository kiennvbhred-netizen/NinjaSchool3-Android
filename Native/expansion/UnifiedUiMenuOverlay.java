package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0I Single Unified 10-Item Menu Overlay (Java 8 Android Canvas, logical 240p).
 * Consolidates ALL functions for both Ninja School 3 & Huyet Nguyet HD into ONE clean 2x5 lacquer window:
 * 1. Nhân vật           6. Nhiệm vụ
 * 2. Túi đồ             7. Bản đồ thế giới
 * 3. Trang bị           8. Thư viện HD
 * 4. Thần Kiếm & ĐT     9. Cài đặt
 * 5. Sổ Chiêu Thức      10. Lưu & Thoát
 *
 * Uses UiArtKit nine-slice frames + bespoke HD icons (UnifiedUiArt + UiArtKit).
 * Locked/unmerged subsystems render in LOCKED state with clear Vietnamese explanation.
 */
public final class UnifiedUiMenuOverlay {
    public static final int ACT_NONE = -1;
    public static final int ACT_CLOSE = -2;
    public static final int ITEM_CHARACTER = 0;
    public static final int ITEM_BAG = 1;
    public static final int ITEM_EQUIPMENT = 2;
    public static final int ITEM_SWORDS_ARENA = 3;
    public static final int ITEM_SKILLBOOK = 4;
    public static final int ITEM_QUESTS = 5;
    public static final int ITEM_WORLD_MAP = 6;
    public static final int ITEM_GALLERY = 7;
    public static final int ITEM_SETTINGS = 8;
    public static final int ITEM_SAVE_EXIT = 9;
    public static final int ITEM_COUNT = 10;

    private static final String[] LABELS = {
        "Nhân vật",
        "Túi đồ",
        "Trang bị",
        "Thần Kiếm & Đấu trường",
        "Sổ Chiêu Thức",
        "Nhiệm vụ",
        "Bản đồ thế giới",
        "Thư viện HD",
        "Cài đặt",
        "Lưu & Thoát"
    };

    private boolean visible = false;
    private int pressedIndex = -1;
    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF[] itemRects = new RectF[ITEM_COUNT];

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint itemPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiMenuOverlay() {
        for (int i = 0; i < ITEM_COUNT; i++) itemRects[i] = new RectF();
        fillPaint.setStyle(Paint.Style.FILL);
        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(10.0f);

        itemPaint.setTypeface(Typeface.DEFAULT_BOLD);
        itemPaint.setTextAlign(Paint.Align.LEFT);
        itemPaint.setTextSize(7.8f);
    }

    public boolean isVisible() { return visible; }
    public void setVisible(boolean v) {
        this.visible = v;
        if (!v) pressedIndex = -1;
    }

    public void layout(int vw, int vh) {
        float pw = Math.min(342f, vw - 28f);
        float ph = Math.min(206f, vh - 20f);
        float px0 = (vw - pw) * 0.5f;
        float py0 = (vh - ph) * 0.5f + 4f;
        panelRect.set(px0, py0, px0 + pw, py0 + ph);

        ribbonRect.set(panelRect.centerX() - 78f, panelRect.top - 10f, panelRect.centerX() + 78f, panelRect.top + 13f);
        closeRect.set(panelRect.right - 22f, panelRect.top + 4f, panelRect.right - 4f, panelRect.top + 22f);

        float colGap = 10f;
        float rowGap = 6f;
        float innerL = panelRect.left + 14f;
        float innerR = panelRect.right - 14f;
        float colW = (innerR - innerL - colGap) * 0.5f;
        float topY = panelRect.top + 22f;
        float rowH = 29f;

        for (int i = 0; i < ITEM_COUNT; i++) {
            int col = i / 5; // 0..4 left column, 5..9 right column
            int row = i % 5;
            float l = innerL + col * (colW + colGap);
            float t = topY + row * (rowH + rowGap);
            itemRects[i].set(l, t, l + colW, t + rowH);
        }
    }

    public boolean isItemLocked(int index, UnifiedUiAdapter.FeatureAvailability feat) {
        if (feat == null) return false;
        if (index == ITEM_SWORDS_ARENA || index == ITEM_SKILLBOOK) return !feat.cdeConnected;
        if (index == ITEM_GALLERY) return !feat.galleryAvailable;
        if (index == ITEM_SAVE_EXIT) return !feat.canSaveAndExit;
        return false;
    }

    public void draw(Canvas c, int vw, int vh, UnifiedUiAdapter.FeatureAvailability feat) {
        if (!visible || c == null) return;
        layout(vw, vh);

        fillPaint.setColor(0xBD06030A);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        UnifiedUiArt art40i = UnifiedUiArt.shared();

        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
        } else {
            fillPaint.setColor(0xF51A1019);
            c.drawRoundRect(panelRect, 8f, 8f, fillPaint);
        }
        c.drawText("MENU", ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", closeRect, 248);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 10.5f, 248);
        }

        for (int i = 0; i < ITEM_COUNT; i++) {
            RectF r = itemRects[i];
            boolean locked = isItemLocked(i, feat);
            boolean active = (i == pressedIndex) && !locked;

            if (kit.isReady()) {
                if (i == ITEM_SAVE_EXIT) {
                    kit.drawButton(c, "btn_cancel", r, active, locked);
                } else {
                    kit.drawTab(c, r, active);
                }
            } else {
                fillPaint.setColor(locked ? 0xCC1E1E28 : 0xD8252838);
                c.drawRoundRect(r, 5f, 5f, fillPaint);
            }

            float iconCx = r.left + 15f;
            float iconCy = r.centerY();
            int alpha = locked ? 115 : 255;

            if (i == ITEM_CHARACTER) {
                art40i.drawCustomIcon(c, UnifiedUiArt.ICON_CHARACTER, iconCx, iconCy, 19f, alpha);
            } else if (i == ITEM_EQUIPMENT) {
                art40i.drawCustomIcon(c, UnifiedUiArt.ICON_EQUIPMENT, iconCx, iconCy, 19f, alpha);
            } else if (i == ITEM_SWORDS_ARENA) {
                art40i.drawCustomIcon(c, UnifiedUiArt.ICON_SWORDS_ARENA, iconCx, iconCy, 19f, alpha);
            } else if (i == ITEM_SKILLBOOK) {
                art40i.drawCustomIcon(c, UnifiedUiArt.ICON_SKILLBOOK, iconCx, iconCy, 19f, alpha);
            } else if (kit.isReady()) {
                String key = (i == ITEM_BAG) ? "ico_bag"
                        : (i == ITEM_QUESTS) ? "ico_journal"
                        : (i == ITEM_WORLD_MAP) ? "ico_map"
                        : (i == ITEM_GALLERY) ? "ico_gallery"
                        : (i == ITEM_SETTINGS) ? "ico_settings" : "ico_home";
                kit.drawIconFit(c, key, iconCx, iconCy, 16f, alpha);
            }

            itemPaint.setColor(locked ? 0xFF94A3B8 : 0xFFFFF3DC);
            c.drawText(LABELS[i], r.left + 28f, r.centerY() + 2.8f, itemPaint);

            if (locked && kit.isReady()) {
                kit.drawIconFit(c, "ico_locked", r.right - 12f, r.centerY(), 11f, 220);
            }
        }
    }

    public int handleTouch(float lx, float ly, boolean down) {
        if (!visible) return ACT_NONE;
        if (!down) {
            pressedIndex = -1;
            return ACT_NONE;
        }
        if (closeRect.contains(lx, ly) || !panelRect.contains(lx, ly)) {
            visible = false;
            return ACT_CLOSE;
        }
        for (int i = 0; i < ITEM_COUNT; i++) {
            if (itemRects[i].contains(lx, ly)) {
                pressedIndex = i;
                return i;
            }
        }
        return ACT_NONE;
    }
}
