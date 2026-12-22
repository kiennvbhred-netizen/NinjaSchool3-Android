package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Animated Chest 8001 / Boss / Migration Reward Reveal Overlay (Dot 3.6UI).
 * Renders inside the AI lacquered treasure window with ribbon header, rarity slots, and forged reward button.
 */
public final class RewardOverlay {
    public static final class RewardEntry {
        public String id;
        public String name;
        public String icon;
        public int rarity;
        public int qty;
    }

    public boolean open = false;
    private String title = "BẢO VẬT HUYẾT NGUYỆT";
    private final List<RewardEntry> entries = new ArrayList<RewardEntry>();
    private float age = 0f;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF panel = new RectF();
    private final RectF ribbonR = new RectF();
    private final RectF slotR = new RectF();
    private final RectF btnOk = new RectF();
    private final RectF tmpR = new RectF();

    public void showFromJson(String json) {
        if (json == null || json.isEmpty()) return;
        entries.clear();
        try {
            JSONObject root = new JSONObject(json);
            String src = root.optString("source", "");
            if ("chest_8001".equals(src)) title = "RƯƠNG HUYẾT NGUYỆT ĐÃ MỞ!";
            else if ("boss_blood_wolf".equals(src)) title = "CHIẾN LỢI PHẨM SÓI HUYẾT NGUYỆT!";
            else if ("boss_spider_queen".equals(src)) title = "CHIẾN LỢI PHẨM JORŌGUMO – NỮ VƯƠNG TƠ ĐỘC!";
            else if ("migration".equals(src)) title = "QUÀ NÂNG CẤP SAVE 3.5B5!";
            else title = "NHẬN VẬT PHẨM MỚI";

            JSONArray arr = root.optJSONArray("items");
            if (arr != null) {
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject o = arr.optJSONObject(i);
                    if (o == null) continue;
                    RewardEntry e = new RewardEntry();
                    e.id = o.optString("id", "");
                    e.name = o.optString("name", e.id);
                    e.icon = o.optString("icon", "mat_blood_stone");
                    e.rarity = o.optInt("rarity", 0);
                    e.qty = o.optInt("qty", 1);
                    entries.add(e);
                }
            }
            if (!entries.isEmpty()) {
                open = true;
                age = 0f;
            }
        } catch (Exception ignored) {}
    }

    public void close() {
        open = false;
    }

    public void update(float dt) {
        if (open) age += dt;
    }

    public boolean onTouch(float lx, float ly, boolean down) {
        if (!open) return false;
        if (down && (btnOk.contains(lx, ly) || age > 0.6f)) {
            open = false;
            return true;
        }
        return true;
    }

    public void render(Canvas c, ItemIconAtlas atlas, int worldW) {
        if (!open) return;
        UiArtKit kit = UiArtKit.shared();

        p.setStyle(Paint.Style.FILL);
        p.setColor(0xCC06040A);
        c.drawRect(0f, 0f, worldW, 240f, p);

        // Golden-crimson chest light beam behind panel
        if (atlas.equipSheet != null && !atlas.equipSheet.isRecycled()) {
            Rect beam = atlas.getEquipRect("vfx_chest_beam");
            if (beam != null) {
                float bw = 110f + (float) Math.sin(age * 4f) * 8f;
                bmpPaint.setAlpha(190);
                tmpR.set(worldW * 0.5f - bw * 0.5f, 4f, worldW * 0.5f + bw * 0.5f, 224f);
                c.drawBitmap(atlas.equipSheet, beam, tmpR, bmpPaint);
                bmpPaint.setAlpha(255);
            }
        }

        float pw = Math.min(348f, worldW - 32f);
        float ph = 180f;
        float px = (worldW - pw) * 0.5f;
        float py = (240f - ph) * 0.5f;
        panel.set(px, py, px + pw, py + ph);

        if (kit.isReady()) {
            kit.drawWindow(c, panel);
            ribbonR.set(panel.centerX() - 128f, py + 7f, panel.centerX() + 128f, py + 32f);
            kit.drawTitleRibbon(c, ribbonR);
            kit.drawDivider(c, px + 24f, px + pw - 24f, py + 38f, 6f);
        } else {
            p.setColor(0xEE140C16);
            c.drawRoundRect(panel, 8f, 8f, p);
        }

        // Chest icon + Title
        atlas.drawIcon(c, "ui_blood_chest", px + 14f, py + 8f, 22f);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(9.5f);
        p.setColor(0xD8120408);
        c.drawText(title, panel.centerX() + 6.6f, py + 23.6f, p);
        p.setColor(0xFFFFE8A3);
        c.drawText(title, panel.centerX() + 6f, py + 23f, p);

        // Reward cards row (up to 6 visible)
        int count = Math.min(entries.size(), 6);
        float cardW = 54f;
        float gap = 4f;
        float totalW = count * cardW + Math.max(0, count - 1) * gap;
        float sx = panel.centerX() - totalW * 0.5f;
        float sy = py + 48f;

        for (int i = 0; i < count; i++) {
            float reveal = Math.min(1f, Math.max(0f, (age - i * 0.08f) * 4.5f));
            if (reveal <= 0.01f) continue;
            RewardEntry e = entries.get(i);
            float cx = sx + i * (cardW + gap);
            float cy = sy + (1f - reveal) * 12f;

            if (kit.isReady()) {
                slotR.set(cx + 6f, cy, cx + 44f, cy + 38f);
                kit.drawRaritySlot(c, e.rarity, slotR, e.rarity >= 4);
                atlas.drawIcon(c, e.icon, cx + 10f, cy + 4f, 30f);
            } else {
                atlas.drawSlotBox(c, cx + 6f, cy, 36f, e.rarity, e.rarity >= 4, true);
                atlas.drawIcon(c, e.icon, cx + 8f, cy + 2f, 32f);
            }

            // Qty badge
            p.setTextAlign(Paint.Align.RIGHT);
            p.setTextSize(6.6f);
            p.setColor(0xE0080406);
            c.drawText("x" + e.qty, cx + 41.5f, cy + 35.5f, p);
            p.setColor(0xFFFFF8E7);
            c.drawText("x" + e.qty, cx + 41f, cy + 35f, p);

            // Short name
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(5.7f);
            p.setColor(ItemIconAtlas.rarityBorderColor(e.rarity));
            String nm = e.name.length() > 16 ? e.name.substring(0, 15) + ".." : e.name;
            c.drawText(nm, cx + cardW * 0.5f, cy + 49f, p);
        }

        // Confirm button
        btnOk.set(panel.centerX() - 62f, py + ph - 30f, panel.centerX() + 62f, py + ph - 9f);
        if (kit.isReady()) {
            kit.drawButton(c, "btn_reward", btnOk, false, false);
        } else {
            p.setColor(0xFFB91C1C);
            c.drawRoundRect(btnOk, 5f, 5f, p);
        }
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(8.4f);
        p.setColor(0xD8120408);
        c.drawText("NHẬN TOÀN BỘ", btnOk.centerX() + 0.6f, btnOk.centerY() + 3.4f, p);
        p.setColor(0xFFFFF8E1);
        c.drawText("NHẬN TOÀN BỘ", btnOk.centerX(), btnOk.centerY() + 2.9f, p);
    }
}
