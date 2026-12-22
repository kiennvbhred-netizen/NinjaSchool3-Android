package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Loads JSON animation definitions from assets/expansion/huyet_nguyet/animations/
 * and caches decoded sprite sheets once per map entry.
 *
 * v0.7 Đợt 3.5B2:
 * - Preserves Codex FrameRegions compatibility for any JSON specifying frameRegions.
 * - Multi-row sprite sheets via "columns" (keeps GPU texture widths <= 1280px).
 * - Lazy-loading & preloading of Boss Phases 1/2/3 with safe bitmap recycling so
 *   all 3 Boss Phases are never decoded simultaneously unless transitioning.
 */
public final class AnimationRegistry {
    private static final String SPR_BASE = "expansion/huyet_nguyet/sprites/";
    private static final String ANIM_BASE = "expansion/huyet_nguyet/animations/";

    public static final class AnimClip {
        public final String name;
        public final Bitmap sheet;
        public final int frameWidth;
        public final int frameHeight;
        public final int frameCount;
        public final int columns;
        public final float frameDuration;
        public final boolean loop;
        public final int anchorX;
        public final int anchorY;
        public final int hitFrame;
        public final int effectFrame;
        public final int weaponAnchorX;
        public final int weaponAnchorY;
        public final String onEnd;
        final int[][] regions;

        public AnimClip(String name, Bitmap sheet, int fw, int fh, int fc, int cols, float fd,
                        boolean loop, int ax, int ay, int hf, int ef, int wax, int way, String onEnd, JSONArray parts) {
            regions = FrameRegions.read(parts, fc, fw);
            this.name = name;
            this.sheet = sheet;
            this.frameWidth = fw;
            this.frameHeight = fh;
            this.frameCount = Math.max(1, fc);
            this.columns = Math.max(1, cols);
            this.frameDuration = Math.max(0.02f, fd);
            this.loop = loop;
            this.anchorX = ax;
            this.anchorY = ay;
            this.hitFrame = hf;
            this.effectFrame = ef;
            this.weaponAnchorX = wax;
            this.weaponAnchorY = way;
            this.onEnd = onEnd;
        }
    }

    private Context appCtx;
    private final Map<String, Map<String, AnimClip>> entities = new HashMap<>();
    private final Map<String, Bitmap> bitmapCache = new HashMap<>();
    private final boolean[] bossPhaseLoaded = new boolean[4]; // indices 1..3
    private boolean bossVfxLoaded = false;

    // NPC & common combat VFX
    public Bitmap npcPortrait;
    public Bitmap npcQuestIcon;
    public Bitmap fxSlashArc;
    public Bitmap fxVenomOrb;
    public Bitmap fxVenomSmoke;
    public Bitmap fxShuriken;
    public Bitmap fxWebShot;
    public Bitmap fxHitSpark;

    // Đợt 3.5B2: 8 dedicated transparent PNG Boss Combat VFX (lazy-loaded with Boss)
    public Bitmap fxBossLandShockwave;
    public Bitmap fxBossClawSlash;
    public Bitmap fxBossHowlWave;
    public Bitmap fxBossTalismanShatter;
    public Bitmap fxBossTransformBurst;
    public Bitmap fxBossSummonCircle;
    public Bitmap fxBossBloodNovaHd;
    public Bitmap fxBossDeathDissolve;

    // Legacy overlay fields kept null-safe for compatibility
    public Bitmap bossPhase2Overlay;
    public Bitmap bossPhase3Overlay;

    public boolean loaded = false;

    public interface HeroArt {
        Bitmap sheet(String action, int w, int h, int count, int ax, int ay);
    }
    private HeroArt heroArt;

    public void loadAll(Context ctx, HeroArt art) {
        this.appCtx = ctx.getApplicationContext();
        this.heroArt = art;
        if (loaded) return;

        // Core gameplay entities (Boss phases are lazy-loaded when approaching Zone 5 or in Art Gallery)
        loadEntity(appCtx, "hero", "hero.json");
        loadEntity(appCtx, "wolf", "wolf.json");
        loadEntity(appCtx, "wisp", "wisp.json");
        loadEntity(appCtx, "shadow_ninja", "shadow_ninja.json");
        loadEntity(appCtx, "demon_spider", "demon_spider.json");
        loadEntity(appCtx, "spiderling", "spiderling.json");
        loadEntity(appCtx, "venom_spider", "venom_spider.json");
        loadEntity(appCtx, "guardian_spider", "guardian_spider.json");
        loadEntity(appCtx, "npc", "npc.json");
        loadEntity(appCtx, "npc_genzo", "npc_genzo.json");
        loadEntity(appCtx, "npc_tetsuya", "npc_tetsuya.json");
        loadEntity(appCtx, "npc_akane", "npc_akane.json");
        loadEntity(appCtx, "npc_hayate", "npc_hayate.json");
        loadEntity(appCtx, "npc_haru", "npc_haru.json");

        npcPortrait = loadBitmapCached(appCtx, "npc/portrait.png");
        npcQuestIcon = loadBitmapCached(appCtx, "npc/quest_icon.png");

        fxSlashArc = loadBitmapCached(appCtx, "effects/slash_arc.png");
        fxVenomOrb = loadBitmapCached(appCtx, "effects/venom_orb.png");
        fxVenomSmoke = loadBitmapCached(appCtx, "effects/venom_smoke.png");
        fxShuriken = loadBitmapCached(appCtx, "effects/shuriken.png");
        fxWebShot = loadBitmapCached(appCtx, "effects/web_shot.png");
        fxHitSpark = loadBitmapCached(appCtx, "effects/hit_spark.png");
        loaded = true;
    }

    public static String bossPhaseKey(int phase) {
        if (phase <= 1) return "boss_blood_wolf_p1";
        if (phase == 2) return "boss_blood_wolf_p2";
        return "boss_blood_wolf_p3";
    }

    public static String spiderQueenPhaseKey(int phase) {
        if (phase <= 1) return "boss_spider_queen_p1";
        if (phase == 2) return "boss_spider_queen_p2";
        return "boss_spider_queen_p3";
    }

    public void ensureSpiderQueenPhaseLoaded(int phase) {
        if (appCtx == null) return;
        String key = spiderQueenPhaseKey(phase);
        if (!entities.containsKey(key)) {
            loadEntity(appCtx, key, key + ".json");
        }
    }

    public static String ancientGuardianPhaseKey(int phase) {
        if (phase <= 1) return "boss_ancient_guardian_p1";
        if (phase == 2) return "boss_ancient_guardian_p2";
        return "boss_ancient_guardian_p3";
    }

    public void ensureAncientGuardianPhaseLoaded(int phase) {
        if (appCtx == null) return;
        String key = ancientGuardianPhaseKey(phase);
        if (!entities.containsKey(key)) {
            loadEntity(appCtx, key, key + ".json");
        }
    }

    public static String wolfGodPhaseKey(int phase) {
        if (phase <= 1) return "boss_wolf_god_p1";
        if (phase == 2) return "boss_wolf_god_p2";
        return "boss_wolf_god_p3";
    }

    public void ensureWolfGodPhaseLoaded(int phase) {
        if (appCtx == null) return;
        String key = wolfGodPhaseKey(phase);
        if (!entities.containsKey(key)) {
            loadEntity(appCtx, key, key + ".json");
        }
    }

    public void unloadWolfGodPhases() {
        entities.remove("boss_wolf_god_p1");
        entities.remove("boss_wolf_god_p2");
        entities.remove("boss_wolf_god_p3");
    }

    private static boolean isLazyMonsterKey(String key) {
        return "mist_wraith".equals(key) || "mist_fox".equals(key)
            || "moss_golem".equals(key) || "elite_mist_mask".equals(key)
            || "water_spirit".equals(key) || "spirit_fish".equals(key)
            || "crystal_guard".equals(key) || "elite_water_warden".equals(key)
            || "exile_ninja".equals(key) || "ruin_archer".equals(key)
            || "stone_sentinel".equals(key) || "clockwork_puppet".equals(key)
            || "elite_traitor_ninja".equals(key)
            || "shrine_fox".equals(key) || "cursed_miko".equals(key)
            || "guardian_statue".equals(key) || "seal_puppet".equals(key)
            || "elite_oni_samurai".equals(key)
            || "boss_ancient_guardian_p1".equals(key)
            || "boss_ancient_guardian_p2".equals(key)
            || "boss_ancient_guardian_p3".equals(key)
            || "quartz_bat".equals(key)
            || "stone_shell".equals(key)
            || "elite_vault_warden".equals(key)
            || "blood_hawk".equals(key)
            || "mountain_wolf".equals(key)
            || "exile_monk".equals(key)
            || "elite_blizzard_swordsman".equals(key)
            || "boss_wolf_god_p1".equals(key)
            || "boss_wolf_god_p2".equals(key)
            || "boss_wolf_god_p3".equals(key);
    }

    public void ensureBossPhaseLoaded(int phase) {
        if (appCtx == null) return;
        int p = Math.max(1, Math.min(3, phase));
        if (!bossVfxLoaded) {
            fxBossLandShockwave   = loadBitmapCached(appCtx, "effects/boss_land_shockwave.png");
            fxBossClawSlash       = loadBitmapCached(appCtx, "effects/boss_claw_slash.png");
            fxBossHowlWave        = loadBitmapCached(appCtx, "effects/boss_howl_wave.png");
            fxBossTalismanShatter = loadBitmapCached(appCtx, "effects/boss_talisman_shatter.png");
            fxBossTransformBurst  = loadBitmapCached(appCtx, "effects/boss_transform_burst.png");
            fxBossSummonCircle    = loadBitmapCached(appCtx, "effects/boss_summon_circle.png");
            fxBossBloodNovaHd     = loadBitmapCached(appCtx, "effects/boss_blood_nova_hd.png");
            fxBossDeathDissolve   = loadBitmapCached(appCtx, "effects/boss_death_dissolve.png");
            bossVfxLoaded = true;
        }
        if (bossPhaseLoaded[p]) return;
        String key = bossPhaseKey(p);
        loadEntity(appCtx, key, key + ".json");
        bossPhaseLoaded[p] = true;
    }

    public void releaseBossPhase(int phase) {
        int p = Math.max(1, Math.min(3, phase));
        if (!bossPhaseLoaded[p]) return;
        String key = bossPhaseKey(p);
        entities.remove(key);
        String prefix = "boss_blood_wolf/p" + p + "/";
        Iterator<Map.Entry<String, Bitmap>> it = bitmapCache.entrySet().iterator();
        while (it.hasNext()) {
            Map.Entry<String, Bitmap> e = it.next();
            if (e.getKey().startsWith(prefix)) {
                Bitmap b = e.getValue();
                if (b != null && !b.isRecycled()) b.recycle();
                it.remove();
            }
        }
        bossPhaseLoaded[p] = false;
    }

    /**
     * Zero-GC per-frame Boss phase memory manager:
     * - Lazy-loads active phase only when near Boss arena.
     * - Preloads Phase 2 at <= 82% HP and Phase 3 at <= 42% HP to eliminate transform stutter.
     * - Safely recycles superseded phase bitmaps once transition finishes.
     */
    public void updateBossPhaseMemory(int activePhase, float hpRatio, boolean transforming, boolean nearBoss) {
        if (!nearBoss) {
            // Gallery previews can have loaded a distant boss.
            for (int i = 1; i <= 3; i++) if (bossPhaseLoaded[i]) releaseBossPhase(i);
            return;
        }
        int p = Math.max(1, Math.min(3, activePhase));
        ensureBossPhaseLoaded(p);
        if (p == 1) {
            if (hpRatio <= 0.82f) ensureBossPhaseLoaded(2);
            else if (bossPhaseLoaded[2]) releaseBossPhase(2);
            if (bossPhaseLoaded[3]) releaseBossPhase(3);
        } else if (p == 2) {
            if (!transforming && bossPhaseLoaded[1]) releaseBossPhase(1);
            if (hpRatio <= 0.42f) ensureBossPhaseLoaded(3);
            else if (bossPhaseLoaded[3]) releaseBossPhase(3);
        } else {
            if (!transforming && bossPhaseLoaded[1]) releaseBossPhase(1);
            if (!transforming && bossPhaseLoaded[2]) releaseBossPhase(2);
        }
    }

    public AnimClip getClip(String entityKey, String animName) {
        if ("boss_blood_wolf".equals(entityKey)) {
            entityKey = "boss_blood_wolf_p1";
        }
        if ("boss_blood_wolf_p1".equals(entityKey) && !bossPhaseLoaded[1]) ensureBossPhaseLoaded(1);
        else if ("boss_blood_wolf_p2".equals(entityKey) && !bossPhaseLoaded[2]) ensureBossPhaseLoaded(2);
        else if ("boss_blood_wolf_p3".equals(entityKey) && !bossPhaseLoaded[3]) ensureBossPhaseLoaded(3);
        else if (appCtx != null && !entities.containsKey(entityKey) && isLazyMonsterKey(entityKey)) {
            loadEntity(appCtx, entityKey, entityKey + ".json");
        }

        Map<String, AnimClip> map = entities.get(entityKey);
        if (map == null) return null;
        AnimClip c = map.get(animName);
        if (c == null) {
            if (animName != null && !animName.isEmpty()) {
                android.util.Log.w("AnimationRegistry", "Missing clip '" + animName + "' for entity '" + entityKey + "', falling back to idle");
            }
            c = map.get("idle");
        }
        if (c == null && !map.isEmpty()) c = map.values().iterator().next();
        return c;
    }

    public boolean hasClip(String entityKey, String animName) {
        if ("boss_blood_wolf".equals(entityKey)) entityKey = "boss_blood_wolf_p1";
        if ("boss_blood_wolf_p1".equals(entityKey) && !bossPhaseLoaded[1]) ensureBossPhaseLoaded(1);
        else if ("boss_blood_wolf_p2".equals(entityKey) && !bossPhaseLoaded[2]) ensureBossPhaseLoaded(2);
        else if ("boss_blood_wolf_p3".equals(entityKey) && !bossPhaseLoaded[3]) ensureBossPhaseLoaded(3);
        else if (appCtx != null && !entities.containsKey(entityKey) && isLazyMonsterKey(entityKey)) {
            loadEntity(appCtx, entityKey, entityKey + ".json");
        }
        Map<String, AnimClip> map = entities.get(entityKey);
        return map != null && map.containsKey(animName);
    }

    public List<String> getClipNames(String entityKey) {
        if ("boss_blood_wolf".equals(entityKey)) entityKey = "boss_blood_wolf_p1";
        if ("boss_blood_wolf_p1".equals(entityKey) && !bossPhaseLoaded[1]) ensureBossPhaseLoaded(1);
        else if ("boss_blood_wolf_p2".equals(entityKey) && !bossPhaseLoaded[2]) ensureBossPhaseLoaded(2);
        else if ("boss_blood_wolf_p3".equals(entityKey) && !bossPhaseLoaded[3]) ensureBossPhaseLoaded(3);
        else if (appCtx != null && !entities.containsKey(entityKey) && isLazyMonsterKey(entityKey)) {
            loadEntity(appCtx, entityKey, entityKey + ".json");
        }

        Map<String, AnimClip> map = entities.get(entityKey);
        if (map == null) return Collections.emptyList();
        return new ArrayList<>(map.keySet());
    }

    public void release() {
        for (Bitmap b : bitmapCache.values()) {
            if (b != null && !b.isRecycled()) b.recycle();
        }
        bitmapCache.clear();
        entities.clear();
        bossPhaseLoaded[1] = false;
        bossPhaseLoaded[2] = false;
        bossPhaseLoaded[3] = false;
        bossVfxLoaded = false;

        bossPhase2Overlay = null;
        bossPhase3Overlay = null;
        npcPortrait = null;
        npcQuestIcon = null;
        fxSlashArc = null;
        fxVenomOrb = null;
        fxVenomSmoke = null;
        fxShuriken = null;
        fxWebShot = null;
        fxHitSpark = null;
        fxBossLandShockwave = null;
        fxBossClawSlash = null;
        fxBossHowlWave = null;
        fxBossTalismanShatter = null;
        fxBossTransformBurst = null;
        fxBossSummonCircle = null;
        fxBossBloodNovaHd = null;
        fxBossDeathDissolve = null;
        loaded = false;
    }

    private void loadEntity(Context ctx, String entityKey, String jsonFile) {
        Map<String, AnimClip> clips = new LinkedHashMap<>();
        try {
            String txt = readAssetText(ctx, ANIM_BASE + jsonFile);
            if (txt == null) return;
            JSONObject root = new JSONObject(txt);
            JSONObject anims = root.optJSONObject("animations");
            if (anims == null) return;
            Iterator<String> keys = anims.keys();
            while (keys.hasNext()) {
                String name = keys.next();
                JSONObject o = anims.optJSONObject(name);
                if (o == null) continue;
                String relPath = o.optString("spriteSheet", "");

                int fw = o.optInt("frameWidth", 64);
                int fh = o.optInt("frameHeight", 64);
                int fc = o.optInt("frameCount", 1);
                int cols = o.optInt("columns", fc);
                float fd = (float) o.optDouble("frameDuration", 0.1);
                boolean loop = o.optBoolean("loop", true);
                int ax = o.optInt("anchorX", fw / 2);
                int ay = o.optInt("anchorY", fh);
                int hf = o.optInt("hitFrame", -1);
                int ef = o.optInt("effectFrame", -1);
                int wax = fw / 2, way = fh / 2;
                JSONArray wa = o.optJSONArray("weaponAnchor");
                if (wa != null && wa.length() >= 2) {
                    wax = wa.optInt(0, wax);
                    way = wa.optInt(1, way);
                }
                String onEnd = name;
                JSONObject tr = o.optJSONObject("transitionRules");
                if (tr != null) onEnd = tr.optString("onEnd", name);
                Bitmap bmp;
                if (entityKey.equals("hero") && heroArt != null) {
                    bmp = heroArt.sheet(name, fw, fh, fc, ax, ay);
                    bitmapCache.put(relPath, bmp);
                } else {
                    bmp = loadBitmapCached(ctx, relPath, fw, fh);
                }
                clips.put(name, new AnimClip(name, bmp, fw, fh, fc, cols, fd, loop, ax, ay, hf, ef, wax, way, onEnd, o.optJSONArray("frameRegions")));
            }
        } catch (Exception ignored) {
        }
        entities.put(entityKey, clips);
    }

    private Bitmap loadBitmapCached(Context ctx, String relPath) {
        return loadBitmapCached(ctx, relPath, 0, 0);
    }

    private Bitmap loadBitmapCached(Context ctx, String relPath, int frameWidth, int frameHeight) {
        if (relPath == null || relPath.isEmpty()) return null;
        Bitmap cached = bitmapCache.get(relPath);
        if (cached != null && !cached.isRecycled()) return cached;
        try (InputStream in = ctx.getAssets().open(SPR_BASE + relPath)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            boolean wolf = relPath.startsWith("boss_wolf_god/");
            boolean guardian = relPath.startsWith("boss_ancient_guardian/");
            opt.inMutable = frameWidth == 640 && ((wolf && frameHeight == 512) || (guardian && frameHeight == 640));
            Bitmap bmp = BitmapFactory.decodeStream(in, null, opt);
            if (bmp != null && opt.inMutable && bmp.isMutable()) {
                BossSampling.prepare(bmp, frameWidth, frameHeight, wolf);
            }
            if (bmp != null) bitmapCache.put(relPath, bmp);
            return bmp;
        } catch (Exception ignored) {
            return null;
        }
    }

    private static String readAssetText(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            return new String(out.toByteArray(), "UTF-8");
        } catch (Exception ignored) {
            return null;
        }
    }
}
