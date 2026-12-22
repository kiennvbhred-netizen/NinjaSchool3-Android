package local.ns3.expansion;

/**
 * 4.0CDE Fix4 — Shop Adapter (Java 8).
 * Converts the exact 3 elemental swords present in the original Ninja School 3 shop
 * (per 05_ORIGINAL_ITEM_DATABASE.csv) into quest-hint rows when UNIFIED_COMBAT_QA is active:
 *  - NS3_WPN_2: Loi Thien Kiem (12,000 Xu) -> Trial Arena 204 (swordId 4)
 *  - NS3_WPN_3: Han Bang Kiem  (45,000 Xu) -> Trial Arena 202 (swordId 2)
 *  - NS3_WPN_4: Hoa Long Kiem  (182,000 Xu) -> Trial Arena 203 (swordId 3, distinct from Skill key 3)
 *
 * Phong Kiem (NS3_WPN_NONE) is NOT in the original shop (4.0D Trial 201 quest reward only).
 * All other shop items remain purchasable, and legacy saves keep sword ownership intact.
 */
public final class SwordShopHintAdapter {
    public static final int MODE_PURCHASABLE = 0;
    public static final int MODE_QUEST_HINT = 1;
    public static final int MODE_ALREADY_OWNED = 2;

    public static final class ShopRowModel {
        public final String itemId;
        public final int mode;
        public final String displayMessageVi;
        public final int linkedArenaId;

        public ShopRowModel(String itemId, int mode, String displayMessageVi, int linkedArenaId) {
            this.itemId = itemId;
            this.mode = mode;
            this.displayMessageVi = displayMessageVi;
            this.linkedArenaId = linkedArenaId;
        }

        public boolean isBuyButtonEnabled() {
            return mode == MODE_PURCHASABLE;
        }
    }

    private SwordShopHintAdapter() {}

    public static ShopRowModel resolveShopRow(
            boolean unifiedCombatActive,
            String itemId,
            int ownedSwordsMask) {
        if (!unifiedCombatActive || itemId == null) {
            return new ShopRowModel(itemId == null ? "" : itemId, MODE_PURCHASABLE, "", 0);
        }

        // Exact 3 original shop elemental swords from 05_ORIGINAL_ITEM_DATABASE.csv
        if ("NS3_WPN_2".equals(itemId) || "shop_sword_thunder".equals(itemId)
                || "loi_thien_kiem".equals(itemId) || "weapon_loi_thien_kiem".equals(itemId)) {
            boolean owned = (ownedSwordsMask & (1 << 4)) != 0;
            return new ShopRowModel(
                    itemId,
                    owned ? MODE_ALREADY_OWNED : MODE_QUEST_HINT,
                    owned ? "Đã sở hữu Lôi Thiên Kiếm (có thể tái đấu Đấu trường 204)."
                          : "Gợi ý: Đốt Cổng Rễ Khô sau Rừng Sương Mù -> Đỉnh Thiên Lôi (204).",
                    204);
        }
        if ("NS3_WPN_3".equals(itemId) || "shop_sword_ice".equals(itemId)
                || "han_bang_kiem".equals(itemId) || "weapon_han_bang_kiem".equals(itemId)) {
            boolean owned = (ownedSwordsMask & (1 << 2)) != 0;
            return new ShopRowModel(
                    itemId,
                    owned ? MODE_ALREADY_OWNED : MODE_QUEST_HINT,
                    owned ? "Đã sở hữu Hàn Băng Kiếm (có thể tái đấu Đấu trường 202)."
                          : "Gợi ý: Tìm Mảnh Băng Cổ ở Hồ Nguyệt -> Động Băng Vĩnh Cửu (202).",
                    202);
        }
        if ("NS3_WPN_4".equals(itemId) || "shop_sword_fire".equals(itemId)
                || "hoa_long_kiem".equals(itemId) || "weapon_hoa_long_kiem".equals(itemId)) {
            boolean owned = (ownedSwordsMask & (1 << 3)) != 0;
            return new ShopRowModel(
                    itemId,
                    owned ? MODE_ALREADY_OWNED : MODE_QUEST_HINT,
                    owned ? "Đã sở hữu Hỏa Long Kiếm (có thể tái đấu Đấu trường 203)."
                          : "Gợi ý: Mang Hàn Băng Kiếm tới Lõi Núi Lửa -> Lò Rèn Hỏa Long (203).",
                    203);
        }

        return new ShopRowModel(itemId, MODE_PURCHASABLE, "", 0);
    }
}
