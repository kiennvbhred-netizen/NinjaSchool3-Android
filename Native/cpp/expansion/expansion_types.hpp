#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ns3exp {

static constexpr float FIXED_DT = 1.0f / 60.0f;
static constexpr float MAX_DT = 0.05f;

// Input bitmask passed from Java Controls / CombatControls -> C++
enum InputBits : int32_t {
    IN_LEFT     = 1 << 0,
    IN_RIGHT    = 1 << 1,
    IN_UP       = 1 << 2,
    IN_DOWN     = 1 << 3,
    IN_ATTACK   = 1 << 4,
    IN_JUMP     = 1 << 5,
    IN_SKILL    = 1 << 6,   // legacy fallback -> Skill 1
    IN_INTERACT = 1 << 7,
    IN_HP_POT   = 1 << 8,
    IN_MP_POT   = 1 << 9,
    IN_DASH     = 1 << 10,
    IN_SKILL1   = 1 << 11,  // Key 1: Loi Dinh Tram
    IN_SKILL2   = 1 << 12,  // Key 3: Hoa Long Kiem
    IN_SKILL3   = 1 << 13,  // Key 7: Anh Phan Than
    IN_SKILL4   = 1 << 14   // Key 9: Huyet Nguyet Tram
};

// Events returned to Java UI/Host
enum WorldEvent : int32_t {
    EV_NONE             = 0,
    EV_RETURN_BASE      = 1,
    EV_OPEN_DIALOGUE    = 2,
    EV_CHEST_OPENED     = 3,
    EV_SHRINE_SAVED     = 4,
    EV_BOSS_DEFEATED    = 5,
    EV_PLAYER_RESPAWN   = 6,
    EV_PLAYER_DEFEATED  = 7,
    EV_PERFECT_DODGE    = 8,
    EV_AWAKENING_START  = 9
};

// Entity kinds
enum EntityType : int32_t {
    ENT_MOB_WOLF         = 1,
    ENT_MOB_WISP         = 2,
    ENT_MINI_BOSS_WOLF   = 3,
    ENT_MOB_SHADOW_NINJA = 4,
    ENT_MOB_DEMON_SPIDER    = 5,
    ENT_MOB_SPIDERLING      = 6,
    ENT_MOB_VENOM_SPIDER    = 7,
    ENT_MOB_GUARDIAN_SPIDER = 8,
    ENT_BOSS_SPIDER_QUEEN   = 9,
    // 3.5B6C: Map 106 (Thung Lũng Sương) & Map 107 (Suối Linh Hồn)
    ENT_MOB_MIST_WRAITH     = 10,
    ENT_MOB_MIST_FOX        = 11,
    ENT_MOB_MOSS_GOLEM      = 12,
    ENT_ELITE_MIST_MASK     = 13,
    ENT_MOB_WATER_SPIRIT    = 14,
    ENT_MOB_SPIRIT_FISH     = 15,
    ENT_MOB_CRYSTAL_GUARD   = 16,
    ENT_ELITE_WATER_WARDEN  = 17,
    // 3.5B6D1: Map 108 (Phế Tích Cổ)
    ENT_MOB_EXILE_NINJA      = 18,
    ENT_MOB_RUIN_ARCHER      = 19,
    ENT_MOB_STONE_SENTINEL   = 20,
    ENT_MOB_CLOCKWORK_PUPPET = 21,
    ENT_ELITE_TRAITOR_NINJA  = 22,
    // 3.5B6D2: Map 109 (Đền Phong Ấn) & Boss Hộ Vệ Cổ Đại
    ENT_MOB_SHRINE_FOX         = 23,
    ENT_MOB_CURSED_MIKO        = 24,
    ENT_MOB_GUARDIAN_STATUE    = 25,
    ENT_MOB_SEAL_PUPPET        = 26,
    ENT_ELITE_ONI_SAMURAI      = 27,
    ENT_BOSS_ANCIENT_GUARDIAN  = 28,
    // 3.5B6D3: Map 110 Secret Cave Entities (29..31)
    ENT_MOB_QUARTZ_BAT         = 29,
    ENT_MOB_STONE_SHELL        = 30,
    ENT_ELITE_VAULT_WARDEN     = 31,
    // 3.5B6E1: Map 111 Blood Moon Mountain Entities (32..35)
    ENT_MOB_BLOOD_HAWK         = 32,
    ENT_MOB_MOUNTAIN_WOLF      = 33,
    ENT_MOB_EXILE_MONK         = 34,
    ENT_ELITE_BLIZZARD_SWORDSMAN = 35,
    // 3.5B6E2: Map 112 Boss Sói Thần (independent from legacy Blood Wolf)
    ENT_BOSS_WOLF_GOD            = 36
};

// Entity AI states (synchronized with AnimationController.java)
enum AiState : int32_t {
    AI_IDLE      = 0,
    AI_WALK      = 1,
    AI_TELEGRAPH = 2,
    AI_ATTACK    = 3,
    AI_HURT      = 4,
    AI_DEAD      = 5,
    AI_RUN       = 6,
    AI_DODGE     = 7,
    AI_BITE      = 8,
    AI_HOWL      = 9,
    AI_SUMMON    = 10,
    AI_TRANSFORM = 11,
    AI_WEAKENED  = 12,
    AI_ULT_CHARGE = 13,
    AI_ULT_BLAST    = 14,
    AI_CEILING_IDLE = 15,
    AI_DROP_ATTACK  = 16,
    AI_GUARD        = 17
};

// Hero animation states (14 animations defined in animations/hero.json)
enum HeroAnimState : int32_t {
    HERO_IDLE    = 0,
    HERO_RUN     = 1,
    HERO_JUMP    = 2,
    HERO_FALL    = 3,
    HERO_LAND    = 4,
    HERO_ATK1    = 5,
    HERO_ATK2    = 6,
    HERO_ATK3    = 7,
    HERO_AIR_ATK = 8,
    HERO_DASH    = 9,
    HERO_HURT    = 10,
    HERO_DEATH   = 11,
    HERO_CAST    = 12,
    HERO_CROUCH  = 13
};

// Projectile visual kinds
enum ProjectileKind : int32_t {
    PROJ_HERO_SKILL     = 0,
    PROJ_WISP_VENOM     = 1,
    PROJ_NINJA_SHURIKEN = 2,
    PROJ_SPIDER_WEB     = 3,
    PROJ_FIRE_DRAGON    = 4,
    PROJ_BLOOD_CRESCENT = 5,
    PROJ_BOSS_WAVE      = 6,
    PROJ_BOSS_CLAW      = 7,
    PROJ_QUEEN_VENOM    = 8,
    PROJ_MIST_SLASH     = 9,
    PROJ_WATER_ORB      = 10,
    PROJ_CRYSTAL_SHARD  = 11,
    PROJ_SHOCKWAVE      = 12,
    PROJ_WATER_BOLT     = 13,
    PROJ_TIDAL_WAVE     = 14,
    // 3.5B6D1: Map 108 projectiles
    PROJ_RUIN_ARROW     = 15,
    PROJ_DART_TRAP      = 16,
    PROJ_POISON_NEEDLE  = 17,
    PROJ_TRAITOR_FAN    = 18,
    // 3.5B6D2: Map 109 projectiles
    PROJ_FOX_FIRE       = 19,
    PROJ_MIKO_TALISMAN  = 20,
    PROJ_MIKO_HOMING    = 21,
    PROJ_MIKO_BIND      = 22,
    PROJ_PUPPET_CORD    = 23,
    PROJ_ONI_WAVE       = 24,
    PROJ_GUARDIAN_CHAIN = 25,
    PROJ_GUARDIAN_SHOCK = 26,
    // 3.5B6D3: Map 110 Projectiles (27..29)
    PROJ_BAT_SONIC      = 27,
    PROJ_BAT_SHARD      = 28,
    PROJ_WARDEN_CHAIN   = 29,
    // 3.5B6E1: Map 111 Projectiles (30..32)
    PROJ_HAWK_FEATHER   = 30,
    PROJ_MONK_SHOCK     = 31,
    PROJ_BLIZZARD_WAVE  = 32,
    // 3.5B6E2: Map 112 Boss Sói Thần Projectiles (33..36)
    PROJ_WOLF_GOD_FANG  = 33,
    PROJ_WOLF_GOD_WAVE  = 34,
    PROJ_WOLF_GOD_CLONE = 35,
    PROJ_WOLF_GOD_CHAIN = 36
};

// Damage popup color/type codes (Section X)
enum PopupKind : int32_t {
    POPUP_NORMAL        = 0, // White
    POPUP_CRIT          = 1, // Gold
    POPUP_PLAYER_TAKEN  = 2, // Red
    POPUP_HEAL          = 3, // Green
    POPUP_MP_RESTORE    = 4, // Blue
    POPUP_SKILL         = 5, // Purple
    POPUP_PERFECT_DODGE = 6, // Cyan banner text "Né hoàn hảo"
    POPUP_BURN          = 7, // Orange burn tick
    POPUP_POISON        = 8  // Purple poison tick
};

// Visual combat effect kinds emitted to Java CombatRenderer / SkillRenderer
enum VfxKind : int32_t {
    VFX_SLASH_1       = 1,
    VFX_SLASH_2       = 2,
    VFX_SLASH_3       = 3,
    VFX_AIR_RING      = 4,
    VFX_LAND_SHOCK    = 5,
    VFX_LIGHTNING     = 6,
    VFX_CLONE_SMOKE   = 7,
    VFX_BLOOD_NOVA    = 8,
    VFX_FIRE_EXPLODE     = 9,
    VFX_AIR_SLASH        = 10,
    VFX_ULT_SLASH_1      = 11,
    VFX_ULT_SLASH_2      = 12,
    VFX_ULT_SLASH_3      = 13,
    VFX_ULT_SLASH_4      = 14,
    VFX_ULT_SLASH_5      = 15,
    VFX_CLONE_EXPIRE     = 16,
    VFX_CLONE_SLASH      = 17,
    VFX_HIT_NORMAL       = 18,
    VFX_HIT_CRIT         = 19,
    VFX_HIT_KILL         = 20,
    VFX_LIFESTEAL        = 21,
    VFX_FIRE_HIT         = 22,
    VFX_LIGHTNING_CAST   = 23,
    VFX_PERFECT_DODGE_FX = 24,
    VFX_ULT_CAST         = 25,
    // v0.7 Dot 3.5B4B: Monster, Boss Phase, Ultimate Pillar & Death VFX
    VFX_WOLF_CLAW        = 26,
    VFX_WOLF_DEATH       = 27,
    VFX_WISP_EXPLODE     = 28,
    VFX_WISP_DEATH       = 29,
    VFX_NINJA_SLASH      = 30,
    VFX_NINJA_SMOKE      = 31,
    VFX_SPIDER_WEB_HIT   = 32,
    VFX_SPIDER_DEATH     = 33,
    VFX_BOSS_PHASE2      = 34,
    VFX_BOSS_PHASE3      = 35,
    VFX_BOSS_ULT_PILLAR  = 36,
    VFX_BOSS_DEATH       = 37,
    VFX_BOSS_SUMMON_WOLF  = 38,
    VFX_QUEEN_WEB_BIND    = 39,
    VFX_QUEEN_POISON_ORB  = 40,
    VFX_QUEEN_POISON_CLOUD = 41,
    VFX_QUEEN_CLAW_SLASH  = 42,
    VFX_QUEEN_DROP_WARN   = 43,
    VFX_QUEEN_ULT_WEB     = 44,
    VFX_QUEEN_PHASE       = 45,
    VFX_QUEEN_DEATH       = 46,
    VFX_MIST_BELL_WAVE    = 47,
    VFX_WATER_SPLASH      = 48,
    VFX_CRYSTAL_BEAM      = 49,
    VFX_MIST_BLINK        = 50,
    VFX_GROUND_SLAM       = 51,
    // 3.5B6C Fix3: Dedicated HD Monster Combat VFX
    VFX_MIST_CLAW         = 52,
    VFX_MIST_CLONE        = 53,
    VFX_EARTH_CRACK       = 54,
    VFX_WEAK_CORE         = 55,
    VFX_MIST_COMBO        = 56,
    VFX_WATER_PILLAR      = 57,
    VFX_WATER_SWEEP       = 58,
    VFX_WATER_ARMOR       = 59,
    VFX_CRYSTAL_SPIKE     = 60,
    VFX_CRYSTAL_SHIELD    = 61,
    VFX_CRYSTAL_SHATTER   = 62,
    VFX_FOX_POUNCE        = 63,
    // 3.5B6D1: Map 108 HD Combat VFX
    VFX_EXILE_SLASH       = 64,
    VFX_ARROW_RAIN        = 65,
    VFX_STONE_CLEAVE      = 66,
    VFX_STONE_STOMP       = 67,
    VFX_STONE_AWAKEN      = 68,
    VFX_PUPPET_SPIN       = 69,
    VFX_PUPPET_STEAM      = 70,
    VFX_TRAITOR_CROSS     = 71,
    VFX_TRAITOR_STEP      = 72,
    VFX_TRAITOR_CLONE     = 73,
    VFX_TRAITOR_PARRY     = 74,
    VFX_TRAITOR_LANCE     = 75,
    // 3.5B6D2: Map 109 & Boss Hộ Vệ Cổ Đại HD VFX (16-cell atlas)
    VFX_FOX_CLAW          = 76,
    VFX_FOX_FIRE          = 77,
    VFX_MIKO_SEAL         = 78,
    VFX_MIKO_BLINK        = 79,
    VFX_STATUE_HAMMER     = 80,
    VFX_STATUE_ARMOR      = 81,
    VFX_PUPPET_CORD       = 82,
    VFX_PUPPET_BURST      = 83,
    VFX_ONI_IAI           = 84,
    VFX_ONI_PARRY         = 85,
    VFX_GUARDIAN_SLASH    = 86,
    VFX_GUARDIAN_SLAM     = 87,
    VFX_GUARDIAN_SEAL_ARRAY = 88,
    VFX_GUARDIAN_PILLAR   = 89,
    VFX_GUARDIAN_PHASE    = 90,
    VFX_GUARDIAN_WEAK     = 91,
    // 3.5B6D3: Map 110 Combat VFX (92..95)
    VFX_BAT_SONIC         = 92,
    VFX_SHELL_SLAM        = 93,
    VFX_WARDEN_SLASH      = 94,
    VFX_WARDEN_RING       = 95,
    VFX_BAT_DIVE          = 96,
    VFX_BAT_SCATTER       = 97,
    VFX_SHELL_GUARD       = 98,
    VFX_SHELL_RAM         = 99,
    VFX_WARDEN_SLASH_2    = 100,
    VFX_WARDEN_LUNGE      = 101,
    VFX_WARDEN_CHAIN_CAST = 102,
    // 3.5B6D3 Fix4: Seal Puppet blade trails & Oni Sword Wave impact
    VFX_PUPPET_TWIN_SLASH = 103,
    VFX_PUPPET_WHIRL_SLASH = 104,
    VFX_ONI_WAVE_IMPACT   = 105,
    // 3.5B6E1: Map 111 HD Combat VFX (106..115)
    VFX_HAWK_DIVE         = 106,
    VFX_HAWK_SWOOP        = 107,
    VFX_MWOLF_POUNCE      = 108,
    VFX_MWOLF_BITE        = 109,
    VFX_MONK_GUARD        = 110,
    VFX_MONK_SWEEP        = 111,
    VFX_MONK_SLAM         = 112,
    VFX_BLIZZARD_IAI      = 113,
    VFX_BLIZZARD_PARRY    = 114,
    VFX_BLIZZARD_GALE     = 115,
    // 3.5B6E2: Map 112 Boss Sói Thần HD VFX (116..125)
    VFX_WOLF_GOD_BITE     = 116,
    VFX_WOLF_GOD_CLAW     = 117,
    VFX_WOLF_GOD_POUNCE   = 118,
    VFX_WOLF_GOD_CHAIN    = 119,
    VFX_WOLF_GOD_DASH     = 120,
    VFX_WOLF_GOD_FANG     = 121,
    VFX_WOLF_GOD_HOWL     = 122,
    VFX_WOLF_GOD_CLONE    = 123,
    VFX_WOLF_GOD_FISSURE  = 124,
    VFX_WOLF_GOD_ECLIPSE  = 125
};

// 3.5B6C Fix3: Synchronized Monster Skill IDs (C++ <-> NativeExpansion.java)
enum MonsterSkillId : int32_t {
    MSKILL_NONE           = 0,
    MSKILL_WRAITH_CLAW    = 1,
    MSKILL_WRAITH_DASH    = 2,
    MSKILL_FOX_POUNCE     = 3,
    MSKILL_FOX_CLONE      = 4,
    MSKILL_FOX_DODGE      = 5,
    MSKILL_GOLEM_PUNCH    = 6,
    MSKILL_GOLEM_SLAM     = 7,
    MSKILL_GOLEM_GUARD    = 8,
    MSKILL_MASK_TRIPLE_1  = 9,
    MSKILL_MASK_TRIPLE_2  = 10,
    MSKILL_MASK_TRIPLE_3  = 11,
    MSKILL_MASK_BLINK     = 12,
    MSKILL_MASK_BLADE     = 13,
    MSKILL_MASK_COUNTER   = 14,
    MSKILL_WATER_ORB      = 15,
    MSKILL_WATER_BOLT     = 16,
    MSKILL_WATER_EVADE    = 17,
    MSKILL_FISH_LEAP      = 18,
    MSKILL_FISH_DIVE      = 19,
    MSKILL_CRYSTAL_VOLLEY = 20,
    MSKILL_CRYSTAL_SHIELD = 21,
    MSKILL_CRYSTAL_SPIKE  = 22,
    MSKILL_WARDEN_THRUST  = 23,
    MSKILL_WARDEN_SWEEP   = 24,
    MSKILL_WARDEN_PILLAR  = 25,
    MSKILL_WARDEN_WAVE    = 26,
    MSKILL_WARDEN_ARMOR   = 27,
    // 3.5B6D1: Map 108 Monster Skills (28..47)
    MSKILL_EXILE_SLASH_1   = 28,
    MSKILL_EXILE_SLASH_2   = 29,
    MSKILL_EXILE_THRUST    = 30,
    MSKILL_EXILE_SHURIKEN  = 31,
    MSKILL_EXILE_DODGE     = 32,
    MSKILL_ARCHER_SHOT     = 33,
    MSKILL_ARCHER_RAIN     = 34,
    MSKILL_ARCHER_KITE     = 35,
    MSKILL_STONE_CLEAVE    = 36,
    MSKILL_STONE_STOMP     = 37,
    MSKILL_STONE_GUARD     = 38,
    MSKILL_PUPPET_SPIN     = 39,
    MSKILL_PUPPET_CHARGE   = 40,
    MSKILL_PUPPET_NEEDLE   = 41,
    MSKILL_TRAITOR_DUAL    = 42,
    MSKILL_TRAITOR_STEP    = 43,
    MSKILL_TRAITOR_FAN     = 44,
    MSKILL_TRAITOR_CLONE   = 45,
    MSKILL_TRAITOR_COUNTER = 46,
    MSKILL_TRAITOR_LANCE   = 47,
    // 3.5B6D2: Map 109 Monster, Elite & Boss Skills (48..79)
    MSKILL_FOX_SPIRIT_CLAW       = 48,
    MSKILL_FOX_FIREBALL          = 49,
    MSKILL_FOX_DASH_STRIKE       = 50,
    MSKILL_FOX_BACKSTEP          = 51,
    MSKILL_MIKO_TALISMAN         = 52,
    MSKILL_MIKO_HOMING_FIRE      = 53,
    MSKILL_MIKO_BIND_CIRCLE      = 54,
    MSKILL_MIKO_TELEPORT         = 55,
    MSKILL_STATUE_HAMMER         = 56,
    MSKILL_STATUE_QUAKE          = 57,
    MSKILL_STATUE_ARMOR          = 58,
    MSKILL_STATUE_CHARGE         = 59,
    MSKILL_PUPPET_TWIN_BLADE     = 60,
    MSKILL_PUPPET_CORD_LASH      = 61,
    MSKILL_PUPPET_WHIRL_SLASH    = 62,
    MSKILL_PUPPET_SPIRIT_BURST   = 63,
    MSKILL_ONI_IAI_DRAW          = 64,
    MSKILL_ONI_TRIPLE_SLASH      = 65,
    MSKILL_ONI_AFTERIMAGE        = 66,
    MSKILL_ONI_SWORD_WAVE        = 67,
    MSKILL_ONI_COUNTER           = 68,
    MSKILL_ONI_PIERCE_HEART      = 69,
    MSKILL_GUARDIAN_SWEEP        = 70,
    MSKILL_GUARDIAN_SMASH        = 71,
    MSKILL_GUARDIAN_CHARGE       = 72,
    MSKILL_GUARDIAN_AEGIS        = 73,
    MSKILL_GUARDIAN_TRIPLE       = 74,
    MSKILL_GUARDIAN_RUNE_ARRAY   = 75,
    MSKILL_GUARDIAN_CHAINS       = 76,
    MSKILL_GUARDIAN_EARTH_SPLIT  = 77,
    MSKILL_GUARDIAN_BLOOD_PUNISH = 78,
    MSKILL_GUARDIAN_GRAND_SEAL   = 79,
    // 3.5B6D3: Map 110 Secret Cave Monster & Elite Skills (80..89)
    MSKILL_BAT_DIVE              = 80,
    MSKILL_BAT_SONIC             = 81,
    MSKILL_BAT_SCATTER           = 82,
    MSKILL_SHELL_GUARD           = 83,
    MSKILL_SHELL_RAM             = 84,
    MSKILL_SHELL_SLAM            = 85,
    MSKILL_WARDEN_DOUBLE         = 86,
    MSKILL_WARDEN_LUNGE          = 87,
    MSKILL_WARDEN_CHAIN          = 88,
    MSKILL_WARDEN_RING           = 89,
    // 3.5B6E1: Map 111 Blood Moon Mountain Skills (90..102)
    MSKILL_HAWK_DIVE             = 90,
    MSKILL_HAWK_FEATHER          = 91,
    MSKILL_HAWK_SWOOP            = 92,
    MSKILL_MWOLF_POUNCE          = 93,
    MSKILL_MWOLF_BITE            = 94,
    MSKILL_MWOLF_LEAP            = 95,
    MSKILL_MONK_GUARD            = 96,
    MSKILL_MONK_SWEEP            = 97,
    MSKILL_MONK_SLAM             = 98,
    MSKILL_BLIZZARD_IAI          = 99,
    MSKILL_BLIZZARD_DOUBLE       = 100,
    MSKILL_BLIZZARD_PARRY        = 101,
    MSKILL_BLIZZARD_GALE         = 102,
    // 3.5B6E2: Map 112 Boss Sói Thần Skills (103..112)
    MSKILL_WOLF_GOD_BITE         = 103,
    MSKILL_WOLF_GOD_CLAW         = 104,
    MSKILL_WOLF_GOD_POUNCE       = 105,
    MSKILL_WOLF_GOD_CHAIN        = 106,
    MSKILL_WOLF_GOD_DASH         = 107,
    MSKILL_WOLF_GOD_FANG         = 108,
    MSKILL_WOLF_GOD_HOWL         = 109,
    MSKILL_WOLF_GOD_CLONE        = 110,
    MSKILL_WOLF_GOD_FISSURE      = 111,
    MSKILL_WOLF_GOD_ECLIPSE      = 112
};

struct MonsterSkillSpec {
    int32_t skillId = MSKILL_NONE;
    float windup = 0.38f;
    float active = 0.34f;
    float recovery = 0.25f;
    float hitTime = 0.16f;
    float range = 64.0f;
    float dmgMult = 1.0f;
    float cooldown = 1.40f;
    int32_t projKind = -1;
    int32_t vfxKind = 0;
};

inline MonsterSkillSpec getMonsterSkillSpec(int32_t skillId) {
    switch (skillId) {
        case MSKILL_WRAITH_CLAW:    return {skillId, 0.36f, 0.34f, 0.22f, 0.16f, 68.0f,  1.00f, 1.35f, -1,                 VFX_MIST_CLAW};
        case MSKILL_WRAITH_DASH:    return {skillId, 0.42f, 0.38f, 0.28f, 0.18f, 128.0f, 1.15f, 2.20f, -1,                 VFX_MIST_BLINK};
        case MSKILL_FOX_POUNCE:     return {skillId, 0.34f, 0.36f, 0.20f, 0.17f, 88.0f,  1.05f, 1.20f, -1,                 VFX_FOX_POUNCE};
        case MSKILL_FOX_CLONE:      return {skillId, 0.40f, 0.36f, 0.24f, 0.18f, 150.0f, 0.90f, 2.80f, PROJ_MIST_SLASH,    VFX_MIST_CLONE};
        case MSKILL_FOX_DODGE:      return {skillId, 0.10f, 0.26f, 0.12f, 0.10f, 48.0f,  0.00f, 3.00f, -1,                 VFX_MIST_BLINK};
        case MSKILL_GOLEM_PUNCH:    return {skillId, 0.50f, 0.38f, 0.32f, 0.18f, 62.0f,  1.05f, 1.75f, -1,                 VFX_GROUND_SLAM};
        case MSKILL_GOLEM_SLAM:     return {skillId, 0.58f, 0.42f, 0.40f, 0.20f, 118.0f, 1.25f, 2.60f, PROJ_SHOCKWAVE,     VFX_EARTH_CRACK};
        case MSKILL_GOLEM_GUARD:    return {skillId, 0.15f, 0.95f, 0.20f, 0.00f, 90.0f,  0.00f, 5.50f, -1,                 VFX_EARTH_CRACK};
        case MSKILL_MASK_TRIPLE_1:  return {skillId, 0.32f, 0.30f, 0.10f, 0.14f, 68.0f,  0.90f, 0.85f, -1,                 VFX_MIST_COMBO};
        case MSKILL_MASK_TRIPLE_2:  return {skillId, 0.22f, 0.30f, 0.10f, 0.14f, 72.0f,  1.00f, 0.85f, -1,                 VFX_MIST_COMBO};
        case MSKILL_MASK_TRIPLE_3:  return {skillId, 0.28f, 0.36f, 0.28f, 0.16f, 80.0f,  1.20f, 1.85f, PROJ_MIST_SLASH,    VFX_MIST_COMBO};
        case MSKILL_MASK_BLINK:     return {skillId, 0.36f, 0.34f, 0.22f, 0.16f, 185.0f, 1.05f, 2.40f, -1,                 VFX_MIST_BLINK};
        case MSKILL_MASK_BLADE:     return {skillId, 0.42f, 0.38f, 0.26f, 0.18f, 175.0f, 1.10f, 2.20f, PROJ_MIST_SLASH,    VFX_MIST_CLAW};
        case MSKILL_MASK_COUNTER:   return {skillId, 0.22f, 0.34f, 0.24f, 0.14f, 82.0f,  1.25f, 3.80f, PROJ_MIST_SLASH,    VFX_MIST_COMBO};
        case MSKILL_WATER_ORB:      return {skillId, 0.38f, 0.34f, 0.22f, 0.16f, 168.0f, 1.00f, 1.40f, PROJ_WATER_ORB,     VFX_WATER_SPLASH};
        case MSKILL_WATER_BOLT:     return {skillId, 0.40f, 0.34f, 0.22f, 0.16f, 168.0f, 0.95f, 1.55f, PROJ_WATER_BOLT,    VFX_WATER_SWEEP};
        case MSKILL_WATER_EVADE:    return {skillId, 0.10f, 0.28f, 0.14f, 0.10f, 52.0f,  0.00f, 3.20f, -1,                 VFX_WATER_SPLASH};
        case MSKILL_FISH_LEAP:      return {skillId, 0.38f, 0.34f, 0.22f, 0.16f, 95.0f,  1.00f, 1.40f, -1,                 VFX_WATER_SPLASH};
        case MSKILL_FISH_DIVE:      return {skillId, 0.42f, 0.36f, 0.24f, 0.17f, 95.0f,  1.10f, 1.65f, -1,                 VFX_WATER_SWEEP};
        case MSKILL_CRYSTAL_VOLLEY: return {skillId, 0.42f, 0.38f, 0.26f, 0.18f, 175.0f, 0.85f, 1.85f, PROJ_CRYSTAL_SHARD, VFX_CRYSTAL_BEAM};
        case MSKILL_CRYSTAL_SHIELD: return {skillId, 0.16f, 1.10f, 0.20f, 0.00f, 120.0f, 0.00f, 4.80f, -1,                 VFX_CRYSTAL_SHIELD};
        case MSKILL_CRYSTAL_SPIKE:  return {skillId, 0.50f, 0.42f, 0.32f, 0.20f, 155.0f, 1.15f, 2.80f, -1,                 VFX_CRYSTAL_SPIKE};
        case MSKILL_WARDEN_THRUST:  return {skillId, 0.38f, 0.36f, 0.20f, 0.17f, 84.0f,  1.00f, 1.35f, -1,                 VFX_WATER_SWEEP};
        case MSKILL_WARDEN_SWEEP:   return {skillId, 0.42f, 0.40f, 0.24f, 0.18f, 135.0f, 1.05f, 1.80f, PROJ_WATER_BOLT,    VFX_WATER_SWEEP};
        case MSKILL_WARDEN_PILLAR:  return {skillId, 0.50f, 0.42f, 0.28f, 0.20f, 185.0f, 1.15f, 2.50f, -1,                 VFX_WATER_PILLAR};
        case MSKILL_WARDEN_WAVE:    return {skillId, 0.52f, 0.44f, 0.30f, 0.21f, 180.0f, 1.20f, 2.75f, PROJ_TIDAL_WAVE,    VFX_WATER_SWEEP};
        case MSKILL_WARDEN_ARMOR:   return {skillId, 0.18f, 1.15f, 0.20f, 0.00f, 140.0f, 0.00f, 5.20f, -1,                 VFX_WATER_ARMOR};
        case MSKILL_EXILE_SLASH_1:  return {skillId, 0.30f, 0.30f, 0.12f, 0.14f, 66.0f,  0.95f, 0.90f, -1,                 VFX_EXILE_SLASH};
        case MSKILL_EXILE_SLASH_2:  return {skillId, 0.22f, 0.32f, 0.22f, 0.15f, 72.0f,  1.10f, 1.45f, -1,                 VFX_EXILE_SLASH};
        case MSKILL_EXILE_THRUST:   return {skillId, 0.38f, 0.34f, 0.24f, 0.16f, 125.0f, 1.15f, 2.20f, -1,                 VFX_EXILE_SLASH};
        case MSKILL_EXILE_SHURIKEN: return {skillId, 0.34f, 0.30f, 0.20f, 0.15f, 178.0f, 0.90f, 1.95f, PROJ_NINJA_SHURIKEN,VFX_NINJA_SLASH};
        case MSKILL_EXILE_DODGE:    return {skillId, 0.08f, 0.26f, 0.12f, 0.10f, 52.0f,  0.00f, 2.80f, -1,                 VFX_NINJA_SMOKE};
        case MSKILL_ARCHER_SHOT:    return {skillId, 0.44f, 0.34f, 0.24f, 0.17f, 235.0f, 1.00f, 1.65f, PROJ_RUIN_ARROW,    0};
        case MSKILL_ARCHER_RAIN:    return {skillId, 0.56f, 0.40f, 0.30f, 0.20f, 225.0f, 1.10f, 3.40f, -1,                 VFX_ARROW_RAIN};
        case MSKILL_ARCHER_KITE:    return {skillId, 0.08f, 0.28f, 0.14f, 0.10f, 64.0f,  0.00f, 2.90f, -1,                 VFX_NINJA_SMOKE};
        case MSKILL_STONE_CLEAVE:   return {skillId, 0.56f, 0.40f, 0.38f, 0.20f, 84.0f,  1.25f, 2.10f, -1,                 VFX_STONE_CLEAVE};
        case MSKILL_STONE_STOMP:    return {skillId, 0.54f, 0.42f, 0.36f, 0.20f, 126.0f, 1.20f, 2.85f, PROJ_SHOCKWAVE,     VFX_STONE_STOMP};
        case MSKILL_STONE_GUARD:    return {skillId, 0.16f, 1.05f, 0.20f, 0.00f, 96.0f,  0.00f, 5.40f, -1,                 VFX_STONE_AWAKEN};
        case MSKILL_PUPPET_SPIN:    return {skillId, 0.36f, 0.44f, 0.26f, 0.18f, 78.0f,  1.10f, 1.85f, -1,                 VFX_PUPPET_SPIN};
        case MSKILL_PUPPET_CHARGE:  return {skillId, 0.42f, 0.40f, 0.30f, 0.18f, 148.0f, 1.20f, 2.50f, -1,                 VFX_PUPPET_SPIN};
        case MSKILL_PUPPET_NEEDLE:  return {skillId, 0.38f, 0.34f, 0.22f, 0.17f, 190.0f, 0.90f, 2.10f, PROJ_POISON_NEEDLE, VFX_PUPPET_STEAM};
        case MSKILL_TRAITOR_DUAL:   return {skillId, 0.32f, 0.36f, 0.18f, 0.15f, 78.0f,  1.05f, 1.25f, -1,                 VFX_TRAITOR_CROSS};
        case MSKILL_TRAITOR_STEP:   return {skillId, 0.34f, 0.32f, 0.20f, 0.15f, 195.0f, 1.05f, 2.40f, -1,                 VFX_TRAITOR_STEP};
        case MSKILL_TRAITOR_FAN:    return {skillId, 0.38f, 0.34f, 0.22f, 0.16f, 200.0f, 0.95f, 2.30f, PROJ_TRAITOR_FAN,   VFX_TRAITOR_CROSS};
        case MSKILL_TRAITOR_CLONE:  return {skillId, 0.46f, 0.36f, 0.26f, 0.18f, 210.0f, 0.85f, 6.20f, -1,                 VFX_TRAITOR_CLONE};
        case MSKILL_TRAITOR_COUNTER:return {skillId, 0.22f, 0.34f, 0.24f, 0.14f, 90.0f,  1.30f, 4.20f, -1,                 VFX_TRAITOR_PARRY};
        case MSKILL_TRAITOR_LANCE:        return {skillId, 0.48f, 0.40f, 0.32f, 0.19f, 185.0f, 1.35f, 3.10f, -1,                  VFX_TRAITOR_LANCE};
        // 3.5B6D2: Map 109 Monster, Elite & Boss Specs (48..79)
        case MSKILL_FOX_SPIRIT_CLAW:      return {skillId, 0.30f, 0.32f, 0.18f, 0.15f, 70.0f,  1.00f, 1.25f, -1,                  VFX_FOX_CLAW};
        case MSKILL_FOX_FIREBALL:         return {skillId, 0.36f, 0.34f, 0.22f, 0.16f, 195.0f, 0.95f, 1.85f, PROJ_FOX_FIRE,       VFX_FOX_FIRE};
        case MSKILL_FOX_DASH_STRIKE:      return {skillId, 0.38f, 0.38f, 0.24f, 0.17f, 145.0f, 1.15f, 2.30f, -1,                  VFX_FOX_CLAW};
        case MSKILL_FOX_BACKSTEP:         return {skillId, 0.08f, 0.28f, 0.12f, 0.10f, 54.0f,  0.00f, 2.80f, -1,                  VFX_MIKO_BLINK};
        case MSKILL_MIKO_TALISMAN:        return {skillId, 0.38f, 0.34f, 0.22f, 0.16f, 220.0f, 0.95f, 1.55f, PROJ_MIKO_TALISMAN,  VFX_MIKO_SEAL};
        case MSKILL_MIKO_HOMING_FIRE:     return {skillId, 0.44f, 0.36f, 0.24f, 0.18f, 240.0f, 1.05f, 2.40f, PROJ_MIKO_HOMING,    VFX_FOX_FIRE};
        case MSKILL_MIKO_BIND_CIRCLE:     return {skillId, 0.50f, 0.38f, 0.28f, 0.19f, 210.0f, 0.90f, 3.20f, PROJ_MIKO_BIND,      VFX_MIKO_SEAL};
        case MSKILL_MIKO_TELEPORT:        return {skillId, 0.10f, 0.30f, 0.16f, 0.10f, 72.0f,  0.00f, 3.10f, -1,                  VFX_MIKO_BLINK};
        case MSKILL_STATUE_HAMMER:        return {skillId, 0.54f, 0.40f, 0.36f, 0.20f, 86.0f,  1.25f, 2.10f, -1,                  VFX_STATUE_HAMMER};
        case MSKILL_STATUE_QUAKE:         return {skillId, 0.56f, 0.44f, 0.38f, 0.21f, 138.0f, 1.20f, 2.90f, PROJ_GUARDIAN_SHOCK, VFX_STATUE_HAMMER};
        case MSKILL_STATUE_ARMOR:         return {skillId, 0.16f, 1.05f, 0.20f, 0.00f, 100.0f, 0.00f, 5.20f, -1,                  VFX_STATUE_ARMOR};
        case MSKILL_STATUE_CHARGE:        return {skillId, 0.46f, 0.42f, 0.32f, 0.19f, 160.0f, 1.25f, 2.80f, -1,                  VFX_STATUE_HAMMER};
        case MSKILL_PUPPET_TWIN_BLADE:    return {skillId, 0.32f, 0.34f, 0.18f, 0.15f, 74.0f,  1.00f, 1.35f, -1,                  VFX_PUPPET_TWIN_SLASH};
        case MSKILL_PUPPET_CORD_LASH:     return {skillId, 0.38f, 0.34f, 0.22f, 0.16f, 185.0f, 0.95f, 2.00f, PROJ_PUPPET_CORD,    VFX_PUPPET_CORD};
        case MSKILL_PUPPET_WHIRL_SLASH:   return {skillId, 0.38f, 0.42f, 0.26f, 0.18f, 135.0f, 1.15f, 2.35f, -1,                  VFX_PUPPET_WHIRL_SLASH};
        case MSKILL_PUPPET_SPIRIT_BURST:  return {skillId, 0.52f, 0.40f, 0.34f, 0.20f, 128.0f, 1.25f, 3.30f, -1,                  VFX_PUPPET_BURST};
        case MSKILL_ONI_IAI_DRAW:         return {skillId, 0.38f, 0.34f, 0.24f, 0.15f, 155.0f, 1.20f, 2.10f, -1,                  VFX_ONI_IAI};
        case MSKILL_ONI_TRIPLE_SLASH:     return {skillId, 0.30f, 0.34f, 0.16f, 0.14f, 82.0f,  1.05f, 1.30f, -1,                  VFX_ONI_IAI};
        case MSKILL_ONI_AFTERIMAGE:       return {skillId, 0.28f, 0.34f, 0.20f, 0.15f, 175.0f, 1.05f, 2.45f, -1,                  VFX_MIKO_BLINK};
        case MSKILL_ONI_SWORD_WAVE:       return {skillId, 0.40f, 0.34f, 0.22f, 0.16f, 225.0f, 1.05f, 2.25f, PROJ_ONI_WAVE,       VFX_ONI_IAI};
        case MSKILL_ONI_COUNTER:          return {skillId, 0.20f, 0.36f, 0.24f, 0.14f, 92.0f,  1.30f, 4.10f, -1,                  VFX_ONI_PARRY};
        case MSKILL_ONI_PIERCE_HEART:     return {skillId, 0.48f, 0.40f, 0.32f, 0.18f, 190.0f, 1.35f, 3.20f, -1,                  VFX_ONI_IAI};
        // Boss Hộ Vệ Cổ Đại (10 skills: P1 70-73, P2 74-77, P3 78-79)
        case MSKILL_GUARDIAN_SWEEP:       return {skillId, 0.44f, 0.38f, 0.26f, 0.18f, 128.0f, 1.10f, 1.50f, -1,                  VFX_GUARDIAN_SLASH};
        case MSKILL_GUARDIAN_SMASH:       return {skillId, 0.56f, 0.42f, 0.36f, 0.20f, 118.0f, 1.25f, 2.20f, -1,                  VFX_GUARDIAN_SLAM};
        case MSKILL_GUARDIAN_CHARGE:      return {skillId, 0.50f, 0.46f, 0.32f, 0.20f, 240.0f, 1.20f, 2.80f, -1,                  VFX_GUARDIAN_SLASH};
        case MSKILL_GUARDIAN_AEGIS:       return {skillId, 0.18f, 1.25f, 0.22f, 0.00f, 140.0f, 0.00f, 5.50f, -1,                  VFX_STATUE_ARMOR};
        case MSKILL_GUARDIAN_TRIPLE:      return {skillId, 0.36f, 0.36f, 0.18f, 0.16f, 124.0f, 1.15f, 2.10f, -1,                  VFX_GUARDIAN_SLASH};
        case MSKILL_GUARDIAN_RUNE_ARRAY:  return {skillId, 0.62f, 0.44f, 0.32f, 0.22f, 340.0f, 1.10f, 3.60f, -1,                  VFX_GUARDIAN_SEAL_ARRAY};
        case MSKILL_GUARDIAN_CHAINS:      return {skillId, 0.46f, 0.38f, 0.26f, 0.18f, 320.0f, 1.05f, 2.90f, PROJ_GUARDIAN_CHAIN, VFX_GUARDIAN_SEAL_ARRAY};
        case MSKILL_GUARDIAN_EARTH_SPLIT: return {skillId, 0.60f, 0.44f, 0.40f, 0.22f, 260.0f, 1.30f, 3.40f, PROJ_GUARDIAN_SHOCK, VFX_GUARDIAN_SLAM};
        case MSKILL_GUARDIAN_BLOOD_PUNISH:return {skillId, 0.90f, 0.65f, 0.55f, 0.30f, 480.0f, 1.35f, 7.20f, -1,                  VFX_GUARDIAN_PILLAR};
        case MSKILL_GUARDIAN_GRAND_SEAL:  return {skillId, 0.95f, 0.72f, 0.60f, 0.32f, 520.0f, 1.40f, 8.00f, -1,                  VFX_GUARDIAN_SEAL_ARRAY};
        // 3.5B6D3: Map 110 Secret Cave Specs (80..89)
        case MSKILL_BAT_DIVE:             return {skillId, 0.34f, 0.36f, 0.22f, 0.16f, 145.0f, 1.05f, 1.85f, -1,                  VFX_BAT_DIVE};
        case MSKILL_BAT_SONIC:            return {skillId, 0.38f, 0.32f, 0.22f, 0.15f, 220.0f, 0.95f, 2.10f, PROJ_BAT_SONIC,      VFX_BAT_SONIC};
        case MSKILL_BAT_SCATTER:          return {skillId, 0.42f, 0.36f, 0.26f, 0.17f, 210.0f, 0.90f, 2.75f, PROJ_BAT_SHARD,      VFX_BAT_SCATTER};
        case MSKILL_SHELL_GUARD:          return {skillId, 0.14f, 1.05f, 0.20f, 0.00f, 95.0f,  0.00f, 4.80f, -1,                  VFX_SHELL_GUARD};
        case MSKILL_SHELL_RAM:            return {skillId, 0.44f, 0.42f, 0.30f, 0.18f, 170.0f, 1.20f, 2.50f, -1,                  VFX_SHELL_RAM};
        case MSKILL_SHELL_SLAM:           return {skillId, 0.54f, 0.42f, 0.36f, 0.20f, 125.0f, 1.25f, 2.95f, PROJ_SHOCKWAVE,      VFX_SHELL_SLAM};
        case MSKILL_WARDEN_DOUBLE:        return {skillId, 0.32f, 0.34f, 0.18f, 0.15f, 86.0f,  1.05f, 1.45f, -1,                  VFX_WARDEN_SLASH};
        case MSKILL_WARDEN_LUNGE:         return {skillId, 0.40f, 0.40f, 0.26f, 0.17f, 185.0f, 1.20f, 2.35f, -1,                  VFX_WARDEN_LUNGE};
        case MSKILL_WARDEN_CHAIN:         return {skillId, 0.44f, 0.36f, 0.26f, 0.17f, 240.0f, 1.05f, 2.85f, PROJ_WARDEN_CHAIN,   VFX_WARDEN_CHAIN_CAST};
        case MSKILL_WARDEN_RING:          return {skillId, 0.58f, 0.46f, 0.38f, 0.22f, 165.0f, 1.30f, 3.60f, -1,                  VFX_WARDEN_RING};
        // 3.5B6E1: Map 111 Blood Moon Mountain Skills (90..102)
        case MSKILL_HAWK_DIVE:            return {skillId, 0.38f, 0.34f, 0.24f, 0.16f, 175.0f, 1.15f, 2.25f, -1,                  VFX_HAWK_DIVE};
        case MSKILL_HAWK_FEATHER:         return {skillId, 0.36f, 0.32f, 0.22f, 0.14f, 240.0f, 0.95f, 2.40f, PROJ_HAWK_FEATHER,   VFX_HAWK_SWOOP};
        case MSKILL_HAWK_SWOOP:           return {skillId, 0.34f, 0.36f, 0.20f, 0.16f, 150.0f, 1.05f, 2.15f, -1,                  VFX_HAWK_SWOOP};
        case MSKILL_MWOLF_POUNCE:         return {skillId, 0.36f, 0.34f, 0.22f, 0.15f, 160.0f, 1.15f, 2.20f, -1,                  VFX_MWOLF_POUNCE};
        case MSKILL_MWOLF_BITE:           return {skillId, 0.28f, 0.28f, 0.18f, 0.14f, 68.0f,  1.05f, 1.55f, -1,                  VFX_MWOLF_BITE};
        case MSKILL_MWOLF_LEAP:           return {skillId, 0.32f, 0.32f, 0.22f, 0.14f, 130.0f, 0.90f, 2.60f, -1,                  VFX_MWOLF_POUNCE};
        case MSKILL_MONK_GUARD:           return {skillId, 0.24f, 0.40f, 0.18f, 0.14f, 95.0f,  0.0f,  4.40f, -1,                  VFX_MONK_GUARD};
        case MSKILL_MONK_SWEEP:           return {skillId, 0.38f, 0.36f, 0.24f, 0.16f, 92.0f,  1.15f, 2.00f, -1,                  VFX_MONK_SWEEP};
        case MSKILL_MONK_SLAM:            return {skillId, 0.52f, 0.42f, 0.32f, 0.20f, 160.0f, 1.30f, 3.10f, PROJ_MONK_SHOCK,     VFX_MONK_SLAM};
        case MSKILL_BLIZZARD_IAI:         return {skillId, 0.42f, 0.36f, 0.24f, 0.18f, 185.0f, 1.30f, 2.60f, -1,                  VFX_BLIZZARD_IAI};
        case MSKILL_BLIZZARD_DOUBLE:      return {skillId, 0.32f, 0.38f, 0.18f, 0.16f, 88.0f,  1.10f, 1.75f, -1,                  VFX_BLIZZARD_IAI};
        case MSKILL_BLIZZARD_PARRY:       return {skillId, 0.24f, 0.36f, 0.18f, 0.14f, 96.0f,  1.20f, 4.50f, -1,                  VFX_BLIZZARD_PARRY};
        case MSKILL_BLIZZARD_GALE:        return {skillId, 0.46f, 0.40f, 0.28f, 0.18f, 250.0f, 1.25f, 3.20f, PROJ_BLIZZARD_WAVE,  VFX_BLIZZARD_GALE};
        // 3.5B6E2: Boss Sói Thần (Map 112)
        case MSKILL_WOLF_GOD_BITE:        return {skillId, 0.42f, 0.34f, 0.26f, 0.16f, 118.0f, 1.10f, 1.40f, -1,                  VFX_WOLF_GOD_BITE};
        case MSKILL_WOLF_GOD_CLAW:        return {skillId, 0.38f, 0.46f, 0.28f, 0.16f, 126.0f, 0.85f, 1.65f, -1,                  VFX_WOLF_GOD_CLAW};
        case MSKILL_WOLF_GOD_POUNCE:      return {skillId, 0.44f, 0.56f, 0.32f, 0.22f, 340.0f, 1.20f, 2.20f, -1,                  VFX_WOLF_GOD_POUNCE};
        case MSKILL_WOLF_GOD_CHAIN:       return {skillId, 0.40f, 0.52f, 0.30f, 0.18f, 270.0f, 1.05f, 2.40f, PROJ_WOLF_GOD_CHAIN, VFX_WOLF_GOD_CHAIN};
        case MSKILL_WOLF_GOD_DASH:        return {skillId, 0.48f, 0.62f, 0.34f, 0.22f, 440.0f, 1.25f, 2.80f, -1,                  VFX_WOLF_GOD_DASH};
        case MSKILL_WOLF_GOD_FANG:        return {skillId, 0.42f, 0.38f, 0.28f, 0.18f, 420.0f, 1.00f, 2.50f, PROJ_WOLF_GOD_FANG,  VFX_WOLF_GOD_FANG};
        case MSKILL_WOLF_GOD_HOWL:        return {skillId, 0.46f, 0.72f, 0.34f, 0.20f, 460.0f, 1.05f, 3.00f, PROJ_WOLF_GOD_WAVE,  VFX_WOLF_GOD_HOWL};
        case MSKILL_WOLF_GOD_CLONE:       return {skillId, 0.44f, 1.25f, 0.36f, 0.22f, 520.0f, 1.00f, 3.60f, PROJ_WOLF_GOD_CLONE, VFX_WOLF_GOD_CLONE};
        case MSKILL_WOLF_GOD_FISSURE:     return {skillId, 0.50f, 1.15f, 0.38f, 0.24f, 500.0f, 1.15f, 3.40f, -1,                  VFX_WOLF_GOD_FISSURE};
        case MSKILL_WOLF_GOD_ECLIPSE:     return {skillId, 0.95f, 0.90f, 0.45f, 0.30f, 620.0f, 1.35f, 6.50f, -1,                  VFX_WOLF_GOD_ECLIPSE};
        default:                          return MonsterSkillSpec{};
    }
}

struct HeroSnapshot {
    int32_t level = 1;
    int32_t hp = 120;
    int32_t maxHp = 120;
    int32_t mp = 80;
    int32_t maxMp = 80;
    int32_t exp = 0;
    int32_t money = 0;
    int32_t weaponIdx = 0;
    int32_t hpPotions = 3;
    int32_t mpPotions = 3;
    int32_t baseMapId = 0;
    bool valid = false;
};

struct CombatStats {
    int32_t atk = 32;
    int32_t def = 10;
    float critRate = 0.16f;
    float critDamage = 1.65f;
    float attackSpeed = 1.0f;
    float moveSpeed = 116.0f;
    float dodgeRate = 0.05f;
};

struct CombatBalance {
    float hitboxW = 20.0f;
    float hitboxH = 32.0f;
    float baseAtk = 24.0f;
    float atkPerLevel = 5.5f;
    float weaponAtkBonus = 6.0f;
    float baseDef = 8.0f;
    float defPerLevel = 1.6f;
    float critRate = 0.16f;
    float critDamage = 1.65f;
    float moveSpeed = 116.0f;
    float dodgeRate = 0.05f;

    // Combo
    float comboResetSec = 0.90f;
    float inputBufferSec = 0.14f;
    float counterFadeSec = 2.0f;
    float comboMult[3] = { 1.00f, 1.25f, 1.75f };
    float comboDur[3] = { 0.28f, 0.32f, 0.45f };
    float comboHitRatio[3] = { 0.38f, 0.38f, 0.50f };
    float comboKnock[3] = { 22.0f, 46.0f, 92.0f };
    float comboStun[3] = { 0.0f, 0.0f, 0.45f };
    float comboHitStop[3] = { 0.035f, 0.045f, 0.080f };
    float airAtkMult = 1.10f;
    float airAtkDur = 0.32f;
    float plungeMult = 1.45f;
    float plungeRadius = 54.0f;

    // Movement / Dodge
    float dashDistance = 80.0f;
    float dashDuration = 0.20f;
    float dashCooldown = 1.20f;
    float dashIFrameSec = 0.12f;
    int32_t maxAirDashes = 1;
    float doubleJumpVelY = -252.0f;
    float perfectDodgeWindow = 0.18f;
    float perfectDodgeSlowSec = 0.25f;
    float perfectDodgeSlowScale = 0.35f;
    float perfectDodgeMpPct = 0.12f;
    float perfectDodgeNextDmgBonus = 0.30f;

    // Rage & Awakening
    int32_t rageMax = 100;
    int32_t rageOnHit = 3;
    int32_t rageOnKill = 8;
    int32_t rageOnPerfectDodge = 12;
    int32_t rageOnTakeDmg = 4;
    float rageMultiHitCd = 0.18f;
    float awakeningDur = 8.0f;
    float awakeningAtkSpdBonus = 0.20f;
    float awakeningMoveSpdBonus = 0.15f;
    float awakeningLifesteal = 0.05f;

    // Scaling targets
    float normalMobHits = 4.5f;
    float eliteMobHits = 11.0f;
    float bossTargetTtk = 65.0f;
    float normalMobDmgPct = 0.04f;
    float eliteMobDmgPct = 0.065f;
    float bossNormalDmgPct = 0.08f;
    float bossUltDmgPct = 0.20f;
    float defMitigationK = 100.0f;

    // Boss arena & phase thresholds
    float bossArenaMinX = 3420.0f;
    float bossArenaMaxX = 4080.0f;
    float bossPhase2Ratio = 0.70f;
    float bossPhase3Ratio = 0.30f;
    int32_t bossMaxSummons = 3;
    float bossUltWarnSec = 1.50f;
    float bossUltWeakSec = 2.00f;
    float bossUltSafeGap = 74.0f;

    // Death & Respawn
    float deathAnimSec = 1.10f;
    float respawnInvulnSec = 2.00f;
};

struct Platform {
    float x = 0.0f;
    float y = 0.0f;
    float w = 72.0f;
    int32_t tile = 2;
};

struct TerrainSegment {
    float x0 = 0.0f;
    float x1 = 4200.0f;
    float y = 192.0f;
    bool water = false;
};

struct ShrinePoint {
    float x = 220.0f;
    float y = 192.0f;
};

struct ZoneSpan {
    int32_t id = 1;
    float x0 = 0.0f;
    float x1 = 840.0f;
};

struct Entity {
    int32_t id = 0;
    int32_t type = ENT_MOB_WOLF;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float homeX = 0.0f;
    float homeY = 0.0f;
    float w = 24.0f;
    float h = 24.0f;
    int32_t hp = 100;
    int32_t maxHp = 100;
    int32_t atk = 12;
    int32_t def = 4;
    int32_t expReward = 40;
    int32_t moneyReward = 20;
    int32_t facing = -1;
    int32_t state = AI_IDLE;
    int32_t phase = 1;
    int32_t animFrame = 0;
    float animTimer = 0.0f;
    float stateTimer = 0.0f;
    float attackCd = 1.0f;
    float summonCd = 6.0f;
    float dodgeCd = 2.5f;
    float hurtTimer = 0.0f;
    float deathTimer = 0.0f;
    float respawnTimer = 0.0f;
    bool hitApplied = false;
    bool summoned = false;
    bool alive = true;
    bool rewardGranted = false;

    // Status effects on entity
    float stunTimer = 0.0f;
    float burnTimer = 0.0f;
    float burnTickAcc = 0.0f;
    int32_t burnDmgPerTick = 0;
    float slowTimer = 0.0f;
    float weakenedTimer = 0.0f;

    // Boss-specific state machine fields
    bool phase2Triggered = false;
    bool phase3Triggered = false;
    int32_t bossPatternStep = 0;
    int32_t guardianUltStep = 0;
    int32_t bossPounceChain = 0;
    float bossWaveCd = 3.5f;
    float bossUltCd = 10.0f;
    float bossDangerCd = 5.0f;

    // 3.5B6C Fix3: Monster combat skill & guard state
    int32_t activeSkillId = MSKILL_NONE;
    float guardTimer = 0.0f;
    float skillCd[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool counterReady = false;
    int32_t comboStage = 0;
    // 3.5B6E2: Boss Sói Thần state fields
    int32_t wolfUltStep = 0;
    float lockedTargetX = 0.0f;
    float subHitTimer = 0.0f;
};

struct ShadowClone {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    int32_t facing = 1;
    int32_t animState = HERO_IDLE;
    float life = 0.0f;
    float maxLife = 6.0f;
    float attackCd = 0.4f;
    float attackTimer = 0.0f;
    bool hitApplied = false;
    bool onGround = true;
    int32_t atk = 12;
};

struct DangerZone {
    float x0 = 0.0f;
    float x1 = 0.0f;
    float y = 192.0f;
    float timer = 0.0f;
    float maxTimer = 1.5f;
    int32_t dmg = 40;
    bool exploded = false;
    bool isUlt = false;
    int32_t impactVfx = 0; // 0 preserves the existing boss effect.
};

struct Projectile {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    int32_t dmg = 10;
    int32_t color = 0xffa3ff76;
    int32_t kind = PROJ_HERO_SKILL;
    bool fromPlayer = false;
    bool piercing = false;
    int32_t remainingHits = 1;
    float hitIntervalTimer = 0.0f;
    float burnSec = 0.0f;
    int32_t burnDmg = 0;
    int32_t lastHitEntityId = -1;
    int32_t ownerId = -1;
    float originX = 0.0f;
    float originY = 0.0f;
    bool retracting = false;
};

struct CombatVfx {
    int32_t kind = VFX_SLASH_1;
    float x = 0.0f;
    float y = 0.0f;
    int32_t facing = 1;
    float timer = 0.0f;
    float duration = 0.25f;
};

struct Afterimage {
    float x = 0.0f;
    float y = 0.0f;
    int32_t facing = 1;
    int32_t animState = HERO_DASH;
    float alpha = 1.0f;
    int32_t colorTint = 0xff7ce8ff;
};

struct LootOrb {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 1.5f;
    int32_t kind = 0; // 0 = gold, 1 = exp
};

struct DamagePopup {
    float x = 0.0f;
    float y = 0.0f;
    float life = 0.0f;
    int32_t value = 0;
    int32_t kind = POPUP_NORMAL;
};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    float size = 2.0f;
    int32_t color = 0xfff43f5e;
};

struct SaveState {
    int32_t schemaVersion = 1;
    int32_t mapId = 100;
    float playerX = 96.0f;
    float playerY = 192.0f;
    float respawnX = 220.0f;
    float respawnY = 192.0f;
    int32_t level = 1;
    int32_t hp = 120;
    int32_t maxHp = 120;
    int32_t mp = 80;
    int32_t maxMp = 80;
    int32_t exp = 0;
    int32_t money = 0;
    int32_t hpPotions = 3;
    int32_t mpPotions = 3;
    bool chestOpened = false;
    bool bossDefeated = false;
    int32_t killCount = 0;
};

} // namespace ns3exp
