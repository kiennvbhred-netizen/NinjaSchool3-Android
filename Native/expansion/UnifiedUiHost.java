package local.ns3.expansion;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;

/**
 * 4.0I Unified UI Host & Input/Z-Order Coordinator (Java 8 Android Canvas, logical 240p).
 *
 * Strict Z-Order Stack (topmost layer exclusively consumes touch — zero click-through):
 *   1. ConfirmModal (inside Bag/Shop)
 *   2. Active SubOverlay (Character/Equip, Bag/Shop, Quests, Dual-World Map, Settings)
 *   3. Single 10-Item Unified Menu Overlay
 *   4. Dialogue / Cutscene Overlay
 *   5. Unified HUD (multi-touch joystick + action/skill buttons + quick potions + single Menu button)
 *   6. Gameplay World
 *
 * Hard Guarantees:
 * - Back closes strictly 1 layer at a time; during Dialogue/Cutscene, Back steps back or stays in scene
 *   (NEVER exits to base game).
 * - Opening Menu or any SubOverlay pauses gameplay and clears held movement/combat inputs.
 * - Inactive (zero overhead) when NS3_UNIFIED_UI_QA == 0.
 */
public final class UnifiedUiHost {
    public interface Callbacks {
        void onClearHeldInputs();
        void onQuickUsePotion(boolean isHp);
        void onContextInteract();
        void onOpenSacredSwordsAndArenas();
        void onOpenSkillBook();
        void onOpenHdGallery();
        void onSaveAndExitRequested();
        default void onOpenDifficultySettings() {}
        void onPrefsApplied(UnifiedUiPrefs prefs);
        void onFastTravelRequested(int mapId);
        void onBagUseItem(String itemId);
        void onBagEquipItem(String itemId);
        void onBagSellItem(String itemId);
        void onBagClaimPendingRewards();
        void onQuestToggleTrack(String questId);
        void onDialogueContinue();
        void onDialogueSkip();
        void onDialogueBack();
    }

    public static final int SUB_NONE = 0;
    public static final int SUB_CHARACTER = 1;
    public static final int SUB_BAG = 2;
    public static final int SUB_QUESTS = 3;
    public static final int SUB_WORLD_MAP = 4;
    public static final int SUB_SETTINGS = 5;

    public final UnifiedUiPrefs prefs = new UnifiedUiPrefs();
    public final UnifiedUiAdapter adapter = new UnifiedUiAdapter();
    public final UnifiedUiHud hud = new UnifiedUiHud();
    public final UnifiedUiMenuOverlay menu = new UnifiedUiMenuOverlay();
    public final UnifiedUiCharacterOverlay characterOverlay = new UnifiedUiCharacterOverlay();
    public final UnifiedUiBagShopOverlay bagOverlay = new UnifiedUiBagShopOverlay();
    public final UnifiedUiQuestDialogueOverlay questDialogueOverlay = new UnifiedUiQuestDialogueOverlay();
    public final UnifiedUiDualWorldMapOverlay worldMapOverlay = new UnifiedUiDualWorldMapOverlay();
    public final UnifiedUiSettingsOverlay settingsOverlay = new UnifiedUiSettingsOverlay();

    private final Context appContext;
    private Callbacks callbacks;
    private int activeSubOverlay = SUB_NONE;
    private String toastTextVi = "";
    private long toastExpireMs = 0L;

    // Multi-touch low thumb joystick state (logical 240p)
    private int joyPointerId = -1;
    private float joyBaseX = 56f;
    private float joyBaseY = 192f;
    private float joyDx = 0f;
    private float joyDy = 0f;
    private final RectF joyHitZone = new RectF(0f, 128f, 148f, 240f);

    private final RectF toastRect = new RectF();
    private final Paint toastPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private final UnifiedUiBagShopOverlay.Listener bagListener = new UnifiedUiBagShopOverlay.Listener() {
        @Override public void onUseItem(String itemId) { if (callbacks != null) callbacks.onBagUseItem(itemId); }
        @Override public void onEquipItem(String itemId) { if (callbacks != null) callbacks.onBagEquipItem(itemId); }
        @Override public void onSellItemConfirmed(String itemId) { if (callbacks != null) callbacks.onBagSellItem(itemId); }
        @Override public void onClaimPendingRewards() { if (callbacks != null) callbacks.onBagClaimPendingRewards(); }
    };

    private final UnifiedUiQuestDialogueOverlay.Listener questListener = new UnifiedUiQuestDialogueOverlay.Listener() {
        @Override public void onToggleTrackQuest(String questId) { if (callbacks != null) callbacks.onQuestToggleTrack(questId); }
        @Override public void onDialogueContinue() { if (callbacks != null) callbacks.onDialogueContinue(); }
        @Override public void onDialogueSkip() { if (callbacks != null) callbacks.onDialogueSkip(); }
        @Override public void onDialogueBack() { if (callbacks != null) callbacks.onDialogueBack(); }
    };

    private final UnifiedUiDualWorldMapOverlay.Listener mapListener = new UnifiedUiDualWorldMapOverlay.Listener() {
        @Override public void onRequestFastTravel(int mapId) { if (callbacks != null) callbacks.onFastTravelRequested(mapId); }
    };

    private final UnifiedUiSettingsOverlay.Listener settingsListener = new UnifiedUiSettingsOverlay.Listener() {
        @Override public void onOpenDifficultySettings(){if(callbacks!=null)callbacks.onOpenDifficultySettings();}
        @Override public void onPrefsChanged(UnifiedUiPrefs p) { if (callbacks != null) callbacks.onPrefsApplied(p); }
    };

    public UnifiedUiHost(Context ctx, AssetManager assets) {
        this.appContext = ctx != null ? ctx.getApplicationContext() : null;
        prefs.load(this.appContext);
        hud.setOriginalContext(this.appContext);
        if (assets != null) {
            UiArtKit.shared().load(assets);
            UnifiedUiArt.shared().loadIfNeeded(assets);
        }
        toastPaint.setTypeface(Typeface.DEFAULT_BOLD);
        toastPaint.setTextAlign(Paint.Align.CENTER);
        toastPaint.setColor(0xFFFFF1D0);
        toastPaint.setTextSize(7.4f);
    }

    public void setCallbacks(Callbacks cb) {
        this.callbacks = cb;
    }

    /** True whenever Menu or any SubOverlay is open — pauses gameplay loop cleanly. */
    public boolean shouldPauseGameplay() {
        return activeSubOverlay != SUB_NONE || menu.isVisible();
    }

    public boolean isAnyModalOrMenuOpen() {
        return activeSubOverlay != SUB_NONE || menu.isVisible() || adapter.dialogue.active;
    }

    public int getActiveSubOverlay() {
        return activeSubOverlay;
    }

    /** Normalized horizontal joystick axis (-1..1). */
    public float getJoyAxisX() {
        float maxR = 26f * (prefs.controlScalePct / 100f);
        return maxR > 0f ? Math.max(-1f, Math.min(1f, joyDx / maxR)) : 0f;
    }

    /** Normalized vertical joystick axis (-1..1). */
    public float getJoyAxisY() {
        float maxR = 26f * (prefs.controlScalePct / 100f);
        return maxR > 0f ? Math.max(-1f, Math.min(1f, joyDy / maxR)) : 0f;
    }

    public boolean isJoyActive() {
        return joyPointerId != -1;
    }

    /** Visual right edge of the low-left joystick ring in logical 240p coordinates. */
    public float getJoyVisualRightEdge() {
        float baseRing = (joyBaseX <= 48f) ? 32f : 36f;
        return joyBaseX + baseRing * (prefs.controlScalePct / 100f);
    }

    public void showToast(String msgVi, long durationMs) {
        if (msgVi == null || msgVi.isEmpty()) return;
        this.toastTextVi = msgVi;
        this.toastExpireMs = System.currentTimeMillis() + Math.max(1200L, durationMs);
    }

    public void openMenu() {
        closeSubOverlayInternal();
        menu.setVisible(true);
        resetHeldInputs();
    }

    public void closeAllOverlays() {
        closeSubOverlayInternal();
        menu.setVisible(false);
        resetHeldInputs();
    }

    private void closeSubOverlayInternal() {
        characterOverlay.close();
        bagOverlay.close();
        questDialogueOverlay.closeJournal();
        worldMapOverlay.close();
        settingsOverlay.close();
        activeSubOverlay = SUB_NONE;
    }

    private void resetHeldInputs() {
        joyPointerId = -1;
        joyDx = 0f;
        joyDy = 0f;
        if (callbacks != null) callbacks.onClearHeldInputs();
    }

    private void updateJoystick(float lx, float ly) {
        float dx = lx - joyBaseX;
        float dy = ly - joyBaseY;
        float maxR = 26f * (prefs.controlScalePct / 100f);
        float dist = (float) Math.hypot(dx, dy);
        if (dist > maxR && dist > 0.001f) {
            dx = dx * (maxR / dist);
            dy = dy * (maxR / dist);
        }
        joyDx = dx;
        joyDy = dy;
    }

    /** Lifecycle: Activity paused / HOME pressed. */
    public void onPause() {
        resetHeldInputs();
    }

    /** Lifecycle: Activity resumed. */
    public void onResume() {
        prefs.load(appContext);
        resetHeldInputs();
    }

    /** Lifecycle: Map changed (Original NS3 or Huyet Nguyet or Arena 201..204). */
    public void onMapChanged(int newMapId, String newMapNameVi) {
        resetHeldInputs();
        adapter.hud.mapId = newMapId;
        if (newMapNameVi != null && !newMapNameVi.isEmpty()) {
            adapter.hud.mapNameVi = newMapNameVi;
            adapter.hud.mapBannerAlpha = 255;
        }
    }

    /** Lifecycle: Aspect ratio / viewport changed (1280x720 -> 427x240, 1600x720 -> 533x240). */
    public void onViewportChanged(int vw, int vh) {
        joyBaseX = (vw <= 450) ? 46f : 56f;
        joyBaseY = Math.max(176f, vh - 46f);
        joyHitZone.set(0f, Math.max(120f, vh - 112f), 148f, vh);
        hud.layout(vw, vh, prefs.controlScalePct);
        menu.layout(vw, vh);
        characterOverlay.layout(vw, vh);
        bagOverlay.layout(vw, vh);
        questDialogueOverlay.layoutJournal(vw, vh);
        questDialogueOverlay.layoutDialogue(vw, vh);
        worldMapOverlay.layout(vw, vh);
        settingsOverlay.layout(vw, vh);
    }

    /**
     * Strict 1-layer-at-a-time Back button handling.
     * Returns true if consumed; NEVER exits to base game during Dialogue/Cutscene.
     */
    public boolean onBackPressed() {
        if (activeSubOverlay == SUB_BAG && bagOverlay.isConfirmModalVisible()) {
            bagOverlay.handleBack();
            return true;
        }
        if (activeSubOverlay != SUB_NONE) {
            closeSubOverlayInternal();
            menu.setVisible(true);
            resetHeldInputs();
            return true;
        }
        if (menu.isVisible()) {
            menu.setVisible(false);
            resetHeldInputs();
            return true;
        }
        if (adapter.dialogue.active) {
            if (adapter.dialogue.canGoBack && callbacks != null) {
                callbacks.onDialogueBack();
            }
            return true; // Never exit to base game during dialogue or cutscene
        }
        openMenu();
        return true;
    }

    /**
     * Strict Z-order touch dispatch in logical 240p coordinates.
     * Returns true if consumed by Unified UI (preventing click-through to gameplay).
     */
    public boolean onTouchEvent(MotionEvent e, float scaleX, float scaleY, float offsetX, float offsetY, int vw, int vh) {
        if (e == null || scaleX <= 0f || scaleY <= 0f) return false;
        int action = e.getActionMasked();
        int idx = e.getActionIndex();
        int pid = e.getPointerId(idx);
        float lx = (e.getX(idx) - offsetX) / scaleX;
        float ly = (e.getY(idx) - offsetY) / scaleY;

        // 1 & 2. Active SubOverlay (incl. ConfirmModal) — exclusive top layer
        if (activeSubOverlay != SUB_NONE) {
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
                dispatchSubOverlayTouchUp(lx, ly);
            }
            return true;
        }

        // 3. Single 10-Item Unified Menu — exclusive layer
        if (menu.isVisible()) {
            if (action == MotionEvent.ACTION_DOWN) {
                int act = menu.handleTouch(lx, ly, true);
                if (act != UnifiedUiMenuOverlay.ACT_NONE) {
                    handleMenuAction(act);
                }
            } else if (action == MotionEvent.ACTION_UP) {
                menu.handleTouch(lx, ly, false);
            }
            return true;
        }

        // 4. Dialogue / Cutscene — exclusive layer
        if (adapter.dialogue.active) {
            if (action == MotionEvent.ACTION_UP) {
                questDialogueOverlay.handleDialogueTouchUp(lx, ly, adapter, questListener);
            }
            return true;
        }

        // 5. Unified HUD — supports multi-touch (joystick + buttons simultaneously)
        hud.layout(vw, vh, prefs.controlScalePct);
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            if (joyPointerId == -1 && joyHitZone.contains(lx, ly)) {
                joyPointerId = pid;
                updateJoystick(lx, ly);
                return true;
            }
            int hudAct = hud.hitTest(lx, ly, adapter.hud.interactVisible);
            if (hudAct == UnifiedUiHud.HIT_MENU) {
                openMenu();
                return true;
            }
            if (hudAct == UnifiedUiHud.HIT_POTION_HP) {
                if (callbacks != null) callbacks.onQuickUsePotion(true);
                return true;
            }
            if (hudAct == UnifiedUiHud.HIT_POTION_MP) {
                if (callbacks != null) callbacks.onQuickUsePotion(false);
                return true;
            }
            if (hudAct == UnifiedUiHud.HIT_INTERACT) {
                if (callbacks != null) callbacks.onContextInteract();
                return true;
            }
            return false;
        }

        if (action == MotionEvent.ACTION_MOVE && joyPointerId != -1) {
            int jIdx = e.findPointerIndex(joyPointerId);
            if (jIdx >= 0) {
                float jx = (e.getX(jIdx) - offsetX) / scaleX;
                float jy = (e.getY(jIdx) - offsetY) / scaleY;
                updateJoystick(jx, jy);
            }
            return false;
        }

        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP
                || action == MotionEvent.ACTION_CANCEL) {
            if (pid == joyPointerId || action == MotionEvent.ACTION_CANCEL) {
                joyPointerId = -1;
                joyDx = 0f;
                joyDy = 0f;
                return true;
            }
        }
        return false;
    }

    private void dispatchSubOverlayTouchUp(float x, float y) {
        switch (activeSubOverlay) {
            case SUB_CHARACTER:
                if (characterOverlay.handleTouchUp(x, y)) {
                    activeSubOverlay = SUB_NONE;
                    menu.setVisible(true);
                }
                break;
            case SUB_BAG:
                bagOverlay.handleTouchUp(x, y, adapter, bagListener);
                if (!bagOverlay.isVisible()) {
                    activeSubOverlay = SUB_NONE;
                    menu.setVisible(true);
                }
                break;
            case SUB_QUESTS:
                if (questDialogueOverlay.handleJournalTouchUp(x, y, adapter, questListener)) {
                    activeSubOverlay = SUB_NONE;
                    menu.setVisible(true);
                }
                break;
            case SUB_WORLD_MAP:
                if (worldMapOverlay.handleTouchUp(x, y, adapter, mapListener)) {
                    activeSubOverlay = SUB_NONE;
                    menu.setVisible(true);
                }
                break;
            case SUB_SETTINGS:
                if (settingsOverlay.handleTouchUp(x, y, appContext, prefs, settingsListener)) {
                    activeSubOverlay = SUB_NONE;
                    menu.setVisible(true);
                }
                break;
            default:
                activeSubOverlay = SUB_NONE;
                break;
        }
    }

    private void handleMenuAction(int act) {
        if (act == UnifiedUiMenuOverlay.ACT_CLOSE) {
            menu.setVisible(false);
            resetHeldInputs();
            return;
        }
        if (act == UnifiedUiMenuOverlay.ACT_NONE) return;

        switch (act) {
            case UnifiedUiMenuOverlay.ITEM_CHARACTER:
                menu.setVisible(false);
                characterOverlay.open(UnifiedUiCharacterOverlay.TAB_CHARACTER);
                activeSubOverlay = SUB_CHARACTER;
                break;
            case UnifiedUiMenuOverlay.ITEM_EQUIPMENT:
                menu.setVisible(false);
                characterOverlay.open(UnifiedUiCharacterOverlay.TAB_EQUIPMENT);
                activeSubOverlay = SUB_CHARACTER;
                break;
            case UnifiedUiMenuOverlay.ITEM_BAG:
                menu.setVisible(false);
                bagOverlay.open(UnifiedUiAdapter.CAT_WEAPON);
                activeSubOverlay = SUB_BAG;
                break;
            case UnifiedUiMenuOverlay.ITEM_SWORDS_ARENA:
                if (!adapter.features.cdeConnected) {
                    showToast(adapter.features.cdeLockReasonVi, 2400L);
                } else {
                    menu.setVisible(false);
                    if (callbacks != null) callbacks.onOpenSacredSwordsAndArenas();
                }
                break;
            case UnifiedUiMenuOverlay.ITEM_SKILLBOOK:
                if (!adapter.features.cdeConnected) {
                    showToast(adapter.features.cdeLockReasonVi, 2400L);
                } else {
                    menu.setVisible(false);
                    if (callbacks != null) callbacks.onOpenSkillBook();
                }
                break;
            case UnifiedUiMenuOverlay.ITEM_QUESTS:
                menu.setVisible(false);
                questDialogueOverlay.openJournal();
                activeSubOverlay = SUB_QUESTS;
                break;
            case UnifiedUiMenuOverlay.ITEM_WORLD_MAP:
                menu.setVisible(false);
                worldMapOverlay.open(adapter);
                activeSubOverlay = SUB_WORLD_MAP;
                break;
            case UnifiedUiMenuOverlay.ITEM_GALLERY:
                menu.setVisible(false);
                if (callbacks != null) callbacks.onOpenHdGallery();
                break;
            case UnifiedUiMenuOverlay.ITEM_SETTINGS:
                menu.setVisible(false);
                settingsOverlay.open();
                activeSubOverlay = SUB_SETTINGS;
                break;
            case UnifiedUiMenuOverlay.ITEM_SAVE_EXIT:
                menu.setVisible(false);
                if (callbacks != null) callbacks.onSaveAndExitRequested();
                break;
            default:
                break;
        }
    }

    /** 4.0BK Fix1 (BUG-40BK-04): Draw ONLY base gameplay HUD (hidden whenever any modal/menu/external overlay is open). */
    /**
     * 4.0HI Fix1: Renders the unified HD HUD + HD joystick + HD Original NS3 combat cluster
     * directly in Original NS3 without initializing ExpansionEngine.
     */
    public void drawOriginalWorldHud(Canvas c, int vw, int vh, int mode, int needed, boolean expanded,
                                     int extraX, int[] cx, int[] cy, int[] r, int[] codes, int activeMask,
                                     float joyX, float joyY, float joyDx, float joyDy, boolean joyActive) {
        if (c == null) return;
        if (!isAnyModalOrMenuOpen()) {
            if (mode == 1) {
                hud.draw(c, vw, vh, adapter.hud, prefs, joyX, joyY, joyDx, joyDy, joyActive);
            }
            hud.drawOriginalWorldControls(c, vw, vh, mode, needed, expanded, extraX, cx, cy, r, codes, activeMask, prefs);
        }
    }

    public int hitTestHud(float lx, float ly) {
        return hud.hitTest(lx, ly, adapter.hud.interactVisible);
    }

    public void drawCombatHudOnly(Canvas c, int vw, int vh, boolean externalFullscreenOverlayOpen) {
        if (c == null) return;
        if (!externalFullscreenOverlayOpen && !adapter.dialogue.active && !menu.isVisible() && activeSubOverlay == SUB_NONE) {
            hud.draw(c, vw, vh, adapter.hud, prefs, joyBaseX, joyBaseY, joyDx, joyDy, joyPointerId != -1);
        }
    }

    /** 4.0BK Fix1 (BUG-40BK-04): Draw ONLY Unified UI modals/menus/dialogue/toasts (top Z-order). */
    public void drawOverlaysOnly(Canvas c, int vw, int vh) {
        if (c == null) return;
        // 4. Dialogue / Cutscene
        if (adapter.dialogue.active) {
            questDialogueOverlay.drawDialogue(c, adapter, vw, vh);
        }
        // 3. Single 10-Item Menu
        if (menu.isVisible()) {
            menu.draw(c, vw, vh, adapter.features);
        }
        // 2 & 1. SubOverlay & ConfirmModal
        switch (activeSubOverlay) {
            case SUB_CHARACTER:
                characterOverlay.draw(c, adapter, vw, vh);
                break;
            case SUB_BAG:
                bagOverlay.draw(c, adapter, vw, vh);
                break;
            case SUB_QUESTS:
                questDialogueOverlay.drawJournal(c, adapter, vw, vh);
                break;
            case SUB_WORLD_MAP:
                worldMapOverlay.draw(c, adapter, vw, vh);
                break;
            case SUB_SETTINGS:
                settingsOverlay.draw(c, prefs, vw, vh);
                break;
            default:
                break;
        }

        // Transient Vietnamese toast banner (e.g. locked subsystem explanation)
        if (toastExpireMs > System.currentTimeMillis() && toastTextVi != null && !toastTextVi.isEmpty()) {
            float tw = Math.min(280f, vw - 40f);
            toastRect.set((vw - tw) * 0.5f, vh - 30f, (vw + tw) * 0.5f, vh - 10f);
            UiArtKit kit = UiArtKit.shared();
            if (kit.isReady()) kit.drawNameplate(c, toastRect);
            c.drawText(toastTextVi, toastRect.centerX(), toastRect.centerY() + 2.6f, toastPaint);
        }
    }

    /** Renders the active Unified UI stack in exact Z-order (backward-compatible entrypoint). */
    public void draw(Canvas c, int vw, int vh) {
        drawCombatHudOnly(c, vw, vh, false);
        drawOverlaysOnly(c, vw, vh);
    }
}
