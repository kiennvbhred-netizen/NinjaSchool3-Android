package local.ns3.expansion;

/**
 * 4.0K2 Audio Asset Catalog mapping every Original Map (0..22), Huyet Nguyet Map (100..112),
 * Sword Trial Arena (201..204), Boss, 6 Swords, 4 Skills + Lv5, and UI events to real OGG assets.
 */
public final class Audio40K2Catalog {
    public static final String ROOT = "expansion/audio40k2/";

    // BGM paths
    public static final String BGM_TITLE          = ROOT + "bgm/bgm_01_title_opening.ogg";
    public static final String BGM_VILLAGE        = ROOT + "bgm/bgm_02_lang_phong_nguyet.ogg";
    public static final String BGM_GATE           = ROOT + "bgm/bgm_03_cong_huyet_nguyet.ogg";
    public static final String BGM_BLOOD_FOREST   = ROOT + "bgm/bgm_04_rung_la_mau.ogg";
    public static final String BGM_SPIDER_CAVE    = ROOT + "bgm/bgm_05_hang_nhen_quy.ogg";
    public static final String BGM_MIST_STREAM    = ROOT + "bgm/bgm_06_suong_suoi_linh_hon.ogg";
    public static final String BGM_SHRINE_RUINS   = ROOT + "bgm/bgm_07_phe_tich_den_phong_an.ogg";
    public static final String BGM_SNOW_MOUNTAIN  = ROOT + "bgm/bgm_08_nui_tuyet_huyet_nguyet.ogg";
    public static final String BGM_COMBAT_ARENA   = ROOT + "bgm/bgm_09_combat_arena.ogg";
    public static final String BGM_BOSS_MUMUTARO  = ROOT + "bgm/bgm_10_boss_mumutaro.ogg";
    public static final String BGM_BOSS_JOROGUMO  = ROOT + "bgm/bgm_11_boss_jorogumo_guardian.ogg";
    public static final String BGM_BOSS_HAKURO    = ROOT + "bgm/bgm_12_boss_soi_than_hakuro.ogg";
    public static final String BGM_PHASE_CLIMAX   = ROOT + "bgm/bgm_13_boss_phase_climax_layer.ogg";
    public static final String BGM_VICTORY        = ROOT + "bgm/bgm_14_victory_defeat_revive.ogg";
    public static final String BGM_POSTGAME_DAWN  = ROOT + "bgm/bgm_15_postgame_tan_uoc_bach_lang.ogg";
    public static final String BGM_DEFEAT         = ROOT + "bgm/bgm_16_defeat_requiem.ogg";

    // Ambience loops
    public static final String AMB_FOREST   = ROOT + "ambience/amb_wind_forest.ogg";
    public static final String AMB_VILLAGE  = ROOT + "ambience/amb_village_peace.ogg";
    public static final String AMB_CAVE     = ROOT + "ambience/amb_cave_drip.ogg";
    public static final String AMB_STREAM   = ROOT + "ambience/amb_stream_waterfall.ogg";
    public static final String AMB_SHRINE   = ROOT + "ambience/amb_shrine_bell.ogg";
    public static final String AMB_BLIZZARD = ROOT + "ambience/amb_blizzard_eclipse.ogg";

    private Audio40K2Catalog() {}

    public static String bgmForExpansionMap(int mapId, boolean postGameDawnUnlocked) {
        switch (mapId) {
            case 100: return BGM_BLOOD_FOREST; // Fallback map 100
            case 101: return postGameDawnUnlocked ? BGM_POSTGAME_DAWN : BGM_GATE;
            case 102: return postGameDawnUnlocked ? BGM_POSTGAME_DAWN : BGM_VILLAGE;
            case 103: return BGM_BLOOD_FOREST;
            case 104:
            case 105: return BGM_SPIDER_CAVE;
            case 106:
            case 107: return BGM_MIST_STREAM;
            case 108:
            case 109:
            case 110: return BGM_SHRINE_RUINS;
            case 111: return BGM_SNOW_MOUNTAIN;
            case 112: return BGM_BOSS_HAKURO;
            case 201:
            case 202:
            case 203:
            case 204: return BGM_COMBAT_ARENA;
            default:  return BGM_GATE;
        }
    }

    public static String ambienceForExpansionMap(int mapId) {
        switch (mapId) {
            case 100:
            case 101:
            case 103: return AMB_FOREST;
            case 102: return AMB_VILLAGE;
            case 104:
            case 105:
            case 110: return AMB_CAVE;
            case 106:
            case 107: return AMB_STREAM;
            case 108:
            case 109: return AMB_SHRINE;
            case 111:
            case 112:
            case 201:
            case 202:
            case 203:
            case 204: return AMB_BLIZZARD;
            default:  return AMB_FOREST;
        }
    }

    /** Maps real Original NS3 scene/MIDI request to HD BGM when HD mode is enabled (Classic keeps MIDI). */
    public static String bgmForOriginalSceneHd(String midiPath, int sceneId) {
        if (midiPath != null) {
            if (midiPath.endsWith("0.mid")) return BGM_TITLE;
            if (midiPath.endsWith("1.mid")) return BGM_VILLAGE;
            if (midiPath.endsWith("2.mid")) return BGM_COMBAT_ARENA;
            if (midiPath.endsWith("3.mid")) return BGM_COMBAT_ARENA;
        }
        if (sceneId <= 0) return BGM_TITLE;
        if (sceneId == 1 || sceneId == 2 || sceneId == 14) return BGM_VILLAGE;
        // Scene codes include menus and QTE digits. They cannot identify the boss.
        return BGM_GATE;
    }

    public static String originalTrack(String normal, boolean mumutaro) {
        return mumutaro ? BGM_BOSS_MUMUTARO : (normal == null ? BGM_GATE : normal);
    }

    public static String bgmForBossId(int bossId) {
        if (bossId == 9 || bossId == 105 || bossId == 28 || bossId == 109) return BGM_BOSS_JOROGUMO;
        if (bossId == 36 || bossId == 112 || bossId == 1101) return BGM_BOSS_HAKURO;
        if (bossId >= 201 && bossId <= 204) return BGM_COMBAT_ARENA;
        return BGM_COMBAT_ARENA;
    }

    public static String sfxForSword(int swordId, boolean isHit) {
        String suf = isHit ? "_hit.ogg" : "_swing.ogg";
        switch (swordId) {
            case 1: return ROOT + "sfx/sfx_sword_wind" + suf;
            case 2: return ROOT + "sfx/sfx_sword_ice" + suf;
            case 3: return ROOT + "sfx/sfx_sword_fire" + suf;
            case 4: return ROOT + "sfx/sfx_sword_thunder" + suf;
            case 5: return ROOT + "sfx/sfx_sword_bloodmoon" + suf;
            default: return ROOT + "sfx/sfx_sword_katana" + suf;
        }
    }

    public static String sfxForSkill(int slot, boolean isLv5Proc) {
        switch (slot) {
            case 0: return ROOT + (isLv5Proc ? "sfx/sfx_skill1_lv5_chain.ogg" : "sfx/sfx_skill1_loi_dinh.ogg");
            case 1: return ROOT + (isLv5Proc ? "sfx/sfx_skill3_lv5_lava.ogg" : "sfx/sfx_skill3_hoa_long.ogg");
            case 2: return ROOT + (isLv5Proc ? "sfx/sfx_skill7_lv5_echo.ogg" : "sfx/sfx_skill7_phan_than.ogg");
            case 3: return ROOT + (isLv5Proc ? "sfx/sfx_skill9_lv5_drain.ogg" : "sfx/sfx_skill9_huyet_nguyet.ogg");
            default: return ROOT + "sfx/sfx_skill1_loi_dinh.ogg";
        }
    }
}
