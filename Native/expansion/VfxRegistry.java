package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import org.json.JSONObject;

/**
 * Central HD Combat VFX Sprite Sheet & Config Registry (v0.7 Dot 3.5B4A).
 *
 * - Loads all 6 HD transparent pixel-art VFX sheets once on enter() (zero decode in render loop).
 * - Parses vfx_config.json to separate effect dimensions/scales/anchors from combat logic.
 * - Releases all bitmaps cleanly when exiting the expansion.
 */
public final class VfxRegistry {
    private static final String EFF_DIR = "expansion/huyet_nguyet/sprites/effects/";
    private static final String SKL_DIR = "expansion/huyet_nguyet/sprites/skills/";
    private static final String VFX_DIR = "expansion/huyet_nguyet/sprites/vfx/";
    private static final String CFG_PATH = "expansion/huyet_nguyet/config/vfx_config.json";

    public Bitmap heroSlashes;   // 640x384 (5x4 of 128x96)  - Combo 1/2/3 + Aerial
    public Bitmap loiDinhTram;   // 512x256 (4x2 of 128x128) - Skill 1 Lightning Slash + Bolt
    public Bitmap hoaLongKiem;   // 640x192 (4x2 of 160x96)  - Skill 2 Fire Dragon + Explosion
    public Bitmap ninjaMotion;   // 384x288 (4x3 of 96x96)   - Skill 3 Smoke, Dash, Air Ring, Hit Sparks
    public Bitmap huyetNguyet;   // 800x384 (5x3 of 160x128) - Skill 4 Ultimate 5 Slashes + Crescent + Finisher
    public Bitmap awakening;     // 512x256 (4x2 of 128x128) - Awakening Aura, Seal, Shock, Lifesteal, Petals
    public Bitmap monstersHd;    // 384x384 (4x4 of 96x96)   - 4 Monsters HD VFX (Wolf, Wisp, Ninja, Spider)
    public Bitmap bossAuraUltHd; // 512x384 (4x3 of 128x128) - Boss 3-Phase Auras, Ult Pillars, Death Spirit
    public Bitmap weatherEnvHd;  // 256x128 (4x2 of 64x64)   - 5-Zone Weather & Skill-Terrain Reactions
    // 3.5B6B Jorogumo Sub-Boss & Cave VFX (192x192 transparent PNGs)
    public Bitmap queenWebBind;
    public Bitmap queenPoisonOrb;
    public Bitmap queenPoisonCloud;
    public Bitmap queenClawSlash;
    public Bitmap queenDropWarn;
    public Bitmap queenUltWeb;
    public Bitmap queenPhase;
    public Bitmap queenDeath;
    // 3.5B6C Fix3: 4 HD 4x4 Monster Combat VFX sheets (512x512, 128x128/cell)
    public Bitmap mistCombatHd;
    public Bitmap earthCombatHd;
    public Bitmap waterCombatHd;
    public Bitmap crystalCombatHd;
    // 3.5B6D1: Map 108 HD 4x4 Monster Combat VFX sheet (512x512, 128x128/cell)
    public Bitmap ruinsCombatHd;
    // 3.5B6D2: Map 109 HD 4x4 Temple & Ancient Guardian Boss Combat VFX sheet (1024x1024, 256x256/cell)
    public Bitmap templeCombatHd;
    // 3.5B6D3 Fix3: Map 109 Dedicated HD Animated Projectiles & Tether Sprite Sheets (PROJ 19..26)
    public Bitmap templeProjA;
    public Bitmap templeProjB;
    public Bitmap templeTethers;
    public Bitmap guardianAuraHd;
    public Bitmap puppetBladesHd;
    // 3.5B6D3 Fix2: Map 110 Dedicated HD Cave Combat VFX Sprite Sheets
    public Bitmap caveWardenSlashesHd;
    public Bitmap caveRingSlamHd;
    public Bitmap caveBatHd;
    public Bitmap caveChainPartsHd;
    // 3.5B6E1 + Fix1: Map 111 Dedicated HD Mountain Combat, Skills & Projectile VFX Sprite Sheets
    public Bitmap mountainCombatHd;
    public Bitmap mountainSkillsAHd;
    public Bitmap mountainSkillsBHd;
    public Bitmap mountainProjHd;
    // 3.5B6E2 Fix1: Map 112 Boss Sói Thần HD Combat, Projectile & Dedicated Dash/Eclipse VFX
    public Bitmap wolfGodCombatHd;
    public Bitmap wolfGodProjHd;
    public Bitmap wolfGodSkillsHd;
    // 3.5B6D1 Fix1: HD Skill Telegraph Warning Texture Atlas (768x512, 3x2 of 256x256)
    public Bitmap telegraphHd;

    public float slashScale1 = 0.56f;
    public float slashScale2 = 0.60f;
    public float slashScale3 = 0.72f;
    public float airSlashScale = 0.58f;
    public float loiDinhScale = 0.78f;
    public float hoaLongScale = 0.66f;
    public float ultScale = 0.78f;
    public float auraScale = 0.52f;

    private boolean loaded = false;

    public void load(Context ctx) {
        if (loaded) return;
        loadConfig(ctx);
        heroSlashes = decode(ctx, EFF_DIR + "vfx_hero_slashes_hd.png");
        loiDinhTram = decode(ctx, SKL_DIR + "loi_dinh_tram.png");
        hoaLongKiem = decode(ctx, SKL_DIR + "hoa_long_kiem.png");
        ninjaMotion = decode(ctx, EFF_DIR + "vfx_ninja_motion_hd.png");
        huyetNguyet = decode(ctx, SKL_DIR + "huyet_nguyet_tram.png");
        awakening     = decode(ctx, EFF_DIR + "vfx_awakening_hd.png");
        monstersHd    = decode(ctx, EFF_DIR + "vfx_monsters_hd.png");
        bossAuraUltHd = decode(ctx, EFF_DIR + "vfx_boss_aura_ult_hd.png");
        weatherEnvHd     = decode(ctx, EFF_DIR + "vfx_weather_env_hd.png");
        queenWebBind     = decode(ctx, VFX_DIR + "vfx_queen_web_bind.png");
        queenPoisonOrb   = decode(ctx, VFX_DIR + "vfx_queen_poison_orb.png");
        queenPoisonCloud = decode(ctx, VFX_DIR + "vfx_queen_poison_cloud.png");
        queenClawSlash   = decode(ctx, VFX_DIR + "vfx_queen_claw_slash.png");
        queenDropWarn    = decode(ctx, VFX_DIR + "vfx_queen_drop_warn.png");
        queenUltWeb      = decode(ctx, VFX_DIR + "vfx_queen_ult_web.png");
        queenPhase       = decode(ctx, VFX_DIR + "vfx_queen_phase.png");
        queenDeath       = decode(ctx, VFX_DIR + "vfx_queen_death.png");
        mistCombatHd     = decode(ctx, EFF_DIR + "vfx_mist_combat_hd.png");
        earthCombatHd    = decode(ctx, EFF_DIR + "vfx_earth_combat_hd.png");
        waterCombatHd    = decode(ctx, EFF_DIR + "vfx_water_combat_hd.png");
        crystalCombatHd  = decode(ctx, EFF_DIR + "vfx_crystal_combat_hd.png");
        ruinsCombatHd    = decode(ctx, VFX_DIR + "vfx_ruins_combat_hd.png");
        templeCombatHd      = decode(ctx, VFX_DIR + "vfx_temple_combat_hd.png");
        templeProjA         = decode(ctx, VFX_DIR + "vfx_temple_proj_a.png");
        templeProjB         = decode(ctx, VFX_DIR + "vfx_temple_proj_b.png");
        templeTethers       = decode(ctx, VFX_DIR + "vfx_temple_tethers.png");
        guardianAuraHd      = decode(ctx, VFX_DIR + "vfx_guardian_aura_hd.png");
        puppetBladesHd      = decode(ctx, VFX_DIR + "vfx_puppet_blades_hd.png");
        caveWardenSlashesHd = decode(ctx, VFX_DIR + "vfx_cave_warden_slashes.png");
        caveRingSlamHd      = decode(ctx, VFX_DIR + "vfx_cave_ring_slam_hd.png");
        caveBatHd           = decode(ctx, VFX_DIR + "vfx_cave_bat_hd.png");
        caveChainPartsHd    = decode(ctx, VFX_DIR + "vfx_cave_chain_parts.png");
        mountainCombatHd    = decode(ctx, VFX_DIR + "vfx_mountain_combat_hd.png");
        mountainSkillsAHd   = decode(ctx, VFX_DIR + "vfx_mountain_skills_a_hd.png");
        mountainSkillsBHd   = decode(ctx, VFX_DIR + "vfx_mountain_skills_b_hd.png");
        mountainProjHd      = decode(ctx, VFX_DIR + "vfx_mountain_proj_hd.png");
        wolfGodCombatHd     = decode(ctx, VFX_DIR + "vfx_wolfgod_combat_hd.png");
        wolfGodProjHd       = decode(ctx, VFX_DIR + "vfx_wolfgod_proj_hd.png");
        wolfGodSkillsHd     = decode(ctx, VFX_DIR + "vfx_wolfgod_skills_hd.png");
        telegraphHd         = decode(ctx, VFX_DIR + "vfx_telegraph_hd.png");
        loaded = true;
    }

    public boolean isLoaded() {
        return loaded;
    }

    public void release() {
        recycle(heroSlashes); heroSlashes = null;
        recycle(loiDinhTram); loiDinhTram = null;
        recycle(hoaLongKiem); hoaLongKiem = null;
        recycle(ninjaMotion); ninjaMotion = null;
        recycle(huyetNguyet); huyetNguyet = null;
        recycle(awakening);     awakening     = null;
        recycle(monstersHd);    monstersHd    = null;
        recycle(bossAuraUltHd); bossAuraUltHd = null;
        recycle(weatherEnvHd);     weatherEnvHd     = null;
        recycle(queenWebBind);     queenWebBind     = null;
        recycle(queenPoisonOrb);   queenPoisonOrb   = null;
        recycle(queenPoisonCloud); queenPoisonCloud = null;
        recycle(queenClawSlash);   queenClawSlash   = null;
        recycle(queenDropWarn);    queenDropWarn    = null;
        recycle(queenUltWeb);      queenUltWeb      = null;
        recycle(queenPhase);       queenPhase       = null;
        recycle(ruinsCombatHd);    ruinsCombatHd    = null;
        recycle(templeCombatHd);      templeCombatHd      = null;
        recycle(templeProjA);         templeProjA         = null;
        recycle(templeProjB);         templeProjB         = null;
        recycle(templeTethers);       templeTethers       = null;
        recycle(guardianAuraHd);      guardianAuraHd      = null;
        recycle(puppetBladesHd);      puppetBladesHd      = null;
        recycle(caveWardenSlashesHd); caveWardenSlashesHd = null;
        recycle(caveRingSlamHd);      caveRingSlamHd      = null;
        recycle(caveBatHd);           caveBatHd           = null;
        recycle(caveChainPartsHd);    caveChainPartsHd    = null;
        recycle(mountainCombatHd);    mountainCombatHd    = null;
        recycle(mountainSkillsAHd);   mountainSkillsAHd   = null;
        recycle(mountainSkillsBHd);   mountainSkillsBHd   = null;
        recycle(mountainProjHd);      mountainProjHd      = null;
        recycle(wolfGodCombatHd);     wolfGodCombatHd     = null;
        recycle(wolfGodProjHd);       wolfGodProjHd       = null;
        recycle(wolfGodSkillsHd);     wolfGodSkillsHd     = null;
        recycle(telegraphHd);         telegraphHd         = null;
        recycle(queenDeath);       queenDeath       = null;
        recycle(mistCombatHd);     mistCombatHd     = null;
        recycle(earthCombatHd);    earthCombatHd    = null;
        recycle(waterCombatHd);    waterCombatHd    = null;
        recycle(crystalCombatHd);  crystalCombatHd  = null;
        loaded = false;
    }

    public long getTotalRgbaBytes() {
        return bytesOf(heroSlashes) + bytesOf(loiDinhTram) + bytesOf(hoaLongKiem)
                + bytesOf(ninjaMotion) + bytesOf(huyetNguyet) + bytesOf(awakening)
                + bytesOf(monstersHd) + bytesOf(bossAuraUltHd) + bytesOf(weatherEnvHd)
                + bytesOf(queenWebBind) + bytesOf(queenPoisonOrb) + bytesOf(queenPoisonCloud)
                + bytesOf(queenClawSlash) + bytesOf(queenDropWarn) + bytesOf(queenUltWeb)
                + bytesOf(queenPhase) + bytesOf(queenDeath)
                + bytesOf(mistCombatHd) + bytesOf(earthCombatHd)
                + bytesOf(waterCombatHd) + bytesOf(crystalCombatHd)
                + bytesOf(ruinsCombatHd) + bytesOf(templeCombatHd)
                + bytesOf(templeProjA) + bytesOf(templeProjB) + bytesOf(templeTethers)
                + bytesOf(guardianAuraHd) + bytesOf(puppetBladesHd)
                + bytesOf(caveWardenSlashesHd) + bytesOf(caveRingSlamHd)
                + bytesOf(caveBatHd) + bytesOf(caveChainPartsHd)
                + bytesOf(mountainCombatHd) + bytesOf(mountainSkillsAHd)
                + bytesOf(mountainSkillsBHd) + bytesOf(mountainProjHd)
                + bytesOf(wolfGodCombatHd) + bytesOf(wolfGodProjHd) + bytesOf(wolfGodSkillsHd);
    }

    private long bytesOf(Bitmap b) {
        if (b == null || b.isRecycled()) return 0L;
        return (long) b.getWidth() * b.getHeight() * 4L;
    }

    private void recycle(Bitmap b) {
        if (b != null && !b.isRecycled()) b.recycle();
    }

    private Bitmap decode(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    private void loadConfig(Context ctx) {
        try (InputStream in = ctx.getAssets().open(CFG_PATH)) {
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[2048];
            int n;
            while ((n = in.read(buf)) > 0) bos.write(buf, 0, n);
            JSONObject root = new JSONObject(bos.toString("UTF-8"));
            JSONObject sheets = root.optJSONObject("sheets");
            if (sheets == null) return;
            JSONObject hs = sheets.optJSONObject("hero_slashes");
            if (hs != null && hs.has("clips")) {
                JSONObject cl = hs.getJSONObject("clips");
                if (cl.has("hoanh_tram")) slashScale1 = (float) cl.getJSONObject("hoanh_tram").optDouble("scale", slashScale1);
                if (cl.has("nghich_tram")) slashScale2 = (float) cl.getJSONObject("nghich_tram").optDouble("scale", slashScale2);
                if (cl.has("pha_son_tram")) slashScale3 = (float) cl.getJSONObject("pha_son_tram").optDouble("scale", slashScale3);
                if (cl.has("khong_trung")) airSlashScale = (float) cl.getJSONObject("khong_trung").optDouble("scale", airSlashScale);
            }
            JSONObject ld = sheets.optJSONObject("loi_dinh_tram");
            if (ld != null && ld.has("clips") && ld.getJSONObject("clips").has("thunderbolt")) {
                loiDinhScale = (float) ld.getJSONObject("clips").getJSONObject("thunderbolt").optDouble("scale", loiDinhScale);
            }
            JSONObject hl = sheets.optJSONObject("hoa_long_kiem");
            if (hl != null && hl.has("clips") && hl.getJSONObject("clips").has("dragon_fly")) {
                hoaLongScale = (float) hl.getJSONObject("clips").getJSONObject("dragon_fly").optDouble("scale", hoaLongScale);
            }
            JSONObject hn = sheets.optJSONObject("huyet_nguyet_tram");
            if (hn != null && hn.has("clips") && hn.getJSONObject("clips").has("blood_crescent")) {
                ultScale = (float) hn.getJSONObject("clips").getJSONObject("blood_crescent").optDouble("scale", ultScale);
            }
            JSONObject aw = sheets.optJSONObject("awakening");
            if (aw != null && aw.has("clips") && aw.getJSONObject("clips").has("aura_loop")) {
                auraScale = (float) aw.getJSONObject("clips").getJSONObject("aura_loop").optDouble("scale", auraScale);
            }
        } catch (Exception ignored) {
            // Keep safe built-in defaults
        }
    }
}
