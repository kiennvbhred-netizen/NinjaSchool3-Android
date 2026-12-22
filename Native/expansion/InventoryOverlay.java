package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Full HD Japanese RPG Inventory & 8-Slot Equipment Overlay (v0.7 Dot 3.5B5).
 * Syncs with C++ on-demand ONLY when opened or when an action occurs (never per-frame).
 * Pauses simulation, AI, cooldowns, and buffs while open; Back closes sub-panels first.
 */
public final class InventoryOverlay {
    private static final String[] TAB_LABELS = { "Tất Cả", "Trang Bị", "Tiêu Hao", "N.Liệu", "Bí Kíp", "N.Vụ" };

    public static final class BagEntry {
        public int uid;
        public String id;
        public int qty;
        public int enh;
        public boolean locked;
        public boolean isNew;
    }

    public static final class EquipEntry {
        public int slot;
        public int uid;
        public String id;
        public int enh;
        public boolean locked;
    }

    public boolean open = false;
    public final ItemTooltip tooltip = new ItemTooltip();
    public final EnhancementOverlay enhancement = new EnhancementOverlay();

    private int activeTab = 0; // 0=All, 1=Equip, 2=Consumable, 3=Material, 4=Scroll, 5=Quest
    private final List<BagEntry> bagItems = new ArrayList<BagEntry>();
    private final EquipEntry[] equipped = new EquipEntry[8];

    // Cached stats from C++
    private int level = 1, hp = 120, maxHp = 120, mp = 80, maxMp = 80;
    private int atk = 32, def = 10, critPct = 16, critDmgPct = 165;
    private int aspdPct = 0, mspdPct = 0, dodgePct = 5, lifestealPct = 0;
    private int bloodMoonSetCount = 0, combatPower = 0;
    private int money = 0, stones = 0, bagUsed = 0, bagMax = 40, pendingCount = 0;
    private boolean passiveAnhNguyet = false;
    private boolean showVisuals = true;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF panel = new RectF();
    private final RectF btnClose = new RectF();
    private final RectF btnSort = new RectF();
    private final RectF btnToggleVis = new RectF();
    private final RectF btnClaimPending = new RectF();
    private final RectF[] tabRects = new RectF[6];
    private final RectF[] eqSlotRects = new RectF[8];
    private final List<RectF> bagCellRects = new ArrayList<RectF>();
    private final List<BagEntry> filteredBag = new ArrayList<BagEntry>();

    public InventoryOverlay() {
        for (int i = 0; i < 6; i++) tabRects[i] = new RectF();
        for (int i = 0; i < 8; i++) eqSlotRects[i] = new RectF();
    }

    public void show(EquipmentRenderer eqRenderer) {
        open = true;
        tooltip.close();
        enhancement.close();
        refreshFromNative(eqRenderer);
    }

    public void close() {
        enhancement.close();
        tooltip.close();
        open = false;
    }

    /** Back button closes sub-panels in order: Enhancement -> Tooltip -> Inventory. */
    public boolean onBackPressed() {
        if (!open) return false;
        if (enhancement.open) {
            enhancement.close();
            return true;
        }
        if (tooltip.open) {
            tooltip.close();
            return true;
        }
        open = false;
        return true;
    }

    public void update(float dt) {
        if (enhancement.open) enhancement.update(dt);
    }

    public void refreshFromNative(EquipmentRenderer eqRenderer) {
        bagItems.clear();
        for (int i = 0; i < 8; i++) equipped[i] = null;

        try {
            String rpgJson = NativeExpansion.nativeExportRpgJson();
            if (rpgJson != null && !rpgJson.isEmpty()) {
                JSONObject r = new JSONObject(rpgJson);
                showVisuals = r.optBoolean("showEquipmentVisuals", true);
                passiveAnhNguyet = r.optBoolean("passiveAnhNguyetTram", false);

                JSONArray eqArr = r.optJSONArray("equipped");
                if (eqArr != null) {
                    for (int i = 0; i < eqArr.length(); i++) {
                        JSONObject o = eqArr.optJSONObject(i);
                        if (o == null) continue;
                        int slot = o.optInt("slot", -1);
                        if (slot >= 0 && slot < 8) {
                            EquipEntry e = new EquipEntry();
                            e.slot = slot;
                            e.uid = o.optInt("uid", 0);
                            e.id = o.optString("id", "");
                            e.enh = o.optInt("enh", 0);
                            e.locked = o.optBoolean("lock", false);
                            equipped[slot] = e;
                        }
                    }
                }
                JSONArray invArr = r.optJSONArray("inventory");
                if (invArr != null) {
                    for (int i = 0; i < invArr.length(); i++) {
                        JSONObject o = invArr.optJSONObject(i);
                        if (o == null) continue;
                        BagEntry b = new BagEntry();
                        b.uid = o.optInt("uid", 0);
                        b.id = o.optString("id", "");
                        b.qty = o.optInt("qty", 1);
                        b.enh = o.optInt("enh", 0);
                        b.locked = o.optBoolean("lock", false);
                        b.isNew = o.optBoolean("new", false);
                        bagItems.add(b);
                    }
                }
            }

            String stJson = NativeExpansion.nativeGetRpgStatsJson();
            if (stJson != null && !stJson.isEmpty()) {
                JSONObject s = new JSONObject(stJson);
                level = s.optInt("level", 1);
                hp = s.optInt("hp", 120);
                maxHp = s.optInt("maxHp", 120);
                mp = s.optInt("mp", 80);
                maxMp = s.optInt("maxMp", 80);
                atk = s.optInt("atk", 32);
                def = s.optInt("def", 10);
                critPct = s.optInt("critPct", 16);
                critDmgPct = s.optInt("critDmgPct", 165);
                aspdPct = s.optInt("aspdPct", 0);
                mspdPct = s.optInt("mspdPct", 0);
                dodgePct = s.optInt("dodgePct", 5);
                lifestealPct = s.optInt("lifestealPct", 0);
                bloodMoonSetCount = s.optInt("bloodMoonSetCount", 0);
                combatPower = s.optInt("combatPower", 0);
                money = s.optInt("money", 0);
                stones = s.optInt("stones", 0);
                bagUsed = s.optInt("bagUsed", bagItems.size());
                bagMax = s.optInt("bagMax", 40);
                pendingCount = s.optInt("pendingCount", 0);
                passiveAnhNguyet = s.optBoolean("passiveAnhNguyet", passiveAnhNguyet);
                showVisuals = s.optBoolean("showVisuals", showVisuals);
            }
        } catch (Exception ignored) {}

        if (eqRenderer != null) eqRenderer.syncFromNative();
    }

    /** Returns true if RPG state mutated (caller should save progress). */
    public boolean onTouch(ItemIconAtlas atlas, EquipmentRenderer eqRenderer, float lx, float ly, boolean down) {
        if (!open) return false;
        if (enhancement.open) {
            boolean mutated = enhancement.onTouch(lx, ly, down);
            if (mutated) refreshFromNative(eqRenderer);
            return mutated;
        }
        if (tooltip.open) {
            int act = tooltip.onTouch(lx, ly, down);
            if (act == ItemTooltip.ACT_PRIMARY) {
                if (UnifiedEconomyBridge.isEnabled()) {
                    String jid = UnifiedEconomyBridge.resolveActiveJourneyId();
                    int rc = tooltip.fromEquipped
                            ? UnifiedEconomyBridge.unequipSlotIfEnabled(UnifiedEconomyBridge.nextTxId("unequip"), jid, tooltip.slotIdx)
                            : (tooltip.itemId != null && tooltip.itemId.contains("pot")
                                ? UnifiedEconomyBridge.usePotionIfEnabled(UnifiedEconomyBridge.nextTxId("potion"), jid, tooltip.itemId, 1, 100, 0, 100, null)
                                : UnifiedEconomyBridge.equipItemIfEnabled(UnifiedEconomyBridge.nextTxId("equip"), jid, tooltip.uid));
                    if (rc != UnifiedEconomyBridge.ERR_OK) {
                        tooltip.close();
                        return false;
                    }
                }
                boolean ok;
                if (tooltip.fromEquipped) ok = NativeExpansion.nativeRpgUnequip(tooltip.slotIdx);
                else ok = NativeExpansion.nativeRpgUseItem(tooltip.uid);
                tooltip.close();
                if (ok) refreshFromNative(eqRenderer);
                return ok;
            } else if (act == ItemTooltip.ACT_ENHANCE) {
                int target = tooltip.fromEquipped ? tooltip.slotIdx : tooltip.uid;
                enhancement.show(tooltip.fromEquipped, target, tooltip.itemId, tooltip.enhanceLevel);
                tooltip.close();
                return false;
            } else if (act == ItemTooltip.ACT_LOCK) {
                int target = tooltip.fromEquipped ? tooltip.slotIdx : tooltip.uid;
                boolean ok = NativeExpansion.nativeRpgToggleLock(tooltip.fromEquipped, target);
                tooltip.close();
                if (ok) refreshFromNative(eqRenderer);
                return ok;
            } else if (act == ItemTooltip.ACT_SALVAGE) {
                if (UnifiedEconomyBridge.isEnabled()) {
                    String jid = UnifiedEconomyBridge.resolveActiveJourneyId();
                    int rc = UnifiedEconomyBridge.salvageItemIfEnabled(UnifiedEconomyBridge.nextTxId("salvage"), jid, tooltip.uid);
                    if (rc != UnifiedEconomyBridge.ERR_OK) {
                        tooltip.close();
                        return false;
                    }
                }
                String res = NativeExpansion.nativeRpgSalvage(tooltip.uid);
                tooltip.close();
                refreshFromNative(eqRenderer);
                return res != null && res.contains("\"succeeded\":true");
            }
            return false;
        }

        if (!down) return false;

        if (btnClose.contains(lx, ly)) {
            open = false;
            return false;
        }
        if (btnSort.contains(lx, ly)) {
            NativeExpansion.nativeRpgSort();
            refreshFromNative(eqRenderer);
            return true;
        }
        if (btnToggleVis.contains(lx, ly)) {
            NativeExpansion.nativeRpgToggleVisuals();
            refreshFromNative(eqRenderer);
            return true;
        }
        if (pendingCount > 0 && btnClaimPending.contains(lx, ly)) {
            if (UnifiedEconomyBridge.isEnabled()) {
                String jid = UnifiedEconomyBridge.resolveActiveJourneyId();
                int rc = UnifiedEconomyBridge.claimPendingRewardsIfEnabled(UnifiedEconomyBridge.nextTxId("claim_pending"), jid);
                if (rc != UnifiedEconomyBridge.ERR_OK) {
                    return false;
                }
            }
            NativeExpansion.nativeRpgClaimPending();
            refreshFromNative(eqRenderer);
            return true;
        }

        for (int i = 0; i < 6; i++) {
            if (tabRects[i].contains(lx, ly)) {
                activeTab = i;
                return false;
            }
        }

        for (int s = 0; s < 8; s++) {
            if (eqSlotRects[s].contains(lx, ly) && equipped[s] != null) {
                EquipEntry eq = equipped[s];
                tooltip.show(true, s, eq.uid, eq.id, 1, eq.enh, eq.locked, "", 0);
                return false;
            }
        }

        for (int i = 0; i < bagCellRects.size() && i < filteredBag.size(); i++) {
            if (bagCellRects.get(i).contains(lx, ly)) {
                BagEntry b = filteredBag.get(i);
                ItemIconAtlas.ItemMeta meta = atlas.getMeta(b.id);
                String cmpId = "";
                int cmpEnh = 0;
                if (meta != null && meta.slot >= 0 && meta.slot < 8 && equipped[meta.slot] != null) {
                    cmpId = equipped[meta.slot].id;
                    cmpEnh = equipped[meta.slot].enh;
                }
                tooltip.show(false, meta != null ? meta.slot : -1, b.uid, b.id, b.qty, b.enh, b.locked, cmpId, cmpEnh);
                return false;
            }
        }
        return false;
    }

    public void render(Canvas c, ItemIconAtlas atlas, AnimationRegistry animReg,
                       EquipmentRenderer eqRenderer, int worldW, long nowMs) {
        if (!open) return;

        // Backdrop
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xD8060810);
        c.drawRect(0f, 0f, worldW, 240f, p);

        float margin = 8f;
        panel.set(margin, margin, worldW - margin, 240f - margin);
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panel);
            kit.drawDivider(c, panel.left + 14f, panel.right - 14f, panel.top + 20f, 5f);
            kit.drawIconFit(c, "ico_bag", panel.left + 14f, panel.top + 12f, 12f, 245);
        } else {
            p.setColor(0xF4101320);
            c.drawRoundRect(panel, 7f, 7f, p);
        }
        p.setStyle(Paint.Style.FILL);

        // Header bar
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(8.8f);
        p.setColor(0xFFFFE6A3);
        c.drawText("TÚI ĐỒ & TRANG BỊ", panel.left + (kit.isReady() ? 22f : 8f), panel.top + 14.5f, p);

        p.setTextSize(7.1f);
        p.setColor(0xFFF5E6C8);
        c.drawText("Xu: " + money + "   |   Huyết Thạch: " + stones + "   |   Ô: " + bagUsed + "/" + bagMax,
                panel.left + 148f, panel.top + 14.5f, p);

        btnClose.set(panel.right - 23f, panel.top + 3.5f, panel.right - 5f, panel.top + 21.5f);
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", btnClose, 248);
            kit.drawIconFit(c, "ico_close", btnClose.centerX(), btnClose.centerY(), 10.5f, 245);
        } else {
            p.setColor(0xFF4C1322);
            c.drawRoundRect(btnClose, 3f, 3f, p);
            p.setColor(0xFFFCA5A5);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.2f);
            c.drawText("X", btnClose.centerX(), btnClose.centerY() + 2.8f, p);
        }

        // === LEFT COLUMN: Hero Preview + 8 Equipment Slots + Stats ===
        float leftW = Math.min(182f, panel.width() * 0.42f);
        float lx0 = panel.left + 6f;
        float ly0 = panel.top + 22f;

        p.setColor(0xCC161B2A);
        c.drawRoundRect(lx0, ly0, lx0 + leftW, panel.bottom - 6f, 5f, 5f, p);

        // 8 Equipment slots: 4 on left, 4 on right of Hero preview
        float slotSize = 24f;
        float colL = lx0 + 6f;
        float colR = lx0 + leftW - 6f - slotSize;
        for (int s = 0; s < 8; s++) {
            float sx = (s < 4) ? colL : colR;
            float sy = ly0 + 6f + (s % 4) * (slotSize + 4f);
            eqSlotRects[s].set(sx, sy, sx + slotSize, sy + slotSize);
            EquipEntry eq = equipped[s];
            ItemIconAtlas.ItemMeta m = (eq != null) ? atlas.getMeta(eq.id) : null;
            atlas.drawSlotBox(c, sx, sy, slotSize, m != null ? m.rarity : 0, false, m != null);
            if (m != null) {
                atlas.drawIcon(c, m.icon, sx + 2f, sy + 2f, slotSize - 4f);
                if (eq.enh > 0) {
                    p.setTextAlign(Paint.Align.RIGHT);
                    p.setTextSize(5.8f);
                    p.setColor(0xFFFDE047);
                    c.drawText("+" + eq.enh, sx + slotSize - 2f, sy + slotSize - 2f, p);
                }
            } else {
                p.setTextAlign(Paint.Align.CENTER);
                p.setTextSize(5.0f);
                p.setColor(0xFF64748B);
                c.drawText(ItemIconAtlas.slotName(s), sx + slotSize * 0.5f, sy + slotSize * 0.5f + 2f, p);
            }
        }

        // Hero HD preview in center with live EquipmentRenderer layers
        float heroCx = lx0 + leftW * 0.5f;
        float heroCy = ly0 + 82f;
        if (eqRenderer != null) {
            eqRenderer.drawBehindHero(c, atlas, heroCx, heroCy, 1, NativeExpansion.HERO_IDLE, nowMs);
        }
        AnimationRegistry.AnimClip idleClip = (animReg != null) ? animReg.getClip("hero", "idle") : null;
        if (idleClip != null && idleClip.sheet != null && !idleClip.sheet.isRecycled()) {
            int f = (int) ((nowMs / 150L) % Math.max(1, idleClip.frameCount));
            int gx = (f % idleClip.columns) * idleClip.frameWidth;
            int gy = (f / idleClip.columns) * idleClip.frameHeight;
            float sc = 0.62f;
            float dw = idleClip.frameWidth * sc;
            float dh = idleClip.frameHeight * sc;
            android.graphics.Rect src = new android.graphics.Rect(gx, gy, gx + idleClip.frameWidth, gy + idleClip.frameHeight);
            RectF dst = new RectF(heroCx - idleClip.anchorX * sc, heroCy - idleClip.anchorY * sc,
                    heroCx - idleClip.anchorX * sc + dw, heroCy - idleClip.anchorY * sc + dh);
            c.drawBitmap(idleClip.sheet, src, dst, p);
        }
        if (eqRenderer != null) {
            eqRenderer.drawInFrontOfHero(c, atlas, heroCx, heroCy, 1, NativeExpansion.HERO_IDLE, nowMs);
        }

        // Toggle Visuals button
        btnToggleVis.set(heroCx - 40f, ly0 + 95f, heroCx + 40f, ly0 + 111f);
        if (kit.isReady()) {
            kit.drawTab(c, btnToggleVis, showVisuals);
        } else {
            p.setColor(showVisuals ? 0xFF1E3A5F : 0xFF334155);
            c.drawRoundRect(btnToggleVis, 3f, 3f, p);
        }
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(5.8f);
        p.setColor(0xFFE0F2FE);
        c.drawText(showVisuals ? "Hiện Đồ: BẬT" : "Hiện Đồ: TẮT", btnToggleVis.centerX(), btnToggleVis.centerY() + 2f, p);

        // Character Stats Summary block
        float stY = ly0 + 123f;
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.2f);
        p.setColor(0xFFF59E0B);
        c.drawText("Lực Chiến: " + combatPower + "   (Lv." + level + ")", lx0 + 8f, stY, p);
        p.setTextSize(6.2f);
        p.setColor(0xFFE2E8F0);
        c.drawText("ATK: " + atk + "   DEF: " + def + "   HP: " + hp + "/" + maxHp, lx0 + 8f, stY + 11f, p);
        c.drawText("MP: " + mp + "/" + maxMp + "   Chí mạng: " + critPct + "% (" + critDmgPct + "%)", lx0 + 8f, stY + 21f, p);
        c.drawText("Tốc đánh: +" + aspdPct + "%   Tốc chạy: +" + mspdPct + "%   Hút máu: " + lifestealPct + "%", lx0 + 8f, stY + 31f, p);
        p.setColor(bloodMoonSetCount >= 2 ? 0xFFFDA4AF : 0xFF94A3B8);
        c.drawText("Bộ Huyết Nguyệt: " + bloodMoonSetCount + "/2"
                + (passiveAnhNguyet ? "  •  Ảnh Nguyệt Trảm: MỞ" : ""), lx0 + 8f, stY + 42f, p);

        // === RIGHT COLUMN: 6 Tabs + 40-Slot Grid + Sort/Pending ===
        float rx0 = lx0 + leftW + 6f;
        float rw = panel.right - 6f - rx0;
        float tabW = (rw - 10f) / 6f;
        for (int i = 0; i < 6; i++) {
            float tx = rx0 + i * (tabW + 2f);
            tabRects[i].set(tx, ly0, tx + tabW, ly0 + 16f);
            if (kit.isReady()) {
                kit.drawTab(c, tabRects[i], activeTab == i);
            } else {
                p.setColor(activeTab == i ? 0xFF9F1239 : 0xFF1E2436);
                c.drawRoundRect(tabRects[i], 3f, 3f, p);
            }
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.0f);
            p.setColor(activeTab == i ? 0xFFFFFBEB : 0xFFCBD5E1);
            c.drawText(TAB_LABELS[i], tabRects[i].centerX(), tabRects[i].centerY() + 2.2f, p);
        }

        // Filter items for active tab
        filteredBag.clear();
        for (int i = 0; i < bagItems.size(); i++) {
            BagEntry b = bagItems.get(i);
            ItemIconAtlas.ItemMeta m = atlas.getMeta(b.id);
            if (activeTab == 0 || matchesTab(m, activeTab)) {
                filteredBag.add(b);
            }
        }

        // 8x5 = 40 slot grid
        int cols = 8;
        int rows = 5;
        float cellGap = 3f;
        float cellSize = Math.min((rw - (cols - 1) * cellGap) / cols, 28f);
        float gridY0 = ly0 + 19f;
        bagCellRects.clear();

        for (int idx = 0; idx < cols * rows; idx++) {
            int r = idx / cols;
            int col = idx % cols;
            float cx = rx0 + col * (cellSize + cellGap);
            float cy = gridY0 + r * (cellSize + cellGap);
            RectF cr = new RectF(cx, cy, cx + cellSize, cy + cellSize);
            if (idx < filteredBag.size()) {
                BagEntry b = filteredBag.get(idx);
                bagCellRects.add(cr);
                ItemIconAtlas.ItemMeta m = atlas.getMeta(b.id);
                atlas.drawSlotBox(c, cx, cy, cellSize, m != null ? m.rarity : 0, false, true);
                if (m != null) atlas.drawIcon(c, m.icon, cx + 2f, cy + 2f, cellSize - 4f);
                if (b.enh > 0) {
                    p.setTextAlign(Paint.Align.RIGHT);
                    p.setTextSize(5.5f);
                    p.setColor(0xFFFDE047);
                    c.drawText("+" + b.enh, cx + cellSize - 2f, cy + 7f, p);
                }
                if (b.qty > 1) {
                    p.setTextAlign(Paint.Align.RIGHT);
                    p.setTextSize(5.8f);
                    p.setColor(0xFFFFFFFF);
                    c.drawText("x" + b.qty, cx + cellSize - 2f, cy + cellSize - 2f, p);
                }
                if (b.locked) {
                    p.setColor(0xFFFDE047);
                    c.drawCircle(cx + 4.5f, cy + 4.5f, 2.2f, p);
                }
            } else {
                atlas.drawSlotBox(c, cx, cy, cellSize, 0, false, false);
            }
        }

        // Bottom controls: Sort + Claim Pending
        float botY = panel.bottom - 22f;
        btnSort.set(rx0, botY, rx0 + 64f, botY + 16f);
        if (kit.isReady()) {
            kit.drawButton(c, "btn_confirm", btnSort, false, false);
        } else {
            p.setColor(0xFF1E293B);
            c.drawRoundRect(btnSort, 3.5f, 3.5f, p);
        }
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.5f);
        p.setColor(0xFFFFF5E1);
        c.drawText("Sắp Xếp", btnSort.centerX(), btnSort.centerY() + 2.2f, p);

        if (pendingCount > 0) {
            btnClaimPending.set(rx0 + 70f, botY, rx0 + 188f, botY + 16f);
            if (kit.isReady()) {
                kit.drawButton(c, "btn_reward", btnClaimPending, false, false);
            } else {
                p.setColor(0xFFB45309);
                c.drawRoundRect(btnClaimPending, 3.5f, 3.5f, p);
            }
            p.setColor(0xFFFFFBEB);
            c.drawText("Nhận Thưởng Chờ (" + pendingCount + ")", btnClaimPending.centerX(), btnClaimPending.centerY() + 2.2f, p);
        } else {
            btnClaimPending.setEmpty();
        }

        // Render sub-overlays on top
        tooltip.render(c, atlas, worldW, bloodMoonSetCount);
        enhancement.render(c, atlas, worldW, money, stones);
    }

    private static boolean matchesTab(ItemIconAtlas.ItemMeta m, int tab) {
        if (m == null) return false;
        if (tab == 1) return "equipment".equals(m.category);
        if (tab == 2) return "consumable".equals(m.category);
        if (tab == 3) return "material".equals(m.category);
        if (tab == 4) return "scroll".equals(m.category);
        if (tab == 5) return "quest".equals(m.category);
        return true;
    }
}
