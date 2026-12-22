package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0I Unified Dual-World Scroll Map Overlay (Java 8 Android Canvas, logical 240p).
 * Displays BOTH Ninja School 3 (left) and Huyet Nguyet (right) linked by Cổng Ounio (Map 14 <-> Map 101)
 * on the bespoke painted Japanese ink-wash scroll (dual_world_map_scroll.png).
 * - Shows current location, discovered zones, NPC/shrine/shop/quest markers, and locked conditions.
 * - Never auto-unlocks zones and never triggers fast travel unless node.canFastTravel is explicitly true.
 */
public final class UnifiedUiDualWorldMapOverlay {
    public interface Listener {
        void onRequestFastTravel(int mapId);
    }

    private boolean visible = false;
    private int selectedNodeIndex = -1;

    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF scrollRect = new RectF();
    private final RectF infoBarRect = new RectF();
    private final RectF travelBtnRect = new RectF();
    private final Rect srcBmp = new Rect();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint strokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint smallPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiDualWorldMapOverlay() {
        fillPaint.setStyle(Paint.Style.FILL);
        strokePaint.setStyle(Paint.Style.STROKE);
        strokePaint.setStrokeWidth(1.4f);

        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);
        labelPaint.setTextAlign(Paint.Align.LEFT);
        labelPaint.setColor(0xFFFFF1D0);
        labelPaint.setTextSize(7.4f);

        smallPaint.setTypeface(Typeface.DEFAULT);
        smallPaint.setTextAlign(Paint.Align.LEFT);
        smallPaint.setColor(0xFFD5CBB8);
        smallPaint.setTextSize(6.6f);
    }

    public boolean isVisible() { return visible; }

    public void open(UnifiedUiAdapter adapter) {
        this.visible = true;
        this.selectedNodeIndex = -1;
        if (adapter != null) {
            for (int i = 0; i < adapter.mapNodes.size(); i++) {
                if (adapter.mapNodes.get(i).isCurrent) {
                    selectedNodeIndex = i;
                    break;
                }
            }
            if (selectedNodeIndex < 0 && !adapter.mapNodes.isEmpty()) selectedNodeIndex = 0;
        }
    }

    public void close() { this.visible = false; }

    public void layout(int vw, int vh) {
        float pw = Math.min(392f, vw - 16f);
        float ph = Math.min(216f, vh - 12f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.24f, py - 5f, px + pw * 0.76f, py + 15f);
        closeRect.set(px + pw - 24f, py + 4f, px + pw - 4f, py + 24f);

        infoBarRect.set(px + 10f, py + ph - 32f, px + pw - 10f, py + ph - 8f);
        travelBtnRect.set(infoBarRect.right - 74f, infoBarRect.top + 3f, infoBarRect.right - 6f, infoBarRect.bottom - 3f);

        float mapTop = py + 18f;
        float mapBot = infoBarRect.top - 4f;
        float availW = pw - 20f;
        float availH = mapBot - mapTop;
        float aspect = 16f / 9f;
        float sw = availW;
        float sh = sw / aspect;
        if (sh > availH) {
            sh = availH;
            sw = sh * aspect;
        }
        float sx = px + (pw - sw) * 0.5f;
        float sy = mapTop + (availH - sh) * 0.5f;
        scrollRect.set(sx, sy, sx + sw, sy + sh);
    }

    public void draw(Canvas c, UnifiedUiAdapter adapter, int vw, int vh) {
        if (!visible || c == null || adapter == null) return;
        layout(vw, vh);

        fillPaint.setColor(0xC2090B14);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        UnifiedUiArt art = UnifiedUiArt.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 16f, 255);
            kit.drawWindow(c, infoBarRect);
        }
        c.drawText("BẢN ĐỒ HAI THẾ GIỚI", ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        Bitmap scroll = art.getDualWorldMapScroll();
        if (scroll != null) {
            srcBmp.set(0, 0, scroll.getWidth(), scroll.getHeight());
            c.drawBitmap(scroll, srcBmp, scrollRect, bmpPaint);
        }

        // Realm headers
        titlePaint.setTextSize(6.8f);
        titlePaint.setColor(0xFFFFE5B4);
        c.drawText("NINJA SCHOOL 3", scrollRect.left + scrollRect.width() * 0.23f, scrollRect.top + 8f, titlePaint);
        titlePaint.setColor(0xFFFFD8A8);
        c.drawText("HUYẾT NGUYỆT", scrollRect.left + scrollRect.width() * 0.77f, scrollRect.top + 8f, titlePaint);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        // Draw map nodes over the painted scroll
        for (int i = 0; i < adapter.mapNodes.size(); i++) {
            UnifiedUiAdapter.MapNodeEntry n = adapter.mapNodes.get(i);
            float nx = scrollRect.left + n.normX * scrollRect.width();
            float ny = scrollRect.top + n.normY * scrollRect.height();
            boolean selected = (i == selectedNodeIndex);

            if (n.isCurrent) {
                fillPaint.setColor(0x55FFD866);
                c.drawCircle(nx, ny, 9.5f, fillPaint);
            }
            if (selected) {
                strokePaint.setColor(0xFFFFE58A);
                c.drawCircle(nx, ny, 8.2f, strokePaint);
            }

            if (kit.isReady()) {
                String icon = !n.discovered ? "ico_locked"
                        : (n.isPortalOunio ? "ico_map" : (n.hasQuest ? "ico_q_avail" : "btn_round_frame"));
                kit.drawIconFit(c, icon, nx, ny, n.isPortalOunio ? 13.5f : 11.5f, 255);
            }
            if (n.isCurrent) {
                fillPaint.setColor(0xFF7BE692);
                c.drawCircle(nx + 5f, ny - 5f, 2.4f, fillPaint);
            }
        }

        // Selected node details bar
        UnifiedUiAdapter.MapNodeEntry sel =
                (selectedNodeIndex >= 0 && selectedNodeIndex < adapter.mapNodes.size())
                        ? adapter.mapNodes.get(selectedNodeIndex) : null;
        if (sel != null) {
            float ix = infoBarRect.left + 8f;
            String realm = (sel.worldMode == UnifiedUiAdapter.WORLD_ORIGINAL_NS3)
                    ? "Thế giới gốc" : "Huyết Nguyệt";
            String status = sel.isCurrent ? " • Vị trí hiện tại"
                    : (sel.discovered ? " • Đã khám phá" : " • Đang khóa");
            labelPaint.setColor(0xFFFFEAB5);
            c.drawText(sel.nameVi + " (" + realm + status + ")", ix, infoBarRect.top + 10.5f, labelPaint);

            if (!sel.discovered && sel.lockReasonVi != null && !sel.lockReasonVi.isEmpty()) {
                smallPaint.setColor(0xFFFFA59E);
                c.drawText("Điều kiện mở: " + sel.lockReasonVi, ix, infoBarRect.bottom - 4.5f, smallPaint);
            } else {
                StringBuilder tags = new StringBuilder();
                if (sel.isPortalOunio) tags.append("Cổng Ounio  ");
                if (sel.hasNpc) tags.append("NPC  ");
                if (sel.hasShrine) tags.append("Đền lưu  ");
                if (sel.hasShop) tags.append("Cửa hàng  ");
                if (sel.hasQuest) tags.append("Nhiệm vụ");
                smallPaint.setColor(0xFFD5CBB8);
                c.drawText(tags.length() > 0 ? tags.toString() : "Khu vực khám phá", ix, infoBarRect.bottom - 4.5f, smallPaint);
            }

            if (sel.discovered && sel.canFastTravel && !sel.isCurrent) {
                if (kit.isReady()) kit.drawButton(c, "btn_confirm", travelBtnRect, false, false);
                titlePaint.setTextSize(6.8f);
                c.drawText("Di chuyển", travelBtnRect.centerX(), travelBtnRect.centerY() + 2.3f, titlePaint);
                titlePaint.setTextSize(9.5f);
            }
        }
    }

    /** Consumes all touches while visible (zero click-through). */
    public boolean handleTouchUp(float x, float y, UnifiedUiAdapter adapter, Listener listener) {
        if (!visible || adapter == null) return false;
        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            close();
            return true;
        }
        // Check fast-travel button ONLY when explicitly permitted by gameplay rules
        if (selectedNodeIndex >= 0 && selectedNodeIndex < adapter.mapNodes.size()
                && travelBtnRect.contains(x, y)) {
            UnifiedUiAdapter.MapNodeEntry sel = adapter.mapNodes.get(selectedNodeIndex);
            if (sel.discovered && sel.canFastTravel && !sel.isCurrent && listener != null) {
                listener.onRequestFastTravel(sel.mapId);
                close();
                return true;
            }
        }
        // Select nearest map node within hit radius
        int bestIdx = -1;
        float bestDistSq = 18f * 18f;
        for (int i = 0; i < adapter.mapNodes.size(); i++) {
            UnifiedUiAdapter.MapNodeEntry n = adapter.mapNodes.get(i);
            float nx = scrollRect.left + n.normX * scrollRect.width();
            float ny = scrollRect.top + n.normY * scrollRect.height();
            float dx = x - nx;
            float dy = y - ny;
            float d2 = dx * dx + dy * dy;
            if (d2 <= bestDistSq) {
                bestDistSq = d2;
                bestIdx = i;
            }
        }
        if (bestIdx >= 0) selectedNodeIndex = bestIdx;
        return false;
    }
}
