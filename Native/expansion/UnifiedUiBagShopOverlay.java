package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;

/**
 * 4.0I Unified Bag & Shop Overlay (Java 8 Android Canvas, logical 240p, 4.0H-ready).
 * - 5 clear categories: Vũ khí, Trang bị, Tiêu hao, Nguyên liệu, Nhiệm vụ.
 * - Separate Xu and Huyết Thạch currency readouts.
 * - Full-bag pending rewards banner ("Nhận thưởng chờ") with zero silent drops.
 * - Confirmation modal for important actions (Sell / Discard).
 * - Strictly hides Sell button on unsellable quest items.
 */
public final class UnifiedUiBagShopOverlay {
    public interface Listener {
        void onUseItem(String itemId);
        void onEquipItem(String itemId);
        void onSellItemConfirmed(String itemId);
        void onClaimPendingRewards();
    }

    private static final String[] CAT_LABELS = {
        "Vũ khí", "Trang bị", "Tiêu hao", "Nguyên liệu", "Nhiệm vụ"
    };

    private boolean visible = false;
    private int activeCategory = UnifiedUiAdapter.CAT_WEAPON;
    private int selectedFilteredIndex = 0;

    private boolean confirmModalVisible = false;
    private String confirmItemId = "";
    private String confirmPromptVi = "";

    private final List<UnifiedUiAdapter.BagItemEntry> filtered = new ArrayList<UnifiedUiAdapter.BagItemEntry>();

    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF[] tabRects = new RectF[5];
    private final RectF gridArea = new RectF();
    private final RectF detailArea = new RectF();
    private final RectF pendingBannerRect = new RectF();
    private final RectF btnPrimaryRect = new RectF();
    private final RectF btnSellRect = new RectF();
    private final RectF[] slotRects = new RectF[12];

    private final RectF modalRect = new RectF();
    private final RectF modalYesRect = new RectF();
    private final RectF modalNoRect = new RectF();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint smallPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiBagShopOverlay() {
        for (int i = 0; i < 5; i++) tabRects[i] = new RectF();
        for (int i = 0; i < 12; i++) slotRects[i] = new RectF();

        fillPaint.setStyle(Paint.Style.FILL);
        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        textPaint.setTypeface(Typeface.DEFAULT_BOLD);
        textPaint.setTextAlign(Paint.Align.LEFT);
        textPaint.setColor(0xFFF3E8D2);
        textPaint.setTextSize(7.4f);

        smallPaint.setTypeface(Typeface.DEFAULT);
        smallPaint.setTextAlign(Paint.Align.LEFT);
        smallPaint.setColor(0xFFC8BCA4);
        smallPaint.setTextSize(6.6f);
    }

    public boolean isVisible() { return visible; }
    public boolean isConfirmModalVisible() { return confirmModalVisible; }

    public void open(int initialCategory) {
        this.activeCategory = Math.max(0, Math.min(4, initialCategory));
        this.selectedFilteredIndex = 0;
        this.confirmModalVisible = false;
        this.visible = true;
    }

    public void close() {
        this.confirmModalVisible = false;
        this.visible = false;
    }

    public boolean handleBack() {
        if (!visible) return false;
        if (confirmModalVisible) {
            confirmModalVisible = false;
            return true;
        }
        close();
        return true;
    }

    public void layout(int vw, int vh) {
        float pw = Math.min(372f, vw - 20f);
        float ph = Math.min(212f, vh - 16f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.25f, py - 5f, px + pw * 0.75f, py + 15f);
        closeRect.set(px + pw - 24f, py + 4f, px + pw - 4f, py + 24f);

        float tabY = py + 20f;
        float tabW = (pw - 24f - 16f) / 5f;
        for (int i = 0; i < 5; i++) {
            float tx = px + 12f + i * (tabW + 4f);
            tabRects[i].set(tx, tabY, tx + tabW, tabY + 16f);
        }

        float contentTop = tabY + 20f;
        float contentBot = py + ph - 26f;
        float leftW = pw * 0.54f;
        gridArea.set(px + 12f, contentTop, px + 12f + leftW, contentBot);
        detailArea.set(gridArea.right + 8f, contentTop, px + pw - 12f, contentBot);

        int cols = 4;
        int rows = 3;
        float gap = 5f;
        float sw = (gridArea.width() - (cols - 1) * gap - 10f) / cols;
        float sh = (gridArea.height() - (rows - 1) * gap - 10f) / rows;
        float cellSize = Math.min(sw, sh);
        float gx0 = gridArea.left + (gridArea.width() - (cols * cellSize + (cols - 1) * gap)) * 0.5f;
        float gy0 = gridArea.top + 5f;
        for (int i = 0; i < 12; i++) {
            int col = i % cols;
            int row = i / cols;
            float sx = gx0 + col * (cellSize + gap);
            float sy = gy0 + row * (cellSize + gap);
            slotRects[i].set(sx, sy, sx + cellSize, sy + cellSize);
        }

        float btnW = (detailArea.width() - 18f) * 0.5f;
        float btnY = detailArea.bottom - 24f;
        btnPrimaryRect.set(detailArea.left + 6f, btnY, detailArea.left + 6f + btnW, btnY + 18f);
        btnSellRect.set(btnPrimaryRect.right + 6f, btnY, detailArea.right - 6f, btnY + 18f);

        pendingBannerRect.set(px + pw - 134f, py + ph - 22f, px + pw - 12f, py + ph - 6f);

        float mw = 216f;
        float mh = 96f;
        modalRect.set((vw - mw) * 0.5f, (vh - mh) * 0.5f, (vw + mw) * 0.5f, (vh + mh) * 0.5f);
        modalYesRect.set(modalRect.left + 16f, modalRect.bottom - 28f, modalRect.centerX() - 6f, modalRect.bottom - 10f);
        modalNoRect.set(modalRect.centerX() + 6f, modalRect.bottom - 28f, modalRect.right - 16f, modalRect.bottom - 10f);
    }

    private void rebuildFiltered(UnifiedUiAdapter.BagShopSnapshot bag) {
        filtered.clear();
        for (int i = 0; i < bag.items.size(); i++) {
            UnifiedUiAdapter.BagItemEntry e = bag.items.get(i);
            if (e.category == activeCategory) filtered.add(e);
        }
        if (selectedFilteredIndex >= filtered.size()) {
            selectedFilteredIndex = Math.max(0, filtered.size() - 1);
        }
    }

    public void draw(Canvas c, UnifiedUiAdapter adapter, int vw, int vh) {
        if (!visible || c == null || adapter == null) return;
        layout(vw, vh);
        UnifiedUiAdapter.BagShopSnapshot bag = adapter.bagShop;
        rebuildFiltered(bag);

        fillPaint.setColor(0xB8090B14);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 16f, 255);
            for (int i = 0; i < 5; i++) {
                kit.drawTab(c, tabRects[i], i == activeCategory);
            }
            kit.drawWindow(c, gridArea);
            kit.drawWindow(c, detailArea);
        }

        c.drawText(bag.shopMode ? "CỬA HÀNG & TÚI ĐỒ" : "TÚI ĐỒ",
                ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        for (int i = 0; i < 5; i++) {
            titlePaint.setTextSize(6.6f);
            titlePaint.setColor(i == activeCategory ? 0xFFFFF4D6 : 0xFFB8AE9C);
            c.drawText(CAT_LABELS[i], tabRects[i].centerX(), tabRects[i].centerY() + 2.4f, titlePaint);
        }
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        // Item grid (up to 12 visible slots)
        for (int i = 0; i < 12; i++) {
            RectF sr = slotRects[i];
            UnifiedUiAdapter.BagItemEntry item = (i < filtered.size()) ? filtered.get(i) : null;
            int rarity = (item != null) ? item.rarity : 0;
            boolean sel = (item != null && i == selectedFilteredIndex);
            if (kit.isReady()) {
                kit.drawRaritySlot(c, rarity, sr, sel);
                if (item != null && item.iconKey != null && !item.iconKey.isEmpty()) {
                    kit.drawIconFit(c, item.iconKey, sr.centerX(), sr.centerY(), sr.width() * 0.62f, 255);
                }
            }
            if (item != null) {
                if (item.enhanceLevel > 0) {
                    smallPaint.setColor(0xFFFFD873);
                    smallPaint.setTextAlign(Paint.Align.LEFT);
                    c.drawText("+" + item.enhanceLevel, sr.left + 3f, sr.top + 8f, smallPaint);
                }
                if (item.quantity > 1) {
                    smallPaint.setColor(0xFFFFF5DF);
                    smallPaint.setTextAlign(Paint.Align.RIGHT);
                    c.drawText("x" + item.quantity, sr.right - 3f, sr.bottom - 3f, smallPaint);
                }
                if (item.equipped) {
                    smallPaint.setColor(0xFF7BE692);
                    smallPaint.setTextAlign(Paint.Align.LEFT);
                    c.drawText("E", sr.left + 3f, sr.bottom - 3f, smallPaint);
                }
            }
        }
        smallPaint.setTextAlign(Paint.Align.LEFT);

        // Detail panel
        UnifiedUiAdapter.BagItemEntry selItem =
                (selectedFilteredIndex >= 0 && selectedFilteredIndex < filtered.size())
                        ? filtered.get(selectedFilteredIndex) : null;
        if (selItem != null) {
            float dx = detailArea.left + 8f;
            float dy = detailArea.top + 14f;
            textPaint.setColor(0xFFFFEAB5);
            String title = selItem.enhanceLevel > 0
                    ? (selItem.nameVi + " +" + selItem.enhanceLevel) : selItem.nameVi;
            c.drawText(title, dx, dy, textPaint);

            smallPaint.setColor(0xFFD5CBB8);
            UnifiedUiArt.drawWrappedVi(c, selItem.descVi, dx, dy + 13f,
                    detailArea.width() - 16f, 10f, 5, smallPaint);

            if (selItem.isQuestItem) {
                smallPaint.setColor(0xFFE8B464);
                c.drawText("Vật phẩm nhiệm vụ • Không thể bán", dx, btnPrimaryRect.top - 6f, smallPaint);
            } else if (selItem.canSell && selItem.sellPriceXu > 0) {
                smallPaint.setColor(0xFFFFDF8A);
                c.drawText("Giá bán: " + selItem.sellPriceXu + " Xu", dx, btnPrimaryRect.top - 6f, smallPaint);
            }

            if (selItem.canUse || selItem.canEquip) {
                if (kit.isReady()) kit.drawButton(c, "btn_confirm", btnPrimaryRect, false, false);
                titlePaint.setTextSize(7.2f);
                c.drawText(selItem.canEquip ? (selItem.equipped ? "Tháo" : "Trang bị") : "Sử dụng",
                        btnPrimaryRect.centerX(), btnPrimaryRect.centerY() + 2.5f, titlePaint);
            }
            // Strictly hide Sell on quest items or unsellable items
            if (!selItem.isQuestItem && selItem.canSell) {
                if (kit.isReady()) kit.drawButton(c, "btn_cancel", btnSellRect, false, false);
                titlePaint.setTextSize(7.2f);
                c.drawText("Bán", btnSellRect.centerX(), btnSellRect.centerY() + 2.5f, titlePaint);
            }
            titlePaint.setTextSize(9.5f);
        } else {
            smallPaint.setColor(0xFFA89F8E);
            c.drawText("Chưa có vật phẩm trong mục này.", detailArea.left + 10f, detailArea.top + 20f, smallPaint);
        }

        // Bottom currency & capacity bar (Xu and Huyết Thạch strictly separated)
        float fy = panelRect.bottom - 10f;
        textPaint.setColor(0xFFFFDF8A);
        c.drawText("Xu: " + bag.xu, panelRect.left + 14f, fy, textPaint);
        textPaint.setColor(0xFFFF8898);
        c.drawText("Huyết Thạch: " + bag.huyetThach, panelRect.left + 96f, fy, textPaint);
        smallPaint.setColor(0xFFCFC3AC);
        c.drawText(adapter.hud.worldMode == UnifiedUiAdapter.WORLD_ORIGINAL_NS3 ? "Bình: " + adapter.hud.hpPotionCount + " HP / " + adapter.hud.mpPotionCount + " MP" : "Túi: " + bag.bagUsed + "/" + bag.bagMax, panelRect.left + 196f, fy, smallPaint);

        if (bag.pendingRewardsCount > 0) {
            if (kit.isReady()) kit.drawButton(c, "btn_reward", pendingBannerRect, false, false);
            titlePaint.setTextSize(6.6f);
            c.drawText("Thưởng chờ (" + bag.pendingRewardsCount + ")",
                    pendingBannerRect.centerX(), pendingBannerRect.centerY() + 2.3f, titlePaint);
            titlePaint.setTextSize(9.5f);
        }

        // Confirmation modal on top of everything
        if (confirmModalVisible) {
            fillPaint.setColor(0xAA04050A);
            c.drawRect(0f, 0f, vw, vh, fillPaint);
            if (kit.isReady()) {
                kit.drawWindow(c, modalRect);
                kit.drawButton(c, "btn_confirm", modalYesRect, false, false);
                kit.drawButton(c, "btn_cancel", modalNoRect, false, false);
            }
            titlePaint.setTextSize(8.2f);
            c.drawText("XÁC NHẬN", modalRect.centerX(), modalRect.top + 16f, titlePaint);
            smallPaint.setColor(0xFFF3E8D2);
            UnifiedUiArt.drawWrappedVi(c, confirmPromptVi, modalRect.left + 14f, modalRect.top + 34f,
                    modalRect.width() - 28f, 11f, 3, smallPaint);
            titlePaint.setTextSize(7.4f);
            c.drawText("Đồng ý", modalYesRect.centerX(), modalYesRect.centerY() + 2.5f, titlePaint);
            c.drawText("Hủy", modalNoRect.centerX(), modalNoRect.centerY() + 2.5f, titlePaint);
            titlePaint.setTextSize(9.5f);
        }
    }

    /** Consumes all touches while visible (zero click-through). */
    public void handleTouchUp(float x, float y, UnifiedUiAdapter adapter, Listener listener) {
        if (!visible || adapter == null) return;
        UnifiedUiAdapter.BagShopSnapshot bag = adapter.bagShop;
        rebuildFiltered(bag);

        if (confirmModalVisible) {
            if (modalYesRect.contains(x, y)) {
                Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_CONFIRM);
                confirmModalVisible = false;
                if (listener != null && confirmItemId != null && !confirmItemId.isEmpty()) {
                    listener.onSellItemConfirmed(confirmItemId);
                }
            } else if (modalNoRect.contains(x, y) || !modalRect.contains(x, y)) {
                Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_BACK);
                confirmModalVisible = false;
            }
            return;
        }

        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            close();
            return;
        }
        for (int i = 0; i < 5; i++) {
            if (tabRects[i].contains(x, y)) {
                activeCategory = i;
                selectedFilteredIndex = 0;
                return;
            }
        }
        for (int i = 0; i < 12 && i < filtered.size(); i++) {
            if (slotRects[i].contains(x, y)) {
                selectedFilteredIndex = i;
                return;
            }
        }
        if (bag.pendingRewardsCount > 0 && pendingBannerRect.contains(x, y)) {
            if (listener != null) listener.onClaimPendingRewards();
            return;
        }
        UnifiedUiAdapter.BagItemEntry selItem =
                (selectedFilteredIndex >= 0 && selectedFilteredIndex < filtered.size())
                        ? filtered.get(selectedFilteredIndex) : null;
        if (selItem != null) {
            if ((selItem.canUse || selItem.canEquip) && btnPrimaryRect.contains(x, y)) {
                if (listener != null) {
                    if (selItem.canEquip) listener.onEquipItem(selItem.itemId);
                    else listener.onUseItem(selItem.itemId);
                }
                return;
            }
            if (!selItem.isQuestItem && selItem.canSell && btnSellRect.contains(x, y)) {
                confirmItemId = selItem.itemId;
                confirmPromptVi = "Xác nhận bán " + selItem.nameVi + " với giá " + selItem.sellPriceXu + " Xu?";
                confirmModalVisible = true;
            }
        }
    }
}
