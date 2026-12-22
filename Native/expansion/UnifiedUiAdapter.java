package local.ns3.expansion;

import java.util.ArrayList;
import java.util.List;

/**
 * 4.0I Unified UI Decoupled Read-Only Data Adapters (Java 8).
 *
 * Bridges Base/B3, CDE (Swords & Skills), FG (Link Quests & Ounio Portal), and H (Bag & Shop)
 * into clean immutable/read-only UI snapshots.
 * - Never recomputes combat formulas in UI.
 * - Never fabricates currency, items, skill points, or unlocks.
 * - Gracefully marks unmerged parallel subsystems as locked with Vietnamese explanations.
 */
public final class UnifiedUiAdapter {
    public static final int WORLD_ORIGINAL_NS3 = 0;
    public static final int WORLD_HUYET_NGUYET = 1;

    public static final int CAT_WEAPON = 0;
    public static final int CAT_EQUIPMENT = 1;
    public static final int CAT_CONSUMABLE = 2;
    public static final int CAT_MATERIAL = 3;
    public static final int CAT_QUEST = 4;

    public static final int QUEST_MAIN = 0;
    public static final int QUEST_SIDE = 1;
    public static final int QUEST_HIDDEN = 2;
    public static final int QUEST_LINK = 3;

    public static final class HudSnapshot {
        public int worldMode = WORLD_HUYET_NGUYET;
        public int mapId = 101;
        public String mapNameVi = "Cổng Huyết Nguyệt";
        public int mapBannerAlpha = 0; // 0..255 transient banner
        public int level = 1;
        public int hp = 100;
        public int maxHp = 100;
        public int mp = 50;
        public int maxMp = 50;
        public int rage = 0;
        public int hpPotionCount = 0;
        public int mpPotionCount = 0;
        public int statusMask = 0;
        public boolean bossActive = false;
        public String bossNameVi = "";
        public int bossHp = 0;
        public int bossMaxHp = 1;
        public int bossPhase = 1;
        public boolean interactVisible = false;
        public String interactLabelVi = "";
        public int activeTrialArenaId = 0; // 0 or 201..204
        public int exp = 0;
        public int expNext = 100;
        public boolean rageUnlocked = true;
        public int linkCompletedCount = -1; // -1 hidden, 0..6 shown in tracker
        public boolean recoveryBlocked = false;
        public String activeHpPotId = "";
        public String activeMpPotId = "";
    }

    public static final class CharacterSnapshot {
        public String heroNameVi = "Hiroya";
        public int level = 1;
        public int exp = 0;
        public int expNext = 100;
        public int baseHp = 100;
        public int bonusHp = 0;
        public int baseMp = 50;
        public int bonusMp = 0;
        public int baseAtk = 20;
        public int bonusAtk = 0;
        public int baseDef = 10;
        public int bonusDef = 0;
        public int critPct = 5;
        public String equippedSwordNameVi = "Kiếm Katana";
        public String equippedArmorNameVi = "";
        public String equippedCloakNameVi = "";
        public String candidateNameVi = "";
        public int candidateDeltaAtk = 0;
        public int candidateDeltaDef = 0;
        public int candidateDeltaHp = 0;
        public int candidateDeltaMp = 0;
        public boolean hasComparison = false;
    }

    public static final class BagItemEntry {
        public String itemId = "";
        public String nameVi = "";
        public String descVi = "";
        public String iconKey = "";
        public int category = CAT_CONSUMABLE;
        public int rarity = 0;       // 0..4
        public int quantity = 1;
        public int enhanceLevel = 0; // 0..10
        public boolean equipped = false;
        public boolean canUse = false;
        public boolean canEquip = false;
        public boolean canSell = false;
        public boolean isQuestItem = false;
        public int sellPriceXu = 0;
    }

    public static final class BagShopSnapshot {
        public int xu = 0;
        public int huyetThach = 0;
        public int bagUsed = 0;
        public int bagMax = 40;
        public int pendingRewardsCount = 0;
        public boolean shopMode = false;
        public final List<BagItemEntry> items = new ArrayList<BagItemEntry>();
    }

    public static final class QuestEntry {
        public String questId = "";
        public String titleVi = "";
        public String objectiveVi = "";
        public String hintVi = "";
        public int group = QUEST_MAIN; // MAIN, SIDE, HIDDEN, LINK
        public boolean discovered = true;
        public boolean completed = false;
        public boolean tracked = false;
    }

    public static final class DialogueSnapshot {
        public boolean active = false;
        public boolean cutsceneMode = false;
        public String speakerNameVi = "";
        public String portraitKey = "";
        public String bodyTextVi = "";
        public int stepIndex = 0;
        public int stepTotal = 1;
        public boolean canSkip = true;
        public boolean canGoBack = false;
    }

    public static final class MapNodeEntry {
        public int mapId = 0;
        public int worldMode = WORLD_ORIGINAL_NS3;
        public String nameVi = "";
        public float normX = 0.5f; // 0..1 inside scroll parchment
        public float normY = 0.5f;
        public boolean discovered = false;
        public boolean isCurrent = false;
        public boolean isPortalOunio = false;
        public boolean hasNpc = false;
        public boolean hasShrine = false;
        public boolean hasShop = false;
        public boolean hasQuest = false;
        public boolean canFastTravel = false; // Strictly driven by gameplay rules
        public String lockReasonVi = "";
    }

    public static final class FeatureAvailability {
        public boolean cdeConnected = false;
        public boolean fgConnected = false;
        public boolean bagShopConnected = true;
        public boolean galleryAvailable = true;
        public boolean canSaveAndExit = true;
        public String cdeLockReasonVi = "Chưa mở khóa hệ thống Thần Kiếm & Chiêu Thức.";
    }

    public final HudSnapshot hud = new HudSnapshot();
    public final CharacterSnapshot character = new CharacterSnapshot();
    public final BagShopSnapshot bagShop = new BagShopSnapshot();
    public final List<QuestEntry> quests = new ArrayList<QuestEntry>();
    public final DialogueSnapshot dialogue = new DialogueSnapshot();
    public final List<MapNodeEntry> mapNodes = new ArrayList<MapNodeEntry>();
    public final FeatureAvailability features = new FeatureAvailability();

    public UnifiedUiAdapter() {
        seedDualWorldTopology();
    }

    /**
     * Populates static geographical topology for the Dual-World Map (Original NS3 + Ounio Portal + Huyet Nguyet).
     * All nodes start LOCKED/UNDISCOVERED except Map 1 / Map 101 until real gameplay progress updates them.
     */
    private void seedDualWorldTopology() {
        mapNodes.clear();
        // Left Realm: Ninja School 3 (Original World)
        addNode(1, WORLD_ORIGINAL_NS3, "Làng Hirosaki", 0.14f, 0.72f, true, false, true, false, true, true, "");
        addNode(5, WORLD_ORIGINAL_NS3, "Làng Oshin", 0.21f, 0.54f, false, false, true, false, true, false, "Khám phá qua tuyến nhiệm vụ gốc");
        addNode(8, WORLD_ORIGINAL_NS3, "Làng Echigo", 0.27f, 0.36f, false, false, true, false, true, false, "Khám phá qua tuyến nhiệm vụ gốc");
        addNode(11, WORLD_ORIGINAL_NS3, "Rừng Sương Mù", 0.33f, 0.62f, false, false, false, true, false, false, "Mở sau khi vượt Echigo");
        addNode(14, WORLD_ORIGINAL_NS3, "Cổng Ounio (Map 14)", 0.45f, 0.56f, false, true, true, true, false, true, "Hoàn thành chuỗi hậu Mumutaro");

        // Right Realm: Huyet Nguyet HD (Map 101..112)
        addNode(101, WORLD_HUYET_NGUYET, "Cổng Huyết Nguyệt (Map 101)", 0.55f, 0.56f, true, true, true, true, false, true, "");
        addNode(102, WORLD_HUYET_NGUYET, "Làng Phong Nguyệt", 0.65f, 0.69f, false, false, true, true, true, true, "Bước qua Cổng Huyết Nguyệt");
        addNode(103, WORLD_HUYET_NGUYET, "Rừng Lá Máu", 0.68f, 0.48f, false, false, false, true, false, false, "Mở từ Làng Phong Nguyệt");
        addNode(105, WORLD_HUYET_NGUYET, "Sào Huyệt Nhện", 0.76f, 0.76f, false, false, false, true, false, false, "Vượt Hang Nhện Quỷ");
        addNode(109, WORLD_HUYET_NGUYET, "Đền Phong Ấn", 0.78f, 0.60f, false, false, true, true, false, true, "Thu thập đủ ấn phong ấn");
        addNode(112, WORLD_HUYET_NGUYET, "Lãnh Địa Sói Thần", 0.82f, 0.36f, false, false, false, true, false, false, "Phá phong ấn Đền Phong Ấn");
    }

    private void addNode(int mapId, int world, String name, float nx, float ny,
                         boolean discovered, boolean portalOunio,
                         boolean npc, boolean shrine, boolean shop, boolean quest, String lockReason) {
        MapNodeEntry n = new MapNodeEntry();
        n.mapId = mapId;
        n.worldMode = world;
        n.nameVi = name;
        n.normX = nx;
        n.normY = ny;
        n.discovered = discovered;
        n.isPortalOunio = portalOunio;
        n.hasNpc = npc;
        n.hasShrine = shrine;
        n.hasShop = shop;
        n.hasQuest = quest;
        n.lockReasonVi = lockReason;
        mapNodes.add(n);
    }

    public void syncFromExpansionRenderData(int[] renderData, int activeWorldMapId, boolean inExpansionWorld) {
        if (renderData == null || renderData.length < 28) return;
        hud.worldMode = inExpansionWorld ? WORLD_HUYET_NGUYET : WORLD_ORIGINAL_NS3;
        hud.mapId = activeWorldMapId;
        hud.hp = Math.max(0, renderData[4]);
        hud.maxHp = Math.max(1, renderData[5]);
        hud.mp = Math.max(0, renderData[6]);
        hud.maxMp = Math.max(1, renderData[7]);
        hud.level = Math.max(1, renderData[8]);
        hud.hpPotionCount = UnifiedEconomyBridge.getTotalHpPotionsSafe(renderData[11]);
        hud.mpPotionCount = UnifiedEconomyBridge.getTotalMpPotionsSafe(renderData[12]);
        hud.rage = Math.max(0, Math.min(100, renderData[25]));

        character.level = hud.level;
        character.baseHp = hud.maxHp;
        character.baseMp = hud.maxMp;

        for (int i = 0; i < mapNodes.size(); i++) {
            MapNodeEntry n = mapNodes.get(i);
            n.isCurrent = (n.mapId == activeWorldMapId);
            if (n.isCurrent) {
                n.discovered = true;
                hud.mapNameVi = n.nameVi;
            }
        }
    }

    /**
     * 4.0HI Fix1: Decoupled Original NS3 (Maps 0..22) live HUD/Character/Map sync.
     * Does NOT require ExpansionEngine to be initialized.
     */
    private final BagItemEntry quickHp = quickGroup(true), quickMp = quickGroup(false);
    private static BagItemEntry quickGroup(boolean hp) {
        BagItemEntry e = new BagItemEntry();
        e.itemId = hp ? "pot_hp_quick" : "pot_mp_quick";
        e.iconKey = hp ? "ico_pot_hp" : "ico_pot_mp";
        e.nameVi = hp ? "Bình HP" : "Bình MP";
        e.descVi = "Tổng các cỡ bình. Dùng như nút nhanh.";
        e.canUse = true;
        return e;
    }
    public void syncFromOriginalWorld(int mapId, int level, int hp, int maxHp, int mp, int maxMp,
                                      int exp, int expNext, int xu, int hpPotions, int mpPotions,
                                      int linkCompleted, boolean recoveryBlocked,
                                      boolean interactVisible, String interactLabelVi) {
        hud.worldMode = WORLD_ORIGINAL_NS3;
        hud.mapId = mapId;
        hud.level = Math.max(1, level);
        hud.hp = Math.max(0, hp);
        hud.maxHp = Math.max(1, maxHp);
        hud.mp = Math.max(0, mp);
        hud.maxMp = Math.max(1, maxMp);
        hud.exp = Math.max(0, exp);
        hud.expNext = Math.max(1, expNext);
        hud.rage = 0;
        hud.rageUnlocked = false;
        hud.hpPotionCount = Math.max(0, hpPotions);
        hud.mpPotionCount = Math.max(0, mpPotions);
        hud.linkCompletedCount = linkCompleted;
        hud.recoveryBlocked = recoveryBlocked;
        hud.interactVisible = interactVisible;
        hud.interactLabelVi = (interactLabelVi != null) ? interactLabelVi : "";
        hud.bossActive = false;

        character.level = hud.level;
        character.exp = hud.exp;
        character.expNext = hud.expNext;
        character.baseHp = hud.maxHp;
        character.baseMp = hud.maxMp;
        bagShop.xu = Math.max(0, xu);
        quickHp.quantity = hud.hpPotionCount;
        quickMp.quantity = hud.mpPotionCount;
        bagShop.items.clear();
        if (quickHp.quantity > 0) bagShop.items.add(quickHp);
        if (quickMp.quantity > 0) bagShop.items.add(quickMp);

        String fallbackName = "Ninja School 3 · Bản đồ " + mapId;
        if (mapId == 1 || mapId == 0) fallbackName = "Làng Hirosaki";
        else if (mapId == 5) fallbackName = "Làng Oshin";
        else if (mapId == 8) fallbackName = "Làng Echigo";
        else if (mapId == 11) fallbackName = "Rừng Sương Mù";
        else if (mapId == 14) fallbackName = "Phong Ấn Ounio (Map 14)";
        hud.mapNameVi = fallbackName;

        for (int i = 0; i < mapNodes.size(); i++) {
            MapNodeEntry n = mapNodes.get(i);
            n.isCurrent = (n.worldMode == WORLD_ORIGINAL_NS3 && n.mapId == mapId);
            if (n.isCurrent) {
                n.discovered = true;
                hud.mapNameVi = n.nameVi;
            }
        }
    }
}
