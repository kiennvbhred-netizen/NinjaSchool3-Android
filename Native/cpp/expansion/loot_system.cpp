#include "loot_system.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

LootSystem::LootSystem() {
    initDefaults();
}

void LootSystem::initDefaults() {
    chest8001_ = {
        {"qst_blood_seal_shard", 1},
        {"eq_wpn_blood_moon_blade", 1},
        {"scr_anh_nguyet_tram", 1},
        {"mat_blood_stone", 10},
        {"pot_hp_large", 3},
        {"pot_mp_large", 3}
    };

    wolf_ = {
        {"mat_wolf_fang", 0.65f, 1, 2},
        {"mat_blood_stone", 0.28f, 1, 1},
        {"pot_hp_small", 0.25f, 1, 1},
        {"eq_wpn_mist_tanto", 0.08f, 1, 1},
        {"eq_clk_black", 0.10f, 1, 1}
    };

    wisp_ = {
        {"mat_wisp_essence", 0.65f, 1, 2},
        {"mat_blood_stone", 0.32f, 1, 1},
        {"pot_mp_small", 0.28f, 1, 1},
        {"eq_wpn_venom_blade", 0.09f, 1, 1},
        {"eq_tal_ward_ofuda", 0.10f, 1, 1}
    };

    shadowNinja_ = {
        {"mat_blood_stone", 0.55f, 1, 2},
        {"eq_wpn_shadow_blade", 0.12f, 1, 1},
        {"eq_clk_red_wind", 0.14f, 1, 1},
        {"eq_hlm_night_mask", 0.10f, 1, 1},
        {"eq_arm_shadow_mail", 0.12f, 1, 1}
    };

    demonSpider_ = {
        {"mat_spider_venom", 0.70f, 1, 2},
        {"mat_blood_stone", 0.55f, 1, 2},
        {"eq_bts_spider_step", 0.14f, 1, 1},
        {"eq_bts_wind_step", 0.10f, 1, 1},
        {"eq_rng_moon_shadow", 0.12f, 1, 1},
        {"eq_rel_forest_spirit", 0.10f, 1, 1}
    };

    bossFirstKill_ = {
        {"eq_clk_blood_moon", 1},
        {"mat_blood_stone", 8},
        {"pot_hp_large", 2},
        {"pot_mp_large", 2}
    };

    bossBonus_ = {
        {"eq_arm_blood_shadow", 0.45f, 1, 1},
        {"eq_rng_blood_jade", 0.40f, 1, 1},
        {"eq_rel_crimson_core", 0.30f, 1, 1}
    };
}

bool LootSystem::loadLootTablesJson(const std::string& jsonText) {
    // Validates presence of chest_8001 & monsters; keeps validated defaults if partial
    if (jsonText.empty()) return false;
    return jsonText.find("chest_8001") != std::string::npos
        && jsonText.find("boss_blood_wolf") != std::string::npos;
}

std::vector<DroppedItem> LootSystem::getChest8001Rewards() const {
    return chest8001_;
}

std::vector<DroppedItem> LootSystem::getBossFirstKillRewards() const {
    return bossFirstKill_;
}

std::vector<DroppedItem> LootSystem::rollMonsterLoot(int32_t entityType, bool isSummoned,
                                                     bool isBossFirstKill,
                                                     const std::function<float()>& rand01) const {
    std::vector<DroppedItem> out;
    // Anti-farm guard: summoned wolves NEVER drop loot!
    if (isSummoned) return out;

    auto rollTable = [&](const std::vector<LootEntry>& table) {
        for (const auto& entry : table) {
            if (rand01() < entry.chance) {
                int32_t q = entry.minQty;
                if (entry.maxQty > entry.minQty) {
                    int32_t span = entry.maxQty - entry.minQty + 1;
                    q = entry.minQty + static_cast<int32_t>(std::floor(rand01() * span)) % span;
                }
                out.push_back({entry.itemId, std::max(1, q)});
            }
        }
    };

    if (entityType == ENT_MINI_BOSS_WOLF) {
        if (isBossFirstKill) {
            out.insert(out.end(), bossFirstKill_.begin(), bossFirstKill_.end());
        } else {
            out.push_back({"mat_blood_stone", 4});
        }
        rollTable(bossBonus_);
        return out;
    }

    switch (entityType) {
        case ENT_MOB_WOLF: rollTable(wolf_); break;
        case ENT_MOB_WISP: rollTable(wisp_); break;
        case ENT_MOB_SHADOW_NINJA: rollTable(shadowNinja_); break;
        case ENT_MOB_DEMON_SPIDER: rollTable(demonSpider_); break;
        default: break;
    }
    return out;
}

} // namespace ns3exp
