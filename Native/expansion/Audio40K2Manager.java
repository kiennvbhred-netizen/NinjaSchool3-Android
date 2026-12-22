package local.ns3.expansion;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.res.AssetFileDescriptor;
import android.content.res.AssetManager;
import android.media.AudioAttributes;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.media.SoundPool;
import android.os.Handler;
import android.os.Looper;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * 4.0K2 Fix1 Dual-World Android HD Audio Engine (Java 8, API 24+).
 * - Streaming MediaPlayer with 0.9s generation-guarded smooth crossfade (stale fades never restart after mute/HOME/focus-loss/release)
 * - Phase-reactive Boss climax layer without restarting base boss track
 * - SoundPool SFX with load-completion tracking, priority, anti-overlap throttling (only records timestamp when playback is accepted)
 * - Independent looping Ambience layer with dialogue ducking
 * - Live Menu -> Settings bgmVolume/sfxVolume (0..100%), G[16] mute vs track-switch distinction, AudioFocus (transient/permanent/duck) & headphone unplug handling
 * - Compact QA telemetry separating dispatched vs player-accepted vs skipped reasons (when UNIFIED_AUDIO_QA=1); strictly inactive when OFF
 */
public final class Audio40K2Manager implements AudioManager.OnAudioFocusChangeListener {
    public static final int PRIO_EXPLORE = 0;
    public static final int PRIO_COMBAT = 1;
    public static final int PRIO_BOSS = 2;
    public static final int PRIO_CUTSCENE_RESULT = 3;

    private static final int CROSSFADE_STEPS = 12;
    private static final long CROSSFADE_STEP_MS = 75L; // 900ms smooth transition

    private static volatile Audio40K2Manager instance;

    private final Context appContext;
    private final AssetManager assets;
    private final AudioManager audioManager;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());

    private MediaPlayer activeBgm;
    private MediaPlayer fadingOutBgm;
    private MediaPlayer bossClimaxLayer;
    private MediaPlayer ambiencePlayer;
    private String currentBgmPath = "";
    private String currentAmbPath = "";
    private int currentBgmPriority = PRIO_EXPLORE;
    private int activeBossPhase = 1;

    private SoundPool soundPool;
    private final Map<String, Integer> soundIds = new HashMap<String, Integer>();
    private final Set<Integer> loadedSoundIds = new HashSet<Integer>();
    private final Map<String, Long> lastSfxMs = new HashMap<String, Long>();
    private int stepToggle = 0;

    private float bgmVol = 0.75f;  // 0.0 .. 1.0 from UnifiedUiPrefs.bgmVolume
    private float sfxVol = 0.85f;  // 0.0 .. 1.0 from UnifiedUiPrefs.sfxVolume
    private boolean hdMode = true;
    // True ONLY when user explicitly muted in Original NS3 (G[16] != 0) or master mute; NEVER set on track switch!
    private volatile boolean userMutedBaseAudio = false;
    private String baseTrack;
    private String baseAmbience;

    // Scene state tracking for updateScene()
    private int lastMap = -1;
    private int lastBoss = 0;
    private int lastPhase = 0;
    private int lastHero = -1;
    private long lastFoot = 0L;
    private boolean lastDawn = false;
    private boolean lastDialogue = false;
    private boolean lastMenu = false;

    private boolean dialogueDucking = false;
    private boolean appPaused = false;
    private boolean focusLost = false;
    private boolean focusPermanentLoss = false;
    private boolean focusDuck = false;
    private boolean noisyReceiverRegistered = false;
    private volatile boolean released = false;

    private Runnable pendingFadeRunnable;
    private int fadeGeneration = 0;

    // Compact QA counters (zero per-frame allocation, never equates enqueue with played)
    private long qaDispatchedCount = 0L;
    private long qaSfxPlayedCount = 0L;
    private long qaBgmStartedCount = 0L;
    private long qaSkippedMuted = 0L;
    private long qaSkippedNotLoaded = 0L;
    private long qaSkippedThrottle = 0L;
    private long qaSkippedZeroGain = 0L;
    private long qaSkippedPlayerReject = 0L;
    private int qaLastEventId = 0;
    private int qaLastMapId = -1;
    private String qaLastSource = "";
    private String qaLastOutcome = "";

    private final BroadcastReceiver noisyReceiver = new BroadcastReceiver() {
        @Override public void onReceive(Context ctx, Intent intent) {
            if (AudioManager.ACTION_AUDIO_BECOMING_NOISY.equals(intent.getAction())) {
                cancelPendingFade();
                pauseAllPlayersInternal();
            }
        }
    };

    private Audio40K2Manager(Context ctx) {
        this.appContext = ctx.getApplicationContext();
        this.assets = this.appContext.getAssets();
        this.audioManager = (AudioManager) this.appContext.getSystemService(Context.AUDIO_SERVICE);

        UnifiedUiPrefs prefs = new UnifiedUiPrefs();
        prefs.load(this.appContext);
        this.bgmVol = Math.max(0f, Math.min(1f, prefs.bgmVolume / 100.0f));
        this.sfxVol = Math.max(0f, Math.min(1f, prefs.sfxVolume / 100.0f));
        this.hdMode = prefs.hdMode;

        initSoundPool();
        registerNoisyReceiver();
    }

    public static Audio40K2Manager getOrCreate(Context ctx) {
        if (!Audio40K2Bridge.isFeatureActive() || ctx == null) {
            return null;
        }
        if (instance == null || instance.released) {
            synchronized (Audio40K2Manager.class) {
                if (instance == null || instance.released) {
                    instance = new Audio40K2Manager(ctx);
                }
            }
        }
        return instance;
    }

    /** Convenience Java UI/gameplay cue helper (zero-allocation). */
    public static void cue(int id) {
        Audio40K2Manager a = instance;
        if (a != null && !a.released) {
            a.dispatchEvent(id, 0, 0, 2, "java_cue");
        }
    }

    /** Parameterized Java cue helper for sword/skill/enhance/BGM cues. */
    public static void cueWithParams(int id, int p1, int p2, int prio) {
        Audio40K2Manager a = instance;
        if (a != null && !a.released) {
            a.dispatchEvent(id, p1, p2, prio, "java_cue");
        }
    }

    /** Compact QA diagnostics summary (safe to query from QA harness when UNIFIED_AUDIO_QA=1). */
    public String getQaDiagnosticsSummary() {
        return "disp=" + qaDispatchedCount
            + " sfxPlay=" + qaSfxPlayedCount
            + " bgmStart=" + qaBgmStartedCount
            + " skipMute=" + qaSkippedMuted
            + " skipLoad=" + qaSkippedNotLoaded
            + " skipThr=" + qaSkippedThrottle
            + " skipZero=" + qaSkippedZeroGain
            + " skipRej=" + qaSkippedPlayerReject
            + " lastEvt=" + qaLastEventId
            + " lastMap=" + qaLastMapId
            + " lastSrc=" + qaLastSource
            + " lastOut=" + qaLastOutcome;
    }

    /**
     * Per-frame audio sync for Expansion HD (Maps 100..112) and Sword Trial Arenas (201..204).
     * Runs even when ExpansionEngine nativeStep is paused (overlays/arenas) so C++ events always drain cleanly.
     */
    public void updateScene(int map, boolean dawn, int boss, int phase, boolean dialogue, boolean menu, int[] state, int sword, boolean arena) {
        if (released || appPaused) return;
        qaLastMapId = map;

        boolean mapChanged = (map != lastMap);
        boolean dawnChanged = (dawn != lastDawn);
        boolean bossChanged = (boss != lastBoss);

        // Clear stale queued transient SFX BEFORE polling when switching maps so old-map cues never bleed over
        if (mapChanged && lastMap >= 0) {
            Audio40K2Bridge.nativeClearTransientQueue();
        }

        // Always drain native queue even if muted so stale events do not pile up and burst on unmute
        pollNativeAudioEvents();

        if (!userMutedBaseAudio) {
            if (mapChanged || dawnChanged || bossChanged) {
                boolean initial = (lastMap < 0);
                currentBgmPriority = PRIO_EXPLORE;
                stopBossClimaxLayer();
                if (dawn && !lastDawn && !initial && boss == 0) {
                    playBgm(Audio40K2Catalog.BGM_POSTGAME_DAWN, PRIO_CUTSCENE_RESULT, true);
                } else {
                    String targetBgm = (boss != 0)
                        ? Audio40K2Catalog.bgmForBossId(boss)
                        : Audio40K2Catalog.bgmForExpansionMap(map, dawn);
                    playBgm(targetBgm, boss != 0 ? PRIO_BOSS : PRIO_EXPLORE, true);
                }
                playAmbience(Audio40K2Catalog.ambienceForExpansionMap(map));
                if (!initial && mapChanged) {
                    dispatchEvent(Audio40K2Bridge.EVT_SCENE_TRANSITION, map, 0, 1, "scene_map");
                }
                if (boss != 0 && bossChanged) {
                    dispatchEvent(Audio40K2Bridge.EVT_BOSS_ROAR, boss, 0, 3, "scene_boss");
                }
                lastPhase = 0;
            }
            if (boss != 0 && phase != lastPhase) {
                if (lastPhase > 0 && phase > lastPhase) {
                    dispatchEvent(Audio40K2Bridge.EVT_BOSS_PHASE_SHIFT, boss, phase, 3, "scene_phase");
                } else {
                    setBossPhase(phase);
                }
            }
            setDialogueDucking(dialogue);
            if (dialogue && !lastDialogue) {
                dispatchEvent(Audio40K2Bridge.EVT_DIALOGUE_BLIP, 0, 0, 0, "scene_dlg");
            }
            if (menu != lastMenu) {
                dispatchEvent(menu ? Audio40K2Bridge.EVT_UI_SELECT : Audio40K2Bridge.EVT_UI_BACK, 0, 0, 1, "scene_menu");
            }

            // Hero movement/state SFX: active in BOTH open HD maps AND Sword Trial Arenas (201..204)!
            if (state != null && state.length > 20 && !mapChanged && !dialogue && !menu) {
                int hero = state[20];
                if (lastHero != hero) {
                    switch (hero) {
                        case NativeExpansion.HERO_JUMP:  dispatchEvent(Audio40K2Bridge.EVT_JUMP, 0, 0, 1, "scene_hero"); break;
                        case NativeExpansion.HERO_LAND:  dispatchEvent(Audio40K2Bridge.EVT_LAND, 0, 0, 1, "scene_hero"); break;
                        case NativeExpansion.HERO_DASH:  dispatchEvent(Audio40K2Bridge.EVT_DASH, 0, 0, 1, "scene_hero"); break;
                        case NativeExpansion.HERO_HURT:  dispatchEvent(Audio40K2Bridge.EVT_HERO_HURT, 0, 0, 2, "scene_hero"); break;
                        case NativeExpansion.HERO_DEATH: dispatchEvent(Audio40K2Bridge.EVT_HERO_DEATH, 0, 0, 3, "scene_hero"); break;
                        case NativeExpansion.HERO_ATK1:
                        case NativeExpansion.HERO_ATK2:
                        case NativeExpansion.HERO_ATK3:
                        case NativeExpansion.HERO_AIR_ATK:
                            if (!arena) {
                                // In Arenas, SharedCombatController emits EVT_SWORD_SWING directly on attackPressed
                                dispatchEvent(Audio40K2Bridge.EVT_SWORD_SWING, sword, 0, 2, "scene_hero");
                            }
                            break;
                        default: break;
                    }
                }
                long now = android.os.SystemClock.uptimeMillis();
                if (hero == NativeExpansion.HERO_RUN && (now - lastFoot) >= 260L) {
                    lastFoot = now;
                    int stepEvt;
                    if (map == 111 || map == 112) {
                        stepEvt = Audio40K2Bridge.EVT_STEP_SNOW;
                    } else if (map == 104 || map == 105 || map == 108 || map == 109 || map == 110 || (map >= 201 && map <= 204)) {
                        stepEvt = Audio40K2Bridge.EVT_STEP_STONE;
                    } else {
                        stepEvt = Audio40K2Bridge.EVT_STEP_GRASS;
                    }
                    dispatchEvent(stepEvt, map, 0, 0, "scene_foot");
                }
                lastHero = hero;
            }
        }

        lastMap = map;
        lastDawn = dawn;
        lastBoss = boss;
        lastPhase = phase;
        lastDialogue = dialogue;
        lastMenu = menu;
    }

    private void initSoundPool() {
        AudioAttributes attrs = new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build();
        soundPool = new SoundPool.Builder()
            .setMaxStreams(10)
            .setAudioAttributes(attrs)
            .build();
        soundPool.setOnLoadCompleteListener(new SoundPool.OnLoadCompleteListener() {
            @Override public void onLoadComplete(SoundPool sp, int sampleId, int status) {
                if (status == 0) {
                    synchronized (loadedSoundIds) {
                        loadedSoundIds.add(sampleId);
                    }
                }
            }
        });
        preloadCoreSfx();
    }

    private void preloadCoreSfx() {
        String[] core = {
            "sfx/sfx_step_grass_1.ogg", "sfx/sfx_step_grass_2.ogg",
            "sfx/sfx_step_stone_1.ogg", "sfx/sfx_step_stone_2.ogg", "sfx/sfx_step_snow.ogg",
            "sfx/sfx_jump.ogg", "sfx/sfx_land.ogg", "sfx/sfx_dash.ogg",
            "sfx/sfx_perfect_dodge.ogg", "sfx/sfx_guard_block.ogg", "sfx/sfx_parry_counter.ogg",
            "sfx/sfx_sword_katana_swing.ogg", "sfx/sfx_sword_katana_hit.ogg",
            "sfx/sfx_sword_wind_swing.ogg", "sfx/sfx_sword_wind_hit.ogg",
            "sfx/sfx_sword_ice_swing.ogg", "sfx/sfx_sword_ice_hit.ogg",
            "sfx/sfx_sword_fire_swing.ogg", "sfx/sfx_sword_fire_hit.ogg",
            "sfx/sfx_sword_thunder_swing.ogg", "sfx/sfx_sword_thunder_hit.ogg",
            "sfx/sfx_sword_bloodmoon_swing.ogg", "sfx/sfx_sword_bloodmoon_hit.ogg",
            "sfx/sfx_combo_finisher.ogg", "sfx/sfx_crit_hit.ogg", "sfx/sfx_awakening_burst.ogg",
            "sfx/sfx_hero_hurt.ogg", "sfx/sfx_hero_death.ogg",
            "sfx/sfx_skill1_loi_dinh.ogg", "sfx/sfx_skill1_lv5_chain.ogg",
            "sfx/sfx_skill3_hoa_long.ogg", "sfx/sfx_skill3_lv5_lava.ogg",
            "sfx/sfx_skill7_phan_than.ogg", "sfx/sfx_skill7_lv5_echo.ogg",
            "sfx/sfx_skill9_huyet_nguyet.ogg", "sfx/sfx_skill9_lv5_drain.ogg",
            "sfx/sfx_mob_hit.ogg", "sfx/sfx_elite_attack.ogg",
            "sfx/sfx_boss_roar.ogg", "sfx/sfx_boss_phase_shift.ogg", "sfx/sfx_boss_danger_warn.ogg",
            "sfx/sfx_projectile_chain.ogg", "sfx/sfx_puzzle_activate.ogg", "sfx/sfx_qte_prompt.ogg",
            "sfx/sfx_ui_select.ogg", "sfx/sfx_ui_confirm.ogg", "sfx/sfx_ui_back.ogg",
            "sfx/sfx_dialogue_blip.ogg", "sfx/sfx_quest_accept.ogg", "sfx/sfx_quest_complete.ogg",
            "sfx/sfx_item_pickup.ogg", "sfx/sfx_chest_open.ogg", "sfx/sfx_shop_buy_sell.ogg",
            "sfx/sfx_enhance_success.ogg", "sfx/sfx_enhance_fail.ogg", "sfx/sfx_forge_bloodmoon.ogg",
            "sfx/sfx_seal_bell.ogg", "sfx/sfx_portal_14_101.ogg",
            "sfx/sfx_scene_transition.ogg", "sfx/sfx_cutscene_skip.ogg"
        };
        for (int i = 0; i < core.length; i++) {
            loadSfxAsset(Audio40K2Catalog.ROOT + core[i]);
        }
    }

    private void loadSfxAsset(String assetPath) {
        if (soundPool == null || soundIds.containsKey(assetPath)) return;
        try {
            AssetFileDescriptor afd = assets.openFd(assetPath);
            int id = soundPool.load(afd, 1);
            afd.close();
            if (id > 0) soundIds.put(assetPath, id);
        } catch (Throwable ignored) {}
    }

    /** Called live from Menu -> Cài đặt -> onPrefsApplied. Updates currently playing streams immediately. */
    public void applySettingsVolumes(int bgmPercent, int sfxPercent, boolean isHdMode) {
        this.bgmVol = Math.max(0f, Math.min(1f, bgmPercent / 100.0f));
        this.sfxVol = Math.max(0f, Math.min(1f, sfxPercent / 100.0f));
        boolean modeChanged = (this.hdMode != isHdMode);
        this.hdMode = isHdMode;
        if (modeChanged && !isHdMode && lastMap < 0) {
            // Switching back to Classic in Base game stops HD streams so Classic MIDI never overlaps
            stopHdStreamsOnly();
        }
        updateLiveVolumes();
    }

    public float getEffectiveBgmGain() {
        if (released || userMutedBaseAudio || bgmVol <= 0.001f || focusLost) return 0f;
        float g = bgmVol;
        if (dialogueDucking) g *= 0.45f;
        if (focusDuck) g *= 0.30f;
        return g;
    }

    public float getEffectiveAmbienceGain() {
        if (released || userMutedBaseAudio || bgmVol <= 0.001f || focusLost) return 0f;
        float g = bgmVol * 0.48f;
        if (dialogueDucking) g *= 0.35f;
        if (focusDuck) g *= 0.25f;
        return g;
    }

    private void updateLiveVolumes() {
        float bg = getEffectiveBgmGain();
        float am = getEffectiveAmbienceGain();
        try { if (activeBgm != null) activeBgm.setVolume(bg, bg); } catch (Throwable ignored) {}
        try {
            if (bossClimaxLayer != null) {
                float cg = (activeBossPhase >= 2) ? bg * (activeBossPhase >= 3 ? 0.85f : 0.45f) : 0f;
                bossClimaxLayer.setVolume(cg, cg);
            }
        } catch (Throwable ignored) {}
        try { if (ambiencePlayer != null) ambiencePlayer.setVolume(am, am); } catch (Throwable ignored) {}
    }

    /**
     * Hook for Original NS3 Game.java case 7 (MIDI play request).
     * Returns true if 4.0K2 HD Audio handled the music (HD mode); false to let Classic play original MIDI.
     */
    public boolean onOriginalBaseMusicRequest(String midiPath, int sceneId, boolean isHdMode) {
        return onOriginalBaseMusicRequest(midiPath, sceneId, isHdMode, false);
    }

    public boolean onOriginalBaseMusicRequest(String midiPath, int sceneId, boolean isHdMode, boolean baseMuted) {
        return onOriginalBaseMusicRequest(midiPath, sceneId, isHdMode, baseMuted, false);
    }

    private String normalBaseTrack;
    public void onMumutaroBattleChanged(boolean battle, boolean hd, boolean muted) {
        baseTrack = Audio40K2Catalog.originalTrack(normalBaseTrack, battle);
        if (!hd || muted || userMutedBaseAudio || released) return;
        currentBgmPriority = PRIO_EXPLORE;
        playBgm(baseTrack, battle ? PRIO_BOSS : PRIO_EXPLORE, true);
    }

    public boolean onOriginalBaseMusicRequest(String midiPath, int sceneId, boolean isHdMode, boolean baseMuted, boolean battle) {
        this.hdMode = isHdMode;
        this.userMutedBaseAudio = baseMuted;
        if (baseMuted) {
            stopHdStreamsOnly();
            return true; // Respect startup/settings audio-off choice
        }
        if (!isHdMode) {
            stopHdStreamsOnly();
            return false; // Classic keeps original MIDI; never overlaps HD streams
        }
        normalBaseTrack = Audio40K2Catalog.bgmForOriginalSceneHd(midiPath, sceneId);
        String hdTrack = Audio40K2Catalog.originalTrack(normalBaseTrack, battle);
        baseTrack = hdTrack;
        baseAmbience = (sceneId == 1 || sceneId == 2 || sceneId == 14)
            ? Audio40K2Catalog.AMB_VILLAGE : Audio40K2Catalog.AMB_FOREST;
        currentBgmPriority = PRIO_EXPLORE;
        playBgm(hdTrack, battle ? PRIO_BOSS : PRIO_EXPLORE, true);
        playAmbience(baseAmbience);
        return true;
    }

    /** Hook for Original NS3 Game.java case 8 (Player.stop). Distinguishes track-switch stop vs user mute (G[16]!=0). */
    public void onOriginalBaseMusicStop() {
        onOriginalBaseMusicStop(true);
    }

    public void syncBaseMute(boolean muted) {
        if (userMutedBaseAudio == muted) return;
        userMutedBaseAudio = muted;
        if (muted) onOriginalBaseMusicStop(true);
    }

    public void onOriginalBaseMusicStop(boolean isUserMute) {
        if (isUserMute) {
            this.userMutedBaseAudio = true;
            cancelPendingFade();
            stopHdStreamsOnly();
        } else {
            // Track switch inside fn1: stop previous HD stream cleanly without locking userMutedBaseAudio
            cancelPendingFade();
            stopHdStreamsOnly();
        }
    }

    public void onEnterExpansionWorld(int mapId, boolean postGameDawnUnlocked) {
        drainPortalBeforeReset();
        cancelPendingFade();
        lastMap = -1;
        lastBoss = 0;
        lastPhase = 0;
        lastHero = -1;
        lastMenu = false;
        lastDialogue = false;
        lastDawn = postGameDawnUnlocked;
    }

    public void onExitToBaseWorld(boolean isHdMode, boolean resumeBaseAudio) {
        drainPortalBeforeReset();
        cancelPendingFade();
        stopBossClimaxLayer();
        setDialogueDucking(false);
        currentBgmPriority = PRIO_EXPLORE;
        lastMap = -1;
        lastBoss = 0;
        lastPhase = 0;
        lastHero = -1;
        if (isHdMode && !resumeBaseAudio && baseTrack != null && !userMutedBaseAudio) {
            playBgm(baseTrack, PRIO_EXPLORE, true);
            playAmbience(baseAmbience);
        } else {
            stopHdStreamsOnly();
        }
    }

    public void setDialogueDucking(boolean active) {
        if (this.dialogueDucking != active) {
            this.dialogueDucking = active;
            updateLiveVolumes();
        }
    }

    public void setBossPhase(int phase) {
        this.activeBossPhase = Math.max(1, Math.min(3, phase));
        if (this.activeBossPhase >= 2 && bossClimaxLayer == null && !released && !appPaused && !userMutedBaseAudio && !focusLost) {
            bossClimaxLayer = createLoopingPlayer(Audio40K2Catalog.BGM_PHASE_CLIMAX, 0f);
            if (bossClimaxLayer != null) {
                try { bossClimaxLayer.start(); } catch (Throwable ignored) {}
            }
        }
        updateLiveVolumes();
    }

    public void playBgm(final String assetPath, int priority, boolean loop) {
        if (released || userMutedBaseAudio || assetPath == null || assetPath.isEmpty()) {
            qaSkippedMuted++;
            qaLastOutcome = "bgm_skip_mute";
            return;
        }
        if (priority < currentBgmPriority && activeBgm != null) {
            qaLastOutcome = "bgm_skip_prio";
            return;
        }
        if (assetPath.equals(currentBgmPath) && activeBgm != null) {
            currentBgmPriority = priority;
            updateLiveVolumes();
            return;
        }
        if (!requestAudioFocus()) {
            qaSkippedPlayerReject++;
            qaLastOutcome = "bgm_skip_focus";
            return;
        }

        cancelPendingFade();
        releasePlayerSafe(fadingOutBgm);
        fadingOutBgm = activeBgm;
        currentBgmPath = assetPath;
        currentBgmPriority = priority;

        MediaPlayer next = createLoopingPlayer(assetPath, 0f);
        if (next == null) {
            activeBgm = null;
            qaSkippedPlayerReject++;
            qaLastOutcome = "bgm_create_fail";
            return;
        }
        next.setLooping(loop);
        activeBgm = next;
        if (!appPaused && !focusLost && !userMutedBaseAudio) {
            try {
                activeBgm.start();
                qaBgmStartedCount++;
                qaLastOutcome = "bgm_started";
            } catch (Throwable ignored) {
                qaSkippedPlayerReject++;
                qaLastOutcome = "bgm_start_err";
            }
        }

        final MediaPlayer inP = activeBgm;
        final MediaPlayer outP = fadingOutBgm;
        final int myGen = ++fadeGeneration;
        final int[] step = {0};
        pendingFadeRunnable = new Runnable() {
            @Override public void run() {
                // Strict guard: stale fade callback after mute, HOME, focus loss, release, or track change NEVER restarts or raises volume!
                if (released || appPaused || userMutedBaseAudio || focusLost || myGen != fadeGeneration || activeBgm != inP) {
                    if (fadingOutBgm == outP && outP != null) {
                        releasePlayerSafe(fadingOutBgm);
                        fadingOutBgm = null;
                    }
                    if (myGen == fadeGeneration) {
                        pendingFadeRunnable = null;
                    }
                    return;
                }
                step[0]++;
                float t = Math.min(1f, step[0] / (float) CROSSFADE_STEPS);
                float targetGain = getEffectiveBgmGain();
                float gIn = targetGain * t;
                float gOut = targetGain * (1f - t);
                try { if (inP != null) inP.setVolume(gIn, gIn); } catch (Throwable ignored) {}
                try { if (outP != null) outP.setVolume(gOut, gOut); } catch (Throwable ignored) {}
                if (step[0] < CROSSFADE_STEPS) {
                    mainHandler.postDelayed(this, CROSSFADE_STEP_MS);
                } else {
                    if (fadingOutBgm == outP) {
                        releasePlayerSafe(fadingOutBgm);
                        fadingOutBgm = null;
                    }
                    if (myGen == fadeGeneration) {
                        pendingFadeRunnable = null;
                    }
                }
            }
        };
        mainHandler.post(pendingFadeRunnable);
    }

    public void playAmbience(String assetPath) {
        if (released || userMutedBaseAudio || assetPath == null) return;
        if (assetPath.equals(currentAmbPath) && ambiencePlayer != null) return;
        releasePlayerSafe(ambiencePlayer);
        currentAmbPath = assetPath;
        ambiencePlayer = createLoopingPlayer(assetPath, getEffectiveAmbienceGain());
        if (ambiencePlayer != null && !appPaused && !focusLost && !userMutedBaseAudio) {
            try { ambiencePlayer.start(); } catch (Throwable ignored) {}
        }
    }

    public void playSfx(String assetPath, int priority) {
        if (released || userMutedBaseAudio || appPaused || focusLost || soundPool == null || assetPath == null) {
            qaSkippedMuted++;
            qaLastOutcome = "sfx_skip_mute_or_pause";
            return;
        }
        if (sfxVol <= 0.001f) {
            qaSkippedZeroGain++;
            qaLastOutcome = "sfx_skip_zero_vol";
            return;
        }
        long now = android.os.SystemClock.uptimeMillis();
        Long prev = lastSfxMs.get(assetPath);
        if (prev != null && now >= prev && (now - prev) < 45L && priority < 3) {
            qaSkippedThrottle++;
            qaLastOutcome = "sfx_skip_throttle";
            return;
        }

        Integer sid = soundIds.get(assetPath);
        if (sid == null) {
            loadSfxAsset(assetPath);
            qaSkippedNotLoaded++;
            qaLastOutcome = "sfx_skip_loading";
            return;
        }
        boolean ready;
        synchronized (loadedSoundIds) {
            ready = loadedSoundIds.contains(sid);
        }
        if (!ready) {
            qaSkippedNotLoaded++;
            qaLastOutcome = "sfx_skip_not_ready";
            return;
        }
        int streamId = soundPool.play(sid, sfxVol, sfxVol, priority, 0, 1.0f);
        if (streamId > 0) {
            lastSfxMs.put(assetPath, now);
            qaSfxPlayedCount++;
            qaLastOutcome = "sfx_played";
        } else {
            qaSkippedPlayerReject++;
            qaLastOutcome = "sfx_player_reject";
        }
    }

    /** Drains bounded C++ event queue in one JNI batch per frame and dispatches SFX/BGM. */
    public void pollNativeAudioEvents() { drainAudio(false); }

    // FG commits the portal cue before Java switches worlds. Drop other old-map sounds.
    private void drainPortalBeforeReset() {
        drainAudio(true);
        Audio40K2Bridge.nativeClearTransientQueue();
    }

    private void drainAudio(boolean portalOnly) {
        if (released || appPaused || !Audio40K2Bridge.isFeatureActive()) return;
        int[] packed = Audio40K2Bridge.nativeDrainEventBatch(24);
        if (packed == null || packed.length < 4) return;
        for (int i = 0; i + 3 < packed.length; i += 4) {
            if (portalOnly && packed[i] != Audio40K2Bridge.EVT_PORTAL_14_101) continue;
            dispatchEvent(packed[i], packed[i + 1], packed[i + 2], packed[i + 3], "native_q");
        }
    }

    private void dispatchEvent(int evt, int p1, int p2, int prio, String source) {
        qaDispatchedCount++;
        qaLastEventId = evt;
        qaLastSource = source;
        String r = Audio40K2Catalog.ROOT;
        switch (evt) {
            case Audio40K2Bridge.EVT_STEP_GRASS:
                playSfx(r + ((stepToggle++ & 1) == 0 ? "sfx/sfx_step_grass_1.ogg" : "sfx/sfx_step_grass_2.ogg"), prio); break;
            case Audio40K2Bridge.EVT_STEP_STONE:
                playSfx(r + ((stepToggle++ & 1) == 0 ? "sfx/sfx_step_stone_1.ogg" : "sfx/sfx_step_stone_2.ogg"), prio); break;
            case Audio40K2Bridge.EVT_STEP_SNOW:      playSfx(r + "sfx/sfx_step_snow.ogg", prio); break;
            case Audio40K2Bridge.EVT_JUMP:           playSfx(r + "sfx/sfx_jump.ogg", prio); break;
            case Audio40K2Bridge.EVT_LAND:           playSfx(r + "sfx/sfx_land.ogg", prio); break;
            case Audio40K2Bridge.EVT_DASH:           playSfx(r + "sfx/sfx_dash.ogg", prio); break;
            case Audio40K2Bridge.EVT_PERFECT_DODGE:  playSfx(r + "sfx/sfx_perfect_dodge.ogg", prio); break;
            case Audio40K2Bridge.EVT_GUARD_BLOCK:    playSfx(r + "sfx/sfx_guard_block.ogg", prio); break;
            case Audio40K2Bridge.EVT_PARRY_COUNTER:  playSfx(r + "sfx/sfx_parry_counter.ogg", prio); break;
            case Audio40K2Bridge.EVT_SWORD_SWING:    playSfx(Audio40K2Catalog.sfxForSword(p1, false), prio); break;
            case Audio40K2Bridge.EVT_SWORD_HIT:
                playSfx(Audio40K2Catalog.sfxForSword(p1, true), prio);
                if (p2 != 0) playSfx(r + "sfx/sfx_crit_hit.ogg", prio);
                break;
            case Audio40K2Bridge.EVT_COMBO_FINISHER: playSfx(r + "sfx/sfx_combo_finisher.ogg", prio); break;
            case Audio40K2Bridge.EVT_CRIT_HIT:       playSfx(r + "sfx/sfx_crit_hit.ogg", prio); break;
            case Audio40K2Bridge.EVT_AWAKENING_BURST:playSfx(r + "sfx/sfx_awakening_burst.ogg", prio); break;
            case Audio40K2Bridge.EVT_HERO_HURT:      playSfx(r + "sfx/sfx_hero_hurt.ogg", prio); break;
            case Audio40K2Bridge.EVT_HERO_DEATH:     playSfx(r + "sfx/sfx_hero_death.ogg", prio); break;
            case Audio40K2Bridge.EVT_SKILL_CAST:     playSfx(Audio40K2Catalog.sfxForSkill(p1, false), prio); break;
            case Audio40K2Bridge.EVT_SKILL_LV5_PROC: playSfx(Audio40K2Catalog.sfxForSkill(p1, true), prio); break;
            case Audio40K2Bridge.EVT_MOB_HIT:        playSfx(r + "sfx/sfx_mob_hit.ogg", prio); break;
            case Audio40K2Bridge.EVT_ELITE_ATTACK:   playSfx(r + "sfx/sfx_elite_attack.ogg", prio); break;
            case Audio40K2Bridge.EVT_BOSS_ROAR:      playSfx(r + "sfx/sfx_boss_roar.ogg", prio); break;
            case Audio40K2Bridge.EVT_BOSS_PHASE_SHIFT:
                playSfx(r + "sfx/sfx_boss_phase_shift.ogg", 3);
                setBossPhase(p2);
                break;
            case Audio40K2Bridge.EVT_BOSS_DANGER_WARN: playSfx(r + "sfx/sfx_boss_danger_warn.ogg", 3); break;
            case Audio40K2Bridge.EVT_PROJECTILE_CHAIN: playSfx(r + "sfx/sfx_projectile_chain.ogg", prio); break;
            case Audio40K2Bridge.EVT_PUZZLE_ACTIVATE:  playSfx(r + "sfx/sfx_puzzle_activate.ogg", prio); break;
            case Audio40K2Bridge.EVT_QTE_PROMPT:       playSfx(r + "sfx/sfx_qte_prompt.ogg", 3); break;
            case Audio40K2Bridge.EVT_UI_SELECT:        playSfx(r + "sfx/sfx_ui_select.ogg", prio); break;
            case Audio40K2Bridge.EVT_UI_CONFIRM:       playSfx(r + "sfx/sfx_ui_confirm.ogg", prio); break;
            case Audio40K2Bridge.EVT_UI_BACK:          playSfx(r + "sfx/sfx_ui_back.ogg", prio); break;
            case Audio40K2Bridge.EVT_DIALOGUE_BLIP:    playSfx(r + "sfx/sfx_dialogue_blip.ogg", prio); break;
            case Audio40K2Bridge.EVT_QUEST_ACCEPT:     playSfx(r + "sfx/sfx_quest_accept.ogg", prio); break;
            case Audio40K2Bridge.EVT_QUEST_COMPLETE:   playSfx(r + "sfx/sfx_quest_complete.ogg", prio); break;
            case Audio40K2Bridge.EVT_ITEM_PICKUP:      playSfx(r + "sfx/sfx_item_pickup.ogg", prio); break;
            case Audio40K2Bridge.EVT_CHEST_OPEN:       playSfx(r + "sfx/sfx_chest_open.ogg", prio); break;
            case Audio40K2Bridge.EVT_SHOP_BUY_SELL:    playSfx(r + "sfx/sfx_shop_buy_sell.ogg", prio); break;
            case Audio40K2Bridge.EVT_ENHANCE_RESULT:
                playSfx(r + (p1 != 0 ? "sfx/sfx_enhance_success.ogg" : "sfx/sfx_enhance_fail.ogg"), prio); break;
            case Audio40K2Bridge.EVT_FORGE_BLOODMOON:  playSfx(r + "sfx/sfx_forge_bloodmoon.ogg", 3); break;
            case Audio40K2Bridge.EVT_SEAL_BELL:        playSfx(r + "sfx/sfx_seal_bell.ogg", prio); break;
            case Audio40K2Bridge.EVT_PORTAL_14_101:    playSfx(r + "sfx/sfx_portal_14_101.ogg", 3); break;
            case Audio40K2Bridge.EVT_SCENE_TRANSITION: playSfx(r + "sfx/sfx_scene_transition.ogg", prio); break;
            case Audio40K2Bridge.EVT_CUTSCENE_SKIP:
                cancelPendingFade();
                playSfx(r + "sfx/sfx_cutscene_skip.ogg", prio);
                break;
            case Audio40K2Bridge.EVT_BGM_MAP_CHANGE:
                currentBgmPriority = PRIO_EXPLORE;
                stopBossClimaxLayer();
                playBgm(Audio40K2Catalog.bgmForExpansionMap(p1, p2 != 0), PRIO_EXPLORE, true);
                playAmbience(Audio40K2Catalog.ambienceForExpansionMap(p1));
                break;
            case Audio40K2Bridge.EVT_BGM_BOSS_START:
                playBgm(Audio40K2Catalog.bgmForBossId(p1), PRIO_BOSS, true);
                setBossPhase(Math.max(1, p2));
                break;
            case Audio40K2Bridge.EVT_BGM_BOSS_END:
                stopBossClimaxLayer();
                currentBgmPriority = PRIO_EXPLORE;
                playBgm(p1 != 0 ? Audio40K2Catalog.BGM_VICTORY : Audio40K2Catalog.BGM_DEFEAT, PRIO_CUTSCENE_RESULT, false);
                break;
            case Audio40K2Bridge.EVT_BGM_POSTGAME_DAWN:
                stopBossClimaxLayer();
                currentBgmPriority = PRIO_EXPLORE;
                playBgm(Audio40K2Catalog.BGM_POSTGAME_DAWN, PRIO_CUTSCENE_RESULT, true);
                break;
            default: break;
        }
    }

    public void onAppPause() {
        appPaused = true;
        cancelPendingFade();
        releasePlayerSafe(fadingOutBgm);
        fadingOutBgm = null;
        pauseAllPlayersInternal();
    }

    public void onAppResume() {
        appPaused = false;
        if (released || userMutedBaseAudio || focusPermanentLoss) return;
        if (requestAudioFocus()) {
            focusLost = false;
            focusDuck = false;
            resumeAllPlayersInternal();
            updateLiveVolumes();
        }
    }

    public void release() {
        released = true;
        cancelPendingFade();
        unregisterNoisyReceiver();
        abandonAudioFocus();
        stopHdStreamsOnly();
        if (soundPool != null) {
            try { soundPool.release(); } catch (Throwable ignored) {}
            soundPool = null;
        }
        soundIds.clear();
        loadedSoundIds.clear();
        lastSfxMs.clear();
    }

    @Override
    public void onAudioFocusChange(int focusChange) {
        if (released) return;
        if (focusChange == AudioManager.AUDIOFOCUS_LOSS) {
            focusLost = true;
            focusPermanentLoss = true;
            focusDuck = false;
            cancelPendingFade();
            pauseAllPlayersInternal();
        } else if (focusChange == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
            focusLost = true;
            focusPermanentLoss = false;
            focusDuck = false;
            cancelPendingFade();
            pauseAllPlayersInternal();
        } else if (focusChange == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK) {
            focusDuck = true;
            updateLiveVolumes();
        } else if (focusChange == AudioManager.AUDIOFOCUS_GAIN) {
            focusLost = false;
            focusPermanentLoss = false;
            focusDuck = false;
            if (!appPaused && !userMutedBaseAudio) {
                resumeAllPlayersInternal();
                updateLiveVolumes();
            }
        }
    }

    private MediaPlayer createLoopingPlayer(String assetPath, float initialGain) {
        MediaPlayer mp = null;
        AssetFileDescriptor afd = null;
        try {
            afd = assets.openFd(assetPath);
            mp = new MediaPlayer();
            mp.setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                .build());
            mp.setDataSource(afd.getFileDescriptor(), afd.getStartOffset(), afd.getLength());
            mp.setLooping(true);
            mp.setVolume(initialGain, initialGain);
            mp.prepare();
            return mp;
        } catch (Throwable ignored) {
            releasePlayerSafe(mp);
            return null;
        } finally {
            if (afd != null) { try { afd.close(); } catch (Throwable ignored) {} }
        }
    }

    private void stopBossClimaxLayer() {
        activeBossPhase = 1;
        releasePlayerSafe(bossClimaxLayer);
        bossClimaxLayer = null;
    }

    private void stopHdStreamsOnly() {
        cancelPendingFade();
        stopBossClimaxLayer();
        releasePlayerSafe(activeBgm); activeBgm = null;
        releasePlayerSafe(fadingOutBgm); fadingOutBgm = null;
        releasePlayerSafe(ambiencePlayer); ambiencePlayer = null;
        currentBgmPath = "";
        currentAmbPath = "";
        currentBgmPriority = PRIO_EXPLORE;
    }

    private void pauseAllPlayersInternal() {
        try { if (activeBgm != null && activeBgm.isPlaying()) activeBgm.pause(); } catch (Throwable ignored) {}
        try { if (bossClimaxLayer != null && bossClimaxLayer.isPlaying()) bossClimaxLayer.pause(); } catch (Throwable ignored) {}
        try { if (ambiencePlayer != null && ambiencePlayer.isPlaying()) ambiencePlayer.pause(); } catch (Throwable ignored) {}
        if (soundPool != null) { try { soundPool.autoPause(); } catch (Throwable ignored) {} }
    }

    private void resumeAllPlayersInternal() {
        if (released || appPaused || userMutedBaseAudio || focusLost) return;
        try { if (activeBgm != null && !activeBgm.isPlaying()) activeBgm.start(); } catch (Throwable ignored) {}
        try { if (bossClimaxLayer != null && activeBossPhase >= 2 && !bossClimaxLayer.isPlaying()) bossClimaxLayer.start(); } catch (Throwable ignored) {}
        try { if (ambiencePlayer != null && !ambiencePlayer.isPlaying()) ambiencePlayer.start(); } catch (Throwable ignored) {}
        if (soundPool != null) { try { soundPool.autoResume(); } catch (Throwable ignored) {} }
    }

    private void cancelPendingFade() {
        fadeGeneration++;
        if (pendingFadeRunnable != null) {
            mainHandler.removeCallbacks(pendingFadeRunnable);
            pendingFadeRunnable = null;
        }
    }

    private boolean requestAudioFocus() {
        if (audioManager == null) return true;
        int res = audioManager.requestAudioFocus(this, AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN);
        return res == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
    }

    private void abandonAudioFocus() {
        if (audioManager != null) {
            try { audioManager.abandonAudioFocus(this); } catch (Throwable ignored) {}
        }
    }

    private void registerNoisyReceiver() {
        if (!noisyReceiverRegistered) {
            try {
                appContext.registerReceiver(noisyReceiver, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
                noisyReceiverRegistered = true;
            } catch (Throwable ignored) {}
        }
    }

    private void unregisterNoisyReceiver() {
        if (noisyReceiverRegistered) {
            try { appContext.unregisterReceiver(noisyReceiver); } catch (Throwable ignored) {}
            noisyReceiverRegistered = false;
        }
    }

    private static void releasePlayerSafe(MediaPlayer mp) {
        if (mp != null) {
            try { if (mp.isPlaying()) mp.stop(); } catch (Throwable ignored) {}
            try { mp.release(); } catch (Throwable ignored) {}
        }
    }
}
