package local.ns3.expansion;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Iterator;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Loads HD transparent PNG item icons (item_icons_hd.png), equipment visual overlays
 * (equip_visuals_hd.png), and item/equipment metadata JSON for Japanese RPG UI.
 */
public final class ItemIconAtlas {
    public static final int RARITY_COMMON    = 0;
    public static final int RARITY_UNCOMMON  = 1;
    public static final int RARITY_RARE      = 2;
    public static final int RARITY_EPIC      = 3;
    public static final int RARITY_LEGENDARY = 4;

    public static final class ItemMeta {
        public String id = "";
        public String name = "";
        public String category = "material";
        public int slot = -1;
        public int rarity = 0;
        public String icon = "mat_blood_stone";
        public String visualId = "";
        public String setId = "";
        public String passive = "";
        public String desc = "";
        public int atk, def, hp, mp;
        public float critRate, critDmg, aspd, mspd, dodge, lifesteal;
        public int hpRestore, mpRestore;
    }

    public Bitmap iconSheet;
    public Bitmap equipSheet;
    private final Map<String, Rect> iconRects = new HashMap<String, Rect>();
    private final Map<String, Rect> equipRects = new HashMap<String, Rect>();
    private final Map<String, ItemMeta> metaMap = new HashMap<String, ItemMeta>();
    private final Map<String, Bitmap> extraIcons = new HashMap<String, Bitmap>();

    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint uiPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF tmpDst = new RectF();
    private boolean loaded = false;

    public void load(AssetManager am) {
        if (loaded) return;
        loaded = true;
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inScaled = false;
        opts.inPreferredConfig = Bitmap.Config.ARGB_8888;

        iconSheet = loadBitmap(am, "expansion/huyet_nguyet/sprites/ui/item_icons_hd.png", opts);
        equipSheet = loadBitmap(am, "expansion/huyet_nguyet/sprites/equipment/equip_visuals_hd.png", opts);
        parseAtlasJson(readText(am, "expansion/huyet_nguyet/sprites/ui/item_icons_hd.json"), iconRects);
        parseAtlasJson(readText(am, "expansion/huyet_nguyet/sprites/equipment/equip_visuals_hd.json"), equipRects);
        Bitmap ngocBoi = loadBitmap(am, "expansion/huyet_nguyet/sprites/equipment/eq_tal_huyet_nguyet_ngoc_boi.png", opts);
        if (ngocBoi != null) {
            extraIcons.put("eq_tal_huyet_nguyet_ngoc_boi", ngocBoi);
            extraIcons.put("equipment/eq_tal_huyet_nguyet_ngoc_boi.png", ngocBoi);
        }
        Bitmap wolfFang = loadBitmap(am, "expansion/huyet_nguyet/sprites/ui/item_wolf_god_fang.png", opts);
        if (wolfFang != null) {
            extraIcons.put("ui/item_wolf_god_fang.png", wolfFang);
            extraIcons.put("item_wolf_god_fang", wolfFang);
        }
        Bitmap spiritSeal = loadBitmap(am, "expansion/huyet_nguyet/sprites/ui/item_spirit_seal.png", opts);
        if (spiritSeal != null) {
            extraIcons.put("qst_an_linh", spiritSeal);
            extraIcons.put("item_spirit_seal", spiritSeal);
            extraIcons.put("ui/item_spirit_seal.png", spiritSeal);
        }
        parseItemsMeta(readText(am, "expansion/huyet_nguyet/config/items.json"));
        parseEquipmentMeta(readText(am, "expansion/huyet_nguyet/config/equipment.json"));
    }

    public ItemMeta getMeta(String itemId) {
        if (itemId == null) return null;
        return metaMap.get(itemId);
    }

    public Rect getEquipRect(String key) {
        return equipRects.get(key);
    }

    public void drawIcon(Canvas c, String iconKey, float x, float y, float size) {
        if (iconKey != null) {
            Bitmap standalone = extraIcons.get(iconKey);
            if (standalone != null && !standalone.isRecycled()) {
                tmpDst.set(x, y, x + size, y + size);
                c.drawBitmap(standalone, null, tmpDst, bmpPaint);
                return;
            }
        }
        if (iconSheet == null || iconSheet.isRecycled()) return;
        Rect src = iconRects.get(iconKey);
        if (src == null) src = iconRects.get("mat_blood_stone");
        if (src == null) return;
        tmpDst.set(x, y, x + size, y + size);
        c.drawBitmap(iconSheet, src, tmpDst, bmpPaint);
    }

    public void drawSlotBox(Canvas c, float x, float y, float size, int rarity, boolean selected, boolean occupied) {
        tmpDst.set(x, y, x + size, y + size);
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawRaritySlot(c, occupied ? rarity : 0, tmpDst, selected);
            return;
        }
        // Dark lacquered Japanese background
        uiPaint.setStyle(Paint.Style.FILL);
        uiPaint.setColor(occupied ? rarityBgColor(rarity) : 0xCC121622);
        tmpDst.set(x, y, x + size, y + size);
        c.drawRoundRect(tmpDst, 3.5f, 3.5f, uiPaint);

        // Rarity border
        uiPaint.setStyle(Paint.Style.STROKE);
        uiPaint.setStrokeWidth(selected ? 1.8f : (rarity >= RARITY_LEGENDARY ? 1.4f : 1.0f));
        uiPaint.setColor(selected ? 0xFFFFF1A8 : (occupied ? rarityBorderColor(rarity) : 0xFF334155));
        c.drawRoundRect(tmpDst, 3.5f, 3.5f, uiPaint);
        uiPaint.setStyle(Paint.Style.FILL);
    }

    public static int rarityBorderColor(int rarity) {
        switch (rarity) {
            case RARITY_UNCOMMON:  return 0xFF4ADE80;
            case RARITY_RARE:      return 0xFF38BDF8;
            case RARITY_EPIC:      return 0xFFC084FC;
            case RARITY_LEGENDARY: return 0xFFF59E0B;
            default:               return 0xFF94A3B8;
        }
    }

    public static int rarityBgColor(int rarity) {
        switch (rarity) {
            case RARITY_UNCOMMON:  return 0xDD10261C;
            case RARITY_RARE:      return 0xDD102033;
            case RARITY_EPIC:      return 0xDD241336;
            case RARITY_LEGENDARY: return 0xDD381612;
            default:               return 0xDD191E2B;
        }
    }

    public static String rarityName(int rarity) {
        switch (rarity) {
            case RARITY_UNCOMMON:  return "Tinh Xảo";
            case RARITY_RARE:      return "Hiếm";
            case RARITY_EPIC:      return "Sử Thi";
            case RARITY_LEGENDARY: return "Huyền Thoại";
            default:               return "Thường";
        }
    }

    public static String slotName(int slot) {
        switch (slot) {
            case 0: return "Vũ Khí";
            case 1: return "Áo Giáp";
            case 2: return "Áo Choàng";
            case 3: return "Mũ";
            case 4: return "Giày";
            case 5: return "Nhẫn";
            case 6: return "Bùa";
            case 7: return "Bảo Vật";
            default: return "Vật Phẩm";
        }
    }

    public static int scaledStat(int base, int enhLevel) {
        if (base == 0) return 0;
        int lv = Math.max(0, Math.min(10, enhLevel));
        return Math.round(base * (1.0f + lv * 0.05f));
    }

    public static int scaledPct(float base, int enhLevel) {
        if (base == 0f) return 0;
        int lv = Math.max(0, Math.min(10, enhLevel));
        return Math.round(base * (1.0f + lv * 0.05f) * 100f);
    }

    public static String readAssetText(AssetManager am, String path) {
        return readText(am, path);
    }

    private static Bitmap loadBitmap(AssetManager am, String path, BitmapFactory.Options opts) {
        try (InputStream is = am.open(path)) {
            return BitmapFactory.decodeStream(is, null, opts);
        } catch (Exception e) {
            return null;
        }
    }

    private static String readText(AssetManager am, String path) {
        try (InputStream is = am.open(path);
             ByteArrayOutputStream bos = new ByteArrayOutputStream()) {
            byte[] buf = new byte[4096];
            int n;
            while ((n = is.read(buf)) > 0) bos.write(buf, 0, n);
            return new String(bos.toByteArray(), StandardCharsets.UTF_8);
        } catch (Exception e) {
            return "";
        }
    }

    private static void parseAtlasJson(String json, Map<String, Rect> out) {
        if (json == null || json.isEmpty()) return;
        try {
            JSONObject root = new JSONObject(json);
            JSONObject items = root.optJSONObject("items");
            if (items == null) return;
            Iterator<String> it = items.keys();
            while (it.hasNext()) {
                String k = it.next();
                JSONObject o = items.optJSONObject(k);
                if (o == null) continue;
                int x = o.optInt("x", 0), y = o.optInt("y", 0);
                int w = o.optInt("w", 64), h = o.optInt("h", 64);
                out.put(k, new Rect(x, y, x + w, y + h));
            }
        } catch (Exception ignored) {}
    }

    private void parseItemsMeta(String json) {
        if (json == null || json.isEmpty()) return;
        try {
            JSONArray arr = new JSONObject(json).optJSONArray("items");
            if (arr == null) return;
            for (int i = 0; i < arr.length(); i++) {
                JSONObject o = arr.optJSONObject(i);
                if (o == null) continue;
                ItemMeta m = new ItemMeta();
                m.id = o.optString("id", "");
                m.name = o.optString("name", m.id);
                m.category = o.optString("category", "material");
                m.rarity = o.optInt("rarity", 0);
                m.icon = o.optString("icon", "mat_blood_stone");
                m.desc = o.optString("desc", "");
                m.hpRestore = o.optInt("hpRestore", 0);
                m.mpRestore = o.optInt("mpRestore", 0);
                metaMap.put(m.id, m);
            }
        } catch (Exception ignored) {}
    }

    private void parseEquipmentMeta(String json) {
        if (json == null || json.isEmpty()) return;
        try {
            JSONArray arr = new JSONObject(json).optJSONArray("equipment");
            if (arr == null) return;
            for (int i = 0; i < arr.length(); i++) {
                JSONObject o = arr.optJSONObject(i);
                if (o == null) continue;
                ItemMeta m = new ItemMeta();
                m.id = o.optString("id", "");
                m.name = o.optString("name", m.id);
                m.category = "equipment";
                m.slot = parseSlot(o.optString("slot", ""));
                m.rarity = o.optInt("rarity", 0);
                m.icon = o.optString("icon", "wpn_katana");
                m.visualId = o.optString("visualId", "");
                m.setId = o.optString("setId", "");
                m.passive = o.optString("passive", "");
                m.desc = o.optString("desc", "");
                m.atk = o.optInt("atk", 0);
                m.def = o.optInt("def", 0);
                m.hp = o.optInt("hp", 0);
                m.mp = o.optInt("mp", 0);
                m.critRate = (float) o.optDouble("critRate", 0.0);
                m.critDmg = (float) o.optDouble("critDmg", 0.0);
                m.aspd = (float) o.optDouble("aspd", 0.0);
                m.mspd = (float) o.optDouble("mspd", 0.0);
                m.dodge = (float) o.optDouble("dodge", 0.0);
                m.lifesteal = (float) o.optDouble("lifesteal", 0.0);
                metaMap.put(m.id, m);
            }
        } catch (Exception ignored) {}
    }

    private static int parseSlot(String s) {
        if ("weapon".equals(s)) return 0;
        if ("armor".equals(s)) return 1;
        if ("cloak".equals(s)) return 2;
        if ("helmet".equals(s)) return 3;
        if ("boots".equals(s)) return 4;
        if ("ring".equals(s)) return 5;
        if ("talisman".equals(s)) return 6;
        if ("relic".equals(s)) return 7;
        return -1;
    }
}
