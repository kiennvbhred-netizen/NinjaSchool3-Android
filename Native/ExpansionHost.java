package local.ns3;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.os.SystemClock;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import local.ns3.expansion.AnimationController;
import local.ns3.expansion.AnimationRegistry;
import local.ns3.expansion.ArtGalleryOverlay;
import local.ns3.expansion.BossRenderer;
import local.ns3.expansion.CharacterRenderer;
import local.ns3.expansion.CombatControls;
import local.ns3.expansion.CombatHud;
import local.ns3.expansion.CombatRenderer;
import local.ns3.expansion.DamagePopup;
import local.ns3.expansion.EffectPool;
import local.ns3.expansion.EnvironmentAssets;
import local.ns3.expansion.EnvironmentRenderer;
import local.ns3.expansion.MapContent;
import local.ns3.expansion.MonsterRenderer;
import local.ns3.expansion.NativeExpansion;
import local.ns3.expansion.PixelArtAtlas;
import local.ns3.expansion.SaveManager;
import local.ns3.expansion.ItemIconAtlas;
import local.ns3.expansion.EquipmentRenderer;
import local.ns3.expansion.InventoryOverlay;
import local.ns3.expansion.RewardOverlay;
import local.ns3.expansion.SkillRenderer;
import local.ns3.expansion.SpriteAnimator;
import local.ns3.expansion.GraphicsSettings;
import local.ns3.expansion.VfxRegistry;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import org.json.JSONArray;
import org.json.JSONObject;
import local.ns3.expansion.MapAssetManager;
import local.ns3.expansion.MapNameBanner;
import local.ns3.expansion.MapTransitionRenderer;
import local.ns3.expansion.OriginalMotionHeroRenderer;
import local.ns3.expansion.ShopOverlay;
import local.ns3.expansion.SkillBookOverlay;
import local.ns3.expansion.SwordTrialOverlay;
import local.ns3.expansion.UnifiedCombatBridge;
import local.ns3.expansion.WorldMapOverlay;
import local.ns3.expansion.WorldRenderer;
import local.ns3.expansion.WeatherSystem;
import local.ns3.expansion.QuestUiState;
import local.ns3.expansion.QuestTrackerHud;
import local.ns3.expansion.QuestJournalOverlay;
import local.ns3.expansion.QuestDialogueOverlay;
import local.ns3.expansion.UnifiedUiHost;
import local.ns3.expansion.PostGameBridge;
import local.ns3.expansion.DifficultyChangeModal;
import local.ns3.expansion.UnifiedDifficultyBridge;
import local.ns3.expansion.PostGameWorldRenderer;
import local.ns3.expansion.PostGameForgeOverlay;
import local.ns3.expansion.QuestCutsceneOverlay;
import local.ns3.expansion.UiArtKit;

/**
 * Package-local host inside local.ns3 bridging Game.java, Controls, Hero/Remaster,
 * and the modular C++17 ExpansionEngine (v0.7 Dot 3: Combat Remastered).
 *
 * Performance optimization for Android 17 SwiftShader:
 * - Direct canvas rendering (eliminates double 854x480 off-screen software blit)
 * - Zero-allocation reusable JNI int[] buffer (nativeFillRenderData)
 * - Object-pooled VFX & DamagePopups, camera culling, HD/Classic effect budget
 */
final class ExpansionHost {
    private static final int[] PROP_SX = { 0, 64, 128, 176, 208, 272 };
    private static final int[] PROP_SW = { 64, 64, 48, 32, 64, 48 };
    private static final int HEADER_LEN = 44;

    private final Game game;
    private final SaveManager saveMgr;
    private final ItemIconAtlas itemAtlas = new ItemIconAtlas();
    private final EquipmentRenderer equipRenderer = new EquipmentRenderer();
    private final InventoryOverlay inventoryOverlay = new InventoryOverlay();
    private final RewardOverlay rewardOverlay = new RewardOverlay();
    private final RectF bagBtnRect = new RectF();
    private final RectF worldMapBtnRect = new RectF();
    private final MapAssetManager mapAssets = new MapAssetManager();
    private final WorldRenderer worldRenderer = new WorldRenderer();
    private final MapTransitionRenderer transitionRenderer = new MapTransitionRenderer();
    private final MapNameBanner mapNameBanner = new MapNameBanner();
    private final WorldMapOverlay worldMapOverlay = new WorldMapOverlay();
    private final ShopOverlay shopOverlay = new ShopOverlay();
    private final SkillBookOverlay skillBookOverlay = new SkillBookOverlay();
    private final SwordTrialOverlay swordTrialOverlay = new SwordTrialOverlay();
    private final UnifiedCombatBridge unifiedCombatBridge = new UnifiedCombatBridge();
    private final OriginalMotionHeroRenderer originalMotionHero = new OriginalMotionHeroRenderer();
    private final RectF skillBookMenuBtn = new RectF();
    private final RectF swordTrialMenuBtn = new RectF();
    private final int[] arenaExitSyncBuf = new int[UnifiedCombatBridge.ARENA_EXIT_SYNC_LEN];
    private final int[] skillUnlockCtxBuf = new int[8];
    private String lastBoundCdeJourneyKey = null;
    private float skillUnlockPollAcc = 0f;
    private final OriginalMotionHeroRenderer.PartEnhancer heroPartEnhancer = new OriginalMotionHeroRenderer.PartEnhancer() {
        @Override public Bitmap enhanceAndRegister(int partId, String assetPath, Bitmap raw) {
            Bitmap hdBmp = Remaster.enlarge(raw, false, assetPath);
            expHero.register(partId, assetPath, hdBmp);
            return hdBmp;
        }
        @Override public void beginHeroPass(Canvas canvas, int wx, int wy, int dirFlag, int poseId) {
            expHero.start(canvas, wx, wy, dirFlag, poseId, -1, 0, 0);
        }
        @Override public Bitmap resolveHeroPart(int partId, Bitmap hdBitmap, int left, int top, int width, int height) {
            return expHero.part(partId, hdBitmap, left, top, width, height);
        }
        @Override public float getHeadBobOffset(int headPartId) {
            return expHero.offset(headPartId);
        }
        @Override public void endHeroPass() {
            expHero.finish();
        }
    };
    private final QuestUiState questUiState = new QuestUiState();
    private final QuestTrackerHud questTrackerHud = new QuestTrackerHud();
    private final QuestJournalOverlay questJournalOverlay = new QuestJournalOverlay();
    private final QuestDialogueOverlay questDialogueOverlay = new QuestDialogueOverlay();
    private final QuestCutsceneOverlay questCutsceneOverlay = new QuestCutsceneOverlay();
    private int lastWorldWForUi = 427;
    private boolean worldMode = false;
    private int activeWorldMapId = 100;
    private int fadeAlphaPct = 0;
    private int bannerMs = 0;
    private String bannerTitle = "";
    private String bannerSubtitle = "";
    private String interactLabel = "";
    private String activeNpcId = "";
    private String lastNoticeText = "";
    private List<String> activeDialogueLines = null;
    private String activeDialoguePortraitKey = "npc";
    private final Set<Integer> openedChests = new HashSet<Integer>();
    private final Set<String> completedDiscoveries = new HashSet<String>();
    private String lastEnteredJourneyId = "";
    private long lastWorldStateSyncMs = 0L;
    private final MapContent mapContent = new MapContent();
    private final PixelArtAtlas atlas = new PixelArtAtlas();

    // v0.7 Dot 2 & Dot 3 modular subsystems
    private final AnimationRegistry animReg = new AnimationRegistry();
    private final AnimationController animCtrl = new AnimationController(animReg);
    private final EffectPool effectPool = new EffectPool();
    private final VfxRegistry vfxReg = new VfxRegistry();
    private long lastLifestealSpawnMs = 0L;
    private long lastHiganbanaSpawnMs = 0L;
    private long lastTerrainReactMs = 0L;
    private final GraphicsSettings gfxSettings = new GraphicsSettings();
    private final WeatherSystem weather = new WeatherSystem();
    private int bossBannerKind = 0;
    private float bossBannerAge = 0f;
    private float bossBannerMax = 1.6f;
    private final CharacterRenderer charRenderer = new CharacterRenderer();
    private final MonsterRenderer monsterRenderer = new MonsterRenderer();
    private final BossRenderer bossRenderer = new BossRenderer();
    private final CombatRenderer combatRenderer = new CombatRenderer();
    private final SkillRenderer skillRenderer = new SkillRenderer();
    private final CombatControls combatControls = new CombatControls();
    private final CombatHud combatHud = new CombatHud();
    private final DamagePopup damagePopup = new DamagePopup();

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pxPaint = new Paint();
    private final Paint hdPortraitPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final EnvironmentAssets envAssets = new EnvironmentAssets();
    private final EnvironmentRenderer envRenderer = new EnvironmentRenderer();
    private static final String[] GFX_LABELS = {"ĐH:Thấp", "ĐH:TB", "ĐH:Cao"};
    private int gfxQuality = EnvironmentRenderer.QUALITY_MED; // 0=Thap, 1=Trung binh (default), 2=Cao
    private final ArtGalleryOverlay artGallery = new ArtGalleryOverlay();
    private final SpriteAnimator[] previewAnims = {
        new SpriteAnimator(), new SpriteAnimator(), new SpriteAnimator(),
        new SpriteAnimator(), new SpriteAnimator()
    };
    private final RectF galleryBtnRect = new RectF();
    private final RectF gfxBtnRect = new RectF();
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final RectF uiTmpR = new RectF();
    private LinearGradient skyGrad;
    private LinearGradient horizonGrad;

    // Reused base-game Hero bitmaps for Classic mode
    private Bitmap heroHeadClassic, heroBodyClassic;
    private Bitmap heroHeadHi, heroBodyHi;
    private final Bitmap[] legs1 = new Bitmap[7], legs2 = new Bitmap[7];
    private int taps;
    void rememberPress(Controls pad) { taps |= readInputMask(pad); }
    private int heroHeadId = 9001, heroBodyId = 9002, heroLegsId = 9003;
    private final Hero expHero = new Hero();
    private boolean heroLoaded = false;

    boolean active = false;
    private boolean inDialogue = false;
    private int dialogueIdx = 0;
    private long lastFrameMs = 0L;
    private String toastText = "";
    private float toastTimer = 0f;
    private int lastZoneId = -1;
    private int lastBossPhase = 1;
    private boolean resumeMusicOnExit = false;

    // Zero-allocation reusable JNI render buffer
    private final int[] renderData = new int[4096];
    private final int[] camWorldState = new int[12];
    private final int[] dynWorldData = new int[1024];
    private int dynWorldLen = 0;
    private int activeCamY = 0;
    private int renderLen = 0;

    // Cached Boss HUD & Defeat state for touch routing
    private int bossHp, bossMaxHp, bossState, bossPhaseHud, bossWeakMs;
    private boolean bossIsSpiderQueen = false;
    private boolean bossIsAncientGuardian = false;
    private boolean bossIsWolfGod = false;
    private int lastWolfGodX = -1;
    private float domainCamBiasX = 0f;
    private int lastLoadedDomainMapId = -1;
    private boolean bossArenaEngaged = false;
    private int lastHeroDeadState = 0;
    private int lastInteractHint = 0;

    ExpansionHost(Game game) {
        this.game = game;
        this.saveMgr = new SaveManager(game);
        p.setTypeface(Typeface.DEFAULT_BOLD);
        pxPaint.setFilterBitmap(false);
        pxPaint.setDither(false);
        hdPortraitPaint.setDither(true);

    }

    private void ensureHeroAssets() {
        if (heroLoaded) return;
        heroHeadClassic = decodeAsset("cp/ch0.png");
        heroBodyClassic = decodeAsset("cp/cb1.png");

        if (heroHeadClassic != null) {
            heroHeadHi = Remaster.enlarge(heroHeadClassic, false, "cp/ch0.png");
            expHero.register(heroHeadId, "cp/ch0.png", heroHeadHi);
        }
        if (heroBodyClassic != null) {
            heroBodyHi = Remaster.enlarge(heroBodyClassic, false, "cp/cb1.png");
            expHero.register(heroBodyId, "cp/cb1.png", heroBodyHi);
        }
        for (int i = 0; i < legs1.length; i++) {
            String path = "cp/cl" + (i + 1) + ".png";
            legs1[i] = decodeAsset(path);
            if (legs1[i] != null) {
                legs2[i] = Remaster.enlarge(legs1[i], false, path);
                expHero.register(heroLegsId + i, path, legs2[i]);
            }
        }
        heroLoaded = true;
    }

    private Bitmap decodeAsset(String path) {
        try (InputStream in = game.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    private String readAssetText(String path) {
        try (InputStream in = game.getAssets().open(path)) {
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) bos.write(buf, 0, n);
            return bos.toString("UTF-8");
        } catch (Exception ignored) {
            return "";
        }
    }

    void initUnifiedCombatIfActive() {
        if (!game.unifiedCombatActive) return;
        unifiedCombatBridge.initIfActive(true, game.getAssets(),
            readAssetText("expansion/cde/swords_40d.json"),
            readAssetText("expansion/cde/sword_trials_40d.json"),
            readAssetText("expansion/cde/skills_40e.json"),
            readAssetText("expansion/cde/balance_40cde.json"));
        ensureUnifiedCombatJourneyBound();
        originalMotionHero.loadIfNeeded(game.getAssets(), heroPartEnhancer);
        skillBookOverlay.setVisible(false);
        swordTrialOverlay.setVisible(false);
    }

    // 4.0BI Fix1 (BUG-40BI-06 + Codex:320): Event-driven journey bind state — ZERO per-frame I/O.
    private volatile boolean cdeJourneyBindDirty = true;
    private volatile boolean cdeJourneyBoundOk = false;
    private volatile boolean lastObservedRecoveryBlocked = false;
    private volatile boolean lastTwoSourceIdentityVerified = false;
    private volatile int lastUnifiedUiViewportW = -1;
    private boolean map101Cs00Notified = false;
    private boolean map101ToriiNotified = false;
    private boolean map101LaoMocSuNotified = false;

    /** Separates local progress permission from two-source identity verification (Codex:320). */
    public static boolean canUseLocalProgressForSaveClass(int saveCls) {
        // SaveClassification: 0=A,1=B,2=C,3=D(unverified),4=E(verified),5=F(diff),6=G,7=H(corrupt),8=I(verified),9=J(unverified),10=K,11=L(new)
        return saveCls >= 0 && saveCls != 7;
    }

    /** True ONLY when B3 explicitly verified both Original + HD belong to the exact same journey (CASE_E or CASE_I). */
    public static boolean isTwoSourceIdentityVerifiedForSaveClass(int saveCls) {
        return saveCls == 4 || saveCls == 8;
    }

    public boolean isLastTwoSourceIdentityVerified() {
        return lastTwoSourceIdentityVerified;
    }

    public void invalidateJourneyBindState(String reason) {
        cdeJourneyBindDirty = true;
        cdeJourneyBoundOk = false;
        lastBoundCdeJourneyKey = "";
    }

    /**
     * 4.0BI Combined Fix1 (BUG-40BI-06 + Codex:320):
     * - Event-driven invalidation ONLY (never calls nativeInspectUnifiedSavePlan() in 60Hz draw loop).
     * - Immediate O(1) lock detection if Game.isJourneySaveBlocked() flips true.
     * - Caches ONLY successful bind; failures leave cdeJourneyBoundOk=false so retry succeeds cleanly.
     * - Separates local progress usage from two-source sync verification (never auto-confirms CASE_D/F/J).
     */
    void ensureUnifiedCombatJourneyBound() {
        if (!game.unifiedCombatActive || !unifiedCombatBridge.isInitialized()) return;
        final boolean b3On = Game.unifiedJourneyEnabled;
        final boolean lockedNow = b3On && Game.isJourneySaveBlocked();
        if (lockedNow != lastObservedRecoveryBlocked) {
            lastObservedRecoveryBlocked = lockedNow;
            cdeJourneyBindDirty = true;
            if (lockedNow) {
                cdeJourneyBoundOk = false;
                lastTwoSourceIdentityVerified = false;
                lastBoundCdeJourneyKey = "";
                unifiedCombatBridge.detachAndReset();
                return;
            }
        }
        if (!cdeJourneyBindDirty && cdeJourneyBoundOk) {
            return;
        }
        String saveRoot = game.getFilesDir().getAbsolutePath() + "/cde_progress";
        String jid;
        boolean localProgressAllowed;
        boolean twoSourceVerified;
        boolean locked = lockedNow;
        if (b3On) {
            String activeJid = null;
            int saveCls = -1;
            try {
                activeJid = Game.nativeGetActiveJourneyId();
                saveCls = Game.nativeInspectUnifiedSavePlan();
            } catch (Throwable ignored) {
                locked = true;
            }
            jid = (activeJid != null) ? activeJid.trim() : "";
            localProgressAllowed = !locked && !jid.isEmpty() && canUseLocalProgressForSaveClass(saveCls);
            twoSourceVerified = !locked && !jid.isEmpty() && isTwoSourceIdentityVerifiedForSaveClass(saveCls);
        } else {
            jid = "legacy_b3_off";
            localProgressAllowed = true;
            twoSourceVerified = false;
            locked = false;
        }
        lastTwoSourceIdentityVerified = twoSourceVerified;
        String key = (b3On ? "B3:" : "OFF:") + jid + ":" + (localProgressAllowed ? "L1" : "L0")
                + ":" + (twoSourceVerified ? "S1" : "S0") + ":" + (locked ? "B1" : "B0");
        if (!localProgressAllowed || locked || jid.isEmpty()) {
            unifiedCombatBridge.detachAndReset();
            cdeJourneyBoundOk = false;
            cdeJourneyBindDirty = false; // stays uncached so next event/retry re-attempts
            lastBoundCdeJourneyKey = "";
            return;
        }
        if (key.equals(lastBoundCdeJourneyKey) && cdeJourneyBoundOk) {
            cdeJourneyBindDirty = false;
            return;
        }
        unifiedCombatBridge.attachDurableStorage(saveRoot, jid, localProgressAllowed, locked);
        lastBoundCdeJourneyKey = key;
        cdeJourneyBoundOk = true;
        cdeJourneyBindDirty = false;
    }

    /**
     * 4.0CDE Fix5 (BUG-40CDE-F4-02): Consume exact post-arena HP (including 0), MP (including 0),
     * return map, and return (x,y) strictly once and sync into ExpansionEngine BEFORE resuming map tick & saving.
     */
    void syncPostArenaHeroStateIfPending() {
        if (!game.unifiedCombatActive || !unifiedCombatBridge.isInitialized()) return;
        if (UnifiedCombatBridge.nativeConsumeArenaExitHeroState(arenaExitSyncBuf)) {
            int retMap = arenaExitSyncBuf[0];
            int retX = arenaExitSyncBuf[1];
            int retY = arenaExitSyncBuf[2];
            int postHp = arenaExitSyncBuf[3];
            int postMp = arenaExitSyncBuf[4];
            boolean heroDead = arenaExitSyncBuf[5] != 0;
            NativeExpansion.nativeSyncHeroFromTrialArena(postHp, postMp, retMap, retX, retY, heroDead);
            renderLen = NativeExpansion.nativeFillRenderData(renderData);
            saveProgress();
        }
    }

    /**
     * 4.0CDE Fix5 (BUG-40CDE-F4-03): Evaluate real gameplay unlock conditions for skills 1/3/7/9
     * and monotonic world-milestone Skill Points from ExpansionEngine live progression.
     */
    void evaluateGameplaySkillUnlocksIfNeeded() {
        if (!game.unifiedCombatActive || !unifiedCombatBridge.isInitialized()) return;
        if (NativeExpansion.nativeFillSkillUnlockContext(skillUnlockCtxBuf) < 8) return;
        int newlyUnlocked = UnifiedCombatBridge.nativeEvaluateGameplaySkillUnlocks(
                skillUnlockCtxBuf[0] != 0,
                skillUnlockCtxBuf[1] != 0,
                skillUnlockCtxBuf[2] != 0,
                skillUnlockCtxBuf[3] != 0,
                skillUnlockCtxBuf[4] != 0,
                skillUnlockCtxBuf[5] != 0,
                skillUnlockCtxBuf[6],
                (skillUnlockCtxBuf[7] & (1 << 7)) != 0,
                skillUnlockCtxBuf[7]);
        if (newlyUnlocked != 0) {
            unifiedCombatBridge.refreshState(true);
            showToast("Đã lĩnh ngộ chiêu thức mới trong Sổ Chiêu Thức!", 2.2f);
        }
    }

    boolean isTrialArenaActive() {
        return game.unifiedCombatActive && unifiedCombatBridge.isTrialArenaActive();
    }

    boolean onArenaHudTouch(float lx, float ly) {
        if (!isTrialArenaActive()) return false;
        int hudAct = swordTrialOverlay.handleArenaHudTouch(lx, ly);
        if (hudAct == SwordTrialOverlay.ACT_INTERACT_PUZZLE) {
            boolean ok = UnifiedCombatBridge.nativeInteractPuzzle();
            unifiedCombatBridge.refreshState(true);
            unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
            showToast(ok ? "Đã kích hoạt cơ quan đấu trường!" : "Hãy tiến gần cơ quan và cầm đúng kiếm khắc chế.", 1.8f);
            return true;
        } else if (hudAct == SwordTrialOverlay.ACT_EXIT_ARENA) {
            UnifiedCombatBridge.nativeExitTrialArena();
            syncPostArenaHeroStateIfPending();
            evaluateGameplaySkillUnlocksIfNeeded();
            unifiedCombatBridge.refreshState(true);
            unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
            clearAllHeldInputs();
            showToast("Đã trở về bản đồ chính.", 1.6f);
            return true;
        }
        return false;
    }

    void enter() { enter(false); }

    void enter(boolean fromOunio) {
        if (active) return;
        if (game.view != null) game.view.pad.cancel();
        combatControls.cancelAll();
        game.keys.clear();
        resumeMusicOnExit = (game.music != null && game.music.isPlaying());
        if (resumeMusicOnExit) {
            try { game.music.pause(); } catch (Exception ignored) {}
        }
        NativeExpansion.nativeSetActive(true);
        local.ns3.expansion.Audio40K2Manager a40k2Enter = local.ns3.expansion.Audio40K2Manager.getOrCreate(game);
        if (a40k2Enter != null) a40k2Enter.onEnterExpansionWorld(activeWorldMapId > 0 ? activeWorldMapId : 101, false);

        ensureHeroAssets();
        mapContent.load(game, "expansion/huyet_nguyet/config/map_100_rung_huyet_nguyet.json");
        atlas.loadBloodForest(game);
        envAssets.init(game);
        animReg.loadAll(game, new OriginalHeroArt(expHero, heroHeadHi, heroBodyHi, legs2, heroHeadId, heroBodyId, heroLegsId));
        animCtrl.reset();
        effectPool.clear();
        vfxReg.load(game);
        combatRenderer.load(game);
        skillRenderer.load(game);
        lastLifestealSpawnMs = 0L;
        lastHiganbanaSpawnMs = 0L;
        lastTerrainReactMs = 0L;
        gfxSettings.load(game);
        gfxQuality = gfxSettings.gfxQuality;
        gfxSettings.open = false;
        inventoryOverlay.close();
        rewardOverlay.close();
        weather.clear();
        bossBannerKind = 0;
        bossBannerAge = 0f;
        combatControls.loadIcons(game);

        NativeExpansion.nativeEnterBloodForest(true);
        if (mapContent.rawJson != null && !mapContent.rawJson.isEmpty()) {
            NativeExpansion.nativeLoadMapJson(mapContent.rawJson);
        }
        String balJson = readAssetText("expansion/huyet_nguyet/config/combat_balance.json");
        if (!balJson.isEmpty()) {
            NativeExpansion.nativeLoadCombatJson(balJson);
        }
        itemAtlas.load(game.getAssets());
        UiArtKit.shared().load(game.getAssets());
        NativeExpansion.nativeLoadRpgConfigs(
                readAssetText("expansion/huyet_nguyet/config/items.json"),
                readAssetText("expansion/huyet_nguyet/config/equipment.json"),
                readAssetText("expansion/huyet_nguyet/config/equipment_sets.json"),
                readAssetText("expansion/huyet_nguyet/config/enhancement.json"),
                readAssetText("expansion/huyet_nguyet/config/loot_tables.json"));
        mapAssets.init(game);
        String manifestJ = readAssetText("expansion/huyet_nguyet/config/world_manifest.json");
        if (!manifestJ.isEmpty()) NativeExpansion.nativeLoadWorldManifest(manifestJ);
        String m101J = worldRenderer.loadMapFromAsset(game, 101, "expansion/huyet_nguyet/config/maps/map_101_cong_huyet_nguyet.json");
        String m102J = worldRenderer.loadMapFromAsset(game, 102, "expansion/huyet_nguyet/config/maps/map_102_lang_phong_nguyet.json");
        String m103J = worldRenderer.loadMapFromAsset(game, 103, "expansion/huyet_nguyet/config/maps/map_103_rung_la_mau.json");
        String m104J = worldRenderer.loadMapFromAsset(game, 104, "expansion/huyet_nguyet/config/maps/map_104_hang_nhen_quy.json");
        String m105J = worldRenderer.loadMapFromAsset(game, 105, "expansion/huyet_nguyet/config/maps/map_105_sao_huyet_nhen.json");
        String m106J = worldRenderer.loadMapFromAsset(game, 106, "expansion/huyet_nguyet/config/maps/map_106_thung_lung_suong.json");
        String m107J = worldRenderer.loadMapFromAsset(game, 107, "expansion/huyet_nguyet/config/maps/map_107_suoi_linh_hon.json");
        String m108J = worldRenderer.loadMapFromAsset(game, 108, "expansion/huyet_nguyet/config/maps/map_108_phe_tich_co.json");
        String m109J = worldRenderer.loadMapFromAsset(game, 109, "expansion/huyet_nguyet/config/maps/map_109_den_phong_an.json");
        String m110J = worldRenderer.loadMapFromAsset(game, 110, "expansion/huyet_nguyet/config/maps/map_110_hang_bi_mat.json");
        String m111J = worldRenderer.loadMapFromAsset(game, 111, "expansion/huyet_nguyet/config/maps/map_111_nui_huyet_nguyet.json");
        if (!m101J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m101J);
        if (!m102J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m102J);
        if (!m103J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m103J);
        if (!m104J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m104J);
        if (!m105J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m105J);
        if (!m106J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m106J);
        if (!m107J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m107J);
        if (!m108J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m108J);
        if (!m109J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m109J);
        if (!m110J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m110J);
        if (!m111J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m111J);
        String m112J = worldRenderer.loadMapFromAsset(game, 112, "expansion/huyet_nguyet/config/maps/map_112_lanh_dia_soi_than.json");
        if (!m112J.isEmpty()) NativeExpansion.nativeRegisterWorldMap(m112J);
        String shopJ = readAssetText("expansion/huyet_nguyet/config/shop_akane.json");
        if (!shopJ.isEmpty()) NativeExpansion.nativeLoadAkaneShop(shopJ);
        initUnifiedCombatIfActive();
        worldMapOverlay.close();
        shopOverlay.close();
        questJournalOverlay.close();
        questDialogueOverlay.close();
        questCutsceneOverlay.close();

        String quests36cJ = readAssetText("expansion/huyet_nguyet/config/quests/quests_36c.json");
        String dlgs36cJ = readAssetText("expansion/huyet_nguyet/config/quests/dialogues_36c.json");
        String cs36cJ = readAssetText("expansion/huyet_nguyet/config/quests/cutscenes_36c.json");
        if (!quests36cJ.isEmpty()) {
            NativeExpansion.nativeLoadQuestConfigs(quests36cJ, cs36cJ);
        }
        questUiState.loadStaticAssets(dlgs36cJ, cs36cJ);
        // 3.6D additive pack (Branch A Map 104-105 & Branch B Map 106-107, 22 quests + CS_05..CS_07)
        String quests36dJ = readAssetText("expansion/huyet_nguyet/config/quests/quests_36d.json");
        String dlgs36dJ = readAssetText("expansion/huyet_nguyet/config/quests/dialogues_36d.json");
        String cs36dJ = readAssetText("expansion/huyet_nguyet/config/quests/cutscenes_36d.json");
        if (!quests36dJ.isEmpty()) {
            NativeExpansion.nativeAppendQuestConfigs(quests36dJ, cs36dJ);
        }
        questUiState.appendStaticAssets(dlgs36dJ, cs36dJ);
        // 3.6E additive pack (Map 108-110 + Village Truth, 29 quests -> 65/93 total + CS_08..CS_10B)
        String quests36eJ = readAssetText("expansion/huyet_nguyet/config/quests/quests_36e.json");
        String dlgs36eJ = readAssetText("expansion/huyet_nguyet/config/quests/dialogues_36e.json");
        String cs36eJ = readAssetText("expansion/huyet_nguyet/config/quests/cutscenes_36e.json");
        if (!quests36eJ.isEmpty()) {
            NativeExpansion.nativeAppendQuestConfigs(quests36eJ, cs36eJ);
        }
        questUiState.appendStaticAssets(dlgs36eJ, cs36eJ);
        // 3.6F additive pack (Map 111-112 Finale + Post-Game, 28 quests -> 93/93 total + CS_11..CS_14)
        String quests36fJ = readAssetText("expansion/huyet_nguyet/config/quests/quests_36f.json");
        String dlgs36fJ = readAssetText("expansion/huyet_nguyet/config/quests/dialogues_36f.json");
        String cs36fJ = readAssetText("expansion/huyet_nguyet/config/quests/cutscenes_36f.json");
        if (!quests36fJ.isEmpty()) {
            NativeExpansion.nativeAppendQuestConfigs(quests36fJ, cs36fJ);
        }
        questUiState.appendStaticAssets(dlgs36fJ, cs36fJ);
        questJournalOverlay.close();
        questDialogueOverlay.close();
        questCutsceneOverlay.close();

        openedChests.clear();
        completedDiscoveries.clear();
        activeDialogueLines = null;
        activeNpcId = "";
        lastNoticeText = "";
        worldMode = false;
        activeWorldMapId = 100;
        SaveManager.LoadedSave loadedSave = null;
        invalidateJourneyBindState("enter");
        if (Game.unifiedJourneyEnabled) {
            String curJid = Game.nativeGetActiveJourneyId();
            postStateKey = "";
            postBound = false;
            diffModal.hide();
            if (UnifiedDifficultyBridge.isFeatureActive() && curJid!=null && !curJid.isEmpty() && !Game.isJourneySaveBlocked())
                UnifiedDifficultyBridge.nativeBindActiveJourney(curJid);
            if (curJid != null && !curJid.equals(lastEnteredJourneyId)) {
                android.util.Log.i("HuyetNguyetB3", "ExpansionHost.enter() journey switch -> " + curJid);
                lastEnteredJourneyId = curJid;
                map101Cs00Notified = false;
                map101ToriiNotified = false;
                map101LaoMocSuNotified = false;
            }
            if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                if (local.ns3.expansion.UnifiedEconomyBridge.startupRecoverIfEnabled()) {
                    String econJid = (curJid != null && !curJid.trim().isEmpty())
                            ? curJid.trim() : local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                    if (!fromOunio) game.syncOriginalPotions(econJid, new int[6]);
                }
            }
            if (Game.nativeIsActiveJourneyHdInitialized()) {
                loadedSave = saveMgr.loadAll();
            }
        } else {
            if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                if (local.ns3.expansion.UnifiedEconomyBridge.startupRecoverIfEnabled()) {
                    String econJid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                    if (!fromOunio) game.syncOriginalPotions(econJid, new int[6]);
                }
            }
            loadedSave = saveMgr.loadAll();
        }
        if (Game.unifiedUiActive) {
            UnifiedUiHost ui = getOrInitUnifiedUi();
            if (ui != null) {
                ui.onMapChanged(activeWorldMapId, mapContent != null ? mapContent.mapName : "Cổng Huyết Nguyệt");
            }
        }
        if (loadedSave != null) {
            if (loadedSave.worldProgressJson != null && !loadedSave.worldProgressJson.isEmpty()) {
                NativeExpansion.nativeImportWorldProgressJson(loadedSave.worldProgressJson);
            }
            if (loadedSave.fields != null) NativeExpansion.nativeApplySave(loadedSave.fields);
            NativeExpansion.nativeImportRpgJson(loadedSave.rpgJson != null ? loadedSave.rpgJson : "");
            NativeExpansion.nativeImportQuestSaveJson(loadedSave.questJson != null ? loadedSave.questJson : "");
        } else {
            // New player starts at Map 101 – Cong Huyet Nguyet
            NativeExpansion.nativeEnterWorldMap(101, fromOunio ? "p101_to_base" : "");
        }
        // A confirmed transit has its own landing point, independent of the last HD save.
        if (fromOunio && loadedSave != null) NativeExpansion.nativeEnterWorldMap(101, "p101_to_base");
        syncQuestStateAndCutscene();
        syncWorldStateFromNative(true);
        inventoryOverlay.close();
        rewardOverlay.close();
        equipRenderer.syncFromNative();
        String migRewards = NativeExpansion.nativeConsumeRecentRewardsJson();
        if (migRewards != null && !migRewards.isEmpty()) {
            rewardOverlay.showFromJson(migRewards);
        }

        artGallery.close();
        inDialogue = false;
        dialogueIdx = 0;
        lastZoneId = -1;
        lastBossPhase = 1;
        lastHeroDeadState = 0;
        lastInteractHint = 0;
        lastFrameMs = SystemClock.uptimeMillis();
        taps = 0;
        if (game.view != null) positionExpansionControls(game.view.pad, game.view.pad.width);
        active = true;
        if (!worldMode) showToast("Đã vào: " + mapContent.mapName, 2.5f);
    }

    void exitToBaseGame() {
        if (isTrialArenaActive()) {
            UnifiedCombatBridge.nativeExitTrialArena();
            syncPostArenaHeroStateIfPending();
        }
        if (!active) return;
        if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
            String econJid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
            local.ns3.expansion.UnifiedEconomyBridge.syncWorldSwitchIfEnabled(
                    local.ns3.expansion.UnifiedEconomyBridge.nextTxId("exit_hd"),
                    econJid,
                    local.ns3.expansion.UnifiedEconomyBridge.WORLD_HUYET_NGUYET_HD,
                    local.ns3.expansion.UnifiedEconomyBridge.WORLD_ORIGINAL_NS3);
        }
        saveProgress();
        menuOpen = false;
        if (game.view != null) {
            game.view.pad.joyY = 142;
            game.view.position();
        }
        active = false;
        artGallery.close();
        inDialogue = false;
        combatControls.cancelAll();
        if (game.view != null) game.view.pad.cancel();
        game.keys.clear();
        atlas.release();
        envAssets.releaseAll();
        mapAssets.releaseAll();
        worldMapOverlay.close();
        shopOverlay.close();
        envRenderer.release();
        animReg.release();
        vfxReg.release();
        combatRenderer.release();
        skillRenderer.release();
        combatControls.release();
        effectPool.clear();
        weather.clear();
        gfxSettings.open = false;
        NativeExpansion.nativeSetActive(false);
        local.ns3.expansion.Audio40K2Manager a40k2Exit = local.ns3.expansion.Audio40K2Manager.getOrCreate(game);
        if (a40k2Exit != null) a40k2Exit.onExitToBaseWorld(game.hd, resumeMusicOnExit);
        if (resumeMusicOnExit && game.music != null) {
            try { game.music.start(); } catch (Exception ignored) {}
        }
        resumeMusicOnExit = false;
    }

    String postStateKey="";
    boolean postBound;
    boolean finishedQuest(String id){
        QuestUiState.QuestInfo q=questUiState.findQuest(id);
        return q!=null && "COMPLETED".equals(q.state);
    }
    boolean containsId(org.json.JSONArray ids,int id){
        if(ids!=null)for(int i=0;i<ids.length();i++)if(ids.optInt(i)==id)return true;
        return false;
    }
    private final PostGameForgeOverlay.Listener postGameForgeListener = new PostGameForgeOverlay.Listener() {
        @Override public void onForgeAnimationFinished() {
            if (Game.postGameActive) {
                PostGameBridge.nativeAdvanceForgeStep(PostGameBridge.FORGE_ANIM_COMPLETED);
            }
        }
        @Override public void onPlayerChooseEquipBloodMoonSword() {
            if (Game.postGameActive) {
                boolean eq = PostGameBridge.nativeEquipBloodMoonSwordByPlayerChoice();
                if (game.unifiedCombatActive) {
                    unifiedCombatBridge.refreshState(true);
                    unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
                }
                equipRenderer.syncFromNative();
                saveProgress();
                showToast(eq ? "Đã trang bị Kiếm Huyết Nguyệt!" : "Kiếm Huyết Nguyệt đang cất trong Túi.", 2.6f);
            }
            clearAllHeldInputs();
        }
        @Override public void onPlayerKeepInBag() {
            if (game.unifiedCombatActive) {
                unifiedCombatBridge.refreshState(true);
                unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
            }
            showToast("Đã cất Kiếm Huyết Nguyệt an toàn trong Túi.", 2.4f);
            clearAllHeldInputs();
        }
    };

    private boolean isPostGameForgeVisible() {
        return postGameForgeOverlay != null && postGameForgeOverlay.isVisible();
    }

    private void openTetsuyaBlacksmithOrForge() {
        syncWorldStateFromNative(true);
        clearAllHeldInputs();
        if (Game.postGameActive) {
            postStateKey = ""; // Force fresh sync before evaluating forge eligibility
            syncPostGameIfNeeded();
            if (postBound) {
                PostGameBridge.nativeRecoverPendingForgeIfAny();
                try {
                    String stRaw = PostGameBridge.nativeQueryForgeStatusJson();
                    org.json.JSONObject st = new org.json.JSONObject(stRaw != null ? stRaw : "{}");
                    if (st.optBoolean("recoveryLocked", false)) {
                        showToast("Hệ thống lưu đang khóa phục hồi, tạm dừng rèn kiếm.", 2.6f);
                        return;
                    }
                    if (st.optBoolean("pendingBloodMoonSword", false)) {
                        if (!st.optBoolean("bagHasSpace", false)) {
                            showToast("Túi đồ đang đầy (40/40 ô), hãy dọn 1 ô trống để nhận Kiếm Huyết Nguyệt chờ!", 2.8f);
                            return;
                        }
                        String claimRaw = PostGameBridge.nativeClaimPendingBloodMoonSword(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("claim_bms"));
                        org.json.JSONObject cl = new org.json.JSONObject(claimRaw != null ? claimRaw : "{}");
                        if (cl.optBoolean("succeeded", false)) {
                            if (game.unifiedCombatActive) unifiedCombatBridge.refreshState(true);
                            equipRenderer.syncFromNative();
                            saveProgress();
                            PostGameForgeOverlay ov = getOrInitPostGameForgeOverlay();
                            if (ov != null) ov.startForgingSequence(false);
                            else showToast("Đã nhận Kiếm Huyết Nguyệt từ Thưởng Chờ!", 2.6f);
                            return;
                        }
                    }
                    boolean unlocked = st.optBoolean("postGameUnlocked", false);
                    boolean owned = st.optBoolean("bloodMoonSwordOwned", false);
                    int step = st.optInt("forgeStep", 0);
                    int stones = st.optInt("bloodStones", 0);
                    int xu = st.optInt("xu", 0);
                    if (unlocked && !owned) {
                        if (step < PostGameBridge.FORGE_MET_TETSUYA) {
                            PostGameBridge.nativeAdvanceForgeStep(PostGameBridge.FORGE_MET_TETSUYA);
                            String line = PostGameBridge.nativeSelectNpcDialogue("npc_tetsuya", false);
                            showToast((line != null && !line.isEmpty()) ? ("Tetsuya: " + line)
                                    : "Tetsuya: Ta có thể rèn Kiếm Huyết Nguyệt! Hãy nói chuyện lại để xem nguyên liệu.", 3.0f);
                            return;
                        }
                        if (step < PostGameBridge.FORGE_LEARNED_ORIGIN) {
                            PostGameBridge.nativeAdvanceForgeStep(PostGameBridge.FORGE_LEARNED_ORIGIN);
                            showToast("Tetsuya: Cần 5 Huyết Thạch và 1500 Xu (hiện có " + stones + "/5 Huyết Thạch, " + xu + "/1500 Xu).", 3.2f);
                            return;
                        }
                        if (stones < 5 || xu < 1500) {
                            showToast("Tetsuya: Chưa đủ nguyên liệu! Hiện có " + stones + "/5 Huyết Thạch, " + xu + "/1500 Xu.", 3.0f);
                            return;
                        }
                        if (step < PostGameBridge.FORGE_MATERIALS_VERIFIED) {
                            PostGameBridge.nativeAdvanceForgeStep(PostGameBridge.FORGE_MATERIALS_VERIFIED);
                        }
                        if (step < PostGameBridge.FORGE_TRIAL_COMPLETED) {
                            PostGameBridge.nativeAdvanceForgeStep(PostGameBridge.FORGE_TRIAL_COMPLETED);
                        }
                        String forgeRaw = PostGameBridge.nativeExecuteAtomicForge(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("forge_bms"));
                        org.json.JSONObject fr = new org.json.JSONObject(forgeRaw != null ? forgeRaw : "{}");
                        if (fr.optBoolean("succeeded", false)) {
                            if ("0".equals(fr.optString("error", "")) && local.ns3.expansion.Audio40K2Bridge.isFeatureActive()) {
                                local.ns3.expansion.Audio40K2Bridge.nativePushOneTimeRewardEvent(
                                    "forge_bms_" + lastEnteredJourneyId,
                                    local.ns3.expansion.Audio40K2Bridge.EVT_FORGE_BLOODMOON, 1,
                                    android.os.SystemClock.uptimeMillis());
                            }
                            boolean queued = fr.optBoolean("queuedPending", false);
                            if (game.unifiedCombatActive) {
                                unifiedCombatBridge.refreshState(true);
                                unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
                            }
                            equipRenderer.syncFromNative();
                            saveProgress();
                            PostGameForgeOverlay ov = getOrInitPostGameForgeOverlay();
                            if (ov != null) {
                                ov.startForgingSequence(queued);
                            } else {
                                showToast(queued ? "Túi đầy 40/40 — Kiếm Huyết Nguyệt đã vào Thưởng Chờ!"
                                        : "Đã rèn thành công Kiếm Huyết Nguyệt!", 2.8f);
                            }
                            return;
                        } else {
                            String err = fr.optString("error", "UNKNOWN");
                            showToast("Tetsuya: Không thể rèn kiếm (" + err + ").", 2.8f);
                            return;
                        }
                    }
                } catch (Exception ex) {
                    android.util.Log.e("HuyetNguyet40J", "forge_flow", ex);
                }
            }
        }
        inventoryOverlay.show(equipRenderer);
        showToast("Thợ rèn Tetsuya: Chọn trang bị để Cường hóa hoặc Phân giải!", 2.4f);
    }

    void syncPostGameIfNeeded(){
        if(!Game.postGameActive || lastEnteredJourneyId.isEmpty())return;
        boolean a=finishedQuest("MQ_043"),b=finishedQuest("MQ_044"),d=finishedQuest("MQ_045");
        String key=lastEnteredJourneyId+"-"+activeWorldMapId+a+b+d;
        if(key.equals(postStateKey))return;
        postBound=false;
        if(Game.isJourneySaveBlocked() || !lastEnteredJourneyId.equals(Game.nativeGetActiveJourneyId()))return;
        try{
            org.json.JSONObject wp=new org.json.JSONObject(NativeExpansion.nativeExportWorldProgressJson());
            postStateKey=key;
            if(!wp.optBoolean("wolfGodDefeated"))return;
            String rpgRaw=NativeExpansion.nativeExportRpgJson();
            boolean hasKazuma=containsId(wp.optJSONArray("openedChests"),8401)
                || (rpgRaw!=null && (rpgRaw.contains("kazuma_amulet") || rpgRaw.contains("qst_kazuma_amulet")));
            postBound=PostGameBridge.nativeBindAndSync(game.getFilesDir().getAbsolutePath(),lastEnteredJourneyId,
                Game.isJourneySaveBlocked(),true,a,b,d,hasKazuma,containsId(wp.optJSONArray("exploredMaps"),110));
            if(postBound){
                PostGameBridge.nativeRecoverPendingForgeIfAny();
            }
        }catch(Exception ex){android.util.Log.e("HuyetNguyet40J","sync",ex);}
    }
    void saveProgress() {
        if (!active) return;
        if (Game.isJourneySaveBlocked()) {
            android.util.Log.w("HuyetNguyetB3", "Blocked ExpansionHost.saveProgress() while recovery is blocked");
            return;
        }
        int[] fields = NativeExpansion.nativeExportSave();
        String rpgJson = NativeExpansion.nativeExportRpgJson();
        String wpJson = NativeExpansion.nativeExportWorldProgressJson();
        String qJson = NativeExpansion.nativeExportQuestSaveJson();
        if (fields != null && fields.length > 14) {
            fields[13] = local.ns3.expansion.UnifiedEconomyBridge.getTotalHpPotionsSafe(fields[13]);
            fields[14] = local.ns3.expansion.UnifiedEconomyBridge.getTotalMpPotionsSafe(fields[14]);
        }
        saveMgr.saveAll(fields, rpgJson, wpJson, qJson);
        invalidateJourneyBindState("save");
    }

    public UnifiedUiHost getOrInitUnifiedUi() {
        if (!Game.unifiedUiActive) return null;
        if (unifiedUiHost == null) {
            unifiedUiHost = new UnifiedUiHost(game, game.getAssets());
            unifiedUiHost.setCallbacks(new UnifiedUiHost.Callbacks() {
                @Override public void onClearHeldInputs() { clearAllHeldInputs(); }
                @Override public void onQuickUsePotion(boolean isHp) {
                    if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                        String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                        String potId = local.ns3.expansion.UnifiedEconomyBridge.getActiveQuickPotionIdSafe(isHp);
                        int[] outHpMp = new int[]{renderData[4], renderData[6]};
                        int rc = local.ns3.expansion.UnifiedEconomyBridge.usePotionIfEnabled(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("quick_pot"),
                                jid, potId, renderData[4], Math.max(1, renderData[5]),
                                renderData[6], Math.max(1, renderData[7]), outHpMp);
                        if (rc != local.ns3.expansion.UnifiedEconomyBridge.ERR_OK) {
                            showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 1.8f);
                            return;
                        }
                        // 4.0HI Fix1: Apply exact ledger result ONCE — NEVER also trigger IN_HP_POT/IN_MP_POT (prevents double deduction!)
                        int totalHp = local.ns3.expansion.UnifiedEconomyBridge.getTotalHpPotionsSafe(-1);
                        int totalMp = local.ns3.expansion.UnifiedEconomyBridge.getTotalMpPotionsSafe(-1);
                        NativeExpansion.nativeApplyUnifiedPotionResult(outHpMp[0], outHpMp[1], potId, totalHp, totalMp);
                        saveProgress();
                        return;
                    }
                    taps |= (isHp ? NativeExpansion.IN_HP_POT : NativeExpansion.IN_MP_POT);
                }
                @Override public void onContextInteract() { onInteractTap(); }
                @Override public void onOpenSacredSwordsAndArenas() {
                    if (!game.unifiedCombatActive) return;
                    unifiedCombatBridge.refreshState(true);
                    unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
                    swordTrialOverlay.setVisible(true);
                    clearAllHeldInputs();
                }
                @Override public void onOpenSkillBook() {
                    if (!game.unifiedCombatActive) return;
                    unifiedCombatBridge.refreshState(true);
                    unifiedCombatBridge.syncSkillBook(skillBookOverlay);
                    skillBookOverlay.setVisible(true);
                    clearAllHeldInputs();
                }
                @Override public void onOpenHdGallery() {
                    artGallery.show(animReg, gfxQuality);
                    clearAllHeldInputs();
                }
                @Override public void onSaveAndExitRequested() {
                    saveProgress();
                    exitToBaseGame();
                }
                @Override public void onOpenDifficultySettings() {
                    diffModal.show(UnifiedDifficultyBridge.nativeGetActiveDifficulty(), activeWorldMapId==102);
                }
                @Override public void onPrefsApplied(local.ns3.expansion.UnifiedUiPrefs p) {
                    if (p == null) return;
                    game.hd = p.hdMode;
                    game.getPreferences(0).edit().putBoolean("hd", p.hdMode).apply();
                    gfxQuality = p.graphicsQuality;
                    gfxSettings.gfxQuality = p.graphicsQuality;
                    gfxSettings.save(game);
                    local.ns3.expansion.Audio40K2Manager a40k2 = local.ns3.expansion.Audio40K2Manager.getOrCreate(game);
                    if (a40k2 != null) a40k2.applySettingsVolumes(p.bgmVolume, p.sfxVolume, p.hdMode);
                    if (lastWorldWForUi > 0 && unifiedUiHost != null) {
                        unifiedUiHost.onViewportChanged(lastWorldWForUi, 240);
                    }
                }
                @Override public void onFastTravelRequested(int mapId) {
                    if (mapId >= 101 && NativeExpansion.nativeEnterWorldMap(mapId, "route_switch")) {
                        if (unifiedUiHost != null) unifiedUiHost.closeAllOverlays();
                        syncWorldStateFromNative(true);
                        lastZoneId = -1;
                        saveProgress();
                    } else {
                        showToast("Khu vực chưa mở khóa hoặc không thể dịch chuyển nhanh.", 2.0f);
                    }
                }
                @Override public void onBagUseItem(String itemId) {
                    if (itemId == null || itemId.isEmpty()) return;
                    if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled() && itemId.contains("pot_")) {
                        String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                        int[] outHpMp = new int[]{renderData[4], renderData[6]};
                        int rc = local.ns3.expansion.UnifiedEconomyBridge.usePotionIfEnabled(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("ui_use"),
                                jid, itemId, renderData[4], Math.max(1, renderData[5]),
                                renderData[6], Math.max(1, renderData[7]), outHpMp);
                        if (rc != local.ns3.expansion.UnifiedEconomyBridge.ERR_OK) {
                            showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 1.8f);
                            return;
                        }
                        int totalHp = local.ns3.expansion.UnifiedEconomyBridge.getTotalHpPotionsSafe(-1);
                        int totalMp = local.ns3.expansion.UnifiedEconomyBridge.getTotalMpPotionsSafe(-1);
                        NativeExpansion.nativeApplyUnifiedPotionResult(outHpMp[0], outHpMp[1], itemId, totalHp, totalMp);
                        saveProgress();
                        return;
                    }
                    try {
                        long uid = Long.parseLong(itemId);
                        if (NativeExpansion.nativeRpgUseItem((int) uid)) saveProgress();
                    } catch (NumberFormatException ignored) {
                        taps |= itemId.contains("mp") ? NativeExpansion.IN_MP_POT : NativeExpansion.IN_HP_POT;
                    }
                }
                @Override public void onBagEquipItem(String itemId) {
                    if (itemId == null || itemId.isEmpty()) return;
                    long uid = 0L;
                    try { uid = Long.parseLong(itemId); } catch (NumberFormatException ignored) { return; }
                    if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                        String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                        int rc = local.ns3.expansion.UnifiedEconomyBridge.equipItemIfEnabled(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("ui_equip"), jid, uid);
                        if (rc != local.ns3.expansion.UnifiedEconomyBridge.ERR_OK) {
                            showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 1.8f);
                            return;
                        }
                    }
                    if (NativeExpansion.nativeRpgUseItem((int) uid)) {
                        equipRenderer.syncFromNative();
                        saveProgress();
                    }
                }
                @Override public void onBagSellItem(String itemId) {
                    if (itemId == null || itemId.isEmpty()) return;
                    if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                        String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                        int rc = local.ns3.expansion.UnifiedEconomyBridge.sellItemIfEnabled(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("ui_sell"),
                                jid, local.ns3.expansion.UnifiedEconomyBridge.WORLD_HUYET_NGUYET_HD, itemId, 1);
                        if (rc != local.ns3.expansion.UnifiedEconomyBridge.ERR_OK) {
                            showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 1.8f);
                            return;
                        }
                        showToast("Đã bán vật phẩm qua sổ cái kinh tế chung.", 1.6f);
                        saveProgress();
                    }
                }
                @Override public void onBagClaimPendingRewards() {
                    if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                        String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                        int rc = local.ns3.expansion.UnifiedEconomyBridge.claimPendingRewardsIfEnabled(
                                local.ns3.expansion.UnifiedEconomyBridge.nextTxId("ui_claim"), jid);
                        if (rc != local.ns3.expansion.UnifiedEconomyBridge.ERR_OK) {
                            showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 1.8f);
                            return;
                        }
                    }
                    NativeExpansion.nativeRpgClaimPending();
                    equipRenderer.syncFromNative();
                    saveProgress();
                }
                @Override public void onQuestToggleTrack(String questId) {
                    if (questId != null && !questId.isEmpty()) {
                        showToast("Đang theo dõi: " + questId, 1.5f);
                    }
                }
                @Override public void onDialogueContinue() {
                    if (inDialogue) onDialogueAdvance();
                }
                @Override public void onDialogueSkip() {
                    if (questCutsceneOverlay.open) {
                        String csId = questUiState.pendingCutsceneId;
                        questCutsceneOverlay.skipNow(questUiState);
                        handleCutsceneEndedForFg(csId, true);
                        clearAllHeldInputs();
                        syncQuestStateAndCutscene();
                        saveProgress();
                    } else if (inDialogue) {
                        inDialogue = false;
                        dialogueIdx = 0;
                    }
                }
                @Override public void onDialogueBack() {
                    if (inDialogue && dialogueIdx > 0) dialogueIdx--;
                }
            });
        }
        return unifiedUiHost;
    }

    /** 4.0BI Fix1 (BUG-40BI-01): Feed real live engine state into UnifiedUiHost.adapter (zero mock data). */
    void syncUnifiedUiAdapterFromEngine(int worldW) {
        if (!Game.unifiedUiActive) return;
        UnifiedUiHost ui = getOrInitUnifiedUi();
        if (ui == null) return;
        if (worldW > 0 && worldW != lastUnifiedUiViewportW) {
            lastUnifiedUiViewportW = worldW;
            ui.onViewportChanged(worldW, 240);
        }
        ui.adapter.syncFromExpansionRenderData(renderData, activeWorldMapId, true);
        // MapNameBanner already owns world titles. Suppress the stale zone nameplate.
        if (worldMode) ui.adapter.hud.mapBannerAlpha = 0;
        ui.adapter.hud.mapNameVi = (mapContent != null && mapContent.mapName != null && !mapContent.mapName.isEmpty())
                ? mapContent.mapName : ("Bản đồ " + activeWorldMapId);
        ui.adapter.hud.interactVisible = (!isTrialArenaActive() && !inDialogue && lastHeroDeadState == 0 && lastInteractHint != 0);
        ui.adapter.hud.interactLabelVi = (interactLabel != null && !interactLabel.isEmpty()) ? interactLabel : "Tương tác";
        boolean inArenaNow = isTrialArenaActive();
        int arenaIdNow = inArenaNow ? unifiedCombatBridge.getActiveArenaId() : 0;
        ui.adapter.hud.activeTrialArenaId = arenaIdNow;
        if (inArenaNow && arenaIdNow >= 201 && arenaIdNow <= 204) {
            ui.adapter.hud.bossActive = true;
            ui.adapter.hud.bossNameVi = SwordTrialOverlay.getArenaBossNameVi(arenaIdNow);
            ui.adapter.hud.bossPhase = Math.max(1, unifiedCombatBridge.getBossPhase());
            ui.adapter.hud.bossHp = Math.max(0, unifiedCombatBridge.getBossHp());
            ui.adapter.hud.bossMaxHp = Math.max(1, unifiedCombatBridge.getBossMaxHp());
            ui.adapter.hud.mapBannerAlpha = 0;
        } else {
            ui.adapter.hud.bossActive = false;
            ui.adapter.hud.bossNameVi = "";
            ui.adapter.hud.bossPhase = 1;
            ui.adapter.hud.bossHp = 0;
            ui.adapter.hud.bossMaxHp = 0;
        }
        ui.adapter.features.cdeConnected = game.unifiedCombatActive && unifiedCombatBridge.isInitialized();
        ui.adapter.features.fgConnected = FgRuntimeBridge.isEnabled();
        ui.adapter.features.bagShopConnected = true;
        ui.adapter.features.galleryAvailable = true;
        ui.adapter.features.canSaveAndExit = !Game.isJourneySaveBlocked();
        if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
            ui.adapter.bagShop.xu = (int) Math.min(Integer.MAX_VALUE, local.ns3.expansion.UnifiedEconomyBridge.nativeGetXuBalance());
            ui.adapter.bagShop.huyetThach = (int) Math.min(Integer.MAX_VALUE, local.ns3.expansion.UnifiedEconomyBridge.nativeGetBloodStoneBalance());
        }
    }

    /** 4.0BI Fix1 (BUG-40BI-01): Exclusive Z-order MotionEvent dispatch for UnifiedUiHost (zero click-through). */
    final DifficultyChangeModal diffModal=new DifficultyChangeModal();
    boolean onUnifiedUiTouchEvent(MotionEvent e, float sx, float sy, int worldW, int vh) {
        if (!Game.unifiedUiActive || !active) return false;
        if(diffModal.isVisible()){
            if(e.getActionMasked()==MotionEvent.ACTION_UP)diffModal.handleTap(e.getX()/sx,e.getY()/sy,new DifficultyChangeModal.Listener(){
                public void onCloseModal(){clearAllHeldInputs();}
                public void onRequestApplyDifficulty(int level,boolean confirmed){
                    if(Game.isJourneySaveBlocked() || lastEnteredJourneyId.isEmpty() || !lastEnteredJourneyId.equals(Game.nativeGetActiveJourneyId())){
                        diffModal.setStatusMessageVi("Chưa xác minh được hành trình.");return;
                    }
                    boolean inTrial = isTrialArenaActive();
                    boolean inBoss = bossArenaEngaged || (bossHp > 0 && (activeWorldMapId == 105 || activeWorldMapId == 109 || activeWorldMapId == 112));
                    boolean inCombat = inBoss || inTrial;
                    boolean worldTrans = (fadeAlphaPct > 0);
                    boolean saveTx = Game.isJourneySaveBlocked();
                    boolean inCs = inDialogue || questCutsceneOverlay.open || camWorldState[9] != 0 || isPostGameForgeVisible();
                    boolean inSafe = worldMode && activeWorldMapId == 102 && !inTrial && !inCombat && lastHeroDeadState == 0;
                    if(!inSafe || inCombat || inBoss || inTrial || worldTrans || saveTx || inCs){
                        diffModal.setStatusMessageVi("Chỉ đổi độ khó khi đang ở Làng 102 và ngoài giao tranh.");return;
                    }
                    int rc=UnifiedDifficultyBridge.nativeRequestDifficultyChange(
                            lastEnteredJourneyId, level, confirmed,
                            inCombat, inBoss, inTrial, worldTrans, saveTx, inCs, inSafe);
                    if(rc==0){diffModal.hide();clearAllHeldInputs();}
                    else diffModal.setStatusMessageVi("Không thể đổi độ khó lúc này (mã " + rc + ").");
                }
            });
            return true;
        }
        if (isPostGameForgeVisible()) {
            if (e.getActionMasked() == MotionEvent.ACTION_UP) {
                postGameForgeOverlay.handleTouchUp(e.getX() / sx, e.getY() / sy, postGameForgeListener);
            }
            return true;
        }
        // Let dedicated CDE overlays (SkillBook / SwordTrial) or legacy Shop/Blacksmith/Gallery consume first if open
        if (artGallery.open || shopOverlay.open || inventoryOverlay.open || rewardOverlay.open
                || worldMapOverlay.open || gfxSettings.open
                || (game.unifiedCombatActive && (skillBookOverlay.isVisible() || swordTrialOverlay.isVisible()))
                || questCutsceneOverlay.open || questDialogueOverlay.open || questJournalOverlay.open) {
            return false;
        }
        UnifiedUiHost ui = getOrInitUnifiedUi();
        if (ui == null) return false;
        if (worldW > 0 && worldW != lastUnifiedUiViewportW) {
            lastUnifiedUiViewportW = worldW;
            ui.onViewportChanged(worldW, vh);
        }
        boolean consumed = ui.onTouchEvent(e, sx, sy, 0f, 0f, worldW, vh);
        return consumed || ui.shouldPauseGameplay();
    }

    /** 4.0BI Fix1 (BUG-40BI-03): Checked Map 101 milestone dispatch using real Hero (x,y) and real commit result. */
    private boolean notifyMap101MilestoneChecked(int milestoneKind, boolean skipped) {
        if (!FgRuntimeBridge.isEnabled() || !worldMode || activeWorldMapId != 101) return false;
        int realX = renderData[1];
        int realY = renderData[2];
        String res = FgRuntimeBridge.nativeNotifyMap101Milestone(milestoneKind, realX, realY, skipped);
        if (res == null || !res.startsWith("OK:")) {
            showToast("Lỗi lưu tiến trình liên kết 4.0F: " + (res == null ? "ERR_NULL" : res), 2.8f);
            return false;
        }
        if (milestoneKind == FgRuntimeBridge.MILESTONE_MAP101_PROLOGUE_CS00) {
            map101Cs00Notified = true;
        } else if (milestoneKind == FgRuntimeBridge.MILESTONE_MAP101_CROSS_TORII_CS01) {
            map101ToriiNotified = true;
        } else if (milestoneKind == FgRuntimeBridge.MILESTONE_MAP101_LAO_MOC_SU) {
            map101LaoMocSuNotified = true;
            if (res.contains("LINK_006")) {
                showToast("Hoàn thành LINK_006: Huyết Nguyệt Trỗi Dậy!", 3.0f);
            }
        }
        return true;
    }

    private void handleCutsceneEndedForFg(String csId, boolean skipped) {
        if(skipped)local.ns3.expansion.Audio40K2Manager.cue(local.ns3.expansion.Audio40K2Bridge.EVT_CUTSCENE_SKIP);
        if (!FgRuntimeBridge.isEnabled() || !worldMode || activeWorldMapId != 101 || csId == null) return;
        if ("CS_00".equals(csId) && !map101Cs00Notified) {
            notifyMap101MilestoneChecked(FgRuntimeBridge.MILESTONE_MAP101_PROLOGUE_CS00, skipped);
        } else if ("CS_01".equals(csId) && !map101ToriiNotified) {
            notifyMap101MilestoneChecked(FgRuntimeBridge.MILESTONE_MAP101_CROSS_TORII_CS01, skipped);
        }
    }
    public PostGameWorldRenderer getOrInitPostGameWorldRenderer() {
        if (!Game.postGameActive) return null;
        if (postGameWorldRenderer == null) {
            postGameWorldRenderer = new PostGameWorldRenderer();
            postGameWorldRenderer.loadIfNeeded(game.getAssets());
        }
        return postGameWorldRenderer;
    }

    public PostGameForgeOverlay getOrInitPostGameForgeOverlay() {
        if (!Game.postGameActive) return null;
        if (postGameForgeOverlay == null) {
            postGameForgeOverlay = new PostGameForgeOverlay();
            postGameForgeOverlay.loadIfNeeded(game.getAssets());
        }
        return postGameForgeOverlay;
    }

    void onUnifiedUiResume() {
        if (Game.unifiedUiActive && unifiedUiHost != null) unifiedUiHost.onResume();
    }

    void onPause() {
        if (isTrialArenaActive()) {
            UnifiedCombatBridge.nativeExitTrialArena();
            syncPostArenaHeroStateIfPending();
        }
        if (Game.unifiedUiActive && unifiedUiHost != null) unifiedUiHost.onPause();
        if (active) {
            saveProgress();
            combatControls.cancelAll();
            if (game.view != null) game.view.pad.cancel();
        }
    }

    void cancelTouch() {
        combatControls.cancelAll();
        taps = 0;
    }

    public UnifiedUiHost unifiedUiHost;
    public PostGameWorldRenderer postGameWorldRenderer;
    public PostGameForgeOverlay postGameForgeOverlay;
    private boolean menuOpen;
    private final RectF menuButton = new RectF(), menuPanel = new RectF(), menuClose = new RectF();
    private final RectF[] menuItems = {bagBtnRect, worldMapBtnRect, galleryBtnRect, gfxBtnRect, new RectF(), new RectF()};
    private static final String[] MENU_ART = {"ico_bag", "ico_map", "ico_gallery", "ico_settings", "ico_hd_toggle", "ico_home"};
    private static final String[] MENU_NAMES = {"Túi đồ", "Bản đồ", "Thư viện HD", "Đồ họa", "Hiển thị", "Về game gốc"};
    private final Paint menuPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private void layoutMenu(int width, Controls pad) {
        // Tie the right edge to the health potion, which already respects the safe inset.
        float end = pad.CX[2] - 23f;
        menuButton.set(end - 57f, 9f, end, 39f);
        float cx = width * 0.5f;
        menuPanel.set(cx - 145f, 42f, cx + 145f, game.unifiedCombatActive ? 232f : 198f);
        skillBookMenuBtn.set(cx - 126f, 183f, cx - 2f, 214f);
        swordTrialMenuBtn.set(cx + 2f, 183f, cx + 126f, 214f);
        menuClose.set(cx + 113f, 48f, cx + 137f, 72f);
        for (int i = 0; i < menuItems.length; i++) {
            float x = cx - 126f + (i % 2) * 130f;
            float y = 75f + (i / 2) * 36f;
            menuItems[i].set(x, y, x + 122f, y + 31f);
        }
    }

    private void drawQuickMenu(Canvas canvas, int width) {
        UiArtKit art = UiArtKit.shared();
        canvas.drawColor(0x9905040b);
        art.drawWindow(canvas, menuPanel);
        float cx = menuPanel.centerX();
        uiTmpR.set(cx - 87f, 34f, cx + 87f, 62f);
        art.drawTitleRibbon(canvas, uiTmpR);
        menuPaint.setTypeface(Typeface.DEFAULT_BOLD);
        menuPaint.setTextAlign(Paint.Align.CENTER);
        menuPaint.setColor(0xffffebbb);
        menuPaint.setTextSize(10f);
        canvas.drawText("MENU", cx, 52f, menuPaint);
        art.drawRegion(canvas, "btn_round_frame", menuClose, 255);
        art.drawIconFit(canvas, "ico_close", menuClose.centerX(), menuClose.centerY(), 14f, 255);
        menuPaint.setTextAlign(Paint.Align.LEFT);
        menuPaint.setTextSize(8.5f);
        for (int i = 0; i < menuItems.length; i++) {
            RectF r = menuItems[i];
            if (i == 5) art.drawButton(canvas, "btn_cancel", r, false, false);
            else art.drawTab(canvas, r, false);
            art.drawIconFit(canvas, MENU_ART[i], r.left + 17f, r.centerY(), 19f, 255);
            String label = MENU_NAMES[i];
            if (i == 3) label += " · " + GFX_LABELS[gfxQuality].substring(3);
            if (i == 4) label += game.hd ? " · HD" : " · Classic";
            canvas.drawText(label, r.left + 31f, r.centerY() + 3f, menuPaint);
            if (i == 0 && equipRenderer.getBadgeCount() > 0)
                art.drawIconFit(canvas, "ico_starburst", r.right - 10f, r.top + 8f, 10f, 255);
        }
        if (game.unifiedCombatActive) {
            art.drawTab(canvas, skillBookMenuBtn, false);
            art.drawIconFit(canvas, "ico_gallery", skillBookMenuBtn.left + 13f, skillBookMenuBtn.centerY(), 15f, 255);
            canvas.drawText("Sổ Chiêu Thức", skillBookMenuBtn.left + 24f, skillBookMenuBtn.centerY() + 3f, menuPaint);
            art.drawTab(canvas, swordTrialMenuBtn, false);
            art.drawIconFit(canvas, "ico_starburst", swordTrialMenuBtn.left + 13f, swordTrialMenuBtn.centerY(), 15f, 255);
            canvas.drawText("Kiếm & Đấu Trường", swordTrialMenuBtn.left + 24f, swordTrialMenuBtn.centerY() + 3f, menuPaint);
        }
    }

    private void handleMenu(float x, float y) {
        if (menuClose.contains(x, y) || !menuPanel.contains(x, y)) {
            menuOpen = false;
            clearAllHeldInputs();
            return;
        }
        if (game.unifiedCombatActive && skillBookMenuBtn.contains(x, y)) {
            clearAllHeldInputs();
            menuOpen = false;
            ensureUnifiedCombatJourneyBound();
            evaluateGameplaySkillUnlocksIfNeeded();
            unifiedCombatBridge.refreshState(true);
            unifiedCombatBridge.syncSkillBook(skillBookOverlay);
            skillBookOverlay.setVisible(true);
            return;
        }
        if (game.unifiedCombatActive && swordTrialMenuBtn.contains(x, y)) {
            clearAllHeldInputs();
            menuOpen = false;
            ensureUnifiedCombatJourneyBound();
            unifiedCombatBridge.refreshState(true);
            unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
            swordTrialOverlay.setVisible(true);
            return;
        }
        for (int i = 0; i < menuItems.length; i++) {
            if (!menuItems[i].contains(x, y)) continue;
            clearAllHeldInputs();
            menuOpen = i == 4;
            switch (i) {
                case 0: inventoryOverlay.show(equipRenderer); break;
                case 1: worldMapOverlay.show(activeWorldMapId, renderData[1]); break;
                case 2: artGallery.show(animReg, gfxQuality); break;
                case 3: gfxSettings.gfxQuality = gfxQuality; gfxSettings.open = true; break;
                case 4:
                    game.hd = !game.hd;
                    game.getPreferences(0).edit().putBoolean("hd", game.hd).apply();
                    break;
                case 5: exitToBaseGame(); break;
            }
            return;
        }
    }

    private void positionExpansionControls(Controls pad, int width) {
        pad.joyY = 182;
        // Pad checks the two base-game buttons before dispatching combat touches.
        // Retire those hit targets only while the expansion owns the screen.
        if (game.view != null) game.view.switchX = game.view.expX = -1000f;
        layoutMenu(width, pad);
    }

    boolean isGalleryOpen() {
        return menuOpen || artGallery.open || gfxSettings.open || inventoryOverlay.open || rewardOverlay.open
                || worldMapOverlay.open || shopOverlay.open || skillBookOverlay.isVisible()
                || swordTrialOverlay.isVisible() || questJournalOverlay.open || questDialogueOverlay.open
                || questCutsceneOverlay.open || isPostGameForgeVisible() || diffModal.isVisible();
    }

    boolean isAnyFullscreenOverlayOpen() {
        return isGalleryOpen() || inDialogue
                || (Game.unifiedUiActive && unifiedUiHost != null && unifiedUiHost.isAnyModalOrMenuOpen());
    }

    boolean onKey(int keyCode, boolean down) {
        if (!active || isGalleryOpen() || inDialogue || lastHeroDeadState != 0) return false;
        return combatControls.onKey(keyCode, down);
    }

    boolean onCombatTouch(int pointerId, float lx, float ly, boolean down, boolean up) {
        if (!active) return false;
        if (isPostGameForgeVisible()) {
            if (up) postGameForgeOverlay.handleTouchUp(lx, ly, postGameForgeListener);
            return true;
        }
        if (game.unifiedCombatActive && skillBookOverlay.isVisible()) {
            if (down) {
                int act = skillBookOverlay.handleTouch(lx, ly);
                if (act == -2) {
                    clearAllHeldInputs();
                } else if (act == 100) {
                    boolean ok = UnifiedCombatBridge.nativeUpgradeSkill(skillBookOverlay.getSelectedSlot());
                    unifiedCombatBridge.refreshState(true);
                    unifiedCombatBridge.syncSkillBook(skillBookOverlay);
                    showToast(ok ? "Đã nâng cấp chiêu thức!" : "Chưa đủ điểm hoặc chưa mở khóa chiêu.", 1.8f);
                }
            }
            return true;
        }
        if (game.unifiedCombatActive && swordTrialOverlay.isVisible()) {
            if (down) {
                int act = swordTrialOverlay.handleTouch(lx, ly);
                if (act == SwordTrialOverlay.ACT_CLOSE) {
                    clearAllHeldInputs();
                } else if (act >= SwordTrialOverlay.ACT_EQUIP_BASE && act < SwordTrialOverlay.ACT_EQUIP_BASE + SwordTrialOverlay.SWORD_COUNT) {
                    int sid = act - SwordTrialOverlay.ACT_EQUIP_BASE;
                    boolean ok = UnifiedCombatBridge.nativeEquipSword(sid);
                    unifiedCombatBridge.refreshState(true);
                    unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
                    showToast(ok ? "Đã trang bị thần kiếm!" : "Chưa sở hữu thanh kiếm này.", 1.8f);
                } else if (act >= SwordTrialOverlay.ACT_ENTER_ARENA_BASE && act < SwordTrialOverlay.ACT_ENTER_ARENA_BASE + SwordTrialOverlay.ARENA_COUNT) {
                    int tid = act - SwordTrialOverlay.ACT_ENTER_ARENA_BASE;
                    int hMap = worldMode ? activeWorldMapId : 101;
                    int hX = renderData[1];
                    int hY = renderData[2];
                    int hHp = renderData[4];
                    int hMaxHp = Math.max(1, renderData[5]);
                    int hMp = Math.max(0, renderData[6]);
                    int hMaxMp = Math.max(1, renderData[7]);
                    if (hHp <= 0) {
                        showToast("Hiroya đã gục ngã, hãy hồi sinh trước khi vào đấu trường.", 2.0f);
                    } else {
                        boolean ok = UnifiedCombatBridge.nativeEnterTrialArenaWithHero(tid, hMap, hX, hY, hHp, hMaxHp, hMp, hMaxMp);
                        unifiedCombatBridge.refreshState(true);
                        unifiedCombatBridge.syncSwordTrialOverlay(swordTrialOverlay);
                        if (ok) {
                            swordTrialOverlay.setVisible(false);
                            clearAllHeldInputs();
                            showToast("Bước vào Đấu Trường " + (201 + tid), 2.0f);
                        } else {
                            showToast("Cần hoàn thành đấu trường trước để mở khóa.", 2.0f);
                        }
                    }
                }
            }
            return true;
        }
        if (down && onArenaHudTouch(lx, ly)) {
            return true;
        }
        if (menuOpen) {
            if (down) handleMenu(lx, ly);
            return true;
        }
        if (questCutsceneOverlay.open) {
            String prevCsId = questUiState.pendingCutsceneId;
            QuestCutsceneOverlay.CutsceneOutcome co = questCutsceneOverlay.onTouch(questUiState, lx, ly, down, lastWorldWForUi);
            if (co.finished) {
                handleCutsceneEndedForFg(prevCsId, co.notice != null && co.notice.toLowerCase().contains("bỏ qua"));
                clearAllHeldInputs();
                syncQuestStateAndCutscene();
                saveProgress();
                if (!co.notice.isEmpty()) showToast(co.notice, 2.2f);
            }
            return true;
        }
        if (questDialogueOverlay.open) {
            QuestDialogueOverlay.DialogueOutcome dOut = questDialogueOverlay.onTouch(questUiState, lx, ly, down, lastWorldWForUi);
            if (dOut.mutated) {
                equipRenderer.syncFromNative();
                String rew = NativeExpansion.nativeConsumeRecentRewardsJson();
                if (rew != null && !rew.isEmpty()) rewardOverlay.showFromJson(rew);
                syncQuestStateAndCutscene();
                saveProgress();
            }
            if (!dOut.notice.isEmpty()) showToast(dOut.notice, 2.6f);
            if (dOut.closed) {
                clearAllHeldInputs();
                if (dOut.openShop) shopOverlay.show();
                else if (dOut.openBlacksmith) openTetsuyaBlacksmithOrForge();
            }
            return true;
        }
        if (questJournalOverlay.open) {
            QuestJournalOverlay.TouchOutcome jOut = questJournalOverlay.onTouch(questUiState, lx, ly, down, lastWorldWForUi);
            if (jOut.mutated) {
                equipRenderer.syncFromNative();
                String rew = NativeExpansion.nativeConsumeRecentRewardsJson();
                if (rew != null && !rew.isEmpty()) rewardOverlay.showFromJson(rew);
                syncQuestStateAndCutscene();
                saveProgress();
            }
            if (!jOut.notice.isEmpty()) showToast(jOut.notice, 2.4f);
            if (jOut.closed) clearAllHeldInputs();
            return true;
        }
        if (camWorldState[9] != 0 && down) {
            NativeExpansion.nativeSkipCutscene();
            return true;
        }
        if (worldMapOverlay.open) {
            int target = down ? worldMapOverlay.routeAt(lx, ly) : 0;
            if (target != 0 && NativeExpansion.nativeEnterWorldMap(target, "route_switch")) {
                worldMapOverlay.close();
                syncWorldStateFromNative(true);
                lastZoneId = -1;
                saveProgress();
                return true;
            }
            return worldMapOverlay.onTouch(lx, ly, down);
        }
        if (shopOverlay.open) {
            boolean mutated = shopOverlay.onTouch(lx, ly, down);
            if (mutated) {
                equipRenderer.syncFromNative();
                saveProgress();
            }
            return true;
        }
        if (rewardOverlay.open) {
            boolean handled = rewardOverlay.onTouch(lx, ly, down);
            if (!rewardOverlay.open) equipRenderer.syncFromNative();
            return handled;
        }
        if (inventoryOverlay.open) {
            boolean mutated = inventoryOverlay.onTouch(itemAtlas, equipRenderer, lx, ly, down);
            if (mutated) saveProgress();
            return true;
        }
        if (gfxSettings.open) {
            boolean handled = gfxSettings.onTouch(game, lx, ly, down);
            gfxQuality = gfxSettings.gfxQuality;
            return handled;
        }
        if (artGallery.open) {
            boolean res = artGallery.onTouch(animReg, lx, ly, down, up, gfxQuality);
            gfxQuality = artGallery.getGfxQuality();
            if (gfxQuality != gfxSettings.gfxQuality) {
                gfxSettings.gfxQuality = gfxQuality;
                gfxSettings.save(game);
            }
            return res;
        }
        if (down && !inDialogue && lastHeroDeadState == 0 && menuButton.contains(lx, ly)) {
            clearAllHeldInputs();
            menuOpen = true;
            return true;
        }
        if (lastHeroDeadState == 2) {
            if (down) {
                if (combatControls.btnRespawnRect.contains(lx, ly)) {
                    if (NativeExpansion.nativeRespawn()) {
                        lastHeroDeadState = 0;
                        combatControls.cancelAll();
                        showToast("Hồi sinh tại Bia gần nhất (2s miễn sát thương)!", 2.4f);
                    }
                    return true;
                }
                if (combatControls.btnExitBaseRect.contains(lx, ly)) {
                    exitToBaseGame();
                    return true;
                }
            }
            return true; // Block all other controls while defeat screen is up
        }
        if (inDialogue) return false;
        if (worldMode && !isGalleryOpen() && !inDialogue && lastHeroDeadState == 0 && camWorldState[9] == 0) {
            int hudAct = questTrackerHud.onTouch(lx, ly, down, lastWorldWForUi);
            if (hudAct == QuestTrackerHud.ACTION_OPEN_JOURNAL) {
                questJournalOverlay.show(questUiState);
                clearAllHeldInputs();
                return true;
            } else if (hudAct == QuestTrackerHud.ACTION_TOGGLED) {
                return true;
            }
        }
        // Below y=209 the original pad gives its left soft key priority. Capture
        // touches on the lower rim as stick gestures, then use the actual vector.
        if (down && ly >= 209f && game.view != null) {
            Controls pad = game.view.pad;
            if (pad.stick < 0 && Math.hypot(lx - pad.joyX, ly - pad.joyY) < 54f) {
                pad.touch(pointerId, pad.joyX, pad.joyY, true, false);
                pad.touch(pointerId, lx, ly, false, false);
                return true;
            }
        }
        return combatControls.onTouch(pointerId, lx, ly, down, up, lastInteractHint > 0);
    }

    boolean onBackPressed() {
        if (isPostGameForgeVisible() && postGameForgeOverlay.onBackPressed(postGameForgeListener)) {
            clearAllHeldInputs();
            return true;
        }
        if(diffModal.isVisible()){diffModal.hide();clearAllHeldInputs();return true;}
        if (game.unifiedCombatActive && skillBookOverlay.isVisible()) { skillBookOverlay.setVisible(false); clearAllHeldInputs(); return true; }
        if (game.unifiedCombatActive && swordTrialOverlay.isVisible()) { swordTrialOverlay.setVisible(false); clearAllHeldInputs(); return true; }
        if (Game.unifiedUiActive && unifiedUiHost != null && unifiedUiHost.onBackPressed()) {
            clearAllHeldInputs();
            return true;
        }
        if (menuOpen) {
            menuOpen = false;
            clearAllHeldInputs();
            return true;
        }
        if (!active) return false;
        if (questCutsceneOverlay.open) {
            String prevCsId = questUiState.pendingCutsceneId;
            questCutsceneOverlay.skipNow(questUiState);
            handleCutsceneEndedForFg(prevCsId, true);
            clearAllHeldInputs();
            syncQuestStateAndCutscene();
            saveProgress();
            return true;
        }
        if (questDialogueOverlay.open) {
            questDialogueOverlay.close();
            clearAllHeldInputs();
            return true;
        }
        if (questJournalOverlay.open) {
            questJournalOverlay.close();
            clearAllHeldInputs();
            return true;
        }
        if (worldMapOverlay.open) {
            worldMapOverlay.close();
            return true;
        }
        if (shopOverlay.open) {
            shopOverlay.close();
            return true;
        }
        if (rewardOverlay.open) {
            rewardOverlay.close();
            return true;
        }
        if (inventoryOverlay.open) {
            return inventoryOverlay.onBackPressed();
        }
        if (gfxSettings.open) {
            gfxSettings.open = false;
            return true;
        }
        if (artGallery.open) {
            artGallery.close();
            return true;
        }
        if (inDialogue) {
            inDialogue = false;
            return true;
        }
        exitToBaseGame();
        return true;
    }

    private void showToast(String msg, float sec) {
        toastText = msg;
        toastTimer = sec;
    }

    private int readInputMask(Controls pad) {
        if (inDialogue || lastHeroDeadState != 0) return 0;
        int mask = combatControls.pollMask();
        // Left-side joystick & legacy fallback keys from Controls pad
        if (Game.unifiedUiActive && unifiedUiHost != null && unifiedUiHost.isJoyActive()) {
            float jx = unifiedUiHost.getJoyAxisX();
            float jy = unifiedUiHost.getJoyAxisY();
            if (jx < -0.25f) mask |= NativeExpansion.IN_LEFT;
            if (jx > 0.25f) mask |= NativeExpansion.IN_RIGHT;
            if (jy < -0.45f) mask |= NativeExpansion.IN_JUMP;
            if (jy > 0.45f) mask |= NativeExpansion.IN_DOWN;
        } else {
            if (pad.active(52)) mask |= NativeExpansion.IN_LEFT;
            if (pad.active(54)) mask |= NativeExpansion.IN_RIGHT;
            if (pad.active(50)) mask |= NativeExpansion.IN_JUMP;
            if (pad.active(56)) mask |= NativeExpansion.IN_DOWN;
        }
        if (pad.active(49)) mask |= NativeExpansion.IN_SKILL1;
        if (pad.active(51)) mask |= NativeExpansion.IN_SKILL2;
        if (pad.active(55)) mask |= NativeExpansion.IN_SKILL3;
        if (pad.active(57)) mask |= NativeExpansion.IN_SKILL4;
        if (pad.active(42)) mask |= NativeExpansion.IN_HP_POT;
        if (pad.active(35)) mask |= NativeExpansion.IN_MP_POT;
        return mask;
    }

    void onDialogueAdvance() {
        if (!inDialogue) return;
        dialogueIdx++;
        int sz = (activeDialogueLines != null && !activeDialogueLines.isEmpty())
                ? activeDialogueLines.size() : mapContent.npcDialogues.size();
        if (dialogueIdx >= sz) {
            inDialogue = false;
            dialogueIdx = 0;
            activeDialogueLines = null;
        }
    }

    void onInteractTap() {
        if (!active || lastHeroDeadState != 0) return;
        if (inDialogue) {
            onDialogueAdvance();
            return;
        }
        handleEvent(NativeExpansion.nativeInteract());
    }

    private void handleEvent(int ev) {
        if (ev == NativeExpansion.EV_RETURN_BASE) {
            if (FgRuntimeBridge.isEnabled()) {
                int[] sf = NativeExpansion.nativeExportSave();
                int lv = (sf != null && sf.length > 6) ? sf[6] : 1;
                int hp = (sf != null && sf.length > 7) ? sf[7] : 1;
                int mhp = (sf != null && sf.length > 8) ? sf[8] : 120;
                int mp = (sf != null && sf.length > 9) ? sf[9] : 0;
                int mmp = (sf != null && sf.length > 10) ? sf[10] : 80;
                int exp = (sf != null && sf.length > 11) ? sf[11] : 0;
                int xu = (sf != null && sf.length > 12) ? sf[12] : 0;
                int hpP = (sf != null && sf.length > 13) ? sf[13] : 0;
                int mpP = (sf != null && sf.length > 14) ? sf[14] : 0;
                int px = (sf != null && sf.length > 2) ? sf[2] : 54;
                int py = (sf != null && sf.length > 3) ? sf[3] : 192;
                int[] tiers = null;
                if (local.ns3.expansion.UnifiedEconomyBridge.isEnabled()) {
                    tiers = new int[6];
                    String jid = local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
                    int rc = local.ns3.expansion.UnifiedEconomyBridge.nativeSyncRmsPotions(
                        local.ns3.expansion.UnifiedEconomyBridge.nextTxId("return_rms"), jid, 1, 0, tiers, xu);
                    if (rc != 0) { showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc), 2f); return; }
                    hpP = local.ns3.expansion.UnifiedEconomyBridge.getTotalHpPotionsSafe(hpP);
                    mpP = local.ns3.expansion.UnifiedEconomyBridge.getTotalMpPotionsSafe(mpP);
                }
                String tr = FgRuntimeBridge.nativeInteractPortalFromExpansion(
                        SystemClock.uptimeMillis(), activeWorldMapId, px, py,
                        lv, hp, mhp, mp, mmp, exp, xu, hpP, mpP, lastHeroDeadState != 0, true, false, tiers);
                FgRuntimeBridge.nativeReleaseInteractButton();
                if (tr != null && tr.startsWith("OK:TRANSIT_OK")) {
                    exitToBaseGame();
                } else {
                    showToast("Cổng chưa sẵn sàng: " + (tr == null ? "ERR" : tr), 2.2f);
                }
            } else {
                exitToBaseGame();
            }
        } else if (ev == NativeExpansion.EV_MAP_TRANSITION_START) {
            combatControls.cancelAll();
            if (game.view != null) game.view.pad.cancel();
            syncWorldStateFromNative(true);
        } else if (ev == NativeExpansion.EV_MAP_CHANGED) {
            syncWorldStateFromNative(true);
            syncQuestStateAndCutscene();
            if (Game.unifiedUiActive && unifiedUiHost != null) {
                unifiedUiHost.onMapChanged(activeWorldMapId, mapContent != null ? mapContent.mapName : ("Bản đồ " + activeWorldMapId));
            }
            invalidateJourneyBindState("map_changed");
            saveProgress();
        } else if (ev == NativeExpansion.EV_PORTAL_LOCKED) {
            syncWorldStateFromNative(true);
            showToast(lastNoticeText.isEmpty() ? "Khu vực này chưa mở khóa." : lastNoticeText, 2.8f);
        } else if (ev == NativeExpansion.EV_DISCOVERY_FOUND) {
            syncWorldStateFromNative(true);
            syncQuestStateAndCutscene();
            saveProgress();
            showToast(lastNoticeText.isEmpty() ? "Khám phá điểm bí mật!" : lastNoticeText, 3.0f);
        } else if (ev == NativeExpansion.EV_OPEN_SHOP) {
            syncWorldStateFromNative(true);
            combatControls.cancelAll();
            if (game.view != null) game.view.pad.cancel();
            shopOverlay.show();
        } else if (ev == NativeExpansion.EV_OPEN_BLACKSMITH) {
            openTetsuyaBlacksmithOrForge();
        } else if (ev == NativeExpansion.EV_OPEN_DIALOGUE) {
            if (FgRuntimeBridge.isEnabled() && worldMode && activeWorldMapId == 101 && "lao_moc_su".equals(activeNpcId)) {
                notifyMap101MilestoneChecked(FgRuntimeBridge.MILESTONE_MAP101_LAO_MOC_SU, false);
            }
            syncWorldStateFromNative(true);
            syncQuestStateAndCutscene();
            if (questCutsceneOverlay.open) {
                clearAllHeldInputs();
                return;
            }
            activeDialogueLines = null;
            activeDialoguePortraitKey = "npc";
            String npcName = "Dân làng";
            if (worldMode) {
                WorldRenderer.NpcVisual nv = worldRenderer.findNpc(activeWorldMapId, activeNpcId);
                if (nv != null) {
                    activeDialogueLines = nv.dialogues;
                    activeDialoguePortraitKey = nv.portrait;
                    if (nv.name != null && !nv.name.isEmpty()) npcName = nv.name;
                }
                if (questDialogueOverlay.openForNpc(activeNpcId, questUiState, activeDialogueLines, activeDialoguePortraitKey, npcName)) {
                    clearAllHeldInputs();
                    return;
                }
            }
            inDialogue = true;
            dialogueIdx = 0;
            clearAllHeldInputs();
        } else if (ev == NativeExpansion.EV_CHEST_OPENED) {
            syncQuestStateAndCutscene();
            saveProgress();
            equipRenderer.syncFromNative();
            String rew = NativeExpansion.nativeConsumeRecentRewardsJson();
            if (rew != null && !rew.isEmpty()) rewardOverlay.showFromJson(rew);
            if (!worldMode) showToast("Mở Rương Huyết Nguyệt: +" + mapContent.chestRewardMoney + " Xu, +" + mapContent.chestRewardExp + " EXP!", 3.2f);
        } else if (ev == NativeExpansion.EV_SHRINE_SAVED) {
            syncQuestStateAndCutscene();
            saveProgress();
            showToast("Đã lưu điểm hồi sinh & hồi đầy HP/MP!", 2.6f);
        } else if (ev == NativeExpansion.EV_BOSS_DEFEATED) {
            saveProgress();
            equipRenderer.syncFromNative();
            String rew = NativeExpansion.nativeConsumeRecentRewardsJson();
            if (rew != null && !rew.isEmpty()) rewardOverlay.showFromJson(rew);
            showToast("Hạ gục " + mapContent.bossName + "! +" + mapContent.bossRewardExp + " EXP, +" + mapContent.bossRewardMoney + " Xu", 3.6f);
            bossBannerKind = 3; bossBannerAge = 0f; bossBannerMax = 2.4f;
        } else if (ev == NativeExpansion.EV_PLAYER_RESPAWN) {
            showToast("Hồi sinh tại Bia Hồi Sinh!", 2.2f);
        } else if (ev == NativeExpansion.EV_PLAYER_DEFEATED) {
            combatControls.cancelAll();
            if (game.view != null) game.view.pad.cancel();
        } else if (ev == NativeExpansion.EV_AWAKENING_START) {
            showToast("HUYẾT NGUYỆT THỨC TỈNH! (+20% Tốc đánh, +15% Tốc chạy, 5% Hút máu)", 2.8f);
        }
    }

    void stepAndRender(Canvas canvas, Controls pad, Overlay overlay, int worldW, boolean hd, float switchX, float expX) {
        positionExpansionControls(pad, worldW);
        long now = SystemClock.uptimeMillis();
        float elapsed = (now - lastFrameMs) / 1000f;
        float dt = Math.min(0.05f, Math.max(0.001f, elapsed));
        lastFrameMs = now;
        if (toastTimer > 0f) toastTimer -= dt;
        gfxSettings.recordFrameDt(elapsed);
        if (bossBannerKind > 0) {
            bossBannerAge += dt;
            if (bossBannerAge >= bossBannerMax) bossBannerKind = 0;
        }

        if (artGallery.open) {
            pad.state(-1);
            pad.prompt(0);
            artGallery.update(animReg, dt);
            if (artGallery.isMapBackdrop() && artGallery.isEnvShowcase() && artGallery.getPreviewWorldMapId() >= 101) {
                int pmId = artGallery.getPreviewWorldMapId();
                int gCam = artGallery.getZoneCameraX(worldW);
                mapAssets.ensureMapAssets(pmId);
                WorldRenderer.WorldMapData pm = worldRenderer.getMap(pmId);
                int gCamY = artGallery.getZoneCameraY(240);
                if (pm != null && pm.multiLayer) {
                    worldRenderer.renderCaveSkyAndBackdrop(canvas, pm, mapAssets, worldW, 240, gCam, gCamY, now);
                    canvas.save();
                    canvas.translate(-gCam, -gCamY);
                    worldRenderer.renderCaveWorldSpace(canvas, pm, mapAssets, gCam, gCamY, worldW, 240, now, null, 0, 0, false, false, null, null);
                    worldRenderer.renderMultiLayerForeground(canvas, pm, mapAssets, gCam, gCamY, worldW, 240, gCam + worldW / 2, gCamY + 140, false, now, null, 0);
                    canvas.restore();
                } else {
                    worldRenderer.renderSkyAndBackdrop(canvas, pm, mapAssets, envAssets, worldW, gCam, now);
                    canvas.save();
                    canvas.translate(-gCam, 0f);
                    worldRenderer.renderWorldSpace(canvas, pm, mapAssets, envAssets, animReg, gCam, worldW, now, null, null, null);
                    canvas.restore();
                }
                artGallery.render(canvas, animReg, vfxReg, combatRenderer, skillRenderer, damagePopup, worldW, 240, now, gfxQuality);
                return;
            }
            if (artGallery.isMapBackdrop()) {
                boolean previewHd = hd || artGallery.isEnvShowcase();
                int gCam = artGallery.getZoneCameraX(worldW);
                int gZone = artGallery.getZoneId(worldW);
                int gBossPhase = artGallery.getPreviewBossPhase();
                boolean gBossDead = artGallery.isPreviewBossDead();
                if (artGallery.isEnvShowcase()) {
                    boolean needsBoss = artGallery.isShowPreviewActors() && !gBossDead
                            && mapContent.bossX + 140 >= gCam && mapContent.bossX - 140 <= gCam + worldW;
                    for (int phase = 1; phase <= 3; phase++) {
                        if (!needsBoss || phase != gBossPhase) animReg.releaseBossPhase(phase);
                    }
                }
                boolean gSurge = (gZone == 5 && gBossPhase >= 3 && !gBossDead);
                envAssets.updateForCamera(gCam, worldW, gZone);
                envRenderer.drawSkyAndParallax(canvas, envAssets, atlas, worldW, gCam, now, previewHd,
                        gZone, gBossPhase, gBossDead, gSurge, gfxQuality);
                canvas.save();
                canvas.translate(-gCam, 0f);
                if (previewHd) {
                    envRenderer.drawMidgroundWorld(canvas, envAssets, mapContent, gCam, worldW, now, gfxQuality);
                    envRenderer.drawAllZonesTerrainAndWater(canvas, envAssets, mapContent, gCam, worldW, now,
                            gBossPhase, gBossDead, gfxQuality);
                    envRenderer.drawAllZonesProps(canvas, envAssets, mapContent, gCam, worldW, false, now,
                            gBossPhase, gBossDead, gfxQuality);
                    if (!artGallery.isEnvShowcase() || artGallery.isShowPreviewActors()) drawNpcOnly(canvas, gCam, worldW, now, true);
                    if (artGallery.isEnvShowcase() && artGallery.isShowPreviewActors()) {
                        drawGalleryPreviewActors(canvas, gCam, worldW, now, dt, gBossPhase, gBossDead);
                    }
                } else {
                    drawWaterfalls(canvas, gCam, worldW, now, false);
                    drawTerrainAndPlatforms(canvas, gCam, worldW, now, false);
                    drawLargePropsAndInteractables(canvas, gCam, worldW, false, now, false);
                }
                canvas.restore();
                envRenderer.drawForeground(canvas, envAssets, atlas, worldW, gCam, now, previewHd,
                        gZone, gBossPhase, gBossDead, gfxQuality);
            }
            artGallery.render(canvas, animReg, vfxReg, combatRenderer, skillRenderer, damagePopup, worldW, 240, now, gfxQuality);
            return;
        }

        lastWorldWForUi = worldW;
        if (questCutsceneOverlay.open) questCutsceneOverlay.update(dt);
        boolean questUiBlocking = questCutsceneOverlay.open || questDialogueOverlay.open || questJournalOverlay.open;
        pad.state((inDialogue || questUiBlocking) ? -1 : 1);
        pad.prompt(0);

        if (inventoryOverlay.open) inventoryOverlay.update(dt);
        if (rewardOverlay.open) rewardOverlay.update(dt);
        if (game.unifiedCombatActive) {
            ensureUnifiedCombatJourneyBound();
            syncPostArenaHeroStateIfPending();
        }
        if (isPostGameForgeVisible()) {
            postGameForgeOverlay.update(postGameForgeListener);
        }
        boolean cdeOverlayOpen = game.unifiedCombatActive && (skillBookOverlay.isVisible() || swordTrialOverlay.isVisible());
        boolean unifiedUiBlocking = Game.unifiedUiActive && unifiedUiHost != null && unifiedUiHost.shouldPauseGameplay();
        boolean uiBlocking = menuOpen || unifiedUiBlocking || inDialogue || questUiBlocking || gfxSettings.open || inventoryOverlay.open || rewardOverlay.open || worldMapOverlay.open || shopOverlay.open || cdeOverlayOpen || isPostGameForgeVisible() || diffModal.isVisible();
        boolean inTrialArena = isTrialArenaActive();
        NativeExpansion.nativeSetUiPaused(uiBlocking || inTrialArena);
        if (!uiBlocking) {
            int inputMask = taps | readInputMask(pad);
            taps = 0;
            float mx = ((inputMask & NativeExpansion.IN_RIGHT) != 0 ? 1f : 0f)
                     - ((inputMask & NativeExpansion.IN_LEFT) != 0 ? 1f : 0f);
            if (inTrialArena) {
                int skillSlot = ((inputMask & NativeExpansion.IN_SKILL1) != 0) ? 0
                              : ((inputMask & NativeExpansion.IN_SKILL2) != 0) ? 1
                              : ((inputMask & NativeExpansion.IN_SKILL3) != 0) ? 2
                              : ((inputMask & NativeExpansion.IN_SKILL4) != 0) ? 3 : -1;
                UnifiedCombatBridge.nativeStepInput(
                    dt, mx,
                    (inputMask & NativeExpansion.IN_JUMP) != 0,
                    (inputMask & NativeExpansion.IN_DASH) != 0,
                    (inputMask & NativeExpansion.IN_ATTACK) != 0,
                    skillSlot);
                if ((inputMask & NativeExpansion.IN_INTERACT) != 0) {
                    UnifiedCombatBridge.nativeInteractPuzzle();
                }
                unifiedCombatBridge.refreshState(true);
            } else {
                int ev = NativeExpansion.nativeStep(dt, inputMask, worldW);
                if (game.unifiedCombatActive) {
                    UnifiedCombatBridge.nativeStepOriginalMotionOnly(dt, mx, (inputMask & NativeExpansion.IN_ATTACK) != 0);
                    skillUnlockPollAcc += dt;
                    if (skillUnlockPollAcc >= 0.5f) {
                        skillUnlockPollAcc = 0f;
                        evaluateGameplaySkillUnlocksIfNeeded();
                    }
                    unifiedCombatBridge.refreshState(true);
                }
                if (ev != NativeExpansion.EV_NONE) {
                    handleEvent(ev);
                    if (!active) return;
                }
            }
        }
        renderLen = NativeExpansion.nativeFillRenderData(renderData);
        if (inTrialArena && renderLen >= HEADER_LEN) {
            renderData[4] = unifiedCombatBridge.getHeroHp();
            renderData[6] = unifiedCombatBridge.getHeroMp();
        }
        if (renderLen < HEADER_LEN + 1) return;

        int camX = renderData[0];
        NativeExpansion.nativeFillCameraAndWorld(camWorldState);
        // 3.5B6E2 Fix2: Render-only Zone D arena framing keeping Wolf God head clear of left joystick & Hero clear of right skill buttons
        if (worldMode && activeWorldMapId == 112 && renderData[1] >= 2210 && renderData[17] == 0 && lastWolfGodX >= 2210) {
            float heroX = renderData[1];
            float bossX = lastWolfGodX;
            float desiredMid = (heroX + bossX) * 0.5f;
            // Slight left-margin bias (0.50f -> 0.52f when Boss is on left) so Wolf God snout stays right of joystick
            float screenCenterRatio = (bossX < heroX) ? 0.53f : 0.47f;
            float desiredCam = desiredMid - worldW * screenCenterRatio;
            // Ensure Wolf God head (~56px from bossX) stays clear of left joystick (0..0.24*worldW) when room permits
            float bossHeadClearCam = (bossX - 56f) - worldW * 0.25f;
            if (bossX < heroX) {
                desiredCam = Math.min(desiredCam, bossHeadClearCam);
            }
            float minCamHero = heroX - worldW * 0.70f;
            float maxCamHero = heroX - worldW * 0.28f;
            desiredCam = Math.max(minCamHero, Math.min(maxCamHero, desiredCam));
            float arenaMinCam = 2130f;
            float arenaMaxCam = Math.max(2210f, 3520f - worldW);
            desiredCam = Math.max(arenaMinCam, Math.min(arenaMaxCam, desiredCam));
            float targetBias = desiredCam - camX;
            float step = (targetBias - domainCamBiasX) * Math.min(1f, dt * 5.2f);
            float maxStep = Math.max(4f, dt * 240f);
            if (step > maxStep) step = maxStep;
            else if (step < -maxStep) step = -maxStep;
            domainCamBiasX += step;
            camX = Math.max((int) arenaMinCam, Math.min((int) arenaMaxCam, Math.round(camX + domainCamBiasX)));
        } else if (worldMode && activeWorldMapId == 101 && worldW <= 460 && renderData[1] >= 90 && renderData[1] <= 240) {
            // 4.0BK Fix1 (BUG-40BK-05): Render-only Map 101 16:9 framing shifts Lao Moc Su (x=330) left of right skill buttons
            // while keeping Hero (x=116) strictly clear of left joystick (zero collider/portal/FG coordinate mutation)
            float joyRight = (Game.unifiedUiActive && unifiedUiHost != null) ? unifiedUiHost.getJoyVisualRightEdge() : (pad.joyX + 39f);
            float maxCamKeepingHeroClear = Math.max(0f, renderData[1] - (joyRight + 6f));
            float desiredMap101Cam = Math.min(32f, maxCamKeepingHeroClear);
            camX = Math.max(camX, Math.round(desiredMap101Cam));
        } else {
            domainCamBiasX += (0f - domainCamBiasX) * Math.min(1f, dt * 5.2f);
            if (Math.abs(domainCamBiasX) > 0.5f && worldMode && activeWorldMapId == 112) {
                camX = Math.max(0, Math.min(Math.max(0, 3520 - worldW), Math.round(camX + domainCamBiasX)));
            }
        }
        boolean multiLayer = (camWorldState[4] != 0);
        int camY = multiLayer ? camWorldState[1] : 0;
        activeCamY = camY;
        dynWorldLen = multiLayer ? NativeExpansion.nativeFillDynamicWorld(dynWorldData) : 0;
        int px = renderData[1], py = renderData[2];
        // 4.0BI Fix1 (BUG-40BI-03): Real gameplay Torii crossing milestone on Map 101 (no hardcoded coords)
        if (FgRuntimeBridge.isEnabled() && worldMode && activeWorldMapId == 101 && !map101ToriiNotified && px >= 210) {
            notifyMap101MilestoneChecked(FgRuntimeBridge.MILESTONE_MAP101_CROSS_TORII_CS01, false);
        }
        int facing = renderData[3];
        int pose = renderData[13], weapon = renderData[14], invuln = renderData[15];
        boolean chestOpen = renderData[16] != 0;
        boolean bossDead = renderData[17] != 0;
        int interactHint = renderData[18];
        int zoneId = renderData[19];
        int heroAnimState = renderData[20];
        int bossPhase = renderData[21];
        int awakenMs = renderData[26];
        int comboHits = renderData[27];
        int heroDeadState = renderData[28];
        float shakeX = gfxSettings.allowShake() ? renderData[29] * 0.1f : 0f;
        float shakeY = gfxSettings.allowShake() ? renderData[30] * 0.1f : 0f;
        int pdBannerMs = renderData[31];
        int ultDarkenPct = renderData[42];
        bossWeakMs = renderData[43];
        lastHeroDeadState = heroDeadState;
        lastInteractHint = interactHint;

        int qualityLevel = hd ? 1 : 0;

        if (zoneId != lastZoneId) {
            if (!worldMode && lastZoneId != -1) showToast(mapContent.zoneName(zoneId), 2.4f);
            lastZoneId = zoneId;
        }
        if (bossPhase != lastBossPhase && zoneId == 5 && !bossDead) {
            if (bossPhase == 2) {
                showToast("Sói Huyết Nguyệt nổi giận: PHASE 2 – CUỒNG NỘ!", 2.8f);
                bossBannerKind = 1; bossBannerAge = 0f; bossBannerMax = 1.6f;
            } else if (bossPhase == 3) {
                showToast("HUYẾT NGUYỆT THỨC TỈNH: PHASE 3!", 3.0f);
                bossBannerKind = 2; bossBannerAge = 0f; bossBannerMax = 1.8f;
            }
            lastBossPhase = bossPhase;
        }

        animCtrl.updateHero(heroAnimState, dt);
        animCtrl.updateNpc(inDialogue, dt);
        int decorQ = gfxSettings.effectiveDecorQuality();
        effectPool.setQualityTier(decorQ);
        effectPool.setHeroTarget(px, py - 22f);
        effectPool.update(dt);
        weather.update(dt, camX, worldW, zoneId, bossPhase, bossDead, gfxSettings.weatherEnabled, decorQ);

        // Lazy-load current & adjacent HD zone packs, recycle distant zones automatically
        envAssets.updateForCamera(worldMode ? (activeWorldMapId == 103 ? 950 : 0) : camX, worldW, 0);
        envRenderer.updateWaterInteraction(px, py, dt, gfxQuality);

        if (worldMode && (now - lastWorldStateSyncMs > 120L || fadeAlphaPct > 0 || bannerMs > 0 || (interactHint != 0 && interactLabel.isEmpty()))) {
            syncWorldStateFromNative(false);
            syncQuestStateAndCutscene();
            syncPostGameIfNeeded();
            lastWorldStateSyncMs = now;
        }

        // Direct rendering onto display canvas (cuts SwiftShader software overdraw by >50%)
        if (inTrialArena) {
            float arenaJoyRight = (Game.unifiedUiActive && unifiedUiHost != null)
                    ? unifiedUiHost.getJoyVisualRightEdge() : (pad.joyX + 39f);
            unifiedCombatBridge.drawIsolatedTrialArenaScene(canvas, worldW, 240, originalMotionHero, heroPartEnhancer, now, arenaJoyRight);
        } else {
        boolean bloodMoonSurge = (!worldMode && zoneId == 5 && bossPhase >= 3 && !bossDead) || ultDarkenPct > 10 || awakenMs > 0;
        if (worldMode) {
            WorldRenderer.WorldMapData curWMap = worldRenderer.getMap(activeWorldMapId);
            if (activeWorldMapId == 111 || activeWorldMapId == 112) {
                int mask = camWorldState[6];
                int arena = activeWorldMapId == 112 ? mask : 0;
                worldRenderer.setWolfGodDomainState((mask & 16) != 0, (arena & 1) != 0,
                        (arena & 2) != 0, (arena & 4) != 0, (arena & 8) != 0);
            }
            mapAssets.ensureMapAssets(activeWorldMapId);
            if (multiLayer && curWMap != null) {
                worldRenderer.renderCaveSkyAndBackdrop(canvas, curWMap, mapAssets, worldW, 240, camX, camY, now);
            } else {
                worldRenderer.renderSkyAndBackdrop(canvas, curWMap, mapAssets, envAssets, worldW, camX, now);
                if(postBound && activeWorldMapId==102)getOrInitPostGameWorldRenderer().drawMapDawnBackdrop(canvas,102,PostGameBridge.nativeGetMapVisualMask(102),worldW,240);
            }
        } else {
            envRenderer.drawSkyAndParallax(canvas, envAssets, atlas, worldW, camX, now, hd,
                    zoneId, bossPhase, bossDead, bloodMoonSurge, gfxQuality);
        }

        // Subtle sky darken during Skill 4 Ultimate (Huyet Nguyet Tram)
        if (ultDarkenPct > 0) {
            p.setColor(((int) (ultDarkenPct * 1.15f) << 24) | 0x0010040C);
            canvas.drawRect(0f, 0f, worldW, 240f, p);
        }

        // Layer 5: World space with camera shake
        canvas.save();
        canvas.translate(-camX + shakeX, -camY + shakeY);

        if (worldMode) {
            WorldRenderer.WorldMapData curWMap = worldRenderer.getMap(activeWorldMapId);
            if (multiLayer && curWMap != null) {
                if (activeWorldMapId == 109) {
                    worldRenderer.setTempleState(camWorldState[8], camWorldState[6] != 0, px, py);
                } else if (activeWorldMapId == 110) {
                    worldRenderer.setCaveState(camWorldState[5], camWorldState[6], px, py);
                } else if (activeWorldMapId == 111) {
                    worldRenderer.setMountainState(camWorldState[6], camWorldState[8], px, py);
                }
                if (lastLoadedDomainMapId == 112 && activeWorldMapId != 112) {
                    mapAssets.unloadDomainAssets();
                    if (animReg != null) animReg.unloadWolfGodPhases();
                }
                lastLoadedDomainMapId = activeWorldMapId;
                worldRenderer.renderCaveWorldSpace(canvas, curWMap, mapAssets, camX, camY, worldW, 240, now,
                        dynWorldData, dynWorldLen, camWorldState[5], camWorldState[6] != 0, camWorldState[7] != 0,
                        openedChests, completedDiscoveries);
            } else {
                worldRenderer.renderWorldSpace(canvas, curWMap, mapAssets, envAssets, animReg, camX, worldW, now,
                        openedChests, completedDiscoveries, inDialogue ? activeNpcId : null);
            }
        } else if (hd) {
            envRenderer.drawMidgroundWorld(canvas, envAssets, mapContent, camX, worldW, now, gfxQuality);
            envRenderer.drawAllZonesTerrainAndWater(canvas, envAssets, mapContent, camX, worldW, now,
                    bossPhase, bossDead, gfxQuality);
            envRenderer.drawAllZonesProps(canvas, envAssets, mapContent, camX, worldW, chestOpen, now,
                    bossPhase, bossDead, gfxQuality);
            drawNpcOnly(canvas, camX, worldW, now, true);
        } else {
            drawWaterfalls(canvas, camX, worldW, now, false);
            drawTerrainAndPlatforms(canvas, camX, worldW, now, false);
            drawLargePropsAndInteractables(canvas, camX, worldW, chestOpen, now, false);
        }

        // Entities, Danger Zones, Afterimages, Shadow Clones, Hero, Projectiles, VFX & Popups
        int cursor = drawEntities(canvas, camX, worldW, now, dt, hd, qualityLevel);
        if(postBound && worldMode && (activeWorldMapId==101 || activeWorldMapId==102))
            getOrInitPostGameWorldRenderer().drawPostGameProps(canvas,activeWorldMapId,PostGameBridge.nativeGetMapVisualMask(activeWorldMapId),camX,camY);
        drawCombatLayers(canvas, camX, worldW, px, py, facing, pose, weapon, invuln, heroAnimState, awakenMs, cursor, now, dt, hd, qualityLevel);
        if (worldMode && multiLayer && (activeWorldMapId == 106 || activeWorldMapId == 107)) {
            WorldRenderer.WorldMapData fgWMap = worldRenderer.getMap(activeWorldMapId);
            worldRenderer.renderMultiLayerForeground(canvas, fgWMap, mapAssets, camX, camY, worldW, 240,
                    px, py, heroAnimState == NativeExpansion.HERO_DASH, now, dynWorldData, dynWorldLen);
        }
        weather.renderWorld(canvas, vfxReg, camX, worldW, zoneId, chestOpen, mapContent.chestX, mapContent.chestY,
                gfxSettings.weatherEnabled, decorQ, now);

        canvas.restore();

        // Layer 6: Foreground branches, leaves, spirit fireflies (suppressed on Maps 106–110 so red maple leaves never leak)
        if (!(worldMode && (activeWorldMapId == 106 || activeWorldMapId == 107 || activeWorldMapId == 108 || activeWorldMapId == 109 || activeWorldMapId == 110 || activeWorldMapId == 111 || activeWorldMapId == 112))) {
            envRenderer.drawForeground(canvas, envAssets, atlas, worldW, camX, now, hd,
                    zoneId, bossPhase, bossDead, gfxQuality);
        }

        }

        // HUD Layer (ABOVE foreground branches!)
        canvas.save();
        canvas.translate(Math.max(0, pad.joyX - 55), 0);
        boolean useUnifiedUi = Game.unifiedUiActive;
        if (useUnifiedUi) {
            syncUnifiedUiAdapterFromEngine(worldW);
        }
        if (!useUnifiedUi) {
            combatHud.drawHeroBars(canvas, p, renderData);
        }
        canvas.restore();
        combatHud.drawComboCounter(canvas, p, worldW, comboHits);
        combatHud.drawPerfectDodgeBanner(canvas, p, worldW, pdBannerMs);
        if (ultDarkenPct > 0) {
            skillRenderer.drawUltimateCalligraphyBanner(canvas, worldW, ultDarkenPct);
        }
        if (!inTrialArena && bossBannerKind > 0) {
            skillRenderer.drawBossEventBanner(canvas, worldW, bossBannerKind, bossBannerAge / Math.max(0.1f, bossBannerMax));
        }
        boolean showQueenHud = !inTrialArena && worldMode && activeWorldMapId == 105 && bossIsSpiderQueen && bossHp > 0 && bossArenaEngaged && px >= 520;
        boolean showGuardianHud = !inTrialArena && worldMode && activeWorldMapId == 109 && bossIsAncientGuardian && bossHp > 0 && bossArenaEngaged && px >= 6240;
        boolean showWolfGodHud = !inTrialArena && worldMode && activeWorldMapId == 112 && bossIsWolfGod && bossHp > 0 && bossArenaEngaged && px >= 2210;
        if (isAnyFullscreenOverlayOpen()) {
            // BUG-40BK-04: Hide all Boss HUDs while any fullscreen overlay is active
        } else if (!inTrialArena && !worldMode && bossHp > 0 && Math.abs(px - mapContent.bossX) < 520) {
            combatHud.drawBossHud(canvas, p, worldW, 134f + Math.max(0, pad.joyX - 55), bossHp, bossMaxHp, bossPhaseHud, bossWeakMs);
        } else if (showQueenHud) {
            combatHud.drawSpiderQueenHud(canvas, p, worldW, 134f + Math.max(0, pad.joyX - 55), bossHp, bossMaxHp, bossPhaseHud, bossWeakMs);
        } else if (showGuardianHud) {
            combatHud.drawAncientGuardianHud(canvas, p, worldW, 134f + Math.max(0, pad.joyX - 55), bossHp, bossMaxHp, bossPhaseHud, bossState, bossWeakMs);
        } else if (showWolfGodHud) {
            combatHud.drawWolfGodHud(canvas, p, worldW, 134f + Math.max(0, pad.joyX - 55), bossHp, bossMaxHp, bossPhaseHud, bossState, bossWeakMs);
        }

        UiArtKit uiKit = UiArtKit.shared();
        local.ns3.expansion.Audio40K2Manager audioK2=local.ns3.expansion.Audio40K2Manager.getOrCreate(game);
        if(audioK2!=null){
            int audioMap=inTrialArena?unifiedCombatBridge.getActiveArenaId():(worldMode?activeWorldMapId:100);
            int audioBoss=inTrialArena?audioMap:((showQueenHud||showGuardianHud||showWolfGodHud)?audioMap:0);
            audioK2.updateScene(audioMap,postBound && audioMap==102,audioBoss,
                inTrialArena?unifiedCombatBridge.getBossPhase():bossPhaseHud,
                inDialogue||questDialogueOverlay.open||questCutsceneOverlay.open,
                menuOpen||unifiedUiBlocking||cdeOverlayOpen,renderData,
                game.unifiedCombatActive?unifiedCombatBridge.getEquippedSwordId():0,inTrialArena);
        }
        if (!inTrialArena && !isAnyFullscreenOverlayOpen() && heroDeadState == 0 && interactHint != 0) {
            String lbl = (worldMode && interactLabel != null && !interactLabel.isEmpty())
                    ? ("[Chạm] " + interactLabel)
                    : (interactHint == 1 ? "[Chạm] Về Làng"
                    : interactHint == 2 ? "[Chạm] Nói chuyện"
                    : interactHint == 3 ? "[Chạm] Mở Rương"
                    : "[Chạm] Bia Hồi Sinh");
            float bx = worldW * 0.5f;
            boolean bannerVisible = !(showQueenHud || showGuardianHud) && bannerMs > 0 && bannerTitle != null && !bannerTitle.isEmpty();
            float pillTop = bannerVisible ? 82f + MapNameBanner.topOffset(worldW) : 44f;
            float pillBot = pillTop + 18f;
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.1f);
            float halfW = Math.max(58f, p.measureText(lbl) * 0.5f + 16f);
            uiTmpR.set(bx - halfW, pillTop, bx + halfW, pillBot);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
            } else {
                p.setColor(0xdc111827);
                canvas.drawRoundRect(uiTmpR, 8f, 8f, p);
            }
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xD80A0408);
            canvas.drawText(lbl, bx + 0.5f, pillTop + 12.2f, p);
            p.setColor(0xfffff2d4);
            canvas.drawText(lbl, bx, pillTop + 11.7f, p);
        }

        boolean anyFullscreenOverlay = isAnyFullscreenOverlayOpen();
        // 4.0BK Fix1 (BUG-40BK-04): Draw UnifiedUiHost combat HUD BEFORE dedicated overlays & hide when any overlay is open
        if (useUnifiedUi && unifiedUiHost != null) {
            unifiedUiHost.drawCombatHudOnly(canvas, worldW, 240, anyFullscreenOverlay);
        }
        // Left Ninja Joystick & top-right quick potions (suppressed when UnifiedUiHost owns HUD or any overlay is open)
        if (!anyFullscreenOverlay && !inDialogue && heroDeadState == 0) {
            overlay.hd = hd;
            if (!useUnifiedUi) {
            if (uiKit.isReady()) {
                float jx = pad.joyX;
                float jy = pad.joyY;
                float ringR = 39f;
                uiTmpR.set(jx - ringR, jy - ringR, jx + ringR, jy + ringR);
                uiKit.drawRegion(canvas, "joy_ring", uiTmpR, pad.stick >= 0 ? 235 : 185);
                float kx = jx + pad.dx;
                float ky = jy + pad.dy;
                float knobR = 16.5f;
                uiTmpR.set(kx - knobR, ky - knobR, kx + knobR, ky + knobR);
                uiKit.drawRegion(canvas, "joy_knob", uiTmpR, pad.stick >= 0 ? 252 : 210);
                // Top-right quick-item medallions (* HP potion, # MP potion)
                if (pad.visible(2)) {
                    float pr = 15.5f;
                    uiTmpR.set(pad.CX[2] - pr, pad.CY[2] - pr, pad.CX[2] + pr, pad.CY[2] + pr);
                    uiKit.drawRegion(canvas, "btn_round_frame", uiTmpR, 240);
                    uiKit.drawIconFit(canvas, "ico_pot_hp", pad.CX[2], pad.CY[2], 19f, 245);
                }
                if (pad.visible(3)) {
                    float pr = 15.5f;
                    uiTmpR.set(pad.CX[3] - pr, pad.CY[3] - pr, pad.CX[3] + pr, pad.CY[3] + pr);
                    uiKit.drawRegion(canvas, "btn_round_frame", uiTmpR, 240);
                    uiKit.drawIconFit(canvas, "ico_pot_mp", pad.CX[3], pad.CY[3], 19f, 245);
                }
            } else {
                canvas.save();
                canvas.clipRect(0f, 48f, worldW * 0.38f, 180f);
                overlay.render(pad);
                canvas.restore();
                canvas.save();
                canvas.clipRect(worldW - 125f, 0f, worldW, 45f);
                overlay.render(pad);
                canvas.restore();
            }

            }
            if (!useUnifiedUi || unifiedUiHost == null || !unifiedUiHost.isAnyModalOrMenuOpen()) {
                combatControls.render(canvas, p, pxPaint, worldW, renderData, now);
            }
        }

        if (!useUnifiedUi && !anyFullscreenOverlay && heroDeadState == 0) {
            uiKit.drawTab(canvas, menuButton, false);
            uiKit.drawIconFit(canvas, "ico_settings", menuButton.left + 12f, menuButton.centerY(), 16f, 255);
            overlay.label("Menu", menuButton.left + 36f, menuButton.centerY(), 9f, 0xffffebc0);
            if (equipRenderer.getBadgeCount() > 0)
                uiKit.drawIconFit(canvas, "ico_starburst", menuButton.right - 3f, menuButton.top + 3f, 10f, 255);
        }

        if (toastTimer > 0f && !toastText.isEmpty() && !(worldMode && bannerMs > 0 && bannerTitle != null && !bannerTitle.isEmpty())) {
            canvas.save();
            canvas.translate(0, interactHint != 0 ? 56f : 26f);
            uiTmpR.set(worldW * 0.5f - 128f, 11f, worldW * 0.5f + 128f, 31f);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
            } else {
                p.setColor(0xd80b1220);
                canvas.drawRoundRect(uiTmpR, 7f, 7f, p);
            }
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.0f);
            p.setColor(0xD80A0408);
            canvas.drawText(toastText, worldW * 0.5f + 0.5f, 24.4f, p);
            p.setColor(0xffffe9b0);
            canvas.drawText(toastText, worldW * 0.5f, 23.9f, p);
            canvas.restore();
        }

        List<String> curDiag = (activeDialogueLines != null && !activeDialogueLines.isEmpty())
                ? activeDialogueLines : mapContent.npcDialogues;
        if (inDialogue && dialogueIdx < curDiag.size()) {
            drawDialogueBox(canvas, worldW, curDiag.get(dialogueIdx), hd);
            p.setTextAlign(Paint.Align.RIGHT);
            p.setTextSize(8.5f);
            p.setColor(0xffffd486);
            canvas.drawText("Chạm để tiếp tục  ›", worldW - 28, 224, p);
        }

        if (heroDeadState == 2) {
            combatHud.drawDefeatScreen(canvas, p, worldW, combatControls);
        }
        gfxSettings.drawFpsCounter(canvas, worldW);
        gfxSettings.renderPanel(canvas, worldW, 240);
        if (inventoryOverlay.open) {
            inventoryOverlay.render(canvas, itemAtlas, animReg, equipRenderer, worldW, now);
        }
        if (rewardOverlay.open) {
            rewardOverlay.render(canvas, itemAtlas, worldW);
        }
        if (shopOverlay.open) {
            shopOverlay.render(canvas, itemAtlas, mapAssets, worldW);
        }
        // 3.5B6D3 Fix5 (Item 6 / P2-04): Defer secondary map status pill while transition banner is visible
        boolean showWorldHints = worldMode && !inTrialArena && !anyFullscreenOverlay && !inDialogue;
        boolean mapBannerActive = !(showQueenHud || showGuardianHud)
                && bannerMs > 0 && bannerTitle != null && !bannerTitle.isEmpty();
        if (showWorldHints && activeWorldMapId == 109 && !showGuardianHud && !mapBannerActive) {
            int done = camWorldState[5];
            boolean gateOpen = camWorldState[6] != 0;
            uiTmpR.set(worldW - 136f, 47f, worldW - 6f, 65f);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
                uiKit.drawIconFit(canvas, "ico_spirit_seal", uiTmpR.left + 9.5f, uiTmpR.centerY(), 11f, 240);
            } else {
                p.setColor(0xCC1A0F1E);
                canvas.drawRoundRect(uiTmpR, 5f, 5f, p);
            }
            p.setStyle(Paint.Style.FILL);
            p.setColor(gateOpen ? 0xFF86EFAC : 0xFFFDE68A);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.4f);
            canvas.drawText(gateOpen ? "Cổng Đấu Trường: ĐÃ MỞ ✓" : ("Cơ quan Đền: " + done + "/3"), uiTmpR.centerX() + 4f, 59f, p);
        }
        if (showWorldHints && activeWorldMapId == 110 && !mapBannerActive) {
            int matched = camWorldState[5];
            boolean vaultOpen = (camWorldState[6] & 1) != 0;
            uiTmpR.set(worldW - 140f, 47f, worldW - 6f, 65f);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
                uiKit.drawIconFit(canvas, "ico_spirit_seal", uiTmpR.left + 9.5f, uiTmpR.centerY(), 11f, 240);
            } else {
                p.setColor(0xCC0D1824);
                canvas.drawRoundRect(uiTmpR, 5f, 5f, p);
            }
            p.setStyle(Paint.Style.FILL);
            p.setColor(vaultOpen ? 0xFF86EFAC : 0xFFBAE6FD);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.4f);
            canvas.drawText(vaultOpen ? "Kho Huyết Nguyệt: ĐÃ MỞ ✓" : ("Gương Thạch Anh: " + matched + "/3"), uiTmpR.centerX() + 4f, 59f, p);
        }
        if (showWorldHints && activeWorldMapId == 104 && !mapBannerActive) {
            int cocoons = camWorldState[5];
            uiTmpR.set(worldW - 124f, 47f, worldW - 6f, 65f);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
                uiKit.drawIconFit(canvas, "ico_spirit_seal", uiTmpR.left + 9.5f, uiTmpR.centerY(), 11f, 240);
            } else {
                p.setColor(0xCC120B1F);
                canvas.drawRoundRect(uiTmpR, 5f, 5f, p);
            }
            p.setStyle(Paint.Style.FILL);
            p.setColor(cocoons >= 3 ? 0xFF86EFAC : 0xFFE9D5FF);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.6f);
            canvas.drawText(cocoons >= 3 ? "Kén Phong Ấn: 3/3 ✓" : ("Kén Phong Ấn: " + cocoons + "/3"), uiTmpR.centerX() + 4f, 59f, p);
        }
        if (showWorldHints && camWorldState[11] != 0
                && !(mapBannerActive && MapNameBanner.topOffset(worldW) > 0f)) {
            int dir = camWorldState[11];
            boolean interactVisible = (heroDeadState == 0 && interactHint != 0);
            float ix = (dir == 1) ? 38f : (dir == 2 ? (interactVisible ? worldW - 86f : worldW - 38f) : worldW * 0.5f);
            // 3.5B6F Fix1 (BUG-35B6F-04): Compute ▲ Boss top edge from actual top-bar button bottom + 9dp (~9f logical) padding
            float topBarBottom = menuButton.bottom;
            float minClearCenterY = topBarBottom + 18f; // pill half-height 9f + 9f padding -> top edge at topBarBottom + 9f
            if (mapBannerActive) {
                minClearCenterY = Math.max(minClearCenterY, 84f);
            }
            float topSafeY = showQueenHud
                    ? Math.max(minClearCenterY, CombatHud.getSpiderQueenHudBottomY(worldW, 134f + Math.max(0, pad.joyX - 55)) + 13f)
                    : minClearCenterY;
            // 3.5B6F Fix3: Preserve exact clearance from btnInteract and btnSkill3
            float iy = (dir == 3) ? topSafeY : (dir == 4 ? (questTrackerHud.collapsed ? 196f : 171f) : (dir == 2 && interactVisible ? 91f : 112f));
            uiTmpR.set(ix - 30f, iy - 9f, ix + 30f, iy + 9f);
            if (uiKit.isReady()) {
                uiKit.drawButton(canvas, "btn_cancel", uiTmpR, false, false);
            } else {
                p.setColor(0xD07E22CE);
                canvas.drawRoundRect(uiTmpR, 5f, 5f, p);
            }
            p.setColor(0xFFFFF1D0);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.6f);
            String arrow = (dir == 1) ? "◄ Boss" : (dir == 2 ? "Boss ►" : (dir == 3 ? "▲ Boss" : "▼ Boss"));
            canvas.drawText(arrow, ix, iy + 2.8f, p);
        }
        if (!inTrialArena && camWorldState[9] != 0) {
            uiTmpR.set(worldW * 0.5f - 66f, 205f, worldW * 0.5f + 66f, 225f);
            if (uiKit.isReady()) {
                uiKit.drawNameplate(canvas, uiTmpR);
                uiKit.drawIconFit(canvas, "ico_skip", uiTmpR.right - 12f, uiTmpR.centerY(), 10f, 240);
            } else {
                p.setColor(0xCC0F172A);
                canvas.drawRoundRect(uiTmpR, 6f, 6f, p);
            }
            p.setColor(0xFFFDE68A);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(8.0f);
            canvas.drawText("Chạm để bỏ qua", worldW * 0.5f - 5f, 218f, p);
        }
        if (worldMapOverlay.open) {
            worldMapOverlay.render(canvas, mapAssets, worldW, now);
        }
        if (worldMode && !inTrialArena && !anyFullscreenOverlay) {
            if (heroDeadState == 0 && camWorldState[9] == 0) {
                questTrackerHud.render(canvas, questUiState, worldW);
            }
            if (!(showQueenHud || showGuardianHud)) mapNameBanner.render(canvas, worldW, bannerMs, bannerTitle, bannerSubtitle);
            transitionRenderer.render(canvas, worldW, 240, fadeAlphaPct);
        }
        if (game.unifiedCombatActive) {
            float safeHudLeft = 138f + Math.max(0f, pad.joyX - 55f);
            float safeHudRight = menuButton.left - 4f;
            boolean suppressDupArenaBossBar = useUnifiedUi && unifiedUiHost != null && inTrialArena;
            if (!anyFullscreenOverlay || swordTrialOverlay.isVisible()) {
                unifiedCombatBridge.drawSwordTrialOverlay(canvas, worldW, 240, swordTrialOverlay, safeHudLeft, safeHudRight, suppressDupArenaBossBar);
            }
            if (skillBookOverlay.isVisible()) unifiedCombatBridge.drawSkillBook(canvas, worldW, 240, skillBookOverlay);
        }
        if (!useUnifiedUi && menuOpen) drawQuickMenu(canvas, worldW);
        if (useUnifiedUi && unifiedUiHost != null) {
            unifiedUiHost.drawOverlaysOnly(canvas, worldW, 240);
            if(diffModal.isVisible())diffModal.render(canvas,worldW,240);
        }
        if (isPostGameForgeVisible()) {
            postGameForgeOverlay.draw(canvas, worldW, 240);
        }
        if (questJournalOverlay.open) {
            questJournalOverlay.render(canvas, questUiState, mapAssets, worldW);
        }
        if (questDialogueOverlay.open) {
            questDialogueOverlay.render(canvas, atlas, animReg, mapAssets, worldW);
        }
        if (questCutsceneOverlay.open) {
            questCutsceneOverlay.render(canvas, atlas, animReg, mapAssets, envAssets, worldW, now);
        }
    }

    private void drawParallaxLayers1To4(Canvas c, int w, int camX, long now, boolean hd, boolean bloodMoonSurge) {
        if (skyGrad == null) {
            skyGrad = new LinearGradient(0, 0, 0, 214,
                    new int[]{0xff07040e, 0xff160820, 0xff3b0c1e},
                    new float[]{0f, 0.56f, 1f}, Shader.TileMode.CLAMP);
        }
        p.setShader(skyGrad);
        c.drawRect(0, 0, w, 214, p);
        p.setShader(null);

        if (bloodMoonSurge && hd) {
            p.setColor(0x28be123c);
            c.drawRect(0, 0, w, 214, p);
        }

        int starCount = hd ? 42 : 20;
        for (int i = 0; i < starCount; i++) {
            int sx = Math.floorMod(i * 97 + 19 - (int) (camX * 0.02f), w);
            int sy = 8 + ((i * 37 + 11) % 92);
            int phase = (int) ((now / 190L + i * 7) % 10);
            int alpha = (phase < 2) ? 0x55 : (phase < 5 ? 0xbb : 0xff);
            p.setColor((alpha << 24) | ((i % 4 == 0) ? 0xffd0dc : 0xf1f5f9));
            float sz = (i % 5 == 0) ? 1.8f : 1.1f;
            c.drawRect(sx, sy, sx + sz, sy + sz, p);
        }

        p.setColor(hd ? 0x382a1030 : 0x242a1030);
        for (int i = 0; i < 4; i++) {
            float cx = Math.floorMod((int) (i * 155 - now / 130L - camX * 0.03f), w + 160) - 80;
            float cy = 22f + (i % 3) * 18f;
            c.drawRoundRect(cx, cy, cx + 96f, cy + 12f, 6f, 6f, p);
            c.drawRoundRect(cx + 18f, cy - 5f, cx + 74f, cy + 6f, 5f, 5f, p);
        }

        float moonCx = w * 0.72f - camX * 0.035f;
        if (moonCx < 64f) moonCx = 64f;
        float moonCy = 52f;
        if (hd) {
            p.setColor(bloodMoonSurge ? 0x2ce11d48 : 0x18e11d48); c.drawCircle(moonCx, moonCy, bloodMoonSurge ? 74f : 66f, p);
            p.setColor(0x2af43f5e); c.drawCircle(moonCx, moonCy, 48f, p);
            p.setColor(0x3efb7185); c.drawCircle(moonCx, moonCy, 36f, p);
        } else {
            p.setColor(0x24be123c); c.drawCircle(moonCx, moonCy, 42f, p);
        }
        if (atlas.bgMoon != null) {
            dstR.set(moonCx - 44f, moonCy - 44f, moonCx + 44f, moonCy + 44f);
            c.drawBitmap(atlas.bgMoon, null, dstR, pxPaint);
        }

        for (int i = 0; i < 3; i++) {
            float cx = Math.floorMod((int) (i * 190 - now / 78L - camX * 0.06f), w + 180) - 90;
            float cy = 38f + i * 16f;
            p.setColor(hd ? 0x621c081a : 0x481c081a);
            c.drawRoundRect(cx, cy, cx + 108f, cy + 9f, 5f, 5f, p);
            p.setColor(hd ? 0x36881337 : 0x22881337);
            c.drawRoundRect(cx + 12f, cy + 6f, cx + 92f, cy + 11f, 4f, 4f, p);
        }

        if (horizonGrad == null) {
            horizonGrad = new LinearGradient(0, 128, 0, 206, 0x00881337, 0x66be123c, Shader.TileMode.CLAMP);
        }
        if (hd) {
            p.setShader(horizonGrad);
            c.drawRect(0, 128, w, 206, p);
            p.setShader(null);
        }
        if (atlas.bgMountains != null) {
            drawTiledLayer(c, atlas.bgMountains, w, camX * 0.16f, 34f, 180f);
        }
        if (atlas.bgForest != null) {
            drawTiledLayer(c, atlas.bgForest, w, camX * 0.38f, 16f, 200f);
        }
        p.setColor(hd ? 0x246b102c : 0x146b102c);
        for (int i = 0; i < 4; i++) {
            float mx = Math.floorMod((int) (i * 150 - now / 62L - camX * 0.45f), w + 160) - 80;
            c.drawOval(mx, 148f + (i % 2) * 10f, mx + 155f, 198f, p);
        }
    }

    private void drawTiledLayer(Canvas c, Bitmap bmp, int viewW, float scrollX, float topY, float drawH) {
        int bw = bmp.getWidth();
        if (bw <= 0) return;
        int offset = Math.floorMod((int) scrollX, bw);
        for (int x = -offset; x < viewW; x += bw) {
            dstR.set(x, topY, x + bw, topY + drawH);
            c.drawBitmap(bmp, null, dstR, pxPaint);
        }
    }

    private void drawWaterfalls(Canvas c, int camX, int viewW, long now, boolean hd) {
        if (hd && envAssets.z3Loaded) return; // Rendered by EnvironmentRenderer HD 4-frame waterfall
        int shift = (int) ((now / 36L) % 24);
        for (int i = 0; i < mapContent.waterfalls.size(); i++) {
            MapContent.WaterfallDef wf = mapContent.waterfalls.get(i);
            if (wf.x + wf.w < camX - 24 || wf.x > camX + viewW + 24) continue;
            p.setColor(0xcc111827);
            c.drawRect(wf.x - 4, wf.yTop, wf.x + wf.w + 4, wf.yBot, p);
            p.setColor(0xaa0e7490);
            c.drawRect(wf.x, wf.yTop, wf.x + wf.w, wf.yBot, p);
            for (int sx = 4; sx < wf.w - 4; sx += 8) {
                p.setColor((sx % 16 == 4) ? 0xbb67e8f9 : 0x9922d3ee);
                for (int sy = wf.yTop + ((shift + sx * 3) % 24); sy < wf.yBot - 6; sy += 24) {
                    c.drawRect(wf.x + sx, sy, wf.x + sx + 3, Math.min(wf.yBot, sy + 14), p);
                }
            }
            p.setColor(0x99a5f3fc);
            c.drawOval(wf.x - 10, wf.yBot - 10, wf.x + wf.w + 10, wf.yBot + 4, p);
            p.setColor(0x55ecfeff);
            c.drawOval(wf.x - 16, wf.yBot - 14 - (shift % 4), wf.x + wf.w + 16, wf.yBot + 2, p);
        }
    }

    private void drawTerrainAndPlatforms(Canvas c, int camX, int viewW, long now, boolean hd) {
        Bitmap tiles = atlas.tiles;
        int ts = mapContent.tileSize;
        int wavePhase = (int) ((now / 180L) % 8);

        for (int s = 0; s < mapContent.terrainSegments.size(); s++) {
            MapContent.TerrainDef seg = mapContent.terrainSegments.get(s);
            int xStart = Math.max(seg.x0, ((camX / ts) - 1) * ts);
            int xEnd = Math.min(seg.x1, ((camX + viewW) / ts + 2) * ts);
            if (xStart >= xEnd) continue;

            boolean isRuins = (seg.x0 >= 2600 && seg.x1 <= 3300);

            for (int tx = xStart; tx < xEnd; tx += ts) {
                if (hd && envAssets.z3Loaded && tx >= EnvironmentRenderer.Z3_X0 && tx < EnvironmentRenderer.Z3_X1) continue;
                if (seg.water) {
                    if (tiles != null) {
                        drawTile(c, tiles, 6, tx, seg.y - 4);
                        drawTile(c, tiles, 7, tx, seg.y + ts - 4);
                    } else {
                        p.setColor(0xff0e7490);
                        c.drawRect(tx, seg.y - 4, tx + ts, 240, p);
                    }
                    p.setColor(0x88a5f3fc);
                    int rx = tx + ((tx / ts * 5 + wavePhase) % 16);
                    c.drawRect(rx, seg.y - 2, rx + 7, seg.y, p);
                } else {
                    int topTile;
                    if (isRuins) {
                        topTile = 3;
                    } else if (tx == seg.x0 && s > 0 && seg.y < mapContent.terrainSegments.get(s - 1).y) {
                        topTile = 4;
                    } else if (tx + ts >= seg.x1 && s + 1 < mapContent.terrainSegments.size() && seg.y < mapContent.terrainSegments.get(s + 1).y) {
                        topTile = 5;
                    } else {
                        topTile = ((tx / ts) % 3 == 0) ? 1 : 0;
                    }

                    if (tiles != null) {
                        drawTile(c, tiles, topTile, tx, seg.y);
                        // Preserved Đợt 1 fix: tiles 8 & 9 are waterfall tiles; use 4/5 for deep rock fill
                        for (int ty = seg.y + ts; ty < 240; ty += ts) {
                            int subTile = isRuins ? 4 : 5;
                            drawTile(c, tiles, subTile, tx, ty);
                        }
                    } else {
                        p.setColor(0xff1e1624);
                        c.drawRect(tx, seg.y, tx + ts, 240, p);
                    }
                }
            }
        }

        for (int i = 0; i < mapContent.platforms.size(); i++) {
            MapContent.PlatformDef pl = mapContent.platforms.get(i);
            if (pl.x + pl.w < camX - ts || pl.x > camX + viewW + ts) continue;
            if (hd && envAssets.z3Loaded && pl.x >= EnvironmentRenderer.Z3_X0 && pl.x < EnvironmentRenderer.Z3_X1) continue;
            if (pl.tile == 2 && pl.y >= 170 && pl.x >= 1800 && pl.x <= 2400) {
                p.setColor(0xff3b2316);
                c.drawRect(pl.x + 8, pl.y + 10, pl.x + 13, 212, p);
                c.drawRect(pl.x + pl.w - 13, pl.y + 10, pl.x + pl.w - 8, 212, p);
            }
            if (tiles != null) {
                for (int x = pl.x; x < pl.x + pl.w; x += ts) {
                    drawTile(c, tiles, pl.tile, x, pl.y);
                }
            }
        }

        for (int i = 0; i < mapContent.groundDecor.size(); i++) {
            MapContent.DecorDef d = mapContent.groundDecor.get(i);
            if (d.x + ts < camX - 16 || d.x > camX + viewW + 16) continue;
            if (hd && envAssets.z3Loaded && d.x >= EnvironmentRenderer.Z3_X0 && d.x < EnvironmentRenderer.Z3_X1) continue;
            if (tiles != null) drawTile(c, tiles, d.tile, d.x, d.y);
            if (hd && d.tile == 11) {
                p.setColor(0x3638bdf8);
                c.drawCircle(d.x + 12f, d.y + 14f, 12f, p);
            }
        }
    }

    private void drawTile(Canvas c, Bitmap tiles, int tileIdx, int x, int y) {
        int col = tileIdx % 6;
        int row = tileIdx / 6;
        srcR.set(col * 24, row * 24, (col + 1) * 24, (row + 1) * 24);
        dstR.set(x, y, x + 24, y + 24);
        c.drawBitmap(tiles, srcR, dstR, pxPaint);
    }

    private void drawLargePropsAndInteractables(Canvas c, int camX, int viewW, boolean chestOpen, long now, boolean hd) {
        if (atlas.propsBig != null) {
            float flicker = (float) Math.sin(now * 0.008) * 2.5f;
            for (int i = 0; i < mapContent.props.size(); i++) {
                MapContent.PropDef pr = mapContent.props.get(i);
                if (pr.type < 0 || pr.type >= PROP_SX.length) continue;
                if (hd && envAssets.z3Loaded && pr.x >= EnvironmentRenderer.Z3_X0 && pr.x < EnvironmentRenderer.Z3_X1) continue;
                int pw = PROP_SW[pr.type];
                int left = pr.x - pw / 2;
                if (left + pw < camX - 32 || left > camX + viewW + 32) continue;

                srcR.set(PROP_SX[pr.type], 0, PROP_SX[pr.type] + pw, 64);
                dstR.set(left, pr.y - 64, left + pw, pr.y);
                c.drawBitmap(atlas.propsBig, srcR, dstR, pxPaint);

                if (hd && pr.type == 3) {
                    p.setColor(0x34ffaa44);
                    c.drawCircle(pr.x, pr.y - 46f, 17f + flicker, p);
                    p.setColor(0x55ffe082);
                    c.drawCircle(pr.x, pr.y - 46f, 7f, p);
                } else if (hd && pr.type == 5) {
                    p.setColor(0x28f43f5e);
                    c.drawCircle(pr.x, pr.y - 34f, 18f + flicker, p);
                }
            }
        }

        Bitmap props = atlas.props;
        if (props != null) {
            int epY = mapContent.groundAt(mapContent.entryPortalX);
            if (Math.abs(mapContent.entryPortalX - camX - viewW * 0.5f) < viewW) {
                drawSmallProp(c, props, 3, mapContent.entryPortalX - 14, epY - 32);
            }
            int rpY = mapContent.groundAt(mapContent.returnPortalX);
            if (Math.abs(mapContent.returnPortalX - camX - viewW * 0.5f) < viewW) {
                drawSmallProp(c, props, 4, mapContent.returnPortalX - 14, rpY - 32);
            }
            for (int i = 0; i < mapContent.shrines.size(); i++) {
                MapContent.ShrineDef sh = mapContent.shrines.get(i);
                if (sh.x + 28 < camX - 24 || sh.x - 28 > camX + viewW + 24) continue;
                drawSmallProp(c, props, 2, sh.x - 14, sh.y - 32);
                if (hd) {
                    p.setColor(0x2838bdf8);
                    c.drawCircle(sh.x, sh.y - 18f, 16f, p);
                }
            }
            if (mapContent.chestX + 28 >= camX - 24 && mapContent.chestX - 28 <= camX + viewW + 24) {
                drawSmallProp(c, props, chestOpen ? 1 : 0, mapContent.chestX - 14, mapContent.chestY - 28);
            }
        }

        drawNpcOnly(c, camX, viewW, now, hd);
    }

    private void drawNpcOnly(Canvas c, int camX, int viewW, long now, boolean hd) {
        if (mapContent.npcX + 36 >= camX - 24 && mapContent.npcX - 36 <= camX + viewW + 24) {
            int npcY = mapContent.groundAt(mapContent.npcX);
            if (hd) {
                monsterRenderer.renderNpc(c, animReg, animCtrl.npcAnim, effectPool,
                        mapContent.npcX, npcY, mapContent.npcName, now);
            } else if (atlas.npcElder != null) {
                int f = (int) ((now / 520L) % 2);
                srcR.set(f * 24, 0, (f + 1) * 24, 34);
                dstR.set(mapContent.npcX - 12, npcY - 34, mapContent.npcX + 12, npcY);
                c.drawBitmap(atlas.npcElder, srcR, dstR, pxPaint);
            }
        }
    }

    /**
     * Read-only scale preview of Hero HD & iconic monsters/Boss in "Xem bản đồ" gallery mode.
     * Never modifies real C++ gameplay state.
     */
    private static final int[][] PREVIEW_SAMPLES = {
            {  600, NativeExpansion.ENT_MOB_WOLF,    0, -1 },
            { 1220, NativeExpansion.ENT_MOB_WOLF,    0, -1 },
            { 1480, NativeExpansion.ENT_MOB_SHADOW_NINJA, 2, -1 },
            { 2176, NativeExpansion.ENT_MOB_WISP,  1, -1 },
            { 2810, NativeExpansion.ENT_MOB_DEMON_SPIDER, 3, -1 },
            { 3090, NativeExpansion.ENT_MOB_SHADOW_NINJA, 2, -1 },
        };
    private final SpriteAnimator previewHero = new SpriteAnimator();
    private final BossRenderer previewBoss = new BossRenderer();
    private void drawGalleryPreviewActors(Canvas c, int camX, int viewW, long now, float dt,
                                          int bossPhase, boolean bossDead) {
        int hx = Math.max(96, Math.min(4080, camX + viewW / 2 - 44));
        int hy = mapContent.groundAt(hx);
        boolean inWater = (hx >= EnvironmentRenderer.Z3_WATER_X0 && hx <= EnvironmentRenderer.Z3_WATER_X1 && hy >= 204);
        previewHero.play(animReg.getClip("hero", "idle"), false);
        previewHero.update(dt);
        charRenderer.render(c, animReg, previewHero, effectPool,
                hx, hy, 1, 0, false, now, dt, inWater, 1);

        // Advance lightweight preview animators
        AnimationRegistry.AnimClip cWolf = animReg.getClip("wolf", "idle");
        AnimationRegistry.AnimClip cWisp = animReg.getClip("wisp", "idle");
        AnimationRegistry.AnimClip cNinja = animReg.getClip("shadow_ninja", "idle");
        AnimationRegistry.AnimClip cSpider = animReg.getClip("demon_spider", "idle");
        if (cWolf != null) { previewAnims[0].play(cWolf, false); previewAnims[0].update(dt); }
        if (cWisp != null) { previewAnims[1].play(cWisp, false); previewAnims[1].update(dt); }
        if (cNinja != null) { previewAnims[2].play(cNinja, false); previewAnims[2].update(dt); }
        if (cSpider != null) { previewAnims[3].play(cSpider, false); previewAnims[3].update(dt); }

        int[][] samples = PREVIEW_SAMPLES;
        for (int i = 0; i < samples.length; i++) {
            int mx = samples[i][0];
            if (mx + 90 < camX || mx - 90 > camX + viewW) continue;
            int my = mapContent.groundAt(mx);
            if (samples[i][1] == NativeExpansion.ENT_MOB_WISP) my -= 74;
            monsterRenderer.renderMonster(c, animReg, previewAnims[samples[i][2]], effectPool,
                    samples[i][1], mx, my, samples[i][3], 100, 100, 0, false, 1);
        }

        if (!bossDead && mapContent.bossX + 140 >= camX && mapContent.bossX - 140 <= camX + viewW) {
            animReg.ensureBossPhaseLoaded(bossPhase);
            String bKey = bossPhase >= 3 ? "boss_blood_wolf_p3" : (bossPhase == 2 ? "boss_blood_wolf_p2" : "boss_blood_wolf_p1");
            AnimationRegistry.AnimClip cBoss = animReg.getClip(bKey, "idle");
            if (cBoss != null) { previewAnims[4].play(cBoss, false); previewAnims[4].update(dt); }
            int by = mapContent.groundAt(mapContent.bossX);
            previewBoss.render(c, animReg, previewAnims[4], effectPool,
                    mapContent.bossX, by, -1, 0, bossPhase, false, now, dt, 1);
        }
    }

    private void drawSmallProp(Canvas c, Bitmap props, int frame, int x, int y) {
        srcR.set(frame * 28, 0, (frame + 1) * 28, 32);
        dstR.set(x, y, x + 28, y + 32);
        c.drawBitmap(props, srcR, dstR, pxPaint);
    }

    private void drawHeroClassic(Canvas c, int px, int py, int facing, int pose, int weapon, boolean invuln, boolean hd) {
        if (invuln && ((SystemClock.uptimeMillis() / 70L) % 2L == 0L)) return;
        if (hd) expHero.start(c, px, py, facing == 1 ? 1 : 0, pose, weapon, 0, 0);

        Bitmap head = hd ? expHero.part(heroHeadId, heroHeadHi, px - 10, py - 33, 21, 19) : heroHeadClassic;
        Bitmap body = hd ? expHero.part(heroBodyId, heroBodyHi, px - 10, py - 17, 21, 11) : heroBodyClassic;
        int frame = pose == 13 ? 6 : (pose >= 1 && pose <= 4 ? pose : 0);
        Bitmap legs = hd ? expHero.part(heroLegsId + frame, legs2[frame], px - 7, py - 8, 15, 8) : legs1[frame];
        float bob = hd ? expHero.offset(heroHeadId) : 0f;

        c.save();
        c.translate(px, py);
        if (facing < 0) c.scale(-1f, 1f);
        if (legs != null && legs1[frame] != null) {
            float half = legs1[frame].getWidth() * .5f;
            dstR.set(-half, -legs1[frame].getHeight(), half, 0f);
            c.drawBitmap(legs, null, dstR, pxPaint);
        }
        if (body != null) {
            dstR.set(-10f, -18f + bob, 11f, -7f + bob);
            c.drawBitmap(body, null, dstR, pxPaint);
        }
        if (head != null) {
            dstR.set(-10f, -34f + bob, 11f, -15f + bob);
            c.drawBitmap(head, null, dstR, pxPaint);
        }
        c.restore();

        if (hd) expHero.finish();
    }

    // One vault warden in Map 110. Keep all positions in world coordinates.
    private int vaultX, vaultY, vaultId = -1, chainX, chainY, chainDir;
    private long chainLastSeen = -1L;

    private int drawEntities(Canvas c, int camX, int w, long now, float dt, boolean hd, int qualityLevel) {
        int idx = HEADER_LEN;
        if (idx >= renderLen) return idx;
        int entCount = renderData[idx++];
        int previousWarden = vaultId;
        vaultId = -1;
        bossHp = -1; bossMaxHp = 1; bossState = 0; bossPhaseHud = 1;
        bossIsSpiderQueen = false; bossIsAncientGuardian = false; bossIsWolfGod = false; bossArenaEngaged = false; lastWolfGodX = -1;

        for (int i = 0; i < entCount && idx + 10 < renderLen; i++) {
            int eid = renderData[idx++];
            int type = renderData[idx++];
            int ex = renderData[idx++], ey = renderData[idx++];
            int facing = renderData[idx++];
            int ehp = renderData[idx++], emax = renderData[idx++];
            int state = renderData[idx++], phase = renderData[idx++];
            int frame = renderData[idx++];
            int flags = renderData[idx++];
            boolean hurt = (flags & 8) != 0;

            if (activeWorldMapId == 110 && type == NativeExpansion.ENT_ELITE_VAULT_WARDEN &&
                    ehp > 0 && state != NativeExpansion.AI_DEAD) {
                vaultId = eid;
                vaultX = ex;
                vaultY = ey;
            }
            if (type == NativeExpansion.ENT_MINI_BOSS_WOLF) {
                bossHp = ehp; bossMaxHp = emax; bossState = state; bossPhaseHud = phase;
                boolean nearBoss = Math.abs(ex - (camX + w * 0.5f)) < 980f;
                animReg.updateBossPhaseMemory(phase, (float) ehp / Math.max(1, emax),
                        state == NativeExpansion.AI_TRANSFORM, nearBoss);
            } else if (type == NativeExpansion.ENT_BOSS_SPIDER_QUEEN) {
                bossHp = ehp; bossMaxHp = emax; bossState = state; bossPhaseHud = phase;
                bossIsSpiderQueen = true;
                bossArenaEngaged = (flags & 64) != 0;
                animReg.ensureSpiderQueenPhaseLoaded(phase);
            } else if (type == NativeExpansion.ENT_BOSS_WOLF_GOD) {
                int realPhase = phase & 0x0F;
                bossHp = ehp; bossMaxHp = emax; bossState = state; bossPhaseHud = realPhase;
                bossIsWolfGod = true;
                lastWolfGodX = ex;
                bossArenaEngaged = (flags & 64) != 0;
                animReg.ensureWolfGodPhaseLoaded(realPhase);
            } else if (type == NativeExpansion.ENT_BOSS_ANCIENT_GUARDIAN) {
                int realPhase = phase & 0x0F;
                bossHp = ehp; bossMaxHp = emax; bossState = state; bossPhaseHud = realPhase;
                bossIsAncientGuardian = true;
                bossArenaEngaged = (flags & 64) != 0;
                animReg.ensureAncientGuardianPhaseLoaded(realPhase);
            }

            boolean onScreen = (ex + 130 >= camX && ex - 130 <= camX + w)
                    && (ey + 120 >= activeCamY && ey - 160 <= activeCamY + 240);
            SpriteAnimator anim = animCtrl.updateEntity(eid, type, state, phase, frame, hurt, dt, onScreen);
            if (!onScreen) continue;

            if (type == NativeExpansion.ENT_MINI_BOSS_WOLF) {
                bossRenderer.render(c, animReg, vfxReg, weather, anim, effectPool, ex, ey, facing, state, phase, hurt,
                        now, dt, qualityLevel, gfxSettings.allowAfterimages());
            } else if (type == NativeExpansion.ENT_BOSS_SPIDER_QUEEN) {
                bossRenderer.renderSpiderQueen(c, animReg, vfxReg, anim, effectPool, ex, ey, facing, state, phase, hurt,
                        now, qualityLevel);
            } else if (type == NativeExpansion.ENT_BOSS_ANCIENT_GUARDIAN) {
                bossRenderer.renderAncientGuardian(c, animReg, vfxReg, anim, effectPool, ex, ey, facing, state, phase, hurt,
                        now, qualityLevel);
            } else {
                monsterRenderer.renderMonster(c, animReg, vfxReg, anim, effectPool, type, ex, ey, facing, ehp, emax,
                        state, phase, hurt, now, qualityLevel);
            }
            // Status badges (Stun / Burn)
            if ((flags & 1) != 0) {
                p.setColor(0xFFFDE047);
                c.drawCircle(ex - 5f, ey - 32f, 2f, p);
                c.drawCircle(ex + 5f, ey - 32f, 2f, p);
            }
            if ((flags & 2) != 0) {
                p.setColor(0xFFFF6A24);
                c.drawCircle(ex, ey - 18f, 3.2f, p);
            }
        }
        if (vaultId < 0 || vaultId != previousWarden) chainLastSeen = -1L;
        return idx;
    }

    private void drawCombatLayers(Canvas c, int camX, int w, int px, int py, int facing, int pose, int weapon,
                                  int invuln, int heroAnimState, int awakenMs, int startIdx,
                                  long now, float dt, boolean hd, int qualityLevel) {
        int idx = startIdx;
        if (idx >= renderLen) return;

        // Parse section offsets first so DangerZones & Afterimages draw behind Hero, VFX/Popups draw in front
        int projStart = idx;
        int projCount = renderData[idx++];
        idx += projCount * 5;
        if (idx >= renderLen) idx = renderLen;

        int popStart = idx;
        int popCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += popCount * 4;

        int partStart = idx;
        int partCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += partCount * 4;

        int cloneStart = idx;
        int cloneCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += cloneCount * 4;

        int afStart = idx;
        int afCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += afCount * 5;

        int vfxStart = idx;
        int vfxCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += vfxCount * 5;

        int dzStart = idx;
        int dzCount = (idx < renderLen) ? renderData[idx++] : 0;
        idx += dzCount * 5;

        int orbStart = idx;
        int orbCount = (idx < renderLen) ? renderData[idx++] : 0;

        // 1. Boss Danger Zones on ground (behind characters, clearly visible safe gaps!)
        for (int i = 0; i < dzCount; i++) {
            int o = dzStart + 1 + i * 5;
            if (o + 4 >= renderLen) break;
            skillRenderer.drawDangerZone(c, p, vfxReg, renderData[o], renderData[o + 1], renderData[o + 2],
                    renderData[o + 3], renderData[o + 4] != 0);
        }

        // 2. Dash Afterimages & Shadow Clones
        boolean awakened = awakenMs > 0;
        if (hd && gfxSettings.allowAfterimages()) {
            int maxAf = (gfxSettings.effectiveDecorQuality() == EnvironmentRenderer.QUALITY_LOW) ? Math.min(afCount, 2) : afCount;
            for (int i = 0; i < maxAf; i++) {
                int o = afStart + 1 + i * 5;
                if (o + 4 >= renderLen) break;
                combatRenderer.drawAfterimage(c, animReg, renderData[o], renderData[o + 1],
                        renderData[o + 2], renderData[o + 3], renderData[o + 4], awakened);
            }
        }
        for (int i = 0; i < cloneCount; i++) {
            int o = cloneStart + 1 + i * 4;
            if (o + 3 >= renderLen) break;
            combatRenderer.drawShadowClone(c, animReg, renderData[o], renderData[o + 1],
                    renderData[o + 2], renderData[o + 3], now, gfxQuality);
        }

        int skillQuality = gfxSettings.skillVfxFull ? gfxQuality : EnvironmentRenderer.QUALITY_LOW;
        // 3. Hero Awakening Aura + Hero Sprite (HD 96x96 or Classic) + Dash Wind
        if (awakened && hd) {
            combatRenderer.drawAwakeningAura(c, vfxReg, px, py, facing, awakenMs, now, skillQuality);
        }
        boolean inWater = (px >= 1824 && px <= 2376 && py >= 204);
        if (hd) {
            equipRenderer.drawBehindHero(c, itemAtlas, px, py, facing, heroAnimState, now);
            if (game.unifiedCombatActive && originalMotionHero.isReady()) {
                originalMotionHero.render(c, unifiedCombatBridge, heroPartEnhancer,
                        px, py, facing, heroAnimState, invuln != 0, now);
            } else {
                charRenderer.render(c, animReg, animCtrl.heroAnim, effectPool,
                        px, py, facing, heroAnimState, invuln != 0, now, dt, inWater, qualityLevel);
                equipRenderer.drawInFrontOfHero(c, itemAtlas, px, py, facing, heroAnimState, now);
            }
            if (renderData[23] != 0) {
                monsterRenderer.drawHeroStatusEffects(c, vfxReg, px, py, true, now);
            }
            if (heroAnimState == NativeExpansion.HERO_DASH) {
                combatRenderer.drawDashWind(c, vfxReg, px, py, facing, now, awakened, skillQuality);
                if (inWater && (now - lastTerrainReactMs) > 180L) {
                    weather.spawnTerrainReaction(WeatherSystem.REACT_WATER_SPLASH, px, py, facing);
                    lastTerrainReactMs = now;
                } else if (renderData[19] == 1 && (now - lastTerrainReactMs) > 220L) {
                    weather.pushParticlesFrom(px, py - 12f, 95f, 85f);
                    lastTerrainReactMs = now;
                }
            }
        } else {
            drawHeroClassic(c, px, py, facing, pose, weapon, invuln != 0, false);
        }

        // 4. Projectiles (Fire Dragon, Blood Crescent, Boss Claw/Wave, Shuriken, Web, Venom)
        for (int i = 0; i < projCount; i++) {
            int o = projStart + 1 + i * 5;
            if (o + 4 >= renderLen) break;
            int x = renderData[o], y = renderData[o + 1], col = renderData[o + 2];
            int kind = renderData[o + 3], vx = renderData[o + 4];
            if (kind == NativeExpansion.PROJ_FIRE_DRAGON && x >= EnvironmentRenderer.Z3_WATER_X0 && x <= EnvironmentRenderer.Z3_WATER_X1 && y >= 175 && (now - lastTerrainReactMs) > 160L) {
                weather.spawnTerrainReaction(WeatherSystem.REACT_STEAM, x, 206f, vx >= 0 ? 1 : -1);
                lastTerrainReactMs = now;
            }
            if (kind == NativeExpansion.PROJ_WARDEN_CHAIN) {
                if (vaultId < 0) continue;
                chainX = x;
                chainY = y;
                chainDir = vx >= 0 ? 1 : -1;
                chainLastSeen = now;
            }
            if (!skillRenderer.drawSkillProjectile(c, vfxReg, pxPaint, kind, x, y, vx, now, camX, w, skillQuality)) {
                monsterRenderer.renderProjectile(c, animReg, vfxReg, x, y, vx, col, kind == 0, kind, now, hd, vaultX, vaultY);
            }
        }

        // After native contact/expiry only the artwork retracts. No return projectile or hit.
        if (vaultId >= 0 && chainLastSeen >= 0 && now > chainLastSeen) {
            float t = (now - chainLastSeen) / 180f;
            if (t < 1f) {
                float x0 = vaultX + chainDir * 18f, y0 = vaultY - 22f;
                monsterRenderer.renderWardenChain(c, vfxReg, x0, y0,
                        chainX + (x0 - chainX) * t, chainY + (y0 - chainY) * t,
                        chainDir, (int)(235 * (1f - t)));
            } else chainLastSeen = -1L;
        }

        // 5. Combat & Skill VFX sheets (HD 3.5B4A sprite sheets + pooled secondary triggers)
        for (int i = 0; i < vfxCount; i++) {
            int o = vfxStart + 1 + i * 5;
            if (o + 4 >= renderLen) break;
            int kind = renderData[o], vx = renderData[o + 1], vy = renderData[o + 2];
            int vf = renderData[o + 3], pct = renderData[o + 4];
            if (kind == NativeExpansion.VFX_LIFESTEAL && pct <= 18 && (now - lastLifestealSpawnMs) > 160L) {
                effectPool.spawnLifestealOrb(vx, vy);
                lastLifestealSpawnMs = now;
            } else if (kind == NativeExpansion.VFX_ULT_SLASH_5 && pct <= 22 && (now - lastHiganbanaSpawnMs) > 280L) {
                effectPool.spawnHiganbanaBurst(vx, vy);
                weather.pushParticlesFrom(vx, vy, 160f, 115f);
                lastHiganbanaSpawnMs = now;
            } else if (kind == NativeExpansion.VFX_LIGHTNING && pct <= 20 && vx >= EnvironmentRenderer.Z3_WATER_X0 && vx <= EnvironmentRenderer.Z3_WATER_X1 && (now - lastTerrainReactMs) > 220L) {
                weather.spawnTerrainReaction(WeatherSystem.REACT_WATER_ELECTRIC, vx, 206f, vf);
                lastTerrainReactMs = now;
            } else if (kind == NativeExpansion.VFX_SLASH_3 && pct <= 20 && (now - lastTerrainReactMs) > 220L) {
                boolean onBridge = (vx >= 1800 && vx <= 2400 && vy <= 185);
                weather.spawnTerrainReaction(onBridge ? WeatherSystem.REACT_DEBRIS_WOOD : WeatherSystem.REACT_DEBRIS_ROCK, vx, vy + 14f, vf);
                lastTerrainReactMs = now;
            }
            if (!bossRenderer.drawSpiderQueenVfx(c, vfxReg, kind, vx, vy, vf, pct / 100f)
                    && !combatRenderer.drawCombatVfx(c, vfxReg, kind, vx, vy, vf, pct, awakened, camX, w, skillQuality)) {
                skillRenderer.drawSkillVfx(c, vfxReg, pxPaint, kind, vx, vy, vf, pct, camX, w, skillQuality);
            }
        }

        // 6. Particles (capped by gfxQuality & Classic/HD), Loot Orbs & Pooled Foreground VFX
        int partCap = !hd ? 12 : (skillQuality == EnvironmentRenderer.QUALITY_LOW ? 12 : (skillQuality == EnvironmentRenderer.QUALITY_MED ? 28 : partCount));
        int maxParts = Math.min(partCount, partCap);
        Bitmap snowPartBmp = (hd && worldMode && activeWorldMapId == 111)
                ? mapAssets.getWorldBitmap("mountain_snow_particle") : null;
        for (int i = 0; i < maxParts; i++) {
            int o = partStart + 1 + i * 4;
            if (o + 3 >= renderLen) break;
            int x = renderData[o], y = renderData[o + 1], sz = renderData[o + 2], col = renderData[o + 3];
            if (x < camX - 24 || x > camX + w + 24) continue;
            if (snowPartBmp != null && !snowPartBmp.isRecycled()
                    && (col == 0xffe0f2fe || col == 0xffbae6fd || col == 0xff7dd3fc || col == 0xffe2e8f0)) {
                float r = Math.max(2.5f, sz * 1.45f);
                dstR.set(x - r, y - r, x + r, y + r);
                hdPortraitPaint.setAlpha(215);
                c.drawBitmap(snowPartBmp, null, dstR, hdPortraitPaint);
                hdPortraitPaint.setAlpha(255);
            } else {
                p.setColor(col);
                c.drawRect(x, y, x + Math.max(1, sz), y + Math.max(1, sz), p);
            }
        }
        for (int i = 0; i < orbCount; i++) {
            int o = orbStart + 1 + i * 3;
            if (o + 2 >= renderLen) break;
            combatRenderer.drawLootOrb(c, p, renderData[o], renderData[o + 1], renderData[o + 2]);
        }
        effectPool.renderForegroundFx(c, vfxReg, camX, w);

        // 7. Smart Anti-Overlap Floating Damage Popups (respects GraphicsSettings toggle)
        if (gfxSettings.damagePopupsEnabled) {
            damagePopup.beginFrame();
            for (int i = 0; i < popCount; i++) {
                int o = popStart + 1 + i * 4;
                if (o + 3 >= renderLen) break;
                damagePopup.draw(c, p, renderData[o], renderData[o + 1], renderData[o + 2], renderData[o + 3]);
            }
        }
    }

    private void drawForegroundLayer6(Canvas c, int w, int camX, long now, boolean hd, int zoneId) {
        if (atlas.fgBranches != null) {
            drawTiledLayer(c, atlas.fgBranches, w, camX * 1.28f, 0f, 44f);
        }

        p.setColor(zoneId == 3 ? (hd ? 0x2622d3ee : 0x1622d3ee) : (hd ? 0x26be123c : 0x16be123c));
        for (int i = 0; i < 4; i++) {
            float mx = Math.floorMod((int) (i * 140 - now / 42L - camX * 1.15f), w + 140) - 70;
            c.drawOval(mx, 178f + (i % 2) * 8f, mx + 138f, 210f, p);
        }

        int leafCount = hd ? 16 : 8;
        for (int i = 0; i < leafCount; i++) {
            int drift = 18 + (i % 15);
            float lx = Math.floorMod(i * 97 - (int) (now * drift / 850L) - (int) (camX * 1.2f), w);
            float ly = Math.floorMod(i * 53 + (int) (now * drift / 1350L), 198);
            p.setColor((i % 2 == 0) ? 0xccf43f5e : 0xccfb7185);
            c.drawRect(lx, ly, lx + 3.2f, ly + 1.8f, p);
        }

        if (hd) {
            int moteCount = (zoneId == 3 || zoneId == 5) ? 16 : 10;
            for (int i = 0; i < moteCount; i++) {
                float fx = Math.floorMod(i * 113 + (int) (Math.sin(now * 0.0018 + i) * 14) - (int) (camX * 1.1f), w);
                float fy = (zoneId == 5)
                        ? Math.floorMod(200 - i * 29 - (int) (now / 38L), 192)
                        : 68f + ((i * 31) % 120) + (float) Math.cos(now * 0.0024 + i) * 6f;
                int col = (zoneId == 3) ? 0xcc67e8f9 : (zoneId == 5 ? 0xccfb7185 : 0xccfde68a);
                p.setColor(col);
                c.drawRect(fx, fy, fx + 2f, fy + 2f, p);
            }
        }
    }

    private void drawDialogueBox(Canvas c, int w, String text, boolean hd) {
        UiArtKit uiKit = UiArtKit.shared();
        uiTmpR.set(12f, 148f, w - 12f, 234f);
        if (uiKit.isReady()) {
            uiKit.drawScrollHoriz(c, uiTmpR);
        } else {
            p.setColor(0xec0b1220);
            c.drawRoundRect(uiTmpR, 8f, 8f, p);
        }
        p.setStyle(Paint.Style.FILL);

        float textLeft = 32f;
        Bitmap porBmp = ("npc".equals(activeDialoguePortraitKey) || activeDialoguePortraitKey == null)
                ? animReg.npcPortrait : mapAssets.getNpcPortrait(activeDialoguePortraitKey);
        if (porBmp == null) porBmp = animReg.npcPortrait;
        if (hd && porBmp != null && !porBmp.isRecycled()) {
            dstR.set(28f, 160f, 82f, 214f);
            if (uiKit.isReady()) {
                uiTmpR.set(24f, 156f, 86f, 218f);
                uiKit.drawPortraitFrame(c, uiTmpR);
            }
            c.drawBitmap(porBmp, null, dstR, hdPortraitPaint);
            textLeft = 92f;
        }

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(8.8f);
        p.setColor(uiKit.isReady() ? 0xff2b1812 : 0xfff8fafc);
        String[] words = text.split("\\s+");
        StringBuilder line = new StringBuilder();
        float maxW = w - textLeft - 28f;
        float y = 170f;
        int lines = 0;
        for (int i = 0; i < words.length; i++) {
            String cand = line.length() == 0 ? words[i] : line + " " + words[i];
            if (p.measureText(cand) > maxW && line.length() > 0) {
                c.drawText(line.toString(), textLeft, y + lines * 12.5f, p);
                lines++;
                line = new StringBuilder(words[i]);
                if (lines >= 4) break;
            } else {
                line = new StringBuilder(cand);
            }
        }
        if (line.length() > 0 && lines < 4) {
            c.drawText(line.toString(), textLeft, y + lines * 12.5f, p);
        }
    }

    private void syncWorldStateFromNative(boolean forceAssets) {
        try {
            String raw = NativeExpansion.nativeGetActiveMapStateJson();
            if (raw == null || raw.isEmpty()) return;
            JSONObject o = new JSONObject(raw);
            int newMapId = o.optInt("mapId", 100);
            worldMode = o.optBoolean("worldMode", false);
            fadeAlphaPct = o.optInt("fadeAlpha", 0);
            bannerMs = o.optInt("bannerMs", 0);
            bannerTitle = o.optString("bannerTitle", "");
            bannerSubtitle = o.optString("bannerSubtitle", "");
            interactLabel = o.optString("interactLabel", "");
            activeNpcId = o.optString("activeNpcId", "");
            lastNoticeText = o.optString("lastNotice", "");
            openedChests.clear();
            JSONArray chArr = o.optJSONArray("openedChests");
            if (chArr != null) {
                for (int i = 0; i < chArr.length(); i++) openedChests.add(chArr.optInt(i));
            }
            completedDiscoveries.clear();
            JSONArray dArr = o.optJSONArray("completedDiscoveries");
            if (dArr != null) {
                for (int i = 0; i < dArr.length(); i++) completedDiscoveries.add(dArr.optString(i));
            }
            if (worldMode && (forceAssets || newMapId != activeWorldMapId)) {
                activeWorldMapId = newMapId;
                mapAssets.ensureMapAssets(activeWorldMapId);
            } else {
                activeWorldMapId = newMapId;
            }
        } catch (Exception ignored) {}
    }

    private void clearAllHeldInputs() {
        combatControls.cancelAll();
        if (game.view != null) game.view.pad.cancel();
        game.keys.clear();
        taps = 0;
    }

    private void syncQuestStateAndCutscene() {
        if (!worldMode) return;
        questUiState.syncFromNative();
        if (!questCutsceneOverlay.open && questUiState.pendingCutsceneId != null && !questUiState.pendingCutsceneId.isEmpty()) {
            if (questCutsceneOverlay.start(questUiState.pendingCutsceneId, questUiState)) {
                clearAllHeldInputs();
            }
        }
    }
}
