#include "spawn_manager.hpp"
#include <algorithm>

namespace ns3exp {

void SpawnManager::spawnForMap(const MapDefinition& map, const CombatStats& heroStats,
                               int32_t heroMaxHp, const CombatBalance& bal,
                               std::vector<Entity>& outEntities) {
    outEntities.clear();
    if (map.safeZone) return; // Làng Phong Nguyệt (102) strictly zero hostile mobs!

    int32_t nextId = 1;
    for (const auto& sp : map.spawns) {
        Entity e;
        e.id = nextId++;
        e.type = sp.type;
        e.x = sp.x;
        e.y = sp.y;
        e.homeX = sp.x;
        e.homeY = sp.y;
        e.facing = -1;
        e.alive = true;
        e.state = AI_IDLE;

        float hits = sp.elite ? bal.eliteMobHits : bal.normalMobHits;
        float dmgPct = sp.elite ? bal.eliteMobDmgPct : bal.normalMobDmgPct;

        if (sp.type == ENT_MOB_WOLF) {
            e.w = 26.0f; e.h = 24.0f;
            e.expReward = sp.elite ? 110 : 48;
            e.moneyReward = sp.elite ? 65 : 26;
        } else if (sp.type == ENT_MOB_WISP) {
            e.w = 22.0f; e.h = 24.0f;
            e.expReward = sp.elite ? 125 : 58;
            e.moneyReward = sp.elite ? 72 : 32;
        } else if (sp.type == ENT_MOB_SHADOW_NINJA) {
            e.w = 24.0f; e.h = 30.0f;
            e.expReward = sp.elite ? 185 : 82;
            e.moneyReward = sp.elite ? 115 : 48;
            if (sp.elite) e.phase = 2; // Mark elite visually & mechanically
        } else if (sp.type == ENT_MOB_DEMON_SPIDER) {
            e.w = 28.0f; e.h = 24.0f;
            e.expReward = sp.elite ? 140 : 68;
            e.moneyReward = sp.elite ? 85 : 38;
        } else if (sp.type == ENT_MOB_SPIDERLING) {
            e.w = 20.0f; e.h = 16.0f;
            e.expReward = 26;
            e.moneyReward = 14;
            hits = 2.4f;
            dmgPct = 0.028f;
        } else if (sp.type == ENT_MOB_VENOM_SPIDER) {
            e.w = 26.0f; e.h = 22.0f;
            e.expReward = 78;
            e.moneyReward = 44;
            hits = 4.2f;
            dmgPct = 0.044f;
        } else if (sp.type == ENT_MOB_GUARDIAN_SPIDER) {
            e.w = 42.0f; e.h = 36.0f;
            e.expReward = 210;
            e.moneyReward = 135;
            e.phase = 2;
            hits = 10.5f;
            dmgPct = 0.062f;
        } else if (sp.type == ENT_MOB_MIST_WRAITH) {
            e.w = 24.0f; e.h = 30.0f;
            e.expReward = 72; e.moneyReward = 42;
            hits = 4.2f; dmgPct = 0.044f;
        } else if (sp.type == ENT_MOB_MIST_FOX) {
            e.w = 26.0f; e.h = 22.0f;
            e.expReward = 80; e.moneyReward = 46;
            hits = 4.0f; dmgPct = 0.046f;
        } else if (sp.type == ENT_MOB_MOSS_GOLEM) {
            e.w = 34.0f; e.h = 36.0f;
            e.expReward = 115; e.moneyReward = 68;
            hits = 6.5f; dmgPct = 0.056f;
            e.def = 14;
        } else if (sp.type == ENT_ELITE_MIST_MASK) {
            e.w = 34.0f; e.h = 40.0f;
            e.expReward = 240; e.moneyReward = 160;
            e.phase = 2;
            hits = 11.5f; dmgPct = 0.062f;
        } else if (sp.type == ENT_MOB_WATER_SPIRIT) {
            e.w = 24.0f; e.h = 26.0f;
            e.expReward = 78; e.moneyReward = 46;
            hits = 4.3f; dmgPct = 0.044f;
        } else if (sp.type == ENT_MOB_SPIRIT_FISH) {
            e.w = 26.0f; e.h = 20.0f;
            e.expReward = 76; e.moneyReward = 44;
            hits = 3.8f; dmgPct = 0.045f;
        } else if (sp.type == ENT_MOB_CRYSTAL_GUARD) {
            e.w = 30.0f; e.h = 34.0f;
            e.expReward = 110; e.moneyReward = 64;
            hits = 6.0f; dmgPct = 0.052f;
        } else if (sp.type == ENT_ELITE_WATER_WARDEN) {
            e.w = 40.0f; e.h = 44.0f;
            e.expReward = 260; e.moneyReward = 175;
            e.phase = 2;
            hits = 12.0f; dmgPct = 0.064f;
        } else if (sp.type == ENT_MOB_EXILE_NINJA) {
            e.w = 26.0f; e.h = 34.0f;
            e.expReward = 88; e.moneyReward = 52;
            hits = 4.6f; dmgPct = 0.048f;
        } else if (sp.type == ENT_MOB_RUIN_ARCHER) {
            e.w = 26.0f; e.h = 36.0f;
            e.expReward = 86; e.moneyReward = 50;
            hits = 4.2f; dmgPct = 0.046f;
        } else if (sp.type == ENT_MOB_STONE_SENTINEL) {
            e.w = 34.0f; e.h = 44.0f;
            e.expReward = 128; e.moneyReward = 76;
            e.phase = 0; // 0 = dormant statue until awakened!
            hits = 7.2f; dmgPct = 0.058f;
            e.def = 16;
        } else if (sp.type == ENT_MOB_CLOCKWORK_PUPPET) {
            e.w = 28.0f; e.h = 36.0f;
            e.expReward = 112; e.moneyReward = 68;
            hits = 5.8f; dmgPct = 0.054f;
            e.def = 10;
        } else if (sp.type == ENT_ELITE_TRAITOR_NINJA) {
            e.w = 34.0f; e.h = 44.0f;
            e.expReward = 320; e.moneyReward = 220;
            e.phase = 2;
            hits = 13.5f; dmgPct = 0.066f;
            e.def = 14;
        } else if (sp.type == ENT_MOB_SHRINE_FOX) {
            e.w = 28.0f; e.h = 34.0f;
            e.expReward = 96; e.moneyReward = 58;
            hits = 4.6f; dmgPct = 0.048f;
        } else if (sp.type == ENT_MOB_CURSED_MIKO) {
            e.w = 26.0f; e.h = 42.0f;
            e.expReward = 104; e.moneyReward = 62;
            hits = 4.4f; dmgPct = 0.050f;
        } else if (sp.type == ENT_MOB_GUARDIAN_STATUE) {
            e.w = 36.0f; e.h = 48.0f;
            e.expReward = 142; e.moneyReward = 86;
            hits = 7.4f; dmgPct = 0.060f;
            e.def = 16;
        } else if (sp.type == ENT_MOB_SEAL_PUPPET) {
            e.w = 28.0f; e.h = 40.0f;
            e.expReward = 118; e.moneyReward = 72;
            hits = 5.6f; dmgPct = 0.054f;
            e.def = 10;
        } else if (sp.type == ENT_ELITE_ONI_SAMURAI) {
            e.w = 34.0f; e.h = 46.0f;
            e.expReward = 380; e.moneyReward = 260;
            e.phase = 2;
            hits = 14.0f; dmgPct = 0.068f;
            e.def = 15;
        } else if (sp.type == ENT_MOB_QUARTZ_BAT) {
            e.w = 28.0f; e.h = 26.0f;
            e.expReward = 110; e.moneyReward = 66;
            hits = 4.6f; dmgPct = 0.050f;
            e.def = 6;
        } else if (sp.type == ENT_MOB_STONE_SHELL) {
            e.w = 34.0f; e.h = 34.0f;
            e.expReward = 145; e.moneyReward = 88;
            hits = 7.2f; dmgPct = 0.058f;
            e.def = 16;
        } else if (sp.type == ENT_ELITE_VAULT_WARDEN) {
            e.w = 36.0f; e.h = 50.0f;
            e.expReward = 420; e.moneyReward = 280;
            e.phase = 2;
            hits = 15.0f; dmgPct = 0.068f;
            e.def = 15;
        } else if (sp.type == ENT_MOB_BLOOD_HAWK) {
            e.w = 30.0f; e.h = 28.0f;
            e.expReward = 135; e.moneyReward = 82;
            hits = 5.2f; dmgPct = 0.054f;
            e.def = 8;
        } else if (sp.type == ENT_MOB_MOUNTAIN_WOLF) {
            e.w = 34.0f; e.h = 30.0f;
            e.expReward = 148; e.moneyReward = 90;
            hits = 6.2f; dmgPct = 0.058f;
            e.def = 11;
        } else if (sp.type == ENT_MOB_EXILE_MONK) {
            e.w = 32.0f; e.h = 44.0f;
            e.expReward = 175; e.moneyReward = 108;
            hits = 8.0f; dmgPct = 0.062f;
            e.def = 17;
        } else if (sp.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
            e.w = 36.0f; e.h = 50.0f;
            e.expReward = 480; e.moneyReward = 340;
            e.phase = 2;
            hits = 16.5f; dmgPct = 0.072f;
            e.def = 18;
        } else if (sp.type == ENT_BOSS_WOLF_GOD) {
            // 3.5B6E2: Boss Sói Thần (Map 112 Huyết Đàn, 3 phases: 100->70->35->0%)
            e.w = 74.0f; e.h = 84.0f;
            e.expReward = 900;
            e.moneyReward = 1200;
            e.phase = 1;
            int32_t bossHp = std::max(2600, static_cast<int32_t>(heroStats.atk * 48.0f));
            e.maxHp = bossHp;
            e.hp = bossHp;
            e.atk = std::max(26, static_cast<int32_t>(heroMaxHp * 0.070f));
            e.def = 16;
            e.facing = -1;
            outEntities.push_back(e);
            continue;
        } else if (sp.type == ENT_BOSS_ANCIENT_GUARDIAN) {
            // 3.5B6D2: Boss Hộ Vệ Cổ Đại (3 phases: 100->70->35->0%)
            e.w = 54.0f; e.h = 92.0f;
            e.expReward = 650;
            e.moneyReward = 900;
            e.phase = 1;
            int32_t bossHp = std::max(2200, static_cast<int32_t>(heroStats.atk * 44.0f));
            e.maxHp = bossHp;
            e.hp = bossHp;
            e.atk = std::max(24, static_cast<int32_t>(heroMaxHp * 0.068f));
            e.def = 16;
            outEntities.push_back(e);
            continue;
        } else if (sp.type == ENT_BOSS_SPIDER_QUEEN) {
            // Sub-Boss 1 (Jorogumo): calibrated lower than Blood Wolf final boss (target ~35-65s mid-gear)
            e.w = 68.0f; e.h = 58.0f;
            e.expReward = 420;
            e.moneyReward = 320;
            e.phase = 1;
            int32_t bossHp = std::max(1400, static_cast<int32_t>(heroStats.atk * 36.0f));
            e.maxHp = bossHp;
            e.hp = bossHp;
            e.atk = std::max(22, static_cast<int32_t>(heroMaxHp * 0.065f));
            e.def = 14;
            outEntities.push_back(e);
            continue;
        } else {
            continue;
        }

        int32_t scaledHp = std::max(80, static_cast<int32_t>(heroStats.atk * hits));
        if (sp.elite) scaledHp = static_cast<int32_t>(scaledHp * 1.35f);
        e.maxHp = scaledHp;
        e.hp = scaledHp;
        e.atk = std::max(8, static_cast<int32_t>(heroMaxHp * dmgPct));
        e.def = sp.elite ? 12 : 4;
        outEntities.push_back(e);
    }
}

} // namespace ns3exp
