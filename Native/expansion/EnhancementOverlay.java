package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import org.json.JSONObject;

/**
 * Japanese Forge Enhancement Overlay (+0 to +10, safe-fail, +5% linear base stat/level).
 */
public final class EnhancementOverlay {
    private static final int[] XU_COST    = { 80, 120, 160, 220, 300, 420, 560, 740, 960, 1250 };
    private static final int[] STONE_COST = { 1, 1, 2, 2, 3, 4, 5, 6, 8, 10 };
    private static final int[] RATE_PCT   = { 100, 100, 100, 90, 90, 75, 75, 60, 50, 40 };

    public boolean open = false;
    public boolean isEquipped = false;
    public int targetId = 0; // slot if isEquipped else uid
    public String itemId = "";
    public int enhanceLevel = 0;

    private String statusMsg = "";
    private boolean lastSucceeded = false;
    private float flashTimer = 0f;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF panel = new RectF();
    private final RectF btnEnhance = new RectF();
    private final RectF btnClose = new RectF();
    private final RectF tmpR = new RectF();

    public void show(boolean equipped, int target, String id, int curLevel) {
        this.open = true;
        this.isEquipped = equipped;
        this.targetId = target;
        this.itemId = id != null ? id : "";
        this.enhanceLevel = curLevel;
        this.statusMsg = "Thất bại chỉ mất Xu & Huyết Thạch, KHÔNG vỡ hay tụt cấp đồ.";
        this.lastSucceeded = false;
        this.flashTimer = 0f;
    }

    public void close() {
        open = false;
    }

    public void update(float dt) {
        if (flashTimer > 0f) flashTimer = Math.max(0f, flashTimer - dt);
    }

    /** Returns true if an enhancement was attempted (caller should refresh stats/save). */
    public boolean onTouch(float lx, float ly, boolean down) {
        if (!open || !down) return false;
        if (btnClose.contains(lx, ly) || !panel.contains(lx, ly)) {
            open = false;
            return false;
        }
        if (btnEnhance.contains(lx, ly) && enhanceLevel < 10) {
            if (UnifiedEconomyBridge.isEnabled()) {
                String jid = UnifiedEconomyBridge.resolveActiveJourneyId();
                int rc = UnifiedEconomyBridge.enhanceItemIfEnabled(
                        UnifiedEconomyBridge.nextTxId("enhance"), jid, targetId, isEquipped, 0.25f);
                if (rc != UnifiedEconomyBridge.ERR_OK) {
                    statusMsg = UnifiedEconomyBridge.describeErrorVi(rc);
                    lastSucceeded = false;
                    return false;
                }
            }
            String resJson = NativeExpansion.nativeRpgEnhance(isEquipped, targetId);
            try {
                JSONObject o = new JSONObject(resJson);
                boolean attempted = o.optBoolean("attempted", false);
                lastSucceeded = o.optBoolean("succeeded", false);
                enhanceLevel = o.optInt("newLevel", enhanceLevel);
                statusMsg = o.optString("reason", "");
                if (attempted) {
                    flashTimer = 0.55f;
                    return true;
                }
            } catch (Exception ignored) {}
        }
        return false;
    }

    public void render(Canvas c, ItemIconAtlas atlas, int worldW, int playerXu, int playerStones) {
        if (!open) return;
        ItemIconAtlas.ItemMeta meta = atlas.getMeta(itemId);
        if (meta == null) return;

        p.setStyle(Paint.Style.FILL);
        p.setColor(0xC005070D);
        c.drawRect(0f, 0f, worldW, 240f, p);

        float pw = Math.min(266f, worldW - 40f);
        float ph = 188f;
        float px = (worldW - pw) * 0.5f;
        float py = (240f - ph) * 0.5f;
        panel.set(px, py, px + pw, py + ph);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panel);
            kit.drawDivider(c, px + 14f, px + pw - 14f, py + 23f, 5f);
        } else {
            p.setColor(0xF614111C);
            c.drawRoundRect(panel, 8f, 8f, p);
        }
        p.setStyle(Paint.Style.FILL);

        // Title
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(9.3f);
        p.setColor(0xFFFFE6A3);
        c.drawText("RÈN CƯỜNG HÓA HUYẾT NGUYỆT", px + 12f, py + 17f, p);

        btnClose.set(px + pw - 23f, py + 5f, px + pw - 5f, py + 23f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", btnClose, 248);
            kit.drawIconFit(c, "ico_close", btnClose.centerX(), btnClose.centerY(), 10.5f, 245);
        } else {
            p.setColor(0xFF3B1520);
            c.drawRoundRect(btnClose, 3f, 3f, p);
            p.setColor(0xFFFCA5A5);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.5f);
            c.drawText("X", btnClose.centerX(), btnClose.centerY() + 3f, p);
        }

        // Forge Icon + Seal Burst Animation
        float icx = px + 36f;
        float icy = py + 56f;
        if (flashTimer > 0f && atlas.equipSheet != null && !atlas.equipSheet.isRecycled()) {
            Rect seal = atlas.getEquipRect("vfx_enhance_seal");
            if (seal != null) {
                float s = 54f + (0.55f - flashTimer) * 32f;
                bmpPaint.setAlpha((int) (Math.min(1f, flashTimer * 2.2f) * 240));
                tmpR.set(icx - s * 0.5f, icy - s * 0.5f, icx + s * 0.5f, icy + s * 0.5f);
                c.drawBitmap(atlas.equipSheet, seal, tmpR, bmpPaint);
                bmpPaint.setAlpha(255);
            }
        }
        atlas.drawSlotBox(c, icx - 20f, icy - 20f, 40f, meta.rarity, true, true);
        atlas.drawIcon(c, meta.icon, icx - 18f, icy - 18f, 36f);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(8.8f);
        p.setColor(ItemIconAtlas.rarityBorderColor(meta.rarity));
        c.drawText(meta.name + " +" + enhanceLevel, px + 66f, py + 43f, p);

        int nextLv = Math.min(10, enhanceLevel + 1);
        p.setTextSize(7.2f);
        p.setColor(0xFFE2E8F0);
        if (enhanceLevel >= 10) {
            p.setColor(0xFFFDE047);
            c.drawText("Đã đạt cấp tối đa (+10: +50% chỉ số gốc)!", px + 66f, py + 57f, p);
        } else {
            c.drawText("Cấp tiếp theo: +" + enhanceLevel + " -> +" + nextLv + " (+" + (nextLv * 5) + "% gốc)", px + 66f, py + 56f, p);
            float sy = py + 68f;
            if (meta.atk > 0) {
                p.setColor(0xFF4ADE80);
                c.drawText("ATK: +" + ItemIconAtlas.scaledStat(meta.atk, enhanceLevel)
                        + " -> +" + ItemIconAtlas.scaledStat(meta.atk, nextLv), px + 66f, sy, p);
                sy += 10f;
            }
            if (meta.def > 0) {
                p.setColor(0xFF4ADE80);
                c.drawText("DEF: +" + ItemIconAtlas.scaledStat(meta.def, enhanceLevel)
                        + " -> +" + ItemIconAtlas.scaledStat(meta.def, nextLv), px + 66f, sy, p);
                sy += 10f;
            }
            if (meta.hp > 0) {
                p.setColor(0xFF4ADE80);
                c.drawText("HP: +" + ItemIconAtlas.scaledStat(meta.hp, enhanceLevel)
                        + " -> +" + ItemIconAtlas.scaledStat(meta.hp, nextLv), px + 66f, sy, p);
                sy += 10f;
            }

            int xuNeed = XU_COST[enhanceLevel];
            int stNeed = STONE_COST[enhanceLevel];
            int rate = RATE_PCT[enhanceLevel];

            p.setTextSize(7.5f);
            p.setColor(rate >= 90 ? 0xFF4ADE80 : (rate >= 60 ? 0xFFFDE047 : 0xFFFB923C));
            c.drawText("Tỷ lệ thành công: " + rate + "%", px + 14f, py + 114f, p);

            p.setColor(playerXu >= xuNeed ? 0xFFE2E8F0 : 0xFFF87171);
            c.drawText("Chi phí Xu: " + xuNeed + " (Có: " + playerXu + ")", px + 14f, py + 126f, p);

            p.setColor(playerStones >= stNeed ? 0xFFE2E8F0 : 0xFFF87171);
            c.drawText("Huyết Thạch: " + stNeed + " (Có: " + playerStones + ")", px + 14f, py + 138f, p);
        }

        // Status message
        p.setTextSize(6.6f);
        p.setColor(lastSucceeded ? 0xFF4ADE80 : 0xFFFCA5A5);
        c.drawText(statusMsg, px + 14f, py + 153f, p);

        // Enhance CTA button
        btnEnhance.set(px + pw * 0.5f - 62f, py + ph - 27f, px + pw * 0.5f + 62f, py + ph - 7f);
        boolean canGo = enhanceLevel < 10 && playerXu >= XU_COST[enhanceLevel] && playerStones >= STONE_COST[enhanceLevel];
        if (kit.isReady()) {
            kit.drawButton(c, canGo ? "btn_reward" : "btn_cancel", btnEnhance, false, !canGo);
        } else {
            p.setColor(canGo ? 0xFFB91C1C : 0xFF334155);
            c.drawRoundRect(btnEnhance, 5f, 5f, p);
        }
        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(8.0f);
        p.setColor(canGo ? 0xFFFFFBEB : 0xFF94A3B8);
        c.drawText(enhanceLevel >= 10 ? "ĐÃ TỐI ĐA +10" : "CƯỜNG HÓA NGAY", btnEnhance.centerX(), btnEnhance.centerY() + 2.8f, p);
    }
}
