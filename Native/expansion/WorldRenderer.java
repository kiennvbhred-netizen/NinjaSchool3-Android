package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.LightingColorFilter;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Independent Multi-Map World Renderer for v0.7 Dot 3.5B6A (Maps 101, 102, 103).
 * Renders each map from its own JSON definition and per-map HD PNG assets without
 * any hardcoded Map 100 / width=4200 / 5-zone assumptions.
 */
public final class WorldRenderer {
    public static final class SolidVisual {
        public int x, y, w, h, kind;
        public String revealedByMech = "";
    }
    public static final class TerrainSeg {
        public int x0, x1, y;
        public boolean water;
    }
    public static final class PlatDef {
        public int x, y, w, tile;
    }
    public static final class PortalVisual {
        public String id, label;
        public int x, y, targetMapId;
        public boolean locked;
    }
    public static final class NpcVisual {
        public String id, name, sprite, portrait, role;
        public int x, y;
        public final List<String> dialogues = new ArrayList<String>();
    }
    public static final class LandmarkVisual {
        public String kind;
        public int x, y, w, h;
    }
    public static final class ChestVisual {
        public int id, x, y;
        public String name;
        public boolean rare;
    }
    public static final class ShrineVisual {
        public String id, name;
        public int x, y;
    }
    public static final class DiscoveryVisual {
        public String id, name;
        public int x, y;
    }
    public static final class WorldMapData {
        public int mapId;
        public String name, subtitle, theme, weather;
        public int width, height = 240, groundY;
        public boolean safeZone, multiLayer;
        public final List<TerrainSeg> terrain = new ArrayList<TerrainSeg>();
        public final List<PlatDef> platforms = new ArrayList<PlatDef>();
        public final List<PortalVisual> portals = new ArrayList<PortalVisual>();
        public final List<NpcVisual> npcs = new ArrayList<NpcVisual>();
        public final List<LandmarkVisual> landmarks = new ArrayList<LandmarkVisual>();
        public final List<ChestVisual> chests = new ArrayList<ChestVisual>();
        public final List<ShrineVisual> shrines = new ArrayList<ShrineVisual>();
        public final List<DiscoveryVisual> discoveries = new ArrayList<DiscoveryVisual>();
        public final List<SolidVisual> solids = new ArrayList<SolidVisual>();
    }

    private final Map<Integer, WorldMapData> maps = new HashMap<Integer, WorldMapData>();
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint toxicMistPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    {
        toxicMistPaint.setColorFilter(new LightingColorFilter(0xFFB278E8, 0x00120020));
    }
    // Reuse seamless cave rock, tinted only for the spider lair.
    private final android.graphics.ColorFilter lairTint =
        new android.graphics.LightingColorFilter(0xFFCE91FF, 0x00100720);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private LinearGradient villageSkyGrad;
    private LinearGradient forestSkyGrad;

    public WorldRenderer() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
    }

    public String loadMapFromAsset(Context ctx, int mapId, String assetPath) {
        String raw = readAsset(ctx, assetPath);
        if (raw != null && !raw.isEmpty()) {
            WorldMapData d = parseMap(raw);
            if (d != null) maps.put(mapId, d);
        }
        return raw != null ? raw : "";
    }

    public WorldMapData getMap(int mapId) {
        return maps.get(mapId);
    }

    public NpcVisual findNpc(int mapId, String npcId) {
        WorldMapData d = maps.get(mapId);
        if (d == null || npcId == null) return null;
        for (int i = 0; i < d.npcs.size(); i++) {
            if (npcId.equals(d.npcs.get(i).id)) return d.npcs.get(i);
        }
        return null;
    }

    public void renderSkyAndBackdrop(Canvas c, WorldMapData m, MapAssetManager mapAssets,
                                     EnvironmentAssets envAssets, int viewW, int camX, long now) {
        if (m == null) return;
        if ("maple_village".equals(m.theme)) {
            if (villageSkyGrad == null) {
                villageSkyGrad = new LinearGradient(0f, 0f, 0f, 204f,
                        new int[]{0xFF1A102E, 0xFF54223B, 0xFFB85B3C},
                        new float[]{0f, 0.55f, 1f}, Shader.TileMode.CLAMP);
            }
            p.setShader(villageSkyGrad);
            c.drawRect(0f, 0f, viewW, 210f, p);
            p.setShader(null);

            Bitmap valley = mapAssets.getWorldBitmap("village_sky_valley");
            if (valley != null && !valley.isRecycled()) {
                // A single painted valley with bounded parallax, no hard join across the skyline.
                float drawW = Math.max(viewW+86f, 550f);
                float offset = Math.max(0f, Math.min(1f, camX/(float)Math.max(1,m.width-viewW))) * (drawW-viewW);
                dstR.set(-offset,0f,drawW-offset,206f);
                c.drawBitmap(valley,null,dstR,bmpPaint);
            }
            // Soft warm twilight haze near ground
            p.setColor(0x28FDBA74);
            c.drawRect(0f, 152f, viewW, 206f, p);
        } else {
            if (forestSkyGrad == null) {
                forestSkyGrad = new LinearGradient(0f, 0f, 0f, 210f,
                        new int[]{0xFF090512, 0xFF1F091E, 0xFF470E22},
                        new float[]{0f, 0.56f, 1f}, Shader.TileMode.CLAMP);
            }
            p.setShader(forestSkyGrad);
            c.drawRect(0f, 0f, viewW, 210f, p);
            p.setShader(null);

            // Blood Moon from shared EnvironmentAssets
            if (envAssets.skyMoon != null && !envAssets.skyMoon.isRecycled()) {
                float mx = viewW * 0.72f - camX * 0.03f;
                dstR.set(mx - 46f, 8f, mx + 46f, 100f);
                c.drawBitmap(envAssets.skyMoon, null, dstR, bmpPaint);
            }
            if (envAssets.skyClouds != null && !envAssets.skyClouds.isRecycled()) {
                float off = ((camX * 0.05f + now * 0.008f) % 320f + 320f) % 320f;
                for (float x = -off; x < viewW; x += 320f) {
                    for (int k=0; k<3; ++k) {
                        srcR.set(k*192,0,k*192+192,128);
                        float cx=x+k*106, cy=12+k*12;
                        dstR.set(cx,cy,cx+118,cy+66);
                        c.drawBitmap(envAssets.skyClouds, srcR, dstR, bmpPaint);
                    }
                }
            }
            int zId = "crimson_forest".equals(m.theme) ? 2 : 1;
            envAssets.ensureZoneLoaded(zId);
            EnvironmentAssets.ZonePack zp = envAssets.getZone(zId);
            if (zp != null && zp.mountains != null && !zp.mountains.isRecycled()) {
                drawTiled(c, zp.mountains, viewW, camX * 0.16f, 44f, 166f);
            }
            if (zp != null && zp.forest != null && !zp.forest.isRecycled()) {
                drawTiled(c, zp.forest, viewW, camX * 0.34f, 24f, 186f);
            }
        }
    }

    public void renderWorldSpace(Canvas c, WorldMapData m, MapAssetManager mapAssets,
                                 EnvironmentAssets envAssets, AnimationRegistry animReg,
                                 int camX, int viewW, long now,
                                 Set<Integer> openedChests, Set<String> completedDiscoveries,
                                 String activeDialogueNpcId) {
        if (m == null) return;

        // 1. Background maple trees for depth
        if (envAssets.treesA != null && !envAssets.treesA.isRecycled()) {
            int step = "maple_village".equals(m.theme) ? 340 : 210;
            for (int tx = 60; tx < m.width; tx += step) {
                if (tx + 140 < camX || tx - 140 > camX + viewW) continue;
                int slot = (tx / step) % 4;
                int fx = (slot & 1)*256, fy = (slot >> 1)*256;
                srcR.set(fx, fy, fx+256, fy+256);
                dstR.set(tx - 64f, m.groundY - 142f, tx + 64f, m.groundY + 6f);
                c.drawBitmap(envAssets.treesA, srcR, dstR, bmpPaint);
            }
        }

        int zone = m.mapId == 103 ? 2 : 1;
        envAssets.ensureZoneLoaded(zone);
        Bitmap tiles = envAssets.getZone(zone).terrainTiles;
        for (TerrainSeg seg : m.terrain) {
            if (seg.x1 < camX || seg.x0 > camX+viewW) continue;
            c.save();
            c.clipRect(seg.x0,seg.y-3,seg.x1,240);
            if (seg.water) {
                p.setColor(0xFF104056);
                c.drawRect(seg.x0,seg.y-3,seg.x1,240,p);
                Bitmap water = mapAssets.getWorldBitmap("stream");
                if (water != null) {
                    int frame=(int)((now/95L)%8);
                    srcR.set(frame*128,0,frame*128+128,64);
                    for(int x=seg.x0;x<seg.x1;x+=96) {
                        dstR.set(x,seg.y-3,x+96,240);
                        c.drawBitmap(water,srcR,dstR,bmpPaint);
                    }
                }
            } else if (tiles != null) {
                for (int x=seg.x0+Math.max(0,(camX-seg.x0)/24)*24; x<seg.x1 && x<=camX+viewW; x+=24) {
                    int col = (x/24)%3;
                    srcR.set(col*48,0,col*48+48,48);
                    dstR.set(x,seg.y-3,x+24,seg.y+24);
                    c.drawBitmap(tiles,srcR,dstR,bmpPaint);
                    for (int y=seg.y+24;y<240;y+=24) {
                        col=2+((x/24+y/24)&1);
                        srcR.set(col*48,48,col*48+48,96);
                        dstR.set(x,y,x+24,y+24);
                        c.drawBitmap(tiles,srcR,dstR,bmpPaint);
                    }
                }
            }
            c.restore();
        }

        // 3. Landmarks & HD Buildings (REAL PNG sprites — zero geometric placeholders!)
        for (int i = 0; i < m.landmarks.size(); i++) {
            LandmarkVisual lm = m.landmarks.get(i);
            if (lm.x + lm.w < camX - 60 || lm.x - lm.w > camX + viewW + 60) continue;
            Bitmap bmp = mapAssets.getWorldBitmap(lm.kind);
            if (bmp != null && !bmp.isRecycled()) {
                dstR.set(lm.x - lm.w * 0.5f, lm.y - lm.h + 4f, lm.x + lm.w * 0.5f, lm.y + 4f);
                c.drawBitmap(bmp, null, dstR, bmpPaint);
                // Subtle animated forge sparks or portal glow
                if ("village_forge".equals(lm.kind)) {
                    float glow = 0.25f + 0.15f * (float) Math.sin(now / 110.0);
                    p.setColor(((int) (glow * 255) << 24) | 0x00FB923C);
                    c.drawCircle(lm.x + 18f, lm.y - 30f, 18f, p);
                } else if ("portal_rift".equals(lm.kind)) {
                    float pulse = 0.22f + 0.16f * (float) Math.sin(now / 140.0);
                    p.setColor(((int) (pulse * 255) << 24) | 0x00E11D48);
                    c.drawCircle(lm.x, lm.y - 46f, 34f, p);
                }
            } else if ("torii_giant".equals(lm.kind) || "torii_east".equals(lm.kind)) {
                envAssets.ensureZoneLoaded(1);
                EnvironmentAssets.ZonePack z1 = envAssets.getZone(1);
                if (z1 != null && z1.props != null && !z1.props.isRecycled()) {
                    int pw = z1.props.getWidth() / 4;
                    srcR.set(0, 0, pw, 128);
                    dstR.set(lm.x - lm.w * 0.5f, lm.y - lm.h, lm.x + lm.w * 0.5f, lm.y + 4f);
                    c.drawBitmap(z1.props, srcR, dstR, bmpPaint);
                }
            } else if ("lantern".equals(lm.kind)) {
                envAssets.ensureZoneLoaded(1);
                EnvironmentAssets.ZonePack z1 = envAssets.getZone(1);
                if (z1 != null && z1.props != null && !z1.props.isRecycled()) {
                    int pw = z1.props.getWidth() / 4;
                    srcR.set(pw, 0, pw * 2, 128);
                    dstR.set(lm.x - 16f, lm.y - 48f, lm.x + 16f, lm.y + 2f);
                    c.drawBitmap(z1.props, srcR, dstR, bmpPaint);
                }
            }
        }

        // 4. Platforms (wooden rooftops/terraces in village, mossy rock ledges in forest)
        for (int i = 0; i < m.platforms.size(); i++) {
            PlatDef pl = m.platforms.get(i);
            if (pl.x + pl.w < camX - 24 || pl.x > camX + viewW + 24) continue;
            if (tiles == null) continue;
            c.save();
            c.clipRect(pl.x,pl.y-11,pl.x+pl.w,pl.y+24);
            boolean wood = pl.tile == 2 || m.mapId == 102;
            for(int x=pl.x; x<pl.x+pl.w; x+=24) {
                int col=(x==pl.x)?0:(x+24>=pl.x+pl.w?2:1);
                int row=wood?96:0;
                srcR.set(col*48,row,col*48+48,row+48);
                float top=pl.y-(wood?10:3);
                dstR.set(x,top,x+24,top+27);
                c.drawBitmap(tiles,srcR,dstR,bmpPaint);
            }
            c.restore();
        }

        // 5. Shrines
        for (int i = 0; i < m.shrines.size(); i++) {
            ShrineVisual sh = m.shrines.get(i);
            if (sh.x < camX - 40 || sh.x > camX + viewW + 40) continue;
            float glow = 0.30f + 0.18f * (float) Math.sin(now / 220.0);
            p.setColor(((int) (glow * 255) << 24) | 0x0038BDF8);
            c.drawCircle(sh.x, sh.y - 24f, 18f, p);
            Bitmap shrine = mapAssets.getWorldBitmap("stele");
            if (shrine != null) {
                srcR.set(128,128,256,256);
                dstR.set(sh.x-27,sh.y-52,sh.x+27,sh.y+2);
                c.drawBitmap(shrine,srcR,dstR,bmpPaint);
            }
        }

        // 6. Normal Chests (Map 103)
        for (int i = 0; i < m.chests.size(); i++) {
            ChestVisual ch = m.chests.get(i);
            if (ch.x < camX - 40 || ch.x > camX + viewW + 40) continue;
            boolean opened = openedChests != null && openedChests.contains(ch.id);
            Bitmap cb = mapAssets.getWorldBitmap(opened ? "chest_normal_open" : "chest_normal_closed");
            if (cb != null && !cb.isRecycled()) {
                dstR.set(ch.x - 18f, ch.y - 28f, ch.x + 18f, ch.y + 2f);
                c.drawBitmap(cb, null, dstR, bmpPaint);
            }
        }

        // 7. Secret Discovery Points (sparkling star orb until discovered)
        for (int i = 0; i < m.discoveries.size(); i++) {
            DiscoveryVisual d = m.discoveries.get(i);
            if (d.x < camX - 40 || d.x > camX + viewW + 40) continue;
            boolean done = completedDiscoveries != null && completedDiscoveries.contains(d.id);
            if (!done) {
                float bob = (float) Math.sin(now / 180.0 + i) * 3f;
                p.setColor(0x5538BDF8);
                c.drawCircle(d.x, d.y - 18f + bob, 11f, p);
                p.setColor(0xFFE0F2FE);
                c.drawCircle(d.x, d.y - 18f + bob, 4.5f, p);
            }
        }

        // 8. Portals (contextual destination signposts)
        for (int i = 0; i < m.portals.size(); i++) {
            PortalVisual pt = m.portals.get(i);
            if (pt.x < camX - 60 || pt.x > camX + viewW + 60) continue;
            float pulse = 0.55f + 0.35f * (float) Math.sin(now / 210.0 + i);
            int ringColor = pt.locked ? 0xFF94A3B8 : (pt.targetMapId == 0 ? 0xFFF43F5E : 0xFF38BDF8);
            p.setColor((((int) (pulse * 120)) << 24) | (ringColor & 0x00FFFFFF));
            c.drawOval(pt.x - 14f, pt.y - 44f, pt.x + 14f, pt.y - 4f, p);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.8f);
            p.setColor(pt.locked ? 0xFFFCA5A5 : 0xFFFFF1D0);
            c.drawText(pt.locked ? (pt.label + " (Khóa)") : ("→ " + pt.label), pt.x, pt.y - 50f, p);
        }

        // 9. HD Animated NPCs (Lão Mộc Sư + 5 new Village NPCs)
        for (int i = 0; i < m.npcs.size(); i++) {
            NpcVisual n = m.npcs.get(i);
            if (n.x < camX - 60 || n.x > camX + viewW + 60) continue;
            boolean talking = n.id.equals(activeDialogueNpcId);
            if ("npc".equals(n.sprite)) {
                AnimationRegistry.AnimClip clip = animReg.getClip("npc", talking ? "talk" : "idle");
                if (clip != null && clip.sheet != null && !clip.sheet.isRecycled()) {
                    int fi = (int) ((now / 180L) % Math.max(1, clip.frameCount));
                    int fx = fi % clip.columns * clip.frameWidth, fy = fi / clip.columns * clip.frameHeight;
                    srcR.set(fx, fy, fx + clip.frameWidth, fy + clip.frameHeight);
                    float h = 44f, w = h * clip.frameWidth / clip.frameHeight;
                    dstR.set(n.x - w * 0.5f, n.y - h + 2f, n.x + w * 0.5f, n.y + 2f);
                    c.drawBitmap(clip.sheet, srcR, dstR, bmpPaint);
                }
            } else {
                Bitmap strip = mapAssets.getNpcStrip(n.sprite);
                if (strip != null && !strip.isRecycled()) {
                    int frame = talking ? (((now / 220L) % 2 == 0) ? 2 : 0)
                            : (((now / 650L + i * 3) % 6 == 0) ? 1 : 0);
                    int fw = strip.getWidth() / 3;
                    srcR.set(frame * fw, 0, (frame + 1) * fw, strip.getHeight());
                    float w = 42f, h = 42f;
                    dstR.set(n.x - w * 0.5f, n.y - h + 2f, n.x + w * 0.5f, n.y + 2f);
                    c.drawBitmap(strip, srcR, dstR, bmpPaint);
                }
            }
            // Crisp name tag above NPC
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.8f);
            p.setColor(0xD0110B14);
            float tw = p.measureText(n.name) * 0.5f + 5f;
            c.drawRoundRect(n.x - tw, n.y - 54f, n.x + tw, n.y - 43f, 4f, 4f, p);
            p.setColor("blacksmith".equals(n.role) ? 0xFFFDBA74
                    : ("shop".equals(n.role) ? 0xFF86EFAC : 0xFFFFF1D0));
            c.drawText(n.name, n.x, n.y - 46f, p);
        }
    }

    private void drawTiled(Canvas c, Bitmap bmp, int viewW, float scrollX, float topY, float drawH) {
        int bw = bmp.getWidth();
        if (bw <= 0) return;
        float off = (scrollX % bw + bw) % bw;
        for (float x = -off; x < viewW; x += bw) {
            dstR.set(x, topY, x + bw, topY + drawH);
            c.drawBitmap(bmp, null, dstR, bmpPaint);
        }
    }

    private static String readAsset(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) bos.write(buf, 0, n);
            return bos.toString("UTF-8");
        } catch (Exception ignored) {
            return "";
        }
    }

    private static WorldMapData parseMap(String raw) {
        try {
            JSONObject r = new JSONObject(raw);
            WorldMapData m = new WorldMapData();
            m.mapId = r.optInt("mapId", 101);
            m.name = r.optString("name", "Map " + m.mapId);
            m.subtitle = r.optString("subtitle", "");
            m.theme = r.optString("theme", "blood_gate");
            m.weather = r.optString("weather", "mist_leaves");
            m.width = r.optInt("width", 1440);
            m.height = r.optInt("height", 240);
            m.groundY = r.optInt("groundY", 192);
            m.multiLayer = r.optBoolean("multiLayer", false);
            m.safeZone = r.optBoolean("safeZone", false);

            JSONArray sArr = r.optJSONArray("solids");
            if (sArr != null) {
                for (int i = 0; i < sArr.length(); i++) {
                    JSONObject o = sArr.optJSONObject(i);
                    if (o == null) continue;
                    SolidVisual sv = new SolidVisual();
                    sv.x = o.optInt("x", 0);
                    sv.y = o.optInt("y", 0);
                    sv.w = o.optInt("w", 64);
                    sv.h = o.optInt("h", 32);
                    sv.kind = o.optInt("kind", 0);
                    sv.revealedByMech = o.optString("revealedByMech", "");
                    m.solids.add(sv);
                }
            }
            JSONArray tArr = r.optJSONArray("terrain");
            if (tArr != null) {
                for (int i = 0; i < tArr.length(); i++) {
                    JSONObject o = tArr.optJSONObject(i);
                    if (o == null) continue;
                    TerrainSeg s = new TerrainSeg();
                    s.x0 = o.optInt("x0", 0);
                    s.x1 = o.optInt("x1", m.width);
                    s.y = o.optInt("y", m.groundY);
                    s.water = o.optBoolean("water", false);
                    m.terrain.add(s);
                }
            }
            JSONArray pArr = r.optJSONArray("platforms");
            if (pArr != null) {
                for (int i = 0; i < pArr.length(); i++) {
                    JSONObject o = pArr.optJSONObject(i);
                    if (o == null) continue;
                    PlatDef pl = new PlatDef();
                    pl.x = o.optInt("x", 0);
                    pl.y = o.optInt("y", 140);
                    pl.w = o.optInt("w", 96);
                    pl.tile = o.optInt("tile", 2);
                    m.platforms.add(pl);
                }
            }
            JSONArray ptArr = r.optJSONArray("portals");
            if (ptArr != null) {
                for (int i = 0; i < ptArr.length(); i++) {
                    JSONObject o = ptArr.optJSONObject(i);
                    if (o == null) continue;
                    PortalVisual pt = new PortalVisual();
                    pt.id = o.optString("id", "");
                    pt.label = o.optString("label", "");
                    pt.x = o.optInt("x", 56);
                    pt.y = o.optInt("y", m.groundY);
                    pt.targetMapId = o.optInt("targetMapId", 0);
                    pt.locked = o.optBoolean("locked", false);
                    m.portals.add(pt);
                }
            }
            JSONArray nArr = r.optJSONArray("npcs");
            if (nArr != null) {
                for (int i = 0; i < nArr.length(); i++) {
                    JSONObject o = nArr.optJSONObject(i);
                    if (o == null) continue;
                    NpcVisual n = new NpcVisual();
                    n.id = o.optString("id", "");
                    n.name = o.optString("name", "");
                    n.sprite = o.optString("sprite", "npc");
                    n.portrait = o.optString("portrait", "npc");
                    n.role = o.optString("role", "dialogue");
                    n.x = o.optInt("x", 320);
                    n.y = o.optInt("y", m.groundY);
                    JSONArray dl = o.optJSONArray("dialogues");
                    if (dl != null) {
                        for (int j = 0; j < dl.length(); j++) n.dialogues.add(dl.optString(j));
                    }
                    m.npcs.add(n);
                }
            }
            JSONArray lmArr = r.optJSONArray("landmarks");
            if (lmArr != null) {
                for (int i = 0; i < lmArr.length(); i++) {
                    JSONObject o = lmArr.optJSONObject(i);
                    if (o == null) continue;
                    LandmarkVisual lm = new LandmarkVisual();
                    lm.kind = o.optString("kind", "");
                    lm.x = o.optInt("x", 0);
                    lm.y = o.optInt("y", m.groundY);
                    lm.w = o.optInt("w", 120);
                    lm.h = o.optInt("h", 100);
                    m.landmarks.add(lm);
                }
            }
            JSONArray chArr = r.optJSONArray("chests");
            if (chArr != null) {
                for (int i = 0; i < chArr.length(); i++) {
                    JSONObject o = chArr.optJSONObject(i);
                    if (o == null) continue;
                    ChestVisual ch = new ChestVisual();
                    ch.id = o.optInt("id", 8103);
                    ch.x = o.optInt("x", 0);
                    ch.y = o.optInt("y", m.groundY);
                    ch.name = o.optString("name", "Rương");
                    ch.rare = o.optBoolean("rare", false);
                    m.chests.add(ch);
                }
            }
            JSONArray shArr = r.optJSONArray("shrines");
            if (shArr != null) {
                for (int i = 0; i < shArr.length(); i++) {
                    JSONObject o = shArr.optJSONObject(i);
                    if (o == null) continue;
                    ShrineVisual sh = new ShrineVisual();
                    sh.id = o.optString("id", "");
                    sh.name = o.optString("name", "Bia Hồi Sinh");
                    sh.x = o.optInt("x", 0);
                    sh.y = o.optInt("y", m.groundY);
                    m.shrines.add(sh);
                }
            }
            JSONArray dArr = r.optJSONArray("discoveries");
            if (dArr != null) {
                for (int i = 0; i < dArr.length(); i++) {
                    JSONObject o = dArr.optJSONObject(i);
                    if (o == null) continue;
                    DiscoveryVisual d = new DiscoveryVisual();
                    d.id = o.optString("id", "");
                    d.name = o.optString("name", "");
                    d.x = o.optInt("x", 0);
                    d.y = o.optInt("y", m.groundY);
                    m.discoveries.add(d);
                }
            }
            return m;
        } catch (Exception ignored) {
            return null;
        }
    }

    /** 6-layer X+Y parallax backdrop for Map 104 (Hang Nhen Quy) & Map 105 (Sao Huyet Nhen Chua). */
    public void renderCaveSkyAndBackdrop(Canvas c, WorldMapData m, MapAssetManager mapAssets,
                                         int viewW, int viewH, int camX, int camY, long now) {
        if (m == null) return;
        if (m.mapId == 106) {
            p.setColor(0xFF1A2836);
            c.drawRect(0f, 0f, viewW, viewH, p);
            Bitmap sky = mapAssets.getWorldBitmap("mist_bg_sky");
            Bitmap mid = mapAssets.getWorldBitmap("mist_bg_mid");
            float maxX = Math.max(1f, m.width - viewW);
            float maxY = Math.max(1f, m.height - viewH);
            float rx = Math.max(0f, Math.min(1f, camX / maxX));
            float ry = Math.max(0f, Math.min(1f, camY / maxY));
            if (sky != null && !sky.isRecycled()) {
                float ox = rx * 110f, oy = ry * 48f;
                dstR.set(-ox, -oy, viewW + 110f - ox, viewH + 48f - oy);
                c.drawBitmap(sky, null, dstR, bmpPaint);
            }
            // Far Mist Layer (Layer 1): organic drifting painted mist clouds (zero flat ovals)
            Bitmap mistCloud = mapAssets.getWorldBitmap("mist_cloud_tex");
            if (mistCloud != null && !mistCloud.isRecycled()) {
                for (int i = 0; i < 4; i++) {
                    float drift = (now * (0.004f + i * 0.0014f) + i * 190f - camX * 0.12f);
                    float span = viewW + 320f;
                    float mx = ((drift % span) + span) % span - 160f;
                    float my = 58f + i * 38f - ry * 22f + (float) Math.sin(now * 0.0007 + i * 1.4) * 4f;
                    bmpPaint.setAlpha((i % 2 == 0) ? 105 : 80);
                    dstR.set(mx - 155f, my - 38f, mx + 155f, my + 38f);
                    c.drawBitmap(mistCloud, null, dstR, bmpPaint);
                }
                bmpPaint.setAlpha(255);
            }
            if (mid != null && !mid.isRecycled()) {
                float ox = rx * 200f, oy = ry * 74f;
                dstR.set(-ox, -oy + 12f, viewW + 200f - ox, viewH + 86f - oy);
                c.drawBitmap(mid, null, dstR, bmpPaint);
            }
            // Bamboo leaves & soft glowing mist motes
            for (int i = 0; i < 16; i++) {
                float sx = ((i * 89 - camX * 0.22f + now * 0.015f * ((i % 3) + 1)) % (viewW + 40f) + (viewW + 40f)) % (viewW + 40f) - 20f;
                float sy = ((i * 47 - camY * 0.18f + now * 0.009f + (float) Math.sin(now * 0.0022 + i) * 9f) % viewH + viewH) % viewH;
                p.setColor((i % 3 == 0) ? 0x66A7F3D0 : 0x55E2E8F0);
                c.drawCircle(sx, sy, (i % 3 == 0) ? 1.8f : 1.2f, p);
            }
            return;
        }
        if (m.mapId == 112) {
            // 3.5B6E2 Fix1: Map 112 – Lãnh Địa Sói Thần (smooth ±180px cross-fade across A-B-C-D; strictly ONE Blood Moon in Zone D!)
            float camCenterX = camX + viewW * 0.5f;
            String[] keys = {
                "bg_domain_zone_a_broken_gate",
                "bg_domain_zone_b_claw_path",
                "bg_domain_zone_c_crescent_shrine",
                "bg_domain_zone_d_blood_altar"
            };
            float[] bounds = { 760f, 1660f, 2210f };
            float[] centers = { 380f, 1210f, 1935f, 2865f };
            int primary = 0;
            if (camCenterX >= bounds[2]) primary = 3;
            else if (camCenterX >= bounds[1]) primary = 2;
            else if (camCenterX >= bounds[0]) primary = 1;

            int secondary = -1;
            float blend = 0f;
            final float fadeHalf = 180f;
            for (int bIdx = 0; bIdx < bounds.length; bIdx++) {
                float dist = camCenterX - bounds[bIdx];
                if (Math.abs(dist) < fadeHalf) {
                    if (dist < 0f && primary == bIdx) {
                        secondary = bIdx + 1;
                        blend = (dist + fadeHalf) / (fadeHalf * 2f); // 0 -> 0.5 approaching boundary
                    } else if (dist >= 0f && primary == bIdx + 1) {
                        secondary = bIdx;
                        blend = (fadeHalf - dist) / (fadeHalf * 2f); // 0.5 -> 0 leaving boundary
                    }
                    break;
                }
            }

            Bitmap bg = mapAssets.getWorldBitmap(keys[primary]);
            if (bg != null && !bg.isRecycled()) {
                float parallax = (primary == 3) ? 0.12f : 0.18f;
                float panX = Math.max(0f, Math.min(1f, (camCenterX - (centers[primary] - 600f)) / 1200f));
                int srcW = (int) (bg.getWidth() * 0.86f);
                int sx = (int) ((bg.getWidth() - srcW) * panX * (1f - parallax));
                srcR.set(sx, 0, Math.min(bg.getWidth(), sx + srcW), bg.getHeight());
                dstR.set(0f, 0f, viewW, viewH);
                bmpPaint.setAlpha(255);
                c.drawBitmap(bg, srcR, dstR, bmpPaint);

                if (secondary >= 0 && blend > 0.01f) {
                    Bitmap bg2 = mapAssets.getWorldBitmap(keys[secondary]);
                    if (bg2 != null && !bg2.isRecycled()) {
                        float par2 = (secondary == 3) ? 0.12f : 0.18f;
                        float pan2 = Math.max(0f, Math.min(1f, (camCenterX - (centers[secondary] - 600f)) / 1200f));
                        int srcW2 = (int) (bg2.getWidth() * 0.86f);
                        int sx2 = (int) ((bg2.getWidth() - srcW2) * pan2 * (1f - par2));
                        srcR.set(sx2, 0, Math.min(bg2.getWidth(), sx2 + srcW2), bg2.getHeight());
                        dstR.set(0f, 0f, viewW, viewH);
                        bmpPaint.setAlpha(Math.max(0, Math.min(255, (int) (blend * 255f))));
                        c.drawBitmap(bg2, srcR, dstR, bmpPaint);
                        bmpPaint.setAlpha(255);
                    }
                }
                if (wolfGodDefeated) {
                    p.setColor(0x28101828);
                    c.drawRect(0f, 0f, viewW, viewH, p);
                }
                return;
            }
        }
        if (m.mapId == 111) {
            float cxMid = camX + viewW * 0.5f;
            c.drawColor(0xFF0E1320);
            String[] mKeys = {
                "bg_mountain_zone_a_foothill", "bg_mountain_zone_b_pine_cliff",
                "bg_mountain_zone_c_bridge", "bg_mountain_zone_d_snow_hermitage",
                "bg_mountain_zone_e_blood_peak"
            };
            float[] mBounds = { 1280f, 2560f, 3920f, 5200f };
            int zIdx = 0;
            while (zIdx < mBounds.length && cxMid >= mBounds[zIdx]) zIdx++;
            float progress = Math.max(0f, Math.min(1f, camX / Math.max(1f, m.width - viewW)));
            float extra = viewW * 0.16f;
            float left = -extra * progress;
            dstR.set(left, 0f, left + viewW + extra, viewH);
            Bitmap curBg = mapAssets.getWorldBitmap(mKeys[zIdx]);
            if (curBg != null && !curBg.isRecycled()) {
                bmpPaint.setAlpha(248);
                c.drawBitmap(curBg, null, dstR, bmpPaint);
            }
            if (zIdx < mBounds.length) {
                float distNext = mBounds[zIdx] - cxMid;
                if (distNext < 200f) {
                    Bitmap nextBg = mapAssets.getWorldBitmap(mKeys[zIdx + 1]);
                    if (nextBg != null && !nextBg.isRecycled()) {
                        float t = Math.max(0f, Math.min(1f, (200f - distNext) / 400f));
                        bmpPaint.setAlpha((int) (248 * t));
                        c.drawBitmap(nextBg, null, dstR, bmpPaint);
                    }
                }
            }
            if (zIdx > 0) {
                float distPrev = cxMid - mBounds[zIdx - 1];
                if (distPrev < 200f) {
                    Bitmap prevBg = mapAssets.getWorldBitmap(mKeys[zIdx - 1]);
                    if (prevBg != null && !prevBg.isRecycled()) {
                        float t = Math.max(0f, Math.min(1f, (200f - distPrev) / 400f));
                        bmpPaint.setAlpha((int) (248 * t));
                        c.drawBitmap(prevBg, null, dstR, bmpPaint);
                    }
                }
            }
            bmpPaint.setAlpha(255);
            // Falling snow & mountain wind streaks (intensifies during WARN/ACTIVE gusts)
            boolean windWarn = (mountainStateMask & 4) != 0;
            boolean windGust = (mountainStateMask & 8) != 0;
            float windVx = windGust ? -0.19f : (windWarn ? -0.09f : -0.03f);
            int flakes = windGust ? 34 : 20;
            for (int i = 0; i < flakes; i++) {
                float sx = ((i * 73 - camX * 0.25f + now * windVx * (1f + (i % 3) * 0.35f)) % (viewW + 40f) + (viewW + 40f)) % (viewW + 40f) - 20f;
                float sy = ((i * 41 - camY * 0.15f + now * 0.032f * (1f + (i % 2) * 0.4f)) % viewH + viewH) % viewH;
                p.setColor(windGust ? 0xCCF0F9FF : 0x88E2E8F0);
                if (windGust) {
                    c.drawLine(sx, sy, sx + 14f, sy - 3f, p);
                } else {
                    c.drawCircle(sx, sy, (i % 3 == 0) ? 1.8f : 1.1f, p);
                }
            }
            return;
        }
        if (m.mapId == 110) {
            float cxMid = camX + viewW * 0.5f;
            Bitmap farBg = mapAssets.getWorldBitmap("bg_cave_far");
            if (farBg != null && !farBg.isRecycled()) {
                dstR.set(0f, 0f, viewW, viewH);
                c.drawBitmap(farBg, null, dstR, bmpPaint);
            } else {
                c.drawColor(0xFF0A0F1A);
            }
            String[] cKeys = {
                "bg_cave_zone_a_entrance", "bg_cave_zone_b_quartz_well",
                "bg_cave_zone_c_mirror_lake", "bg_cave_zone_d_blood_vault"
            };
            float[] cBounds = { 1050f, 2450f, 3850f };
            int zIdx = 0;
            while (zIdx < cBounds.length && cxMid >= cBounds[zIdx]) zIdx++;
            float progress = Math.max(0f, Math.min(1f, camX / Math.max(1f, m.width - viewW)));
            float extra = viewW * 0.16f;
            float left = -extra * progress;
            dstR.set(left, 0f, left + viewW + extra, viewH);
            Bitmap curBg = mapAssets.getWorldBitmap(cKeys[zIdx]);
            if (curBg != null && !curBg.isRecycled()) {
                bmpPaint.setAlpha(242);
                c.drawBitmap(curBg, null, dstR, bmpPaint);
            }
            if (zIdx < cBounds.length) {
                float distNext = cBounds[zIdx] - cxMid;
                if (distNext < 180f) {
                    Bitmap nextBg = mapAssets.getWorldBitmap(cKeys[zIdx + 1]);
                    if (nextBg != null && !nextBg.isRecycled()) {
                        float t = Math.max(0f, Math.min(1f, (180f - distNext) / 360f));
                        bmpPaint.setAlpha((int) (242 * t));
                        c.drawBitmap(nextBg, null, dstR, bmpPaint);
                    }
                }
            }
            if (zIdx > 0) {
                float distPrev = cxMid - cBounds[zIdx - 1];
                if (distPrev < 180f) {
                    Bitmap prevBg = mapAssets.getWorldBitmap(cKeys[zIdx - 1]);
                    if (prevBg != null && !prevBg.isRecycled()) {
                        float t = Math.max(0f, Math.min(1f, (180f - distPrev) / 360f));
                        bmpPaint.setAlpha((int) (242 * t));
                        c.drawBitmap(prevBg, null, dstR, bmpPaint);
                    }
                }
            }
            bmpPaint.setAlpha(255);
            return;
        }
        if (m.mapId == 109) {
            float cxMid = camX + viewW * 0.5f;
            float cyMid = camY + viewH * 0.5f;
            // Zone E enclosed underground crypt (y > 1240, x=2400..4700): ZERO outdoor sky or trees!
            boolean inCrypt = (cyMid > 1240f && cxMid >= 2350f && cxMid <= 4750f);
            if (inCrypt) {
                Bitmap cryptBg = mapAssets.getWorldBitmap("bg_temple_zone_e_crypt");
                if (cryptBg != null && !cryptBg.isRecycled()) {
                    dstR.set(0f, 0f, viewW, viewH);
                    c.drawBitmap(cryptBg, null, dstR, bmpPaint);
                } else {
                    c.drawColor(0xFF140D12);
                }
            } else {
                Bitmap tSky = mapAssets.getWorldBitmap("bg_temple_sky");
                if (tSky != null && !tSky.isRecycled()) {
                    dstR.set(0f, 0f, viewW, viewH);
                    c.drawBitmap(tSky, null, dstR, bmpPaint);
                } else {
                    c.drawColor(0xFF1A0F18);
                }
                // 6 distinct surface/interior zones (A: Gate, B: Courtyard, C: Corridor, D: Bell Tower, F: Sanctum, G: Boss Arena)
                String[] zKeys = {
                    "bg_temple_zone_a_torii", "bg_temple_zone_b_courtyard", "bg_temple_zone_c_corridor",
                    "bg_temple_zone_d_belltower", "bg_temple_zone_f_hall", "bg_temple_zone_g_arena"
                };
                float[] zBounds = { 1050f, 2250f, 3450f, 4700f, 6250f };
                int zIdx = 0;
                while (zIdx < zBounds.length && cxMid >= zBounds[zIdx]) zIdx++;
                float progress = Math.max(0f, Math.min(1f, camX / Math.max(1f, m.width - viewW)));
                float extra = viewW * 0.16f;
                float left = -extra * progress;
                dstR.set(left, 0f, left + viewW + extra, viewH);
                Bitmap curBg = mapAssets.getWorldBitmap(zKeys[zIdx]);
                if (curBg != null && !curBg.isRecycled()) {
                    bmpPaint.setAlpha(238);
                    c.drawBitmap(curBg, null, dstR, bmpPaint);
                }
                if (zIdx < zBounds.length) {
                    float distNext = zBounds[zIdx] - cxMid;
                    if (distNext < 180f) {
                        Bitmap nextBg = mapAssets.getWorldBitmap(zKeys[zIdx + 1]);
                        if (nextBg != null && !nextBg.isRecycled()) {
                            float t = Math.max(0f, Math.min(1f, (180f - distNext) / 360f));
                            bmpPaint.setAlpha((int) (238 * t));
                            c.drawBitmap(nextBg, null, dstR, bmpPaint);
                        }
                    }
                }
                if (zIdx > 0) {
                    float distPrev = cxMid - zBounds[zIdx - 1];
                    if (distPrev < 180f) {
                        Bitmap prevBg = mapAssets.getWorldBitmap(zKeys[zIdx - 1]);
                        if (prevBg != null && !prevBg.isRecycled()) {
                            float t = Math.max(0f, Math.min(1f, (180f - distPrev) / 360f));
                            bmpPaint.setAlpha((int) (238 * t));
                            c.drawBitmap(prevBg, null, dstR, bmpPaint);
                        }
                    }
                }
                bmpPaint.setAlpha(255);
            }
            return;
        }
        if (m.mapId == 108) {
            boolean inUnderground = (camY + viewH * 0.5f > 1255f && camX + viewW * 0.5f >= 1140f && camX + viewW * 0.5f <= 3940f);
            if (inUnderground) {
                Bitmap ugBg = mapAssets.getWorldBitmap("bg_ruins_underground");
                if (ugBg != null && !ugBg.isRecycled()) {
                    dstR.set(0f, 0f, viewW, viewH);
                    c.drawBitmap(ugBg, null, dstR, bmpPaint);
                } else {
                    c.drawColor(0xFF14161A);
                }
            } else {
                Bitmap rSky = mapAssets.getWorldBitmap("bg_ruins_sky");
                if (rSky != null && !rSky.isRecycled()) {
                    dstR.set(0f, 0f, viewW, viewH);
                    c.drawBitmap(rSky, null, dstR, bmpPaint);
                } else {
                    c.drawColor(0xFF1E2430);
                }
                // 3.5B6D1 Fix1: 5 Distinct Outdoor Zone Panoramas (A: Gate, B: Street, C: Garden, D: Tower, F: Hall)
                // preserving Codex's non-wrapping pan (zero vertical seam) with 360px smooth cross-fade!
                float cxMid = camX + viewW * 0.5f;
                String[] zKeys = { "bg_ruins_mid", "bg_ruins_zone_street", "bg_ruins_zone_garden", "bg_ruins_zone_tower", "bg_ruins_zone_hall" };
                float[] zBounds = { 1050f, 2550f, 3850f, 5150f };
                int zIdx = 0;
                while (zIdx < zBounds.length && cxMid >= zBounds[zIdx]) zIdx++;
                float progress = Math.max(0f, Math.min(1f, camX / Math.max(1f, m.width - viewW)));
                float extra = viewW * 0.16f;
                float left = -extra * progress;
                dstR.set(left, 0f, left + viewW + extra, viewH);
                Bitmap curBg = mapAssets.getWorldBitmap(zKeys[zIdx]);
                if (curBg == null || curBg.isRecycled()) curBg = mapAssets.getWorldBitmap("bg_ruins_mid");
                if (curBg != null && !curBg.isRecycled()) {
                    bmpPaint.setAlpha(232);
                    c.drawBitmap(curBg, null, dstR, bmpPaint);
                }
                if (zIdx < zBounds.length) {
                    float distNext = zBounds[zIdx] - cxMid;
                    if (distNext < 180f) {
                        Bitmap nextBg = mapAssets.getWorldBitmap(zKeys[zIdx + 1]);
                        if (nextBg != null && !nextBg.isRecycled()) {
                            float t = Math.max(0f, Math.min(1f, (180f - distNext) / 360f));
                            bmpPaint.setAlpha((int) (232 * t));
                            c.drawBitmap(nextBg, null, dstR, bmpPaint);
                        }
                    }
                }
                if (zIdx > 0) {
                    float distPrev = cxMid - zBounds[zIdx - 1];
                    if (distPrev < 180f) {
                        Bitmap prevBg = mapAssets.getWorldBitmap(zKeys[zIdx - 1]);
                        if (prevBg != null && !prevBg.isRecycled()) {
                            float t = Math.max(0f, Math.min(1f, (180f - distPrev) / 360f));
                            bmpPaint.setAlpha((int) (232 * t));
                            c.drawBitmap(prevBg, null, dstR, bmpPaint);
                        }
                    }
                }
                bmpPaint.setAlpha(255);
            }
            return;
        }
        if (m.mapId == 107) {
            float camCx = camX + viewW * 0.5f;
            float camCy = camY + viewH * 0.5f;
            float maxX = Math.max(1f, m.width - viewW);
            float maxY = Math.max(1f, m.height - viewH);
            float rx = Math.max(0f, Math.min(1f, camX / maxX));
            float ry = Math.max(0f, Math.min(1f, camY / maxY));
            // Smooth subterranean switch for Hang Pha Le (x=1440..2980, y=1060..1460): ZERO sky/moon/outdoor trees inside cave!
            float caveBlend = 0f;
            if (camCx >= 1360f && camCx <= 3060f && camCy >= 920f) {
                float yFactor = Math.max(0f, Math.min(1f, (camCy - 920f) / 90f));
                float xLeft = Math.max(0f, Math.min(1f, (camCx - 1360f) / 90f));
                float xRight = Math.max(0f, Math.min(1f, (3060f - camCx) / 90f));
                caveBlend = yFactor * Math.min(xLeft, xRight);
            }
            if (caveBlend < 0.99f) {
                p.setColor(0xFF103142);
                c.drawRect(0f, 0f, viewW, viewH, p);
                Bitmap sky = mapAssets.getWorldBitmap("spirit_bg_sky");
                Bitmap mid = mapAssets.getWorldBitmap("spirit_bg_mid");
                if (sky != null && !sky.isRecycled()) {
                    float ox = rx * 100f, oy = ry * 44f;
                    dstR.set(-ox, -oy, viewW + 100f - ox, viewH + 44f - oy);
                    c.drawBitmap(sky, null, dstR, bmpPaint);
                }
                if (mid != null && !mid.isRecycled()) {
                    float ox = rx * 190f, oy = ry * 68f;
                    dstR.set(-ox, -oy + 10f, viewW + 190f - ox, viewH + 78f - oy);
                    c.drawBitmap(mid, null, dstR, bmpPaint);
                }
            }
            if (caveBlend > 0.01f) {
                int ca = (int) (caveBlend * 255f);
                p.setColor((ca << 24) | 0x000B1224);
                c.drawRect(0f, 0f, viewW, viewH, p);
                Bitmap caveBg = mapAssets.getWorldBitmap("spirit_bg_crystal_cave");
                if (caveBg != null && !caveBg.isRecycled()) {
                    float ox = rx * 90f, oy = ry * 40f;
                    dstR.set(-ox, -oy, viewW + 90f - ox, viewH + 40f - oy);
                    bmpPaint.setAlpha(ca);
                    c.drawBitmap(caveBg, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
            // Serene spirit motes (cyan-violet crystal glints inside cave, aqua motes outside)
            for (int i = 0; i < 18; i++) {
                float sx = ((i * 83 - camX * 0.24f + now * 0.012f * ((i % 3) + 1)) % (viewW + 40f) + (viewW + 40f)) % (viewW + 40f) - 20f;
                float sy = ((i * 59 - camY * 0.16f + (float) Math.sin(now * 0.002 + i) * 10f) % viewH + viewH) % viewH;
                if (caveBlend > 0.5f) {
                    p.setColor((i % 3 == 0) ? 0x88C4B5FD : 0x7767E8F9);
                } else {
                    p.setColor((i % 4 == 0) ? 0x77A7F3D0 : 0x667DD3FC);
                }
                c.drawCircle(sx, sy, (i % 4 == 0) ? 1.8f : 1.3f, p);
            }
            return;
        }
        p.setColor(m.mapId == 105 ? 0xFF14071E : 0xFF0A0D16);
        c.drawRect(0f, 0f, viewW, viewH, p);

        Bitmap bg = mapAssets.getWorldBitmap(m.mapId == 105 ? "cave_boss_arena_bg" : "cave_bg_abyss");
        if (bg != null && !bg.isRecycled()) {
            float maxX = Math.max(1f, m.width - viewW);
            float maxY = Math.max(1f, m.height - viewH);
            float drawW = viewW + 140f;
            float drawH = viewH + 70f;
            float ox = Math.max(0f, Math.min(1f, camX / maxX)) * 140f;
            float oy = Math.max(0f, Math.min(1f, camY / maxY)) * 70f;
            dstR.set(-ox, -oy, drawW - ox, drawH - oy);
            c.drawBitmap(bg, null, dstR, bmpPaint);
        }

        p.setColor(m.mapId == 105 ? 0x44C084FC : 0x4484CC16);
        for (int i = 0; i < 16; i++) {
            float sx = ((i * 97 - camX * 0.25f + now * 0.01f * ((i % 3) + 1)) % (viewW + 40f) + (viewW + 40f)) % (viewW + 40f) - 20f;
            float sy = ((i * 53 - camY * 0.20f + (float) Math.sin(now * 0.002 + i) * 8f) % viewH + viewH) % viewH;
            c.drawCircle(sx, sy, (i % 2 == 0) ? 1.8f : 1.2f, p);
        }
    }

    private int templeSealMask = 0;
    private boolean templeBossGateOpen = false;
    private int caveMirrorsMatched = 0;
    private int caveStateMask = 0;

    private int mountainStateMask = 0;
    private int mountainSealMask = 0;

    // 3.5B6E2: Live Map 111 Peak Portal & Map 112 Wolf God Domain State
    private boolean domainShrineActive;
    private boolean canEnterMap112 = false;
    private boolean wolfGodDefeated = false;
    private boolean wolfGodArenaActive = false;
    private boolean wolfGodPillarCracked = false;

    public void setWolfGodDomainState(boolean canEnter112, boolean defeated, boolean arenaActive, boolean pillarCracked, boolean shrineActive) {
        this.canEnterMap112 = canEnter112;
        this.wolfGodDefeated = defeated;
        this.wolfGodArenaActive = arenaActive;
        this.wolfGodPillarCracked = pillarCracked;
        domainShrineActive = shrineActive;
    }

    public void setMountainState(int stateMask, int sealMask, int px, int py) {
        this.mountainStateMask = stateMask;
        this.mountainSealMask = sealMask;
        this.playerWorldX = px;
        this.playerWorldY = py;
    }

    public void setCaveState(int matched, int mask, int px, int py) {
        this.caveMirrorsMatched = matched;
        this.caveStateMask = mask;
        this.playerWorldX = px;
        this.playerWorldY = py;
    }
    private float playerWorldX = 0f;
    private float playerWorldY = 0f;

    public void setTempleState(int sealMask, boolean bossGateOpen, float px, float py) {
        this.templeSealMask = sealMask;
        this.templeBossGateOpen = bossGateOpen;
        this.playerWorldX = px;
        this.playerWorldY = py;
    }

    /** Multi-layer 2D world renderer for Maps 104 & 105 using real cave PNG tiles, hazards & mechanisms. */
    public void renderCaveWorldSpace(Canvas c, WorldMapData m, MapAssetManager mapAssets,
                                     int camX, int camY, int viewW, int viewH, long now,
                                     int[] dynData, int dynCount, int cocoonsBroken,
                                     boolean map105Unlocked, boolean spiderQueenDefeated,
                                     Set<Integer> openedChests, Set<String> completedDiscoveries) {
        if (m == null) return;
        int minX = camX - 96, maxX = camX + viewW + 96;
        int minY = camY - 96, maxY = camY + viewH + 96;

        Bitmap autoAtlas = mapAssets.getWorldBitmap(
                m.mapId == 106 ? "mist_autotile_forest"
                : (m.mapId == 107 ? "spirit_autotile_stream"
                : (m.mapId == 105 ? "cave_autotile_purple" : "cave_autotile_moss")));
        Bitmap crystalAtlas = (m.mapId == 107) ? mapAssets.getWorldBitmap("spirit_autotile_crystal") : null;
        Bitmap edgeDecors = mapAssets.getWorldBitmap(
                m.mapId == 106 ? "mist_edge_decors"
                : (m.mapId == 107 ? "spirit_edge_decors" : "cave_edge_decors"));
        Bitmap tileWall  = mapAssets.getWorldBitmap("cave_tile_wall");
        Bitmap woodPlat  = mapAssets.getWorldBitmap("cave_wood_bridge");
        Bitmap silkPlat  = mapAssets.getWorldBitmap("cave_silk_platform");
        Bitmap poisonWtr = mapAssets.getWorldBitmap("cave_poison_water");
        Bitmap webBar    = mapAssets.getWorldBitmap("cave_web_barrier");
        Bitmap stalBmp   = mapAssets.getWorldBitmap("cave_stalactite");
        Bitmap sacBmp    = mapAssets.getWorldBitmap("cave_poison_sac");
        Bitmap eggBmp    = mapAssets.getWorldBitmap("cave_spider_egg");
        Bitmap cocoonBmp = mapAssets.getWorldBitmap("cave_seal_cocoon");
        Bitmap statueBmp = mapAssets.getWorldBitmap("cave_ninja_statue");
        Bitmap mushBmp   = mapAssets.getWorldBitmap("cave_lantern_mushroom");
        Bitmap doorBmp   = mapAssets.getWorldBitmap("cave_seal_door");
        Bitmap altarBmp  = mapAssets.getWorldBitmap("cave_poison_seal_altar");

        if (m.mapId == 105 && mapAssets.getWorldBitmap("cave_earth_fill") != null
                && mapAssets.getWorldBitmap("cave_floor_lip") != null) {
            android.graphics.ColorFilter previous = bmpPaint.getColorFilter();
            bmpPaint.setColorFilter(lairTint);
            try {
                drawOrganicMacroTerrain(c, m, minX, maxX, minY, maxY, mapAssets, edgeDecors);
            } finally {
                bmpPaint.setColorFilter(previous);
            }
        } else if ((m.mapId == 106 || m.mapId == 107 || m.mapId == 108 || m.mapId == 109 || m.mapId == 110 || m.mapId == 111 || m.mapId == 112) && mapAssets.getWorldBitmap(m.mapId == 112 ? (mapAssets.getWorldBitmap("domain_earth_fill") != null ? "domain_earth_fill" : "temple_earth_fill") : (m.mapId == 111 ? "temple_earth_fill" : (m.mapId == 110 ? "cave_earth_fill" : (m.mapId == 109 ? "temple_earth_fill" : (m.mapId == 108 ? "ruins_earth_fill" : (m.mapId == 106 ? "mist_core_macro" : "spirit_core_macro")))))) != null) {
            drawOrganicMacroTerrain(c, m, minX, maxX, minY, maxY, mapAssets, edgeDecors);
        } else if (autoAtlas != null && !autoAtlas.isRecycled()) {
            final int cell = 32;
            final int atSize = 64;
            for (int i = 0; i < m.solids.size(); i++) {
                SolidVisual sv = m.solids.get(i);
                if (sv.x + sv.w < minX || sv.x > maxX || sv.y + sv.h < minY || sv.y > maxY) continue;
                int xStart = Math.max(sv.x, (minX / cell) * cell);
                int xEnd   = Math.min(sv.x + sv.w, maxX + cell);
                int yStart = Math.max(sv.y, (minY / cell) * cell);
                int yEnd   = Math.min(sv.y + sv.h, maxY + cell);

                // First align to solid rect so thin walls/ceilings never misalign with collision
                for (int tx = sv.x; tx < sv.x + sv.w; tx += cell) {
                    int cw = Math.min(cell, sv.x + sv.w - tx);
                    if (tx + cw < xStart || tx > xEnd) continue;
                    for (int ty = sv.y; ty < sv.y + sv.h; ty += cell) {
                        int ch = Math.min(cell, sv.y + sv.h - ty);
                        if (ty + ch < yStart || ty > yEnd) continue;

                        int cx = tx + cw / 2;
                        int cy = ty + ch / 2;
                        boolean sN = isSolidPoint(m, cx, ty - 6);
                        boolean sS = isSolidPoint(m, cx, ty + ch + 6);
                        boolean sW = isSolidPoint(m, tx - 6, cy);
                        boolean sE = isSolidPoint(m, tx + cw + 6, cy);

                        int hash = ((tx / cell) * 73856093 ^ (ty / cell) * 19349663) & 0x7fffffff;
                        int aCol = 0, aRow = 0;

                        if (!sN && !sS && !sW && !sE) {
                            aCol = 5; aRow = 3; // ISOLATED
                        } else if (!sN && !sW && sE && sS) {
                            aCol = 0; aRow = 2; // CORNER_TL
                        } else if (!sN && sW && !sE && sS) {
                            aCol = 1; aRow = 2; // CORNER_TR
                        } else if (sN && !sW && sE && !sS) {
                            aCol = 2; aRow = 2; // CORNER_BL
                        } else if (sN && sW && !sE && !sS) {
                            aCol = 3; aRow = 2; // CORNER_BR
                        } else if (!sN && !sS && !sW && sE) {
                            aCol = 3; aRow = 3; // CAP_LEFT
                        } else if (!sN && !sS && sW && !sE) {
                            aCol = 4; aRow = 3; // CAP_RIGHT
                        } else if (!sN && sS && !sW && !sE) {
                            aCol = 1; aRow = 3; // CAP_TOP
                        } else if (sN && !sS && !sW && !sE) {
                            aCol = 2; aRow = 3; // CAP_BOT
                        } else if (sN && sS && !sW && !sE) {
                            aCol = 0; aRow = 3; // PILLAR_V
                        } else if (!sN && !sS && sW && sE) {
                            aCol = 6 + (hash & 1); aRow = 1; // SLAB_0..1 (thin solid floor)
                        } else if (!sN && sS && sW && sE) {
                            aCol = 4 + (hash & 3); aRow = 0; // TOP_0..3 (mossy exposed top)
                        } else if (sN && !sS && sW && sE) {
                            aCol = 4 + (hash & 1); aRow = 1; // CEIL_0..1 (fractured ceiling)
                        } else if (sN && sS && !sW && sE) {
                            aCol = (hash & 1); aRow = 1; // WALL_L_0..1
                        } else if (sN && sS && sW && !sE) {
                            aCol = 2 + (hash & 1); aRow = 1; // WALL_R_0..1
                        } else {
                            // All 4 cardinal neighbors solid: check diagonals for inner corners or deep core
                            boolean sNW = isSolidPoint(m, tx - 6, ty - 6);
                            boolean sNE = isSolidPoint(m, tx + cw + 6, ty - 6);
                            boolean sSW = isSolidPoint(m, tx - 6, ty + ch + 6);
                            boolean sSE = isSolidPoint(m, tx + cw + 6, ty + ch + 6);
                            if (!sNW) { aCol = 4; aRow = 2; }
                            else if (!sNE) { aCol = 5; aRow = 2; }
                            else if (!sSW) { aCol = 6; aRow = 2; }
                            else if (!sSE) { aCol = 7; aRow = 2; }
                            else if (isSolidPoint(m, cx, ty - cell - 6) && isSolidPoint(m, cx, ty + ch + cell + 6)) {
                                aCol = 6 + (hash & 1); aRow = 3; // DEEP_CORE
                            } else {
                                aCol = (hash & 3); aRow = 0; // CORE_0..3
                            }
                        }

                        // Crop source proportionally when edge cell is smaller than 32px so rock never squashes
                        int srcW = Math.max(8, (atSize * cw) / cell);
                        int srcH = Math.max(8, (atSize * ch) / cell);
                        int sx0 = aCol * atSize;
                        int sy0 = aRow * atSize;
                        boolean inCrystalZone = (m.mapId == 107) && (sv.kind == 2 || (tx >= 1440 && tx <= 2980 && ty >= 1040));
                        Bitmap useAtlas = (inCrystalZone && crystalAtlas != null && !crystalAtlas.isRecycled())
                                ? crystalAtlas : autoAtlas;
                        srcR.set(sx0, sy0, sx0 + srcW, sy0 + srcH);
                        dstR.set(tx, ty, tx + cw, ty + ch);
                        c.drawBitmap(useAtlas, srcR, dstR, bmpPaint);

                        // Sparse organic hanging roots, vines & corner spiderwebs beneath exposed ceilings
                        if (!sS && edgeDecors != null && !edgeDecors.isRecycled() && ch >= 20 && cw >= 24) {
                            if ((hash % 9) == 0) {
                                int dSlot = (hash / 9) % 3; // 0=roots, 1=vines, 2=web
                                srcR.set(dSlot * 128, 0, (dSlot + 1) * 128, 128);
                                float dw = (dSlot == 2) ? 34f : 28f;
                                float dh = (dSlot == 2) ? 34f : 38f;
                                dstR.set(cx - dw * 0.5f, ty + ch - 4f, cx + dw * 0.5f, ty + ch - 4f + dh);
                                c.drawBitmap(edgeDecors, srcR, dstR, bmpPaint);
                            } else if ((!sW || !sE) && (hash % 5) == 0) {
                                srcR.set(3 * 128, 0, 4 * 128, 128);
                                dstR.set(tx, ty + ch - 3f, tx + 32f, ty + ch + 29f);
                                c.drawBitmap(edgeDecors, srcR, dstR, bmpPaint);
                            }
                        }
                    }
                }
            }
        } else {
            for (int i = 0; i < m.solids.size(); i++) {
                SolidVisual sv = m.solids.get(i);
                if (sv.x + sv.w < minX || sv.x > maxX || sv.y + sv.h < minY || sv.y > maxY) continue;
                p.setColor(sv.kind == 1 ? 0xFF231D30 : 0xFF2B243B);
                c.drawRect(sv.x, sv.y, sv.x + sv.w, sv.y + sv.h, p);
            }
        }

        Bitmap spiritBridge = (m.mapId == 106 || m.mapId == 107) ? mapAssets.getWorldBitmap("spirit_wood_bridge") : null;
        for (int i = 0; i < m.platforms.size(); i++) {
            PlatDef pl = m.platforms.get(i);
            if (pl.x + pl.w < minX || pl.x > maxX || pl.y < minY - 32 || pl.y > maxY + 32) continue;
            if (m.mapId == 106 || m.mapId == 107 || m.mapId == 108 || m.mapId == 109 || m.mapId == 110 || m.mapId == 111 || m.mapId == 112) {
                drawOrganicPlatform(c, m, pl, mapAssets, spiritBridge);
            } else {
                Bitmap pb = (pl.tile == 3 && silkPlat != null) ? silkPlat : woodPlat;
                if (pb != null && !pb.isRecycled()) {
                    dstR.set(pl.x, pl.y - 4f, pl.x + pl.w, pl.y + 18f);
                    c.drawBitmap(pb, null, dstR, bmpPaint);
                } else {
                    p.setColor(0xFF5C4033);
                    c.drawRect(pl.x, pl.y, pl.x + pl.w, pl.y + 10f, p);
                }
            }
        }

        if (m.mapId == 108) {
            for (int i = 0; i < m.landmarks.size(); i++) {
                LandmarkVisual lm = m.landmarks.get(i);
                if (lm.x + lm.w < minX || lm.x - lm.w > maxX) continue;
                Bitmap lb = mapAssets.getWorldBitmap(lm.kind);
                if (lb == null || lb.isRecycled()) continue;
                if ("ruins_clockwork_gear".equals(lm.kind)) {
                    float gy = lm.y - lm.h * 0.5f;
                    p.setColor(0xFF3E2D20);
                    c.drawRect(lm.x - 10f, gy, lm.x + 10f, lm.y + 72f, p);
                    p.setColor(0xFF5C4430);
                    c.drawRect(lm.x - 6f, gy, lm.x + 6f, lm.y + 72f, p);
                    c.save();
                    c.translate(lm.x, gy);
                    c.rotate((float) ((now * 0.025) % 360.0));
                    dstR.set(-lm.w * 0.5f, -lm.h * 0.5f, lm.w * 0.5f, lm.h * 0.5f);
                    c.drawBitmap(lb, null, dstR, bmpPaint);
                    c.restore();
                    p.setColor(0xFF2B2420);
                    c.drawCircle(lm.x, gy, 7f, p);
                    p.setColor(0xFFA17842);
                    c.drawCircle(lm.x, gy, 4f, p);
                } else {
                    int alpha = 255;
                    if ("ruins_machiya_facade".equals(lm.kind)) {
                        float hxMid = (minX + maxX) * 0.5f;
                        float hyMid = (minY + maxY) * 0.5f;
                        if (Math.abs(hxMid - lm.x) < lm.w * 0.52f && Math.abs(hyMid - (lm.y - 40f)) < 110f) {
                            alpha = 92; // Front-wall fade-out when Hero walks inside ruined house!
                        }
                    }
                    bmpPaint.setAlpha(alpha);
                    dstR.set(lm.x - lm.w * 0.5f, lm.y - lm.h, lm.x + lm.w * 0.5f, lm.y + 4f);
                    c.drawBitmap(lb, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
        }
        if (m.mapId == 106 || m.mapId == 107) {
            for (int i = 0; i < m.landmarks.size(); i++) {
                LandmarkVisual lm = m.landmarks.get(i);
                if (lm.x + lm.w < minX || lm.x - lm.w > maxX || lm.y + lm.h < minY || lm.y - lm.h > maxY) continue;
                Bitmap lb = mapAssets.getWorldBitmap(lm.kind);
                if (lb != null && !lb.isRecycled()) {
                    dstR.set(lm.x - lm.w * 0.5f, lm.y - lm.h, lm.x + lm.w * 0.5f, lm.y + 4f);
                    c.drawBitmap(lb, null, dstR, bmpPaint);
                }
            }
        }

        // Map 106 Midground Mist Layer (Layer 2): organic painted mist wisps weaving between trees & ruins
        if (m.mapId == 106) {
            Bitmap mistCloud = mapAssets.getWorldBitmap("mist_cloud_tex");
            if (mistCloud != null && !mistCloud.isRecycled()) {
                for (int i = 0; i < 14; i++) {
                    float wx = ((i * 460f + now * (0.011f + (i % 3) * 0.004f)) % Math.max(1200f, (float) m.width));
                    float wy = 260f + (i % 5) * 235f + (float) Math.sin(now * 0.0014 + i) * 12f;
                    if (wx + 180f < minX || wx - 180f > maxX || wy + 55f < minY || wy - 55f > maxY) continue;
                    bmpPaint.setAlpha((i % 2 == 0) ? 102 : 76);
                    dstR.set(wx - 165f, wy - 42f, wx + 165f, wy + 42f);
                    c.drawBitmap(mistCloud, null, dstR, bmpPaint);
                }
                bmpPaint.setAlpha(255);
            }
        }

        boolean map109CaveLanternLit = false;
        if (dynData != null && dynCount >= 3) {
            int idx = 0;
            int nPlat = dynData[idx++];
            for (int i = 0; i < nPlat && idx + 5 < dynCount; i++) {
                int px = dynData[idx++], py = dynData[idx++], pw = dynData[idx++], ph = dynData[idx++];
                int kind = dynData[idx++], cState = dynData[idx++];
                if (cState == 2) continue;
                if (px + pw < minX || px > maxX || py + ph < minY || py > maxY) continue;
                float shake = (cState == 1) ? ((float) Math.sin(now * 0.06) * 2.2f) : 0f;
                // Dynamic spans use the active map's atlas. Silk is only loaded in the spider caves.
                if (m.mapId == 110) {
                    if (kind == 3) {
                        p.setColor(0xFF475569);
                        c.drawRect(px + 14f, py - 420f, px + 18f, py, p);
                        c.drawRect(px + pw - 18f, py - 420f, px + pw - 14f, py, p);
                        Bitmap elev = mapAssets.getWorldBitmap("cave_elevator_car");
                        if (elev != null && !elev.isRecycled()) {
                            dstR.set(px - 6f, py - 98f, px + pw + 6f, py + ph + 6f);
                            c.drawBitmap(elev, null, dstR, bmpPaint);
                            continue;
                        }
                    } else {
                        Bitmap span = mapAssets.getWorldBitmap("cave_plat_crystal");
                        if (span != null && !span.isRecycled()) {
                            drawPlatformPieces(c, span, px + shake, py, pw);
                            continue;
                        }
                    }
                }
                if (m.mapId == 109) {
                    if (kind == 3) {
                        p.setColor(0xFF6B4C35);
                        c.drawRect(px + 14f, py - 520f, px + 18f, py, p);
                        c.drawRect(px + pw - 18f, py - 520f, px + pw - 14f, py, p);
                        Bitmap elev = mapAssets.getWorldBitmap("temple_elevator_car");
                        if (elev != null && !elev.isRecycled()) {
                            dstR.set(px - 6f, py - 110f, px + pw + 6f, py + ph + 6f);
                            c.drawBitmap(elev, null, dstR, bmpPaint);
                            continue;
                        }
                    } else {
                        Bitmap span = mapAssets.getWorldBitmap(kind == 2 ? "temple_plat_wood" : "temple_plat_stone");
                        if (span != null && !span.isRecycled()) {
                            drawPlatformPieces(c, span, px + shake, py, pw);
                            continue;
                        }
                    }
                }
                if (m.mapId == 108) {
                    if (kind == 3) {
                        // MPLAT_ELEVATOR: draw counterweight hemp ropes + wooden elevator carriage
                        p.setColor(0xFF785A3A);
                        c.drawRect(px + 14f, py - 480f, px + 18f, py, p);
                        c.drawRect(px + pw - 18f, py - 480f, px + pw - 14f, py, p);
                        Bitmap elev = mapAssets.getWorldBitmap("ruins_elevator_car");
                        if (elev != null && !elev.isRecycled()) {
                            dstR.set(px - 6f, py - 110f, px + pw + 6f, py + ph + 6f);
                            c.drawBitmap(elev, null, dstR, bmpPaint);
                            continue;
                        }
                    } else {
                        Bitmap span = mapAssets.getWorldBitmap(kind == 2 ? "ruins_crumble_slab" : "ruins_plat_stone");
                        if (span != null && !span.isRecycled()) {
                            drawPlatformPieces(c, span, px + shake, py, pw);
                            continue;
                        }
                    }
                }
                if (m.mapId == 106 || m.mapId == 107) {
                    Bitmap span = mapAssets.getWorldBitmap(m.mapId == 106 ? "mist_plat_wood" : "spirit_plat_float_stone");
                    if (span != null && !span.isRecycled()) {
                        drawPlatformPieces(c, span, px + shake, py, pw);
                        continue;
                    }
                }
                Bitmap pb = (kind == 1 || kind == 2) ? silkPlat : woodPlat;
                if (pb != null && !pb.isRecycled()) {
                    dstR.set(px + shake, py - 2f, px + pw + shake, py + ph + 4f);
                    c.drawBitmap(pb, null, dstR, bmpPaint);
                }
            }
            if (idx < dynCount) {
                int nHaz = dynData[idx++];
                int waterFrame = (int) ((now / 120L) % 8L);
                int eggFrame = (int) ((now / 260L) % 3L);
                int sacFrame = (int) ((now / 320L) % 2L);
                for (int i = 0; i < nHaz && idx + 5 < dynCount; i++) {
                    int hx = dynData[idx++], hy = dynData[idx++], hw = dynData[idx++], hh = dynData[idx++];
                    int hKind = dynData[idx++], hState = dynData[idx++];
                    if (hState == 3) continue;
                    if (hx + hw < minX || hx - hw > maxX || hy + hh < minY || hy - hh > maxY) continue;
                    if (hKind == 0 && poisonWtr != null && !poisonWtr.isRecycled()) {
                        int fw = poisonWtr.getWidth() / 8;
                        srcR.set(waterFrame * fw, 0, (waterFrame + 1) * fw, poisonWtr.getHeight());
                        dstR.set(hx, hy - 6f, hx + hw, hy + hh + 6f);
                        c.drawBitmap(poisonWtr, srcR, dstR, bmpPaint);
                    } else if (hKind == 1 && webBar != null && !webBar.isRecycled()) {
                        dstR.set(hx, hy, hx + hw, hy + hh);
                        c.drawBitmap(webBar, null, dstR, bmpPaint);
                    } else if (hKind == 2 && stalBmp != null && !stalBmp.isRecycled()) {
                        float sh = (hState == 1) ? ((float) Math.sin(now * 0.08) * 2f) : 0f;
                        dstR.set(hx - hw * 0.5f + sh, hy, hx + hw * 0.5f + sh, hy + hh);
                        c.drawBitmap(stalBmp, null, dstR, bmpPaint);
                    } else if (hKind == 3 && sacBmp != null && !sacBmp.isRecycled()) {
                        int fw = sacBmp.getWidth() / 2;
                        srcR.set(sacFrame * fw, 0, (sacFrame + 1) * fw, sacBmp.getHeight());
                        dstR.set(hx - 20f, hy - 36f, hx + 20f, hy + 4f);
                        c.drawBitmap(sacBmp, srcR, dstR, bmpPaint);
                    } else if (hKind == 10) {
                        Bitmap dartTrap = mapAssets.getWorldBitmap("ruins_dart_trap");
                        if (dartTrap != null && !dartTrap.isRecycled()) {
                            dstR.set(hx - 4f, hy - 4f, hx + hw + 4f, hy + hh + 4f);
                            c.drawBitmap(dartTrap, null, dstR, bmpPaint);
                        }
                        if (hState == 1) {
                            p.setColor(0xDDF97316);
                            c.drawCircle(hx + hw * 0.5f, hy + hh * 0.5f, 8f + (float) Math.sin(now * 0.03) * 3f, p);
                        }
                    } else if (hKind == 4 && eggBmp != null && !eggBmp.isRecycled()) {
                        int fw = eggBmp.getWidth() / 3;
                        srcR.set(eggFrame * fw, 0, (eggFrame + 1) * fw, eggBmp.getHeight());
                        dstR.set(hx - 18f, hy - 32f, hx + 18f, hy + 2f);
                        c.drawBitmap(eggBmp, srcR, dstR, bmpPaint);
                    } else if (hKind == 5) {
                        // HZ_TOXIC_MIST: organic painted violet-teal swamp mist + rising gas bubbles
                        Bitmap mistCloud = mapAssets.getWorldBitmap("mist_cloud_tex");
                        if (mistCloud != null && !mistCloud.isRecycled()) {
                            int puffs = Math.max(2, hw / 96);
                            toxicMistPaint.setAlpha(165);
                            for (int k = 0; k < puffs; k++) {
                                float px0 = hx + (k + 0.5f) * (hw / (float) puffs) + (float) Math.sin(now * 0.0018 + k) * 10f;
                                float py0 = hy + hh * 0.54f + (float) Math.cos(now * 0.0016 + k * 1.7) * 5f;
                                dstR.set(px0 - 78f, py0 - hh * 0.52f, px0 + 78f, py0 + hh * 0.52f);
                                c.drawBitmap(mistCloud, null, dstR, toxicMistPaint);
                                float by = hy + hh - (((now * 0.028f + k * 29f) % Math.max(18f, hh * 0.85f)));
                                p.setColor(0x99C084FC);
                                c.drawCircle(px0 + (k % 2 == 0 ? 10f : -10f), by, 2.4f, p);
                            }
                            toxicMistPaint.setAlpha(255);
                        }
                    } else if (hKind == 6 || hKind == 7) {
                        // 3.5B6C-Fix2: Organic Water Pool with Feathered Depth, Bank Endcaps, Pebbles & Ripples
                        drawOrganicWater(c, hx, hy, hw, hh, hKind == 6, now, mapAssets);
                    } else if (hKind == 8) {
                        // HZ_WATERFALL_CURTAIN back layer: multi-tiered HD waterfall rocks & churning splash pool
                        Bitmap wfMain = mapAssets.getWorldBitmap("spirit_waterfall_main");
                        if (wfMain != null && !wfMain.isRecycled()) {
                            bmpPaint.setAlpha(215);
                            dstR.set(hx - 18f, hy - 14f, hx + hw + 18f, hy + hh + 12f);
                            c.drawBitmap(wfMain, null, dstR, bmpPaint);
                            bmpPaint.setAlpha(255);
                        }
                        Bitmap wfSplash = mapAssets.getWorldBitmap("spirit_waterfall_splash");
                        if (wfSplash != null && !wfSplash.isRecycled()) {
                            float pulse = (float) Math.sin(now * 0.0065) * 4f;
                            bmpPaint.setAlpha(225);
                            dstR.set(hx - 26f - pulse, hy + hh - 64f - pulse * 0.4f, hx + hw + 26f + pulse, hy + hh + 24f);
                            c.drawBitmap(wfSplash, null, dstR, bmpPaint);
                            bmpPaint.setAlpha(255);
                        }
                    } else if (hKind == 9) {
                        // HZ_WIND_VENT: stone vent + rising wind ribbons that disperse mist
                        Bitmap vb = mapAssets.getWorldBitmap("mist_wind_vent");
                        if (vb != null && !vb.isRecycled()) {
                            dstR.set(hx + hw * 0.5f - 28f, hy + hh - 36f, hx + hw * 0.5f + 28f, hy + hh + 2f);
                            c.drawBitmap(vb, null, dstR, bmpPaint);
                        }
                        p.setColor(0x77BAE6FD);
                        for (int k = 0; k < 4; k++) {
                            float wy = hy + hh - (((now * 0.09f + k * 42f) % Math.max(24f, (float) hh)));
                            float wx = hx + hw * 0.25f + k * (hw * 0.16f) + (float) Math.sin(now * 0.008 + k) * 4f;
                            c.drawLine(wx, wy, wx, wy - 18f, p);
                        }
                    }
                }
            }
            if (idx < dynCount) {
                int nMech = dynData[idx++];
                for (int i = 0; i < nMech && idx + 5 < dynCount; i++) {
                    int mx = dynData[idx++], my = dynData[idx++], mw = dynData[idx++], mh = dynData[idx++];
                    int mKind = dynData[idx++], mState = dynData[idx++];
                    if (mx + mw < minX || mx - mw > maxX || my + mh < minY || my - mh > maxY) continue;
                    if (mKind == 0 && cocoonBmp != null && !cocoonBmp.isRecycled()) {
                        int f = Math.max(0, Math.min(2, mState));
                        int fw = cocoonBmp.getWidth() / 3;
                        srcR.set(f * fw, 0, (f + 1) * fw, cocoonBmp.getHeight());
                        dstR.set(mx - 24f, my - 58f, mx + 24f, my + 2f);
                        c.drawBitmap(cocoonBmp, srcR, dstR, bmpPaint);
                    } else if (mKind == 1 && m.mapId == 109) {
                        Bitmap scBmp = mapAssets.getWorldBitmap(mState > 0 ? "temple_lantern_on" : "temple_lantern_off");
                        if (scBmp != null && !scBmp.isRecycled()) {
                            if (mState > 0) {
                                p.setColor(0x552DD4BF);
                                c.drawCircle(mx, my - 30f, 26f, p);
                            }
                            dstR.set(mx - 22f, my - 60f, mx + 22f, my + 4f);
                            c.drawBitmap(scBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 1 && m.mapId == 108) {
                        Bitmap scBmp = mapAssets.getWorldBitmap(mState > 0 ? "ruins_shortcut_open" : "ruins_shortcut_closed");
                        if (scBmp != null && !scBmp.isRecycled()) {
                            dstR.set(mx - 36f, my - 76f, mx + 36f, my + 4f);
                            c.drawBitmap(scBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 1 && statueBmp != null && !statueBmp.isRecycled()) {
                        if (mState > 0) {
                            p.setColor(0x5538BDF8);
                            c.drawCircle(mx, my - 26f, 22f, p);
                        }
                        dstR.set(mx - 20f, my - 52f, mx + 20f, my + 2f);
                        c.drawBitmap(statueBmp, null, dstR, bmpPaint);
                    } else if (mKind == 2 && m.mapId == 110) {
                        // 3.5B6D3 Fix1: MECH_SHORTCUT_LEVER=2 (Can Keo Loi Tat Ve Cua Hang, Zone D -> Zone A)
                        boolean pulled = (mState > 0) || ((caveStateMask & 4) != 0);
                        p.setColor(pulled ? 0x552DD4BF : 0x33F59E0B);
                        c.drawCircle(mx, my - 28f, pulled ? 30f : 22f, p);
                        Bitmap lvBmp = mapAssets.getWorldBitmap(pulled ? "cave_shortcut_lever_on" : "cave_shortcut_lever_off");
                        if (lvBmp != null && !lvBmp.isRecycled()) {
                            dstR.set(mx - 30f, my - 58f, mx + 30f, my + 4f);
                            c.drawBitmap(lvBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 2 && mushBmp != null && !mushBmp.isRecycled()) {
                        p.setColor(mState > 0 ? 0x554ADE80 : 0x44FACC15);
                        c.drawCircle(mx, my - 18f, 16f, p);
                        dstR.set(mx - 16f, my - 34f, mx + 16f, my + 2f);
                        c.drawBitmap(mushBmp, null, dstR, bmpPaint);
                    } else if (mKind == 3 && mState < 2) {
                        if (m.mapId == 109) {
                            Bitmap fwTemple = mapAssets.getWorldBitmap("temple_fake_wall");
                            if (fwTemple != null && !fwTemple.isRecycled()) {
                                dstR.set(mx, my, mx + mw, my + mh);
                                c.drawBitmap(fwTemple, null, dstR, bmpPaint);
                            }
                            float cxw = mx + mw * 0.5f;
                            p.setStyle(Paint.Style.STROKE);
                            p.setStrokeWidth(1.8f);
                            p.setColor(0xBBF59E0B);
                            c.drawLine(cxw - 4f, my + 12f, cxw + 4f, my + mh * 0.45f, p);
                            c.drawLine(cxw + 4f, my + mh * 0.45f, cxw - 3f, my + mh - 12f, p);
                            p.setStyle(Paint.Style.FILL);
                        } else if (m.mapId == 108) {
                            Bitmap fwRuins = mapAssets.getWorldBitmap("ruins_fake_wall");
                            if (fwRuins != null && !fwRuins.isRecycled()) {
                                dstR.set(mx, my, mx + mw, my + mh);
                                c.drawBitmap(fwRuins, null, dstR, bmpPaint);
                            }
                        } else
                        if (m.mapId == 106 || m.mapId == 107) {
                            boolean fwCrystal = (m.mapId == 107 && mx >= 1440 && mx <= 2980 && my >= 1040);
                            Bitmap fwMacro = mapAssets.getWorldBitmap(
                                    m.mapId == 106 ? "mist_core_macro"
                                    : (fwCrystal ? "spirit_crystal_core_macro" : "spirit_core_macro"));
                            if (fwMacro != null && !fwMacro.isRecycled()) {
                                drawMacroClip(c, fwMacro, mx, my, mw, mh);
                            } else if (tileWall != null && !tileWall.isRecycled()) {
                                dstR.set(mx, my, mx + mw, my + mh);
                                c.drawBitmap(tileWall, null, dstR, bmpPaint);
                            }
                            Bitmap wl = mapAssets.getWorldBitmap(m.mapId == 106 ? "mist_edge_wall_l" : "spirit_edge_wall_l");
                            Bitmap wr = mapAssets.getWorldBitmap(m.mapId == 106 ? "mist_edge_wall_r" : "spirit_edge_wall_r");
                            if (wl != null && !wl.isRecycled()) {
                                dstR.set(mx - 10f, my - 2f, mx + 14f, my + mh + 2f);
                                c.drawBitmap(wl, null, dstR, bmpPaint);
                            }
                            if (wr != null && !wr.isRecycled()) {
                                dstR.set(mx + mw - 14f, my - 2f, mx + mw + 10f, my + mh + 2f);
                                c.drawBitmap(wr, null, dstR, bmpPaint);
                            }
                            // Subtle glowing fissure crack so players can spot breakable wall organically
                            float cxw = mx + mw * 0.5f;
                            p.setStyle(Paint.Style.STROKE);
                            p.setStrokeWidth(2.0f);
                            p.setColor(fwCrystal ? 0xCC67E8F9 : 0xCCFDE68A);
                            c.drawLine(cxw - 5f, my + 12f, cxw + 4f, my + mh * 0.36f, p);
                            c.drawLine(cxw + 4f, my + mh * 0.36f, cxw - 4f, my + mh * 0.68f, p);
                            c.drawLine(cxw - 4f, my + mh * 0.68f, cxw + 3f, my + mh - 12f, p);
                            p.setStyle(Paint.Style.FILL);
                        } else if (tileWall != null && !tileWall.isRecycled()) {
                            dstR.set(mx, my, mx + mw, my + mh);
                            c.drawBitmap(tileWall, null, dstR, bmpPaint);
                            float cxw = mx + mw * 0.5f;
                            p.setColor(0xAAFDE047);
                            c.drawLine(cxw - 4f, my + 10f, cxw + 5f, my + mh * 0.5f, p);
                            c.drawLine(cxw + 5f, my + mh * 0.5f, cxw - 3f, my + mh - 10f, p);
                        }
                    } else if (mKind == 4) {
                        // MECH_MIST_BELL: Chuong Tinh Suong with sonic mist-clearing ring when active
                        if (mState > 0) {
                            float rad = 18f + ((now * 0.06f) % 46f);
                            int alpha = (int) Math.max(20, 170 - rad * 2.6f);
                            p.setStyle(Paint.Style.STROKE);
                            p.setStrokeWidth(2.2f);
                            p.setColor((alpha << 24) | 0x00BAE6FD);
                            c.drawCircle(mx, my - 30f, rad, p);
                            p.setStyle(Paint.Style.FILL);
                        }
                        Bitmap bellBmp = mapAssets.getWorldBitmap("mist_bell");
                        if (bellBmp != null && !bellBmp.isRecycled()) {
                            float swing = (mState > 0) ? (float) Math.sin(now * 0.012) * 3.5f : 0f;
                            dstR.set(mx - 28f + swing, my - 64f, mx + 28f + swing, my + 2f);
                            c.drawBitmap(bellBmp, null, dstR, bmpPaint);
                        } else {
                            p.setColor(mState > 0 ? 0xFFFDE047 : 0xFFB45309);
                            c.drawCircle(mx, my - 28f, 14f, p);
                        }
                    } else if (mKind == 5) {
                        // MECH_CRYSTAL_PRISM: Lang Kinh Pha Le with light refraction beam when active
                        if (mState > 0) {
                            p.setColor(0x557DD3FC);
                            c.drawCircle(mx, my - 30f, 34f, p);
                            p.setColor(0x88E0F2FE);
                            c.drawLine(mx, my - 32f, mx + 120f, my - 46f, p);
                            c.drawLine(mx, my - 32f, mx - 90f, my - 22f, p);
                        }
                        Bitmap prBmp = mapAssets.getWorldBitmap("spirit_crystal_prism");
                        if (prBmp != null && !prBmp.isRecycled()) {
                            dstR.set(mx - 24f, my - 60f, mx + 24f, my + 2f);
                            c.drawBitmap(prBmp, null, dstR, bmpPaint);
                        } else {
                            p.setColor(mState > 0 ? 0xFF7DD3FC : 0xFF38BDF8);
                            c.drawCircle(mx, my - 28f, 14f, p);
                        }
                    } else if (mKind == 6) {
                        // MECH_ELEVATOR_LEVER: 3-state HD carved stone + bronze gear + iron chain sprite
                        String lKey = (mState > 0) ? "ruins_lever_active" : ((my < 800) ? "ruins_lever_ready" : "ruins_lever_locked");
                        Bitmap lvBmp = mapAssets.getWorldBitmap(lKey);
                        p.setColor(0xFF4B443E);
                        p.setStrokeWidth(2.6f);
                        c.drawLine(mx + 14f, my - 10f, mx + 64f, my - 10f, p);
                        if (lvBmp != null && !lvBmp.isRecycled()) {
                            dstR.set(mx - 24f, my - 52f, mx + 24f, my + 4f);
                            c.drawBitmap(lvBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 7) {
                        // MECH_STATUE_ROTATE
                        Bitmap stBmp = mapAssets.getWorldBitmap(mState > 0 ? "ruins_statue_glow" : "ruins_statue_faceless");
                        if (mState > 0) {
                            p.setColor(0x55F59E0B);
                            c.drawCircle(mx, my - 38f, 34f, p);
                        }
                        if (stBmp != null && !stBmp.isRecycled()) {
                            dstR.set(mx - 32f, my - 88f, mx + 32f, my + 4f);
                            c.drawBitmap(stBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 8) {
                        // 3.5B6D2: MECH_TEMPLE_LANTERN (Thach Dang Linh Hon)
                        Bitmap lBmp = mapAssets.getWorldBitmap(mState > 0 ? "temple_lantern_on" : "temple_lantern_off");
                        if (mState > 0) {
                            p.setColor(0x552DD4BF);
                            c.drawCircle(mx, my - 34f, 32f, p);
                        }
                        if (lBmp != null && !lBmp.isRecycled()) {
                            dstR.set(mx - 22f, my - 64f, mx + 22f, my + 4f);
                            c.drawBitmap(lBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 9) {
                        // 3.5B6D2: MECH_TEMPLE_BELL (Chuong Tran Hon)
                        Bitmap bBmp = mapAssets.getWorldBitmap("temple_bell_frame");
                        if (mState > 0) {
                            p.setColor(0x55FBBF24);
                            c.drawCircle(mx, my - 46f, 44f, p);
                        }
                        if (bBmp != null && !bBmp.isRecycled()) {
                            dstR.set(mx - 38f, my - 92f, mx + 38f, my + 4f);
                            c.drawBitmap(bBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 10) {
                        // 3.5B6D2: MECH_TEMPLE_RUNE_DISC (Phap Tran Dia Cung)
                        Bitmap rBmp = mapAssets.getWorldBitmap(mState > 0 ? "temple_rune_disc_on" : "temple_rune_disc_off");
                        if (mState > 0) {
                            p.setColor(0x55EF4444);
                            c.drawCircle(mx, my - 12f, 28f, p);
                        }
                        if (rBmp != null && !rBmp.isRecycled()) {
                            dstR.set(mx - 28f, my - 26f, mx + 28f, my + 10f);
                            c.drawBitmap(rBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 11) {
                        // 3.5B6D3: MECH_CAVE_HIDDEN_LANTERN (Den da an ben phu dieu Soi Map 109 Zone E)
                        if (mState > 0) map109CaveLanternLit = true;
                        if (mState > 0) {
                            p.setColor(0x66F59E0B);
                            c.drawCircle(mx, my - 30f, 32f, p);
                        }
                        Bitmap hlBmp = mapAssets.getWorldBitmap(mState > 0 ? "cave_hidden_lantern_on" : "cave_hidden_lantern_off");
                        if (hlBmp != null && !hlBmp.isRecycled()) {
                            dstR.set(mx - 22f, my - 60f, mx + 22f, my + 4f);
                            c.drawBitmap(hlBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 12) {
                        // 3.5B6D3 Fix1: MECH_CAVE_CLUE_TABLET (Bia da co khac ↗ → ↘ sau thac nuoc Zone B)
                        float pulse = 0.88f + 0.12f * (float) Math.sin(now * 0.0045);
                        p.setColor(mState > 0 ? 0x5538BDF8 : 0x3838BDF8);
                        c.drawCircle(mx, my - 36f, 30f * pulse, p);
                        Bitmap tabBmp = mapAssets.getWorldBitmap("cave_clue_tablet");
                        if (tabBmp != null && !tabBmp.isRecycled()) {
                            dstR.set(mx - 28f, my - 72f, mx + 28f, my + 2f);
                            c.drawBitmap(tabBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 14) {
                        // 3.5B6E1: MECH_MOUNTAIN_WINCH (Two-way cable winch D <-> A)
                        boolean unlocked = (mState >= 1) || ((mountainStateMask & 2) != 0);
                        Bitmap wBmp = mapAssets.getWorldBitmap(unlocked ? "mountain_winch_active" : "mountain_winch_locked");
                        if (wBmp != null && !wBmp.isRecycled()) {
                            dstR.set(mx - 34f, my - 72f, mx + 34f, my + 2f);
                            c.drawBitmap(wBmp, null, dstR, bmpPaint);
                        }
                    } else if (mKind == 13) {
                        // 3.5B6D3: MECH_CAVE_MIRROR_DIAL (Tru Guong Thach Anh xoay 4 goc: 0=↑, 1=→, 2=↗, 3=↘)
                        int targetAng = (mx < 2900) ? 2 : ((mx < 3300) ? 1 : 3);
                        boolean matched = (mState == targetAng);
                        Bitmap mpBmp = mapAssets.getWorldBitmap(matched ? "cave_mirror_pedestal_on" : "cave_mirror_pedestal_off");
                        float bx0 = mx, by0 = my - 40f;
                        float dx = (mState == 0) ? 0f : (mState == 1 ? 120f : (mState == 2 ? 96f : 96f));
                        float dy = (mState == 0) ? -105f : (mState == 1 ? 0f : (mState == 2 ? -76f : 68f));
                        p.setStyle(Paint.Style.STROKE);
                        p.setStrokeWidth(matched ? 4.5f : 2.8f);
                        p.setColor(matched ? 0xCC4ADE80 : 0xAA38BDF8);
                        c.drawLine(bx0, by0, bx0 + dx, by0 + dy, p);
                        p.setStrokeWidth(1.5f);
                        p.setColor(0xEEFFFFFF);
                        c.drawLine(bx0, by0, bx0 + dx, by0 + dy, p);
                        p.setStyle(Paint.Style.FILL);
                        if (mpBmp != null && !mpBmp.isRecycled()) {
                            dstR.set(mx - 24f, my - 66f, mx + 24f, my + 4f);
                            c.drawBitmap(mpBmp, null, dstR, bmpPaint);
                        }
                        String[] sym = { "↑", "→", "↗", "↘" };
                        String badge = sym[Math.max(0, Math.min(3, mState))] + (matched ? " ✓" : "");
                        p.setColor(0xDD0F172A);
                        c.drawRoundRect(mx - 15f, my - 82f, mx + 15f, my - 68f, 4f, 4f, p);
                        p.setColor(matched ? 0xFF4ADE80 : 0xFFFDE68A);
                        p.setTextAlign(Paint.Align.CENTER);
                        p.setTextSize(8.4f);
                        c.drawText(badge, mx, my - 72f, p);
                    } else if (mKind == 15) {
                        // 3.5B6F Fix2: MECH_SPIRIT_SEAL_PILLAR (Map 107 Ho Tinh Linh West/East Pillars)
                        // Raised silhouette & upper spirit crest so pillars stay clearly readable above Thuy Ve Co
                        boolean lit = (mState >= 2);
                        Bitmap pilBmp = mapAssets.getWorldBitmap(lit ? "spirit_seal_pillar_lit" : "spirit_seal_pillar");
                        if (pilBmp == null || pilBmp.isRecycled()) {
                            pilBmp = mapAssets.getWorldBitmap("spirit_seal_pillar");
                        }
                        float pulse = 0.86f + 0.14f * (float) Math.sin(now * 0.0055 + mx * 0.01);
                        if (lit) {
                            p.setColor(0x402DD4BF);
                            c.drawCircle(mx, my - 108f, 30f * pulse, p);
                        } else {
                            p.setColor(0x2A38BDF8);
                            c.drawCircle(mx, my - 116f, 18f * pulse, p);
                        }
                        if (pilBmp != null && !pilBmp.isRecycled()) {
                            dstR.set(mx - 31f, my - 156f, mx + 31f, my + 2f);
                            c.drawBitmap(pilBmp, null, dstR, bmpPaint);
                        }
                        // Crisp overhead spirit lantern cue (above mob & HP bar; never covers Hero face or HUD)
                        float bob = (float) Math.sin(now * 0.0048 + mx * 0.013) * 2.2f;
                        Bitmap sealIcon = mapAssets.getWorldBitmap("spirit_crystal_prism");
                        if (sealIcon != null && !sealIcon.isRecycled()) {
                            float iy = my - 136f + bob;
                            bmpPaint.setAlpha(lit ? 245 : 185);
                            dstR.set(mx - 9f, iy - 11f, mx + 9f, iy + 11f);
                            c.drawBitmap(sealIcon, null, dstR, bmpPaint);
                            bmpPaint.setAlpha(255);
                        }
                    } else if (mKind == 16) {
                        // 3.5B6F Fix1: MECH_SPIRIT_SEAL_ALTAR (0=dormant, 1=ready to claim, 2=claimed/purified)
                        boolean ready = (mState == 1);
                        boolean done = (mState >= 2);
                        String altarKey = done ? "spirit_ritual_altar_done"
                                : (ready ? "spirit_ritual_altar_ready" : "spirit_ritual_altar");
                        Bitmap altBmp = mapAssets.getWorldBitmap(altarKey);
                        if (altBmp == null || altBmp.isRecycled()) {
                            altBmp = mapAssets.getWorldBitmap("spirit_ritual_altar");
                        }
                        if (ready) {
                            float pulse = 0.85f + 0.15f * (float) Math.sin(now * 0.006);
                            p.setColor(0x4567E8F9);
                            c.drawCircle(mx, my - 52f, 34f * pulse, p);
                        }
                        if (altBmp != null && !altBmp.isRecycled()) {
                            if (ready) {
                                float bob = (float) Math.sin(now * 0.0045) * 2.0f;
                                dstR.set(mx - 74f, my - 88f + bob, mx + 74f, my + 2f);
                            } else {
                                dstR.set(mx - 74f, my - 50f, mx + 74f, my + 2f);
                            }
                            c.drawBitmap(altBmp, null, dstR, bmpPaint);
                        }
                    }
                }
            }
        }

        if (m.mapId == 111) {
            // Broken Torii at Zone A Foothill
            Bitmap torii = mapAssets.getWorldBitmap("mountain_torii_broken");
            if (torii != null && !torii.isRecycled() && 320 >= minX - 80 && 320 <= maxX + 80) {
                dstR.set(250f, 1220f - 118f, 390f, 1222f);
                c.drawBitmap(torii, null, dstR, bmpPaint);
            }
            // Wind flags (teaching wind direction in Zone A & telegraphing gusts on Zone C bridge)
            boolean windy = ((mountainStateMask & 4) != 0) || ((mountainStateMask & 8) != 0);
            Bitmap flagBmp = mapAssets.getWorldBitmap(windy ? "mountain_flag_blow" : "mountain_flag_calm");
            if (flagBmp != null && !flagBmp.isRecycled()) {
                int[][] flagPos = {{580, 1220}, {2640, 980}, {3080, 980}, {3580, 980}, {4180, 900}};
                for (int[] fp : flagPos) {
                    if (fp[0] < minX - 40 || fp[0] > maxX + 40) continue;
                    dstR.set(fp[0] - 24f, fp[1] - 66f, fp[0] + 24f, fp[1] + 2f);
                    c.drawBitmap(flagBmp, null, dstR, bmpPaint);
                }
            }
            // Shelter boulders on Zone C bridge (exact visual alignment with isBehindMountainShelter)
            Bitmap shelterBmp = mapAssets.getWorldBitmap("mountain_shelter_rock");
            if (shelterBmp != null && !shelterBmp.isRecycled()) {
                int[] shelterX = {2785, 3245, 3725};
                for (int sx : shelterX) {
                    if (sx < minX - 60 || sx > maxX + 60) continue;
                    dstR.set(sx - 38f, 980f - 54f, sx + 38f, 982f);
                    c.drawBitmap(shelterBmp, null, dstR, bmpPaint);
                }
            }
        }
        for (int i = 0; i < m.shrines.size(); i++) {
            ShrineVisual sh = m.shrines.get(i);
            if (sh.x < minX || sh.x > maxX || sh.y < minY || sh.y > maxY) continue;
            if (m.mapId == 112) {
                Bitmap shBmp = mapAssets.getWorldBitmap(domainShrineActive ? "domain_shrine_active" : "domain_shrine_idle");
                if (shBmp != null && !shBmp.isRecycled()) {
                    dstR.set(sh.x - 48f, sh.y - 96f, sh.x + 48f, sh.y + 4f);
                    c.drawBitmap(shBmp, null, dstR, bmpPaint);
                    continue;
                }
            }
            if (m.mapId == 111) {
                Bitmap shBmp = mapAssets.getWorldBitmap("mountain_shrine_active");
                if (shBmp != null && !shBmp.isRecycled()) {
                    dstR.set(sh.x - 32f, sh.y - 68f, sh.x + 32f, sh.y + 4f);
                    c.drawBitmap(shBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 110) {
                boolean shrineActive = (caveStateMask & 16) != 0;
                Bitmap shBmp = mapAssets.getWorldBitmap(shrineActive ? "cave_shrine_active" : "cave_shrine_idle");
                if (shBmp != null && !shBmp.isRecycled()) {
                    if (shrineActive) {
                        float bob = (float) Math.sin(now * 0.004 + i) * 1.4f;
                        p.setColor(0x4438BDF8);
                        c.drawCircle(sh.x, sh.y - 30f, 26f + bob, p);
                    }
                    dstR.set(sh.x - 30f, sh.y - 66f, sh.x + 30f, sh.y + 4f);
                    c.drawBitmap(shBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 109) {
                Bitmap shBmp = mapAssets.getWorldBitmap("temple_shrine_active");
                if (shBmp == null || shBmp.isRecycled()) shBmp = mapAssets.getWorldBitmap("temple_shrine_idle");
                if (shBmp != null && !shBmp.isRecycled()) {
                    float bob = (float) Math.sin(now * 0.004 + i) * 1.4f;
                    p.setColor(0x44EF4444);
                    c.drawCircle(sh.x, sh.y - 30f, 26f + bob, p);
                    dstR.set(sh.x - 32f, sh.y - 68f, sh.x + 32f, sh.y + 4f);
                    c.drawBitmap(shBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 108) {
                Bitmap shBmp = mapAssets.getWorldBitmap("ruins_shrine_active");
                if (shBmp != null && !shBmp.isRecycled()) {
                    float bob = (float) Math.sin(now * 0.004 + i) * 1.5f;
                    dstR.set(sh.x - 28f, sh.y - 62f + bob * 0.2f, sh.x + 28f, sh.y + 4f);
                    c.drawBitmap(shBmp, null, dstR, bmpPaint);
                }
            } else {
                p.setColor(0x384ADE80);
                c.drawCircle(sh.x, sh.y - 24f, 24f, p);
                if (statueBmp != null && !statueBmp.isRecycled()) {
                    dstR.set(sh.x - 22f, sh.y - 54f, sh.x + 22f, sh.y + 2f);
                    c.drawBitmap(statueBmp, null, dstR, bmpPaint);
                }
            }
        }
        if (m.mapId == 108) {
            Bitmap discBmp = mapAssets.getWorldBitmap("ruins_discovery_marker");
            for (int i = 0; i < m.discoveries.size(); i++) {
                DiscoveryVisual dv = m.discoveries.get(i);
                if (dv.x < minX || dv.x > maxX || dv.y < minY || dv.y > maxY) continue;
                boolean done = completedDiscoveries != null && completedDiscoveries.contains(dv.id);
                if (discBmp != null && !discBmp.isRecycled()) {
                    bmpPaint.setAlpha(done ? 150 : 255);
                    dstR.set(dv.x - 22f, dv.y - 48f, dv.x + 22f, dv.y + 2f);
                    c.drawBitmap(discBmp, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
        }
        for (int i = 0; i < m.chests.size(); i++) {
            ChestVisual ch = m.chests.get(i);
            if (ch.x < minX || ch.x > maxX || ch.y < minY || ch.y > maxY) continue;
            boolean opened = openedChests != null && openedChests.contains(ch.id);
            String key;
            if (m.mapId == 112) {
                key = opened ? "domain_chest_open" : "domain_chest_closed";
            } else if (m.mapId == 111) {
                key = opened ? "mountain_chest_open" : "mountain_chest_closed";
            } else if (m.mapId == 110 && ch.id == 8401) {
                boolean wardenDead = (caveStateMask & 2) != 0;
                key = opened ? "cave_blood_chest_open" : (wardenDead ? "cave_blood_chest_closed" : "cave_blood_chest_locked");
            } else {
                key = ch.rare ? (opened ? "cave_chest_rare_open" : "cave_chest_rare_closed")
                              : (opened ? "chest_normal_open" : "chest_normal_closed");
            }
            Bitmap cb = mapAssets.getWorldBitmap(key);
            if (cb != null && !cb.isRecycled()) {
                dstR.set(ch.x - 18f, ch.y - 32f, ch.x + 18f, ch.y + 2f);
                c.drawBitmap(cb, null, dstR, bmpPaint);
            }
        }
        if (m.mapId == 112) {
            // Stateful Zone D Arena Pillars (2440, 820) & (3280, 820) + Arena Gate (2210, 820)
            Bitmap pil = mapAssets.getWorldBitmap(wolfGodPillarCracked ? "domain_pillar_cracked" : "domain_pillar_intact");
            if (pil != null && !pil.isRecycled()) {
                float ph = wolfGodPillarCracked ? 104f : 156f;
                float[] pxs = { 2440f, 3280f };
                for (float px0 : pxs) {
                    if (px0 + 60f >= minX && px0 - 60f <= maxX) {
                        dstR.set(px0 - 44f, 820f - ph, px0 + 44f, 822f);
                        c.drawBitmap(pil, null, dstR, bmpPaint);
                    }
                }
            }
            if (wolfGodArenaActive && !wolfGodDefeated && 2260f >= minX && 2160f <= maxX) {
                Bitmap gb = mapAssets.getWorldBitmap("domain_arena_gate");
                if (gb != null && !gb.isRecycled()) {
                    dstR.set(2210f - 54f, 820f - 148f, 2210f + 54f, 822f);
                    c.drawBitmap(gb, null, dstR, bmpPaint);
                }
            }
        }
        for (int i = 0; i < m.portals.size(); i++) {
            PortalVisual pt = m.portals.get(i);
            if (pt.x < minX || pt.x > maxX || pt.y < minY || pt.y > maxY) continue;
            boolean effLocked = pt.locked;
            if ("p104_to_105".equals(pt.id) && map105Unlocked) effLocked = false;
            if (("p105_shortcut_104".equals(pt.id) || "p105_to_104_shortcut".equals(pt.id)) && spiderQueenDefeated) effLocked = false;
            if (m.mapId == 105) {
                Bitmap gate = effLocked ? doorBmp : mapAssets.getWorldBitmap("portal_rift");
                if (gate == null || gate.isRecycled()) gate = doorBmp;
                if (gate != null && !gate.isRecycled()) {
                    float half = 38f;
                    float height = 2f * half * gate.getHeight() / gate.getWidth();
                    dstR.set(pt.x - half, pt.y + 3f - height, pt.x + half, pt.y + 3f);
                    c.drawBitmap(gate, null, dstR, bmpPaint);
                }
            } else if ("p104_to_105".equals(pt.id) && doorBmp != null && !doorBmp.isRecycled()) {
                dstR.set(pt.x - 36f, pt.y - 84f, pt.x + 36f, pt.y + 4f);
                c.drawBitmap(doorBmp, null, dstR, bmpPaint);
                for (int s = 0; s < 3; s++) {
                    p.setColor(s < cocoonsBroken ? 0xFF4ADE80 : 0xFF6B21A8);
                    c.drawCircle(pt.x - 14f + s * 14f, pt.y - 70f, 4f, p);
                }
            } else if (m.mapId == 108) {
                String pKey = "p108_from_105".equals(pt.id) ? "ruins_portal_105"
                        : ("p108_from_107".equals(pt.id) ? "ruins_portal_107" : "ruins_portal_109_seal");
                Bitmap pBmp = mapAssets.getWorldBitmap(pKey);
                if (pBmp != null && !pBmp.isRecycled()) {
                    float pw = "p108_to_109".equals(pt.id) ? 132f : 108f;
                    float ph = "p108_to_109".equals(pt.id) ? 132f : 108f;
                    int pulseA = (int) (228 + 27 * Math.sin(now * 0.004 + i));
                    bmpPaint.setAlpha(pulseA);
                    dstR.set(pt.x - pw * 0.5f, pt.y - ph, pt.x + pw * 0.5f, pt.y + 4f);
                    c.drawBitmap(pBmp, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            } else if (m.mapId == 110) {
                Bitmap pBmp = mapAssets.getWorldBitmap("cave_stone_door_open");
                if (pBmp != null && !pBmp.isRecycled()) {
                    dstR.set(pt.x - 56f, pt.y - 118f, pt.x + 56f, pt.y + 4f);
                    c.drawBitmap(pBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 112) {
                Bitmap pb = mapAssets.getWorldBitmap("domain_portal_111_return");
                if (pb != null && !pb.isRecycled()) {
                    dstR.set(pt.x - 66f, pt.y - 134f, pt.x + 66f, pt.y + 4f);
                    c.drawBitmap(pb, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 111) {
                String pKey = "p111_to_112".equals(pt.id) ? (canEnterMap112 ? "mountain_portal_112_open" : "mountain_portal_112_locked") : "temple_portal_111_open";
                Bitmap pBmp = mapAssets.getWorldBitmap(pKey);
                if (pBmp != null && !pBmp.isRecycled()) {
                    float pw = "p111_to_112".equals(pt.id) ? 136f : 116f;
                    float ph = "p111_to_112".equals(pt.id) ? 142f : 122f;
                    dstR.set(pt.x - pw * 0.5f, pt.y - ph, pt.x + pw * 0.5f, pt.y + 4f);
                    c.drawBitmap(pBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 109) {
                boolean all3Seals = ((templeSealMask & 7) == 7);
                String pKey = "p109_from_108".equals(pt.id) ? "temple_portal_108"
                        : ("p109_to_110".equals(pt.id) ? (map109CaveLanternLit ? "cave_stone_door_open" : "temple_portal_110_locked")
                        : (all3Seals ? "temple_portal_111_open" : "temple_portal_111_locked"));
                Bitmap pBmp = mapAssets.getWorldBitmap(pKey);
                if (pBmp != null && !pBmp.isRecycled()) {
                    float pw = 128f, ph = 132f;
                    int pulseA = effLocked ? 215 : (int) (228 + 27 * Math.sin(now * 0.004 + i));
                    bmpPaint.setAlpha(pulseA);
                    dstR.set(pt.x - pw * 0.5f, pt.y - ph, pt.x + pw * 0.5f, pt.y + 4f);
                    c.drawBitmap(pBmp, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            } else {
                p.setColor(effLocked ? 0x6694A3B8 : 0x88C084FC);
                c.drawCircle(pt.x, pt.y - 26f, 20f, p);
            }
        }
        // 3.5B6D2 Fix1: Standalone individually-culled Map 109 architectural setpieces (NEVER coupled to portal i == 0!)
        if (m.mapId == 109) {
            // Zone A Torii Gate (x=460)
            if (540 >= minX && 380 <= maxX && 1124 >= minY && 940 <= maxY) {
                Bitmap torii = mapAssets.getWorldBitmap("temple_torii");
                if (torii != null && !torii.isRecycled()) {
                    dstR.set(390f, 960f, 530f, 1124f);
                    c.drawBitmap(torii, null, dstR, bmpPaint);
                }
            }
            // Zone C Shoji paper corridor wall (x=2480..2760, auto-fades when Hero enters corridor)
            if (2780 >= minX && 2460 <= maxX && 1124 >= minY && 920 <= maxY) {
                Bitmap shoji = mapAssets.getWorldBitmap("temple_shoji_wall");
                if (shoji != null && !shoji.isRecycled()) {
                    boolean inCorridor = (playerWorldX >= 2240f && playerWorldX <= 3440f && playerWorldY >= 880f && playerWorldY <= 1160f);
                    bmpPaint.setAlpha(inCorridor ? 78 : 228);
                    dstR.set(2480f, 940f, 2760f, 1124f);
                    c.drawBitmap(shoji, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
            // Zone F Three-Seal Pedestals (An Doc / An Linh / An Huyet) at x=5380, 5600, 5820
            String[] pedKeys = { "temple_pedestal_poison", "temple_pedestal_spirit", "temple_pedestal_blood" };
            float[] pedX = { 5380f, 5600f, 5820f };
            int[] pedGlow = { 0x664ADE80, 0x6638BDF8, 0x66E11D48 };
            for (int k = 0; k < 3; k++) {
                float px0 = pedX[k];
                if (px0 + 42f < minX || px0 - 42f > maxX || 1124 < minY || 1000 > maxY) continue;
                boolean lit = (k == 0 && (templeSealMask & 1) != 0)
                           || (k == 1 && (templeSealMask & 2) != 0)
                           || (k == 2 && (templeSealMask & 4) != 0);
                if (lit) {
                    p.setColor(pedGlow[k]);
                    c.drawCircle(px0, 1068f, 36f, p);
                }
                Bitmap ped = mapAssets.getWorldBitmap(lit ? pedKeys[k] : "temple_pedestal_empty");
                if (ped == null || ped.isRecycled()) ped = mapAssets.getWorldBitmap(pedKeys[k]);
                if (ped != null && !ped.isRecycled()) {
                    bmpPaint.setAlpha(lit ? 255 : 195);
                    dstR.set(px0 - 28f, 1020f, px0 + 28f, 1124f);
                    c.drawBitmap(ped, null, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
            // Zone F->G Boss Arena Gate at x=6250 (exact match with C++ dynamic solid x=6234..6274)
            if (6340 >= minX && 6160 <= maxX && 1128 >= minY && 900 <= maxY) {
                Bitmap gate = mapAssets.getWorldBitmap(templeBossGateOpen ? "temple_boss_gate_open" : "temple_boss_gate_closed");
                if (gate != null && !gate.isRecycled()) {
                    if (!templeBossGateOpen) {
                        p.setColor(0x55DC2626);
                        c.drawCircle(6254f, 1028f, 52f, p);
                    }
                    dstR.set(6196f, 926f, 6312f, 1124f);
                    c.drawBitmap(gate, null, dstR, bmpPaint);
                }
            }
        }
        // 3.5B6D3: Map 110 architectural setpieces (Zone B Waterfall, Zone C Reflective Mirror Water, Zone D Vault Gate)
        if (m.mapId == 110) {
            // Zone B Quartz Well Waterfall curtain behind alcove (x=2180..2360, y=540..920)
            if (2380 >= minX && 2160 <= maxX && 940 >= minY && 520 <= maxY) {
                Bitmap wfSheet = mapAssets.getWorldBitmap("spirit_waterfall_sheet");
                if (wfSheet != null && !wfSheet.isRecycled()) {
                    int wfFrame = (int) ((now / 95L) % 6L);
                    int fw = wfSheet.getWidth() / 6;
                    srcR.set(wfFrame * fw, 0, (wfFrame + 1) * fw, wfSheet.getHeight());
                    bmpPaint.setAlpha(115);
                    dstR.set(2175f, 540f, 2365f, 924f);
                    c.drawBitmap(wfSheet, srcR, dstR, bmpPaint);
                    bmpPaint.setAlpha(255);
                }
            }
            // 3.5B6D3 Fix1: Zone C Mirror Lake glowing ripples around submerged mirror pedestal piers (no flat blue rect!)
            if (3780 >= minX && 2520 <= maxX && 1240 >= minY && 1055 <= maxY) {
                p.setStyle(Paint.Style.STROKE);
                float[] pedXs = { 2760f, 3120f, 3480f };
                for (int pi = 0; pi < pedXs.length; pi++) {
                    float px = pedXs[pi];
                    if (px + 90f < minX || px - 90f > maxX) continue;
                    for (int ring = 0; ring < 2; ring++) {
                        float phase = ((now * 0.00055f + pi * 0.31f + ring * 0.5f) % 1.0f);
                        float radX = 24f + phase * 46f;
                        float radY = 5.5f + phase * 10.5f;
                        int alpha = (int) ((1.0f - phase) * 130f);
                        p.setStrokeWidth(1.6f);
                        p.setColor((alpha << 24) | 0x67E8F9);
                        dstR.set(px - radX, 1092f - radY, px + radX, 1092f + radY);
                        c.drawOval(dstR, p);
                    }
                }
                // Soft shimmering reflected caustic arcs across the open Mirror Lake water
                for (int r = 0; r < 7; r++) {
                    float rx = 2590f + r * 170f + (float) Math.sin(now * 0.0018 + r * 1.4) * 16f;
                    float ry = 1108f + (r % 3) * 18f;
                    if (rx + 70f < minX || rx - 70f > maxX) continue;
                    int ca = 48 + (int) (26f * Math.sin(now * 0.0025 + r));
                    p.setStrokeWidth(1.4f);
                    p.setColor((ca << 24) | 0xA5F3FC);
                    dstR.set(rx - 34f, ry - 4.5f, rx + 34f, ry + 4.5f);
                    c.drawOval(dstR, p);
                }
                p.setStyle(Paint.Style.FILL);
            }
            // Zone C->D Vault Gate at x=3860 (exact match with C++ dynamic solid x=3840..3882)
            if (3950 >= minX && 3770 <= maxX && 1070 >= minY && 840 <= maxY) {
                boolean gateOpen = (caveStateMask & 1) != 0;
                Bitmap gate = mapAssets.getWorldBitmap(gateOpen ? "cave_stone_door_open" : "cave_stone_door_closed");
                if (gate != null && !gate.isRecycled()) {
                    dstR.set(3804f, 886f, 3918f, 1064f);
                    c.drawBitmap(gate, null, dstR, bmpPaint);
                }
                if (!gateOpen) {
                    Bitmap chains = mapAssets.getWorldBitmap("cave_vault_chains_locked");
                    if (chains != null && !chains.isRecycled()) {
                        dstR.set(3800f, 892f, 3922f, 1062f);
                        c.drawBitmap(chains, null, dstR, bmpPaint);
                    }
                }
            }
        }
        if (m.mapId == 105 && altarBmp != null && !altarBmp.isRecycled()) {
            dstR.set(1740f, 558f, 1824f, 642f);
            c.drawBitmap(altarBmp, null, dstR, bmpPaint);
        }
    }

    /**
     * Foreground pass drawn AFTER Hero & entities in world space:
     * - Map 106: Near Mist around ground/feet that parts around Hero & Dash, plus subtle secret mist cues.
     * - Map 107: Translucent animated walk-through Waterfall Curtain over Hero + mist spray & petals.
     */
    public void renderMultiLayerForeground(Canvas c, WorldMapData m, MapAssetManager mapAssets,
                                           int camX, int camY, int viewW, int viewH,
                                           int heroX, int heroY, boolean heroDashing, long now,
                                           int[] dynData, int dynCount) {
        if (m == null || (m.mapId != 106 && m.mapId != 107)) return;
        int minX = camX - 96, maxX = camX + viewW + 96;
        int minY = camY - 96, maxY = camY + viewH + 96;

        if (m.mapId == 106) {
            // Layer 3: Near Mist using organic mist_cloud_tex that parts smoothly when Hero walks or Dashes
            Bitmap mistCloud = mapAssets.getWorldBitmap("mist_cloud_tex");
            if (mistCloud != null && !mistCloud.isRecycled()) {
                float clearR = heroDashing ? 124f : 76f;
                for (int i = 0; i < 12; i++) {
                    float wx = ((i * 510f - now * (0.014f + (i % 3) * 0.004f)) % Math.max(1200f, (float) m.width));
                    if (wx < 0f) wx += m.width;
                    float wy = 310f + (i % 4) * 290f + (float) Math.sin(now * 0.0018 + i) * 10f;
                    if (wx + 150f < minX || wx - 150f > maxX || wy + 46f < minY || wy - 46f > maxY) continue;
                    float dx = wx - heroX, dy = wy - heroY;
                    float dist = (float) Math.sqrt(dx * dx + dy * dy);
                    float alphaScale = (dist < clearR) ? Math.max(0.12f, (dist / clearR) * 0.65f) : 1.0f;
                    float pushX = (dist < clearR && dist > 1f) ? (dx / dist) * (clearR - dist) * 0.35f : 0f;
                    bmpPaint.setAlpha((int) (88 * alphaScale));
                    dstR.set(wx + pushX - 135f, wy - 36f, wx + pushX + 135f, wy + 36f);
                    c.drawBitmap(mistCloud, null, dstR, bmpPaint);
                }
                bmpPaint.setAlpha(255);
            }
            return;
        }

        if (m.mapId == 107 && dynData != null && dynCount >= 3) {
            int idx = 0;
            int nPlat = dynData[idx++];
            idx += nPlat * 6;
            if (idx < dynCount) {
                int nHaz = dynData[idx++];
                Bitmap wfSheet = mapAssets.getWorldBitmap("spirit_waterfall_sheet");
                int wfFrame = (int) ((now / 95L) % 6L);
                for (int i = 0; i < nHaz && idx + 5 < dynCount; i++) {
                    int hx = dynData[idx++], hy = dynData[idx++], hw = dynData[idx++], hh = dynData[idx++];
                    int hKind = dynData[idx++], hState = dynData[idx++];
                    if (hKind != 8 || hState == 3) continue;
                    if (hx + hw < minX || hx > maxX || hy + hh < minY || hy > maxY) continue;
                    if (wfSheet != null && !wfSheet.isRecycled()) {
                        int fw = wfSheet.getWidth() / 6;
                        srcR.set(wfFrame * fw, 0, (wfFrame + 1) * fw, wfSheet.getHeight());
                        dstR.set(hx, hy, hx + hw, hy + hh);
                        bmpPaint.setAlpha(155); // Translucent so Hero stays clearly visible walking through!
                        c.drawBitmap(wfSheet, srcR, dstR, bmpPaint);
                        bmpPaint.setAlpha(255);
                    } else {
                        p.setColor(0x70BAE6FD);
                        c.drawRect(hx, hy, hx + hw, hy + hh, p);
                    }
                    // Base mist spray & droplets
                    for (int d = 0; d < 4; d++) {
                        float sx = hx + (d + 0.5f) * (hw / 4f) + (float) Math.sin(now * 0.008 + d) * 6f;
                        float sy = hy + hh - 6f - ((now * 0.04f + d * 9f) % 16f);
                        p.setColor(0x99E0F2FE);
                        c.drawCircle(sx, sy, 2.5f, p);
                    }
                }
            }
        }
    }

    private void drawMacroClip(Canvas c, Bitmap macro, int rx, int ry, int rw, int rh) {
        drawMacroClip(c, macro, rx, ry, rw, rh, false);
    }

    private void drawMacroClip(Canvas c, Bitmap macro, int rx, int ry, int rw, int rh, boolean mirror) {
        drawMacroClip(c, macro, rx, ry, rw, rh, mirror, false);
    }

    private void drawMacroClip(Canvas c, Bitmap macro, int rx, int ry, int rw, int rh, boolean mirror, boolean seamSeal) {
        if (macro == null || macro.isRecycled() || rw <= 0 || rh <= 0) return;
        int mw = macro.getWidth();
        int mh = macro.getHeight();
        if (mw <= 0 || mh <= 0) return;
        int y = ry;
        int yEnd = ry + rh;
        while (y < yEnd) {
            int sy = ((y % mh) + mh) % mh;
            int stepY = Math.min(yEnd - y, mh - sy);
            int x = rx;
            int xEnd = rx + rw;
            while (x < xEnd) {
                int sx = ((x % mw) + mw) % mw;
                int stepX = Math.min(xEnd - x, mw - sx);
                boolean flipX = mirror && (((x - sx) / mw) & 1) != 0;
                boolean flipY = mirror && (((y - sy) / mh) & 1) != 0;
                if (flipX || flipY) {
                    if (flipX) sx = mw - sx - stepX;
                    if (flipY) sy = mh - sy - stepY;
                    c.save();
                    c.scale(flipX ? -1f : 1f, flipY ? -1f : 1f, x + stepX * .5f, y + stepY * .5f);
                }
                srcR.set(sx, sy, sx + stepX, sy + stepY);
                float padX = (seamSeal && (x + stepX) < xEnd) ? 0.5f : 0f;
                float padY = (seamSeal && (y + stepY) < yEnd) ? 0.5f : 0f;
                dstR.set(x, y, x + stepX + padX, y + stepY + padY);
                c.drawBitmap(macro, srcR, dstR, bmpPaint);
                if (flipX || flipY) c.restore();
                x += stepX;
            }
            y += stepY;
        }
    }

    private void drawOrganicMacroTerrain(Canvas c, WorldMapData m, int minX, int maxX, int minY, int maxY,
                                         MapAssetManager mapAssets, Bitmap edgeDecors) {
        Bitmap mainMacro = mapAssets.getWorldBitmap(m.mapId == 112 ? (mapAssets.getWorldBitmap("domain_earth_fill") != null ? "domain_earth_fill" : "temple_earth_fill") : (m.mapId == 105 || m.mapId == 110) ? "cave_earth_fill" : (m.mapId == 109 ? "temple_earth_fill" : (m.mapId == 108 ? "ruins_earth_fill" : (m.mapId == 106 ? "mist_core_macro" : "spirit_core_macro"))));
        Bitmap crysMacro = (m.mapId == 107) ? mapAssets.getWorldBitmap("spirit_crystal_core_macro") : null;
        Bitmap topTrim = mapAssets.getWorldBitmap(m.mapId == 107 ? "spirit_edge_top" : "mist_edge_top");
        Bitmap crysCeil = (m.mapId == 107) ? mapAssets.getWorldBitmap("spirit_crystal_edge_ceil") : null;
        Bitmap wallL = mapAssets.getWorldBitmap(m.mapId == 107 ? "spirit_edge_wall_l" : "mist_edge_wall_l");
        Bitmap wallR = mapAssets.getWorldBitmap(m.mapId == 107 ? "spirit_edge_wall_r" : "mist_edge_wall_r");

        // Pass 1: Continuous world-coordinate 512x512 macro rock core (zero 64x64 grid repetition)
        for (int i = 0; i < m.solids.size(); i++) {
            SolidVisual sv = m.solids.get(i);
            if (sv.x + sv.w < minX || sv.x > maxX || sv.y + sv.h < minY || sv.y > maxY) continue;
            int vx0 = Math.max(sv.x, minX);
            int vx1 = Math.min(sv.x + sv.w, maxX);
            int vy0 = Math.max(sv.y, minY);
            int vy1 = Math.min(sv.y + sv.h, maxY);
            if (vx1 <= vx0 || vy1 <= vy0) continue;
            boolean inCrystal = (m.mapId == 107) && (sv.kind == 2 || (sv.x + sv.w >= 1440 && sv.x <= 2980 && sv.y + sv.h >= 1040));
            Bitmap useMacro = (inCrystal && crysMacro != null && !crysMacro.isRecycled()) ? crysMacro : mainMacro;
            if (m.mapId == 110 && sv.y >= 1040 && vx1 > 2540 && vx0 < 3760) {
                // 3.5B6D3 Fix1: Carve open Zone C Mirror Lake basin (x=2540..3760) without changing C++ collider!
                if (vx0 < 2540) {
                    drawMacroClip(c, useMacro, vx0, vy0, 2540 - vx0, vy1 - vy0, false);
                }
                if (vx1 > 3760) {
                    drawMacroClip(c, useMacro, 3760, vy0, vx1 - 3760, vy1 - vy0, false);
                }
                int lx0 = Math.max(vx0, 2540);
                int lx1 = Math.min(vx1, 3760);
                if (lx1 > lx0) {
                    // Draw genuine reflective Mirror Lake water from Zone C panorama (clean bottom water band 64%..94%)
                    Bitmap lakeBg = mapAssets.getWorldBitmap("bg_cave_zone_c_mirror_lake");
                    if (lakeBg != null && !lakeBg.isRecycled()) {
                        int bw = lakeBg.getWidth();
                        int bh = lakeBg.getHeight();
                        int sy0 = (int) (bh * 0.64f);
                        int sy1 = (int) (bh * 0.94f);
                        int lakeSpan = 1220;
                        float u0 = Math.max(0f, Math.min(1f, (lx0 - 2540f) / (float) lakeSpan));
                        float u1 = Math.max(0f, Math.min(1f, (lx1 - 2540f) / (float) lakeSpan));
                        // Use central 86% horizontally to avoid panorama corner artifacts while showing reflected columns
                        int sx0 = (int) (bw * (0.04f + u0 * 0.84f));
                        int sx1 = Math.max(sx0 + 1, (int) (bw * (0.04f + u1 * 0.84f)));
                        srcR.set(sx0, sy0, sx1, sy1);
                        dstR.set(lx0, sv.y + 14f, lx1, Math.min(vy1, sv.y + 240f));
                        c.drawBitmap(lakeBg, srcR, dstR, bmpPaint);
                    } else {
                        p.setColor(0xFF0A2438);
                        c.drawRect(lx0, sv.y + 14f, lx1, vy1, p);
                    }
                    // Submerged dark depth fade toward bottom edge of lake
                    p.setColor(0x55061524);
                    c.drawRect(lx0, Math.max(vy0, sv.y + 135), lx1, vy1, p);
                    // Submerged carved stone piers under the 3 Mirror Pedestals (x=2760, 3120, 3480)
                    int[] pierXs = { 2760, 3120, 3480 };
                    for (int pi = 0; pi < pierXs.length; pi++) {
                        int px0 = Math.max(lx0, pierXs[pi] - 26);
                        int px1 = Math.min(lx1, pierXs[pi] + 26);
                        if (px1 > px0) {
                            drawMacroClip(c, useMacro, px0, sv.y + 12, px1 - px0, Math.min(vy1, sv.y + 92) - (sv.y + 12), false);
                            p.setColor(0x550A2E42);
                            c.drawRect(px0, sv.y + 44, px1, Math.min(vy1, sv.y + 94), p);
                        }
                    }
                    // Irregular organic rocky shorelines on left (2540) and right (3760) lake banks
                    if (wallR != null && !wallR.isRecycled() && lx0 <= 2585) {
                        dstR.set(2524f, sv.y + 6f, 2576f, Math.min(vy1, sv.y + 150f));
                        c.drawBitmap(wallR, null, dstR, bmpPaint);
                    }
                    if (wallL != null && !wallL.isRecycled() && lx1 >= 3715) {
                        dstR.set(3724f, sv.y + 6f, 3776f, Math.min(vy1, sv.y + 150f));
                        c.drawBitmap(wallL, null, dstR, bmpPaint);
                    }
                }
            } else if (!isMap111BridgeSegment(m.mapId, sv)) {
                drawMacroClip(c, useMacro, vx0, vy0, vx1 - vx0, vy1 - vy0, m.mapId == 109, m.mapId == 112 || m.mapId == 105);
            }
            // Subtle bottom depth vignette inside thick rock masses
            if (sv.h >= 64 && m.mapId != 105 && m.mapId != 112 && !isMap111BridgeSegment(m.mapId, sv) && !(m.mapId == 110 && sv.y >= 1040 && vx1 > 2540 && vx0 < 3760)) {
                p.setColor(0x30050810);
                c.drawRect(vx0, Math.max(vy0, sv.y + 42), vx1, vy1, p);
            }
            if (m.mapId == 109 && sv.w >= 64 && sv.y >= 100 && vy0 <= sv.y + 18) {
                p.setColor(0xFF4A3D4C);
                c.drawRect(vx0, sv.y, vx1, Math.min(vy1, sv.y + 8), p);
                p.setColor(0xFF7B687A);
                c.drawRect(vx0, sv.y, vx1, Math.min(vy1, sv.y + 2), p);
                p.setColor(0x700B0710);
                c.drawRect(vx0, Math.min(vy1, sv.y + 8), vx1, Math.min(vy1, sv.y + 15), p);
            } else if (isMap111BridgeSegment(m.mapId, sv)) {
                // 3.5B6F Fix1 (CODEX-111-BRIDGE): Layered HD Suspension Bridge
                // Layer 1: Back rope & red/white wind ribbons high behind Hero (does not block face, no 140px post spam)
                Bitmap backRope = mapAssets.getWorldBitmap("mountain_bridge_back_rope");
                if (backRope != null && !backRope.isRecycled()) {
                    int segCount = (sv.w > 380) ? 2 : 1;
                    float segW = sv.w / (float) segCount;
                    for (int si = 0; si < segCount; si++) {
                        float rx0 = sv.x + si * segW;
                        float rx1 = sv.x + (si + 1) * segW;
                        dstR.set(rx0, sv.y - 44f, rx1, sv.y + 4f);
                        c.drawBitmap(backRope, null, dstR, bmpPaint);
                    }
                }
                // Layer 2: Load-bearing plank deck anchored strictly at sv.y (Hero feet = y=980, <=1 logical unit offset)
                Bitmap deckBmp = mapAssets.getWorldBitmap("mountain_bridge_deck");
                if (deckBmp != null && !deckBmp.isRecycled()) {
                    int stepW = 192;
                    int bw = deckBmp.getWidth();
                    int bh = deckBmp.getHeight();
                    for (int tx = sv.x; tx < sv.x + sv.w; tx += stepW) {
                        int dx1 = Math.min(tx + stepW, sv.x + sv.w);
                        int span = dx1 - tx;
                        int srcEnd = Math.max(1, (int) (((long) span * bw) / stepW));
                        srcR.set(0, 0, Math.min(bw, srcEnd), bh);
                        dstR.set(tx, sv.y - 1f, dx1 + 0.5f, sv.y + 34f);
                        c.drawBitmap(deckBmp, srcR, dstR, bmpPaint);
                    }
                }
                // Layer 3: Snow-capped wooden anchor posts ONLY at the two outer ends of each solid bridge segment
                Bitmap postBmp = mapAssets.getWorldBitmap("mountain_bridge_post");
                if (postBmp != null && !postBmp.isRecycled()) {
                    float postW = 36f;
                    float postTop = sv.y - 44f;
                    float postBot = sv.y + 18f;
                    dstR.set(sv.x - postW * 0.42f, postTop, sv.x + postW * 0.58f, postBot);
                    c.drawBitmap(postBmp, null, dstR, bmpPaint);
                    dstR.set(sv.x + sv.w - postW * 0.58f, postTop, sv.x + sv.w + postW * 0.42f, postBot);
                    c.drawBitmap(postBmp, null, dstR, bmpPaint);
                }
            } else if (m.mapId == 112 && sv.w >= 64 && vy0 <= sv.y + 58) {
                // 3.5B6E2 Fix2: World-space anchored 3-variant seamless volcanic-snow floor lips (organic bottom edge, aperiodic hash, zero dark bar)
                Bitmap lipA = mapAssets.getWorldBitmap("domain_floor_lip");
                Bitmap lipB = mapAssets.getWorldBitmap("domain_floor_lip_b");
                Bitmap lipC = mapAssets.getWorldBitmap("domain_floor_lip_c");
                if (lipA != null && !lipA.isRecycled()) {
                    final int stepW = 240;
                    int firstIdx = Math.floorDiv(vx0, stepW);
                    int lastIdx = Math.floorDiv(Math.max(vx0, vx1 - 1), stepW);
                    for (int idx = firstIdx; idx <= lastIdx; idx++) {
                        int tx = idx * stepW;
                        int dx0 = Math.max(tx, vx0);
                        int dx1 = Math.min(tx + stepW, vx1);
                        if (dx1 <= dx0) continue;
                        int h = Math.floorMod(idx * 131 + ((idx >> 1) ^ (idx >> 2)) * 37 + (sv.y / 40) * 19, 3);
                        Bitmap lip = (h == 1 && lipB != null && !lipB.isRecycled()) ? lipB
                                : ((h == 2 && lipC != null && !lipC.isRecycled()) ? lipC : lipA);
                        int s0 = (int) (((long) (dx0 - tx) * lip.getWidth()) / stepW);
                        int s1 = (int) (((long) (dx1 - tx) * lip.getWidth()) / stepW);
                        if (s1 <= s0) s1 = Math.min(lip.getWidth(), s0 + 1);
                        srcR.set(s0, 0, s1, lip.getHeight());
                        dstR.set(dx0, sv.y - 6f, dx1 + 0.5f, sv.y + 52f);
                        c.drawBitmap(lip, srcR, dstR, bmpPaint);
                    }
                }
            } else if (m.mapId == 111 && sv.w >= 64 && vy0 <= sv.y + 48) {
                // 3.5B6E1 Fix1 (BUG-E1-05): Seamless full-width snow-rock lip tiling with subpixel seam seal (never bridges pits)
                Bitmap mLip = mapAssets.getWorldBitmap("mountain_floor_lip");
                if (mLip != null && !mLip.isRecycled()) {
                    int stepW = 240;
                    int lipW = mLip.getWidth();
                    int lipH = mLip.getHeight();
                    int startX = Math.floorDiv(vx0, stepW) * stepW;
                    for (int tx = startX; tx < vx1; tx += stepW) {
                        int dx0 = Math.max(tx, vx0);
                        int dx1 = Math.min(tx + stepW, vx1);
                        if (dx1 <= dx0) continue;
                        int sx0 = Math.max(0, Math.min(lipW - 1, ((dx0 - tx) * lipW) / stepW));
                        int sx1 = Math.max(sx0 + 1, Math.min(lipW, ((dx1 - tx) * lipW + stepW - 1) / stepW));
                        srcR.set(sx0, 0, sx1, lipH);
                        float rightSeam = (dx1 < vx1) ? (dx1 + 0.5f) : (float) dx1;
                        dstR.set(dx0, sv.y - 8f, rightSeam, sv.y + 34f);
                        c.drawBitmap(mLip, srcR, dstR, bmpPaint);
                    }
                }
            } else if ((m.mapId == 105 || m.mapId == 110) && sv.w >= 64 && sv.y >= 100 && vy0 <= sv.y + 48) {
                // 3.5B6D3 Fix1: Organic HD carved stone ledge cap (replaces flat blue bar!)
                Bitmap floorLip = mapAssets.getWorldBitmap("cave_floor_lip");
                if (floorLip != null && !floorLip.isRecycled()) {
                    int stepW = 240;
                    int startX = ((vx0 - 24) / stepW) * stepW;
                    for (int tx = startX; tx < vx1 + 24; tx += stepW) {
                        int dx0 = Math.max(tx, vx0);
                        int dx1 = Math.min(tx + stepW, vx1);
                        if (dx1 <= dx0) continue;
                        int sx0 = ((dx0 - tx) * floorLip.getWidth()) / stepW;
                        int sx1 = Math.max(sx0 + 1, ((dx1 - tx) * floorLip.getWidth()) / stepW);
                        srcR.set(sx0, 0, Math.min(floorLip.getWidth(), sx1), floorLip.getHeight());
                        dstR.set(dx0, sv.y - 3f, dx1, sv.y + 40f);
                        c.drawBitmap(floorLip, srcR, dstR, bmpPaint);
                    }
                }
            }
        }

        if (m.mapId == 105) return; // No forest trim in the lair.
        // Pass 2: Organic alpha-edged border overlays (top grass/moss overhangs, jagged cliff faces, ceiling caps)
        for (int i = 0; i < m.solids.size(); i++) {
            SolidVisual sv = m.solids.get(i);
            if (sv.x + sv.w < minX - 24 || sv.x > maxX + 24 || sv.y + sv.h < minY - 24 || sv.y > maxY + 24) continue;
            // 3.5B6F Fix2: Never draw rock cliff wallL/wallR, topTrim, or underside roots on Map 111 suspension bridge
            if (isMap111BridgeSegment(m.mapId, sv)) continue;
            boolean inCrystal = (m.mapId == 107) && (sv.kind == 2 || (sv.x + sv.w >= 1440 && sv.x <= 2980 && sv.y + sv.h >= 1040));

            // Exposed Left & Right vertical cliff faces -> organic jagged rock outcrops
            if (sv.h >= 24 && wallL != null && !wallL.isRecycled() && wallR != null && !wallR.isRecycled()) {
                int yStep = 96;
                for (int wy = sv.y; wy < sv.y + sv.h; wy += yStep) {
                    int wh = Math.min(yStep, sv.y + sv.h - wy);
                    if (wy + wh < minY || wy > maxY) continue;
                    int midY = wy + wh / 2;
                    int srcH = Math.max(24, (wallL.getHeight() * wh) / yStep);
                    if (sv.x > 16 && !isSolidPoint(m, sv.x - 6, midY)) {
                        srcR.set(0, 0, wallL.getWidth(), Math.min(wallL.getHeight(), srcH));
                        dstR.set(sv.x - 16f, wy - 3f, sv.x + 18f, wy + wh + 3f);
                        c.drawBitmap(wallL, srcR, dstR, bmpPaint);
                    }
                    if (sv.x + sv.w < m.width - 16 && !isSolidPoint(m, sv.x + sv.w + 6, midY)) {
                        srcR.set(0, 0, wallR.getWidth(), Math.min(wallR.getHeight(), srcH));
                        dstR.set(sv.x + sv.w - 18f, wy - 3f, sv.x + sv.w + 16f, wy + wh + 3f);
                        c.drawBitmap(wallR, srcR, dstR, bmpPaint);
                    }
                }
            }

            // Exposed Top walkable edge -> suppress outdoor green grass inside Map 108 Underground Crypt
            boolean inRuinsCrypt = (m.mapId == 108 && sv.y >= 1255) || (m.mapId == 110);
            if (!inCrystal && !inRuinsCrypt && topTrim != null && !topTrim.isRecycled() && sv.y > 20) {
                int xStep = 144;
                for (int tx = sv.x; tx < sv.x + sv.w; tx += xStep) {
                    int tw = Math.min(xStep, sv.x + sv.w - tx);
                    if (tx + tw < minX || tx > maxX) continue;
                    if (!isSolidPoint(m, tx + tw / 2, sv.y - 6)) {
                        int srcW = Math.max(24, (topTrim.getWidth() * tw) / xStep);
                        srcR.set(0, 0, Math.min(topTrim.getWidth(), srcW), topTrim.getHeight());
                        dstR.set(tx - 3f, sv.y - 12f, tx + tw + 3f, sv.y + 30f);
                        c.drawBitmap(topTrim, srcR, dstR, bmpPaint);
                    }
                }
            } else if (inCrystal && sv.y > 20) {
                // Subtle cool crystalline top bevel in Hang Pha Le (kept dark so Hero pops)
                int xStep = 64;
                for (int tx = sv.x; tx < sv.x + sv.w; tx += xStep) {
                    int tw = Math.min(xStep, sv.x + sv.w - tx);
                    if (tx + tw < minX || tx > maxX) continue;
                    if (!isSolidPoint(m, tx + tw / 2, sv.y - 6)) {
                        p.setColor(0x55475588);
                        c.drawRect(tx, sv.y, tx + tw, sv.y + 4f, p);
                        p.setColor(0x4467E8F9);
                        c.drawRect(tx + 6, sv.y, tx + Math.max(10, tw - 12), sv.y + 2f, p);
                    }
                }
            }

            // Exposed Ceiling / Underside -> jagged crystal stalactites or hanging forest roots/vines
            if (sv.y + sv.h < m.height - 20) {
                int xStep = 144;
                for (int tx = sv.x; tx < sv.x + sv.w; tx += xStep) {
                    int tw = Math.min(xStep, sv.x + sv.w - tx);
                    if (tx + tw < minX || tx > maxX) continue;
                    if (!isSolidPoint(m, tx + tw / 2, sv.y + sv.h + 6)) {
                        if (inCrystal && crysCeil != null && !crysCeil.isRecycled()) {
                            int srcW = Math.max(24, (crysCeil.getWidth() * tw) / xStep);
                            srcR.set(0, 0, Math.min(crysCeil.getWidth(), srcW), crysCeil.getHeight());
                            dstR.set(tx - 2f, sv.y + sv.h - 6f, tx + tw + 2f, sv.y + sv.h + 32f);
                            c.drawBitmap(crysCeil, srcR, dstR, bmpPaint);
                        } else if (edgeDecors != null && !edgeDecors.isRecycled()) {
                            int h = ((tx / 64) * 73856093 ^ (sv.y / 32) * 19349663) & 0x7fffffff;
                            if ((h % 3) != 0) {
                                int dSlot = h % 2; // 0=roots, 1=vines
                                srcR.set(dSlot * 128, 0, (dSlot + 1) * 128, 128);
                                dstR.set(tx + tw * 0.5f - 18f, sv.y + sv.h - 4f, tx + tw * 0.5f + 18f, sv.y + sv.h + 34f);
                                c.drawBitmap(edgeDecors, srcR, dstR, bmpPaint);
                            }
                        }
                    }
                }
            }
        }
    }

    private static boolean isMap111BridgeSegment(int mapId, SolidVisual sv) {
        return mapId == 111 && sv != null && sv.h <= 32 && sv.x >= 2560 && sv.x <= 3940;
    }

    private int findGroundBelow(WorldMapData m, int x, int startY, int maxDist) {
        int best = -1;
        for (int i = 0; i < m.solids.size(); i++) {
            SolidVisual sv = m.solids.get(i);
            if (x >= sv.x && x <= sv.x + sv.w && sv.y >= startY && sv.y - startY <= maxDist) {
                if (best < 0 || sv.y < best) best = sv.y;
            }
        }
        return best;
    }

    private void drawOrganicPlatform(Canvas c, WorldMapData m, PlatDef pl, MapAssetManager mapAssets, Bitmap spiritBridge) {
        if (m.mapId == 109) {
            boolean useWood = (pl.tile == 2 || pl.tile == 5 || (pl.x >= 3520 && pl.x <= 4660 && pl.y < 1050));
            Bitmap pb = mapAssets.getWorldBitmap(useWood ? "temple_plat_wood" : "temple_plat_stone");
            if (pb != null && !pb.isRecycled()) {
                p.setColor(0x5509060E);
                c.drawRect(pl.x + 2f, pl.y + 12f, pl.x + pl.w - 2f, pl.y + 18f, p);
                drawPlatformPieces(c, pb, pl.x, pl.y, pl.w);
                return;
            }
        }
        if (m.mapId == 112) {
            // 3.5B6E2 Fix1: Organic 2-variant volcanic-snow stone platforms (zero flat rectangular shadow bar)
            boolean useAlt = (((pl.x / 100) + (pl.y / 40)) & 1) != 0;
            Bitmap pb = mapAssets.getWorldBitmap(useAlt ? "domain_plat_stone_b" : "domain_plat_stone");
            if (pb == null || pb.isRecycled()) pb = mapAssets.getWorldBitmap("domain_plat_stone");
            if (pb != null && !pb.isRecycled()) {
                drawPlatformPiecesWithMargin(c, pb, pl.x, pl.y, pl.w, 8f);
                return;
            }
        }
        if (m.mapId == 111) {
            // 3.5B6E1 Fix1 (BUG-E1-01): Zone-specific organic HD platforms (zero flat brown drawRect or rect shadow)
            // Zone A (<1400): stone steps; Zone B (1400..2699): twisted snow-pine roots; Zone C (>=2700): rescue wooden planks
            String mKey = (pl.x >= 2700) ? "mountain_plat_rescue"
                    : ((pl.x >= 1400) ? "mountain_plat_wood" : "mountain_plat_stone");
            Bitmap pb = mapAssets.getWorldBitmap(mKey);
            if (pb == null || pb.isRecycled()) {
                pb = mapAssets.getWorldBitmap((pl.x >= 1400) ? "mountain_plat_wood" : "mountain_plat_stone");
            }
            if (pb != null && !pb.isRecycled()) {
                if ("mountain_plat_rescue".equals(mKey)) {
                    drawPlatformPiecesCustom(c, pb, pl.x, pl.y, pl.w, 6f, 6f, 52f);
                } else {
                    drawPlatformPieces(c, pb, pl.x, pl.y, pl.w);
                }
                return;
            }
        }
        if (m.mapId == 110) {
            boolean useCrystal = (pl.tile == 2 || pl.tile == 4 || (pl.x >= 1050 && pl.x <= 3850));
            Bitmap pb = mapAssets.getWorldBitmap(useCrystal ? "cave_plat_crystal" : "cave_plat_stone");
            if (pb != null && !pb.isRecycled()) {
                p.setColor(0x55060A14);
                c.drawRect(pl.x + 2f, pl.y + 12f, pl.x + pl.w - 2f, pl.y + 18f, p);
                drawPlatformPieces(c, pb, pl.x, pl.y, pl.w);
                return;
            }
        }
        // Keep HD wooden waterfall bridge intact for wide bridge spans on Map 107
        if (m.mapId == 107 && pl.tile == 2 && pl.w >= 148 && spiritBridge != null && !spiritBridge.isRecycled()) {
            dstR.set(pl.x - 4f, pl.y - 14f, pl.x + pl.w + 4f, pl.y + 22f);
            c.drawBitmap(spiritBridge, null, dstR, bmpPaint);
            return;
        }

        // Deterministic platform style selection (zero per-frame flicker)
        int hash = ((pl.x / 32) * 73856093 ^ (pl.y / 32) * 19349663) & 0x7fffffff;
        String key;
        if (m.mapId == 108) {
            if (pl.tile == 4) key = "ruins_roof_tile";
            else if (pl.tile == 5) key = "ruins_plat_wood";
            else key = "ruins_plat_stone";
            Bitmap pb = mapAssets.getWorldBitmap(key);
            if (pb != null && !pb.isRecycled()) {
                if (pl.tile == 4) {
                    // 3.5B6D3 Fix5 (Item 5 / P2-03): ruins_roof_tile.png has sloped eaves (x=0..35 & 213..249)
                    // flanking the flat walkable top ridge (x=35..213); align the ridge 1:1 with [pl.x..pl.x+pl.w].
                    drawPlatformPiecesWithMargin(c, pb, pl.x, pl.y, pl.w, 26f);
                } else {
                    drawPlatformPieces(c, pb, pl.x, pl.y, pl.w);
                }
                return;
            }
        }
        if (m.mapId == 106) {
            if (pl.tile == 2 && pl.w >= 170) {
                key = "mist_plat_wood";
            } else if (pl.x < 1300) {
                key = (hash % 2 == 0) ? "mist_plat_root" : "mist_plat_moss_rock";
            } else if (pl.x < 3400) {
                key = (pl.y < 820) ? "mist_plat_branch" : ((hash % 3 == 0) ? "mist_plat_root" : "mist_plat_moss_rock");
            } else {
                key = (hash % 3 == 0) ? "mist_plat_branch" : ((hash % 3 == 1) ? "mist_plat_ruin" : "mist_plat_moss_rock");
            }
        } else {
            boolean inCrystal = (pl.x >= 1440 && pl.x <= 2980 && pl.y >= 1040);
            if (inCrystal) {
                key = "spirit_plat_crystal";
            } else if (pl.tile == 2 && pl.w >= 170) {
                key = "mist_plat_wood";
            } else if (pl.x >= 3850) {
                key = (hash % 2 == 0) ? "spirit_plat_sacred_root" : "spirit_plat_float_stone";
            } else if (pl.x >= 1400 && pl.y < 1040) {
                key = (hash % 2 == 0) ? "spirit_plat_stone_ruin" : "spirit_plat_stream_rock";
            } else {
                key = (hash % 3 == 0) ? "spirit_plat_sacred_root" : "spirit_plat_stream_rock";
            }
        }

        // World-space anchoring supports (behind platform; never obstruct Hang Pha Le shaft x=1960..2200)
        boolean inWfShaft = (m.mapId == 107 && pl.x + pl.w >= 1950 && pl.x <= 2200);
        if (!inWfShaft && pl.w >= 84) {
            int cx = pl.x + pl.w / 2;
            int gy = findGroundBelow(m, cx, pl.y + 18, 165);
            if (gy > pl.y + 28) {
                boolean useWoodSup = "mist_plat_wood".equals(key);
                Bitmap supBmp = mapAssets.getWorldBitmap(useWoodSup ? "mist_support_wood" : "mist_support_root");
                if (supBmp != null && !supBmp.isRecycled()) {
                    bmpPaint.setAlpha(215);
                    if (useWoodSup && pl.w >= 140) {
                        dstR.set(pl.x + 12f, pl.y + 8f, pl.x + 42f, gy + 6f);
                        c.drawBitmap(supBmp, null, dstR, bmpPaint);
                        dstR.set(pl.x + pl.w - 42f, pl.y + 8f, pl.x + pl.w - 12f, gy + 6f);
                        c.drawBitmap(supBmp, null, dstR, bmpPaint);
                    } else if ((hash % 2 == 0) || useWoodSup) {
                        float sw = useWoodSup ? 32f : 54f;
                        dstR.set(cx - sw * 0.5f, pl.y + 10f, cx + sw * 0.5f, gy + 4f);
                        c.drawBitmap(supBmp, null, dstR, bmpPaint);
                    }
                    bmpPaint.setAlpha(255);
                }
            }
        }

        Bitmap pb = mapAssets.getWorldBitmap(key);
        if (pb == null || pb.isRecycled()) return;

        drawPlatformPieces(c, pb, pl.x, pl.y, pl.w);
    }

    private void drawPlatformPieces(Canvas c, Bitmap pb, float x, float y, float width) {
        drawPlatformPiecesWithMargin(c, pb, x, y, width, 6f);
    }

    private void drawPlatformPiecesWithMargin(Canvas c, Bitmap pb, float x, float y, float width, float edgeMargin) {
        drawPlatformPiecesCustom(c, pb, x, y, width, edgeMargin, 6f, 36f);
    }

    private void drawPlatformPiecesCustom(Canvas c, Bitmap pb, float x, float y, float width, float edgeMargin, float topPad, float botDepth) {
        // Width-aware 3-piece horizontal assembly (left cap + tiled middle + right cap; zero stretching!)
        int bw = pb.getWidth();
        int bh = pb.getHeight();
        float drawX0 = x - edgeMargin;
        float drawX1 = x + width + edgeMargin;
        float totalW = drawX1 - drawX0;
        float topY = y - topPad;
        float botY = y + botDepth;

        int srcCapW = Math.max(32, (bw * 23) / 100);
        float capW = Math.min(44f, totalW * 0.48f);

        // Left cap
        srcR.set(0, 0, srcCapW, bh);
        dstR.set(drawX0, topY, drawX0 + capW, botY);
        c.drawBitmap(pb, srcR, dstR, bmpPaint);

        // Middle tiled segments
        float midStart = drawX0 + capW;
        float midEnd = drawX1 - capW;
        int srcMid0 = srcCapW;
        int srcMidW = Math.max(32, bw - 2 * srcCapW);
        float segStep = 108f;
        float curX = midStart;
        while (curX < midEnd - 0.5f) {
            float segW = Math.min(segStep, midEnd - curX);
            int sw = Math.max(16, (int) ((srcMidW * segW) / segStep));
            srcR.set(srcMid0, 0, Math.min(bw - srcCapW, srcMid0 + sw), bh);
            dstR.set(curX, topY, curX + segW + 0.5f, botY);
            c.drawBitmap(pb, srcR, dstR, bmpPaint);
            curX += segW;
        }

        // Right cap
        srcR.set(bw - srcCapW, 0, bw, bh);
        dstR.set(drawX1 - capW, topY, drawX1, botY);
        c.drawBitmap(pb, srcR, dstR, bmpPaint);
    }

    private void drawOrganicWater(Canvas c, int hx, int hy, int hw, int hh, boolean deep, long now, MapAssetManager mapAssets) {
        Bitmap waterSurf = mapAssets.getWorldBitmap("spirit_water_surface");
        Bitmap bankL = mapAssets.getWorldBitmap("spirit_water_bank_l");
        Bitmap bankR = mapAssets.getWorldBitmap("spirit_water_bank_r");
        Bitmap pebbles = mapAssets.getWorldBitmap("spirit_water_pebbles");

        // 1. Soft tapered underwater depth body (3-step organic alpha fade, zero hard flat bar against stone)
        float inset = Math.min(28f, hw * 0.16f);
        float bottomPad = Math.min(6f, hh * 0.18f);
        p.setColor(deep ? 0x3E08334E : 0x24165A72);
        c.drawRect(hx + inset * 0.45f, hy + 7f, hx + hw - inset * 0.45f, hy + hh - bottomPad * 0.35f, p);
        p.setColor(deep ? 0x58062840 : 0x30104B63);
        c.drawRect(hx + inset * 0.95f, hy + 13f, hx + hw - inset * 0.95f, hy + hh - bottomPad, p);

        // 2. Animated shimmering surface clipped inside tapered margins (+0.5f overlap seals fractional scroll)
        if (waterSurf != null && !waterSurf.isRecycled()) {
            c.save();
            c.clipRect(hx + inset * 0.45f, hy - 4f, hx + hw - inset * 0.45f, hy + hh + 2f);
            float scroll = ((now * (deep ? 0.020f : 0.032f)) % 192f);
            float surfH = Math.min((float) hh + 8f, deep ? 46f : 32f);
            bmpPaint.setAlpha(deep ? 224 : 186);
            for (float wx = hx - scroll; wx < hx + hw + 192f; wx += 192f) {
                dstR.set(wx, hy - 4f, wx + 192.5f, hy - 4f + surfH);
                c.drawBitmap(waterSurf, null, dstR, bmpPaint);
            }
            bmpPaint.setAlpha(255);
            c.restore();
        }

        // 3. Deterministic half-submerged mossy stepping stones & foam rings in shallow streams
        if (!deep && pebbles != null && !pebbles.isRecycled() && hw >= 260) {
            int count = Math.min(3, Math.max(1, hw / 240));
            for (int k = 0; k < count; k++) {
                float px = hx + ((k + 1f) / (count + 1f)) * hw;
                dstR.set(px - 44f, hy - 10f, px + 44f, hy + 26f);
                c.drawBitmap(pebbles, null, dstR, bmpPaint);
            }
        }

        // 4. Organic left & right riverbank transition sprites (pebbles, moss, reeds & shoreline foam)
        if (bankL != null && !bankL.isRecycled()) {
            dstR.set(hx - 48f, hy - 22f, hx + 56f, hy + Math.max(30f, hh + 8f));
            c.drawBitmap(bankL, null, dstR, bmpPaint);
        }
        if (bankR != null && !bankR.isRecycled()) {
            dstR.set(hx + hw - 56f, hy - 22f, hx + hw + 48f, hy + Math.max(30f, hh + 8f));
            c.drawBitmap(bankR, null, dstR, bmpPaint);
        }

        // 5. Dynamic subtle water shimmer ripples & floating spirit petals
        int ripples = Math.max(2, hw / 130);
        for (int r = 0; r < ripples; r++) {
            float rx = hx + 36f + ((r * 137f + now * 0.015f) % Math.max(40f, hw - 72f));
            float ry = hy + 4f + (r % 3) * 5f;
            float rw = 14f + (float) Math.sin(now * 0.004 + r) * 5f;
            p.setColor(0x66E0F2FE);
            c.drawRect(rx - rw * 0.5f, ry, rx + rw * 0.5f, ry + 1.8f, p);
        }
    }

    private static boolean isSolidPoint(WorldMapData m, int x, int y) {
        if (x < 0 || x >= m.width || y < 0 || y >= m.height) return true;
        for (int i = 0; i < m.solids.size(); i++) {
            SolidVisual sv = m.solids.get(i);
            if (x >= sv.x && x < sv.x + sv.w && y >= sv.y && y < sv.y + sv.h) return true;
        }
        return false;
    }
}
