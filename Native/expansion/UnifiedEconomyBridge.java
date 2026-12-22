package local.ns3.expansion;

import java.util.concurrent.atomic.AtomicLong;

/**
 * Java 8 JNI adapter for Đợt 4.0H — Hệ thống Kho đồ và Kinh tế chung.
 * 4.0BI Combined Fix1 (BUG-40BI-02): Full serialized transaction routing for shop buy/sell,
 * potion use, equip/unequip, enhance, salvage, pending rewards, and world switch.
 * Default product mode is OFF (enabled only when built with UNIFIED_ECONOMY_QA=1).
 * Never mutates save files when OFF or when B3 recovery is blocked, and NEVER falls back
 * to legacy write paths on ledger error.
 */
public final class UnifiedEconomyBridge {
    public static final int WORLD_ORIGINAL_NS3 = 0;
    public static final int WORLD_HUYET_NGUYET_HD = 1;

    public static final int ERR_OK = 0;
    public static final int ERR_FEATURE_DISABLED = 1;
    public static final int ERR_RECOVERY_BLOCKED = 2;
    public static final int ERR_INSUFFICIENT_XU = 6;
    public static final int ERR_INSUFFICIENT_BLOOD_STONE = 7;
    public static final int ERR_BAG_FULL = 9;
    public static final int ERR_ITEM_NOT_FOUND = 21;
    public static final int ERR_PROTECTED_ITEM = 10;
    public static final int ERR_JOURNEY_MISMATCH = 3;
    public static final int ERR_CONFLICT_REQUIRES_RESOLUTION = 18;
    public static final int ERR_ALREADY_FULL = 22;

    private static final Object TX_LOCK = new Object();
    private static final AtomicLong TX_SEQ = new AtomicLong(1L);

    private UnifiedEconomyBridge() {}

    public static String nextTxId(String op) {
        return "tx_" + (op != null ? op : "op") + "_" + TX_SEQ.getAndIncrement() + "_" + System.currentTimeMillis();
    }

    public static String resolveActiveJourneyId() {
        try {
            if (local.ns3.Game.unifiedJourneyEnabled) {
                String jid = local.ns3.Game.nativeGetActiveJourneyId();
                return (jid != null) ? jid.trim() : "";
            }
        } catch (Throwable ignored) {}
        return "legacy_b3_off";
    }

    public static String describeErrorVi(int code) {
        switch (code) {
            case ERR_OK: return "Thành công.";
            case ERR_FEATURE_DISABLED: return "Kinh tế chung đang tắt.";
            case ERR_RECOVERY_BLOCKED: return "Hệ thống lưu đang khóa phục hồi, tạm chặn giao dịch.";
            case ERR_INSUFFICIENT_XU: return "Không đủ Xu để thực hiện giao dịch.";
            case ERR_INSUFFICIENT_BLOOD_STONE: return "Không đủ Huyết Thạch.";
            case ERR_BAG_FULL: return "Túi đồ đã đầy (40/40 ô).";
            case ERR_ITEM_NOT_FOUND: return "Không tìm thấy vật phẩm hợp lệ.";
            case ERR_PROTECTED_ITEM: return "Vật phẩm nhiệm vụ/đặc biệt được bảo vệ.";
            case ERR_JOURNEY_MISMATCH: return "Sai hành trình (cô lập A/B), từ chối giao dịch.";
            case ERR_CONFLICT_REQUIRES_RESOLUTION: return "Phát hiện xung đột kho cũ — đã sao lưu và khóa gộp để bảo vệ dữ liệu.";
            case ERR_ALREADY_FULL: return "Chỉ số đã đầy, không tiêu hao bình.";
            default: return "Giao dịch không thành công (mã " + code + ").";
        }
    }

    public static boolean isEnabled() {
        try {
            return nativeIsEnabled();
        } catch (UnsatisfiedLinkError e) {
            return false;
        }
    }

    public static boolean startupRecoverIfEnabled() {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return true;
            if (local.ns3.Game.isJourneySaveBlocked()) return false;
            return nativeStartupRecover();
        }
    }

    public static int bindOrInitIfEnabled(String journeyId, long initialXu) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            if (journeyId == null || journeyId.trim().isEmpty()) return ERR_JOURNEY_MISMATCH;
            return nativeBindOrInitializeJourney(journeyId.trim(), nextTxId("bind"), Math.max(0L, initialXu));
        }
    }

    public static int buyItemIfEnabled(String txId, String journeyId, int worldCode, String itemId, int qty) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeBuyItem(txId, journeyId, worldCode, itemId, qty);
        }
    }

    /**
     * 4.0BK Fix1 (BUG-40BK-02): Single atomic shop purchase across UnifiedEconomyEngine + ExpansionEngine.
     * Pre-validates live Akane shop offer & bag space before mutating ledger, commits durably,
     * syncs Xu & bag, and rolls back BOTH sides on any failure.
     */
    public static String atomicShopBuyIfEnabled(String txId, String journeyId, int worldCode, String itemId, int qty) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) {
                return "{\"succeeded\":false,\"errorCode\":1,\"reason\":\"feature_disabled\"}";
            }
            if (local.ns3.Game.isJourneySaveBlocked()) {
                return "{\"succeeded\":false,\"errorCode\":2,\"reason\":\"recovery_blocked\"}";
            }
            if (journeyId == null || journeyId.trim().isEmpty()) {
                return "{\"succeeded\":false,\"errorCode\":8,\"reason\":\"journey_mismatch\"}";
            }
            String res = nativeAtomicShopBuy(txId, journeyId.trim(), worldCode, itemId, qty);
            return (res != null && !res.isEmpty()) ? res
                    : "{\"succeeded\":false,\"errorCode\":6,\"reason\":\"native_null\"}";
        }
    }

    public static int sellItemIfEnabled(String txId, String journeyId, int worldCode, String itemOrUid, int qty) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeSellItem(txId, journeyId, worldCode, itemOrUid, qty);
        }
    }

    public static int usePotionIfEnabled(String txId, String journeyId, String potionId,
                                         int hp, int maxHp, int mp, int maxMp, int[] outHpMp) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeUsePotion(txId, journeyId, potionId, hp, maxHp, mp, maxMp, outHpMp);
        }
    }

    public static int equipItemIfEnabled(String txId, String journeyId, long uid) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeEquipItem(txId, journeyId, uid);
        }
    }

    public static int unequipSlotIfEnabled(String txId, String journeyId, int slotIndex) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeUnequipSlot(txId, journeyId, slotIndex);
        }
    }

    public static int enhanceItemIfEnabled(String txId, String journeyId, long uidOrSlot, boolean isEquipped, float roll01) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeEnhanceItem(txId, journeyId, uidOrSlot, isEquipped, roll01);
        }
    }

    public static int salvageItemIfEnabled(String txId, String journeyId, long uid) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeSalvageItem(txId, journeyId, uid);
        }
    }

    public static int claimPendingRewardsIfEnabled(String txId, String journeyId) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeClaimPendingRewards(txId, journeyId);
        }
    }

    public static int syncWorldSwitchIfEnabled(String txId, String journeyId, int fromWorld, int toWorld) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeSyncWorldSwitch(txId, journeyId, fromWorld, toWorld);
        }
    }

    public static int onNewJourneyIsolatedIfEnabled(String newJourneyId, String txId) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeStartNewJourneyIsolated(newJourneyId, txId);
        }
    }

    public static int onRestoreArchivedJourneyIfEnabled(String targetJourneyId, String txId) {
        synchronized (TX_LOCK) {
            if (!isEnabled()) return ERR_FEATURE_DISABLED;
            if (local.ns3.Game.isJourneySaveBlocked()) return ERR_RECOVERY_BLOCKED;
            return nativeRestoreArchivedJourney(targetJourneyId, txId);
        }
    }

    public static native boolean nativeIsEnabled();
    public static native void nativeSetEnabled(boolean enabled);
    public static native boolean nativeStartupRecover();
    public static native int nativeBindOrInitializeJourney(String journeyId, String txId, long initialXu);
    public static native long nativeGetXuBalance();
    public static native long nativeGetBloodStoneBalance();
    public static native int nativeBuyItem(String txId, String journeyId, int worldCode, String itemId, int qty);
    public static native int nativeSellItem(String txId, String journeyId, int worldCode, String itemOrUid, int qty);
    public static native int nativeUsePotion(String txId, String journeyId, String potionId,
                                             int hp, int maxHp, int mp, int maxMp, int[] outHpMp);
    public static native int nativeEquipItem(String txId, String journeyId, long uid);
    public static native int nativeUnequipSlot(String txId, String journeyId, int slotIndex);
    public static native int nativeEnhanceItem(String txId, String journeyId, long uidOrSlot, boolean isEquipped, float roll01);
    public static native int nativeSalvageItem(String txId, String journeyId, long uid);
    public static native int nativeClaimPendingRewards(String txId, String journeyId);
    public static native int nativeSyncWorldSwitch(String txId, String journeyId, int fromWorld, int toWorld);
    public static native int nativeStartNewJourneyIsolated(String newJourneyId, String txId);
    public static native int nativeRestoreArchivedJourney(String targetJourneyId, String txId);
    public static native String nativeExportStateJson();
    public static native String nativeAtomicShopBuy(String txId, String journeyId, int worldCode, String itemId, int qty);
    public static native int nativeGetTotalHpPotionCount();
    public static native int nativeGetTotalMpPotionCount();
    public static native String nativeGetActiveQuickPotionId(boolean isHp);
    public static native int nativeSyncRmsPotions(String txId, String journeyId, int fromWorld, int toWorld, int[] rms6, long xu);

    public static int getTotalHpPotionsSafe(int fallback) {
        if (!isEnabled()) return fallback;
        try {
            int c = nativeGetTotalHpPotionCount();
            return c >= 0 ? c : fallback;
        } catch (Throwable ignored) { return fallback; }
    }

    public static int getTotalMpPotionsSafe(int fallback) {
        if (!isEnabled()) return fallback;
        try {
            int c = nativeGetTotalMpPotionCount();
            return c >= 0 ? c : fallback;
        } catch (Throwable ignored) { return fallback; }
    }

    public static String getActiveQuickPotionIdSafe(boolean isHp) {
        if (!isEnabled()) return isHp ? "pot_hp_small" : "pot_mp_small";
        try {
            String id = nativeGetActiveQuickPotionId(isHp);
            return (id != null && !id.isEmpty()) ? id : (isHp ? "AUTO_HP" : "AUTO_MP");
        } catch (Throwable ignored) { return isHp ? "AUTO_HP" : "AUTO_MP"; }
    }
}
