package local.ns3.expansion;

import android.util.SparseArray;

/**
 * Maps C++17 engine states, active monster skill IDs & boss phases to JSON animation clips for Hero,
 * Monsters, Elites, Bosses (Phases 1/2/3) and NPC, reusing SpriteAnimator instances per entity ID (zero GC).
 */
public final class AnimationController {
    private static final String[] HERO_CLIPS = {
        "idle", "run", "jump", "fall", "land",
        "attack1", "attack2", "attack3", "air_attack",
        "dash", "hurt", "death", "cast", "crouch"
    };

    private final AnimationRegistry registry;
    public final SpriteAnimator heroAnim = new SpriteAnimator();
    public final SpriteAnimator npcAnim = new SpriteAnimator();
    private final SparseArray<SpriteAnimator> entityAnims = new SparseArray<>(24);

    private float npcBlinkTimer = 2.8f;

    public AnimationController(AnimationRegistry registry) {
        this.registry = registry;
    }

    public void reset() {
        entityAnims.clear();
        heroAnim.play(registry.getClip("hero", "idle"), true);
        npcAnim.play(registry.getClip("npc", "idle"), true);
        npcBlinkTimer = 2.8f;
    }

    public void updateHero(int heroState, float dt) {
        int s = (heroState >= 0 && heroState < HERO_CLIPS.length) ? heroState : 0;
        AnimationRegistry.AnimClip clip = registry.getClip("hero", HERO_CLIPS[s]);
        heroAnim.play(clip, false);
        heroAnim.update(dt);
    }

    public void updateNpc(boolean talking, float dt) {
        if (talking) {
            npcAnim.play(registry.getClip("npc", "talk"), false);
        } else {
            npcBlinkTimer -= dt;
            if (npcBlinkTimer <= 0f) {
                npcAnim.play(registry.getClip("npc", "blink"), true);
                npcBlinkTimer = 3.4f;
            } else if (npcAnim.getClip() != null && "blink".equals(npcAnim.getClip().name) && npcAnim.isFinished()) {
                npcAnim.play(registry.getClip("npc", "idle"), false);
            } else if (npcAnim.getClip() == null || "talk".equals(npcAnim.getClip().name)) {
                npcAnim.play(registry.getClip("npc", "idle"), false);
            }
        }
        npcAnim.update(dt);
    }

    public SpriteAnimator updateEntity(int entityId, int entityType, int aiState, boolean hurt, float dt, boolean visibleOnScreen) {
        return updateEntity(entityId, entityType, aiState, 1, NativeExpansion.MSKILL_NONE, hurt, dt, visibleOnScreen);
    }

    public SpriteAnimator updateEntity(int entityId, int entityType, int aiState, int phase, boolean hurt, float dt, boolean visibleOnScreen) {
        return updateEntity(entityId, entityType, aiState, phase, NativeExpansion.MSKILL_NONE, hurt, dt, visibleOnScreen);
    }

    public SpriteAnimator updateEntity(int entityId, int entityType, int aiState, int phase, int activeSkillId,
                                       boolean hurt, float dt, boolean visibleOnScreen) {
        SpriteAnimator anim = entityAnims.get(entityId);
        if (anim == null) {
            anim = new SpriteAnimator();
            entityAnims.put(entityId, anim);
        }
        if (!visibleOnScreen) return anim;

        String key;
        if (entityType == NativeExpansion.ENT_MINI_BOSS_WOLF) {
            int artPhase = phase;
            if (aiState == NativeExpansion.AI_TRANSFORM && phase == 2) artPhase = 1;
            else if (aiState == NativeExpansion.AI_TRANSFORM && phase == 3) artPhase = 2;
            key = AnimationRegistry.bossPhaseKey(artPhase);
        } else if (entityType == NativeExpansion.ENT_BOSS_SPIDER_QUEEN) {
            int artPhase = phase;
            if (aiState == NativeExpansion.AI_TRANSFORM && phase == 2) artPhase = 1;
            else if (aiState == NativeExpansion.AI_TRANSFORM && phase == 3) artPhase = 2;
            registry.ensureSpiderQueenPhaseLoaded(artPhase);
            key = AnimationRegistry.spiderQueenPhaseKey(artPhase);
        } else if (entityType == NativeExpansion.ENT_BOSS_WOLF_GOD) {
            int p = Math.max(1, Math.min(3, phase & 0x0F));
            registry.ensureWolfGodPhaseLoaded(p);
            key = AnimationRegistry.wolfGodPhaseKey(p);
        } else if (entityType == NativeExpansion.ENT_BOSS_ANCIENT_GUARDIAN) {
            int realPhase = phase & 0x0F;
            int artPhase = realPhase;
            if (aiState == NativeExpansion.AI_TRANSFORM && realPhase == 2) artPhase = 1;
            else if (aiState == NativeExpansion.AI_TRANSFORM && realPhase == 3) artPhase = 2;
            registry.ensureAncientGuardianPhaseLoaded(artPhase);
            key = AnimationRegistry.ancientGuardianPhaseKey(artPhase);
        } else {
            key = entityKey(entityType);
        }
        String clipName = mapClipName(entityType, aiState, phase, activeSkillId, hurt);
        anim.play(registry.getClip(key, clipName), false);
        anim.update(dt);
        return anim;
    }

    public static String entityKey(int entityType) {
        switch (entityType) {
            case NativeExpansion.ENT_MOB_WOLF:            return "wolf";
            case NativeExpansion.ENT_MOB_WISP:            return "wisp";
            case NativeExpansion.ENT_MINI_BOSS_WOLF:      return "boss_blood_wolf_p1";
            case NativeExpansion.ENT_MOB_SHADOW_NINJA:    return "shadow_ninja";
            case NativeExpansion.ENT_MOB_DEMON_SPIDER:    return "demon_spider";
            case NativeExpansion.ENT_MOB_SPIDERLING:      return "spiderling";
            case NativeExpansion.ENT_MOB_VENOM_SPIDER:    return "venom_spider";
            case NativeExpansion.ENT_MOB_GUARDIAN_SPIDER: return "guardian_spider";
            case NativeExpansion.ENT_BOSS_SPIDER_QUEEN:   return "boss_spider_queen_p1";
            case NativeExpansion.ENT_MOB_MIST_WRAITH:     return "mist_wraith";
            case NativeExpansion.ENT_MOB_MIST_FOX:        return "mist_fox";
            case NativeExpansion.ENT_MOB_MOSS_GOLEM:      return "moss_golem";
            case NativeExpansion.ENT_ELITE_MIST_MASK:     return "elite_mist_mask";
            case NativeExpansion.ENT_MOB_WATER_SPIRIT:    return "water_spirit";
            case NativeExpansion.ENT_MOB_SPIRIT_FISH:     return "spirit_fish";
            case NativeExpansion.ENT_MOB_CRYSTAL_GUARD:   return "crystal_guard";
            case NativeExpansion.ENT_ELITE_WATER_WARDEN:  return "elite_water_warden";
            case NativeExpansion.ENT_MOB_EXILE_NINJA:     return "exile_ninja";
            case NativeExpansion.ENT_MOB_RUIN_ARCHER:     return "ruin_archer";
            case NativeExpansion.ENT_MOB_STONE_SENTINEL:  return "stone_sentinel";
            case NativeExpansion.ENT_MOB_CLOCKWORK_PUPPET:return "clockwork_puppet";
            case NativeExpansion.ENT_ELITE_TRAITOR_NINJA: return "elite_traitor_ninja";
            case NativeExpansion.ENT_MOB_SHRINE_FOX:        return "shrine_fox";
            case NativeExpansion.ENT_MOB_CURSED_MIKO:       return "cursed_miko";
            case NativeExpansion.ENT_MOB_GUARDIAN_STATUE:   return "guardian_statue";
            case NativeExpansion.ENT_MOB_SEAL_PUPPET:       return "seal_puppet";
            case NativeExpansion.ENT_ELITE_ONI_SAMURAI:     return "elite_oni_samurai";
            case NativeExpansion.ENT_BOSS_ANCIENT_GUARDIAN: return "boss_ancient_guardian_p1";
            case NativeExpansion.ENT_MOB_QUARTZ_BAT:        return "quartz_bat";
            case NativeExpansion.ENT_MOB_STONE_SHELL:       return "stone_shell";
            case NativeExpansion.ENT_ELITE_VAULT_WARDEN:    return "elite_vault_warden";
            case NativeExpansion.ENT_MOB_BLOOD_HAWK:        return "blood_hawk";
            case NativeExpansion.ENT_MOB_MOUNTAIN_WOLF:     return "mountain_wolf";
            case NativeExpansion.ENT_MOB_EXILE_MONK:        return "exile_monk";
            case NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN: return "elite_blizzard_swordsman";
            case NativeExpansion.ENT_BOSS_WOLF_GOD: return "boss_wolf_god_p1";
            default:                                      return "wolf";
        }
    }

    public static String mapClipName(int type, int st, int phase, int activeSkillId, boolean hurt) {
        if (st == NativeExpansion.AI_DEAD) {
            return "death";
        }
        if (hurt && st != NativeExpansion.AI_TRANSFORM && st != NativeExpansion.AI_ATTACK
                && st != NativeExpansion.AI_ULT_CHARGE && st != NativeExpansion.AI_ULT_BLAST
                && st != NativeExpansion.AI_GUARD) {
            return "hurt";
        }
        switch (type) {
            case NativeExpansion.ENT_MOB_WOLF:
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK)    return "attack";
                if (st == NativeExpansion.AI_BITE)      return "bite";
                if (st == NativeExpansion.AI_RUN)       return "run";
                if (st == NativeExpansion.AI_WALK)      return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_WISP:
                if (st == NativeExpansion.AI_TELEGRAPH) return "charge";
                if (st == NativeExpansion.AI_ATTACK)    return "cast";
                if (st == NativeExpansion.AI_WALK || st == NativeExpansion.AI_RUN) return "move";
                return "float";
            case NativeExpansion.ENT_MOB_SHADOW_NINJA:
                if (st == NativeExpansion.AI_DODGE)     return "dodge";
                if (st == NativeExpansion.AI_BITE)      return "slash";
                if (st == NativeExpansion.AI_ATTACK)    return "throw";
                if (st == NativeExpansion.AI_TELEGRAPH) return "jump";
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "run";
                return "idle";
            case NativeExpansion.ENT_MOB_DEMON_SPIDER:
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_jump";
                if (st == NativeExpansion.AI_ATTACK)    return "web_attack";
                if (st == NativeExpansion.AI_BITE)      return "bite";
                if (st == NativeExpansion.AI_RUN)       return "jump";
                if (st == NativeExpansion.AI_WALK)      return "crawl";
                return "idle";
            // Fixed Map 104-105 Spider Family clip mappings (exact match with animations/*.json)
            case NativeExpansion.ENT_MOB_SPIDERLING:
                if (st == NativeExpansion.AI_TELEGRAPH || st == NativeExpansion.AI_RUN) return "jump";
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) return "bite";
                if (st == NativeExpansion.AI_WALK) return "crawl";
                return "idle";
            case NativeExpansion.ENT_MOB_VENOM_SPIDER:
                if (st == NativeExpansion.AI_TELEGRAPH) return "charge";
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) return "spit";
                if (st == NativeExpansion.AI_DODGE) return "retreat";
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "crawl";
                return "idle";
            case NativeExpansion.ENT_MOB_GUARDIAN_SPIDER:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD || st == NativeExpansion.AI_BITE) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_drop";
                if (st == NativeExpansion.AI_DROP_ATTACK) return "drop_attack";
                if (st == NativeExpansion.AI_ATTACK) return "slash";
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "crawl";
                return "idle";
            case NativeExpansion.ENT_BOSS_SPIDER_QUEEN:
                if (st == NativeExpansion.AI_TRANSFORM)    return "transform";
                if (st == NativeExpansion.AI_SUMMON)       return "summon";
                if (st == NativeExpansion.AI_CEILING_IDLE) return "ceiling_idle";
                if (st == NativeExpansion.AI_DROP_ATTACK || st == NativeExpansion.AI_HOWL) return "drop_attack";
                if (st == NativeExpansion.AI_ULT_CHARGE)   return "ultimate_charge";
                if (st == NativeExpansion.AI_ULT_BLAST)    return "ultimate_release";
                if (st == NativeExpansion.AI_WEAKENED)     return "weakened";
                if (st == NativeExpansion.AI_TELEGRAPH)    return "web_cast";
                if (st == NativeExpansion.AI_ATTACK)       return "poison_spit";
                if (st == NativeExpansion.AI_BITE)         return "claw_combo";
                if (st == NativeExpansion.AI_RUN)          return "jump";
                if (st == NativeExpansion.AI_WALK)         return "crawl";
                return "idle";
            case NativeExpansion.ENT_MINI_BOSS_WOLF:
                if (st == NativeExpansion.AI_TRANSFORM)  return "transform";
                if (st == NativeExpansion.AI_SUMMON)     return "summon";
                if (st == NativeExpansion.AI_HOWL || st == NativeExpansion.AI_ULT_CHARGE || st == NativeExpansion.AI_ULT_BLAST) return "howl";
                if (st == NativeExpansion.AI_WEAKENED)   return "hurt";
                if (st == NativeExpansion.AI_TELEGRAPH)  return "prepare_leap";
                if (st == NativeExpansion.AI_ATTACK)     return "attack";
                if (st == NativeExpansion.AI_BITE)       return "claw_attack";
                if (st == NativeExpansion.AI_RUN)        return "run";
                if (st == NativeExpansion.AI_WALK)       return "walk";
                return "idle";

            // 3.5B6C Fix3: Map 106-107 8 Monsters & Elites (skill-synced clips!)
            case NativeExpansion.ENT_MOB_MIST_WRAITH:
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_WRAITH_DASH) ? "prepare_dash" : "prepare_attack";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    return (activeSkillId == NativeExpansion.MSKILL_WRAITH_DASH) ? "mist_dash" : "claw_slash";
                }
                if (st == NativeExpansion.AI_DODGE) return "dissolve";
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "float_move";
                return "idle_float";
            case NativeExpansion.ENT_MOB_MIST_FOX:
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_FOX_CLONE) ? "crouch" : "prepare_pounce";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    return (activeSkillId == NativeExpansion.MSKILL_FOX_CLONE) ? "shadow_clone" : "pounce";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_MOSS_GOLEM:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD || st == NativeExpansion.AI_BITE) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_GOLEM_SLAM) ? "prepare_slam" : "prepare_attack";
                }
                if (st == NativeExpansion.AI_ATTACK) {
                    return (activeSkillId == NativeExpansion.MSKILL_GOLEM_SLAM) ? "ground_slam" : "rock_punch";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "heavy_walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_MIST_MASK:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD || st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_BLADE) return "prepare_mist_blade";
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_BLINK) return "blink_out";
                    return "prepare_slash";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_TRIPLE_1) return "slash_1";
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_TRIPLE_2) return "slash_2";
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_TRIPLE_3 || activeSkillId == NativeExpansion.MSKILL_MASK_COUNTER) return "slash_3";
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_BLINK) return "blink_in";
                    if (activeSkillId == NativeExpansion.MSKILL_MASK_BLADE) return "mist_blade";
                    return "slash_1";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle_combat";
            case NativeExpansion.ENT_MOB_WATER_SPIRIT:
                if (st == NativeExpansion.AI_DODGE) return "evade";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_WATER_BOLT) ? "water_gather" : "prepare_orb";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    return (activeSkillId == NativeExpansion.MSKILL_WATER_BOLT) ? "water_burst" : "water_orb";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "float_move";
                return "idle_float";
            case NativeExpansion.ENT_MOB_SPIRIT_FISH:
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_FISH_DIVE) ? "aerial_turn" : "prepare_leap";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    return (activeSkillId == NativeExpansion.MSKILL_FISH_DIVE) ? "diving_attack" : "leap";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "swim";
                return "idle_float";
            case NativeExpansion.ENT_MOB_CRYSTAL_GUARD:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "crystal_guard";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    return (activeSkillId == NativeExpansion.MSKILL_CRYSTAL_SPIKE) ? "crystal_charge" : "prepare_shard";
                }
                if (st == NativeExpansion.AI_ATTACK || st == NativeExpansion.AI_BITE) {
                    return (activeSkillId == NativeExpansion.MSKILL_CRYSTAL_SPIKE) ? "crystal_break" : "shard_volley";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_WATER_WARDEN:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD || st == NativeExpansion.AI_BITE) return "water_guard";
                if (st == NativeExpansion.AI_TELEGRAPH) {
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_PILLAR || activeSkillId == NativeExpansion.MSKILL_WARDEN_WAVE) return "water_charge";
                    return "prepare_thrust";
                }
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_SWEEP) return "spear_sweep";
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_PILLAR) return "summon_pillar";
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_WAVE) return "tidal_wave";
                    return "spear_thrust";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "heavy_walk";
                return "idle_combat";
            case NativeExpansion.ENT_MOB_EXILE_NINJA:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_EXILE_THRUST) return "dash_thrust";
                    if (activeSkillId == NativeExpansion.MSKILL_EXILE_SHURIKEN) return "shuriken_throw";
                    if (activeSkillId == NativeExpansion.MSKILL_EXILE_SLASH_2) return "slash_combo_2";
                    return "slash_combo";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_RUIN_ARCHER:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK) {
                    return (activeSkillId == NativeExpansion.MSKILL_ARCHER_RAIN) ? "arrow_rain" : "bow_shot";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_STONE_SENTINEL:
                if (st == NativeExpansion.AI_TRANSFORM) return "awaken";
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK) {
                    return (activeSkillId == NativeExpansion.MSKILL_STONE_STOMP) ? "ground_stomp" : "heavy_cleave";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_CLOCKWORK_PUPPET:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_PUPPET_CHARGE) return "blade_charge";
                    if (activeSkillId == NativeExpansion.MSKILL_PUPPET_NEEDLE) return "poison_needles";
                    return "spin_blades";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_TRAITOR_NINJA:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "counter_guard";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "prepare_attack";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_TRAITOR_STEP) return "shadow_step";
                    if (activeSkillId == NativeExpansion.MSKILL_TRAITOR_FAN) return "fan_shuriken";
                    if (activeSkillId == NativeExpansion.MSKILL_TRAITOR_CLONE) return "clone_summon";
                    if (activeSkillId == NativeExpansion.MSKILL_TRAITOR_LANCE) return "pierce_dash";
                    if (activeSkillId == NativeExpansion.MSKILL_TRAITOR_COUNTER) return "dual_slash_3";
                    if (phase == 2) return "dual_slash_2";
                    if (phase == 3) return "dual_slash_3";
                    return "dual_slash_1";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            // 3.5B6D3 Fix3: Map 109 Monsters, Elite Oni Samurai & Boss Ho Ve Co Dai (100% matched to animations/*.json)
            case NativeExpansion.ENT_MOB_SHRINE_FOX:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_FOX_DASH_STRIKE) return "attack_dash";
                    if (activeSkillId == NativeExpansion.MSKILL_FOX_FIREBALL) return "attack_fire";
                    return "attack_claw";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_CURSED_MIKO:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_MIKO_HOMING_FIRE) return "attack_homing";
                    if (activeSkillId == NativeExpansion.MSKILL_MIKO_BIND_CIRCLE) return "attack_bind";
                    return "attack_talisman";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_GUARDIAN_STATUE:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_STATUE_QUAKE) return "attack_quake";
                    if (activeSkillId == NativeExpansion.MSKILL_STATUE_CHARGE) return "attack_charge";
                    return "attack_hammer";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_SEAL_PUPPET:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_PUPPET_WHIRL_SLASH) return "attack_whirl";
                    if (activeSkillId == NativeExpansion.MSKILL_PUPPET_CORD_LASH) return "attack_cord";
                    if (activeSkillId == NativeExpansion.MSKILL_PUPPET_SPIRIT_BURST) return "attack_burst";
                    return "attack_twin";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_ONI_SAMURAI:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_ONI_IAI_DRAW) return "attack_iai";
                    if (activeSkillId == NativeExpansion.MSKILL_ONI_AFTERIMAGE) return "afterimage";
                    if (activeSkillId == NativeExpansion.MSKILL_ONI_SWORD_WAVE) return "sword_wave";
                    if (activeSkillId == NativeExpansion.MSKILL_ONI_PIERCE_HEART) return "pierce_heart";
                    if (activeSkillId == NativeExpansion.MSKILL_ONI_COUNTER) return "counter";
                    if (phase == 2) return "triple_2";
                    if (phase == 3) return "triple_3";
                    return "triple_1";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_BOSS_WOLF_GOD: {
                if (st == NativeExpansion.AI_DEAD) return "death";
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_HURT) return "hurt";
                if (st == NativeExpansion.AI_TELEGRAPH || st == NativeExpansion.AI_ULT_CHARGE) {
                    if (activeSkillId == NativeExpansion.MSKILL_WOLF_GOD_ECLIPSE) return "attack_eclipse";
                    return "telegraph";
                }
                if (st == NativeExpansion.AI_ATTACK) {
                    switch (activeSkillId) {
                        case NativeExpansion.MSKILL_WOLF_GOD_BITE:    return "attack_bite";
                        case NativeExpansion.MSKILL_WOLF_GOD_CLAW:    return "attack_claw";
                        case NativeExpansion.MSKILL_WOLF_GOD_POUNCE:  return "attack_pounce";
                        case NativeExpansion.MSKILL_WOLF_GOD_CHAIN:   return "attack_chain";
                        case NativeExpansion.MSKILL_WOLF_GOD_DASH:    return "attack_dash";
                        case NativeExpansion.MSKILL_WOLF_GOD_FANG:    return "attack_fang";
                        case NativeExpansion.MSKILL_WOLF_GOD_HOWL:    return "attack_howl";
                        case NativeExpansion.MSKILL_WOLF_GOD_CLONE:   return "attack_clone";
                        case NativeExpansion.MSKILL_WOLF_GOD_FISSURE: return "attack_fissure";
                        case NativeExpansion.MSKILL_WOLF_GOD_ECLIPSE: return "attack_eclipse";
                        default: return "attack_bite";
                    }
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            }
            case NativeExpansion.ENT_BOSS_ANCIENT_GUARDIAN: {
                int realPhase = phase & 0x0F;
                int comboStage = (phase >> 4) & 0x03;
                if (st == NativeExpansion.AI_TRANSFORM) return (realPhase >= 2) ? "phase_transition" : "awaken";
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_ULT_CHARGE) return (realPhase >= 3) ? "ult_charge" : "telegraph";
                if (st == NativeExpansion.AI_ULT_BLAST) {
                    if (realPhase >= 3) {
                        return (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_GRAND_SEAL) ? "ult_grand_seal" : "ult_blood_punish";
                    }
                    return "smash";
                }
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_SMASH) return "smash";
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_CHARGE) return "charge";
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_TRIPLE && realPhase >= 2) {
                        if (comboStage == 2) return "triple_2";
                        if (comboStage == 3) return "triple_3";
                        return "triple_1";
                    }
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_RUNE_ARRAY && realPhase >= 2) return "rune_array";
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_CHAINS && realPhase >= 2) return "chains";
                    if (activeSkillId == NativeExpansion.MSKILL_GUARDIAN_EARTH_SPLIT && realPhase >= 2) return "earth_split";
                    return "sweep";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            }
            // 3.5B6D3: Map 110 (Hang Bi Mat) Monsters & Elite Vault Warden
            case NativeExpansion.ENT_MOB_QUARTZ_BAT:
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_BAT_SONIC) return "attack_sonic";
                    if (activeSkillId == NativeExpansion.MSKILL_BAT_SCATTER) return "attack_scatter";
                    return "attack_dive";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_STONE_SHELL:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard_curl";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_SHELL_SLAM) return "attack_slam";
                    return "attack_ram";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_VAULT_WARDEN:
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_LUNGE) return "attack_lunge";
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_CHAIN) return "attack_chain";
                    if (activeSkillId == NativeExpansion.MSKILL_WARDEN_RING) return "attack_ring_slam";
                    return (phase == 2) ? "attack_double_2" : "attack_double_1";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            // 3.5B6E1: Map 111 (Nui Huyet Nguyet) Monsters & Elite Blizzard Swordsman
            case NativeExpansion.ENT_MOB_BLOOD_HAWK:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_HAWK_FEATHER) return "attack_feather";
                    if (activeSkillId == NativeExpansion.MSKILL_HAWK_SWOOP) return "attack_swoop";
                    return "attack_dive";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_MOUNTAIN_WOLF:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_DODGE) return "dodge";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_MWOLF_BITE) return "attack_bite";
                    if (activeSkillId == NativeExpansion.MSKILL_MWOLF_LEAP) return "dodge";
                    return "attack_pounce";
                }
                if (st == NativeExpansion.AI_RUN) return "run";
                if (st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_MOB_EXILE_MONK:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_MONK_SLAM) return "attack_slam";
                    return "attack_sweep";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            case NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN:
                if (st == NativeExpansion.AI_WEAKENED) return "weakened";
                if (st == NativeExpansion.AI_GUARD) return "guard";
                if (st == NativeExpansion.AI_TELEGRAPH) return "telegraph";
                if (st == NativeExpansion.AI_ATTACK) {
                    if (activeSkillId == NativeExpansion.MSKILL_BLIZZARD_PARRY) return "counter";
                    if (activeSkillId == NativeExpansion.MSKILL_BLIZZARD_GALE) return "attack_gale";
                    if (activeSkillId == NativeExpansion.MSKILL_BLIZZARD_DOUBLE) return (phase == 2) ? "attack_double_2" : "attack_double_1";
                    return "attack_iai";
                }
                if (st == NativeExpansion.AI_RUN || st == NativeExpansion.AI_WALK) return "walk";
                return "idle";
            default:
                return "idle";
        }
    }

    public static String mapClipName(int type, int st, int activeSkillId, boolean hurt) {
        return mapClipName(type, st, 1, activeSkillId, hurt);
    }
}
