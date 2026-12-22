package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Japanese Scroll World Map Overlay (v0.7 Dot 3.5B6A).
 * Displays all 12 Huyet Nguyet maps (101..112), connections, current map, explored vs locked state,
 * key NPCs, and active respawn shrine. Never allows free teleport to locked maps.
 */
public final class WorldMapOverlay {
    public static final class MapNode {
        public int id;
        public String name;
        public boolean active;
        public boolean explored;
        public boolean safe;
        public boolean hasShrine;
        public float mapX;
        public float mapY;
        public final List<Integer> links = new ArrayList<Integer>();
        public final List<String> npcs = new ArrayList<String>();
        public float screenX, screenY;
    }

    public boolean open = false;
    private int currentMapId = 101;
    private int respawnMapId = 101;
    private int selectedMapId = 101;
    private final List<MapNode> nodes = new ArrayList<MapNode>();

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint dashPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF scrollRect = new RectF();
    private final RectF uiTmpR = new RectF();
    private final RectF btnClose = new RectF();
    private final RectF btnCaveTab = new RectF();
    private boolean showCaveDetail = false;
    private String caveMapJson = "";

    public WorldMapOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
        dashPaint.setStyle(Paint.Style.STROKE);
        dashPaint.setStrokeWidth(1.4f);
        dashPaint.setPathEffect(new DashPathEffect(new float[]{4f, 3f}, 0f));
    }

    private final RectF route = new RectF();
    private int routeTarget;
    public int routeAt(float x,float y) { return route.contains(x,y) ? routeTarget : 0; }

    public void show(int mapId, int x) {
        route.setEmpty();
        routeTarget = mapId == 100 ? 101 : (mapId == 101 && x <= 220 ? 100 : 0);
        open = true;
        refreshFromNative();
        currentMapId = mapId;
        selectedMapId = mapId == 100 ? 101 : mapId;
        showCaveDetail = ((mapId >= 104 && mapId <= 107) || mapId == 110);
        caveMapJson = showCaveDetail ? NativeExpansion.nativeGetCaveMapJson() : "";
    }

    public void close() {
        open = false;
    }

    public void refreshFromNative() {
        nodes.clear();
        try {
            String raw = NativeExpansion.nativeGetWorldMapStateJson();
            if (raw == null || raw.isEmpty()) return;
            JSONObject root = new JSONObject(raw);
            currentMapId = root.optInt("currentMapId", 101);
            respawnMapId = root.optInt("respawnMapId", 101);
            JSONArray arr = root.optJSONArray("maps");
            if (arr != null) {
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject o = arr.optJSONObject(i);
                    if (o == null) continue;
                    MapNode n = new MapNode();
                    n.id = o.optInt("id", 101);
                    n.name = o.optString("name", "Bản đồ " + n.id);
                    n.active = o.optBoolean("active", false);
                    n.explored = o.optBoolean("explored", false);
                    n.safe = o.optBoolean("safe", false);
                    n.hasShrine = o.optBoolean("hasShrine", false);
                    n.mapX = o.optInt("mapX", 500) / 1000f;
                    n.mapY = o.optInt("mapY", 500) / 1000f;
                    JSONArray lArr = o.optJSONArray("links");
                    if (lArr != null) {
                        for (int j = 0; j < lArr.length(); j++) n.links.add(lArr.optInt(j));
                    }
                    JSONArray nArr = o.optJSONArray("npcs");
                    if (nArr != null) {
                        for (int j = 0; j < nArr.length(); j++) n.npcs.add(nArr.optString(j));
                    }
                    nodes.add(n);
                }
            }
        } catch (Exception ignored) {}
    }

    public boolean onTouch(float lx, float ly, boolean down) {
        if (!open || !down) return false;
        if (btnClose.contains(lx, ly) || !scrollRect.contains(lx, ly)) {
            close();
            return true;
        }
        if (((currentMapId >= 104 && currentMapId <= 107) || currentMapId == 110) && btnCaveTab.contains(lx, ly)) {
            showCaveDetail = !showCaveDetail;
            if (showCaveDetail) caveMapJson = NativeExpansion.nativeGetCaveMapJson();
            return true;
        }
        if (showCaveDetail) return true;
        for (int i = 0; i < nodes.size(); i++) {
            MapNode n = nodes.get(i);
            float dx = lx - n.screenX;
            float dy = ly - n.screenY;
            if (dx * dx + dy * dy <= 16f * 16f) {
                selectedMapId = n.id;
                return true;
            }
        }
        return true;
    }

    private MapNode findNode(int id) {
        for (int i = 0; i < nodes.size(); i++) {
            if (nodes.get(i).id == id) return nodes.get(i);
        }
        return null;
    }

    public void render(Canvas c, MapAssetManager mapAssets, int worldW, long now) {
        if (!open) return;
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xC207040C);
        c.drawRect(0f, 0f, worldW, 240f, p);

        float sw = Math.min(392f, worldW - 18f);
        float sx0 = (worldW - sw) * 0.5f;
        scrollRect.set(sx0, 8f, sx0 + sw, 232f);

        Bitmap scrollBmp = mapAssets.getWorldMapScroll();
        if (scrollBmp != null && !scrollBmp.isRecycled()) {
            c.drawBitmap(scrollBmp, null, scrollRect, bmpPaint);
        } else {
            p.setColor(0xFFF3E5C8);
            c.drawRoundRect(scrollRect, 10f, 10f, p);
        }

        UiArtKit kit = UiArtKit.shared();
        // Title ribbon (AI title_ribbon)
        uiTmpR.set(scrollRect.centerX() - 102f, scrollRect.top + 6f, scrollRect.centerX() + 102f, scrollRect.top + 26f);
        if (kit.isReady()) {
            kit.drawTitleRibbon(c, uiTmpR);
        } else {
            p.setColor(0xD82A1219);
            c.drawRoundRect(uiTmpR, 6f, 6f, p);
        }
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(9.0f);
        p.setColor(0xFFFFF1D0);
        c.drawText("BẢN ĐỒ THẾ GIỚI – HUYẾT NGUYỆT", scrollRect.centerX(), scrollRect.top + 19.5f, p);

        btnClose.set(scrollRect.right - 32f, scrollRect.top + 7f, scrollRect.right - 14f, scrollRect.top + 25f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", btnClose, 248);
            kit.drawIconFit(c, "ico_close", btnClose.centerX(), btnClose.centerY(), 10.5f, 245);
        } else {
            p.setColor(0xE07F1D1D);
            c.drawRoundRect(btnClose, 5f, 5f, p);
            p.setTextSize(8.8f);
            p.setColor(0xFFFFFFFF);
            c.drawText("✕", btnClose.centerX(), btnClose.centerY() + 3f, p);
        }

        if (routeTarget != 0) {
            route.set(scrollRect.left+10,scrollRect.top+6,scrollRect.left+91,scrollRect.top+28);
            if (kit.isReady()) {
                kit.drawButton(c, "btn_confirm", route, false, false);
            } else {
                p.setColor(0xFF23554A);
                c.drawRoundRect(route,4,4,p);
            }
            p.setColor(0xFFFFF1D0);
            p.setTextSize(7.6f);
            c.drawText(routeTarget == 101 ? "Sang tuyến mới" : "Về rừng cũ",route.centerX(),route.centerY()+2.6f,p);
        }
        if ((currentMapId >= 104 && currentMapId <= 107) || currentMapId == 110) {
            btnCaveTab.set(scrollRect.left + 12f, scrollRect.top + 8f, scrollRect.left + 98f, scrollRect.top + 25f);
            if (kit.isReady()) {
                kit.drawTab(c, btnCaveTab, showCaveDetail);
            } else {
                p.setColor(showCaveDetail ? 0xFF6B21A8 : 0xFF1E3A5F);
                c.drawRoundRect(btnCaveTab, 5f, 5f, p);
            }
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.6f);
            p.setColor(0xFFFFF1D0);
            c.drawText(showCaveDetail ? "Bản Đồ Thế Giới" : (currentMapId >= 106 ? "Sơ Đồ Khu Vực" : "Sơ Đồ Hang"), btnCaveTab.centerX(), btnCaveTab.centerY() + 2.8f, p);
            if (showCaveDetail) {
                renderCaveMinimap(c, now);
                return;
            }
        }
        // Compute parchment inner area
        float padL = scrollRect.left + 44f;
        float padR = scrollRect.right - 44f;
        float padT = scrollRect.top + 36f;
        float padB = scrollRect.bottom - 52f;
        for (int i = 0; i < nodes.size(); i++) {
            MapNode n = nodes.get(i);
            n.screenX = padL + n.mapX * (padR - padL);
            n.screenY = padT + n.mapY * (padB - padT);
        }

        // Draw edges
        for (int i = 0; i < nodes.size(); i++) {
            MapNode a = nodes.get(i);
            for (int j = 0; j < a.links.size(); j++) {
                int tid = a.links.get(j);
                if (tid <= a.id) continue;
                MapNode b = findNode(tid);
                if (b == null) continue;
                if (a.active && b.active) {
                    p.setStyle(Paint.Style.STROKE);
                    p.setStrokeWidth(2.2f);
                    p.setColor(0xCC991B1B);
                    c.drawLine(a.screenX, a.screenY, b.screenX, b.screenY, p);
                    p.setStyle(Paint.Style.FILL);
                } else {
                    dashPaint.setColor(0x88524A42);
                    c.drawLine(a.screenX, a.screenY, b.screenX, b.screenY, dashPaint);
                }
            }
        }

        // Draw nodes
        float pulse = 1f + 0.22f * (float) Math.sin(now / 180.0);
        for (int i = 0; i < nodes.size(); i++) {
            MapNode n = nodes.get(i);
            boolean isCur = (n.id == currentMapId);
            boolean isSel = (n.id == selectedMapId);
            boolean isRespawn = (n.id == respawnMapId);

            if (isCur) {
                p.setColor(0x44E11D48);
                c.drawCircle(n.screenX, n.screenY, 11.5f * pulse, p);
            }
            if (isSel) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(1.6f);
                p.setColor(0xFFD97706);
                c.drawCircle(n.screenX, n.screenY, 9.5f, p);
                p.setStyle(Paint.Style.FILL);
            }

            int fill = !n.active ? 0xCC64748B
                    : (isCur ? 0xFFE11D48 : (n.safe ? 0xFF15803D : (n.explored ? 0xFFB45309 : 0xFF475569)));
            p.setColor(fill);
            c.drawCircle(n.screenX, n.screenY, n.active ? 6.5f : 5.0f, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(1.2f);
            p.setColor(0xFF1E1410);
            c.drawCircle(n.screenX, n.screenY, n.active ? 6.5f : 5.0f, p);
            p.setStyle(Paint.Style.FILL);

            if (isRespawn && n.active) {
                p.setColor(0xFF38BDF8);
                c.drawCircle(n.screenX + 6f, n.screenY - 6f, 2.8f, p);
            }

            // Label
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(n.active ? 6.6f : 5.5f);
            p.setColor(n.active ? 0xFF2B120C : 0xAA4A3F35);
            float ly = (n.id == 102 || n.id == 104 || n.id == 105 || n.id == 110 || n.id == 109) ? (n.screenY + 17f) : (n.screenY - 12f);
            c.drawText(n.name, n.screenX, ly, p);
        }

        // Bottom info card for selected map
        MapNode sel = findNode(selectedMapId);
        if (sel != null) {
            float by0 = scrollRect.bottom - 42f;
            float by1 = scrollRect.bottom - 10f;
            uiTmpR.set(scrollRect.left + 36f, by0 - 1f, scrollRect.right - 36f, by1 + 1f);
            if (kit.isReady()) {
                kit.drawNameplate(c, uiTmpR);
            } else {
                p.setColor(0xE0211216);
                c.drawRoundRect(uiTmpR, 6f, 6f, p);
            }
            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(8.0f);
            p.setColor(0xFFFFF1D0);
            String statusTxt = !sel.active ? " [Chưa mở – Đợt sau]"
                    : (sel.id == currentMapId ? " [Vị trí hiện tại]"
                    : (sel.explored ? " [Đã khám phá]" : " [Chưa khám phá]"));
            c.drawText(sel.name + " (Map " + sel.id + ")" + statusTxt, scrollRect.left + 46f, by0 + 12.5f, p);

            StringBuilder detail = new StringBuilder();
            if (sel.safe) detail.append("Vùng an toàn  •  ");
            if (sel.id == respawnMapId && sel.active) detail.append("Bia Hồi Sinh đang kích hoạt  •  ");
            else if (sel.hasShrine) detail.append("Có Bia Hồi Sinh  •  ");
            if (!sel.npcs.isEmpty()) {
                detail.append("NPC: ");
                for (int k = 0; k < Math.min(3, sel.npcs.size()); k++) {
                    if (k > 0) detail.append(", ");
                    detail.append(sel.npcs.get(k));
                }
                if (sel.npcs.size() > 3) detail.append("...");
            } else if (!sel.active) {
                detail.append("Khu vực bị phong ấn — không thể dịch chuyển tự do.");
            } else {
                detail.append("Khu vực chiến đấu & khám phá.");
            }
            p.setTextSize(6.8f);
            p.setColor(0xFFE2E8F0);
            String info = detail.toString();
            p.setTextSize(6.8f*Math.min(1f,(sw-92f)/Math.max(1f,p.measureText(info))));
            c.drawText(info, scrollRect.left + 46f, by0 + 24.5f, p);
        }
    }

    private void renderCaveMinimap(Canvas c, long now) {
        float x0 = scrollRect.left + 22f, y0 = scrollRect.top + 34f;
        float w = scrollRect.width() - 44f, h = scrollRect.height() - 56f;
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xE8100C1A);
        c.drawRoundRect(x0, y0, x0 + w, y0 + h, 8f, 8f, p);
        try {
            if (caveMapJson == null || caveMapJson.isEmpty()) return;
            JSONObject root = new JSONObject(caveMapJson);
            float worldW = Math.max(1f, (float) root.optInt("worldW", 4800));
            float worldH = Math.max(1f, (float) root.optInt("worldH", 1200));
            int px = root.optInt("px", 100), py = root.optInt("py", 200);
            int cocoons = root.optInt("cocoonsBroken", 0);
            boolean unlocked = root.optBoolean("map105Unlocked", false);
            boolean sqDefeated = root.optBoolean("spiderQueenDefeated", false);

            JSONArray rooms = root.optJSONArray("rooms");
            if (rooms != null) {
                for (int i = 0; i < rooms.length(); i++) {
                    JSONObject rm = rooms.optJSONObject(i);
                    if (rm == null) continue;
                    float rx0 = x0 + 8f + (rm.optInt("x", 0) / worldW) * (w - 16f);
                    float ry0 = y0 + 18f + (rm.optInt("y", 0) / worldH) * (h - 36f);
                    float rw = Math.max(12f, (rm.optInt("w", 400) / worldW) * (w - 16f));
                    float rh = Math.max(10f, (rm.optInt("h", 240) / worldH) * (h - 36f));
                    boolean visited = rm.optBoolean("visited", false);
                    boolean secret = rm.optBoolean("secret", false);
                    if (secret && !visited) continue; // Keep secret rooms hidden until discovered
                    p.setColor(secret ? 0xAA6D28D9 : (visited ? 0xAA2E4C3E : 0x6627273A));
                    c.drawRoundRect(rx0, ry0, rx0 + rw, ry0 + rh, 3f, 3f, p);
                    p.setStyle(Paint.Style.STROKE);
                    p.setStrokeWidth(1f);
                    p.setColor(visited ? 0xFF86EFAC : 0xFF64748B);
                    c.drawRoundRect(rx0, ry0, rx0 + rw, ry0 + rh, 3f, 3f, p);
                    p.setStyle(Paint.Style.FILL);
                }
            }
            JSONArray shrines = root.optJSONArray("shrines");
            if (shrines != null) {
                p.setColor(0xFF4ADE80);
                for (int i = 0; i < shrines.length(); i++) {
                    JSONObject sh = shrines.optJSONObject(i);
                    if (sh == null) continue;
                    float sx = x0 + 8f + (sh.optInt("x", 0) / worldW) * (w - 16f);
                    float sy = y0 + 18f + (sh.optInt("y", 0) / worldH) * (h - 36f);
                    c.drawCircle(sx, sy, 3.2f, p);
                }
            }
            JSONArray portals = root.optJSONArray("portals");
            if (portals != null) {
                for (int i = 0; i < portals.length(); i++) {
                    JSONObject pt = portals.optJSONObject(i);
                    if (pt == null) continue;
                    float ptx = x0 + 8f + (pt.optInt("x", 0) / worldW) * (w - 16f);
                    float pty = y0 + 18f + (pt.optInt("y", 0) / worldH) * (h - 36f);
                    p.setColor(pt.optBoolean("locked", false) ? 0xFF94A3B8 : 0xFF38BDF8);
                    c.drawRect(ptx - 2.6f, pty - 2.6f, ptx + 2.6f, pty + 2.6f, p);
                }
            }
            JSONArray chests = root.optJSONArray("chests");
            if (chests != null) {
                p.setColor(0xFFF59E0B);
                for (int i = 0; i < chests.length(); i++) {
                    JSONObject ch = chests.optJSONObject(i);
                    if (ch == null || !ch.optBoolean("opened", false)) continue;
                    float cx0 = x0 + 8f + (ch.optInt("x", 0) / worldW) * (w - 16f);
                    float cy0 = y0 + 18f + (ch.optInt("y", 0) / worldH) * (h - 36f);
                    c.drawCircle(cx0, cy0, 2.2f, p);
                }
            }
            int bellsRung = 0;
            boolean prismActive = false;
            JSONArray mechs = root.optJSONArray("mechanisms");
            if (mechs != null) {
                p.setColor(0xFF7DD3FC);
                for (int i = 0; i < mechs.length(); i++) {
                    JSONObject mc = mechs.optJSONObject(i);
                    if (mc == null || !mc.optBoolean("active", false)) continue;
                    int mk = mc.optInt("kind", 0);
                    if (mk == 4) bellsRung++;
                    if (mk == 5) prismActive = true;
                    float mx0 = x0 + 8f + (mc.optInt("x", 0) / worldW) * (w - 16f);
                    float my0 = y0 + 18f + (mc.optInt("y", 0) / worldH) * (h - 36f);
                    c.drawCircle(mx0, my0, 2.6f, p);
                }
            }
            float hx = x0 + 8f + (px / worldW) * (w - 16f);
            float hy = y0 + 18f + (py / worldH) * (h - 36f);
            float pulse = 3.2f + (float) Math.sin(now * 0.01) * 1.2f;
            p.setColor(0xFFFDE047);
            c.drawCircle(hx, hy, pulse, p);

            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(8f);
            p.setColor(0xFFE9D5FF);
            String status;
            if (currentMapId == 104) {
                status = "Kén Phong Ấn: " + cocoons + "/3" + (unlocked ? " — CỔNG SÀO HUYỆT ĐÃ MỞ" : "");
            } else if (currentMapId == 105) {
                status = "Sào Huyệt Nhện Chúa — " + (sqDefeated ? "Đã hạ Jorōgumo (Ấn Độc ✓)" : "Jorōgumo đang chờ");
            } else if (currentMapId == 106) {
                status = "Thung Lũng Sương (Map 106) • Chuông Tịnh Sương đã rung: " + bellsRung + "/3";
            } else {
                status = "Suối Linh Hồn (Map 107) • Lăng Kính Pha Lê: " + (prismActive ? "Đã chiếu sáng" : "Chưa kích hoạt");
            }
            c.drawText(status, x0 + 10f, y0 + h - 6f, p);
        } catch (Exception ignored) {}
    }
}
