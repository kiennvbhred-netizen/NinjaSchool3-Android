package local.ns3.expansion;

/**
 * JNI bridge to Native/cpp/expansion/expansion_jni.cpp (v0.7 Dot 3).
 * Uses zero-allocation nativeFillRenderData(int[] outBuf) for 60 FPS target.
 */
public final class NativeExpansion {
    // Input bitmask constants (synchronized with expansion_types.hpp)
    public static final int IN_LEFT     = 1 << 0;
    public static final int IN_RIGHT    = 1 << 1;
    public static final int IN_UP       = 1 << 2;
    public static final int IN_DOWN     = 1 << 3;
    public static final int IN_ATTACK   = 1 << 4;
    public static final int IN_JUMP     = 1 << 5;
    public static final int IN_SKILL    = 1 << 6;
    public static final int IN_INTERACT = 1 << 7;
    public static final int IN_HP_POT   = 1 << 8;
    public static final int IN_MP_POT   = 1 << 9;
    public static final int IN_DASH     = 1 << 10;
    public static final int IN_SKILL1   = 1 << 11;
    public static final int IN_SKILL2   = 1 << 12;
    public static final int IN_SKILL3   = 1 << 13;
    public static final int IN_SKILL4   = 1 << 14;

    // World events returned by nativeStep / nativeInteract
    public static final int EV_NONE            = 0;
    public static final int EV_RETURN_BASE     = 1;
    public static final int EV_OPEN_DIALOGUE   = 2;
    public static final int EV_CHEST_OPENED    = 3;
    public static final int EV_SHRINE_SAVED    = 4;
    public static final int EV_BOSS_DEFEATED   = 5;
    public static final int EV_PLAYER_RESPAWN  = 6;
    public static final int EV_PLAYER_DEFEATED = 7;
    public static final int EV_PERFECT_DODGE   = 8;
    public static final int EV_AWAKENING_START      = 9;
    // v0.7 Dot 3.5B6A: World Engine events
    public static final int EV_MAP_TRANSITION_START = 10;
    public static final int EV_MAP_CHANGED          = 11;
    public static final int EV_PORTAL_LOCKED        = 12;
    public static final int EV_OPEN_SHOP            = 13;
    public static final int EV_OPEN_BLACKSMITH      = 14;
    public static final int EV_DISCOVERY_FOUND      = 15;

    // Entity types
    public static final int ENT_MOB_WOLF         = 1;
    public static final int ENT_MOB_WISP         = 2;
    public static final int ENT_MINI_BOSS_WOLF   = 3;
    public static final int ENT_MOB_SHADOW_NINJA = 4;
    public static final int ENT_MOB_DEMON_SPIDER    = 5;
    public static final int ENT_MOB_SPIDERLING      = 6;
    public static final int ENT_MOB_VENOM_SPIDER    = 7;
    public static final int ENT_MOB_GUARDIAN_SPIDER = 8;
    public static final int ENT_BOSS_SPIDER_QUEEN   = 9;
    // v0.7 Dot 3.5B6C: Map 106 (Thung Lung Suong) & Map 107 (Suoi Linh Hon) monsters & elites
    public static final int ENT_MOB_MIST_WRAITH     = 10;
    public static final int ENT_MOB_MIST_FOX        = 11;
    public static final int ENT_MOB_MOSS_GOLEM      = 12;
    public static final int ENT_ELITE_MIST_MASK     = 13;
    public static final int ENT_MOB_WATER_SPIRIT    = 14;
    public static final int ENT_MOB_SPIRIT_FISH     = 15;
    public static final int ENT_MOB_CRYSTAL_GUARD   = 16;
    public static final int ENT_ELITE_WATER_WARDEN  = 17;
    // v0.7 Dot 3.5B6D1: Map 108 (Phe Tich Co) monsters & elite
    public static final int ENT_MOB_EXILE_NINJA      = 18;
    public static final int ENT_MOB_RUIN_ARCHER      = 19;
    public static final int ENT_MOB_STONE_SENTINEL   = 20;
    public static final int ENT_MOB_CLOCKWORK_PUPPET = 21;
    public static final int ENT_ELITE_TRAITOR_NINJA  = 22;
    // v0.7 Dot 3.5B6D2: Map 109 (Den Phong An) monsters, elite & Ancient Guardian Boss
    public static final int ENT_MOB_SHRINE_FOX        = 23;
    public static final int ENT_MOB_CURSED_MIKO       = 24;
    public static final int ENT_MOB_GUARDIAN_STATUE   = 25;
    public static final int ENT_MOB_SEAL_PUPPET       = 26;
    public static final int ENT_ELITE_ONI_SAMURAI     = 27;
    public static final int ENT_BOSS_ANCIENT_GUARDIAN = 28;
    // v0.7 Dot 3.5B6D3: Map 110 (Hang Bi Mat) monsters & elite
    public static final int ENT_MOB_QUARTZ_BAT        = 29;
    public static final int ENT_MOB_STONE_SHELL       = 30;
    public static final int ENT_ELITE_VAULT_WARDEN    = 31;
    // v0.7 Dot 3.5B6E1: Map 111 (Nui Huyet Nguyet) monsters & elite
    public static final int ENT_MOB_BLOOD_HAWK          = 32;
    public static final int ENT_MOB_MOUNTAIN_WOLF       = 33;
    public static final int ENT_MOB_EXILE_MONK          = 34;
    public static final int ENT_ELITE_BLIZZARD_SWORDSMAN = 35;
    // v0.7 Dot 3.5B6E2: Map 112 (Lanh Dia Soi Than) Boss Soi Than
    public static final int ENT_BOSS_WOLF_GOD            = 36;

    // Entity AI states (synchronized with expansion_types.hpp)
    public static final int AI_IDLE       = 0;
    public static final int AI_WALK       = 1;
    public static final int AI_TELEGRAPH  = 2;
    public static final int AI_ATTACK     = 3;
    public static final int AI_HURT       = 4;
    public static final int AI_DEAD       = 5;
    public static final int AI_RUN        = 6;
    public static final int AI_DODGE      = 7;
    public static final int AI_BITE       = 8;
    public static final int AI_HOWL       = 9;
    public static final int AI_SUMMON     = 10;
    public static final int AI_TRANSFORM  = 11;
    public static final int AI_WEAKENED   = 12;
    public static final int AI_ULT_CHARGE   = 13;
    public static final int AI_ULT_BLAST    = 14;
    public static final int AI_CEILING_IDLE = 15;
    public static final int AI_DROP_ATTACK  = 16;
    public static final int AI_GUARD        = 17;

    // Hero animation states
    public static final int HERO_IDLE    = 0;
    public static final int HERO_RUN     = 1;
    public static final int HERO_JUMP    = 2;
    public static final int HERO_FALL    = 3;
    public static final int HERO_LAND    = 4;
    public static final int HERO_ATK1    = 5;
    public static final int HERO_ATK2    = 6;
    public static final int HERO_ATK3    = 7;
    public static final int HERO_AIR_ATK = 8;
    public static final int HERO_DASH    = 9;
    public static final int HERO_HURT    = 10;
    public static final int HERO_DEATH   = 11;
    public static final int HERO_CAST    = 12;
    public static final int HERO_CROUCH  = 13;

    // Projectile kinds
    public static final int PROJ_HERO_SKILL     = 0;
    public static final int PROJ_WISP_VENOM     = 1;
    public static final int PROJ_NINJA_SHURIKEN = 2;
    public static final int PROJ_SPIDER_WEB     = 3;
    public static final int PROJ_FIRE_DRAGON    = 4;
    public static final int PROJ_BLOOD_CRESCENT = 5;
    public static final int PROJ_BOSS_WAVE      = 6;
    public static final int PROJ_BOSS_CLAW      = 7;
    public static final int PROJ_QUEEN_VENOM    = 8;
    public static final int PROJ_MIST_SLASH     = 9;
    public static final int PROJ_WATER_ORB      = 10;
    public static final int PROJ_CRYSTAL_SHARD  = 11;
    public static final int PROJ_SHOCKWAVE      = 12;
    public static final int PROJ_WATER_BOLT     = 13;
    public static final int PROJ_TIDAL_WAVE     = 14;
    // 3.5B6D1: Map 108 projectiles
    public static final int PROJ_RUIN_ARROW     = 15;
    public static final int PROJ_DART_TRAP      = 16;
    public static final int PROJ_POISON_NEEDLE  = 17;
    public static final int PROJ_TRAITOR_FAN    = 18;
    // 3.5B6D2: Map 109 projectiles
    public static final int PROJ_FOX_FIRE       = 19;
    public static final int PROJ_MIKO_TALISMAN  = 20;
    public static final int PROJ_MIKO_HOMING    = 21;
    public static final int PROJ_MIKO_BIND      = 22;
    public static final int PROJ_PUPPET_CORD    = 23;
    public static final int PROJ_ONI_WAVE       = 24;
    public static final int PROJ_GUARDIAN_CHAIN = 25;
    public static final int PROJ_GUARDIAN_SHOCK = 26;
    // 3.5B6D3: Map 110 projectiles
    public static final int PROJ_BAT_SONIC      = 27;
    public static final int PROJ_BAT_SHARD      = 28;
    public static final int PROJ_WARDEN_CHAIN   = 29;
    // 3.5B6E1: Map 111 projectiles
    public static final int PROJ_HAWK_FEATHER   = 30;
    public static final int PROJ_MONK_SHOCK     = 31;
    public static final int PROJ_BLIZZARD_WAVE  = 32;
    // v0.7 Dot 3.5B6E2: Map 112 Boss Soi Than Projectiles (33..36)
    public static final int PROJ_WOLF_GOD_FANG  = 33;
    public static final int PROJ_WOLF_GOD_WAVE  = 34;
    public static final int PROJ_WOLF_GOD_CLONE = 35;
    public static final int PROJ_WOLF_GOD_CHAIN = 36;

    // VFX kinds
    public static final int VFX_SLASH_1      = 1;
    public static final int VFX_SLASH_2      = 2;
    public static final int VFX_SLASH_3      = 3;
    public static final int VFX_AIR_RING     = 4;
    public static final int VFX_LAND_SHOCK   = 5;
    public static final int VFX_LIGHTNING    = 6;
    public static final int VFX_CLONE_SMOKE  = 7;
    public static final int VFX_BLOOD_NOVA   = 8;
    public static final int VFX_FIRE_EXPLODE     = 9;
    public static final int VFX_AIR_SLASH        = 10;
    public static final int VFX_ULT_SLASH_1      = 11;
    public static final int VFX_ULT_SLASH_2      = 12;
    public static final int VFX_ULT_SLASH_3      = 13;
    public static final int VFX_ULT_SLASH_4      = 14;
    public static final int VFX_ULT_SLASH_5      = 15;
    public static final int VFX_CLONE_EXPIRE     = 16;
    public static final int VFX_CLONE_SLASH      = 17;
    public static final int VFX_HIT_NORMAL       = 18;
    public static final int VFX_HIT_CRIT         = 19;
    public static final int VFX_HIT_KILL         = 20;
    public static final int VFX_LIFESTEAL        = 21;
    public static final int VFX_FIRE_HIT         = 22;
    public static final int VFX_LIGHTNING_CAST   = 23;
    public static final int VFX_PERFECT_DODGE_FX = 24;
    public static final int VFX_ULT_CAST         = 25;
    // v0.7 Dot 3.5B4B: Monster, Boss Phase, Ultimate Pillar & Death VFX
    public static final int VFX_WOLF_CLAW        = 26;
    public static final int VFX_WOLF_DEATH       = 27;
    public static final int VFX_WISP_EXPLODE     = 28;
    public static final int VFX_WISP_DEATH       = 29;
    public static final int VFX_NINJA_SLASH      = 30;
    public static final int VFX_NINJA_SMOKE      = 31;
    public static final int VFX_SPIDER_WEB_HIT   = 32;
    public static final int VFX_SPIDER_DEATH     = 33;
    public static final int VFX_BOSS_PHASE2      = 34;
    public static final int VFX_BOSS_PHASE3      = 35;
    public static final int VFX_BOSS_ULT_PILLAR  = 36;
    public static final int VFX_BOSS_DEATH       = 37;
    public static final int VFX_BOSS_SUMMON_WOLF  = 38;
    public static final int VFX_QUEEN_WEB_BIND    = 39;
    public static final int VFX_QUEEN_POISON_ORB  = 40;
    public static final int VFX_QUEEN_POISON_CLOUD= 41;
    public static final int VFX_QUEEN_CLAW_SLASH  = 42;
    public static final int VFX_QUEEN_DROP_WARN   = 43;
    public static final int VFX_QUEEN_ULT_WEB     = 44;
    public static final int VFX_QUEEN_PHASE       = 45;
    public static final int VFX_QUEEN_DEATH       = 46;
    public static final int VFX_MIST_BELL_WAVE    = 47;
    public static final int VFX_WATER_SPLASH      = 48;
    public static final int VFX_CRYSTAL_BEAM      = 49;
    public static final int VFX_MIST_BLINK        = 50;
    public static final int VFX_GROUND_SLAM       = 51;
    // 3.5B6C Fix3: Dedicated HD Monster Combat VFX
    public static final int VFX_MIST_CLAW         = 52;
    public static final int VFX_MIST_CLONE        = 53;
    public static final int VFX_EARTH_CRACK       = 54;
    public static final int VFX_WEAK_CORE         = 55;
    public static final int VFX_MIST_COMBO        = 56;
    public static final int VFX_WATER_PILLAR      = 57;
    public static final int VFX_WATER_SWEEP       = 58;
    public static final int VFX_WATER_ARMOR       = 59;
    public static final int VFX_CRYSTAL_SPIKE     = 60;
    public static final int VFX_CRYSTAL_SHIELD    = 61;
    public static final int VFX_CRYSTAL_SHATTER   = 62;
    public static final int VFX_FOX_POUNCE        = 63;
    // 3.5B6D1: Map 108 HD Combat VFX
    public static final int VFX_EXILE_SLASH       = 64;
    public static final int VFX_ARROW_RAIN        = 65;
    public static final int VFX_STONE_CLEAVE      = 66;
    public static final int VFX_STONE_STOMP       = 67;
    public static final int VFX_STONE_AWAKEN      = 68;
    public static final int VFX_PUPPET_SPIN       = 69;
    public static final int VFX_PUPPET_STEAM      = 70;
    public static final int VFX_TRAITOR_CROSS     = 71;
    public static final int VFX_TRAITOR_STEP      = 72;
    public static final int VFX_TRAITOR_CLONE     = 73;
    public static final int VFX_TRAITOR_PARRY     = 74;
    public static final int VFX_TRAITOR_LANCE     = 75;
    // 3.5B6D2: Map 109 HD Combat VFX (4x4 vfx_temple_combat_hd.png)
    public static final int VFX_FOX_CLAW          = 76;
    public static final int VFX_FOX_FIRE          = 77;
    public static final int VFX_MIKO_SEAL         = 78;
    public static final int VFX_MIKO_BLINK        = 79;
    public static final int VFX_STATUE_HAMMER     = 80;
    public static final int VFX_STATUE_ARMOR      = 81;
    public static final int VFX_PUPPET_CORD       = 82;
    public static final int VFX_PUPPET_BURST      = 83;
    public static final int VFX_ONI_IAI           = 84;
    public static final int VFX_ONI_PARRY         = 85;
    public static final int VFX_GUARDIAN_SLASH    = 86;
    public static final int VFX_GUARDIAN_SLAM     = 87;
    public static final int VFX_GUARDIAN_SEAL_ARRAY = 88;
    public static final int VFX_GUARDIAN_PILLAR   = 89;
    public static final int VFX_GUARDIAN_PHASE    = 90;
    public static final int VFX_GUARDIAN_WEAK     = 91;
    // 3.5B6D3: Map 110 HD Combat VFX
    public static final int VFX_BAT_SONIC         = 92;
    public static final int VFX_SHELL_SLAM        = 93;
    public static final int VFX_WARDEN_SLASH      = 94;
    public static final int VFX_WARDEN_RING       = 95;
    public static final int VFX_BAT_DIVE          = 96;
    public static final int VFX_BAT_SCATTER       = 97;
    public static final int VFX_SHELL_GUARD       = 98;
    public static final int VFX_SHELL_RAM         = 99;
    public static final int VFX_WARDEN_SLASH_2    = 100;
    public static final int VFX_WARDEN_LUNGE      = 101;
    public static final int VFX_WARDEN_CHAIN_CAST = 102;
    // 3.5B6D3 Fix4: Seal Puppet blade trails & Oni Sword Wave impact
    public static final int VFX_PUPPET_TWIN_SLASH = 103;
    public static final int VFX_PUPPET_WHIRL_SLASH = 104;
    public static final int VFX_ONI_WAVE_IMPACT   = 105;
    // 3.5B6E1: Map 111 HD Combat VFX (106..115)
    public static final int VFX_HAWK_DIVE         = 106;
    public static final int VFX_HAWK_SWOOP        = 107;
    public static final int VFX_MWOLF_POUNCE      = 108;
    public static final int VFX_MWOLF_BITE        = 109;
    public static final int VFX_MONK_GUARD        = 110;
    public static final int VFX_MONK_SWEEP        = 111;
    public static final int VFX_MONK_SLAM         = 112;
    public static final int VFX_BLIZZARD_IAI      = 113;
    public static final int VFX_BLIZZARD_PARRY    = 114;
    public static final int VFX_BLIZZARD_GALE     = 115;
    // v0.7 Dot 3.5B6E2: Map 112 Boss Soi Than HD VFX (116..125)
    public static final int VFX_WOLF_GOD_BITE     = 116;
    public static final int VFX_WOLF_GOD_CLAW     = 117;
    public static final int VFX_WOLF_GOD_POUNCE   = 118;
    public static final int VFX_WOLF_GOD_CHAIN    = 119;
    public static final int VFX_WOLF_GOD_DASH     = 120;
    public static final int VFX_WOLF_GOD_FANG     = 121;
    public static final int VFX_WOLF_GOD_HOWL     = 122;
    public static final int VFX_WOLF_GOD_CLONE    = 123;
    public static final int VFX_WOLF_GOD_FISSURE  = 124;
    public static final int VFX_WOLF_GOD_ECLIPSE  = 125;

    // 3.5B6C Fix3: Synchronized Monster Skill IDs (C++ <-> Java)
    public static final int MSKILL_NONE           = 0;
    public static final int MSKILL_WRAITH_CLAW    = 1;
    public static final int MSKILL_WRAITH_DASH    = 2;
    public static final int MSKILL_FOX_POUNCE     = 3;
    public static final int MSKILL_FOX_CLONE      = 4;
    public static final int MSKILL_FOX_DODGE      = 5;
    public static final int MSKILL_GOLEM_PUNCH    = 6;
    public static final int MSKILL_GOLEM_SLAM     = 7;
    public static final int MSKILL_GOLEM_GUARD    = 8;
    public static final int MSKILL_MASK_TRIPLE_1  = 9;
    public static final int MSKILL_MASK_TRIPLE_2  = 10;
    public static final int MSKILL_MASK_TRIPLE_3  = 11;
    public static final int MSKILL_MASK_BLINK     = 12;
    public static final int MSKILL_MASK_BLADE     = 13;
    public static final int MSKILL_MASK_COUNTER   = 14;
    public static final int MSKILL_WATER_ORB      = 15;
    public static final int MSKILL_WATER_BOLT     = 16;
    public static final int MSKILL_WATER_EVADE    = 17;
    public static final int MSKILL_FISH_LEAP      = 18;
    public static final int MSKILL_FISH_DIVE      = 19;
    public static final int MSKILL_CRYSTAL_VOLLEY = 20;
    public static final int MSKILL_CRYSTAL_SHIELD = 21;
    public static final int MSKILL_CRYSTAL_SPIKE  = 22;
    public static final int MSKILL_WARDEN_THRUST  = 23;
    public static final int MSKILL_WARDEN_SWEEP   = 24;
    public static final int MSKILL_WARDEN_PILLAR  = 25;
    public static final int MSKILL_WARDEN_WAVE    = 26;
    public static final int MSKILL_WARDEN_ARMOR   = 27;
    // 3.5B6D1: Map 108 Monster Skill IDs (28..47)
    public static final int MSKILL_EXILE_SLASH_1   = 28;
    public static final int MSKILL_EXILE_SLASH_2   = 29;
    public static final int MSKILL_EXILE_THRUST    = 30;
    public static final int MSKILL_EXILE_SHURIKEN  = 31;
    public static final int MSKILL_EXILE_DODGE     = 32;
    public static final int MSKILL_ARCHER_SHOT     = 33;
    public static final int MSKILL_ARCHER_RAIN     = 34;
    public static final int MSKILL_ARCHER_KITE     = 35;
    public static final int MSKILL_STONE_CLEAVE    = 36;
    public static final int MSKILL_STONE_STOMP     = 37;
    public static final int MSKILL_STONE_GUARD     = 38;
    public static final int MSKILL_PUPPET_SPIN     = 39;
    public static final int MSKILL_PUPPET_CHARGE   = 40;
    public static final int MSKILL_PUPPET_NEEDLE   = 41;
    public static final int MSKILL_TRAITOR_DUAL    = 42;
    public static final int MSKILL_TRAITOR_STEP    = 43;
    public static final int MSKILL_TRAITOR_FAN     = 44;
    public static final int MSKILL_TRAITOR_CLONE   = 45;
    public static final int MSKILL_TRAITOR_COUNTER = 46;
    public static final int MSKILL_TRAITOR_LANCE   = 47;
    // 3.5B6D2: Map 109 Monster & Boss Skill IDs (48..79)
    public static final int MSKILL_FOX_SPIRIT_CLAW    = 48;
    public static final int MSKILL_FOX_FIREBALL       = 49;
    public static final int MSKILL_FOX_DASH_STRIKE    = 50;
    public static final int MSKILL_FOX_BACKSTEP       = 51;
    public static final int MSKILL_MIKO_TALISMAN      = 52;
    public static final int MSKILL_MIKO_HOMING_FIRE   = 53;
    public static final int MSKILL_MIKO_BIND_CIRCLE   = 54;
    public static final int MSKILL_MIKO_TELEPORT      = 55;
    public static final int MSKILL_STATUE_HAMMER      = 56;
    public static final int MSKILL_STATUE_QUAKE       = 57;
    public static final int MSKILL_STATUE_ARMOR       = 58;
    public static final int MSKILL_STATUE_CHARGE      = 59;
    public static final int MSKILL_PUPPET_TWIN_BLADE  = 60;
    public static final int MSKILL_PUPPET_CORD_LASH   = 61;
    public static final int MSKILL_PUPPET_WHIRL_SLASH = 62;
    public static final int MSKILL_PUPPET_SPIRIT_BURST= 63;
    public static final int MSKILL_ONI_IAI_DRAW       = 64;
    public static final int MSKILL_ONI_TRIPLE_SLASH   = 65;
    public static final int MSKILL_ONI_AFTERIMAGE     = 66;
    public static final int MSKILL_ONI_SWORD_WAVE     = 67;
    public static final int MSKILL_ONI_COUNTER        = 68;
    public static final int MSKILL_ONI_PIERCE_HEART   = 69;
    public static final int MSKILL_GUARDIAN_SWEEP     = 70;
    public static final int MSKILL_GUARDIAN_SMASH     = 71;
    public static final int MSKILL_GUARDIAN_CHARGE    = 72;
    public static final int MSKILL_GUARDIAN_AEGIS     = 73;
    public static final int MSKILL_GUARDIAN_TRIPLE    = 74;
    public static final int MSKILL_GUARDIAN_RUNE_ARRAY= 75;
    public static final int MSKILL_GUARDIAN_CHAINS    = 76;
    public static final int MSKILL_GUARDIAN_EARTH_SPLIT= 77;
    public static final int MSKILL_GUARDIAN_BLOOD_PUNISH= 78;
    public static final int MSKILL_GUARDIAN_GRAND_SEAL= 79;
    // 3.5B6D3: Map 110 Monster & Elite Skill IDs (80..89)
    public static final int MSKILL_BAT_DIVE           = 80;
    public static final int MSKILL_BAT_SONIC          = 81;
    public static final int MSKILL_BAT_SCATTER        = 82;
    public static final int MSKILL_SHELL_GUARD        = 83;
    public static final int MSKILL_SHELL_RAM          = 84;
    public static final int MSKILL_SHELL_SLAM         = 85;
    public static final int MSKILL_WARDEN_DOUBLE      = 86;
    public static final int MSKILL_WARDEN_LUNGE       = 87;
    public static final int MSKILL_WARDEN_CHAIN       = 88;
    public static final int MSKILL_WARDEN_RING        = 89;
    // 3.5B6E1: Map 111 Blood Moon Mountain Skills (90..102)
    public static final int MSKILL_HAWK_DIVE          = 90;
    public static final int MSKILL_HAWK_FEATHER       = 91;
    public static final int MSKILL_HAWK_SWOOP         = 92;
    public static final int MSKILL_MWOLF_POUNCE       = 93;
    public static final int MSKILL_MWOLF_BITE         = 94;
    public static final int MSKILL_MWOLF_LEAP         = 95;
    public static final int MSKILL_MONK_GUARD         = 96;
    public static final int MSKILL_MONK_SWEEP         = 97;
    public static final int MSKILL_MONK_SLAM          = 98;
    public static final int MSKILL_BLIZZARD_IAI       = 99;
    public static final int MSKILL_BLIZZARD_DOUBLE    = 100;
    public static final int MSKILL_BLIZZARD_PARRY     = 101;
    public static final int MSKILL_BLIZZARD_GALE      = 102;
    // v0.7 Dot 3.5B6E2: Map 112 Boss Soi Than Skills (103..112)
    public static final int MSKILL_WOLF_GOD_BITE      = 103;
    public static final int MSKILL_WOLF_GOD_CLAW      = 104;
    public static final int MSKILL_WOLF_GOD_POUNCE    = 105;
    public static final int MSKILL_WOLF_GOD_CHAIN     = 106;
    public static final int MSKILL_WOLF_GOD_DASH      = 107;
    public static final int MSKILL_WOLF_GOD_FANG      = 108;
    public static final int MSKILL_WOLF_GOD_HOWL      = 109;
    public static final int MSKILL_WOLF_GOD_CLONE     = 110;
    public static final int MSKILL_WOLF_GOD_FISSURE   = 111;
    public static final int MSKILL_WOLF_GOD_ECLIPSE   = 112;

    public static native void nativeSetActive(boolean active);
    public static native void nativeEnterBloodForest(boolean inheritFromBase);
    public static native boolean nativeLoadMapJson(String jsonText);
    public static native boolean nativeLoadCombatJson(String jsonText);
    public static native void nativeApplySave(int[] fields);
    public static native int[] nativeExportSave();
    public static native int nativeStep(float dtSeconds, int inputMask, int viewportWidth);
    public static native int nativeInteract();
    public static native boolean nativeRespawn();
    public static native int[] nativeGetRenderData();
    public static native int nativeFillRenderData(int[] outBuf);


    // v0.7 Dot 3.5B5: On-demand RPG Inventory, Equipment, Enhancement & Loot JNI API
    public static native boolean nativeLoadRpgConfigs(String itemsJson, String equipJson,
                                                      String setsJson, String enhanceJson, String lootJson);
    public static native String nativeExportRpgJson();
    public static native boolean nativeImportRpgJson(String jsonText);
    public static native String nativeGetRpgStatsJson();
    public static native void nativeFillVisualState(int[] out6);
    public static native boolean nativeRpgEquip(int uid);
    public static native boolean nativeRpgUnequip(int slot);
    public static native boolean nativeRpgUseItem(int uid);
    public static native void nativeApplyUnifiedPotionResult(int newHp, int newMp, String consumedId, int totalHpPots, int totalMpPots);
    public static native String nativeRpgEnhance(boolean isEquipped, int targetId);
    public static native String nativeRpgSalvage(int uid);
    public static native boolean nativeRpgToggleLock(boolean isEquipped, int targetId);
    public static native void nativeRpgSort();
    public static native int nativeRpgClaimPending();
    public static native boolean nativeRpgToggleVisuals();
    public static native String nativeConsumeRecentRewardsJson();

    // v0.7 Dot 3.5B6A: World Engine & Akane Shop JNI API
    public static native boolean nativeLoadWorldManifest(String jsonText);
    public static native boolean nativeRegisterWorldMap(String jsonText);
    public static native boolean nativeLoadAkaneShop(String jsonText);
    public static native boolean nativeEnterWorldMap(int mapId, String portalId);
    public static native String nativeExportWorldProgressJson();
    public static native boolean nativeImportWorldProgressJson(String jsonText);
    public static native String nativeGetWorldMapStateJson();
    public static native String nativeGetActiveMapStateJson();
    public static native String nativeGetAkaneShopJson();
    public static native String nativeShopBuyItem(String itemId);

    // v0.7 Dot 3.5B6B: 2D Multi-Layer Terrain, Vertical Camera, Mechanisms & Sub-Boss JNI API
    public static native boolean nativeFillCameraAndWorld(int[] out12);
    public static native int nativeFillDynamicWorld(int[] outBuf);
    public static native void nativeSetUiPaused(boolean paused);
    public static native void nativeSkipCutscene();
    public static native String nativeGetCaveMapJson();


    // v0.7 Dot 3.6C: Story & Quest System JNI API
    public static native boolean nativeLoadQuestConfigs(String questsJson, String cutscenesJson);
    public static native boolean nativeAppendQuestConfigs(String questsJson, String cutscenesJson);
    public static native String nativeExportQuestSaveJson();
    public static native boolean nativeImportQuestSaveJson(String jsonText);
    public static native String nativeGetQuestUiSnapshotJson();
    public static native String nativeQuestAccept(String questId);
    public static native String nativeQuestDeliverItem(String questId, String stepId, String npcId);
    public static native String nativeQuestClaimReward(String questId);
    public static native String nativeQuestCompleteCutscene(String cutsceneId, boolean skipped);
    public static native boolean nativeQuestSetTracked(String questId);

    // 4.0CDE Fix5 (BUG-40CDE-F4-02 & BUG-40CDE-F4-03): Arena exit HP/MP sync & gameplay skill unlock context
    public static native void nativeSyncHeroFromTrialArena(int hp, int mp, int returnMapId, int returnX, int returnY, boolean heroDead);
    public static native int nativeFillSkillUnlockContext(int[] outCtx8);

    private NativeExpansion() {}
}
