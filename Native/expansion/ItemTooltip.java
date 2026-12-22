package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;

/**
 * Japanese RPG Item Detail & Side-by-Side Comparison Tooltip (v0.7 Dot 3.5B5).
 * Shows exact stats, green/red comparison deltas vs equipped item in same slot,
 * set bonus status, passive description, and interactive action buttons.
 */
public final class ItemTooltip {
    public static final int ACT_NONE     = 0;
    public static final int ACT_PRIMARY  = 1; // Equip / Unequip / Use
    public static final int ACT_ENHANCE  = 2;
    public static final int ACT_LOCK     = 3;
    public static final int ACT_SALVAGE  = 4;
    public static final int ACT_CLOSE    = 5;

    public boolean open = false;
    public boolean fromEquipped = false;
    public int slotIdx = -1;
    public int uid = 0;
    public String itemId = "";
    public int qty = 1;
    public int enhanceLevel = 0;
    public boolean locked = false;

    // Optional currently equipped item in same slot for comparison
    public String cmpItemId = "";
    public int cmpEnhanceLevel = 0;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF panelRect = new RectF();
    private final RectF btnPrimary = new RectF();
    private final RectF btnEnhance = new RectF();
    private final RectF btnLock = new RectF();
    private final RectF btnSalvage = new RectF();
    private boolean confirmSalvage;
    private final RectF btnCancel = new RectF();
    private final RectF btnClose = new RectF();

    public void show(boolean fromEq, int slot, int itemUid, String id, int quantity, int enh, boolean isLocked,
                     String compareId, int compareEnh) {
        this.open = true;
        confirmSalvage = false;
        this.fromEquipped = fromEq;
        this.slotIdx = slot;
        this.uid = itemUid;
        this.itemId = id != null ? id : "";
        this.qty = quantity;
        this.enhanceLevel = enh;
        this.locked = isLocked;
        this.cmpItemId = compareId != null ? compareId : "";
        this.cmpEnhanceLevel = compareEnh;
    }

    public void close() {
        open = false;
    }

    public int onTouch(float lx, float ly, boolean down) {
        if (!open || !down) return ACT_NONE;
        if (btnClose.contains(lx, ly) || !panelRect.contains(lx, ly)) {
            open = false;
            return ACT_CLOSE;
        }
        if (confirmSalvage) {
            if (btnCancel.contains(lx, ly)) {
                confirmSalvage = false;
                btnSalvage.setEmpty();
            } else if (!locked && !fromEquipped && btnSalvage.contains(lx, ly)) {
                confirmSalvage = false;
                btnSalvage.setEmpty();
                open = false;
                return ACT_SALVAGE;
            }
            return ACT_NONE;
        }
        if (btnPrimary.width() > 0f && btnPrimary.contains(lx, ly)) return ACT_PRIMARY;
        if (btnEnhance.width() > 0f && btnEnhance.contains(lx, ly)) return ACT_ENHANCE;
        if (btnLock.width() > 0f && btnLock.contains(lx, ly)) return ACT_LOCK;
        if (btnSalvage.width() > 0f && btnSalvage.contains(lx, ly)) {
            confirmSalvage = true;
            btnSalvage.setEmpty();
            btnCancel.setEmpty();
        }
        return ACT_NONE;
    }

    public void render(Canvas c, ItemIconAtlas atlas, int worldW, int setPiecesCount) {
        if (!open) return;
        ItemIconAtlas.ItemMeta meta = atlas.getMeta(itemId);
        if (meta == null) return;

        // Dim backdrop
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xAA05070D);
        c.drawRect(0f, 0f, worldW, 240f, p);

        float pw = Math.min(256f, worldW - 44f);
        float ph = 186f;
        float px = (worldW - pw) * 0.5f;
        float py = (240f - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);

        // Panel body (AI lacquer frame + divider)
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawDivider(c, px + 14f, px + pw - 14f, py + 47f, 5f);
        } else {
            p.setColor(0xF5111624);
            c.drawRoundRect(panelRect, 7f, 7f, p);
        }
        p.setStyle(Paint.Style.FILL);

        // Close X
        btnClose.set(px + pw - 23f, py + 5f, px + pw - 5f, py + 23f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", btnClose, 248);
            kit.drawIconFit(c, "ico_close", btnClose.centerX(), btnClose.centerY(), 10.5f, 245);
        } else {
            p.setColor(0xFF331822);
            c.drawRoundRect(btnClose, 3f, 3f, p);
            p.setColor(0xFFFCA5A5);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.5f);
            c.drawText("X", btnClose.centerX(), btnClose.centerY() + 3f, p);
        }

        // Icon + Header
        atlas.drawSlotBox(c, px + 10f, py + 10f, 34f, meta.rarity, false, true);
        atlas.drawIcon(c, meta.icon, px + 12f, py + 12f, 30f);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(9.2f);
        p.setColor(ItemIconAtlas.rarityBorderColor(meta.rarity));
        String title = meta.name + (enhanceLevel > 0 ? (" +" + enhanceLevel) : "");
        c.drawText(title, px + 50f, py + 21f, p);

        p.setTextSize(6.8f);
        p.setColor(0xFFCBD5E1);
        String sub = ItemIconAtlas.rarityName(meta.rarity)
                + ("equipment".equals(meta.category) ? (" • " + ItemIconAtlas.slotName(meta.slot)) : (" • SL: " + qty))
                + (locked ? " • [ĐÃ KHÓA]" : "");
        c.drawText(sub, px + 50f, py + 32f, p);

        // Stats + side-by-side comparison diff
        float sy = py + 54f;
        ItemIconAtlas.ItemMeta cmp = (!fromEquipped && !cmpItemId.isEmpty()) ? atlas.getMeta(cmpItemId) : null;
        if ("equipment".equals(meta.category)) {
            if (cmp != null) {
                p.setTextSize(6.2f);
                p.setColor(0xFF94A3B8);
                c.drawText("So sánh với đang mặc: " + cmp.name + (cmpEnhanceLevel > 0 ? " +" + cmpEnhanceLevel : ""), px + 10f, sy - 4f, p);
                sy += 6f;
            }
            sy = drawStatLine(c, px + 10f, sy, "ATK", ItemIconAtlas.scaledStat(meta.atk, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledStat(cmp.atk, cmpEnhanceLevel) : 0, cmp != null, false);
            sy = drawStatLine(c, px + 10f, sy, "DEF", ItemIconAtlas.scaledStat(meta.def, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledStat(cmp.def, cmpEnhanceLevel) : 0, cmp != null, false);
            sy = drawStatLine(c, px + 10f, sy, "HP", ItemIconAtlas.scaledStat(meta.hp, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledStat(cmp.hp, cmpEnhanceLevel) : 0, cmp != null, false);
            sy = drawStatLine(c, px + 10f, sy, "MP", ItemIconAtlas.scaledStat(meta.mp, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledStat(cmp.mp, cmpEnhanceLevel) : 0, cmp != null, false);
            sy = drawStatLine(c, px + 10f, sy, "Chí mạng", ItemIconAtlas.scaledPct(meta.critRate, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledPct(cmp.critRate, cmpEnhanceLevel) : 0, cmp != null, true);
            sy = drawStatLine(c, px + 10f, sy, "ST Chí mạng", ItemIconAtlas.scaledPct(meta.critDmg, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledPct(cmp.critDmg, cmpEnhanceLevel) : 0, cmp != null, true);
            sy = drawStatLine(c, px + 10f, sy, "Tốc đánh", ItemIconAtlas.scaledPct(meta.aspd, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledPct(cmp.aspd, cmpEnhanceLevel) : 0, cmp != null, true);
            sy = drawStatLine(c, px + 10f, sy, "Tốc chạy", ItemIconAtlas.scaledPct(meta.mspd, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledPct(cmp.mspd, cmpEnhanceLevel) : 0, cmp != null, true);
            sy = drawStatLine(c, px + 10f, sy, "Hút máu", ItemIconAtlas.scaledPct(meta.lifesteal, enhanceLevel),
                    cmp != null ? ItemIconAtlas.scaledPct(cmp.lifesteal, cmpEnhanceLevel) : 0, cmp != null, true);

            if ("huyet_nguyet_dong_tam".equals(meta.setId)) {
                p.setTextSize(6.5f);
                p.setColor(setPiecesCount >= 2 ? 0xFFF59E0B : 0xFF94A3B8);
                c.drawText("Bộ Huyết Nguyệt Đồng Tâm (" + setPiecesCount + "/2): +8% ST Kỹ năng", px + 10f, sy + 2f, p);
                sy += 10f;
            }
            if (!meta.passive.isEmpty()) {
                p.setTextSize(6.5f);
                p.setColor(0xFFFDA4AF);
                c.drawText(meta.passive, px + 10f, sy + 2f, p);
                sy += 10f;
            }
        } else {
            p.setTextSize(7.0f);
            p.setColor(0xFFE2E8F0);
            c.drawText(meta.desc, px + 10f, sy + 4f, p);
            sy += 16f;
            if (meta.hpRestore > 0) {
                p.setColor(0xFF4ADE80);
                c.drawText("Hồi phục: +" + meta.hpRestore + " HP", px + 10f, sy, p);
            } else if (meta.mpRestore > 0) {
                p.setColor(0xFF38BDF8);
                c.drawText("Hồi phục: +" + meta.mpRestore + " MP", px + 10f, sy, p);
            }
        }

        // Action buttons row
        float by = py + ph - 26f;
        float bh = 18f;
        btnPrimary.setEmpty();
        btnEnhance.setEmpty();
        btnLock.setEmpty();
        btnSalvage.setEmpty();

        boolean isEquip = "equipment".equals(meta.category);
        boolean isUsable = "consumable".equals(meta.category) || "scroll".equals(meta.category);
        boolean isQuest = "quest".equals(meta.category);

        float bx = px + 10f;
        if (confirmSalvage) {
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xFF291421);
            c.drawRect(px + 4, by - 17, px + pw - 4, by + bh + 1, p);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.6f);
            p.setColor(0xFFFECACA);
            c.drawText("Phân giải sẽ làm mất món đồ này. Tiếp tục?", px + pw/2, by - 6, p);
            drawBtn(c, btnSalvage, bx, by, 108f, bh, "Xác nhận phân giải", 0xFF991B1B, 0xFFFCA5A5);
            drawBtn(c, btnCancel, bx + 122f, by, 108f, bh, "Hủy", 0xFF1E293B, 0xFFE2E8F0);
        } else if (isEquip) {
            drawBtn(c, btnPrimary, bx, by, 56f, bh, fromEquipped ? "Tháo Ra" : "Trang Bị", 0xFF15803D, 0xFF86EFAC);
            bx += 60f;
            drawBtn(c, btnEnhance, bx, by, 60f, bh, "Cường Hóa", 0xFFB45309, 0xFFFDE047);
            bx += 64f;
            drawBtn(c, btnLock, bx, by, 44f, bh, locked ? "Mở Khóa" : "Khóa", 0xFF1E293B, 0xFFCBD5E1);
            bx += 48f;
            if (!fromEquipped && !locked) {
                drawBtn(c, btnSalvage, bx, by, 54f, bh, "Phân Giải", 0xFF991B1B, 0xFFFCA5A5);
            }
        } else if (isUsable) {
            drawBtn(c, btnPrimary, bx, by, 68f, bh, "Sử Dụng", 0xFF0369A1, 0xFFBAE6FD);
        } else if (!isQuest) {
            drawBtn(c, btnLock, bx, by, 54f, bh, locked ? "Mở Khóa" : "Khóa", 0xFF1E293B, 0xFFCBD5E1);
        }
    }

    private float drawStatLine(Canvas c, float x, float y, String label, int val, int cmpVal, boolean hasCmp, boolean pct) {
        if (val == 0 && (!hasCmp || cmpVal == 0)) return y;
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(6.9f);
        p.setColor(0xFFE2E8F0);
        String valStr = "+" + val + (pct ? "%" : "");
        c.drawText(label + ": " + valStr, x, y, p);
        if (hasCmp) {
            int diff = val - cmpVal;
            if (diff != 0) {
                p.setColor(diff > 0 ? 0xFF4ADE80 : 0xFFF87171);
                String dStr = (diff > 0 ? " (+" : " (") + diff + (pct ? "%)" : ")");
                c.drawText(dStr, x + 98f, y, p);
            }
        }
        return y + 9.5f;
    }

    private void drawBtn(Canvas c, RectF r, float x, float y, float w, float h, String text, int bg, int fg) {
        r.set(x, y, x + w, y + h);
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            String style = (bg == 0xFF991B1B) ? "btn_cancel" : ((bg == 0xFFB45309) ? "btn_reward" : "btn_confirm");
            kit.drawButton(c, style, r, false, false);
        } else {
            p.setStyle(Paint.Style.FILL);
            p.setColor(bg);
            c.drawRoundRect(r, 4f, 4f, p);
        }
        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.7f);
        p.setColor(0xFFFFF5E1);
        c.drawText(text, r.centerX(), r.centerY() + 2.4f, p);
    }
}
