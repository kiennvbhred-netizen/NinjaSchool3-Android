package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;

/**
 * Dedicated full-screen "Thư viện HD" (Art Gallery Mode — v0.7 Dot 3.5B4A):
 * 3 Modes:
 * - "Sprite": Inspect all remastered monsters, NPC Lão Mộc Sư (+ Portrait), Boss P1/P2/P3.
 * - "Xem bản đồ": Full 5-zone Blood Forest HD viewer with touch-drag, Hide UI, NV toggle, Boss phases.
 * - "Hiệu ứng" (NEW 3.5B4A): Hero Combat VFX preview (Combo 3 hits + Aerial, 4 Active Skills,
 *   Awakening, Dash/Double-Jump, Perfect Dodge, Hit/Crit/Kill sparks) with Play/Pause/Replay,
 *   0.25x/0.5x/1x speed, frame stepping, Hero sample toggle, map backdrop, quality tier,
 *   left/right flip, and Hide UI — 100% isolated from real gameplay/save state.
 *
 * Preserves ALL Codex B1/B2/B3A/B3B fixes.
 */
public final class ArtGalleryOverlay {
    public boolean open = false;

    private static final int MODE_SPRITE         = 0;
    private static final int MODE_MAP            = 1;
    private static final int MODE_VFX            = 2;
    private static final int MODE_MONSTER_COMBAT = 3;

    // 3.5B6C Fix3: "Quái & Kỹ năng" Inspector Catalog (100% isolated from gameplay/save)
    private static final String[] MC_KEYS = {
        "mist_wraith", "mist_fox", "moss_golem", "elite_mist_mask",
        "water_spirit", "spirit_fish", "crystal_guard", "elite_water_warden",
        "guardian_spider", "boss_spider_queen_p1",
        "exile_ninja", "ruin_archer", "stone_sentinel", "clockwork_puppet", "elite_traitor_ninja",
        "shrine_fox", "cursed_miko", "guardian_statue", "seal_puppet", "elite_oni_samurai",
        "boss_ancient_guardian_p1", "boss_ancient_guardian_p2", "boss_ancient_guardian_p3",
        "quartz_bat", "stone_shell", "elite_vault_warden",
        "blood_hawk", "mountain_wolf", "exile_monk", "elite_blizzard_swordsman",
        "boss_wolf_god_p1", "boss_wolf_god_p2", "boss_wolf_god_p3"
    };
    private static final String[] MC_NAMES = {
        "Oán Linh Sương", "Hồ Ly Sương", "Người Đá Rêu", "Quỷ Diện Sương",
        "Linh Nước", "Cá Linh Khí", "Hộ Vệ Pha Lê", "Thủy Vệ Cổ",
        "Nhện Hộ Vệ", "Nhện Chúa",
        "Ninja Lưu Vong", "Cung Thủ Tàn Tích", "Tượng Đá Thức Tỉnh", "Nhẫn Giả Cơ Quan", "Ninja Phản Bội",
        "Hồ Ly Đền Thờ", "Miko Bị Nguyền", "Tượng Hộ Pháp", "Rối Phong Ấn", "Võ Sĩ Quỷ Giáp",
        "Hộ Vệ Cổ Đại P1", "Hộ Vệ Cổ Đại P2", "Hộ Vệ Cổ Đại P3",
        "Dơi Thạch Anh", "Giáp Đá Hang Sâu", "Thủ Vệ Huyết Nguyệt",
        "Ưng Huyết Cốc", "Sói Núi Tuyết", "Tăng Nhân Lưu Đày", "Kiếm Sĩ Tuyết Phong",
        "Sói Thần P1 (Xiềng Xích)", "Sói Thần P2 (Đứt Xích)", "Sói Thần P3 (Nguyệt Thực)"
    };
    private static final String[] MC_MAPS = {
        "Map 106", "Map 106", "Map 106", "Map 106",
        "Map 107", "Map 107", "Map 107", "Map 107",
        "Map 104", "Map 105",
        "Map 108", "Map 108", "Map 108", "Map 108", "Map 108",
        "Map 109", "Map 109", "Map 109", "Map 109", "Map 109",
        "Map 109", "Map 109", "Map 109",
        "Map 110", "Map 110", "Map 110",
        "Map 111", "Map 111", "Map 111", "Map 111",
        "Map 112", "Map 112", "Map 112"
    };
    private static final String[] MC_ROLES = {
        "Thường", "Thường", "Thường", "Tinh anh",
        "Thường", "Thường", "Thường", "Tinh anh",
        "Thường", "Boss",
        "Thường", "Thường", "Thường", "Thường", "Tinh anh",
        "Thường", "Thường", "Thường", "Thường", "Tinh anh",
        "Boss", "Boss", "Boss",
        "Thường", "Thường", "Tinh anh",
        "Thường", "Thường", "Thường", "Tinh anh",
        "Boss", "Boss", "Boss"
    };
    private static final String[][] MC_SKILL_NAMES = {
        { "Sương Ảnh Trảo", "U Linh Xuyên Sương" },
        { "Hồ Ly Vồ Mồi", "Sương Ảnh Phân Thân", "Lách Sương" },
        { "Trọng Quyền", "Địa Chấn", "Suy Yếu (Lõi)" },
        { "Tam Liên 1", "Tam Liên 2", "Tam Liên 3", "Sương Ảnh Bộ", "Nguyệt Ảnh Kiếm", "Phản Công Sương" },
        { "Thủy Cầu", "Thủy Tiễn", "Thủy Độn" },
        { "Vượt Thác", "Phong Thủy Xuyên" },
        { "Tinh Thể Xuyên", "Pha Lê Phòng Hộ", "Địa Tinh Trồi" },
        { "Thủy Thương", "Hoành Thủy Trảm", "Thủy Trụ", "Triều Dâng", "Thủy Giáp" },
        { "Trọng Đập", "Phòng Thủ" },
        { "Phóng Tơ", "Phun Độc", "Lao Trần", "Tất Sát Tơ" },
        { "Liên Trảm 1", "Liên Trảm 2", "Đột Kích", "Phi Tiêu", "Né Lùi" },
        { "Bắn Tên", "Mưa Tên", "Né Lùi" },
        { "Trọng Chém", "Giậm Đất", "Phòng Thủ" },
        { "Xoay Đao", "Húc Ngang", "Kim Độc" },
        { "Song Kiếm", "Ảnh Bộ", "Tán Xạ", "Phân Thân", "Phản Kiếm", "Xuyên Ảnh" },
        { "Linh Trảo", "Lao Đánh", "Hồ Hỏa", "Né Lùi" },
        { "Phóng Bùa", "Linh Hỏa Đuổi", "Vòng Trói", "Dịch Chuyển" },
        { "Đập Búa", "Chấn Động", "Giáp Đá", "Húc Mạnh" },
        { "Song Đao", "Xoay Chém", "Dây Trói", "Nổ Linh Khí" },
        { "Tam Liên", "Rút Kiếm", "Tàn Ảnh", "Kiếm Khí", "Phản Kiếm", "Xuyên Tâm" },
        { "Quét Đại Đao", "Đập Đá", "Lao Thần Lực", "Hộ Thể Kim Giáp" },
        { "Liên Trảm 3 Nhịp", "Vòng Chú Phong Ấn", "Xích Linh Khí", "Lao Thần Lực" },
        { "Phá Địa Chấn", "Thiên Phạt Huyết Nguyệt", "Đại Trận Phong Ma", "Liên Trảm 3 Nhịp" },
        { "Lao Xuyên", "Sóng Âm", "Mảnh Thạch Anh" },
        { "Thu Mai Giáp Đá", "Lăn Húc", "Giậm Đất Nứt Hang" },
        { "Song Trảm", "Lao Xiên", "Xích Huyết Kéo", "Vòng Nổ Huyết Nguyệt" },
        { "Lao Móng Huyết", "Phi Vũ Sát", "Lượn Cánh Chém" },
        { "Vồ Tuyết", "Cắn Xé", "Nhảy Lùi Lách" },
        { "Thiền Giáp Thủ", "Quét Trượng", "Chấn Địa Nứt Tuyết" },
        { "Băng Cư Hợp", "Song Trảm Băng", "Phản Kiếm Tuyết", "Kiếm Khí Bão Tuyết" },
        { "Cắn Ngoạm", "Trảo Kép", "Vồ Trăng", "Quét Xích" },
        { "Lao Xé Gió", "Nanh Nguyệt", "Tru Chấn Địa", "Trảo Kép" },
        { "Ảnh Lang", "Liệt Địa", "Thiên Thực", "Tru Chấn Địa" }
    };
    private static final String[][] MC_SKILL_CLIPS = {
        { "claw_slash", "mist_dash" },
        { "pounce", "shadow_clone", "dodge" },
        { "rock_punch", "ground_slam", "weakened" },
        { "slash_1", "slash_2", "slash_3", "blink_in", "mist_blade", "dodge" },
        { "water_orb", "water_burst", "evade" },
        { "leap", "diving_attack" },
        { "shard_volley", "crystal_guard", "crystal_break" },
        { "spear_thrust", "spear_sweep", "summon_pillar", "tidal_wave", "water_guard" },
        { "drop_attack", "guard" },
        { "web_cast", "poison_spit", "drop_attack", "ultimate_release" },
        { "slash_combo", "slash_combo_2", "dash_thrust", "shuriken_throw", "dodge" },
        { "bow_shot", "arrow_rain", "dodge" },
        { "heavy_cleave", "ground_stomp", "guard" },
        { "spin_blades", "blade_charge", "poison_needles" },
        { "dual_slash_1", "shadow_step", "fan_shuriken", "clone_summon", "counter_guard", "pierce_dash" },
        { "attack_claw", "attack_dash", "attack_fire", "dodge" },
        { "attack_talisman", "attack_homing", "attack_bind", "dodge" },
        { "attack_hammer", "attack_quake", "guard", "attack_charge" },
        { "attack_twin", "attack_whirl", "attack_cord", "attack_burst" },
        { "triple_1", "attack_iai", "afterimage", "sword_wave", "guard", "pierce_heart" },
        { "sweep", "smash", "charge", "guard" },
        { "triple_1", "rune_array", "chains", "charge" },
        { "earth_split", "ult_blood_punish", "ult_grand_seal", "triple_1" },
        { "attack_dive", "attack_sonic", "attack_scatter" },
        { "guard_curl", "attack_ram", "attack_slam" },
        { "attack_double_1", "attack_lunge", "attack_chain", "attack_ring_slam" },
        { "attack_dive", "attack_feather", "attack_swoop" },
        { "attack_pounce", "attack_bite", "dodge" },
        { "guard", "attack_sweep", "attack_slam" },
        { "attack_iai", "attack_double_1", "counter", "attack_gale" },
        { "attack_bite", "attack_claw", "attack_pounce", "attack_chain" },
        { "attack_dash", "attack_fang", "attack_howl", "attack_claw" },
        { "attack_clone", "attack_fissure", "attack_eclipse", "attack_howl" }
    };
    private static final int[][] MC_SKILL_VFX = {
        { NativeExpansion.VFX_MIST_CLAW, NativeExpansion.VFX_MIST_BLINK },
        { NativeExpansion.VFX_FOX_POUNCE, NativeExpansion.VFX_MIST_CLONE, NativeExpansion.VFX_MIST_BLINK },
        { NativeExpansion.VFX_GROUND_SLAM, NativeExpansion.VFX_EARTH_CRACK, NativeExpansion.VFX_WEAK_CORE },
        { NativeExpansion.VFX_MIST_COMBO, NativeExpansion.VFX_MIST_COMBO, NativeExpansion.VFX_MIST_COMBO,
          NativeExpansion.VFX_MIST_BLINK, NativeExpansion.VFX_MIST_CLAW, NativeExpansion.VFX_MIST_COMBO },
        { NativeExpansion.VFX_WATER_SPLASH, NativeExpansion.VFX_WATER_SWEEP, NativeExpansion.VFX_WATER_SPLASH },
        { NativeExpansion.VFX_WATER_SPLASH, NativeExpansion.VFX_WATER_SWEEP },
        { NativeExpansion.VFX_CRYSTAL_BEAM, NativeExpansion.VFX_CRYSTAL_SHIELD, NativeExpansion.VFX_CRYSTAL_SPIKE },
        { NativeExpansion.VFX_WATER_SWEEP, NativeExpansion.VFX_WATER_SWEEP, NativeExpansion.VFX_WATER_PILLAR,
          NativeExpansion.VFX_WATER_SWEEP, NativeExpansion.VFX_WATER_ARMOR },
        { NativeExpansion.VFX_GROUND_SLAM, NativeExpansion.VFX_EARTH_CRACK },
        { NativeExpansion.VFX_QUEEN_WEB_BIND, NativeExpansion.VFX_QUEEN_POISON_CLOUD,
          NativeExpansion.VFX_QUEEN_DROP_WARN, NativeExpansion.VFX_QUEEN_ULT_WEB },
        { NativeExpansion.VFX_EXILE_SLASH, NativeExpansion.VFX_EXILE_SLASH, NativeExpansion.VFX_EXILE_SLASH, NativeExpansion.VFX_NINJA_SLASH, NativeExpansion.VFX_NINJA_SMOKE },
        { 0, NativeExpansion.VFX_ARROW_RAIN, NativeExpansion.VFX_NINJA_SMOKE },
        { NativeExpansion.VFX_STONE_CLEAVE, NativeExpansion.VFX_STONE_STOMP, NativeExpansion.VFX_STONE_AWAKEN },
        { NativeExpansion.VFX_PUPPET_SPIN, NativeExpansion.VFX_PUPPET_SPIN, NativeExpansion.VFX_PUPPET_STEAM },
        { NativeExpansion.VFX_TRAITOR_CROSS, NativeExpansion.VFX_TRAITOR_STEP, NativeExpansion.VFX_TRAITOR_CROSS,
          NativeExpansion.VFX_TRAITOR_CLONE, NativeExpansion.VFX_TRAITOR_PARRY, NativeExpansion.VFX_TRAITOR_LANCE },
        { NativeExpansion.VFX_FOX_CLAW, NativeExpansion.VFX_FOX_CLAW, NativeExpansion.VFX_FOX_FIRE, NativeExpansion.VFX_MIKO_BLINK },
        { NativeExpansion.VFX_MIKO_SEAL, NativeExpansion.VFX_FOX_FIRE, NativeExpansion.VFX_MIKO_SEAL, NativeExpansion.VFX_MIKO_BLINK },
        { NativeExpansion.VFX_STATUE_HAMMER, NativeExpansion.VFX_STATUE_HAMMER, NativeExpansion.VFX_STATUE_ARMOR, NativeExpansion.VFX_STATUE_HAMMER },
        { NativeExpansion.VFX_PUPPET_TWIN_SLASH, NativeExpansion.VFX_PUPPET_WHIRL_SLASH, NativeExpansion.VFX_PUPPET_CORD, NativeExpansion.VFX_PUPPET_BURST },
        { 0, NativeExpansion.VFX_ONI_IAI, NativeExpansion.VFX_ONI_IAI,
          0, NativeExpansion.VFX_ONI_PARRY, NativeExpansion.VFX_ONI_IAI },
        { 0, NativeExpansion.VFX_GUARDIAN_SLAM, NativeExpansion.VFX_GUARDIAN_SLASH, NativeExpansion.VFX_STATUE_ARMOR },
        { 0, NativeExpansion.VFX_GUARDIAN_SEAL_ARRAY, NativeExpansion.VFX_GUARDIAN_SEAL_ARRAY, NativeExpansion.VFX_GUARDIAN_SLASH },
        { NativeExpansion.VFX_GUARDIAN_SLAM, NativeExpansion.VFX_GUARDIAN_PILLAR, NativeExpansion.VFX_GUARDIAN_SEAL_ARRAY, 0 },
        { NativeExpansion.VFX_BAT_DIVE, NativeExpansion.VFX_BAT_SONIC, NativeExpansion.VFX_BAT_SCATTER },
        { NativeExpansion.VFX_SHELL_GUARD, NativeExpansion.VFX_SHELL_RAM, NativeExpansion.VFX_SHELL_SLAM },
        { NativeExpansion.VFX_WARDEN_SLASH, NativeExpansion.VFX_WARDEN_LUNGE, NativeExpansion.VFX_WARDEN_CHAIN_CAST, NativeExpansion.VFX_WARDEN_RING },
        { NativeExpansion.VFX_HAWK_DIVE, 0, NativeExpansion.VFX_HAWK_SWOOP },
        { NativeExpansion.VFX_MWOLF_POUNCE, NativeExpansion.VFX_MWOLF_BITE, NativeExpansion.VFX_MWOLF_POUNCE },
        { NativeExpansion.VFX_MONK_GUARD, NativeExpansion.VFX_MONK_SWEEP, NativeExpansion.VFX_MONK_SLAM },
        { NativeExpansion.VFX_BLIZZARD_IAI, NativeExpansion.VFX_BLIZZARD_IAI, NativeExpansion.VFX_BLIZZARD_PARRY, NativeExpansion.VFX_BLIZZARD_GALE },
        { NativeExpansion.VFX_WOLF_GOD_BITE, NativeExpansion.VFX_WOLF_GOD_CLAW, NativeExpansion.VFX_WOLF_GOD_POUNCE, NativeExpansion.VFX_WOLF_GOD_CHAIN },
        { NativeExpansion.VFX_WOLF_GOD_DASH, NativeExpansion.VFX_WOLF_GOD_FANG, NativeExpansion.VFX_WOLF_GOD_HOWL, NativeExpansion.VFX_WOLF_GOD_CLAW },
        { NativeExpansion.VFX_WOLF_GOD_CLONE, NativeExpansion.VFX_WOLF_GOD_FISSURE, NativeExpansion.VFX_WOLF_GOD_ECLIPSE, NativeExpansion.VFX_WOLF_GOD_HOWL }
    };
    private static final float[] MC_ZOOMS = { 1.0f, 1.5f, 2.2f };
    private static final String[] MC_BG_LABELS = { "Nền: Tối", "Nền: Sáng", "Nền: Map" };

    private static final String[] ENTITY_KEYS = {
        "wolf", "wisp", "shadow_ninja", "demon_spider",
        "spiderling", "venom_spider", "guardian_spider",
        "npc", "npc_genzo", "npc_tetsuya", "npc_akane", "npc_hayate", "npc_haru",
        "boss_blood_wolf_p1", "boss_blood_wolf_p2", "boss_blood_wolf_p3",
        "boss_spider_queen_p1", "boss_spider_queen_p2", "boss_spider_queen_p3",
        "mist_wraith", "mist_fox", "moss_golem", "elite_mist_mask",
        "water_spirit", "spirit_fish", "crystal_guard", "elite_water_warden",
        "exile_ninja", "ruin_archer", "stone_sentinel", "clockwork_puppet", "elite_traitor_ninja",
        "shrine_fox", "cursed_miko", "guardian_statue", "seal_puppet", "elite_oni_samurai",
        "boss_ancient_guardian_p1", "boss_ancient_guardian_p2", "boss_ancient_guardian_p3",
        "quartz_bat", "stone_shell", "elite_vault_warden",
        "blood_hawk", "mountain_wolf", "exile_monk", "elite_blizzard_swordsman",
        "boss_wolf_god_p1", "boss_wolf_god_p2", "boss_wolf_god_p3"
    };
    private static final String[] ENTITY_LABELS = {
        "Sói Hắc Ám", "Oán Linh", "Ninja Đêm", "Nhện Quỷ",
        "Nhện Tơ Nhỏ", "Nhện Độc Lục", "Nhện Hộ Vệ",
        "Lão Mộc Sư", "Genzo", "Tetsuya", "Akane", "Hayate", "Haru",
        "Sói Boss P1", "Sói Boss P2", "Sói Boss P3",
        "Nhện Chúa P1", "Nhện Chúa P2", "Nhện Chúa P3",
        "Oán Linh Sương", "Hồ Ly Sương", "Người Đá Rêu", "Quỷ Diện Sương",
        "Linh Nước", "Cá Linh Khí", "Hộ Vệ Pha Lê", "Thủy Vệ Cổ",
        "Ninja Lưu Vong", "Cung Thủ Tàn Tích", "Tượng Đá Thức Tỉnh", "Nhẫn Giả Cơ Quan", "Ninja Phản Bội",
        "Hồ Ly Đền Thờ", "Miko Bị Nguyền", "Tượng Hộ Pháp", "Rối Phong Ấn", "Võ Sĩ Quỷ Giáp",
        "Hộ Vệ Cổ Đại P1", "Hộ Vệ Cổ Đại P2", "Hộ Vệ Cổ Đại P3",
        "Dơi Thạch Anh", "Giáp Đá Hang Sâu", "Thủ Vệ Huyết Nguyệt",
        "Ưng Huyết Cốc", "Sói Núi Tuyết", "Tăng Nhân Lưu Đày", "Kiếm Sĩ Tuyết Phong",
        "Sói Thần P1 (Xiềng Xích)", "Sói Thần P2 (Đứt Xích)", "Sói Thần P3 (Nguyệt Thực)"
    };
    private static final int[] ENTITY_BOSS_PHASE = {
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        1, 2, 3,
        1, 2, 3,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
        1, 2, 3
    , 0, 0, 0, 0, 0, 0, 0, 1, 2, 3
    };
    private static final float[] BASE_SCALES = {
        0.33f, 0.25f, 0.285f, 0.275f,
        0.22f, 0.28f, 0.34f,
        0.28f, 0.30f, 0.30f, 0.30f, 0.30f, 0.30f,
        0.405f, 0.405f, 0.405f,
        0.43f, 0.43f, 0.43f,
        0.27f, 0.27f, 0.34f, 0.37f,
        0.26f, 0.23f, 0.31f, 0.38f,
        0.31f, 0.31f, 0.36f, 0.31f, 0.37f,
        0.30f, 0.32f, 0.38f, 0.32f, 0.40f,
        0.46f, 0.46f, 0.46f
    , 0.29f, 0.33f, 0.42f, 0.34f, 0.36f, 0.38f, 0.42f, 0.48f, 0.48f, 0.48f
    };
    private static final String[] ZONE_NAMES = {
        "Khu 1: Cổng Rừng", "Khu 2: Lãng Quên", "Khu 3: Suối Linh Hồn",
        "Khu 4: Phế Tích", "Khu 5: Lãnh Địa Boss"
    };
    private static final String[] ZONE_SHORT = { "K1", "K2", "K3", "K4", "K5" };
    private static final int[] ZONE_CAM_X = { 36, 900, 1820, 2660, 3560 };
    private static final String[] BOSS_STATE_LABELS = { "P1", "P2", "P3", "Hạ Boss" };
    private static final float[] ZOOMS = { 1.0f, 2.0f, 4.0f };

    private static final String[] VFX_LABELS = {
        // Page 0: Hero (0..7)
        "Hoành Trảm", "Nghịch Trảm", "Phá Sơn Trảm", "Không Trung",
        "[1] Lôi Đình", "[3] Hỏa Long", "[7] Phân Thân", "[9] Huyết Nguyệt",
        // Page 1: Hero (8..11) + Quái vật (12..15)
        "Thức Tỉnh 8s", "Dash & Nhảy", "Né Hoàn Hảo", "Trúng & Crit",
        "Sói Hắc Ám", "Oán Linh Độc", "Ninja Bóng", "Nhện Quỷ",
        // Page 2: Boss (16..20) + Thời tiết (21..22) + Tương tác địa hình (23)
        "Boss P1-2-3", "Chuyển Pha", "Bạo Phá Boss", "Boss Suy Yếu",
        "Boss Tử Trận", "Thời tiết K1-3", "Thời tiết K4-5", "Tương tác ĐH"
    };
    private static final float[] VFX_SPEEDS = { 0.25f, 0.5f, 1.0f };
    private static final String[] VFX_SPEED_LABELS = { "0.25x", "0.5x", "1x" };

    private int mode = MODE_SPRITE;
    private final RectF btnEntityPage = new RectF();
    private int entityPage = 0;
    private int entityIdx = 0;
    private int clipIdx = 0;
    private int zoomIdx = 1;
    private boolean paused = false;
    private boolean mapBg = false;
    private boolean hideUi = false;
    private boolean showPreviewActors = true;
    private int envShowcaseCamX = 36;
    private int envShowcaseCamY = 0;
    private float dragLastY = 0f;
    private int zoneIdx = 0;
    private int previewWorldMapId = 0; // 0 = Map 100 (5 zones), 101..107 = World Maps
    private static final int[] WORLD_MAP_IDS = { 101, 102, 103, 104, 105, 106, 107 };
    private static final int[] WORLD_MAP_WIDTHS = { 1440, 2200, 2640, 4800, 2000, 6000, 5200 };
    private static final int[] WORLD_MAP_HEIGHTS = { 240, 240, 240, 1200, 760, 1520, 1520 };
    private static final String[] WORLD_MAP_SHORT = { "M101", "M102", "M103", "M104", "M105", "M106", "M107" };
    private static final String[] WORLD_MAP_NAMES = {
        "101: Cổng Huyết Nguyệt", "102: Làng Phong Nguyệt", "103: Rừng Lá Máu",
        "104: Hang Nhện Quỷ", "105: Sào Huyệt Nhện Chúa",
        "106: Thung Lũng Sương", "107: Suối Linh Hồn"
    };
    private static final int[] M106_ZONE_X = { 100, 1300, 2400, 3550, 4800 };
    private static final int[] M106_ZONE_Y = { 800, 740, 1180, 340, 800 };
    private static final int[] M107_ZONE_X = { 100, 1750, 2050, 3150, 4250 };
    private static final int[] M107_ZONE_Y = { 800, 760, 1120, 420, 800 };
    private final RectF[] btnWorldMaps = {
        new RectF(), new RectF(), new RectF(), new RectF(), new RectF(), new RectF(), new RectF()
    };
    private int previewBossState = 0; // 0=P1, 1=P2, 2=P3, 3=Defeated
    private int curFrame = 0;
    private float frameTimer = 0f;
    private int lastGfxQuality = EnvironmentRenderer.QUALITY_MED;

    // VFX Showcase state (100% isolated from gameplay)
    private int vfxIdx = 0;
    private int vfxPage = 0; // 0 (items 0..7) or 1 (items 8..11)
    private int vfxSpeedIdx = 2; // 1.0x default
    private boolean vfxPaused = false;
    private boolean vfxFlipLeft = false;
    private float vfxProgress = 0f; // 0..1 looping cycle

    // Touch-drag camera panning state (Codex B3B: tracks real viewWidth)
    private boolean dragging = false;
    private float dragStartX = 0f;
    private int viewWidth = 427;
    private int dragStartCamX = 0;
    private int maxPanX = 3773;

    private final List<String> curClips = new ArrayList<>();
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint hdPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();

    // Cached button rects
    private final RectF btnClose = new RectF();
    private final RectF btnBg = new RectF();
    private final RectF btnQuickMap = new RectF();
    private final RectF btnVfxTab = new RectF();
    private final RectF btnMonsterTab = new RectF();

    // Monster Combat Inspector state (100% isolated from gameplay/save)
    private int mcIdx = 0;
    private int mcPage = 0;
    private int mcSkillIdx = 0;
    private int mcClipIdx = 0;
    private int mcSubMode = 0; // 0 = Kỹ năng + VFX, 1 = Hoạt ảnh
    private int mcSpeedIdx = 2; // 0.25x, 0.5x, 1x
    private int mcZoomIdx = 1;
    private int mcBgMode = 0; // 0 = Dark, 1 = Light, 2 = Map
    private boolean mcPaused = false;
    private boolean mcLoop = true;
    private boolean mcFlipLeft = false;
    private boolean mcShowHitbox = true;
    private boolean mcShowTelegraph = true;
    private boolean mcEliteChain = false;
    private float mcProgress = 0f;
    private final List<String> mcClips = new ArrayList<>();
    private final RectF[] btnMcMonsters = { new RectF(), new RectF(), new RectF(), new RectF(), new RectF() };
    private final RectF[] btnMcRight = { new RectF(), new RectF(), new RectF(), new RectF(), new RectF(), new RectF(), new RectF() };
    private final RectF btnMcPage = new RectF();
    private final RectF btnMcSubMode = new RectF();
    private final RectF btnMcLoop = new RectF();
    private final RectF btnMcSpeed = new RectF();
    private final RectF btnMcHitbox = new RectF();
    private final RectF btnMcTele = new RectF();
    private final RectF btnMcChain = new RectF();
    private final RectF btnHideUi = new RectF();
    private final RectF btnShowActors = new RectF();
    private final RectF btnGfx = new RectF();
    private final RectF btnPanLeft = new RectF();
    private final RectF btnPanRight = new RectF();
    private final RectF[] btnMapZones = { new RectF(), new RectF(), new RectF(), new RectF(), new RectF() };
    private final RectF[] btnBossStates = { new RectF(), new RectF(), new RectF(), new RectF() };
    private final RectF btnZonePrev = new RectF();
    private final RectF btnZoneNext = new RectF();
    private final RectF btnPlayPause = new RectF();
    private final RectF btnReplay = new RectF();
    private final RectF btnPrevFrame = new RectF();
    private final RectF btnNextFrame = new RectF();
    private final RectF btnFlip = new RectF();
    private final RectF[] btnZooms = { new RectF(), new RectF(), new RectF() };
    private final RectF[] btnEntities = new RectF[ENTITY_KEYS.length];
    private final RectF btnPage = new RectF();
    private final RectF[] btnClips = new RectF[10];

    public ArtGalleryOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
        hdPaint.setDither(true);
        for (int i = 0; i < btnEntities.length; i++) btnEntities[i] = new RectF();
        for (int i = 0; i < btnClips.length; i++) btnClips[i] = new RectF();
    }

    public void show(AnimationRegistry reg, int currentGfxQuality) {
        open = true;
        paused = false;
        vfxPaused = false;
        hideUi = false;
        dragging = false;
        lastGfxQuality = currentGfxQuality;
        refreshClips(reg);
    }

    public void close() {
        mode = MODE_SPRITE;
        hideUi = false;
        dragging = false;
        open = false;
    }

    public boolean isMapBackdrop() {
        return open && (mapBg || mode == MODE_MAP || (mode == MODE_MONSTER_COMBAT && mcBgMode == 2));
    }

    public boolean isEnvShowcase() {
        return open && mode == MODE_MAP;
    }

    public boolean isVfxShowcase() {
        return open && mode == MODE_VFX;
    }

    public boolean isShowPreviewActors() {
        return (mode == MODE_MAP || mode == MODE_VFX) && showPreviewActors;
    }

    public int getGfxQuality() {
        return lastGfxQuality;
    }

    public int getPreviewBossPhase() {
        if (mode != MODE_MAP) return 1;
        if (previewBossState == 1) return 2;
        if (previewBossState == 2) return 3;
        return 1;
    }

    public boolean isPreviewBossDead() {
        return mode == MODE_MAP && previewBossState == 3;
    }

    public int getPreviewWorldMapId() { return previewWorldMapId; }

    public int getZoneCameraX(int width) {
        viewWidth = width;
        int mapWidth = EnvironmentRenderer.WORLD_W;
        if (mode == MODE_MAP && previewWorldMapId >= 101 && previewWorldMapId <= 107) {
            mapWidth = WORLD_MAP_WIDTHS[previewWorldMapId - 101];
        }
        maxPanX = Math.max(0, mapWidth - width);
        envShowcaseCamX = Math.max(0, Math.min(maxPanX, envShowcaseCamX));
        if (mode == MODE_MAP) return envShowcaseCamX;
        return Math.max(0, Math.min(maxPanX, ZONE_CAM_X[Math.max(0, Math.min(ZONE_CAM_X.length - 1, zoneIdx))]));
    }

    public int getZoneCameraY(int height) {
        if (mode != MODE_MAP || previewWorldMapId < 104 || previewWorldMapId > 107) return 0;
        int mapH = WORLD_MAP_HEIGHTS[previewWorldMapId - 101];
        int maxPanY = Math.max(0, mapH - height);
        envShowcaseCamY = Math.max(0, Math.min(maxPanY, envShowcaseCamY));
        return envShowcaseCamY;
    }

    public int getZoneId(int width) {
        viewWidth = width;
        if (mode == MODE_MAP) {
            return EnvironmentAssets.zoneAtX(envShowcaseCamX + width / 2);
        }
        return zoneIdx + 1;
    }

    // All preview effects share this clock, independent of gameplay and the Android clock.
    private float previewDuration() {
        if (vfxIdx == 8) return 8f;
        if (vfxIdx == 18) return 2.02f;
        if (vfxIdx == 20) return 2.2f;
        if (vfxIdx == 7 || vfxIdx == 17) return 1.85f;
        return vfxIdx < 12 ? 1.05f : 1.15f;
    }

    private void stepPreview(int direction) {
        vfxPaused = true;
        int count = Math.round(previewDuration() * 60f);
        int tick = Math.round(vfxProgress * count);
        vfxProgress = Math.floorMod(tick + direction, count) / (float) count;
    }

    public void update(AnimationRegistry reg, float dt) {
        if (!open) return;
        if (mode == MODE_MAP) return; // Codex B3A: pause clip updates during map showcase
        if (mode == MODE_VFX) {
            if (!vfxPaused) {
                float cycleSec = previewDuration();
                vfxProgress += (dt * VFX_SPEEDS[vfxSpeedIdx]) / cycleSec;
                if (vfxProgress >= 1f) vfxProgress -= 1f;
            }
            return;
        }
        if (mode == MODE_MONSTER_COMBAT) {
            if (!mcPaused) {
                float cycleSec = 0.95f;
                if (reg != null) {
                    String mKey = MC_KEYS[mcIdx];
                    String cName = (mcSubMode == 0 && mcSkillIdx < MC_SKILL_CLIPS[mcIdx].length)
                            ? MC_SKILL_CLIPS[mcIdx][mcSkillIdx]
                            : ((mcClipIdx < mcClips.size()) ? mcClips.get(mcClipIdx) : "idle");
                    AnimationRegistry.AnimClip ac = reg.getClip(mKey, cName);
                    if (ac != null && ac.frameCount > 0 && ac.frameDuration > 0.01f) {
                        cycleSec = Math.max(0.32f, ac.frameCount * ac.frameDuration);
                    }
                }
                if (mcPhaseCount() == 3) cycleSec = 0.36f + 0.28f + 0.28f;
                if (mcPhaseCount() == 2) cycleSec = 0.80f;
                mcProgress += (dt * VFX_SPEEDS[mcSpeedIdx]) / cycleSec;
                if (mcProgress >= 1f) {
                    if (mcEliteChain && mcSubMode == 0) {
                        mcProgress -= 1f;
                        mcSkillIdx = (mcSkillIdx + 1) % MC_SKILL_NAMES[mcIdx].length;
                    } else if (mcLoop) {
                        mcProgress -= 1f;
                    } else {
                        mcProgress = 0.999f;
                        mcPaused = true;
                    }
                }
            }
            return;
        }
        if (paused) return;
        AnimationRegistry.AnimClip clip = currentClip(reg);
        if (clip == null || clip.frameCount <= 1) return;
        frameTimer += dt;
        if (frameTimer >= clip.frameDuration) {
            frameTimer -= clip.frameDuration;
            curFrame = (curFrame + 1) % clip.frameCount;
        }
    }

    public boolean onTouch(AnimationRegistry reg, float lx, float ly, boolean down, boolean up, int currentGfxQuality) {
        if (!open) return false;
        lastGfxQuality = currentGfxQuality;

        // 0. MONSTER & SKILL COMBAT INSPECTOR MODE (3.5B6C Fix3)
        if (mode == MODE_MONSTER_COMBAT) {
            if (!down) return true;
            if (hideUi) {
                if (btnHideUi.contains(lx, ly)) { hideUi = false; return true; }
                return true;
            }
            if (btnClose.contains(lx, ly)) { close(); return true; }
            if (btnMonsterTab.contains(lx, ly)) { mode = MODE_SPRITE; hideUi = false; return true; }
            if (mcSubMode == 1 && btnMcClipPage.contains(lx, ly) && !mcClips.isEmpty()) {
                int next = (mcClipIdx / btnMcRight.length + 1) * btnMcRight.length;
                mcClipIdx = next >= mcClips.size() ? 0 : next;
                mcProgress = 0f;
                return true;
            }
            if (btnHideUi.contains(lx, ly)) { hideUi = true; return true; }
            if (btnBg.contains(lx, ly)) { mcBgMode = (mcBgMode + 1) % 3; return true; }
            if (btnMcPage.contains(lx, ly)) { mcPage = (mcPage + 1) % ((MC_KEYS.length + 4) / 5); return true; }
            for (int i = 0; i < btnMcMonsters.length; i++) {
                int idx = mcPage * 5 + i;
                if (idx < MC_KEYS.length && btnMcMonsters[i].contains(lx, ly)) {
                    mcIdx = idx;
                    mcSkillIdx = 0;
                    mcClipIdx = 0;
                    mcProgress = 0f;
                    mcEliteChain = false;
                    refreshMcClips(reg);
                    return true;
                }
            }
            if (btnMcSubMode.contains(lx, ly)) {
                mcSubMode = 1 - mcSubMode;
                mcEliteChain = false;
                mcProgress = 0f;
                refreshMcClips(reg);
                return true;
            }
            for (int i = 0; i < btnMcRight.length; i++) {
                if (!btnMcRight[i].isEmpty() && btnMcRight[i].contains(lx, ly)) {
                    if (mcSubMode == 0 && i < MC_SKILL_NAMES[mcIdx].length) {
                        mcSkillIdx = i;
                        mcProgress = 0f;
                        mcPaused = false;
                        return true;
                    } else if (mcSubMode == 1 && !mcClips.isEmpty()) {
                        int base = (mcClipIdx / btnMcRight.length) * btnMcRight.length;
                        if (base + i < mcClips.size()) {
                            mcClipIdx = base + i;
                            mcProgress = 0f;
                            mcPaused = false;
                            return true;
                        }
                    }
                }
            }
            if (btnPlayPause.contains(lx, ly)) { mcPaused = !mcPaused; if (!mcPaused && mcProgress >= 0.99f) mcProgress = 0f; return true; }
            if (btnMcLoop.contains(lx, ly)) { mcLoop = !mcLoop; return true; }
            if (btnPrevFrame.contains(lx, ly) || btnNextFrame.contains(lx, ly)) {
                mcPaused = true;
                int count = mcFrameCount(reg) * mcPhaseCount();
                int current = Math.min(count - 1, (int)(mcSequencePosition() * count));
                int delta = btnNextFrame.contains(lx, ly) ? 1 : -1;
                float next = ((current + delta + count) % count + 0.5f) / count;
                mcProgress = mcPhaseCount() == 2
                        ? (next < 0.5f ? next * 0.9f : 0.45f + (next - 0.5f) * 1.1f) : next;
                return true;
            }
            if (btnMcSpeed.contains(lx, ly)) { mcSpeedIdx = (mcSpeedIdx + 1) % VFX_SPEEDS.length; return true; }
            if (btnFlip.contains(lx, ly)) { mcFlipLeft = !mcFlipLeft; return true; }
            if (btnZooms[0].contains(lx, ly)) { mcZoomIdx = (mcZoomIdx + 1) % MC_ZOOMS.length; return true; }
            if (btnMcHitbox.contains(lx, ly)) { mcShowHitbox = !mcShowHitbox; return true; }
            if (btnMcTele.contains(lx, ly)) { mcShowTelegraph = !mcShowTelegraph; return true; }
            if (btnMcChain.contains(lx, ly)) {
                mcSubMode = 0;
                mcEliteChain = !mcEliteChain;
                mcSkillIdx = 0;
                mcProgress = 0f;
                mcPaused = false;
                return true;
            }
            return true;
        }

        // 1. MAP SHOWCASE MODE
        if (mode == MODE_MAP) {
            if (up) { dragging = false; return true; }
            if (!down) {
                if (dragging) {
                    int dx = (int) ((dragStartX - lx) * 1.45f);
                    envShowcaseCamX = Math.max(0, Math.min(maxPanX, dragStartCamX + dx));
                    if (previewWorldMapId >= 104 && previewWorldMapId <= 107) {
                        int maxY = Math.max(0, WORLD_MAP_HEIGHTS[previewWorldMapId - 101] - 240);
                        int dy = (int) ((dragLastY - ly) * 1.45f);
                        envShowcaseCamY = Math.max(0, Math.min(maxY, envShowcaseCamY + dy));
                        dragLastY = ly;
                    }
                }
                return true;
            }
            if (hideUi) {
                if (btnHideUi.contains(lx, ly)) { hideUi = false; return true; }
                dragging = true; dragStartX = lx; dragStartCamX = envShowcaseCamX; dragLastY = ly;
                return true;
            }
            if (btnClose.contains(lx, ly)) { close(); return true; }
            if (btnQuickMap.contains(lx, ly)) { mode = MODE_SPRITE; hideUi = false; dragging = false; return true; }
            if (btnVfxTab.contains(lx, ly)) { mode = MODE_VFX; hideUi = false; dragging = false; vfxProgress = 0f; vfxPaused = false; return true; }
            if (btnHideUi.contains(lx, ly)) { hideUi = true; dragging = false; return true; }
            if (btnShowActors.contains(lx, ly)) { showPreviewActors = !showPreviewActors; return true; }
            if (btnGfx.contains(lx, ly)) { lastGfxQuality = (lastGfxQuality + 1) % 3; return true; }
            for (int i = 0; i < 5; i++) {
                if (btnMapZones[i].contains(lx, ly)) {
                    if (previewWorldMapId == 106) {
                        zoneIdx = i;
                        envShowcaseCamX = Math.max(0, Math.min(maxPanX, M106_ZONE_X[i]));
                        envShowcaseCamY = Math.max(0, Math.min(WORLD_MAP_HEIGHTS[5] - 240, M106_ZONE_Y[i]));
                        return true;
                    } else if (previewWorldMapId == 107) {
                        zoneIdx = i;
                        envShowcaseCamX = Math.max(0, Math.min(maxPanX, M107_ZONE_X[i]));
                        envShowcaseCamY = Math.max(0, Math.min(WORLD_MAP_HEIGHTS[6] - 240, M107_ZONE_Y[i]));
                        return true;
                    }
                    previewWorldMapId = 0;
                    zoneIdx = i;
                    envShowcaseCamX = Math.max(0, Math.min(EnvironmentRenderer.WORLD_W - viewWidth, ZONE_CAM_X[i]));
                    return true;
                }
            }
            for (int i = 0; i < WORLD_MAP_IDS.length; i++) {
                if (btnWorldMaps[i].contains(lx, ly)) {
                    previewWorldMapId = WORLD_MAP_IDS[i];
                    envShowcaseCamX = 0;
                    envShowcaseCamY = (previewWorldMapId == 105) ? 460 : ((previewWorldMapId == 106 || previewWorldMapId == 107) ? 800 : 120);
                    return true;
                }
            }
            // Codex B3B fix: use real viewWidth for Zone 5 phase tap
            if (previewWorldMapId == 0 && EnvironmentAssets.zoneAtX(envShowcaseCamX + viewWidth / 2) == 5) {
                for (int i = 0; i < 4; i++) {
                    if (btnBossStates[i].contains(lx, ly)) {
                        previewBossState = i;
                        return true;
                    }
                }
            }
            if (btnPanLeft.contains(lx, ly)) { envShowcaseCamX = Math.max(0, envShowcaseCamX - 110); return true; }
            if (btnPanRight.contains(lx, ly)) { envShowcaseCamX = Math.min(maxPanX, envShowcaseCamX + 110); return true; }
            dragging = true; dragStartX = lx; dragStartCamX = envShowcaseCamX;
            return true;
        }

        if (!down) return true;

        // 2. VFX SHOWCASE MODE (NEW 3.5B4A)
        if (mode == MODE_VFX) {
            if (hideUi) {
                if (btnHideUi.contains(lx, ly)) { hideUi = false; }
                return true;
            }
            if (btnClose.contains(lx, ly)) { close(); return true; }
            if (btnVfxTab.contains(lx, ly)) { mode = MODE_SPRITE; hideUi = false; return true; }
            if (btnQuickMap.contains(lx, ly)) {
                mode = MODE_MAP; mapBg = true; hideUi = false;
                envShowcaseCamX = Math.max(0, Math.min(maxPanX, ZONE_CAM_X[zoneIdx]));
                return true;
            }
            if (btnHideUi.contains(lx, ly)) { hideUi = true; return true; }
            if (btnShowActors.contains(lx, ly)) { showPreviewActors = !showPreviewActors; return true; }
            if (btnGfx.contains(lx, ly)) { lastGfxQuality = (lastGfxQuality + 1) % 3; return true; }
            if (btnBg.contains(lx, ly)) { mapBg = !mapBg; return true; }
            if (mapBg && btnZonePrev.contains(lx, ly)) { zoneIdx = (zoneIdx + 4) % 5; return true; }
            if (mapBg && btnZoneNext.contains(lx, ly)) { zoneIdx = (zoneIdx + 1) % 5; return true; }
            if (btnFlip.contains(lx, ly)) { vfxFlipLeft = !vfxFlipLeft; return true; }

            // Left list of 12 Hero VFX (paged 8 + 4)
            int start = vfxPage * 8;
            int vis = Math.min(8, VFX_LABELS.length - start);
            for (int i = 0; i < vis; i++) {
                if (btnEntities[i].contains(lx, ly)) {
                    vfxIdx = start + i;
                    vfxProgress = 0f;
                    vfxPaused = false;
                    return true;
                }
            }
            if (btnPage.contains(lx, ly)) {
                int totalPages = (VFX_LABELS.length + 7) / 8;
                vfxPage = (vfxPage + 1) % totalPages;
                vfxIdx = vfxPage * 8;
                vfxProgress = 0f;
                vfxPaused = false;
                return true;
            }

            // Bottom speed buttons (0.25x, 0.5x, 1x)
            for (int i = 0; i < 3; i++) {
                if (btnZooms[i].contains(lx, ly)) { vfxSpeedIdx = i; return true; }
            }
            if (btnPlayPause.contains(lx, ly)) { if (vfxPaused) vfxPaused = false; else stepPreview(0); return true; }
            if (btnReplay.contains(lx, ly)) { vfxProgress = 0f; vfxPaused = false; return true; }
            if (btnPrevFrame.contains(lx, ly)) {
                stepPreview(-1);
                return true;
            }
            if (btnNextFrame.contains(lx, ly)) {
                stepPreview(1);
                return true;
            }
            return true;
        }

        // 3. SPRITE SHOWCASE MODE
        if (btnMonsterTab.contains(lx, ly)) {
            mode = MODE_MONSTER_COMBAT;
            hideUi = mcPaused = false;
            mcProgress = 0f;
            refreshMcClips(reg);
            return true;
        }
        if (btnClose.contains(lx, ly)) { close(); return true; }
        if (btnQuickMap.contains(lx, ly)) {
            mode = MODE_MAP; mapBg = true; hideUi = false;
            envShowcaseCamX = Math.max(0, Math.min(maxPanX, ZONE_CAM_X[zoneIdx]));
            return true;
        }
        if (btnVfxTab.contains(lx, ly)) {
            mode = MODE_VFX; hideUi = false; vfxProgress = 0f; vfxPaused = false;
            return true;
        }
        if (btnBg.contains(lx, ly)) { mapBg = !mapBg; return true; }
        if (mapBg && btnZonePrev.contains(lx, ly)) { zoneIdx = (zoneIdx + ZONE_NAMES.length - 1) % ZONE_NAMES.length; return true; }
        if (mapBg && btnZoneNext.contains(lx, ly)) { zoneIdx = (zoneIdx + 1) % ZONE_NAMES.length; return true; }
        if (curClips.size() > btnClips.length && btnPage.contains(lx, ly)) {
            int next = (clipIdx / btnClips.length + 1) * btnClips.length;
            clipIdx = next < curClips.size() ? next : 0;
            curFrame = 0; frameTimer = 0f;
            return true;
        }
        if (btnEntityPage.contains(lx, ly)) {
            int totalPages = (ENTITY_LABELS.length + 6) / 7;
            entityPage = (entityPage + 1) % totalPages;
            for (RectF r : btnEntities) r.setEmpty();
            return true;
        }
        for (int i = 0; i < btnEntities.length; i++) {
            if (btnEntities[i].contains(lx, ly)) {
                entityIdx = i; clipIdx = 0; curFrame = 0; frameTimer = 0f;
                int bp = ENTITY_BOSS_PHASE[entityIdx];
                if (bp >= 1) {
                    for (int op = 1; op <= 3; op++) {
                        if (op != bp) reg.releaseBossPhase(op);
                    }
                    reg.ensureBossPhaseLoaded(bp);
                }
                refreshClips(reg);
                return true;
            }
        }
        int start = clipIdx / btnClips.length * btnClips.length;
        int visibleClips = Math.min(btnClips.length, curClips.size() - start);
        for (int i = 0; i < visibleClips; i++) {
            if (btnClips[i].contains(lx, ly)) {
                clipIdx = start + i; curFrame = 0; frameTimer = 0f;
                return true;
            }
        }
        for (int i = 0; i < 3; i++) {
            if (btnZooms[i].contains(lx, ly)) { zoomIdx = i; return true; }
        }
        if (btnPlayPause.contains(lx, ly)) { paused = !paused; return true; }
        AnimationRegistry.AnimClip clip = currentClip(reg);
        if (clip != null && clip.frameCount > 0) {
            if (btnPrevFrame.contains(lx, ly)) {
                paused = true;
                curFrame = (curFrame + clip.frameCount - 1) % clip.frameCount;
                return true;
            }
            if (btnNextFrame.contains(lx, ly)) {
                paused = true;
                curFrame = (curFrame + 1) % clip.frameCount;
                return true;
            }
        }
        return true;
    }

    public void render(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                       CombatRenderer combatR, SkillRenderer skillR, DamagePopup dmgPop,
                       int w, int h, long nowMs, int gfxQuality) {
        if (!open) return;
        viewWidth = w;
        lastGfxQuality = gfxQuality;
        if (curClips.isEmpty()) refreshClips(reg);

        if (mode == MODE_MAP) {
            renderMapShowcaseUi(c, w, h, gfxQuality);
            return;
        }
        if (mode == MODE_VFX) {
            renderVfxShowcase(c, reg, vfx, combatR, skillR, dmgPop, w, h, (long) (vfxProgress * previewDuration() * 1000f), gfxQuality);
            return;
        }
        if (mode == MODE_MONSTER_COMBAT) {
            renderMonsterCombatInspector(c, reg, vfx, skillR, w, h, gfxQuality);
            return;
        }

        if (!mapBg) {
            p.setColor(0xff0d1322);
            c.drawRect(0, 0, w, h, p);
            p.setColor(0x16ffffff);
            for (int gx = 0; gx < w; gx += 16) c.drawLine(gx, 28, gx, h - 28, p);
            for (int gy = 28; gy < h - 28; gy += 16) c.drawLine(0, gy, w, gy, p);
        }

        // Top Bar
        p.setColor(0xe8101929);
        c.drawRect(0, 0, w, 26, p);
        p.setColor(0xffdbb976);
        c.drawRect(0, 25, w, 26, p);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.6f);
        p.setColor(0xffffe4a0);
        c.drawText("THƯ VIỆN HD — 3.5B6C", 6, 16.5f, p);

        btnClose.set(w - 42, 4, w - 4, 22);
        drawBtn(c, btnClose, "Đóng ✕", 0xff7f1d1d, 0xffffe4a0);

        btnMonsterTab.set(w - 98, 4, w - 46, 22);
        drawBtn(c, btnMonsterTab, "Quái & KN", 0xffb45309, 0xfffff3cf);

        btnVfxTab.set(w - 148, 4, w - 102, 22);
        drawBtn(c, btnVfxTab, "Hiệu ứng", 0xff6b21a8, 0xfff3e8ff);

        btnQuickMap.set(w - 204, 4, w - 152, 22);
        drawBtn(c, btnQuickMap, "Bản đồ", 0xff14532d, 0xffe2f1ff);

        btnBg.set(w - 254, 4, w - 208, 22);
        drawBtn(c, btnBg, mapBg ? "Nền:Map" : "Nền:Tối", 0xff1e3a5f, 0xffe2f1ff);

        if (mapBg) {
            btnZonePrev.set(w - 306, 4, w - 291, 22);
            btnZoneNext.set(w - 241, 4, w - 226, 22);
            drawBtn(c, btnZonePrev, "‹", 0xff26364a, 0xffffe4a0);
            drawBtn(c, btnZoneNext, "›", 0xff26364a, 0xffffe4a0);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.2f);
            p.setColor(0xffffe4a0);
            c.drawText(ZONE_SHORT[zoneIdx] + " Map", w - 266, 16f, p);
        }

        // Left Sidebar: Entity List
        float leftW = 68f;
        p.setColor(0xc8101929);
        c.drawRect(0, 26, leftW, h - 26, p);
        float ey = 30f;
        for (int i = 0; i < ENTITY_LABELS.length; i++) {
            if (i/7 != entityPage) { btnEntities[i].setEmpty(); continue; }
            btnEntities[i].set(4, ey, leftW - 4, ey + 20);
            boolean sel = (i == entityIdx);
            drawBtn(c, btnEntities[i], ENTITY_LABELS[i], sel ? 0xff9e1f36 : 0xff1d2b44, sel ? 0xfffff3cf : 0xffcbd5e1);
            ey += 22.5f;
        }

        btnEntityPage.set(4,188,leftW-4,209);
        int totalPages = (ENTITY_LABELS.length + 6) / 7;
        drawBtn(c, btnEntityPage, "Trang " + (entityPage + 1) + "/" + totalPages + " ›", 0xff34536d, 0xffffe4a0);
        // Right Sidebar: Animation Clips (Codex pagination)
        float rightW = 74f;
        p.setColor(0xc8101929);
        c.drawRect(w - rightW, 26, w, h - 26, p);
        float cy = 30f;
        int start = clipIdx / btnClips.length * btnClips.length;
        int visibleClips = Math.min(btnClips.length, curClips.size() - start);
        for (int i = 0; i < visibleClips; i++) {
            btnClips[i].set(w - rightW + 4, cy, w - 4, cy + 16.5f);
            boolean sel = (start + i == clipIdx);
            drawBtn(c, btnClips[i], curClips.get(start + i), sel ? 0xff2563eb : 0xff1d2b44, sel ? 0xffffffff : 0xffcbd5e1);
            cy += 18.2f;
        }

        // Center Preview Stage
        float cx = leftW + (w - leftW - rightW) * 0.5f;
        float groundY = h - 46f;
        p.setColor(0x55dbb976);
        c.drawLine(leftW + 14, groundY, w - rightW - 14, groundY, p);

        AnimationRegistry.AnimClip clip = currentClip(reg);
        if (clip != null && clip.sheet != null && !clip.sheet.isRecycled()) {
            float baseScale = BASE_SCALES[entityIdx];
            if (clip.frameWidth >= 512) baseScale *= 0.5f;
            float zoom = ZOOMS[zoomIdx];
            float sc = baseScale * zoom;
            float maxW = (w - leftW - rightW) - 18f;
            float maxH = (h - 76f);
            float fit = Math.min(1f, Math.min(maxW / Math.max(1f, clip.frameWidth * sc),
                    maxH / Math.max(1f, clip.frameHeight * sc)));
            sc *= fit;

            float dw = clip.frameWidth * sc;
            float dh = clip.frameHeight * sc;
            float ax = clip.anchorX * sc;
            float ay = clip.anchorY * sc;

            int f = Math.max(0, Math.min(clip.frameCount - 1, curFrame));
            int gx = (f % clip.columns) * clip.frameWidth;
            int gy = (f / clip.columns) * clip.frameHeight;
            srcR.set(gx, gy, gx + clip.frameWidth, gy + clip.frameHeight);
            dstR.set(cx - ax, groundY - ay, cx + dw - ax, groundY + dh - ay);

            p.setColor(0x55322346);
            c.drawOval(cx - dw * 0.28f, groundY - 3f, cx + dw * 0.28f, groundY + 3f, p);
            FrameRegions.draw(c, clip, f, srcR, dstR, hdPaint);

            if ("npc".equals(ENTITY_KEYS[entityIdx]) && reg.npcPortrait != null) {
                dstR.set(leftW + 10, 34, leftW + 66, 90);
                c.drawBitmap(reg.npcPortrait, null, dstR, hdPaint);
                p.setStyle(Paint.Style.STROKE);
                p.setColor(0xffdbb976);
                p.setStrokeWidth(1.2f);
                c.drawRect(dstR, p);
                p.setStyle(Paint.Style.FILL);
            }

            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7.2f);
            p.setColor(0xffcbd5e1);
            String info = ENTITY_LABELS[entityIdx] + " • " + clip.name
                    + " • Frame " + (f + 1) + "/" + clip.frameCount
                    + " • " + clip.frameWidth + "x" + clip.frameHeight
                    + " • " + (fit < 0.999f ? "Vừa khung" : (int) ZOOMS[zoomIdx] + "x");
            c.drawText(info, cx, 38f, p);
        }

        // Bottom Playback & Zoom Bar
        p.setColor(0xe8101929);
        c.drawRect(0, h - 26, w, h, p);
        p.setColor(0xffdbb976);
        c.drawRect(0, h - 26, w, h - 25, p);

        if (curClips.size() > btnClips.length) {
            btnPage.set(w - 70, h - 22, w - 4, h - 4);
            drawBtn(c, btnPage, start + visibleClips < curClips.size() ? "Tiếp  ›" : "‹  Đầu", 0xff26364a, 0xffffe4a0);
        }
        float bx = 10f;
        for (int i = 0; i < 3; i++) {
            btnZooms[i].set(bx, h - 22, bx + 32, h - 4);
            boolean sel = (i == zoomIdx);
            drawBtn(c, btnZooms[i], (int) ZOOMS[i] + "x", sel ? 0xff9e1f36 : 0xff26364a, 0xfffff3cf);
            bx += 36f;
        }

        btnPrevFrame.set(w * 0.5f - 64, h - 22, w * 0.5f - 28, h - 4);
        btnPlayPause.set(w * 0.5f - 24, h - 22, w * 0.5f + 28, h - 4);
        btnNextFrame.set(w * 0.5f + 32, h - 22, w * 0.5f + 68, h - 4);
        drawBtn(c, btnPrevFrame, "‹ Fr", 0xff26364a, 0xffffe4a0);
        drawBtn(c, btnPlayPause, paused ? "▶ Phát" : "❚❚ Dừng", paused ? 0xff15803d : 0xffb45309, 0xffffffff);
        drawBtn(c, btnNextFrame, "Fr ›", 0xff26364a, 0xffffe4a0);
    }

    private void renderVfxShowcase(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                                   CombatRenderer combatR, SkillRenderer skillR, DamagePopup dmgPop,
                                   int w, int h, long nowMs, int gfxQuality) {
        if (!mapBg) {
            p.setColor(0xff0b0f1c);
            c.drawRect(0, 0, w, h, p);
            p.setColor(0x14ffffff);
            for (int gx = 0; gx < w; gx += 16) c.drawLine(gx, 26, gx, h - 26, p);
            for (int gy = 26; gy < h - 26; gy += 16) c.drawLine(0, gy, w, gy, p);
        }

        float leftW = hideUi ? 0f : 78f;
        float stageCx = leftW + (w - leftW) * 0.5f;
        float groundY = h - 48f;
        int facing = vfxFlipLeft ? -1 : 1;
        int pct = Math.min(99, Math.max(0, (int) (vfxProgress * 100f)));

        // Subtle ground guideline when dark backdrop
        if (!mapBg) {
            p.setColor(0x55dbb976);
            c.drawLine(leftW + 18, groundY, w - 18, groundY, p);
        }

        // Draw sample Hero HD if enabled (read-only idle/attack pose)
        float heroX = stageCx - facing * 26f;
        if (vfxIdx == 8 || vfxIdx == 9 || vfxIdx == 10) heroX = stageCx;

        // Awakening aura behind Hero when previewing Awakening (idx 8)
        if (vfxIdx == 8 && combatR != null) {
            combatR.drawAwakeningAura(c, vfx, heroX, groundY, facing, (int) ((1f - vfxProgress) * 8000f), nowMs, gfxQuality);
        }

        // Shadow Clones when previewing Skill 3 (idx 6)
        if (vfxIdx == 6 && combatR != null) {
            combatR.drawShadowClone(c, reg, heroX - 38f, groundY, facing, NativeExpansion.HERO_ATK1, nowMs, gfxQuality);
            combatR.drawShadowClone(c, reg, heroX + 38f, groundY, facing, NativeExpansion.HERO_RUN, nowMs, gfxQuality);
        }

        if (showPreviewActors) {
            String hClipName = (vfxIdx == 0) ? "attack1"
                    : (vfxIdx == 1 ? "attack2"
                    : (vfxIdx == 2 ? "attack3"
                    : (vfxIdx == 3 ? "air_attack"
                    : (vfxIdx == 9 ? "dash" : "idle"))));
            AnimationRegistry.AnimClip hc = reg.getClip("hero", hClipName);
            if (hc != null && hc.sheet != null && !hc.sheet.isRecycled()) {
                int hf = Math.min(hc.frameCount - 1, (int) (vfxProgress * hc.frameCount));
                int gx = (hf % hc.columns) * hc.frameWidth;
                int gy = (hf / hc.columns) * hc.frameHeight;
                srcR.set(gx, gy, gx + hc.frameWidth, gy + hc.frameHeight);
                float sc = 0.62f;
                float dw = hc.frameWidth * sc, dh = hc.frameHeight * sc;
                float ax = hc.anchorX * sc, ay = hc.anchorY * sc;
                float hyOff = (vfxIdx == 3) ? -22f : 0f;
                c.save();
                c.translate(heroX, groundY + hyOff);
                if (facing < 0) c.scale(-1f, 1f);
                dstR.set(-ax, -ay, dw - ax, dh - ay);
                c.drawBitmap(hc.sheet, srcR, dstR, hdPaint);
                c.restore();
            }
        }

        // Render active Hero VFX preview
        float fxX = heroX + facing * 34f;
        float fxY = groundY - 18f;
        if (combatR != null && skillR != null) {
            switch (vfxIdx) {
                case 0: // Hoành Trảm
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_SLASH_1, fxX, fxY, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 1: // Nghịch Trảm
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_SLASH_2, fxX, fxY, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 2: // Phá Sơn Trảm
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_SLASH_3, fxX + facing * 10f, groundY - 16f, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 3: // Không Trung Trảm
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_AIR_SLASH, heroX + facing * 12f, groundY - 32f, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 4: // [1] Lôi Đình Trảm
                    if (vfxProgress < 0.45f) {
                        int p0 = (int) (vfxProgress / 0.45f * 100f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_LIGHTNING_CAST, fxX, fxY, facing, p0, 0, w, gfxQuality);
                    } else {
                        int p1 = (int) ((vfxProgress - 0.45f) / 0.55f * 100f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_LIGHTNING, fxX + facing * 26f, groundY, facing, p1, 0, w, gfxQuality);
                    }
                    break;
                case 5: // [3] Hỏa Long Kiếm
                    if (vfxProgress < 0.68f) {
                        float u = vfxProgress / 0.68f;
                        float dx = heroX + facing * (20f + u * 110f);
                        skillR.drawSkillProjectile(c, vfx, hdPaint, NativeExpansion.PROJ_FIRE_DRAGON, dx, groundY - 24f, facing * 200, nowMs, 0, w, gfxQuality);
                    } else {
                        int pe = (int) ((vfxProgress - 0.68f) / 0.32f * 100f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_FIRE_EXPLODE, heroX + facing * 130f, groundY - 6f, facing, pe, 0, w, gfxQuality);
                    }
                    break;
                case 6: // [7] Ảnh Phân Thân
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_CLONE_SMOKE, heroX - 38f, groundY, facing, pct, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_CLONE_SMOKE, heroX + 38f, groundY, facing, pct, 0, w, gfxQuality);
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_CLONE_SLASH, heroX - 20f, fxY, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 7: // [9] Huyết Nguyệt Trảm (Seal + Calligraphy + 5 Slashes + Crescent + Finisher!)
                    skillR.drawUltimateCalligraphyBanner(c, w, 60);
                    if (vfxProgress < 0.22f) {
                        int pc = (int) (vfxProgress / 0.22f * 100f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_ULT_CAST, heroX, groundY, facing, pc, 0, w, gfxQuality);
                    } else if (vfxProgress < 0.72f) {
                        float u = (vfxProgress - 0.22f) / 0.50f;
                        int slIdx = Math.min(3, (int) (u * 4f));
                        int sp = (int) (((u * 4f) - slIdx) * 100f);
                        skillR.drawSkillProjectile(c, vfx, hdPaint, NativeExpansion.PROJ_BLOOD_CRESCENT,
                                heroX + facing * (34f + u * 80f), groundY - 26f, facing * 195, nowMs, 0, w, gfxQuality);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_ULT_SLASH_1 + slIdx,
                                heroX + facing * 56f, groundY - 22f, facing, sp, 0, w, gfxQuality);
                    } else {
                        int pf = (int) ((vfxProgress - 0.72f) / 0.28f * 100f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_ULT_SLASH_5,
                                heroX + facing * 64f, groundY - 18f, facing, pf, 0, w, gfxQuality);
                    }
                    break;
                case 8: // Huyết Nguyệt Thức Tỉnh (8s) + crimson slash + lifesteal orb
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_SLASH_2, heroX + facing * 34f, fxY, facing, pct, true, 0, w, gfxQuality);
                    if (vfx != null && vfx.awakening != null && !vfx.awakening.isRecycled()) {
                        float ox = heroX + facing * (72f * (1f - vfxProgress));
                        float oy = groundY - 26f - (float) Math.sin(vfxProgress * 3.14f) * 18f;
                        srcR.set(256, 128, 384, 256);
                        dstR.set(ox - 10f, oy - 10f, ox + 10f, oy + 10f);
                        c.drawBitmap(vfx.awakening, srcR, dstR, hdPaint);
                    }
                    break;
                case 9: // Dash & Nhảy đôi
                    combatR.drawDashWind(c, vfx, heroX, groundY, facing, nowMs, false, gfxQuality);
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_AIR_RING, heroX, groundY - 2f, facing, pct, false, 0, w, gfxQuality);
                    break;
                case 10: // Né Hoàn Hảo
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_PERFECT_DODGE_FX, heroX, groundY - 18f, facing, pct, false, 0, w, gfxQuality);
                    if (dmgPop != null) {
                        dmgPop.beginFrame();
                        dmgPop.draw(c, p, (int) heroX, (int) (groundY - 46f - vfxProgress * 12f), 1, DamagePopup.POPUP_PERFECT_DODGE);
                    }
                    break;
                case 11: // Trúng đòn & Sát thương nổi (Normal / Crit / Kill / Burn / Heal)
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_HIT_NORMAL, heroX - 38f, groundY - 22f, facing, pct, false, 0, w, gfxQuality);
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_HIT_CRIT, heroX + 12f, groundY - 24f, facing, pct, false, 0, w, gfxQuality);
                    combatR.drawCombatVfx(c, vfx, NativeExpansion.VFX_HIT_KILL, heroX + 64f, groundY - 22f, facing, pct, false, 0, w, gfxQuality);
                    if (dmgPop != null) {
                        dmgPop.beginFrame();
                        int dy = (int) (groundY - 48f - vfxProgress * 16f);
                        dmgPop.draw(c, p, (int) (heroX - 38f), dy, 248, DamagePopup.POPUP_NORMAL);
                        dmgPop.draw(c, p, (int) (heroX + 12f), dy - 4, 612, DamagePopup.POPUP_CRIT);
                        dmgPop.draw(c, p, (int) (heroX + 64f), dy, 128, DamagePopup.POPUP_BURN);
                        dmgPop.draw(c, p, (int) (heroX - 10f), dy + 14, 95, DamagePopup.POPUP_HEAL);
                    }
                    break;
                case 12: // Sói Hắc Ám: Lunge + 3-Claw + Death dissolve
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_WOLF_CLAW, fxX, fxY, facing, pct, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_WOLF_DEATH, heroX + facing * 64f, fxY, facing, pct, 0, w, gfxQuality);
                    break;
                case 13: // Oán Linh Sương Độc: Orb + Toxic Explode + Spirit Death
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_WISP_EXPLODE, fxX, fxY, facing, pct, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_WISP_DEATH, heroX + facing * 64f, fxY, facing, pct, 0, w, gfxQuality);
                    break;
                case 14: // Ninja Bóng Đêm: Violet Slash + Ninja Smoke & Talisman
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_NINJA_SLASH, fxX, fxY, facing, pct, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_NINJA_SMOKE, heroX + facing * 64f, fxY, facing, pct, 0, w, gfxQuality);
                    break;
                case 15: // Nhện Quỷ: Web Snare + Silk Death
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_SPIDER_WEB_HIT, fxX, groundY - 12f, facing, pct, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_SPIDER_DEATH, heroX + facing * 64f, fxY, facing, pct, 0, w, gfxQuality);
                    break;
                case 16: // Boss 3-Phase Auras & Blood Moon Halo
                    if (vfx != null && vfx.bossAuraUltHd != null && !vfx.bossAuraUltHd.isRecycled()) {
                        int phCol = Math.min(2, (int) (vfxProgress * 3f));
                        srcR.set(phCol * 128, 0, (phCol + 1) * 128, 128);
                        dstR.set(stageCx - 54f, groundY - 94f, stageCx + 54f, groundY + 14f);
                        c.drawBitmap(vfx.bossAuraUltHd, srcR, dstR, hdPaint);
                        if (phCol == 2) {
                            srcR.set(3 * 128, 0, 4 * 128, 128);
                            c.save(); c.translate(stageCx, groundY - 56f); c.rotate(vfxProgress * 180f);
                            dstR.set(-42f, -42f, 42f, 42f);
                            c.drawBitmap(vfx.bossAuraUltHd, srcR, dstR, hdPaint);
                            c.restore();
                        }
                    }
                    break;
                case 17: // Chuyển Phase 1->2 & 2->3 + Banner
                    if (nowMs < 850L) {
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_PHASE2, stageCx, groundY, facing, (int) (nowMs / 8.5f), 0, w, gfxQuality);
                        skillR.drawBossEventBanner(c, w, 1, nowMs / 850f);
                    } else {
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_PHASE3, stageCx, groundY, facing, (int) ((nowMs - 850L) / 10f), 0, w, gfxQuality);
                        skillR.drawBossEventBanner(c, w, 2, (nowMs - 850L) / 1000f);
                    }
                    break;
                case 18: // Tuyệt chiêu Boss: Huyết Nguyệt Bạo Phá (Warning + Safe Gap + Pillars)
                    if (nowMs < 1500L) {
                        int wp = (int) (nowMs / 15f);
                        skillR.drawDangerZone(c, p, stageCx - 145f, stageCx - 37f, groundY, wp, true);
                        skillR.drawDangerZone(c, p, stageCx + 37f, stageCx + 145f, groundY, wp, true);
                    } else {
                        int bp = (int) ((nowMs - 1500L) / 5.2f);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_ULT_PILLAR, stageCx - 91f, groundY, 1, bp, 0, w, gfxQuality);
                        skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_ULT_PILLAR, stageCx + 91f, groundY, 1, bp, 0, w, gfxQuality);
                    }
                    break;
                case 19: // Boss Suy Yếu & Sóng Huyết Khí
                    skillR.drawSkillProjectile(c, vfx, hdPaint, NativeExpansion.PROJ_BOSS_CLAW,
                            stageCx - 50f + vfxProgress * 110f, groundY - 34f, 180, nowMs, 0, w, gfxQuality);
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_SUMMON_WOLF, stageCx - 48f, groundY, facing, pct, 0, w, gfxQuality);
                    break;
                case 20: // Boss Tử Trận & Banner Chiến Thắng
                    skillR.drawSkillVfx(c, vfx, hdPaint, NativeExpansion.VFX_BOSS_DEATH, stageCx, groundY, facing, pct, 0, w, gfxQuality);
                    skillR.drawBossEventBanner(c, w, 3, vfxProgress);
                    break;
                case 21: // Thời tiết Khu 1-3 (Lá phong, Mưa phùn, Đom đóm suối)
                case 22: // Thời tiết Khu 4-5 (Bùa giấy, Tro đỏ, Linh lực sau thắng)
                    if (vfx != null && vfx.weatherEnvHd != null && !vfx.weatherEnvHd.isRecycled()) {
                        int c0 = (vfxIdx == 21) ? 0 : 1;
                        int c1 = (vfxIdx == 21) ? 2 : 3;
                        for (int k = 0; k < 6; k++) {
                            float px0 = stageCx - 90f + k * 34f - vfxProgress * 28f;
                            float py0 = 60f + ((k * 23 + (int) (vfxProgress * 90f)) % 110);
                            int col = (k % 2 == 0) ? c0 : c1;
                            srcR.set(col * 64, 0, (col + 1) * 64, 64);
                            dstR.set(px0 - 11f, py0 - 11f, px0 + 11f, py0 + 11f);
                            c.drawBitmap(vfx.weatherEnvHd, srcR, dstR, hdPaint);
                        }
                    }
                    break;
                case 23: // Tương tác kỹ năng - địa hình (Hơi nước, Điện mặt nước, Đá/Gỗ, Văng nước)
                    if (vfx != null && vfx.weatherEnvHd != null && !vfx.weatherEnvHd.isRecycled()) {
                        for (int col = 0; col < 4; col++) {
                            float rx0 = stageCx - 84f + col * 56f;
                            float sz = 36f + vfxProgress * 10f;
                            srcR.set(col * 64, 64, (col + 1) * 64, 128);
                            dstR.set(rx0 - sz * 0.5f, groundY - sz * 0.85f, rx0 + sz * 0.5f, groundY + sz * 0.15f);
                            c.drawBitmap(vfx.weatherEnvHd, srcR, dstR, hdPaint);
                        }
                    }
                    break;
            }
        }

        if (hideUi) {
            btnHideUi.set(w - 50, 4, w - 6, 21);
            drawBtn(c, btnHideUi, "Hiện UI", 0xaa101929, 0xffffe4a0);
            return;
        }

        // Top Bar
        p.setColor(0xe40d1424);
        c.drawRect(0, 0, w, 24, p);
        p.setColor(0xbbdbb976);
        c.drawRect(0, 23, w, 24, p);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.6f);
        p.setColor(0xffe9d5ff);
        String grp = vfxIdx < 12 ? "HERO" : (vfxIdx < 16 ? "QUÁI" : (vfxIdx < 21 ? "BOSS" : (vfxIdx < 23 ? "THỜI TIẾT" : "ĐỊA HÌNH")));
        c.drawText("HIỆU ỨNG " + grp + " — " + VFX_LABELS[vfxIdx], 6, 15.2f, p);

        btnClose.set(w - 38, 3.5f, w - 4, 20.5f);
        drawBtn(c, btnClose, "Đóng", 0xff7f1d1d, 0xffffe4a0);

        btnVfxTab.set(w - 78, 3.5f, w - 41, 20.5f);
        drawBtn(c, btnVfxTab, "Sprite", 0xff0f766e, 0xffe2f1ff);

        btnQuickMap.set(w - 118, 3.5f, w - 81, 20.5f);
        drawBtn(c, btnQuickMap, "Bản đồ", 0xff14532d, 0xffe2f1ff);

        btnHideUi.set(w - 156, 3.5f, w - 121, 20.5f);
        drawBtn(c, btnHideUi, "Ẩn UI", 0xff334155, 0xffe2f1ff);

        btnShowActors.set(w - 198, 3.5f, w - 159, 20.5f);
        drawBtn(c, btnShowActors, showPreviewActors ? "NV:Bật" : "NV:Tắt",
                showPreviewActors ? 0xff1d4ed8 : 0xff1e293b, 0xffe2f1ff);

        btnBg.set(w - 238, 3.5f, w - 201, 20.5f);
        drawBtn(c, btnBg, mapBg ? "Map" : "Tối", 0xff1e3a5f, 0xffe2f1ff);

        btnGfx.set(w - 282, 3.5f, w - 241, 20.5f);
        String gLbl = gfxQuality == 0 ? "ĐH:Thấp" : (gfxQuality == 1 ? "ĐH:TB" : "ĐH:Cao");
        int gCol = gfxQuality == 0 ? 0xff334155 : (gfxQuality == 1 ? 0xff14532d : 0xff7c2d12);
        drawBtn(c, btnGfx, gLbl, gCol, 0xffffe4a0);

        if (mapBg) {
            btnZonePrev.set(w - 64, 27, w - 48, 42);
            btnZoneNext.set(w - 22, 27, w - 6, 42);
            drawBtn(c, btnZonePrev, "‹", 0xc826364a, 0xffffe4a0);
            drawBtn(c, btnZoneNext, "›", 0xc826364a, 0xffffe4a0);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.4f);
            p.setColor(0xffffe4a0);
            c.drawText(ZONE_SHORT[zoneIdx], w - 35, 37f, p);
        }

        // Left Sidebar: 12 Hero VFX (paged 8 + 4)
        p.setColor(0xc8101929);
        c.drawRect(0, 24, leftW, h - 24, p);
        int start = vfxPage * 8;
        int vis = Math.min(8, VFX_LABELS.length - start);
        float ey = 28f;
        for (int i = 0; i < vis; i++) {
            btnEntities[i].set(4, ey, leftW - 4, ey + 19.5f);
            boolean sel = (start + i == vfxIdx);
            drawBtn(c, btnEntities[i], VFX_LABELS[start + i], sel ? 0xff9e1f36 : 0xff1d2b44, sel ? 0xfffff3cf : 0xffcbd5e1);
            ey += 20.75f;
        }
        btnPage.set(4, h - 44, leftW - 4, h - 27);
        drawBtn(c, btnPage, vfxPage == 0 ? "Trang 2 ›" : vfxPage == 1 ? "Trang 3 ›" : "‹ Trang 1", 0xff26364a, 0xffffe4a0);

        // Bottom Bar: Speed (0.25x / 0.5x / 1x), Flip, Step Frame, Play/Pause, Replay
        p.setColor(0xe4101929);
        c.drawRect(0, h - 24, w, h, p);
        p.setColor(0xbbdbb976);
        c.drawRect(0, h - 24, w, h - 23, p);

        float bx = 6f;
        for (int i = 0; i < 3; i++) {
            btnZooms[i].set(bx, h - 20.5f, bx + 30f, h - 3.5f);
            boolean sel = (i == vfxSpeedIdx);
            drawBtn(c, btnZooms[i], VFX_SPEED_LABELS[i], sel ? 0xff9e1f36 : 0xff26364a, 0xfffff3cf);
            bx += 33f;
        }

        btnFlip.set(bx + 4f, h - 20.5f, bx + 54f, h - 3.5f);
        drawBtn(c, btnFlip, vfxFlipLeft ? "Hướng: ◄" : "Hướng: ►", 0xff1e3a5f, 0xffe2f1ff);

        float midX = w * 0.5f + 22f;
        btnPrevFrame.set(midX - 66, h - 20.5f, midX - 34, h - 3.5f);
        btnPlayPause.set(midX - 30, h - 20.5f, midX + 20, h - 3.5f);
        btnNextFrame.set(midX + 24, h - 20.5f, midX + 56, h - 3.5f);
        btnReplay.set(w - 50, h - 20.5f, w - 6, h - 3.5f);

        drawBtn(c, btnPrevFrame, "‹ Fr", 0xff26364a, 0xffffe4a0);
        drawBtn(c, btnPlayPause, vfxPaused ? "▶ Phát" : "❚❚ Dừng", vfxPaused ? 0xff15803d : 0xffb45309, 0xffffffff);
        drawBtn(c, btnNextFrame, "Fr ›", 0xff26364a, 0xffffe4a0);
        drawBtn(c, btnReplay, "↻ Lại", 0xff1e3a5f, 0xffffe4a0);
    }

    private void renderMapShowcaseUi(Canvas c, int w, int h, int gfxQuality) {
        if (hideUi) {
            btnHideUi.set(w - 50, 4, w - 6, 21);
            drawBtn(c, btnHideUi, "Hiện UI", 0xaa101929, 0xffffe4a0);
            return;
        }

        int curZone = EnvironmentAssets.zoneAtX(envShowcaseCamX + w / 2);

        p.setColor(0xdc0d1424);
        c.drawRect(0, 0, w, 24, p);
        p.setColor(0xbbdbb976);
        c.drawRect(0, 23, w, 24, p);

        float zx = 6f;
        for (int i = 0; i < 5; i++) {
            btnMapZones[i].set(zx, 3.5f, zx + 22f, 20.5f);
            boolean sel = previewWorldMapId == 0 && curZone == i + 1;
            String zLbl = (previewWorldMapId == 106 || previewWorldMapId == 107) ? String.valueOf((char) ('A' + i)) : ZONE_SHORT[i];
            drawBtn(c, btnMapZones[i], zLbl, sel ? 0xff9e1f36 : 0xff1e293b, sel ? 0xfffff3cf : 0xffcbd5e1);
            zx += 24.5f;
        }

        btnClose.set(w - 38, 3.5f, w - 4, 20.5f);
        drawBtn(c, btnClose, "Đóng", 0xff7f1d1d, 0xffffe4a0);

        btnVfxTab.set(w - 86, 3.5f, w - 41, 20.5f);
        drawBtn(c, btnVfxTab, "Hiệu ứng", 0xff6b21a8, 0xfff3e8ff);

        btnQuickMap.set(w - 126, 3.5f, w - 89, 20.5f);
        drawBtn(c, btnQuickMap, "Sprite", 0xff0f766e, 0xffe2f1ff);

        btnHideUi.set(w - 164, 3.5f, w - 129, 20.5f);
        drawBtn(c, btnHideUi, "Ẩn UI", 0xff334155, 0xffe2f1ff);

        btnShowActors.set(w - 208, 3.5f, w - 167, 20.5f);
        drawBtn(c, btnShowActors, showPreviewActors ? "NV:Bật" : "NV:Tắt",
                showPreviewActors ? 0xff1d4ed8 : 0xff1e293b, 0xffe2f1ff);

        btnGfx.set(w - 254, 3.5f, w - 211, 20.5f);
        String gLbl = gfxQuality == 0 ? "ĐH:Thấp" : (gfxQuality == 1 ? "ĐH:TB" : "ĐH:Cao");
        int gCol = gfxQuality == 0 ? 0xff334155 : (gfxQuality == 1 ? 0xff14532d : 0xff7c2d12);
        drawBtn(c, btnGfx, gLbl, gCol, 0xffffe4a0);

        p.setColor(0xa80b1220);
        c.drawRoundRect(6f, 27f, 128f, 41f, 5f, 5f, p);
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(6.6f);
        p.setColor(0xffffe4a0);
        boolean worldPreview = previewWorldMapId >= 101 && previewWorldMapId <= 107;
        String mapLbl = worldPreview ? WORLD_MAP_NAMES[previewWorldMapId - 101] : ZONE_NAMES[curZone - 1];
        String pos = previewWorldMapId >= 104 ? " (" + envShowcaseCamX + ", " + envShowcaseCamY + ")" : " (x=" + envShowcaseCamX + ")";
        p.setTextSize(6.6f * Math.min(1f, 114f/Math.max(1f,p.measureText(mapLbl + pos))));
        c.drawText(mapLbl + pos, 10f, 36.2f, p);
        float wmx = 132f;
        for (int i = 0; i < WORLD_MAP_IDS.length; i++) {
            btnWorldMaps[i].set(wmx, 27f, wmx + 30f, 41f);
            boolean wsel = (previewWorldMapId == WORLD_MAP_IDS[i]);
            drawBtn(c, btnWorldMaps[i], WORLD_MAP_SHORT[i], wsel ? 0xff15803d : 0xc8162033, wsel ? 0xfffff3cf : 0xffcbd5e1);
            wmx += 32.5f;
        }

        if (previewWorldMapId == 0 && curZone == 5) {
            float bx = w - 166f;
            for (int i = 0; i < 4; i++) {
                float bw = (i == 3) ? 46f : 32f;
                btnBossStates[i].set(bx, 27f, bx + bw, 42f);
                boolean sel = (previewBossState == i);
                int bg = sel ? (i == 3 ? 0xff0f766e : 0xff9e1f36) : 0xc8162033;
                drawBtn(c, btnBossStates[i], BOSS_STATE_LABELS[i], bg, sel ? 0xfffff3cf : 0xffcbd5e1);
                bx += bw + 4f;
            }
        }

        btnPanLeft.set(8, h - 22, 54, h - 5);
        btnPanRight.set(58, h - 22, 104, h - 5);
        drawBtn(c, btnPanLeft, "‹ Trái", 0xc8101929, 0xffffe4a0);
        drawBtn(c, btnPanRight, "Phải ›", 0xc8101929, 0xffffe4a0);
    }

    private void refreshClips(AnimationRegistry reg) {
        curClips.clear();
        String ek = ENTITY_KEYS[entityIdx];
        if (ek.startsWith("boss_spider_queen_p")) {
            reg.ensureSpiderQueenPhaseLoaded(ENTITY_BOSS_PHASE[entityIdx]);
        }
        List<String> names = reg.getClipNames(ek);
        curClips.addAll(names);
        if (clipIdx >= curClips.size()) clipIdx = 0;
    }

    private AnimationRegistry.AnimClip currentClip(AnimationRegistry reg) {
        if (curClips.isEmpty()) return null;
        int idx = Math.max(0, Math.min(curClips.size() - 1, clipIdx));
        return reg.getClip(ENTITY_KEYS[entityIdx], curClips.get(idx));
    }

    private void drawBtn(Canvas c, RectF r, String label, int bgCol, int txtCol) {
        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            boolean active = (bgCol == 0xff15803d || bgCol == 0xff9e1f36 || bgCol == 0xff0f766e || bgCol == 0xff7c2d12);
            kit.drawTab(c, r, active);
        } else {
            p.setColor(bgCol);
            c.drawRoundRect(r, 4f, 4f, p);
        }
        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.3f);
        p.setColor(0xFFFFF2D6);
        c.drawText(label, r.centerX(), r.centerY() + 2.2f, p);
    }

    private final RectF btnMcClipPage = new RectF();
    private final MonsterRenderer previewMonsterR = new MonsterRenderer();
    private final BossRenderer previewBossR = new BossRenderer();

    private static int packTetherOffset(float originX, float originY, float headX, float headY) {
        int dx = Math.max(-1023, Math.min(1023, Math.round(headX - originX)));
        int dy = Math.max(-511, Math.min(511, Math.round(headY - originY)));
        return 0xC0000000 | (((dx + 1024) & 0x7FF) << 11) | ((dy + 512) & 0x3FF);
    }

    /** Native sprite facing: Map 108 sheets face RIGHT (+1); legacy Map 101-107 sheets face LEFT (-1). */
    public static int nativeFacingForKey(String key) {
        if ("exile_ninja".equals(key) || "ruin_archer".equals(key) || "stone_sentinel".equals(key)
                || "clockwork_puppet".equals(key) || "elite_traitor_ninja".equals(key)
                || "shrine_fox".equals(key) || "cursed_miko".equals(key) || "guardian_statue".equals(key)
                || "seal_puppet".equals(key) || "elite_oni_samurai".equals(key)
                || "quartz_bat".equals(key) || "stone_shell".equals(key) || "elite_vault_warden".equals(key)
                || "blood_hawk".equals(key) || "mountain_wolf".equals(key) || "exile_monk".equals(key)
                || "elite_blizzard_swordsman".equals(key)
                || "boss_ancient_guardian_p1".equals(key) || "boss_ancient_guardian_p2".equals(key)
                || "boss_ancient_guardian_p3".equals(key)
                || "boss_wolf_god_p1".equals(key) || "boss_wolf_god_p2".equals(key)
                || "boss_wolf_god_p3".equals(key)) {
            return 1;
        }
        return -1;
    }

    // Each phase uses its own four-frame clip, including when stepping manually.
    private int mcPhaseCount() {
        if (mcSubMode != 0) return 1;
        if ("elite_traitor_ninja".equals(MC_KEYS[mcIdx])) {
            return mcSkillIdx == 0 ? 3 : (mcSkillIdx == 4 ? 2 : 1);
        }
        if ("elite_vault_warden".equals(MC_KEYS[mcIdx]) && mcSkillIdx == 0) {
            return 2;
        }
        if ("elite_oni_samurai".equals(MC_KEYS[mcIdx])) {
            return mcSkillIdx == 0 ? 3 : (mcSkillIdx == 4 ? 2 : 1);
        }
        if ("boss_ancient_guardian_p2".equals(MC_KEYS[mcIdx]) && mcSkillIdx == 0) {
            return 3;
        }
        if ("boss_ancient_guardian_p3".equals(MC_KEYS[mcIdx]) && mcSkillIdx == 3) {
            return 3;
        }
        return 1;
    }

    private float mcSequencePosition() {
        if (mcPhaseCount() != 2) return mcProgress;
        return mcProgress < 0.45f ? 0.5f * mcProgress / 0.45f
                : 0.5f + 0.5f * (mcProgress - 0.45f) / 0.55f;
    }

    private int mcFrameCount(AnimationRegistry reg) {
        String name = mcSubMode == 0 ? MC_SKILL_CLIPS[mcIdx][mcSkillIdx]
                : mcClips.isEmpty() ? "idle" : mcClips.get(mcClipIdx);
        AnimationRegistry.AnimClip clip = reg.getClip(MC_KEYS[mcIdx], name);
        return clip == null ? 1 : Math.max(1, clip.frameCount);
    }

    private void refreshMcClips(AnimationRegistry reg) {
        mcClips.clear();
        if (reg == null) return;
        String key = MC_KEYS[mcIdx];
        if ("boss_spider_queen_p1".equals(key)) reg.ensureSpiderQueenPhaseLoaded(1);
        else if ("boss_ancient_guardian_p1".equals(key)) reg.ensureAncientGuardianPhaseLoaded(1);
        else if ("boss_ancient_guardian_p2".equals(key)) reg.ensureAncientGuardianPhaseLoaded(2);
        else if ("boss_ancient_guardian_p3".equals(key)) reg.ensureAncientGuardianPhaseLoaded(3);
        mcClips.addAll(reg.getClipNames(key));
        if (mcClipIdx >= mcClips.size()) mcClipIdx = 0;
    }

    private void renderMonsterCombatInspector(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                                              SkillRenderer skillR, int w, int h, int gfxQuality) {
        if (mcClips.isEmpty()) refreshMcClips(reg);

        // Backdrop: 0=Dark, 1=Light, 2=Map (drawn underneath by ExpansionHost when isMapBackdrop() is true)
        if (mcBgMode == 0) {
            p.setColor(0xff0b1220);
            c.drawRect(0, 0, w, h, p);
            p.setColor(0x14ffffff);
            for (int gx = 0; gx < w; gx += 16) c.drawLine(gx, 26, gx, h - 26, p);
            for (int gy = 26; gy < h - 26; gy += 16) c.drawLine(0, gy, w, gy, p);
        } else if (mcBgMode == 1) {
            p.setColor(0xffdce6f2);
            c.drawRect(0, 0, w, h, p);
            p.setColor(0x181e293b);
            for (int gx = 0; gx < w; gx += 16) c.drawLine(gx, 26, gx, h - 26, p);
            for (int gy = 26; gy < h - 26; gy += 16) c.drawLine(0, gy, w, gy, p);
        }

        float leftW = hideUi ? 0f : 72f;
        float rightW = hideUi ? 0f : 80f;
        float cx = leftW + (w - leftW - rightW) * 0.5f;
        float groundY = h - (hideUi ? 30f : 48f);
        int facing = mcFlipLeft ? -1 : 1;

        // Ground baseline
        p.setColor(mcBgMode == 1 ? 0x66334155 : 0x66dbb976);
        c.drawLine(leftW + 14, groundY, w - rightW - 14, groundY, p);

        // Active clip & skill metadata
        String entityKey = MC_KEYS[mcIdx];
        int safeSkillIdx = Math.min(mcSkillIdx, MC_SKILL_CLIPS[mcIdx].length - 1);
        String clipName = (mcSubMode == 0)
                ? MC_SKILL_CLIPS[mcIdx][safeSkillIdx]
                : (!mcClips.isEmpty() ? mcClips.get(Math.min(mcClipIdx, mcClips.size() - 1)) : "idle");
        // 3.5B6D1 Fix2: Showcase all 3 dual-slash clips on Song Kiếm & both Guard + Counter-Slash on Phản Kiếm!
        if (mcSubMode == 0 && "elite_traitor_ninja".equals(entityKey)) {
            if (safeSkillIdx == 0) {
                clipName = (mcProgress < 1f / 3f) ? "dual_slash_1" : (mcProgress < 2f / 3f ? "dual_slash_2" : "dual_slash_3");
            } else if (safeSkillIdx == 4) {
                clipName = (mcProgress < 0.45f) ? "counter_guard" : "dual_slash_3";
            }
        } else if (mcSubMode == 0 && "elite_vault_warden".equals(entityKey) && safeSkillIdx == 0) {
            clipName = (mcProgress < 0.45f) ? "attack_double_1" : "attack_double_2";
        } else if (mcSubMode == 0 && "elite_oni_samurai".equals(entityKey)) {
            if (safeSkillIdx == 0) {
                clipName = (mcProgress < 1f / 3f) ? "triple_1" : (mcProgress < 2f / 3f ? "triple_2" : "triple_3");
            } else if (safeSkillIdx == 4) {
                clipName = (mcProgress < 0.45f) ? "guard" : "counter";
            }
        } else if (mcSubMode == 0 && (("boss_ancient_guardian_p2".equals(entityKey) && safeSkillIdx == 0)
                || ("boss_ancient_guardian_p3".equals(entityKey) && safeSkillIdx == 3))) {
            clipName = (mcProgress < 1f / 3f) ? "triple_1" : (mcProgress < 2f / 3f ? "triple_2" : "triple_3");
        }
        AnimationRegistry.AnimClip clip = reg.getClip(entityKey, clipName);

        float sequence = mcSequencePosition() * mcPhaseCount();
        float localProgress = sequence - Math.min(mcPhaseCount() - 1, (int)sequence);
        boolean hasAttack = nativeFacingForKey(entityKey) != 1 ||
                !("dodge".equals(clipName) || "guard".equals(clipName) || "guard_curl".equals(clipName)
                || "counter_guard".equals(clipName) || "clone_summon".equals(clipName));
        // Preview overlays are illustrative. Never show a damage box for a defensive pose.
        if (mcShowTelegraph && mcSubMode == 0 && hasAttack && localProgress < 0.48f) {
            float tx0 = facing > 0 ? cx + 8f : cx - 68f;
            float tx1 = facing > 0 ? cx + 68f : cx - 8f;
            float ratio = Math.min(1f, localProgress / 0.48f);
            p.setColor(0x44f59e0b);
            c.drawRect(tx0, groundY - 10f, tx1, groundY + 2f, p);
            p.setColor(0x99ef4444);
            c.drawRect(tx0, groundY - 6f, tx0 + (tx1 - tx0) * ratio, groundY + 1f, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(1.2f);
            p.setColor(0xfffde047);
            c.drawRect(tx0, groundY - 10f, tx1, groundY + 2f, p);
            p.setStyle(Paint.Style.FILL);
        }

        // Render monster sprite frame
        int drawnFrame = 0;
        int totalFrames = 1;
        if (clip != null && clip.sheet != null && !clip.sheet.isRecycled()) {
            totalFrames = Math.max(1, clip.frameCount);
            drawnFrame = Math.min(totalFrames - 1, (int) (localProgress * totalFrames));
            int col = drawnFrame % clip.columns;
            int row = drawnFrame / clip.columns;
            srcR.set(col * clip.frameWidth, row * clip.frameHeight,
                    (col + 1) * clip.frameWidth, (row + 1) * clip.frameHeight);
            float scale = ((clip.frameWidth >= 512) ? 0.18f : 0.36f) * MC_ZOOMS[mcZoomIdx];
            float dw = clip.frameWidth * scale;
            float dh = clip.frameHeight * scale;
            float ax = clip.anchorX * scale;
            float ay = clip.anchorY * scale;
            c.save();
            c.translate(cx, groundY);
            if (facing != nativeFacingForKey(entityKey)) c.scale(-1f, 1f);
            dstR.set(-ax, -ay, dw - ax, dh - ay);
            FrameRegions.draw(c, clip, drawnFrame, srcR, dstR, hdPaint);
            c.restore();

            // Optional Hitbox overlay (body box + attack box during active hit window)
            if (mcShowHitbox) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(1.1f);
                p.setColor(0xcc22c55e);
                c.drawRect(cx - dw * 0.24f, groundY - dh * 0.72f, cx + dw * 0.24f, groundY, p);
                if (mcSubMode == 0 && hasAttack && localProgress >= 0.38f && localProgress <= 0.78f) {
                    p.setColor(0xeeef4444);
                    float hx0 = facing > 0 ? cx + 6f : cx - 58f;
                    float hx1 = facing > 0 ? cx + 58f : cx - 6f;
                    c.drawRect(hx0, groundY - dh * 0.62f, hx1, groundY - 4f, p);
                }
                p.setStyle(Paint.Style.FILL);
            }
        }

        // Render real HD Skill VFX synchronized with hit window
        if (mcSubMode == 0 && skillR != null && vfx != null) {
            int vfxKind = MC_SKILL_VFX[mcIdx][safeSkillIdx];
            if ("elite_traitor_ninja".equals(entityKey) && safeSkillIdx == 4) {
                if (mcProgress < 0.45f) {
                    int pct = (int) Math.min(99f, (mcProgress / 0.45f) * 100f);
                    skillR.drawSkillVfx(c, vfx, p, NativeExpansion.VFX_TRAITOR_PARRY, cx + facing * 16f, groundY - 24f, facing, pct, 0, w, gfxQuality);
                } else {
                    int pct = (int) Math.min(99f, ((mcProgress - 0.45f) / 0.55f) * 100f);
                    skillR.drawSkillVfx(c, vfx, p, NativeExpansion.VFX_TRAITOR_CROSS, cx + facing * 34f, groundY - 24f, facing, pct, 0, w, gfxQuality);
                }
            } else if ("elite_vault_warden".equals(entityKey) && safeSkillIdx == 0) {
                // 3.5B6D3 Fix2: Song Trảm phase 1 (downward crimson) -> phase 2 (upward crimson-gold)
                if (localProgress >= 0.35f) {
                    int pct = (int) Math.min(99f, ((localProgress - 0.35f) / 0.65f) * 100f);
                    int slashKind = (mcProgress < 0.45f)
                            ? NativeExpansion.VFX_WARDEN_SLASH
                            : NativeExpansion.VFX_WARDEN_SLASH_2;
                    skillR.drawSkillVfx(c, vfx, p, slashKind, cx + facing * 14f, groundY - 34f, facing, pct, 0, w, gfxQuality);
                }
            } else if (vfxKind == NativeExpansion.VFX_SHELL_GUARD) {
                int pct = (int) Math.min(99f, localProgress * 100f);
                skillR.drawSkillVfx(c, vfx, p, vfxKind, cx, groundY - 20f, facing, pct, 0, w, gfxQuality);
            } else if (vfxKind == NativeExpansion.VFX_WARDEN_RING) {
                if (localProgress >= 0.35f) {
                    int pct = (int) Math.min(99f, ((localProgress - 0.35f) / 0.65f) * 100f);
                    skillR.drawSkillVfx(c, vfx, p, vfxKind, cx, groundY - 14f, facing, pct, 0, w, gfxQuality);
                }
            } else if ("elite_oni_samurai".equals(entityKey) && safeSkillIdx == 4) {
                if (mcProgress < 0.45f) {
                    int pct = (int) Math.min(99f, (mcProgress / 0.45f) * 100f);
                    skillR.drawSkillVfx(c, vfx, p, NativeExpansion.VFX_ONI_PARRY, cx + facing * 16f, groundY - 26f, facing, pct, 0, w, gfxQuality);
                } else {
                    int pct = (int) Math.min(99f, ((mcProgress - 0.45f) / 0.55f) * 100f);
                    skillR.drawSkillVfx(c, vfx, p, NativeExpansion.VFX_ONI_IAI, cx + facing * 34f, groundY - 26f, facing, pct, 0, w, gfxQuality);
                }
            } else if (localProgress >= 0.35f) {
                int pct = (int) Math.min(99f, ((localProgress - 0.35f) / 0.65f) * 100f);
                float projT = (localProgress - 0.35f) / 0.65f;
                long simNowMs = (long) (projT * 1000f);
                float fxX = (vfxKind == NativeExpansion.VFX_WARDEN_CHAIN_CAST) ? (cx + facing * 18f) : (cx + facing * 30f);
                float fxY = (vfxKind == NativeExpansion.VFX_SHELL_SLAM) ? (groundY - 10f) : (groundY - 26f);
                // 3.5B6D3 Fix3: Route Map 105 Spider Queen VFX through BossRenderer (same path as ExpansionHost)
                if (vfxKind >= NativeExpansion.VFX_QUEEN_WEB_BIND && vfxKind <= NativeExpansion.VFX_QUEEN_DEATH) {
                    previewBossR.drawSpiderQueenVfx(c, vfx, vfxKind, fxX, fxY, facing, pct / 100f);
                } else if (vfxKind > 0) {
                    skillR.drawSkillVfx(c, vfx, p, vfxKind, fxX, fxY, facing, pct, 0, w, gfxQuality);
                }
                // 3.5B6D3 Fix4 (BUG-08): Map 108 Gallery Projectile Previews (bowstring height + 1x cluster sprite without x3 duplication)
                if ("ruin_archer".equals(entityKey) && safeSkillIdx == 0) {
                    int px0 = Math.round(cx + facing * (18f + projT * 108f));
                    int py0 = Math.round(groundY - 40f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 260, 0xfffde047, false,
                            NativeExpansion.PROJ_RUIN_ARROW, simNowMs, true, 0, 0);
                } else if ("clockwork_puppet".equals(entityKey) && safeSkillIdx == 2) {
                    int px0 = Math.round(cx + facing * (18f + projT * 96f));
                    int py0 = Math.round(groundY - 24f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 220, 0xff22c55e, false,
                            NativeExpansion.PROJ_POISON_NEEDLE, simNowMs, true, 0, 0);
                } else if ("elite_traitor_ninja".equals(entityKey) && safeSkillIdx == 2) {
                    int px0 = Math.round(cx + facing * (20f + projT * 102f));
                    int py0 = Math.round(groundY - 26f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 240, 0xffa855f7, false,
                            NativeExpansion.PROJ_TRAITOR_FAN, simNowMs, true, 0, 0);
                }
                // 3.5B6D3 Fix3: Map 109 HD Animated Projectiles & Live Tethers (shared MonsterRenderer path, PROJ 19..26)
                if ("shrine_fox".equals(entityKey) && safeSkillIdx == 2) {
                    int px0 = Math.round(cx + facing * (20f + projT * 102f));
                    int py0 = Math.round(groundY - 24f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 215, 0xffff6a24, false,
                            NativeExpansion.PROJ_FOX_FIRE, simNowMs, true, 0, 0);
                } else if ("cursed_miko".equals(entityKey) && safeSkillIdx == 0) {
                    int px0 = Math.round(cx + facing * (20f + projT * 104f));
                    int py0 = Math.round(groundY - 26f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 230, 0xfffde047, false,
                            NativeExpansion.PROJ_MIKO_TALISMAN, simNowMs, true, 0, 0);
                } else if ("cursed_miko".equals(entityKey) && safeSkillIdx == 1) {
                    int px0 = Math.round(cx + facing * (18f + projT * 96f));
                    int py0 = Math.round(groundY - 28f - (float) Math.sin(projT * Math.PI) * 14f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 185, 0xff38bdf8, false,
                            NativeExpansion.PROJ_MIKO_HOMING, simNowMs, true, 0, 0);
                } else if ("cursed_miko".equals(entityKey) && safeSkillIdx == 2) {
                    int px0 = Math.round(cx + facing * (24f + projT * 74f));
                    int py0 = Math.round(groundY - 22f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 140, 0xffc084fc, false,
                            NativeExpansion.PROJ_MIKO_BIND, simNowMs, true, 0, 0);
                } else if ("guardian_statue".equals(entityKey) && safeSkillIdx == 1) {
                    int px0 = Math.round(cx + facing * (24f + projT * 96f));
                    int py0 = Math.round(groundY - 12f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 220, 0xfff59e0b, false,
                            NativeExpansion.PROJ_GUARDIAN_SHOCK, simNowMs, true, 0, 0);
                } else if ("seal_puppet".equals(entityKey) && safeSkillIdx == 2) {
                    float origX = cx + facing * 14f;
                    float origY = groundY - 30f;
                    float reach = Math.min(projT / 0.72f, (1f - projT) / 0.28f);
                    float headX = origX + facing * (12f + 112f * reach);
                    int packed = packTetherOffset(origX, origY, headX, origY);
                    previewMonsterR.renderProjectile(c, reg, vfx, Math.round(headX), Math.round(origY), facing * 225, packed, false,
                            NativeExpansion.PROJ_PUPPET_CORD, simNowMs, true, 0, 0);
                } else if ("elite_oni_samurai".equals(entityKey) && safeSkillIdx == 3) {
                    int px0 = Math.round(cx + facing * (26f + projT * 112f));
                    int py0 = Math.round(groundY - 32f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 265, 0xffef4444, false,
                            NativeExpansion.PROJ_ONI_WAVE, simNowMs, true, 0, 0);
                } else if ("boss_ancient_guardian_p2".equals(entityKey) && safeSkillIdx == 2) {
                    float reach = Math.min(projT / 0.72f, (1f - projT) / 0.28f);
                    for (int k = 0; k < 2; k++) {
                        float origX = cx + facing * 26f;
                        float origY = groundY - 68f - k * 14f;
                        float headX = origX + facing * (14f + (108f + k * 18f) * reach);
                        int packed = packTetherOffset(origX, origY, headX, origY);
                        previewMonsterR.renderProjectile(c, reg, vfx, Math.round(headX), Math.round(origY), facing * 230, packed, false,
                                NativeExpansion.PROJ_GUARDIAN_CHAIN, simNowMs, true, 0, 0);
                    }
                } else if ("boss_ancient_guardian_p3".equals(entityKey) && safeSkillIdx == 0) {
                    for (int d : new int[] { -1, 1 }) {
                        int px0 = Math.round(cx + d * (28f + projT * 98f));
                        int py0 = Math.round(groundY - 12f);
                        previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, d * 235, 0xffef4444, false,
                                NativeExpansion.PROJ_GUARDIAN_SHOCK, simNowMs, true, 0, 0);
                    }
                }
                // 3.5B6E1 Fix1: Synced Map 111 HD Projectile previews (PROJ 30..32 using stable flight loop)
                if ("blood_hawk".equals(entityKey) && safeSkillIdx == 1) {
                    int px0 = Math.round(cx + facing * (20f + projT * 108f));
                    int py0 = Math.round(groundY - 40f + projT * 18f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 260, 0xffe11d48, false,
                            NativeExpansion.PROJ_HAWK_FEATHER, simNowMs, true, 0, 0);
                } else if ("exile_monk".equals(entityKey) && safeSkillIdx == 2) {
                    int px0 = Math.round(cx + facing * (26f + projT * 102f));
                    int py0 = Math.round(groundY - 12f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 215, 0xfff59e0b, false,
                            NativeExpansion.PROJ_MONK_SHOCK, simNowMs, true, 0, 0);
                } else if ("elite_blizzard_swordsman".equals(entityKey) && safeSkillIdx == 3) {
                    int px0 = Math.round(cx + facing * (26f + projT * 116f));
                    int py0 = Math.round(groundY - 26f);
                    previewMonsterR.renderProjectile(c, reg, vfx, px0, py0, facing * 270, 0xff38bdf8, false,
                            NativeExpansion.PROJ_BLIZZARD_WAVE, simNowMs, true, 0, 0);
                }
                // Synced projectile / chain flight previews for Map 110 skills in Gallery
                if (vfxKind == NativeExpansion.VFX_BAT_SONIC && vfx.caveBatHd != null && !vfx.caveBatHd.isRecycled()) {
                    int cellW = vfx.caveBatHd.getWidth() / 4;
                    int cellH = vfx.caveBatHd.getHeight() / 4;
                    int sCol = (pct / 25) % 2;
                    srcR.set(sCol * cellW, 3 * cellH, (sCol + 1) * cellW, 4 * cellH);
                    float px0 = cx + facing * (24f + projT * 96f);
                    c.save(); c.translate(px0, groundY - 28f); if (facing < 0) c.scale(-1f, 1f);
                    dstR.set(-22f, -20f, 22f, 20f);
                    c.drawBitmap(vfx.caveBatHd, srcR, dstR, hdPaint);
                    c.restore();
                } else if (vfxKind == NativeExpansion.VFX_BAT_SCATTER && vfx.caveBatHd != null && !vfx.caveBatHd.isRecycled()) {
                    int cellW = vfx.caveBatHd.getWidth() / 4;
                    int cellH = vfx.caveBatHd.getHeight() / 4;
                    int shCol = 2 + ((pct / 20) % 2);
                    srcR.set(shCol * cellW, 3 * cellH, (shCol + 1) * cellW, 4 * cellH);
                    for (int k = -1; k <= 1; k++) {
                        float px0 = cx + facing * (22f + projT * 92f);
                        float py0 = groundY - 28f + k * (10f + projT * 24f);
                        c.save(); c.translate(px0, py0); c.rotate(projT * 240f * facing);
                        dstR.set(-14f, -14f, 14f, 14f);
                        c.drawBitmap(vfx.caveBatHd, srcR, dstR, hdPaint);
                        c.restore();
                    }
                } else if (vfxKind == NativeExpansion.VFX_WARDEN_CHAIN_CAST && vfx.caveChainPartsHd != null && !vfx.caveChainPartsHd.isRecycled()) {
                    float handX = cx + facing * 18f;
                    float handY = groundY - 28f;
                    float reach = Math.min(projT / 0.72f, (1f - projT) / 0.28f);
                    float headX = handX + facing * (8f + 126f * reach);
                    Bitmap cSheet = vfx.caveChainPartsHd;
                    int halfW = cSheet.getWidth() / 2;
                    int chH = cSheet.getHeight();
                    float dist = Math.abs(headX - handX);
                    int segs = Math.max(1, (int) Math.ceil(Math.max(0f, dist - 10f) / 22f));
                    srcR.set(halfW, 0, cSheet.getWidth(), chH);
                    c.save(); c.translate(handX, handY); if (facing < 0) c.scale(-1f, 1f);
                    for (int i = 0; i < segs; i++) {
                        float sx0 = i * 22f;
                        float sx1 = Math.min(dist - 8f, sx0 + 24f);
                        if (sx1 <= sx0) break;
                        dstR.set(sx0, -9f, sx1, 9f);
                        c.drawBitmap(cSheet, srcR, dstR, hdPaint);
                    }
                    srcR.set(0, 0, halfW, chH);
                    dstR.set(dist - 20f, -13f, dist + 20f, 13f);
                    c.drawBitmap(cSheet, srcR, dstR, hdPaint);
                    c.restore();
                }
            }
        }

        if (hideUi) {
            btnHideUi.set(w - 48, 4, w - 4, 22);
            drawBtn(c, btnHideUi, "Hiện UI", 0xcc1e293b, 0xffffe4a0);
            return;
        }

        // Top Bar
        p.setColor(0xe8101929);
        c.drawRect(0, 0, w, 26, p);
        p.setColor(0xffdbb976);
        c.drawRect(0, 25, w, 26, p);
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.2f);
        p.setColor(0xffffe4a0);
        c.drawText(MC_NAMES[mcIdx] + " • " + MC_MAPS[mcIdx] + " • " + MC_ROLES[mcIdx], 6, 16.5f, p);

        btnClose.set(w - 40, 4, w - 4, 22);
        drawBtn(c, btnClose, "Đóng", 0xff7f1d1d, 0xffffe4a0);
        btnHideUi.set(w - 82, 4, w - 44, 22);
        drawBtn(c, btnHideUi, "Ẩn UI", 0xff334155, 0xffe2e8f0);
        btnBg.set(w - 134, 4, w - 86, 22);
        drawBtn(c, btnBg, MC_BG_LABELS[mcBgMode], 0xff1e3a5f, 0xffe2f1ff);
        btnMonsterTab.set(w - 180, 4, w - 138, 22);
        drawBtn(c, btnMonsterTab, "Sprite", 0xff475569, 0xfff8fafc);

        // Left Sidebar: 10 Monsters (2 pages of 5)
        p.setColor(0xd0101929);
        c.drawRect(0, 26, leftW, h - 26, p);
        float ly = 30f;
        for (int i = 0; i < btnMcMonsters.length; i++) {
            int idx = mcPage * 5 + i;
            if (idx >= MC_NAMES.length) { btnMcMonsters[i].setEmpty(); continue; }
            btnMcMonsters[i].set(4, ly, leftW - 4, ly + 25f);
            boolean sel = (idx == mcIdx);
            drawBtn(c, btnMcMonsters[i], MC_NAMES[idx], sel ? 0xff9e1f36 : 0xff1d2b44, sel ? 0xfffff3cf : 0xffcbd5e1);
            ly += 28f;
        }
        btnMcPage.set(4, h - 50f, leftW - 4, h - 30f);
        drawBtn(c, btnMcPage, "Trang " + (mcPage + 1) + "/" + ((MC_KEYS.length + 4) / 5) + " ›", 0xff34536d, 0xffffe4a0);

        // Right Sidebar: Skills or Animation Clips
        p.setColor(0xd0101929);
        c.drawRect(w - rightW, 26, w, h - 26, p);
        btnMcSubMode.set(w - rightW + 4, 30, w - 4, 48);
        drawBtn(c, btnMcSubMode, mcSubMode == 0 ? "Kỹ năng (VFX)" : "Hoạt ảnh", 0xff6b21a8, 0xfff3e8ff);

        float ry = 52f;
        for (int i = 0; i < btnMcRight.length; i++) btnMcRight[i].setEmpty();
        if (mcSubMode == 0) {
            String[] skills = MC_SKILL_NAMES[mcIdx];
            for (int i = 0; i < Math.min(btnMcRight.length, skills.length); i++) {
                btnMcRight[i].set(w - rightW + 4, ry, w - 4, ry + 18f);
                boolean sel = (i == mcSkillIdx);
                drawBtn(c, btnMcRight[i], skills[i], sel ? 0xffb45309 : 0xff1d2b44, sel ? 0xffffffff : 0xffcbd5e1);
                ry += 20f;
            }
        } else {
            int base = (mcClipIdx / btnMcRight.length) * btnMcRight.length;
            int vis = Math.min(btnMcRight.length, mcClips.size() - base);
            for (int i = 0; i < vis; i++) {
                btnMcRight[i].set(w - rightW + 4, ry, w - 4, ry + 18f);
                boolean sel = (base + i == mcClipIdx);
                drawBtn(c, btnMcRight[i], mcClips.get(base + i), sel ? 0xff2563eb : 0xff1d2b44, sel ? 0xffffffff : 0xffcbd5e1);
                ry += 20f;
            }
        }

        btnMcClipPage.setEmpty();
        if (mcSubMode == 1 && mcClips.size() > btnMcRight.length) {
            int perPage = btnMcRight.length;
            btnMcClipPage.set(w - rightW + 4, 193, w - 4, 211);
            drawBtn(c, btnMcClipPage, "Trang " + (mcClipIdx / perPage + 1) + "/" +
                    ((mcClips.size() + perPage - 1) / perPage) + " ›", 0xff34536d, 0xffffe4a0);
        }
        // Info badge above bottom bar
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.4f);
        p.setColor(mcBgMode == 1 ? 0xff0f172a : 0xffe2e8f0);
        c.drawText("Clip: " + clipName + "  |  Frame " + (drawnFrame + 1) + "/" + totalFrames
                + (mcEliteChain ? "  |  CHUỖI TINH ANH" : ""), cx, groundY + 13f, p);

        // Bottom Control Bar
        p.setColor(0xe8101929);
        c.drawRect(0, h - 26, w, h, p);
        float bx = 4f, bw = 34f, by0 = h - 22f, by1 = h - 4f, gap = 3f;
        btnPlayPause.set(bx, by0, bx + bw, by1); drawBtn(c, btnPlayPause, mcPaused ? "Phát" : "Dừng", 0xff15803d, 0xffffffff); bx += bw + gap;
        btnMcLoop.set(bx, by0, bx + 30f, by1); drawBtn(c, btnMcLoop, mcLoop ? "Lặp" : "1x", mcLoop ? 0xff0369a1 : 0xff334155, 0xffffffff); bx += 30f + gap;
        btnPrevFrame.set(bx, by0, bx + 20f, by1); drawBtn(c, btnPrevFrame, "‹", 0xff334155, 0xffffffff); bx += 20f + gap;
        btnNextFrame.set(bx, by0, bx + 20f, by1); drawBtn(c, btnNextFrame, "›", 0xff334155, 0xffffffff); bx += 20f + gap;
        btnMcSpeed.set(bx, by0, bx + 32f, by1); drawBtn(c, btnMcSpeed, VFX_SPEED_LABELS[mcSpeedIdx], 0xff4338ca, 0xffffffff); bx += 32f + gap;
        btnFlip.set(bx, by0, bx + 26f, by1); drawBtn(c, btnFlip, mcFlipLeft ? "Trái" : "Phải", 0xff334155, 0xffffffff); bx += 26f + gap;
        btnZooms[0].set(bx, by0, bx + 32f, by1); drawBtn(c, btnZooms[0], "Z:" + MC_ZOOMS[mcZoomIdx] + "x", 0xff334155, 0xffffffff); bx += 32f + gap;
        btnMcHitbox.set(bx, by0, bx + 38f, by1); drawBtn(c, btnMcHitbox, "Hitbox", mcShowHitbox ? 0xff166534 : 0xff334155, 0xffffffff); bx += 38f + gap;
        btnMcTele.set(bx, by0, bx + 44f, by1); drawBtn(c, btnMcTele, "Báo đòn", mcShowTelegraph ? 0xffb45309 : 0xff334155, 0xffffffff); bx += 44f + gap;
        btnMcChain.set(bx, by0, Math.min(w - 4f, bx + 54f), by1);
        drawBtn(c, btnMcChain, "Chuỗi TA", mcEliteChain ? 0xff9e1f36 : 0xff334155, 0xfffff3cf);
    }
}
