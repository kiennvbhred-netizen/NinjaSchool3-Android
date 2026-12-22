package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.InputStream;
import java.util.HashMap;
import java.util.Map;

/**
 * Per-map lazy-loading & recycling HD asset manager for World Engine (v0.7 Dot 3.5B6A).
 * Loads only the active map's buildings/landmarks/NPC portraits and recycles unused map bitmaps
 * immediately on map switch so Android RAM stays well within budget.
 */
public final class MapAssetManager {
    private static final String WORLD_BASE = "expansion/huyet_nguyet/sprites/world/";
    private static final String NPC_BASE = "expansion/huyet_nguyet/sprites/npcs/";
    private static final String CAVE_BASE = "expansion/huyet_nguyet/sprites/cave/";
    private static final String MIST_BASE = "expansion/huyet_nguyet/sprites/mist/";
    private static final String SPIRIT_BASE = "expansion/huyet_nguyet/sprites/spirit/";
    private static final String RUINS_BASE  = "expansion/huyet_nguyet/sprites/ruins/";

    private Context appCtx;
    private int loadedMapId = -1;
    private final Map<String, Bitmap> mapBitmaps = new HashMap<String, Bitmap>();
    private final Map<String, Bitmap> npcSprites = new HashMap<String, Bitmap>();
    private final Map<String, Bitmap> npcPortraits = new HashMap<String, Bitmap>();
    private Bitmap worldMapScroll;

    public void init(Context ctx) {
        this.appCtx = ctx.getApplicationContext();
    }

    public void ensureMapAssets(int mapId) {
        if (appCtx == null || loadedMapId == mapId) return;
        releaseMapOnly();
        loadedMapId = mapId;
        mapBitmaps.put("stream", decode("expansion/huyet_nguyet/sprites/env/z3_water_surface.png"));
        mapBitmaps.put("stele", decode("expansion/huyet_nguyet/sprites/env/z4_props.png"));
        if (mapId == 101) {
            loadWorld("portal_rift");
            loadWorld("stone_bridge_guardians");
        } else if (mapId == 102) {
            loadWorld("village_sky_valley");
            loadWorld("village_house");
            loadWorld("village_forge");
            loadWorld("village_shop");
            loadWorld("village_dojo");
            loadWorld("village_waterwheel_bridge");
            loadWorld("village_well");
            loadWorld("village_jizo");
            loadWorld("village_notice_board");
            loadNpc("npc_genzo");
            loadNpc("npc_tetsuya");
            loadNpc("npc_akane");
            loadNpc("npc_hayate");
            loadNpc("npc_haru");
        } else if (mapId == 103) {
            loadWorld("broken_bridge_shrine");
            loadWorld("branch_spider_cave");
            loadWorld("branch_mist_valley");
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
        } else if (mapId == 104 || mapId == 105) {
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadCave("cave_bg_abyss");
            loadCave("cave_boss_arena_bg");
            loadCave("cave_tile_moss");
            loadCave("cave_tile_purple");
            loadCave("cave_tile_wall");
            loadCave("cave_autotile_moss");
            loadCave("cave_autotile_purple");
            if (mapId == 105) {
                loadWorld("portal_rift");
                loadSecretCave("cave_earth_fill");
                loadSecretCave("cave_floor_lip");
            }
            loadCave("cave_edge_decors");
            loadCave("cave_stalactite");
            loadCave("cave_wood_bridge");
            loadCave("cave_silk_platform");
            loadCave("cave_spider_egg");
            loadCave("cave_seal_cocoon");
            loadCave("cave_seal_door");
            loadCave("cave_ninja_statue");
            loadCave("cave_web_barrier");
            loadCave("cave_chest_rare_closed");
            loadCave("cave_chest_rare_open");
            loadCave("cave_poison_sac");
            loadCave("cave_lantern_mushroom");
            loadCave("cave_poison_seal_altar");
            loadCave("cave_poison_water");
        } else if (mapId == 106) {
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadCave("cave_chest_rare_closed");
            loadCave("cave_chest_rare_open");
            loadCave("cave_wood_bridge");
            loadCave("cave_tile_wall");
            loadCave("cave_ninja_statue");
            loadMist("mist_bg_sky");
            loadMist("mist_bg_mid");
            loadMist("mist_autotile_forest");
            loadMist("mist_edge_decors");
            loadMist("mist_ancient_tree");
            loadMist("mist_bamboo_shrine");
            loadMist("mist_bell");
            loadMist("mist_bridge_post");
            loadMist("mist_guardian_statue");
            loadMist("mist_ruins_arch");
            loadMist("mist_stone_lantern");
            loadMist("mist_torii_tilted");
            loadMist("mist_cloud_tex");
            // 3.5B6C Fix2: organic macro rock, HD platforms, edge trims & world-space supports
            loadMist("mist_core_macro");
            loadMist("mist_plat_moss_rock");
            loadMist("mist_plat_root");
            loadMist("mist_plat_branch");
            loadMist("mist_plat_ruin");
            loadMist("mist_plat_wood");
            loadMist("mist_edge_top");
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadMist("mist_support_wood");
            loadMist("mist_support_root");
        } else if (mapId == 107) {
            loadNpc("npc_mizuki");
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadCave("cave_chest_rare_closed");
            loadCave("cave_chest_rare_open");
            loadCave("cave_wood_bridge");
            loadCave("cave_tile_wall");
            loadCave("cave_ninja_statue");
            loadSpirit("spirit_bg_sky");
            loadSpirit("spirit_bg_mid");
            loadSpirit("spirit_autotile_stream");
            loadSpirit("spirit_autotile_crystal");
            loadSpirit("spirit_edge_decors");
            loadSpirit("spirit_abandoned_shrine");
            loadSpirit("spirit_ancient_gate");
            loadSpirit("spirit_crystal_cluster");
            loadSpirit("spirit_crystal_prism");
            loadSpirit("spirit_ritual_altar");
            loadSpirit("spirit_ritual_altar_ready");
            loadSpirit("spirit_ritual_altar_done");
            loadSpirit("spirit_sacred_tree");
            loadSpirit("spirit_seal_pillar");
            loadSpirit("spirit_seal_pillar_lit");
            loadSpirit("spirit_stone_lantern");
            loadSpirit("spirit_wood_bridge");
            loadSpirit("spirit_waterfall_main");
            loadSpirit("spirit_waterfall_sheet");
            loadSpirit("spirit_bg_crystal_cave");
            loadSpirit("spirit_water_surface");
            loadSpirit("mist_cloud_tex");
            // 3.5B6C Fix2: organic macro rock, HD platforms, edge trims, water shorelines & waterfall splash
            loadSpirit("spirit_core_macro");
            loadSpirit("spirit_crystal_core_macro");
            loadSpirit("spirit_plat_stream_rock");
            loadSpirit("spirit_plat_sacred_root");
            loadSpirit("spirit_plat_crystal");
            loadSpirit("spirit_plat_stone_ruin");
            loadSpirit("spirit_plat_float_stone");
            loadSpirit("spirit_edge_top");
            loadSpirit("spirit_crystal_edge_ceil");
            loadSpirit("spirit_edge_wall_l");
            loadSpirit("spirit_edge_wall_r");
            loadSpirit("spirit_water_bank_l");
            loadSpirit("spirit_water_bank_r");
            loadSpirit("spirit_water_pebbles");
            loadSpirit("spirit_waterfall_splash");
            loadMist("mist_support_wood");
            loadMist("mist_support_root");
        } else if (mapId == 108) {
            loadNpc("npc_kaito");
            loadMist("mist_edge_top");
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadCave("cave_chest_rare_closed");
            loadCave("cave_chest_rare_open");
            loadCave("cave_ninja_statue");
            loadRuins("bg_ruins_sky");
            loadRuins("bg_ruins_mid");
            loadRuins("bg_ruins_underground");
            loadRuins("bg_ruins_zone_street");
            loadRuins("bg_ruins_zone_garden");
            loadRuins("bg_ruins_zone_tower");
            loadRuins("bg_ruins_zone_hall");
            loadRuins("ruins_lever_locked");
            loadRuins("ruins_lever_ready");
            loadRuins("ruins_lever_active");
            loadRuins("ruins_portal_105");
            loadRuins("ruins_portal_107");
            loadRuins("ruins_portal_109_seal");
            loadRuins("ruins_shrine_idle");
            loadRuins("ruins_shrine_active");
            loadRuins("ruins_discovery_marker");
            loadRuins("ruins_shortcut_closed");
            loadRuins("ruins_shortcut_open");
            loadRuins("ruins_broken_swords");
            loadRuins("ruins_earth_fill");
            loadRuins("ruins_plat_stone");
            loadRuins("ruins_roof_tile");
            loadRuins("ruins_plat_wood");
            loadRuins("ruins_elevator_car");
            loadRuins("ruins_machiya_facade");
            loadRuins("ruins_statue_faceless");
            loadRuins("ruins_statue_glow");
            loadRuins("ruins_pillar_banner");
            loadRuins("ruins_sealed_portal_109");
            loadRuins("ruins_crumble_slab");
            loadRuins("ruins_dart_trap");
            loadRuins("ruins_gate_fortress");
            loadRuins("ruins_clockwork_gear");
            loadRuins("ruins_fake_wall");
            loadMist("mist_support_wood");
            loadMist("mist_support_root");
        } else if (mapId == 109) {
            loadMist("mist_edge_top");
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadCave("cave_chest_rare_closed");
            loadCave("cave_chest_rare_open");
            loadTemple("bg_temple_sky");
            loadTemple("bg_temple_zone_a_torii");
            loadTemple("bg_temple_zone_b_courtyard");
            loadTemple("bg_temple_zone_c_corridor");
            loadTemple("bg_temple_zone_d_belltower");
            loadTemple("bg_temple_zone_e_crypt");
            loadTemple("bg_temple_zone_f_hall");
            loadTemple("bg_temple_zone_g_arena");
            loadTemple("temple_lantern_off");
            loadTemple("temple_lantern_on");
            loadTemple("temple_bell_frame");
            loadTemple("temple_rune_disc_off");
            loadTemple("temple_rune_disc_on");
            loadTemple("temple_boss_gate_closed");
            loadTemple("temple_boss_gate_open");
            loadTemple("temple_pedestal_poison");
            loadTemple("temple_pedestal_spirit");
            loadTemple("temple_pedestal_blood");
            loadTemple("temple_portal_110_locked");
            loadTemple("temple_portal_111_locked");
            loadTemple("temple_shrine_idle");
            loadTemple("temple_shrine_active");
            loadTemple("temple_shoji_wall");
            loadTemple("temple_plat_stone");
            loadTemple("temple_plat_wood");
            loadTemple("temple_torii");
            loadTemple("temple_elevator_car");
            loadTemple("temple_fake_wall");
            loadTemple("temple_portal_108");
            loadTemple("temple_portal_111_open");
            loadTemple("temple_earth_fill");
            loadTemple("temple_pedestal_empty");
            loadSecretCave("cave_hidden_lantern_off");
            loadSecretCave("cave_hidden_lantern_on");
            loadSecretCave("cave_stone_door_closed");
            loadSecretCave("cave_stone_door_open");
            loadMist("mist_support_wood");
            loadMist("mist_support_root");
        } else if (mapId == 110) {
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadSpirit("spirit_waterfall_sheet");
            loadWorld("chest_normal_closed");
            loadWorld("chest_normal_open");
            loadSecretCave("bg_cave_far");
            loadSecretCave("bg_cave_zone_a_entrance");
            loadSecretCave("bg_cave_zone_b_quartz_well");
            loadSecretCave("bg_cave_zone_c_mirror_lake");
            loadSecretCave("bg_cave_zone_d_blood_vault");
            loadSecretCave("cave_earth_fill");
            loadSecretCave("cave_plat_stone");
            loadSecretCave("cave_plat_crystal");
            loadSecretCave("cave_elevator_car");
            loadSecretCave("cave_shrine_idle");
            loadSecretCave("cave_shrine_active");
            loadSecretCave("cave_hidden_lantern_off");
            loadSecretCave("cave_hidden_lantern_on");
            loadSecretCave("cave_mirror_pedestal_off");
            loadSecretCave("cave_mirror_pedestal_on");
            loadSecretCave("cave_stone_door_closed");
            loadSecretCave("cave_stone_door_open");
            loadSecretCave("cave_vault_chains_locked");
            loadSecretCave("cave_blood_chest_locked");
            loadSecretCave("cave_blood_chest_closed");
            loadSecretCave("cave_blood_chest_open");
            loadSecretCave("cave_shortcut_lever_off");
            loadSecretCave("cave_shortcut_lever_on");
            loadSecretCave("cave_clue_tablet");
            loadSecretCave("cave_floor_lip");
        } else if (mapId == 111) {
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadTemple("temple_earth_fill");
            loadTemple("temple_portal_111_open");
            loadMountain("bg_mountain_zone_a_foothill");
            loadMountain("bg_mountain_zone_b_pine_cliff");
            loadMountain("bg_mountain_zone_c_bridge");
            loadMountain("bg_mountain_zone_d_snow_hermitage");
            loadMountain("bg_mountain_zone_e_blood_peak");
            loadMountain("mountain_floor_lip");
            loadMountain("mountain_bridge_deck");
            loadMountain("mountain_bridge_back_rope");
            loadMountain("mountain_bridge_post");
            loadMountain("mountain_plat_stone");
            loadMountain("mountain_plat_wood");
            loadMountain("mountain_plat_rescue");
            loadMountain("mountain_snow_particle");
            loadMountain("mountain_shelter_rock");
            loadMountain("mountain_flag_calm");
            loadMountain("mountain_flag_blow");
            loadMountain("mountain_torii_broken");
            loadMountain("mountain_shrine_idle");
            loadMountain("mountain_shrine_active");
            loadMountain("mountain_winch_locked");
            loadMountain("mountain_winch_active");
            loadMountain("mountain_portal_112_locked");
            loadMountain("mountain_portal_112_open");
            loadMountain("mountain_chest_closed");
            loadMountain("mountain_chest_open");
        } else if (mapId == 112) {
            loadMist("mist_edge_wall_l");
            loadMist("mist_edge_wall_r");
            loadTemple("temple_earth_fill");
            loadDomain("bg_domain_zone_a_broken_gate");
            loadDomain("bg_domain_zone_b_claw_path");
            loadDomain("bg_domain_zone_c_crescent_shrine");
            loadDomain("bg_domain_zone_d_blood_altar");
            loadDomain("domain_earth_fill");
            loadDomain("domain_floor_lip");
            loadDomain("domain_floor_lip_b");
            loadDomain("domain_floor_lip_c");
            loadDomain("domain_plat_stone");
            loadDomain("domain_plat_stone_b");
            loadDomain("domain_shrine_idle");
            loadDomain("domain_shrine_active");
            loadDomain("domain_pillar_intact");
            loadDomain("domain_pillar_cracked");
            loadDomain("domain_arena_gate");
            loadDomain("domain_chest_closed");
            loadDomain("domain_chest_open");
            loadDomain("domain_portal_111_return");
        }
    }

    public Bitmap getWorldBitmap(String key) {
        return mapBitmaps.get(key);
    }

    public Bitmap getNpcStrip(String npcKey) {
        Bitmap b = npcSprites.get(npcKey);
        if (b == null && appCtx != null && npcKey != null && npcKey.startsWith("npc_")) {
            loadNpc(npcKey);
            b = npcSprites.get(npcKey);
        }
        return b;
    }

    public Bitmap getNpcPortrait(String npcKey) {
        Bitmap b = npcPortraits.get(npcKey);
        if (b == null && appCtx != null && npcKey != null && npcKey.startsWith("npc_")) {
            loadNpc(npcKey);
            b = npcPortraits.get(npcKey);
        }
        return b;
    }

    public Bitmap getWorldMapScroll() {
        if (worldMapScroll == null && appCtx != null) {
            worldMapScroll = decode(WORLD_BASE + "world_map_scroll.png");
        }
        return worldMapScroll;
    }

    private void loadWorld(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(WORLD_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadCave(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(CAVE_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadMist(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(MIST_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadSpirit(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(SPIRIT_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private static final String TEMPLE_BASE = "expansion/huyet_nguyet/sprites/temple/";
    private static final String SECRET_CAVE_BASE = "expansion/huyet_nguyet/sprites/secret_cave/";
    private static final String MOUNTAIN_BASE    = "expansion/huyet_nguyet/sprites/mountain/";
    private static final String DOMAIN_BASE      = "expansion/huyet_nguyet/sprites/domain/";

    private void loadRuins(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(RUINS_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadTemple(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(TEMPLE_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadSecretCave(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(SECRET_CAVE_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadMountain(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(MOUNTAIN_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    private void loadDomain(String key) {
        if (!mapBitmaps.containsKey(key)) {
            Bitmap b = decode(DOMAIN_BASE + key + ".png");
            if (b != null) mapBitmaps.put(key, b);
        }
    }

    public void unloadDomainAssets() {
        String[] keys = {
            "bg_domain_zone_a_broken_gate", "bg_domain_zone_b_claw_path",
            "bg_domain_zone_c_crescent_shrine", "bg_domain_zone_d_blood_altar",
            "domain_earth_fill", "domain_floor_lip", "domain_floor_lip_b", "domain_floor_lip_c",
            "domain_plat_stone", "domain_plat_stone_b",
            "domain_shrine_idle", "domain_shrine_active",
            "domain_pillar_intact", "domain_pillar_cracked",
            "domain_arena_gate", "domain_chest_closed",
            "domain_chest_open", "domain_portal_111_return"
        };
        for (String k : keys) {
            Bitmap b = mapBitmaps.remove(k);
            if (b != null && !b.isRecycled()) b.recycle();
        }
    }

    private void loadNpc(String key) {
        if (!npcSprites.containsKey(key)) {
            Bitmap s = decode(NPC_BASE + key + ".png");
            if (s != null) npcSprites.put(key, s);
        }
        if (!npcPortraits.containsKey(key)) {
            Bitmap p = decode(NPC_BASE + key + "_portrait.png");
            if (p != null) npcPortraits.put(key, p);
        }
    }

    private Bitmap decode(String path) {
        try (InputStream in = appCtx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    public void releaseMapOnly() {
        for (Bitmap b : mapBitmaps.values()) recycle(b);
        mapBitmaps.clear();
        loadedMapId = -1;
    }

    public void releaseAll() {
        releaseMapOnly();
        for (Bitmap b : npcSprites.values()) recycle(b);
        npcSprites.clear();
        for (Bitmap b : npcPortraits.values()) recycle(b);
        npcPortraits.clear();
        recycle(worldMapScroll);
        worldMapScroll = null;
    }

    private static void recycle(Bitmap b) {
        if (b != null && !b.isRecycled()) b.recycle();
    }
}
