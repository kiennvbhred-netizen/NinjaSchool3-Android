package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Merchant Akane's Village Shop Overlay (v0.7 Dot 3.5B6A).
 * Sells HP/MP potions and basic consumables/Blood Stones for Xu (NO Legendaries).
 * Validates Xu and bag capacity via C++ NativeExpansion.nativeShopBuyItem.
 */
public final class ShopOverlay {
    public static final class OfferRow {
        public String itemId;
        public String name;
        public String desc;
        public String icon;
        public int price;
        public int qty;
        public final RectF buyRect = new RectF();
    }

    public boolean open = false;
    private int money = 0;
    private int bagUsed = 0;
    private int bagMax = 40;
    private String statusMsg = "Chào bạn! Chọn vật phẩm cần mua cho chuyến đi rừng.";
    private int statusColor = 0xFFFFE4A0;
    private final List<OfferRow> offers = new ArrayList<OfferRow>();

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF panel = new RectF();
    private final RectF btnClose = new RectF();
    private final RectF dstR = new RectF();

    public ShopOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
    }

    public void show() {
        open = true;
        statusMsg = "Chào bạn! Chọn vật phẩm cần mua cho chuyến đi rừng.";
        statusColor = 0xFFFFE4A0;
        refreshFromNative();
    }

    public void close() {
        open = false;
    }

    public void refreshFromNative() {
        offers.clear();
        try {
            String raw = NativeExpansion.nativeGetAkaneShopJson();
            if (raw == null || raw.isEmpty()) return;
            JSONObject o = new JSONObject(raw);
            money = o.optInt("money", 0);
            bagUsed = o.optInt("bagUsed", 0);
            bagMax = o.optInt("bagMax", 40);
            JSONArray arr = o.optJSONArray("items");
            if (arr != null) {
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject it = arr.optJSONObject(i);
                    if (it == null) continue;
                    OfferRow r = new OfferRow();
                    r.itemId = it.optString("itemId", "");
                    r.name = it.optString("name", r.itemId);
                    r.desc = it.optString("desc", "");
                    r.icon = it.optString("icon", r.itemId);
                    r.price = it.optInt("price", 40);
                    r.qty = it.optInt("qty", 1);
                    offers.add(r);
                }
            }
        } catch (Exception ignored) {}
    }

    public boolean onTouch(float lx, float ly, boolean down) {
        if (!open || !down) return false;
        if (btnClose.contains(lx, ly) || !panel.contains(lx, ly)) {
            close();
            return false;
        }
        UnifiedCombatBridge ucb = UnifiedCombatBridge.getSharedInstance();
        boolean cdeOn = (ucb != null && ucb.isInitialized());
        int ownedMask = cdeOn ? ucb.getOwnedSwordsMask() : 0;
        for (int i = 0; i < offers.size(); i++) {
            OfferRow r = offers.get(i);
            if (r.buyRect.contains(lx, ly)) {
                if (cdeOn) {
                    SwordShopHintAdapter.ShopRowModel hint = SwordShopHintAdapter.resolveShopRow(true, r.itemId, ownedMask);
                    if (!hint.isBuyButtonEnabled()) {
                        statusMsg = hint.displayMessageVi;
                        statusColor = (hint.mode == SwordShopHintAdapter.MODE_ALREADY_OWNED) ? 0xFF86EFAC : 0xFFFDE68A;
                        return false;
                    }
                }
                try {
                    // 4.0BK Fix1 (BUG-40BK-02): Single atomic transaction when 4.0H is enabled (ZERO split calls)
                    String resStr;
                    if (UnifiedEconomyBridge.isEnabled()) {
                        String jid = UnifiedEconomyBridge.resolveActiveJourneyId();
                        resStr = UnifiedEconomyBridge.atomicShopBuyIfEnabled(
                                UnifiedEconomyBridge.nextTxId("shop_buy"), jid,
                                UnifiedEconomyBridge.WORLD_HUYET_NGUYET_HD, r.itemId, Math.max(1, r.qty));
                    } else {
                        resStr = NativeExpansion.nativeShopBuyItem(r.itemId);
                    }
                    JSONObject res = new JSONObject(resStr);
                    boolean ok = res.optBoolean("succeeded", false);
                    String reason = res.optString("reason", "");
                    int errCode = res.optInt("errorCode", ok ? 0 : -1);
                    if (ok) {
                        if (!UnifiedEconomyBridge.isEnabled()) {
                            Audio40K2Manager.cue(Audio40K2Bridge.EVT_SHOP_BUY_SELL);
                        }
                        statusMsg = "Đã mua " + r.name + " (-" + r.price + " Xu)!";
                        statusColor = 0xFF86EFAC;
                        refreshFromNative();
                        return true; // mutated -> caller saves progress
                    } else if ("not_enough_xu".equals(reason) || errCode == UnifiedEconomyBridge.ERR_INSUFFICIENT_XU) {
                        statusMsg = "Không đủ Xu để mua " + r.name + "!";
                        statusColor = 0xFFFCA5A5;
                    } else if ("bag_full".equals(reason) || errCode == UnifiedEconomyBridge.ERR_BAG_FULL) {
                        statusMsg = "Túi đồ đã đầy (40/40 ô), không thể mua thêm!";
                        statusColor = 0xFFFCA5A5;
                    } else if (errCode > 0) {
                        statusMsg = UnifiedEconomyBridge.describeErrorVi(errCode);
                        statusColor = 0xFFFCA5A5;
                    } else {
                        statusMsg = "Không thể mua vật phẩm này.";
                        statusColor = 0xFFFCA5A5;
                    }
                } catch (Exception ignored) {}
                return false;
            }
        }
        return false;
    }

    public void render(Canvas c, ItemIconAtlas itemAtlas, MapAssetManager mapAssets, int worldW) {
        if (!open) return;
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xB806030A);
        c.drawRect(0f, 0f, worldW, 240f, p);

        float pw = Math.min(344f, worldW - 28f);
        float px0 = (worldW - pw) * 0.5f;
        panel.set(px0, 14f, px0 + pw, 226f);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panel);
            kit.drawDivider(c, panel.left + 14f, panel.right - 14f, panel.top + 41f, 5f);
        } else {
            p.setColor(0xF51A1019);
            c.drawRoundRect(panel, 10f, 10f, p);
        }
        p.setStyle(Paint.Style.FILL);

        // Header with Akane portrait inside AI portrait_frame
        Bitmap por = mapAssets.getNpcPortrait("npc_akane");
        if (por != null && !por.isRecycled()) {
            dstR.set(panel.left + 10f, panel.top + 7f, panel.left + 40f, panel.top + 37f);
            if (kit.isReady()) {
                kit.drawPortraitFrame(c, dstR);
            }
            c.drawBitmap(por, null, dstR, bmpPaint);
        }
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(10.2f);
        p.setColor(0xFFFFF1D0);
        c.drawText("Cửa Hàng Phong Nguyệt – Akane", panel.left + 48f, panel.top + 19f, p);

        p.setTextSize(7.6f);
        p.setColor(0xFFFDE68A);
        c.drawText("Xu hiện có: " + money + " Xu    |    Túi đồ: " + bagUsed + "/" + bagMax, panel.left + 48f, panel.top + 32f, p);

        btnClose.set(panel.right - 25f, panel.top + 6f, panel.right - 7f, panel.top + 24f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", btnClose, 248);
            kit.drawIconFit(c, "ico_close", btnClose.centerX(), btnClose.centerY(), 11f, 245);
        } else {
            p.setColor(0xFF7F1D1D);
            c.drawRoundRect(btnClose, 5f, 5f, p);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(9f);
            p.setColor(0xFFFFFFFF);
            c.drawText("✕", btnClose.centerX(), btnClose.centerY() + 3f, p);
        }

        // Item rows
        float rowY = panel.top + 45f;
        float rowH = 28f;
        for (int i = 0; i < offers.size(); i++) {
            OfferRow r = offers.get(i);
            float y0 = rowY + i * (rowH + 3f);
            dstR.set(panel.left + 10f, y0, panel.right - 10f, y0 + rowH);
            if (kit.isReady()) {
                kit.drawTab(c, dstR, false);
            } else {
                p.setColor(0xD8241724);
                c.drawRoundRect(dstR, 6f, 6f, p);
            }
            itemAtlas.drawSlotBox(c, panel.left + 14f, y0 + 2.5f, 23f, 1, false, true);
            itemAtlas.drawIcon(c, r.icon, panel.left + 16f, y0 + 4.5f, 19f);

            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(8.3f);
            p.setColor(0xFFFFF7ED);
            c.drawText(r.name, panel.left + 42f, y0 + 11.5f, p);
            p.setTextSize(6.7f);
            p.setColor(0xFFD6C8B0);
            c.drawText(r.desc, panel.left + 42f, y0 + 22f, p);

            UnifiedCombatBridge ucbR = UnifiedCombatBridge.getSharedInstance();
            SwordShopHintAdapter.ShopRowModel hintR = (ucbR != null && ucbR.isInitialized())
                    ? SwordShopHintAdapter.resolveShopRow(true, r.itemId, ucbR.getOwnedSwordsMask()) : null;
            boolean isHintRow = (hintR != null && !hintR.isBuyButtonEnabled());
            r.buyRect.set(panel.right - 70f, y0 + 4f, panel.right - 14f, y0 + rowH - 4f);
            boolean canAfford = !isHintRow && (money >= r.price);
            if (kit.isReady()) {
                kit.drawButton(c, isHintRow ? "btn_confirm" : (canAfford ? "btn_reward" : "btn_cancel"), r.buyRect, false, !canAfford && !isHintRow);
            } else {
                p.setColor(isHintRow ? 0xFF1D4ED8 : (canAfford ? 0xFF15803D : 0xFF475569));
                c.drawRoundRect(r.buyRect, 5f, 5f, p);
            }
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.4f);
            p.setColor((canAfford || isHintRow) ? 0xFFFFFBEB : 0xFFCBD5E1);
            String btnLbl = isHintRow ? (hintR.mode == SwordShopHintAdapter.MODE_ALREADY_OWNED ? "Đã Có" : ("Đấu " + hintR.linkedArenaId)) : (r.price + " Xu");
            c.drawText(btnLbl, r.buyRect.centerX(), r.buyRect.centerY() + 2.8f, p);
        }

        // Bottom status bar
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(7.6f);
        p.setColor(statusColor);
        c.drawText(statusMsg, panel.centerX(), panel.bottom - 7f, p);
    }
}
