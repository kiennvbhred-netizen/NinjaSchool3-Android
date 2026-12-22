package local.ns3.expansion;

import android.content.Context;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;

/**
 * Loads data-driven v0.7 expansion map config (5 zones, variable terrain,
 * waterfalls, props, shrines, platforms, dialogues) from assets/expansion/huyet_nguyet/config/
 * and retains rawJson so the C++17 engine executes the exact same map definition.
 */
public final class MapContent {
    public static final class ZoneDef {
        public final int id, x0, x1;
        public final String name;
        public ZoneDef(int id, int x0, int x1, String name) {
            this.id = id; this.x0 = x0; this.x1 = x1; this.name = name;
        }
    }

    public static final class TerrainDef {
        public final int x0, x1, y;
        public final boolean water;
        public TerrainDef(int x0, int x1, int y, boolean water) {
            this.x0 = x0; this.x1 = x1; this.y = y; this.water = water;
        }
    }

    public static final class ShrineDef {
        public final int x, y;
        public final String name;
        public ShrineDef(int x, int y, String name) {
            this.x = x; this.y = y; this.name = name;
        }
    }

    public static final class PlatformDef {
        public final int x, y, w, tile;
        public PlatformDef(int x, int y, int w, int tile) {
            this.x = x; this.y = y; this.w = w; this.tile = tile;
        }
    }

    public static final class WaterfallDef {
        public final int x, yTop, yBot, w;
        public WaterfallDef(int x, int yTop, int yBot, int w) {
            this.x = x; this.yTop = yTop; this.yBot = yBot; this.w = w;
        }
    }

    public static final class PropDef {
        public final int type, x, y;
        public PropDef(int type, int x, int y) {
            this.type = type; this.x = x; this.y = y;
        }
    }

    public static final class DecorDef {
        public final int x, y, tile;
        public DecorDef(int x, int y, int tile) {
            this.x = x; this.y = y; this.tile = tile;
        }
    }

    public String rawJson = "";
    public int mapId = 100;
    public String mapName = "Rừng Huyết Nguyệt";
    public int worldW = 4200;
    public int groundY = 192;
    public int tileSize = 24;
    public int entryPortalX = 48;
    public int returnPortalX = 4120;
    public int npcX = 324;
    public String npcName = "Lão Mộc Sư";
    public int chestX = 2970;
    public int chestY = 108;
    public int chestRewardMoney = 450;
    public int chestRewardExp = 240;
    public String bossName = "Sói Huyết Nguyệt";
    public int bossX = 3840;
    public int bossRewardExp = 320;
    public int bossRewardMoney = 260;

    public final List<ZoneDef> zones = new ArrayList<>();
    public final List<TerrainDef> terrainSegments = new ArrayList<>();
    public final List<ShrineDef> shrines = new ArrayList<>();
    public final List<PlatformDef> platforms = new ArrayList<>();
    public final List<WaterfallDef> waterfalls = new ArrayList<>();
    public final List<PropDef> props = new ArrayList<>();
    public final List<DecorDef> groundDecor = new ArrayList<>();
    public final List<String> npcDialogues = new ArrayList<>();

    public void load(Context ctx, String assetPath) {
        rawJson = "";
        zones.clear();
        terrainSegments.clear();
        shrines.clear();
        platforms.clear();
        waterfalls.clear();
        props.clear();
        groundDecor.clear();
        npcDialogues.clear();

        try (InputStream in = ctx.getAssets().open(assetPath)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            rawJson = new String(out.toByteArray(), "UTF-8");
            JSONObject root = new JSONObject(rawJson);

            mapId = root.optInt("id", 100);
            mapName = root.optString("name", "Rừng Huyết Nguyệt");
            worldW = root.optInt("width", 4200);
            groundY = root.optInt("groundY", 192);
            tileSize = root.optInt("tileSize", 24);

            JSONObject ep = root.optJSONObject("entryPortal");
            if (ep != null) entryPortalX = ep.optInt("x", 48);
            JSONObject rp = root.optJSONObject("returnPortal");
            if (rp != null) returnPortalX = rp.optInt("x", 4120);

            JSONObject ch = root.optJSONObject("chest");
            if (ch != null) {
                chestX = ch.optInt("x", 2970);
                chestY = ch.optInt("y", 108);
                chestRewardMoney = ch.optInt("rewardMoney", 450);
                chestRewardExp = ch.optInt("rewardExp", 240);
            }

            JSONObject boss = root.optJSONObject("miniBoss");
            if (boss != null) {
                bossName = boss.optString("name", "Sói Huyết Nguyệt");
                bossX = boss.optInt("x", 3840);
                bossRewardExp = boss.optInt("exp", 320);
                bossRewardMoney = boss.optInt("money", 260);
            }

            JSONArray zs = root.optJSONArray("zones");
            if (zs != null) {
                for (int i = 0; i < zs.length(); i++) {
                    JSONObject o = zs.getJSONObject(i);
                    zones.add(new ZoneDef(o.optInt("id", i + 1), o.optInt("x0"), o.optInt("x1"), o.optString("name")));
                }
            }

            JSONArray ts = root.optJSONArray("terrainSegments");
            if (ts != null) {
                for (int i = 0; i < ts.length(); i++) {
                    JSONObject o = ts.getJSONObject(i);
                    terrainSegments.add(new TerrainDef(o.optInt("x0"), o.optInt("x1"), o.optInt("y", groundY), o.optInt("water", 0) != 0));
                }
            }

            JSONArray shs = root.optJSONArray("shrines");
            if (shs != null) {
                for (int i = 0; i < shs.length(); i++) {
                    JSONObject o = shs.getJSONObject(i);
                    shrines.add(new ShrineDef(o.optInt("x"), o.optInt("y", groundY), o.optString("name", "Bia Hồi Sinh")));
                }
            }

            JSONArray pls = root.optJSONArray("platforms");
            if (pls != null) {
                for (int i = 0; i < pls.length(); i++) {
                    JSONObject o = pls.getJSONObject(i);
                    platforms.add(new PlatformDef(o.optInt("x"), o.optInt("y"), o.optInt("w", 96), o.optInt("tile", 2)));
                }
            }

            JSONArray wfs = root.optJSONArray("waterfalls");
            if (wfs != null) {
                for (int i = 0; i < wfs.length(); i++) {
                    JSONObject o = wfs.getJSONObject(i);
                    waterfalls.add(new WaterfallDef(o.optInt("x"), o.optInt("yTop", 86), o.optInt("yBot", 208), o.optInt("w", 48)));
                }
            }

            JSONArray prs = root.optJSONArray("props");
            if (prs != null) {
                for (int i = 0; i < prs.length(); i++) {
                    JSONObject o = prs.getJSONObject(i);
                    props.add(new PropDef(o.optInt("type"), o.optInt("x"), o.optInt("y", groundY)));
                }
            }

            JSONArray gds = root.optJSONArray("groundDecor");
            if (gds != null) {
                for (int i = 0; i < gds.length(); i++) {
                    JSONObject o = gds.getJSONObject(i);
                    groundDecor.add(new DecorDef(o.optInt("x"), o.optInt("y"), o.optInt("tile", 10)));
                }
            }

            JSONObject npc = root.optJSONObject("npc");
            if (npc != null) {
                npcX = npc.optInt("x", 324);
                npcName = npc.optString("name", "Lão Mộc Sư");
                JSONArray dlgs = npc.optJSONArray("dialogues");
                if (dlgs != null) {
                    for (int i = 0; i < dlgs.length(); i++) npcDialogues.add(dlgs.optString(i));
                }
            }
        } catch (Exception ignored) {
            // Fallback keeps map playable even if asset read fails
        }

        if (terrainSegments.isEmpty()) {
            terrainSegments.add(new TerrainDef(0, worldW, groundY, false));
        }
        if (shrines.isEmpty()) {
            shrines.add(new ShrineDef(220, groundY, "Bia Hồi Sinh"));
        }
        if (npcDialogues.isEmpty()) {
            npcDialogues.add("Lão Mộc Sư: Ánh trăng máu đã bao trùm Rừng Huyết Nguyệt. Hãy cẩn thận Sói Huyết Nguyệt ở cuối rừng!");
        }
    }

    public int groundAt(int x) {
        for (int i = 0; i < terrainSegments.size(); i++) {
            TerrainDef t = terrainSegments.get(i);
            if (x >= t.x0 && x < t.x1) return t.y;
        }
        return groundY;
    }

    public String zoneName(int zoneId) {
        for (int i = 0; i < zones.size(); i++) {
            ZoneDef z = zones.get(i);
            if (z.id == zoneId) return z.name;
        }
        return mapName;
    }
}
