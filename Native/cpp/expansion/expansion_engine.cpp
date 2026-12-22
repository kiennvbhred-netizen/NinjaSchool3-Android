#include "expansion_engine.hpp"
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
#include "../audio40k2/audio40k2_queue.hpp"
#endif
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
#include "../difficulty/difficulty_adapter.hpp"
#endif
#include "../unified/unified_save_types.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <cstdlib>

namespace ns3exp {

namespace {

static bool extractNumber(const std::string& s, size_t from, const char* key, float& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t p = s.find(needle, from);
    if (p == std::string::npos) return false;
    p = s.find(':', p + needle.size());
    if (p == std::string::npos) return false;
    p++;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) p++;
    char* endPtr = nullptr;
    float v = std::strtof(s.c_str() + p, &endPtr);
    if (endPtr == s.c_str() + p) return false;
    out = v;
    return true;
}

static size_t findArraySpan(const std::string& s, const char* key, size_t& outEnd) {
    std::string needle = std::string("\"") + key + "\"";
    size_t p = s.find(needle);
    if (p == std::string::npos) return std::string::npos;
    size_t b = s.find('[', p);
    if (b == std::string::npos) return std::string::npos;
    int depth = 0;
    for (size_t i = b; i < s.size(); ++i) {
        if (s[i] == '[') depth++;
        else if (s[i] == ']') {
            depth--;
            if (depth == 0) { outEnd = i; return b; }
        }
    }
    return std::string::npos;
}

} // namespace

ExpansionEngine::ExpansionEngine() {
    skills_.initDefaults();
    initDefaultBloodForest();
}

float ExpansionEngine::nextRand01() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
}

CombatStats ExpansionEngine::currentHeroStats() const {
    CharacterStatsSummary s = CharacterStatsCalculator::recompute(
        level_, weaponIdx_, baseMaxHp_, baseMaxMp_, balance_, heroStatus_, itemDb_, equipment_);
    return CharacterStatsCalculator::toCombatStats(s);
}

void ExpansionEngine::initDefaultBloodForest() {
    mapId_ = 100;
    worldW_ = 4200.0f;
    groundY_ = 192.0f;
    spawnX_ = 96.0f;
    spawnY_ = 192.0f;
    entryPortalX_ = 48.0f;
    returnPortalX_ = 4120.0f;
    npcX_ = 324.0f;
    chestX_ = 2970.0f;
    chestY_ = 108.0f;
    bossHomeX_ = 3840.0f;

    terrain_ = {
        { 0.0f, 1680.0f, 192.0f, false },
        { 1680.0f, 2520.0f, 196.0f, true },
        { 2520.0f, 3360.0f, 192.0f, false },
        { 3360.0f, 4200.0f, 192.0f, false }
    };
    platforms_ = {
        { 560.0f, 152.0f, 96.0f, 2 },
        { 1040.0f, 146.0f, 104.0f, 2 },
        { 1820.0f, 152.0f, 112.0f, 2 },
        { 2180.0f, 144.0f, 112.0f, 2 },
        { 2760.0f, 150.0f, 96.0f, 2 },
        { 2910.0f, 116.0f, 120.0f, 2 }
    };
    shrines_ = { { 220.0f, 192.0f }, { 3240.0f, 192.0f } };
    zones_ = {
        { 1, 0.0f, 840.0f },
        { 2, 840.0f, 1680.0f },
        { 3, 1680.0f, 2520.0f },
        { 4, 2520.0f, 3360.0f },
        { 5, 3360.0f, 4200.0f }
    };

    entities_.clear();
    auto addMob = [&](int32_t id, int32_t type, float x, float y, int32_t expR, int32_t monR) {
        Entity e;
        e.id = id;
        e.type = type;
        e.x = e.homeX = x;
        e.y = e.homeY = y;
        e.expReward = expR;
        e.moneyReward = monR;
        e.w = (type == ENT_MINI_BOSS_WOLF) ? 56.0f : 26.0f;
        e.h = (type == ENT_MINI_BOSS_WOLF) ? 46.0f : 26.0f;
        e.alive = true;
        entities_.push_back(e);
    };

    // Exact unique IDs matching map_100_rung_huyet_nguyet.json
    addMob(1001, ENT_MOB_WOLF, 980.0f, 192.0f, 55, 35);
    addMob(1002, ENT_MOB_WOLF, 1280.0f, 192.0f, 55, 35);
    addMob(1021, ENT_MOB_SHADOW_NINJA, 1480.0f, 192.0f, 95, 65);
    addMob(1003, ENT_MOB_WISP, 1860.0f, 148.0f, 65, 42);
    addMob(1004, ENT_MOB_WISP, 2240.0f, 142.0f, 65, 42);
    addMob(1031, ENT_MOB_DEMON_SPIDER, 2680.0f, 192.0f, 100, 70);
    addMob(1022, ENT_MOB_SHADOW_NINJA, 2940.0f, 192.0f, 95, 65);
    addMob(1032, ENT_MOB_DEMON_SPIDER, 3140.0f, 192.0f, 100, 70);
    addMob(1007, ENT_MOB_WISP, 3040.0f, 146.0f, 65, 42);
    addMob(1101, ENT_MINI_BOSS_WOLF, bossHomeX_, 192.0f, 650, 500);

    px_ = spawnX_;
    py_ = spawnY_;
    vx_ = vy_ = 0.0f;
    respawnX_ = shrines_[0].x;
    respawnY_ = shrines_[0].y;
    heroStatus_.resetAll();
    skills_.resetAll();
    projectiles_.clear();
    dangerZones_.clear();
    vfxList_.clear();
    afterimages_.clear();
    lootOrbs_.clear();
    popups_.clear();
    particles_.clear();
    heroDeadState_ = 0;
    comboStep_ = 0;
    comboHitCount_ = 0;
    bossPhase_ = 1;
    baseMaxHp_ = maxHp_;
    baseMaxMp_ = maxMp_;
    inventory_.clear();
    equipment_.clear();
    chestItemsGranted_ = false;
    bossFirstKillLootGranted_ = false;
    passiveAnhNguyetTram_ = false;
    anhNguyetCd_ = 0.0f;
    showEquipmentVisuals_ = true;
    recentRewards_.clear();
    recentRewardSource_.clear();
    grantStarterGearIfEmpty();
    refreshCharacterStats(true);
    rescaleAllEntities();
    tryGrantWolfGodReward();
}

bool ExpansionEngine::loadCombatBalanceJson(const std::string& jsonText) {
    bool ok = CombatSystem::loadBalanceFromJson(jsonText, balance_);
    rescaleAllEntities();
    return ok;
}

bool ExpansionEngine::loadMapFromJson(const std::string& jsonText) {
    if (!jsonText.empty() && mapId_ == 100) legacyMapJson_ = jsonText;
    if (jsonText.empty()) return false;
    float v = 0.0f;
    if (extractNumber(jsonText, 0, "width", v) && v >= 1200.0f) worldW_ = v;
    if (extractNumber(jsonText, 0, "groundY", v)) groundY_ = v;

    size_t arrEnd = 0;
    size_t arrStart = findArraySpan(jsonText, "shrines", arrEnd);
    if (arrStart != std::string::npos) {
        std::vector<ShrinePoint> parsed;
        size_t pos = arrStart;
        while ((pos = jsonText.find('{', pos)) != std::string::npos && pos < arrEnd) {
            size_t objEnd = jsonText.find('}', pos);
            if (objEnd == std::string::npos || objEnd > arrEnd) break;
            std::string sub = jsonText.substr(pos, objEnd - pos + 1);
            float sx = 220.0f, sy = groundY_;
            if (extractNumber(sub, 0, "x", sx)) {
                extractNumber(sub, 0, "y", sy);
                parsed.push_back({ sx, sy });
            }
            pos = objEnd + 1;
        }
        if (!parsed.empty()) {
            shrines_ = parsed;
            respawnX_ = shrines_[0].x;
            respawnY_ = shrines_[0].y;
        }
    }

    arrStart = findArraySpan(jsonText, "platforms", arrEnd);
    if (arrStart != std::string::npos) {
        std::vector<Platform> parsed;
        size_t pos = arrStart;
        while ((pos = jsonText.find('{', pos)) != std::string::npos && pos < arrEnd) {
            size_t objEnd = jsonText.find('}', pos);
            if (objEnd == std::string::npos || objEnd > arrEnd) break;
            std::string sub = jsonText.substr(pos, objEnd - pos + 1);
            Platform pl;
            float t = 2.0f;
            if (extractNumber(sub, 0, "x", pl.x) && extractNumber(sub, 0, "y", pl.y)) {
                extractNumber(sub, 0, "w", pl.w);
                extractNumber(sub, 0, "tile", t);
                pl.tile = static_cast<int32_t>(t);
                parsed.push_back(pl);
            }
            pos = objEnd + 1;
        }
        if (!parsed.empty()) platforms_ = parsed;
    }

    rescaleAllEntities();
    return true;
}

void ExpansionEngine::rescaleAllEntities() {
    HeroStatusState neutral;
    CombatStats baseStats = CombatSystem::computeHeroStats(level_, weaponIdx_, balance_, neutral);
    for (auto& e : entities_) {
        if (!e.alive) continue;
        float ratio = (e.maxHp > 0) ? (static_cast<float>(e.hp) / static_cast<float>(e.maxHp)) : 1.0f;
        CombatSystem::scaleEntityForHero(e, maxHp_, baseStats, balance_);
        e.hp = std::max(1, static_cast<int32_t>(std::round(e.maxHp * std::clamp(ratio, 0.05f, 1.0f))));
    }
}

void ExpansionEngine::applyHeroSnapshot(const HeroSnapshot& snap) {
    if (!snap.valid) return;
    level_ = std::max(1, snap.level);
    maxHp_ = std::max(120, snap.maxHp);
    hp_ = std::clamp(snap.hp > 0 ? snap.hp : maxHp_, 1, maxHp_);
    baseMaxHp_ = std::max(120, snap.maxHp);
    baseMaxMp_ = std::max(80, snap.maxMp);
    exp_ = std::max(0, snap.exp);
    money_ = std::max(0, snap.money);
    weaponIdx_ = std::max(0, snap.weaponIdx);
    hpPotions_ = std::max(0, snap.hpPotions);
    mpPotions_ = std::max(0, snap.mpPotions);
    grantStarterGearIfEmpty();
    refreshCharacterStats(false);
    if (ns3unified::g_unified_journey_enabled) {
        hp_ = (snap.hp >= 0) ? std::clamp(snap.hp, 0, maxHp_) : maxHp_;
        mp_ = (snap.mp >= 0) ? std::clamp(snap.mp, 0, maxMp_) : maxMp_;
    } else {
        hp_ = std::clamp(snap.hp > 0 ? snap.hp : maxHp_, 1, maxHp_);
        mp_ = std::clamp(snap.mp > 0 ? snap.mp : maxMp_, 0, maxMp_);
    }
    rescaleAllEntities();
}

void ExpansionEngine::resolveSafeMultiLayerPos(float candX, float candY, float& outX, float& outY) const {
    constexpr float kHalfW = 10.0f;
    constexpr float kHeight = 34.0f;
    auto isHazard = [this](float x, float y) -> bool {
        return hazardSys_.isPointInPoisonPool(x, y);
    };

    float cx = std::clamp(candX, kHalfW + 8.0f, worldW_ - kHalfW - 8.0f);
    float cy = candY;

    // 1. Exact saved position on static support with full hitbox clearance & non-hazard
    if (std::isfinite(cx) && std::isfinite(cy) && cy > kHeight && cy <= worldH_ - 4.0f) {
        float snapY = cy;
        if (terrainCol_.findStaticSupportAt(cx, cy, kHalfW, kHeight, 8.0f, 14.0f, snapY) && !isHazard(cx, snapY)) {
            outX = cx;
            outY = snapY;
            return;
        }
        // 2. If mid-air falling, check directly below within same floor band first
        float belowY = cy;
        if (terrainCol_.findStaticSupportAt(cx, cy, kHalfW, kHeight, 8.0f, 140.0f, belowY) && !isHazard(cx, belowY)) {
            outX = cx;
            outY = belowY;
            return;
        }
        // 3. Nearest safe static standing spot on the SAME floor (handles moving/collapsing platforms, poison pools, stone clip)
        if (terrainCol_.findNearestSafePosSameFloor(cx, cy, kHalfW, kHeight, 280.0f, 96.0f, isHazard, outX, outY)) {
            return;
        }
    }

    // 4. Last recorded safe position ONLY if it belongs to THIS exact map
    if (world_.progress().hasSafePosForMap(mapId_)) {
        float sx = std::clamp(world_.progress().safeX(), kHalfW + 8.0f, worldW_ - kHalfW - 8.0f);
        float sy = world_.progress().safeY();
        float snapY = sy;
        if (terrainCol_.findStaticSupportAt(sx, sy, kHalfW, kHeight, 12.0f, 24.0f, snapY) && !isHazard(sx, snapY)) {
            outX = sx;
            outY = snapY;
            return;
        }
    }

    // 5. Valid Respawn Shrine on THIS exact map
    if (world_.isWorldMode()) {
        if (world_.progress().respawnMapId() == mapId_) {
            float rx = std::clamp(world_.progress().respawnX(), kHalfW + 8.0f, worldW_ - kHalfW - 8.0f);
            float ry = world_.progress().respawnY();
            float snapY = ry;
            if (terrainCol_.findStaticSupportAt(rx, ry, kHalfW, kHeight, 12.0f, 36.0f, snapY) && !isHazard(rx, snapY)) {
                outX = rx;
                outY = snapY;
                return;
            }
        }
        const auto& m = world_.currentMap();
        for (const auto& sh : m.shrines) {
            float snapY = sh.y;
            if (terrainCol_.findStaticSupportAt(sh.x, sh.y, kHalfW, kHeight, 12.0f, 36.0f, snapY) && !isHazard(sh.x, snapY)) {
                outX = sh.x;
                outY = snapY;
                return;
            }
        }
        // 6. Safe map entry / spawn point on THIS map
        float snapY = m.spawnY;
        if (terrainCol_.findStaticSupportAt(m.spawnX, m.spawnY, kHalfW, kHeight, 16.0f, 64.0f, snapY) && !isHazard(m.spawnX, snapY)) {
            outX = m.spawnX;
            outY = snapY;
            return;
        }
        outX = std::clamp(m.spawnX, kHalfW + 8.0f, worldW_ - kHalfW - 8.0f);
        outY = m.spawnY;
        return;
    }

    outX = std::clamp(spawnX_, kHalfW + 8.0f, worldW_ - kHalfW - 8.0f);
    outY = spawnY_;
}

void ExpansionEngine::applySaveState(const SaveState& st) {
    // Preserve cross-session safePos/respawn from WorldProgress BEFORE enterWorldMap resets transient fields
    const bool hadSavedSafeForTarget = world_.progress().hasSafePosForMap(st.mapId);
    const float savedSafeX = world_.progress().safeX();
    const float savedSafeY = world_.progress().safeY();

    int32_t targetLoadMap = st.mapId;
    bool clampedFromLocked = false;
    if (targetLoadMap >= 111 && !canEnterMap(targetLoadMap)) {
        targetLoadMap = world_.hasActiveMap(109) ? 109 : 101;
        clampedFromLocked = true;
    }
    if (targetLoadMap >= 101 && world_.hasActiveMap(targetLoadMap)) {
        enterWorldMap(targetLoadMap, "");
        if (clampedFromLocked && mapId_ == 109) {
            px_ = 7480.0f; py_ = 1120.0f;
            world_.progress().setSafePos(109, px_, py_);
            world_.progress().setRespawnShrine(109, 6080.0f, 1120.0f);
        }
    } else if (targetLoadMap == 100 && world_.isWorldMode()) {
        world_.setWorldMode(false);
        initDefaultBloodForest();
    }
    if (hadSavedSafeForTarget) {
        world_.progress().setSafePos(st.mapId, savedSafeX, savedSafeY);
    }
    if (st.chestOpened) {
        world_.progress().markChestOpened(8001);
    }

    if (multiLayer_) {
        float candX = std::clamp(st.playerX, 32.0f, worldW_ - 32.0f);
        float candY = (st.schemaVersion >= 4 && st.playerY > 0.0f) ? st.playerY
                    : (st.playerY > 0.0f ? st.playerY : spawnY_);
        resolveSafeMultiLayerPos(candX, candY, px_, py_);

        if (world_.isWorldMode() && world_.progress().respawnMapId() == mapId_) {
            resolveSafeMultiLayerPos(world_.progress().respawnX(), world_.progress().respawnY(), respawnX_, respawnY_);
        } else if (st.respawnX > 0.0f && st.respawnY > 0.0f) {
            resolveSafeMultiLayerPos(st.respawnX, st.respawnY, respawnX_, respawnY_);
        } else {
            respawnX_ = spawnX_;
            respawnY_ = spawnY_;
        }
        vcam_.reset(px_, py_, viewW_, 240.0f, worldW_, worldH_);
        camX_ = vcam_.x();
        camY_ = vcam_.y();
    } else {
        px_ = std::clamp(st.playerX, 32.0f, worldW_ - 32.0f);
        py_ = groundAt(px_);
        respawnX_ = std::clamp(st.respawnX, 32.0f, worldW_ - 32.0f);
        respawnY_ = groundAt(respawnX_);
        camX_ = std::clamp(px_ - viewW_ * 0.42f, 0.0f, std::max(0.0f, worldW_ - viewW_));
        camY_ = 0.0f;
    }

    // Reinitialize physics, grounded state & collision cleanly after load
    vx_ = 0.0f;
    vy_ = 0.0f;
    onGround_ = true;
    doubleJumpReady_ = true;
    airDashesUsed_ = 0;
    standingDynPlatIdx_ = -1;
    dropThruTimer_ = 0.0f;
    dashTimer_ = 0.0f;
    clearInputs();
    ancientGuardianArenaTriggered_ = false;
    spiderQueenArenaTriggered_ = false;
    wolfGodArenaTriggered_ = false;
    wolfGodPillarCracked_ = false;
    if (mapId_ == 109 && !isTempleBossGateOpen() && px_ > 6210.0f) {
        px_ = 6080.0f;
        py_ = 1120.0f;
    }
    if (mapId_ == 110 && !isCaveVaultGateOpen() && px_ > 3820.0f) {
        px_ = 3760.0f;
        py_ = 1060.0f;
    }
    if (mapId_ == 112 && px_ >= 2210.0f && !world_.progress().isWolfGodDefeated()) {
        px_ = 1870.0f;
        py_ = 900.0f;
        world_.progress().setSafePos(112, 1870.0f, 900.0f);
    }
    if (mapId_ == 109 && px_ >= 6240.0f && !world_.progress().isAncientGuardianDefeated()) {
        px_ = 6080.0f;
        py_ = 1120.0f;
        world_.progress().setSafePos(109, 6080.0f, 1120.0f);
    } else {
        if (mapId_ == 109 && !isTempleBossGateOpen() && px_ > 6210.0f) {
        px_ = 6080.0f; py_ = 1120.0f;
    }
    world_.progress().setSafePos(mapId_, px_, py_);
    }

    if (st.level > level_) level_ = st.level;
    if (st.maxHp > 0) baseMaxHp_ = std::max(baseMaxHp_, st.maxHp);
    if (st.maxMp > 0) baseMaxMp_ = std::max(baseMaxMp_, st.maxMp);
    refreshCharacterStats(false);
    if (ns3unified::g_unified_journey_enabled) {
        hp_ = (st.hp >= 0) ? std::clamp(st.hp, 0, maxHp_) : maxHp_;
        mp_ = (st.mp >= 0) ? std::clamp(st.mp, 0, maxMp_) : maxMp_;
    } else {
        hp_ = (st.hp > 0) ? std::clamp(st.hp, 1, maxHp_) : maxHp_;
        mp_ = (st.mp >= 0) ? std::clamp(st.mp, 0, maxMp_) : maxMp_;
    }
    exp_ = std::max(exp_, st.exp);
    money_ = std::max(0, st.money);
    hpPotions_ = std::max(0, st.hpPotions);
    mpPotions_ = std::max(0, st.mpPotions);
    chestOpened_ = st.chestOpened;
    bossDefeated_ = st.bossDefeated;
    killCount_ = std::max(0, st.killCount);
    if (bossDefeated_) {
        for (auto& e : entities_) {
            if (e.type == ENT_MINI_BOSS_WOLF) { e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true; }
        }
    }
    rescaleAllEntities();
}

SaveState ExpansionEngine::exportSaveState() const {
    SaveState st;
    st.schemaVersion = 4;
    st.mapId = mapId_;
    st.playerX = px_;
    st.playerY = py_;
    st.respawnX = respawnX_;
    st.respawnY = respawnY_;
    st.level = level_;
    st.hp = std::max(0, hp_);
    st.maxHp = maxHp_;
    st.mp = std::max(0, mp_);
    st.maxMp = maxMp_;
    st.exp = exp_;
    st.money = money_;
    st.hpPotions = hpPotions_;
    st.mpPotions = mpPotions_;
    st.chestOpened = chestOpened_;
    st.bossDefeated = bossDefeated_;
    st.killCount = killCount_;
    return st;
}

void ExpansionEngine::clearInputs() {
    inputMask_ = 0;
    prevInputMask_ = 0;
    vx_ = 0.0f;
    attackBufferTimer_ = 0.0f;
}

float ExpansionEngine::groundAt(float x, bool* outIsWater) const {
    for (const auto& seg : terrain_) {
        if (x >= seg.x0 && x <= seg.x1) {
            if (outIsWater) *outIsWater = seg.water;
            return seg.y;
        }
    }
    if (outIsWater) *outIsWater = false;
    return groundY_;
}

int32_t ExpansionEngine::zoneAt(float x) const {
    for (const auto& z : zones_) {
        if (x >= z.x0 && x <= z.x1) return z.id;
    }
    return 1;
}

int32_t ExpansionEngine::nearestInteractHint() const {
    if (heroDeadState_ != 0) return 0;
    if (world_.isWorldMode()) {
        if (world_.transition().isBlockingInput()) return HINT_NONE;
        const auto& m = world_.currentMap();
        int32_t pIdx = world_.portals().findNearestPortal(m, px_, py_);
        if (pIdx >= 0) {
            const auto& pt = m.portals[static_cast<size_t>(pIdx)];
            if (isPortalEffectivelyLocked(pt)) return HINT_PORTAL_LOCKED;
            return (pt.targetMapId == 0) ? HINT_PORTAL_BASE : HINT_PORTAL_MAP;
        }
        for (const auto& n : m.npcs) {
            if (std::fabs(px_ - n.x) <= 46.0f && std::fabs(py_ - n.y) <= 42.0f) return HINT_NPC;
        }
        for (const auto& ch : m.chests) {
            if (!world_.progress().isChestOpened(ch.id) && std::fabs(px_ - ch.x) <= 44.0f && std::fabs(py_ - ch.y) <= 38.0f) {
                return HINT_CHEST;
            }
        }
        for (const auto& sh : m.shrines) {
            if (std::fabs(px_ - sh.x) <= 44.0f && std::fabs(py_ - sh.y) <= 40.0f) return HINT_SHRINE;
        }
        if (multiLayer_) {
            std::string ml;
            if (mechSys_.hasNearbyInteractable(px_, py_, ml)) return HINT_DISCOVERY;
        }
        for (const auto& d : m.discoveries) {
            if (!world_.progress().isInteractableCompleted(d.id) && std::fabs(px_ - d.x) <= 44.0f && std::fabs(py_ - d.y) <= 38.0f) {
                return HINT_DISCOVERY;
            }
        }
        return HINT_NONE;
    }
    if (std::fabs(px_ - entryPortalX_) <= 44.0f || std::fabs(px_ - returnPortalX_) <= 52.0f) return 1;
    if (std::fabs(px_ - npcX_) <= 46.0f) return 2;
    if (!chestOpened_ && std::fabs(px_ - chestX_) <= 44.0f && std::fabs(py_ - chestY_) <= 36.0f) return 3;
    for (const auto& s : shrines_) {
        if (std::fabs(px_ - s.x) <= 44.0f) return 4;
    }
    return 0;
}

int32_t ExpansionEngine::triggerInteract() {
    if (world_.isWorldMode()) {
        if (heroDeadState_ != 0 || world_.transition().isBlockingInput()) return EV_NONE;
        const auto& m = world_.currentMap();
        int32_t pIdx = world_.portals().findNearestPortal(m, px_, py_);
        if (pIdx >= 0) {
            const auto& pt = m.portals[static_cast<size_t>(pIdx)];
            if (isPortalEffectivelyLocked(pt)) {
                if (pt.targetMapId == 112) {
                    lastNoticeText_ = buildMissingMap112Message();
                } else if (pt.targetMapId == 111 && !world_.progress().hasAllThreeSeals()) {
                    lastNoticeText_ = buildMissingSealsMessage();
                } else {
                    lastNoticeText_ = pt.lockedMessage.empty() ? "Khu vực này chưa mở khóa." : pt.lockedMessage;
                }
                return EV_PORTAL_LOCKED;
            }
            if (pt.targetMapId == 0) {
                return EV_RETURN_BASE;
            }
            if (!world_.portals().isOnCooldown()) {
                world_.progress().setLastPortalId(pt.id);
                if (quests_.isLoaded()) {
                    quests_.onUsePortal(pt.id, mapId_, world_.progress());
                }
                if (beginMapTransition(pt.targetMapId, pt.targetPortalId, pt.label)) {
                    return EV_MAP_TRANSITION_START;
                }
            }
            return EV_NONE;
        }
        for (const auto& n : m.npcs) {
            if (std::fabs(px_ - n.x) <= 46.0f && std::fabs(py_ - n.y) <= 42.0f) {
                activeNpcId_ = n.id;
                bool hasQuestUi = quests_.isLoaded() && quests_.npcHasQuestAction(n.id, mapId_);
                if (quests_.isLoaded()) {
                    quests_.onNpcInteract(n.id, mapId_, world_.progress());
                }
                if (hasQuestUi) return EV_OPEN_DIALOGUE;
                if (n.role == "blacksmith") return EV_OPEN_BLACKSMITH;
                if (n.role == "shop") return EV_OPEN_SHOP;
                return EV_OPEN_DIALOGUE;
            }
        }
        for (const auto& ch : m.chests) {
            if (!world_.progress().isChestOpened(ch.id) && std::fabs(px_ - ch.x) <= 44.0f && std::fabs(py_ - ch.y) <= 38.0f) {
                if (ch.id == 8401) {
                    if (!isCaveVaultGateOpen() || !world_.progress().isVaultWardenDefeated()) {
                        lastNoticeText_ = "Rương Huyết Nguyệt vẫn bị phong ấn — hãy hạ Hộ Vệ Kho Huyết Nguyệt trước!";
                        return EV_PORTAL_LOCKED;
                    }
                    int32_t needSlots = countNeededBagSlots(ch.items);
                    if (inventory_.freeSlots() < needSlots) {
                        lastNoticeText_ = "Túi đồ không đủ chỗ trống (cần " + std::to_string(needSlots) + " ô) để nhận báu vật Rương Huyết Nguyệt! Hãy dọn túi rồi mở lại.";
                        return EV_NONE;
                    }
                } else if ((ch.id >= 8501 && ch.id <= 8504) || ch.id == 8601) {
                    int32_t needSlots = countNeededBagSlots(ch.items);
                    if (inventory_.freeSlots() < needSlots) {
                        lastNoticeText_ = "Túi đồ không đủ chỗ trống (cần " + std::to_string(needSlots) + " ô) để mở " + ch.name + "! Hãy dọn túi rồi mở lại.";
                        return EV_NONE;
                    }
                }
                world_.progress().markChestOpened(ch.id);
                if ((ch.id >= 8201 && ch.id <= 8206) || ch.id == 8301 || ch.id == 8302 || ch.id == 8304 || ch.id == 8305) {
                    world_.progress().solvedMechanismsMutable().insert("fix3_chest_pot_" + std::to_string(ch.id));
                }
                money_ += ch.moneyReward;
                addExp(ch.expReward);
                recentRewards_.clear();
                recentRewardSource_ = "chest_" + std::to_string(ch.id);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                ns3_audio40k2_push_reward_c(recentRewardSource_.c_str(), ns3::audio40k2::EVT_CHEST_OPEN, ch.id, static_cast<int64_t>(envTimeSec_ * 1000.0f));
#endif
                bool allowPend = (ch.id != 8401);
                for (const auto& itemId : ch.items) {
                    if (inventory_.addItem(itemDb_, itemId, 1, 0, false, allowPend)) {
                        DroppedItem di; di.itemId = itemId; di.qty = 1; recentRewards_.push_back(di);
                    }
                }
                syncPotionCountsFromInventory();
                spawnLootOrbs(ch.x, ch.y - 12.0f, ch.id == 8401 ? 10 : 6);
                spawnParticles(ch.x, ch.y - 12.0f, ch.id == 8401 ? 0xffef4444 : 0xfffde047, 18, 85.0f);
                if (quests_.isLoaded()) {
                    quests_.onInteract("chest_" + std::to_string(ch.id), mapId_, world_.progress());
                    quests_.onOpenChest(ch.id, mapId_, world_.progress());
                }
                lastNoticeText_ = (ch.id == 8401)
                    ? "Mở Rương Huyết Nguyệt: nhận Huyết Nguyệt Ngọc Bội, nguyên liệu hiếm, +" + std::to_string(ch.moneyReward) + " Xu, +" + std::to_string(ch.expReward) + " EXP!"
                    : "Mở " + ch.name + ": +" + std::to_string(ch.moneyReward) + " Xu, +" + std::to_string(ch.expReward) + " EXP!";
                return EV_CHEST_OPENED;
            }
        }
        for (const auto& sh : m.shrines) {
            if (std::fabs(px_ - sh.x) <= 44.0f && std::fabs(py_ - sh.y) <= 40.0f) {
                respawnX_ = sh.x;
                respawnY_ = sh.y;
                world_.progress().setRespawnShrine(mapId_, sh.x, sh.y);
                world_.progress().markInteractableCompleted(sh.id);
                if (mapId_ == 110) world_.progress().setCaveShrineActivated(true);
                if (quests_.isLoaded()) {
                    quests_.onInteract(sh.id, mapId_, world_.progress());
                }
                hp_ = maxHp_;
                mp_ = maxMp_;
                spawnPopup(px_, py_ - 34.0f, maxHp_, POPUP_HEAL);
                spawnParticles(sh.x, sh.y - 20.0f, 0xff86efac, 14, 65.0f);
                lastNoticeText_ = "Đã lưu hồi sinh tại " + sh.name + " & hồi đầy HP/MP!";
                return EV_SHRINE_SAVED;
            }
        }
        if (multiLayer_) {
            if (mapId_ == 111 && !world_.progress().isBlizzardSwordsmanDefeated() && !world_.progress().isMountainWinchUnlocked()) {
                for (const auto& mm : mechSys_.mechanisms()) {
                    if (mm.def.kind == MECH_MOUNTAIN_WINCH && std::hypot(px_ - mm.def.x, py_ - mm.def.y) <= 56.0f) {
                        lastNoticeText_ = "Tời Cáp đang bị khóa — hãy hạ Kiếm Sĩ Tuyết Phong tại Am Đá Tuyết Phong trước!";
                        return EV_PORTAL_LOCKED;
                    }
                }
            }
            // 3.5B6F Fix1: Prevent interacting with Spirit Seal pillars/altar through solid walls
            bool blockedByWallForSpirit = false;
            if (mapId_ == 107) {
                for (const auto& mm : mechSys_.mechanisms()) {
                    if ((mm.def.kind == MECH_SPIRIT_SEAL_PILLAR || mm.def.kind == MECH_SPIRIT_SEAL_ALTAR)
                        && std::fabs(px_ - mm.def.x) <= 56.0f && std::fabs(py_ - mm.def.y) <= 32.0f) {
                        float minX = std::min(px_, mm.def.x);
                        float maxX = std::max(px_, mm.def.x);
                        float midY = py_ - 16.0f;
                        for (const auto& sol : m.solids) {
                            if (midY >= sol.y && midY <= sol.y + sol.h && sol.x < maxX && (sol.x + sol.w) > minX) {
                                blockedByWallForSpirit = true;
                                break;
                            }
                        }
                        break;
                    }
                }
            }
            MechanismEvent me = blockedByWallForSpirit
                ? MechanismEvent{}
                : mechSys_.tryInteract(
                    px_, py_,
                    world_.progress().openedShortcutsMutable(),
                    world_.progress().solvedMechanismsMutable(),
                    world_.progress().caveMirrorAnglesMutable(),
                    world_.progress().hasSpiritSeal());
            if (!me.message.empty()) {
                lastNoticeText_ = me.message;
                if (me.moneyReward > 0) money_ += me.moneyReward;
                if (me.expReward > 0) addExp(me.expReward);
                if (me.mistBellRung) {
                    spawnVfx(VFX_MIST_BELL_WAVE, px_, py_ - 22.0f, facing_, 0.75f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SEAL_BELL, 1, mapId_, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
                    spawnParticles(px_, py_ - 20.0f, 0xffbae6fd, 22, 95.0f);
                } else if (me.crystalPrismActivated) {
                    spawnVfx(VFX_CRYSTAL_BEAM, px_, py_ - 20.0f, facing_, 0.75f);
                    spawnParticles(px_, py_ - 20.0f, 0xff67e8f9, 22, 95.0f);
                } else if (me.elevatorCalled) {
                    platSys_.callOrToggleElevator(me.targetElevatorId, me.elevatorPreferEnd);
                    spawnParticles(px_, py_ - 22.0f, 0xfffbbf24, 16, 75.0f);
                } else if (me.statueRotated) {
                    spawnVfx(VFX_STONE_AWAKEN, px_, py_ - 22.0f, facing_, 0.65f);
                    spawnParticles(px_, py_ - 20.0f, 0xfff59e0b, 20, 80.0f);
                } else if (me.templeLanternLit) {
                    spawnVfx(VFX_FOX_FIRE, px_, py_ - 24.0f, facing_, 0.65f);
                    spawnParticles(px_, py_ - 22.0f, 0xff2dd4bf, 18, 82.0f);
                } else if (me.templeBellRung) {
                    spawnVfx(VFX_MIST_BELL_WAVE, px_, py_ - 30.0f, facing_, 0.95f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SEAL_BELL, 2, mapId_, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
                    spawnParticles(px_, py_ - 26.0f, 0xfffbbf24, 24, 96.0f);
                    shakeIntensity_ = 4.5f; shakeTimer_ = 0.25f;
                } else if (me.templeRuneActivated) {
                    spawnVfx(VFX_MIKO_SEAL, px_, py_ - 18.0f, facing_, 0.70f);
                    spawnParticles(px_, py_ - 18.0f, 0xffef4444, 20, 84.0f);
                } else {
                    spawnParticles(px_, py_ - 18.0f, 0xffc084fc, 16, 75.0f);
                }
                if (me.templeBossGateOpened) {
                    spawnVfx(VFX_GUARDIAN_PHASE, px_, py_ - 28.0f, facing_, 0.90f);
                    lastNoticeText_ = "Cả 3 cơ quan Đền Phong Ấn đã kích hoạt! Cổng Đấu Trường Hộ Vệ Cổ Đại đã mở!";
                }
                if (me.caveLanternLit) {
                    spawnVfx(VFX_FOX_FIRE, px_, py_ - 24.0f, facing_, 0.72f);
                    spawnParticles(px_, py_ - 22.0f, 0xffef4444, 22, 88.0f);
                    shakeIntensity_ = 3.2f; shakeTimer_ = 0.22f;
                } else if (me.caveMirrorRotated) {
                    spawnVfx(VFX_CRYSTAL_BEAM, px_, py_ - 22.0f, facing_, 0.55f);
                    spawnParticles(px_, py_ - 22.0f, 0xff67e8f9, 16, 75.0f);
                }
                if (me.caveMirrorsSolved) {
                    spawnVfx(VFX_CRYSTAL_BEAM, px_, py_ - 28.0f, facing_, 0.95f);
                    spawnParticles(px_, py_ - 26.0f, 0xffef4444, 28, 105.0f);
                    shakeIntensity_ = 4.5f; shakeTimer_ = 0.28f;
                }
                if (me.caveShortcutUsed && mapId_ == 110) {
                    px_ = 860.0f; py_ = 920.0f; vx_ = 0.0f; vy_ = 0.0f; onGround_ = true;
                    world_.progress().setSafePos(110, px_, py_);
                    vcam_.reset(px_, py_, viewW_, 240.0f, worldW_, worldH_);
                    camX_ = vcam_.x(); camY_ = vcam_.y();
                    spawnParticles(px_, py_ - 20.0f, 0xff67e8f9, 20, 82.0f);
                }
                if (me.mountainWinchUnlocked && mapId_ == 111) {
                    world_.progress().setMountainWinchUnlocked(true);
                    spawnParticles(px_, py_ - 22.0f, 0xfffbbf24, 24, 90.0f);
                }
                if (me.mountainWinchUsed && mapId_ == 111) {
                    world_.progress().setMountainWinchUnlocked(true);
                    if (me.mountainWinchOrder == 1) { px_ = 760.0f; py_ = 1220.0f; }
                    else { px_ = 5010.0f; py_ = 860.0f; }
                    vx_ = 0.0f; vy_ = 0.0f; onGround_ = true;
                    world_.progress().setSafePos(111, px_, py_);
                    vcam_.reset(px_, py_, viewW_, 240.0f, worldW_, worldH_);
                    camX_ = vcam_.x(); camY_ = vcam_.y();
                    spawnParticles(px_, py_ - 20.0f, 0xffbae6fd, 22, 85.0f);
                }
                if (me.spiritPillarLit && mapId_ == 107) {
                    spawnVfx(VFX_MIKO_SEAL, px_, py_ - 26.0f, facing_, 0.80f);
                    spawnParticles(px_, py_ - 24.0f, 0xff2dd4bf, 24, 92.0f);
                    shakeIntensity_ = 2.6f; shakeTimer_ = 0.18f;
                }
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                if (me.crystalPrismActivated || me.shortcutOpened || me.spiritPillarLit || me.elevatorCalled || me.statueRotated || me.templeLanternLit || me.caveMirrorsSolved) {
                    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PUZZLE_ACTIVATE, mapId_, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
                }
#endif
                if (quests_.isLoaded() && !me.brokenId.empty() &&
                    (me.mistBellRung || me.crystalPrismActivated || me.shortcutOpened || me.spiritPillarLit ||
                     me.elevatorCalled || me.statueRotated || me.templeLanternLit || me.templeBellRung ||
                     me.templeRuneActivated || me.caveLanternLit || me.caveClueRead || me.caveShortcutUsed)) {
                    quests_.onMechanism(me.brokenId, mapId_, world_.progress());
                }
                if (quests_.isLoaded() && me.caveMirrorsSolved) {
                    quests_.onMirrorsSolved(mapId_, world_.progress());
                }
                if (me.spiritAltarClaimed && mapId_ == 107) {
                    if (!world_.progress().hasSpiritSeal()) {
                        if (inventory_.countById("qst_an_linh") <= 0) {
                            inventory_.addItem(itemDb_, "qst_an_linh", 1, 0, true, true);
                        }
                        if (inventory_.countById("qst_an_linh") <= 0) {
                            // Safe atomic retry: do not flip hasSpiritSeal or lock altar if item grant failed
                            lastNoticeText_ = "Không thể kết tinh Ấn Linh lúc này — hãy chạm Bệ Lễ Tịnh Linh để thử lại!";
                            return EV_DISCOVERY_FOUND;
                        }
                        world_.progress().setHasSpiritSeal(true);
                        world_.progress().solvedMechanismsMutable().insert("spirit_seal_altar_claimed");
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                        ns3_audio40k2_push_reward_c("seal_spirit_altar_107", ns3::audio40k2::EVT_SEAL_BELL, 3, static_cast<int64_t>(envTimeSec_ * 1000.0f));
#endif
                        for (auto& mm : mechSys_.mechanismsMutable()) {
                            if (mm.def.kind == MECH_SPIRIT_SEAL_ALTAR || mm.def.kind == MECH_SPIRIT_SEAL_PILLAR) {
                                mm.state = 2;
                            }
                        }
                        addExp(180);
                        money_ += 120;
                        spawnVfx(VFX_MIKO_SEAL, px_, py_ - 32.0f, facing_, 1.05f);
                        spawnParticles(px_, py_ - 28.0f, 0xff67e8f9, 32, 110.0f);
                        shakeIntensity_ = 4.2f; shakeTimer_ = 0.28f;
                        lastNoticeText_ = "Thu nhận Ấn Linh! Một trong Tam Ấn cổ đại đã cộng hưởng trong túi đồ.";
                        if (quests_.isLoaded()) {
                            quests_.onClaimSpiritSeal("spirit_altar_107", mapId_, world_.progress());
                        }
                    } else {
                        world_.progress().solvedMechanismsMutable().insert("spirit_seal_altar_claimed");
                        for (auto& mm : mechSys_.mechanismsMutable()) {
                            if (mm.def.kind == MECH_SPIRIT_SEAL_ALTAR || mm.def.kind == MECH_SPIRIT_SEAL_PILLAR) {
                                mm.state = 2;
                            }
                        }
                        lastNoticeText_ = "Ấn Linh tại Hồ Tịnh Linh đã được thu nhận (Đã nhận).";
                    }
                }
                syncMechanismSolids();
                return EV_DISCOVERY_FOUND;
            }
        }
        for (const auto& d : m.discoveries) {
            if (!world_.progress().isInteractableCompleted(d.id) && std::fabs(px_ - d.x) <= 44.0f && std::fabs(py_ - d.y) <= 38.0f) {
                world_.progress().markInteractableCompleted(d.id);
                if (quests_.isLoaded()) {
                    quests_.onInteract(d.id, mapId_, world_.progress());
                }
                money_ += d.moneyReward;
                addExp(d.expReward);
                spawnLootOrbs(d.x, d.y - 14.0f, 5);
                spawnParticles(d.x, d.y - 14.0f, 0xff38bdf8, 16, 70.0f);
                lastNoticeText_ = d.desc.empty() ? ("Khám phá " + d.name + "!") : d.desc;
                return EV_DISCOVERY_FOUND;
            }
        }
        return EV_NONE;
    }
    int32_t hint = nearestInteractHint();
    if (hint == 1) return EV_RETURN_BASE;
    if (hint == 2) return EV_OPEN_DIALOGUE;
    if (hint == 3 && !chestOpened_) {
        chestOpened_ = true;
        money_ += chestRewardMoney_;
        addExp(chestRewardExp_);
        if (!chestItemsGranted_) {
            chestItemsGranted_ = true;
            auto rewards = loot_.getChest8001Rewards();
            recentRewards_.clear();
            recentRewardSource_ = "chest_8001";
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_reward_c("chest_8001", ns3::audio40k2::EVT_CHEST_OPEN, 8001, static_cast<int64_t>(envTimeSec_ * 1000.0f));
#endif
            for (const auto& r : rewards) {
                inventory_.addItem(itemDb_, r.itemId, r.qty, 0, false, true);
                recentRewards_.push_back(r);
            }
            syncPotionCountsFromInventory();
        }
        spawnLootOrbs(chestX_, chestY_ - 12.0f, 8);
        spawnParticles(chestX_, chestY_ - 12.0f, 0xfffde047, 16, 80.0f);
        return EV_CHEST_OPENED;
    }
    if (hint == 4) {
        for (const auto& s : shrines_) {
            if (std::fabs(px_ - s.x) <= 44.0f) {
                respawnX_ = s.x;
                respawnY_ = s.y;
                hp_ = maxHp_;
                mp_ = maxMp_;
                spawnPopup(px_, py_ - 34.0f, maxHp_, POPUP_HEAL);
                spawnParticles(s.x, s.y - 20.0f, 0xff86efac, 14, 65.0f);
                return EV_SHRINE_SAVED;
            }
        }
    }
    return EV_NONE;
}

void ExpansionEngine::findNearestShrine(float& outX, float& outY) const {
    float bestDist = 1e9f;
    outX = respawnX_;
    outY = respawnY_;
    for (const auto& s : shrines_) {
        float d = std::fabs(px_ - s.x);
        if (d < bestDist) {
            bestDist = d;
            outX = s.x;
            outY = s.y;
        }
    }
}

bool ExpansionEngine::triggerRespawn() {
    if (heroDeadState_ == 0) return false;
    float sx = respawnX_, sy = respawnY_;
    if (world_.isWorldMode()) {
        int32_t rMap = world_.progress().respawnMapId();
        if (rMap >= 111 && !canEnterMap(rMap)) {
            rMap = world_.hasActiveMap(109) ? 109 : 101;
            world_.progress().setRespawnShrine(rMap, rMap == 109 ? 6080.0f : 110.0f, rMap == 109 ? 1120.0f : 540.0f);
        }
        if (rMap != mapId_ && world_.hasActiveMap(rMap) && canEnterMap(rMap)) {
            enterWorldMap(rMap, "");
        }
        sx = world_.progress().respawnX();
        sy = world_.progress().respawnY();
    } else {
        findNearestShrine(sx, sy);
    }
    if (mapId_ == 109 && (!isTempleBossGateOpen() || !world_.progress().isAncientGuardianDefeated()) && sx > 6210.0f) {
        sx = 6080.0f;
        sy = 1120.0f;
    }
    if (mapId_ == 110 && !isCaveVaultGateOpen() && sx > 3820.0f) {
        sx = 3760.0f;
        sy = 1060.0f;
    }
    respawnX_ = sx;
    respawnY_ = sy;
    if (mapId_ == 112 && !world_.progress().isWolfGodDefeated() && sx >= 2210.0f) {
        sx = 1870.0f;
        sy = 900.0f;
    }
    respawnX_ = sx;
    respawnY_ = sy;
    spiderQueenArenaTriggered_ = false;
    ancientGuardianArenaTriggered_ = false;
    wolfGodArenaTriggered_ = false;
    wolfGodPillarCracked_ = false;
    if (mapId_ == 112 && !world_.progress().isWolfGodDefeated()) {
        WolfGodArenaConfig wcfg;
        for (auto& e : entities_) {
            if (e.type == ENT_BOSS_WOLF_GOD && e.alive) {
                WolfGodAI::resetBoss(e, wcfg);
            }
        }
        projectiles_.clear();
        dangerZones_.clear();
        vfxList_.clear();
    }
    if (mapId_ == 109 && !world_.progress().isAncientGuardianDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_BOSS_ANCIENT_GUARDIAN && e.alive) {
                e.hp = e.maxHp;
                e.phase = 1;
                e.phase2Triggered = false;
                e.phase3Triggered = false;
                e.state = AI_IDLE;
                e.activeSkillId = MSKILL_NONE;
                e.weakenedTimer = 0.0f;
                e.guardTimer = 0.0f;
                e.x = e.homeX;
                e.y = e.homeY;
                e.vx = 0.0f;
            }
        }
        bossPhase_ = 1;
    }

    if (multiLayer_) {
        resolveSafeMultiLayerPos(sx, sy, px_, py_);
        vcam_.reset(px_, py_, viewW_, 240.0f, worldW_, worldH_);
        camX_ = vcam_.x();
        camY_ = vcam_.y();
    } else {
        px_ = std::clamp(sx, 32.0f, worldW_ - 32.0f);
        py_ = groundAt(px_);
        camX_ = std::clamp(px_ - viewW_ * 0.42f, 0.0f, std::max(0.0f, worldW_ - viewW_));
        camY_ = 0.0f;
    }
    vx_ = vy_ = 0.0f;
    onGround_ = true;
    standingDynPlatIdx_ = -1;
    doubleJumpReady_ = true;
    airDashesUsed_ = 0;

    hp_ = maxHp_;
    mp_ = maxMp_;
    heroDeadState_ = 0;
    deathAnimTimer_ = 0.0f;
    heroAnimState_ = HERO_IDLE;
    comboStep_ = 0;
    comboHitCount_ = 0;
    comboResetTimer_ = 0.0f;
    attackTimer_ = 0.0f;
    dashTimer_ = 0.0f;
    castTimer_ = 0.0f;
    hurtAnimTimer_ = 0.0f;
    hitStopTimer_ = 0.0f;
    slowMoTimer_ = 0.0f;

    // Reset all combat statuses & grant 2.0s respawn invulnerability (Section XII)
    heroStatus_.resetAll();
    heroStatus_.respawnInvulnTimer = balance_.respawnInvulnSec;
    skills_.clones.clear();

    // Clear enemy projectiles & danger zones around respawn point
    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
        [&](const Projectile& p) { return !p.fromPlayer && std::fabs(p.x - px_) < 260.0f; }), projectiles_.end());
    dangerZones_.erase(std::remove_if(dangerZones_.begin(), dangerZones_.end(),
        [&](const DangerZone& dz) { return px_ >= dz.x0 - 120.0f && px_ <= dz.x1 + 120.0f; }), dangerZones_.end());

    clearInputs();
    spawnParticles(px_, py_ - 18.0f, 0xff9ef0ff, 18, 75.0f);
    pendingEvent_ = EV_PLAYER_RESPAWN;
    return true;
}

int32_t ExpansionEngine::step(float dtSeconds, int32_t inputMask, int32_t viewportWidth) {
    if (viewportWidth > 160) viewW_ = static_cast<float>(viewportWidth);
    if (uiPaused_) {
        inputMask_ = 0;
        return EV_NONE;
    }
    inputMask_ |= inputMask;
    float clamped = std::clamp(dtSeconds, 0.0f, MAX_DT);
    accumulator_ += clamped;
    pendingEvent_ = EV_NONE;

    int steps = 0;
    while (accumulator_ >= FIXED_DT && steps < 4) {
        accumulator_ -= FIXED_DT;
        steps++;

        // World Engine: portal cooldown & map transition state machine (0.25s fade-out -> commit -> 0.25s fade-in)
        if (world_.isWorldMode()) {
            world_.portals().tick(FIXED_DT);
            if (world_.transition().step(FIXED_DT)) {
                int32_t destId = world_.transition().targetMapId();
                std::string destPortal = world_.transition().targetPortalId();
                if (enterWorldMap(destId, destPortal)) {
                    pendingEvent_ = EV_MAP_CHANGED;
                } else {
                    world_.transition().rollback("Không thể tải bản đồ đích, giữ nguyên bản đồ hiện tại.");
                    lastNoticeText_ = world_.transition().lastError();
                }
            }
            if (world_.transition().isBlockingInput()) {
                inputMask_ = 0;
                continue;
            }
        }

        // Non-blocking hit-stop freezes world motion briefly while keeping UI responsive
        if (hitStopTimer_ > 0.0f) {
            hitStopTimer_ = std::max(0.0f, hitStopTimer_ - FIXED_DT);
            if (shakeTimer_ > 0.0f) {
                shakeTimer_ = std::max(0.0f, shakeTimer_ - FIXED_DT);
                shakeOffX_ = (nextRand01() * 2.0f - 1.0f) * shakeIntensity_;
                shakeOffY_ = (nextRand01() * 2.0f - 1.0f) * shakeIntensity_;
            }
            continue;
        }

        // Perfect Dodge slow-mo scales world dt for 0.25s without corrupting cooldowns!
        float worldDt = FIXED_DT;
        if (slowMoTimer_ > 0.0f) {
            slowMoTimer_ = std::max(0.0f, slowMoTimer_ - FIXED_DT);
            worldDt = FIXED_DT * balance_.perfectDodgeSlowScale;
        }

        fixedUpdate(FIXED_DT, worldDt);
        prevInputMask_ = inputMask_;
        inputMask_ = inputMask;
    }
    if (steps > 0) inputMask_ = 0;
    return pendingEvent_;
}

void ExpansionEngine::fixedUpdate(float realDt, float worldDt) {
    // Cooldowns & real-time UI timers always advance at realDt (never corrupted by slow-mo!)
    skills_.updateCooldowns(realDt);
    StatusEffectsSystem::updateHeroStatuses(heroStatus_, realDt);
    if (dashCooldown_ > 0.0f) dashCooldown_ = std::max(0.0f, dashCooldown_ - realDt);
    if (perfectDodgeBannerTimer_ > 0.0f) perfectDodgeBannerTimer_ = std::max(0.0f, perfectDodgeBannerTimer_ - realDt);
    if (ultDarkenTimer_ > 0.0f) ultDarkenTimer_ = std::max(0.0f, ultDarkenTimer_ - realDt);

    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - realDt);
        float decay = std::min(1.0f, shakeTimer_ * 4.0f);
        shakeOffX_ = (nextRand01() * 2.0f - 1.0f) * shakeIntensity_ * decay;
        shakeOffY_ = (nextRand01() * 2.0f - 1.0f) * shakeIntensity_ * decay;
    } else {
        shakeOffX_ = shakeOffY_ = 0.0f;
    }

    // Passive MP regeneration (gentle so skills remain usable during long boss fights)
    if (heroDeadState_ == 0 && mp_ < maxMp_) {
        static float mpRegenAcc = 0.0f;
        mpRegenAcc += realDt * (maxMp_ * 0.018f);
        if (mpRegenAcc >= 1.0f) {
            int32_t gain = static_cast<int32_t>(mpRegenAcc);
            mpRegenAcc -= gain;
            mp_ = std::min(maxMp_, mp_ + gain);
        }
    }

    bool questCutsceneBlocking = quests_.isLoaded() && !quests_.pendingCutsceneId().empty();
    if (!questCutsceneBlocking) {
        updatePlayer(worldDt);
        if (mapId_ == 112 && wolfGodArenaTriggered_ && px_ < 2232.0f) {
            px_ = 2232.0f;
            if (vx_ < 0.0f) vx_ = 0.0f;
        }
        tryGrantWolfGodReward();
        updateEntities(worldDt);
        updateProjectiles(worldDt);
        updateDangerZones(worldDt);
    } else {
        tryGrantWolfGodReward();
    }

    // Update Shadow Clones (Skill 3)
    SkillCastCallbacks cb = {
        [this](Entity& e, int32_t rawDmg, float kDir, bool isSkill, int32_t pk) {
            damageEntity(e, rawDmg, kDir, isSkill, pk);
        },
        [this](float x, float y, int32_t col, int32_t cnt, float spd) {
            spawnParticles(x, y, col, cnt, spd);
        },
        [this](int32_t kind, float x, float y, int32_t fac, float dur) {
            spawnVfx(kind, x, y, fac, dur);
        },
        [this](float x, float y, int32_t fac, int32_t anim, int32_t tint) {
            spawnAfterimage(x, y, fac, anim, tint);
        },
        [this](const Projectile& p) { projectiles_.push_back(p); },
        [this](float x) {
            if (multiLayer_) {
                return py_;
            }
            return groundAt(x);
        },
        [this](float hs, float sh) {
            if (hs > hitStopTimer_) hitStopTimer_ = hs;
            if (sh > shakeIntensity_ || shakeTimer_ <= 0.0f) { shakeIntensity_ = sh; shakeTimer_ = 0.20f; }
        }
    };
    SkillSystem::updateClones(skills_, worldDt, entities_, cb);

    if (multiLayer_) {
        platSys_.update(worldDt);
        platSys_.fillCollisionRects(dynPlatBuf_);
        HazardTickOut ht = hazardSys_.update(
            worldDt, px_, py_, heroDeadState_ != 0 || heroStatus_.isInvulnerable(), uiPaused_,
            terrainCol_, countActiveSpiderlings(), 3);
        if (ht.playerPoisonDmg > 0 && heroDeadState_ == 0) {
            int32_t adj = hasEquippedPoisonRing()
                ? std::max(1, static_cast<int32_t>(std::round(ht.playerPoisonDmg * 0.60f)))
                : ht.playerPoisonDmg;
            damagePlayer(adj, 0.0f, ht.playerSlowSec, 0.0f);
        }
        if (ht.playerImpactDmg > 0 && heroDeadState_ == 0) {
            damagePlayer(ht.playerImpactDmg, (facing_ > 0 ? -1.0f : 1.0f), ht.playerSlowSec, 0.25f);
        } else if (ht.playerSlowSec > 0.0f && heroDeadState_ == 0) {
            StatusEffectsSystem::applyHeroSlow(heroStatus_, ht.playerSlowSec);
        }
        envTimeSec_ += worldDt;
        behindWaterfall_ = ht.behindWaterfall;
        toxicMistRatio_ = ht.toxicBuildupRatio;
        if (deepWaterRecoverCd_ > 0.0f) deepWaterRecoverCd_ = std::max(0.0f, deepWaterRecoverCd_ - worldDt);
        if (ht.inShallowWater && std::fabs(vx_) > 20.0f && (static_cast<int32_t>(envTimeSec_ * 20.0f) % 4 == 0)) {
            spawnParticles(px_, py_ - 2.0f, 0xff67e8f9, 2, 35.0f);
        }
        mountainWindState_ = (mapId_ == 111) ? ht.windState : 0;
        if (ht.inWindVent && heroDeadState_ == 0) {
            if (!onGround_ && vy_ > -110.0f) vy_ -= 360.0f * worldDt;
        }
        if (mapId_ == 111 && ht.windPushX != 0.0f && heroDeadState_ == 0 && dashTimer_ <= 0.0f && !isBehindMountainShelter(px_, py_)) {
            float windDx = ht.windPushX * worldDt;
            float candX = std::clamp(px_ + windDx, 28.0f, worldW_ - 28.0f);
            if (!terrainCol_.hitsSolidPoint(candX - 10.0f, py_ - 14.0f)) {
                px_ = candX;
            }
            if (static_cast<int32_t>(envTimeSec_ * 20.0f) % 3 == 0) {
                spawnParticles(px_ + 18.0f, py_ - 18.0f, 0xffe0f2fe, 2, 75.0f);
            }
        }
        if (ht.inDeepWater && heroDeadState_ == 0 && deepWaterRecoverCd_ <= 0.0f) {
            deepWaterRecoverCd_ = 0.85f;
            spawnVfx(VFX_WATER_SPLASH, px_, py_ - 6.0f, facing_, 0.45f);
            spawnParticles(px_, py_ - 8.0f, 0xff7dd3fc, 16, 85.0f);
            float rx = world_.currentMap().spawnX;
            float ry = world_.currentMap().spawnY;
            if (world_.progress().hasSafePosForMap(mapId_) &&
                !hazardSys_.isPointInUnsafeHazard(world_.progress().safeX(), world_.progress().safeY())) {
                rx = world_.progress().safeX();
                ry = world_.progress().safeY();
            }
            resolveSafeMultiLayerPos(rx, ry, px_, py_);
            vx_ = 0.0f;
            vy_ = 0.0f;
            onGround_ = true;
            doubleJumpReady_ = true;
            heroStatus_.hurtInvulnTimer = std::max(heroStatus_.hurtInvulnTimer, 0.65f);
            lastNoticeText_ = "Nước sâu! Đã quay lại bờ an toàn gần nhất.";
        }
        for (const auto& dtDart : ht.firedDarts) {
            Projectile dp;
            dp.x = dtDart.x;
            dp.y = dtDart.y;
            dp.vx = dtDart.dirX * 215.0f;
            dp.vy = 0.0f;
            dp.life = 2.0f;
            dp.dmg = dtDart.dmg;
            dp.kind = PROJ_DART_TRAP;
            dp.color = 0xfff97316;
            projectiles_.push_back(dp);
            spawnParticles(dtDart.x, dtDart.y, 0xfff97316, 6, 45.0f);
        }
        for (const auto& pos : ht.hatchPositions) {
            Entity s;
            s.id = static_cast<int32_t>(entities_.size()) + 1001;
            s.type = ENT_MOB_SPIDERLING;
            s.x = pos.first;
            s.y = pos.second;
            s.homeX = pos.first;
            s.w = 24.0f;
            s.h = 20.0f;
            s.summoned = true;
            s.alive = true;
            CombatStats bs = currentHeroStats();
            CombatSystem::scaleEntityForHero(s, maxHp_, bs, balance_);
            s.maxHp = std::max(45, s.maxHp / 2);
            s.hp = s.maxHp;
            entities_.push_back(s);
            spawnParticles(pos.first, pos.second - 8.0f, 0xffa3e635, 8, 50.0f);
        }
        if (mapId_ == 109 && !isTempleBossGateOpen() && px_ > 6216.0f) {
            px_ = 6216.0f;
            vx_ = std::min(vx_, 0.0f);
            dashTimer_ = 0.0f;
            lastNoticeText_ = "Cổng Đấu Trường bị phong ấn! Cần thắp 3 Thạch Đăng, gõ Chuông Trấn Hồn và giải 3 Pháp Trận Địa Cung.";
        }
        if (mapId_ == 110 && !isCaveVaultGateOpen() && px_ > 3820.0f) {
            px_ = 3820.0f;
            vx_ = std::min(vx_, 0.0f);
            dashTimer_ = 0.0f;
            lastNoticeText_ = "Cổng Kho Huyết Nguyệt đang khóa! Hãy xoay đúng 3 Đài Gương Thạch Anh tại Hồ Gương Ngầm.";
        }
        // Track visited rooms & safe grounded position (not in poison pool or on collapsing platform)
        const auto& m = world_.currentMap();
        for (const auto& rm : m.rooms) {
            if (px_ >= rm.x0 && px_ <= rm.x1 && py_ >= rm.y0 && py_ <= rm.y1) {
                world_.progress().markRoomVisited(rm.id);
            }
        }
        if (onGround_ && standingDynPlatIdx_ < 0 && !hazardSys_.isPointInPoisonPool(px_, py_)) {
            float dummyY = py_;
            if (terrainCol_.findStaticSupportAt(px_, py_, 10.0f, 34.0f, 6.0f, 10.0f, dummyY)) {
                world_.progress().setSafePos(mapId_, px_, dummyY);
            }
        }
    }

    updateEffects(worldDt);

    if (multiLayer_) {
        float bossX = 0.0f, bossY = 0.0f;
        bool bossActive = false;
        if (mapId_ == 105 && spiderQueenArenaTriggered_) {
            for (const auto& e : entities_) {
                if (e.alive && e.type == ENT_BOSS_SPIDER_QUEEN) {
                    bossActive = true; bossX = e.x; bossY = e.y; break;
                }
            }
        } else if (mapId_ == 112 && wolfGodArenaTriggered_) {
            for (const auto& e : entities_) {
                if (e.alive && e.type == ENT_BOSS_WOLF_GOD) {
                    bossActive = true; bossX = e.x; bossY = e.y; break;
                }
            }
        } else if (mapId_ == 109 && ancientGuardianArenaTriggered_) {
            for (const auto& e : entities_) {
                if (e.alive && e.type == ENT_BOSS_ANCIENT_GUARDIAN) {
                    bossActive = true; bossX = e.x; bossY = e.y; break;
                }
            }
        }
        vcam_.update(realDt, px_, py_, vx_, vy_, facing_, viewW_, 240.0f, worldW_, worldH_,
                     true, bossActive, bossX, bossY);
        camX_ = vcam_.x();
        camY_ = vcam_.y();
    } else {
        // Smooth camera follow clamped to [0, worldW_ - viewW_]
        float targetCam = std::clamp(px_ - viewW_ * 0.42f, 0.0f, std::max(0.0f, worldW_ - viewW_));
        camX_ += (targetCam - camX_) * std::min(1.0f, realDt * 9.0f);
        camY_ = 0.0f;
    }
}

bool ExpansionEngine::checkPerfectDodgeThreat() const {
    for (const auto& e : entities_) {
        if (!e.alive) continue;
        float dist = std::fabs(e.x - px_);
        if (dist <= 78.0f && (e.state == AI_ATTACK || e.state == AI_BITE || e.state == AI_TELEGRAPH || e.state == AI_ULT_BLAST)) {
            if (e.stateTimer <= balance_.perfectDodgeWindow + 0.14f) return true;
        }
    }
    for (const auto& p : projectiles_) {
        if (p.fromPlayer) continue;
        if (std::fabs(p.x - px_) <= 46.0f && std::fabs(p.y - (py_ - 16.0f)) <= 32.0f) return true;
    }
    for (const auto& dz : dangerZones_) {
        if (!dz.exploded && px_ >= dz.x0 - 8.0f && px_ <= dz.x1 + 8.0f && dz.timer <= 0.35f) return true;
    }
    return false;
}

bool ExpansionEngine::startDash() {
    if (dashCooldown_ > 0.0f || dashTimer_ > 0.0f || heroDeadState_ != 0) return false;
    if (!onGround_ && airDashesUsed_ >= balance_.maxAirDashes) return false;
    if (!onGround_) airDashesUsed_++;

    dashTimer_ = balance_.dashDuration;
    dashCooldown_ = balance_.dashCooldown;
    dashDir_ = static_cast<float>(facing_);
    if (inputMask_ & IN_LEFT) { dashDir_ = -1.0f; facing_ = -1; }
    else if (inputMask_ & IN_RIGHT) { dashDir_ = 1.0f; facing_ = 1; }

    heroStatus_.dashIFrameTimer = balance_.dashIFrameSec;
    afterimageAcc_ = 0.0f;
    vy_ = 0.0f;
    attackTimer_ = 0.0f;
    heroAnimState_ = HERO_DASH;
    spawnParticles(px_, py_ - 4.0f, 0xffd6d3d1, 8, 65.0f);

    // Check Perfect Dodge window!
    if (checkPerfectDodgeThreat()) {
        slowMoTimer_ = balance_.perfectDodgeSlowSec;
        perfectDodgeBannerTimer_ = 1.05f;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PERFECT_DODGE, 0, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        int32_t mpGain = std::max(1, static_cast<int32_t>(std::round(maxMp_ * balance_.perfectDodgeMpPct)));
        mp_ = std::min(maxMp_, mp_ + mpGain);
        skills_.addRage(balance_.rageOnPerfectDodge, false, balance_);
        StatusEffectsSystem::activatePerfectDodgeBuff(heroStatus_, 4.0f);
        spawnPopup(px_, py_ - 38.0f, mpGain, POPUP_MP_RESTORE);
        spawnPopup(px_, py_ - 52.0f, 1, POPUP_PERFECT_DODGE);
        spawnVfx(VFX_PERFECT_DODGE_FX, px_, py_ - 16.0f, facing_, 0.28f);
        spawnParticles(px_, py_ - 16.0f, 0xff7ce8ff, 14, 95.0f);
        if (pendingEvent_ == EV_NONE) pendingEvent_ = EV_PERFECT_DODGE;
    }
    return true;
}

void ExpansionEngine::startMeleeAttack(bool isAir, bool isPlunge) {
    CombatStats st = currentHeroStats();
    swingHitIds_.clear();
    meleeHitApplied_ = false;
    attackIsAir_ = isAir;
    attackIsPlunge_ = isPlunge;

    if (isPlunge) {
        comboStep_ = 0;
        attackDuration_ = 0.40f;
        attackTimer_ = attackDuration_;
        attackHitRatio_ = 0.25f;
        vy_ = 360.0f;
        heroAnimState_ = HERO_AIR_ATK;
        return;
    }
    if (isAir) {
        comboStep_ = 0;
        attackDuration_ = balance_.airAtkDur / st.attackSpeed;
        attackTimer_ = attackDuration_;
        attackHitRatio_ = 0.38f;
        heroAnimState_ = HERO_AIR_ATK;
        return;
    }

    // Ground 3-hit combo progression (1 -> 2 -> 3 -> 1)
    if (comboResetTimer_ > 0.0f && comboStep_ >= 1 && comboStep_ < 3) {
        comboStep_++;
    } else {
        comboStep_ = 1;
    }
    int idx = comboStep_ - 1;
    attackDuration_ = balance_.comboDur[idx] / st.attackSpeed;
    attackTimer_ = attackDuration_;
    attackHitRatio_ = balance_.comboHitRatio[idx];
    comboResetTimer_ = balance_.comboResetSec + attackDuration_;
    heroAnimState_ = (comboStep_ == 1) ? HERO_ATK1 : ((comboStep_ == 2) ? HERO_ATK2 : HERO_ATK3);
    vx_ = facing_ * (comboStep_ == 3 ? 42.0f : 24.0f);
}

void ExpansionEngine::applyMeleeHit() {
    CombatStats st = currentHeroStats();
    float mult = 1.0f;
    float reach = 50.0f;
    float knock = 24.0f;
    float stunSec = 0.0f;
    float hitStop = 0.035f;
    float shake = 2.0f;

    if (attackIsAir_) {
        mult = balance_.airAtkMult;
        reach = 52.0f;
        knock = 32.0f;
        hitStop = 0.040f;
        spawnVfx(VFX_AIR_SLASH, px_ + facing_ * 20.0f, py_ - 16.0f, facing_, 0.24f);
    } else {
        int idx = std::clamp(comboStep_ - 1, 0, 2);
        mult = balance_.comboMult[idx];
        knock = balance_.comboKnock[idx];
        stunSec = balance_.comboStun[idx];
        hitStop = balance_.comboHitStop[idx];
        reach = (comboStep_ == 3) ? 62.0f : 50.0f;
        shake = (comboStep_ == 3) ? 5.2f : (comboStep_ == 2 ? 2.8f : 1.8f);
        int32_t vfxK = (comboStep_ == 1) ? VFX_SLASH_1 : ((comboStep_ == 2) ? VFX_SLASH_2 : VFX_SLASH_3);
        spawnVfx(vfxK, px_ + facing_ * 22.0f, py_ - 14.0f, facing_, (comboStep_ == 3) ? 0.30f : 0.22f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        if (comboStep_ == 3) {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_COMBO_FINISHER, weaponIdx_, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
        }
#endif
    }

    bool anyHit = false;
    for (auto& e : entities_) {
        if (!e.alive) continue;
        if (std::find(swingHitIds_.begin(), swingHitIds_.end(), e.id) != swingHitIds_.end()) continue;
        float dx = e.x - px_;
        bool inFront = (facing_ > 0) ? (dx >= -14.0f && dx <= reach + e.w * 0.45f)
                                     : (dx <= 14.0f && dx >= -(reach + e.w * 0.45f));
        if (inFront && std::fabs(e.y - py_) <= 44.0f) {
            swingHitIds_.push_back(e.id);
            int32_t rawDmg = static_cast<int32_t>(std::round(st.atk * mult));
            damageEntity(e, rawDmg, static_cast<float>(facing_), false, -1);
            if (e.type != ENT_MINI_BOSS_WOLF) {
                e.x = std::clamp(e.x + facing_ * (knock * 0.20f), 28.0f, worldW_ - 28.0f);
            }
            if (stunSec > 0.0f) {
                StatusEffectsSystem::applyEntityStun(e, stunSec);
            }
            anyHit = true;
        }
    }

    // Passive Anh Nguyet Tram: Combo 3 launches crescent moon slash (+60% ATK, 8s CD)
    if (!attackIsAir_ && comboStep_ == 3 && passiveAnhNguyetTram_ && anhNguyetCd_ <= 0.0f) {
        anhNguyetCd_ = 8.0f;
        Projectile moon;
        moon.x = px_ + facing_ * 24.0f;
        moon.y = py_ - 16.0f;
        moon.vx = facing_ * 255.0f;
        moon.vy = 0.0f;
        moon.life = 1.35f;
        moon.dmg = std::max(1, static_cast<int32_t>(std::round(st.atk * 0.60f)));
        moon.color = 0xffff3860;
        moon.kind = PROJ_BLOOD_CRESCENT;
        moon.fromPlayer = true;
        moon.piercing = true;
        moon.remainingHits = 4;
        projectiles_.push_back(moon);
        spawnVfx(VFX_BLOOD_NOVA, px_ + facing_ * 20.0f, py_ - 16.0f, facing_, 0.34f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PROJECTILE_CHAIN, PROJ_BLOOD_CRESCENT, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        spawnParticles(px_ + facing_ * 22.0f, py_ - 16.0f, 0xffff3860, 14, 95.0f);
    }

    if (multiLayer_) {
        float sMinX = (facing_ > 0) ? (px_ - 12.0f) : (px_ - reach - 12.0f);
        float sMaxX = (facing_ > 0) ? (px_ + reach + 12.0f) : (px_ + 12.0f);
        float sMinY = py_ - 46.0f;
        float sMaxY = py_ + 8.0f;
        int32_t slashDmg = std::max(25, static_cast<int32_t>(std::round(st.atk * mult)));
        if (hazardSys_.applyMeleeSlash(sMinX, sMaxX, sMinY, sMaxY, slashDmg) > 0) {
            anyHit = true;
            spawnParticles(px_ + facing_ * 26.0f, py_ - 16.0f, 0xffa3e635, 10, 75.0f);
        }
        MechanismEvent me = mechSys_.applyMeleeSlash(
            sMinX, sMaxX, sMinY, sMaxY, slashDmg,
            world_.progress().brokenCocoonsMutable(),
            world_.progress().solvedMechanismsMutable());
        if (me.cocoonBroken || me.fakeWallBroken || me.mistBellRung || me.crystalPrismActivated || !me.message.empty()) {
            anyHit = true;
            if (!me.message.empty()) lastNoticeText_ = me.message;
            if (me.moneyReward > 0) money_ += me.moneyReward;
            if (me.expReward > 0) addExp(me.expReward);
            if (me.mistBellRung) {
                spawnVfx(VFX_MIST_BELL_WAVE, px_ + facing_ * 24.0f, py_ - 22.0f, facing_, 0.75f);
                spawnParticles(px_ + facing_ * 24.0f, py_ - 18.0f, 0xffbae6fd, 22, 95.0f);
            } else if (me.crystalPrismActivated) {
                spawnVfx(VFX_CRYSTAL_BEAM, px_ + facing_ * 24.0f, py_ - 20.0f, facing_, 0.75f);
                spawnParticles(px_ + facing_ * 24.0f, py_ - 18.0f, 0xff67e8f9, 22, 95.0f);
            } else {
                spawnParticles(px_ + facing_ * 28.0f, py_ - 18.0f, 0xffc084fc, 18, 85.0f);
            }
            if (quests_.isLoaded() && !me.brokenId.empty() &&
                (me.cocoonBroken || me.fakeWallBroken || me.mistBellRung || me.crystalPrismActivated)) {
                quests_.onMechanism(me.brokenId, mapId_, world_.progress());
            }
            syncMechanismSolids();
            if (me.allCocoonsBroken) {
                vcam_.startFocusCutscene(4480.0f, 920.0f, 2.2f);
                pendingEvent_ = EV_DISCOVERY_FOUND;
            }
        }
    }

    if (anyHit) {
        if (hitStop > hitStopTimer_) hitStopTimer_ = hitStop;
        if (shake > shakeIntensity_ || shakeTimer_ <= 0.0f) {
            shakeIntensity_ = shake;
            shakeTimer_ = (comboStep_ == 3) ? 0.22f : 0.12f;
        }
    }
}

bool ExpansionEngine::castSkillSlot(int32_t skillIdx) {
    if (heroDeadState_ != 0 || heroStatus_.isStunned()) return false;
    CombatStats st = currentHeroStats();
    SkillCastCallbacks cb = {
        [this](Entity& e, int32_t rawDmg, float kDir, bool isSkill, int32_t pk) {
            damageEntity(e, rawDmg, kDir, isSkill, pk);
        },
        [this](float x, float y, int32_t col, int32_t cnt, float spd) {
            spawnParticles(x, y, col, cnt, spd);
        },
        [this](int32_t kind, float x, float y, int32_t fac, float dur) {
            spawnVfx(kind, x, y, fac, dur);
        },
        [this](float x, float y, int32_t fac, int32_t anim, int32_t tint) {
            spawnAfterimage(x, y, fac, anim, tint);
        },
        [this](const Projectile& p) { projectiles_.push_back(p); },
        [this](float x) { return multiLayer_ ? py_ : groundAt(x); },
        [this](float hs, float sh) {
            if (hs > hitStopTimer_) hitStopTimer_ = hs;
            if (sh > shakeIntensity_ || shakeTimer_ <= 0.0f) { shakeIntensity_ = sh; shakeTimer_ = 0.26f; }
        }
    };
    bool ok = SkillSystem::castSkill(skillIdx, skills_, balance_, st, heroStatus_,
                                     px_, py_, facing_, worldW_, mp_, maxMp_, entities_, cb);
    if (ok) {
        castTimer_ = (skillIdx == 3) ? 0.52f : 0.32f;
        attackTimer_ = 0.0f;
        heroAnimState_ = HERO_CAST;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SKILL_CAST, skillIdx, 1, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        if (skillIdx == 3) {
            ultDarkenTimer_ = 1.20f;
            if (pendingEvent_ == EV_NONE) pendingEvent_ = EV_AWAKENING_START;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_AWAKENING_BURST, 0, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        }
    }
    return ok;
}

void ExpansionEngine::updatePlayer(float dt) {
    // Handle Death animation & Defeat lock (Section XII)
    if (heroDeadState_ == 1) {
        vx_ = 0.0f;
        vy_ = std::min(vy_ + 760.0f * dt, 360.0f);
        if (multiLayer_) {
            terrainCol_.moveActor(px_, py_, vx_, vy_, 10.0f, 34.0f, dt, false, false, dynPlatBuf_);
        } else {
            py_ = std::min(groundAt(px_), py_ + vy_ * dt);
        }
        heroAnimState_ = HERO_DEATH;
        deathAnimTimer_ -= dt;
        if (deathAnimTimer_ <= 0.0f) {
            heroDeadState_ = 2;
            pendingEvent_ = EV_PLAYER_DEFEATED;
        }
        return;
    }
    if (heroDeadState_ == 2) {
        vx_ = 0.0f;
        heroAnimState_ = HERO_DEATH;
        return;
    }

    const int32_t pressed = inputMask_ & (~prevInputMask_);
    const CombatStats st = currentHeroStats();

    if (comboResetTimer_ > 0.0f) {
        comboResetTimer_ = std::max(0.0f, comboResetTimer_ - dt);
        if (comboResetTimer_ <= 0.0f) comboStep_ = 0;
    }
    if (comboCounterTimer_ > 0.0f) {
        comboCounterTimer_ = std::max(0.0f, comboCounterTimer_ - dt);
        if (comboCounterTimer_ <= 0.0f) comboHitCount_ = 0;
    }
    if (attackBufferTimer_ > 0.0f) attackBufferTimer_ = std::max(0.0f, attackBufferTimer_ - dt);
    if (castTimer_ > 0.0f) castTimer_ = std::max(0.0f, castTimer_ - dt);
    if (landTimer_ > 0.0f) landTimer_ = std::max(0.0f, landTimer_ - dt);
    if (hurtAnimTimer_ > 0.0f) hurtAnimTimer_ = std::max(0.0f, hurtAnimTimer_ - dt);
    if (dropThruTimer_ > 0.0f) dropThruTimer_ = std::max(0.0f, dropThruTimer_ - dt);
    if (anhNguyetCd_ > 0.0f) anhNguyetCd_ = std::max(0.0f, anhNguyetCd_ - dt);

    // Potions
    if ((pressed & IN_HP_POT) && hpPotions_ > 0 && hp_ < maxHp_) {
        hpPotions_--;
        int32_t heal = std::max(40, maxHp_ / 2);
        hp_ = std::min(maxHp_, hp_ + heal);
        spawnPopup(px_, py_ - 30.0f, heal, POPUP_HEAL);
    }
    if ((pressed & IN_MP_POT) && mpPotions_ > 0 && mp_ < maxMp_) {
        mpPotions_--;
        int32_t gain = std::max(30, maxMp_ / 2);
        mp_ = std::min(maxMp_, mp_ + gain);
        spawnPopup(px_, py_ - 30.0f, gain, POPUP_MP_RESTORE);
    }

    // Interact
    if (pressed & IN_INTERACT) {
        int32_t ev = triggerInteract();
        if (ev != EV_NONE) pendingEvent_ = ev;
    }

    // Stunned player cannot act
    if (heroStatus_.isStunned()) {
        vx_ *= 0.85f;
        vy_ = std::min(vy_ + 760.0f * dt, 420.0f);
        if (multiLayer_) {
            terrainCol_.moveActor(px_, py_, vx_, vy_, 10.0f, 34.0f, dt, false, false, dynPlatBuf_);
        } else {
            py_ = std::min(groundAt(px_), py_ + vy_ * dt);
        }
        heroAnimState_ = HERO_HURT;
        return;
    }

    // 4 Active Skills (direct buttons & keys 1, 3, 7, 9)
    if (pressed & (IN_SKILL1 | IN_SKILL)) castSkillSlot(0);
    else if (pressed & IN_SKILL2) castSkillSlot(1);
    else if (pressed & IN_SKILL3) castSkillSlot(2);
    else if (pressed & IN_SKILL4) castSkillSlot(3);

    // Dash input
    if (pressed & IN_DASH) {
        startDash();
    }

    // Active Dash motion
    if (dashTimer_ > 0.0f) {
        dashTimer_ = std::max(0.0f, dashTimer_ - dt);
        float dashSpeed = balance_.dashDistance / std::max(0.05f, balance_.dashDuration);
        vx_ = dashDir_ * dashSpeed;
        vy_ = 0.0f;
        if (multiLayer_) {
            terrainCol_.moveActor(px_, py_, vx_, vy_, 10.0f, 34.0f, dt, false, true, dynPlatBuf_);
        } else {
            px_ = std::clamp(px_ + vx_ * dt, 24.0f, worldW_ - 24.0f);
            float gY = groundAt(px_);
            if (py_ > gY) py_ = gY;
        }

        afterimageAcc_ += dt;
        if (afterimageAcc_ >= 0.045f) {
            afterimageAcc_ = 0.0f;
            int32_t tint = heroStatus_.isAwakened() ? 0xffff4268 : 0xff7ce8ff;
            spawnAfterimage(px_, py_, facing_, HERO_DASH, tint);
        }
        heroAnimState_ = HERO_DASH;
        return;
    }

    // Buffer attack press (140ms buffer) or continuous hold auto-combo
    if (pressed & IN_ATTACK) {
        attackBufferTimer_ = balance_.inputBufferSec;
    }
    bool wantsAttack = (attackBufferTimer_ > 0.0f) || ((inputMask_ & IN_ATTACK) != 0);

    if (wantsAttack && attackTimer_ <= 0.0f && castTimer_ <= 0.0f) {
        attackBufferTimer_ = 0.0f;
        if (!onGround_) {
            bool plunge = (inputMask_ & IN_DOWN) != 0;
            startMeleeAttack(true, plunge);
        } else {
            startMeleeAttack(false, false);
        }
    }

    // Active melee attack timing -> sync hit strictly with hitFrame ratio!
    if (attackTimer_ > 0.0f) {
        attackTimer_ = std::max(0.0f, attackTimer_ - dt);
        float progress = 1.0f - (attackTimer_ / std::max(0.01f, attackDuration_));
        if (!meleeHitApplied_ && !attackIsPlunge_ && progress >= attackHitRatio_) {
            meleeHitApplied_ = true;
            applyMeleeHit();
        }
    }

    // Horizontal movement
    float moveX = 0.0f;
    if (inputMask_ & IN_LEFT) { moveX -= 1.0f; facing_ = -1; }
    if (inputMask_ & IN_RIGHT) { moveX += 1.0f; facing_ = 1; }

    if (attackTimer_ > 0.0f && onGround_) {
        vx_ *= 0.82f;
    } else if (castTimer_ > 0.0f && onGround_) {
        vx_ *= 0.75f;
    } else {
        vx_ = moveX * st.moveSpeed;
    }

    // Drop-through platform (Down + Jump) or Jump / Double Jump
    if ((pressed & IN_JUMP) && (inputMask_ & IN_DOWN) && onGround_) {
        dropThruTimer_ = 0.25f;
        onGround_ = false;
        py_ += 4.0f;
    } else if (pressed & IN_JUMP) {
        if (onGround_) {
            vy_ = -268.0f;
            onGround_ = false;
            doubleJumpReady_ = true;
            spawnParticles(px_, py_, 0xffcbd5e1, 5, 45.0f);
        } else if (doubleJumpReady_) {
            vy_ = balance_.doubleJumpVelY;
            doubleJumpReady_ = false;
            spawnVfx(VFX_AIR_RING, px_, py_, facing_, 0.28f);
            spawnParticles(px_, py_, 0xffbae6fd, 8, 60.0f);
            if (quests_.isLoaded() && world_.isWorldMode() && mapId_ == 102 && px_ >= 560.0f && px_ <= 940.0f && py_ <= 165.0f) {
                quests_.onAction("double_jump_dojo_102", mapId_, world_.progress());
            }
        }
    }

    // Gravity & platform/ground collision
    if (multiLayer_ && vcam_.isCutsceneActive()) {
        vx_ = 0.0f;
    }
    bool landed = false;
    if (multiLayer_) {
        if (standingDynPlatIdx_ >= 0 && standingDynPlatIdx_ < static_cast<int32_t>(dynPlatBuf_.size())) {
            const auto& dp = dynPlatBuf_[static_cast<size_t>(standingDynPlatIdx_)];
            if (dp.solid) {
                if (dp.dy < 0.0f && !terrainCol_.hasClearance(px_, py_ + dp.dy, 10.0f, 34.0f)) {
                    standingDynPlatIdx_ = -1; // ceiling safety: never clip Hero into ceiling
                } else {
                    px_ += dp.dx;
                    py_ += dp.dy;
                }
            }
        }
        if (dashTimer_ <= 0.0f) {
            vy_ = std::min(vy_ + 780.0f * dt, 420.0f);
        }
        MoveResult mr = terrainCol_.moveActor(
            px_, py_, vx_, vy_, 10.0f, 34.0f, dt,
            dropThruTimer_ > 0.0f, dashTimer_ > 0.0f, dynPlatBuf_);
        landed = mr.landed;
        standingDynPlatIdx_ = mr.standingDynPlatIdx;
        if (standingDynPlatIdx_ >= 0) {
            platSys_.notifyPlayerStoodOn(standingDynPlatIdx_);
        }
    } else {
        float prevY = py_;
        vy_ = std::min(vy_ + 780.0f * dt, 420.0f);
        px_ = std::clamp(px_ + vx_ * dt, 24.0f, worldW_ - 24.0f);
        py_ += vy_ * dt;

        if (vy_ >= 0.0f && dropThruTimer_ <= 0.0f) {
            for (const auto& pl : platforms_) {
                if (px_ >= pl.x && px_ <= pl.x + pl.w && prevY <= pl.y + 4.0f && py_ >= pl.y) {
                    py_ = pl.y;
                    vy_ = 0.0f;
                    landed = true;
                    break;
                }
            }
        }
        float gY = groundAt(px_);
        if (!landed && py_ >= gY) {
            py_ = gY;
            vy_ = 0.0f;
            landed = true;
        }
    }

    if (landed && !onGround_) {
        landTimer_ = 0.16f;
        doubleJumpReady_ = true;
        airDashesUsed_ = 0;
        // Plunge attack landing shockwave!
        if (attackIsPlunge_) {
            attackIsPlunge_ = false;
            attackTimer_ = 0.0f;
            spawnVfx(VFX_LAND_SHOCK, px_, py_, facing_, 0.34f);
            spawnParticles(px_, py_ - 4.0f, 0xfffda4af, 14, 95.0f);
            int32_t plungeDmg = static_cast<int32_t>(std::round(st.atk * balance_.plungeMult));
            for (auto& e : entities_) {
                if (!e.alive) continue;
                if (std::fabs(e.x - px_) <= balance_.plungeRadius && std::fabs(e.y - py_) <= 40.0f) {
                    damageEntity(e, plungeDmg, (e.x >= px_) ? 1.0f : -1.0f, false, -1);
                    StatusEffectsSystem::applyEntityStun(e, 0.35f);
                }
            }
            hitStopTimer_ = std::max(hitStopTimer_, 0.065f);
            shakeIntensity_ = 5.0f;
            shakeTimer_ = 0.20f;
        } else {
            spawnParticles(px_, py_, 0xff94a3b8, 4, 35.0f);
        }
    }
    onGround_ = landed;

    // Resolve Hero animation state
    if (hurtAnimTimer_ > 0.0f) heroAnimState_ = HERO_HURT;
    else if (castTimer_ > 0.0f) heroAnimState_ = HERO_CAST;
    else if (attackTimer_ > 0.0f) {
        if (attackIsAir_) heroAnimState_ = HERO_AIR_ATK;
        else heroAnimState_ = (comboStep_ == 1) ? HERO_ATK1 : ((comboStep_ == 2) ? HERO_ATK2 : HERO_ATK3);
    } else if (!onGround_) {
        heroAnimState_ = (vy_ < 0.0f) ? HERO_JUMP : HERO_FALL;
    } else if (landTimer_ > 0.0f) {
        heroAnimState_ = HERO_LAND;
    } else if ((inputMask_ & IN_DOWN) && std::fabs(vx_) < 5.0f) {
        heroAnimState_ = HERO_CROUCH;
    } else if (std::fabs(vx_) > 6.0f) {
        heroAnimState_ = HERO_RUN;
    } else {
        heroAnimState_ = HERO_IDLE;
    }

    // Legacy Classic pose frame
    animTimer_ += dt;
    if (heroAnimState_ == HERO_RUN) poseFrame_ = (static_cast<int32_t>(animTimer_ * 10.0f) % 4) + 1;
    else if (!onGround_) poseFrame_ = 2;
    else poseFrame_ = 0;
    weaponFrame_ = (attackTimer_ > 0.0f) ? 1 : -1;
    if (quests_.isLoaded() && world_.isWorldMode() && heroDeadState_ == 0 && !uiPaused_) {
        if (mapId_ == 112) {
            bool hasAmulet = inventory_.countById("eq_tal_huyet_nguyet_ngoc_boi") > 0 || world_.progress().isChestOpened(8401);
            bool hasBlade = inventory_.countById("eq_wpn_blood_moon_blade") > 0;
            if (hasAmulet) quests_.setFlag("has_item_eq_tal_huyet_nguyet_ngoc_boi", true);
            if (hasBlade) quests_.setFlag("has_item_eq_wpn_blood_moon_blade", true);
        }
        quests_.onPlayerPosition(mapId_, px_, py_, world_.progress());
    }
}

void ExpansionEngine::damageEntity(Entity& e, int32_t rawDmg, float knockDir, bool isSkill, int32_t forcedPopupKind) {
    if (!e.alive) return;
    if (e.type == ENT_BOSS_ANCIENT_GUARDIAN && !isTempleBossGateOpen()) return;
    if (e.type == ENT_BOSS_WOLF_GOD && !wolfGodArenaTriggered_) return;
    if (e.type == ENT_ELITE_VAULT_WARDEN && !isCaveVaultGateOpen()) return;
    CharacterStatsSummary sum = CharacterStatsCalculator::recompute(
        level_, weaponIdx_, baseMaxHp_, baseMaxMp_, balance_, heroStatus_, itemDb_, equipment_);
    CombatStats st = CharacterStatsCalculator::toCombatStats(sum);
    float skillBonusMult = (isSkill && sum.skillDamageBonus > 0.0f) ? (1.0f + sum.skillDamageBonus) : 1.0f;
    bool consumedPd = false;
    DamageResult res = CombatSystem::computePlayerDamage(rawDmg, skillBonusMult, st, heroStatus_, e, balance_,
                                                         nextRand01(), true, consumedPd);
    if (consumedPd) {
        heroStatus_.perfectDodgeBuffTimer = 0.0f;
    }

    int32_t appliedDmg = res.finalDamage;
    if (e.guardTimer > 0.0f || e.state == AI_GUARD) {
        if (e.counterReady && (e.type == ENT_ELITE_MIST_MASK || e.type == ENT_ELITE_TRAITOR_NINJA || e.type == ENT_ELITE_ONI_SAMURAI)) {
            appliedDmg = std::max(1, static_cast<int32_t>(std::round(appliedDmg * 0.45f)));
            e.counterReady = false;
            e.guardTimer = 0.0f;
            e.state = AI_TELEGRAPH;
            e.activeSkillId = (e.type == ENT_ELITE_ONI_SAMURAI) ? MSKILL_ONI_COUNTER
                            : ((e.type == ENT_ELITE_TRAITOR_NINJA) ? MSKILL_TRAITOR_COUNTER : MSKILL_MASK_COUNTER);
            e.stateTimer = getMonsterSkillSpec(e.activeSkillId).windup;
            e.hitApplied = false;
            e.vx = 0.0f;
            int32_t parryVfx = (e.type == ENT_ELITE_ONI_SAMURAI) ? VFX_ONI_PARRY
                             : ((e.type == ENT_ELITE_TRAITOR_NINJA) ? VFX_TRAITOR_PARRY : VFX_MIST_BLINK);
            spawnVfx(parryVfx, e.x, e.y - 18.0f, e.facing, 0.34f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_PARRY_COUNTER, e.type, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        } else {
            appliedDmg = std::max(1, static_cast<int32_t>(std::round(appliedDmg * 0.60f)));
            int32_t guardVfx = (e.type == ENT_MOB_CRYSTAL_GUARD) ? VFX_CRYSTAL_SHIELD
                             : ((e.type == ENT_ELITE_WATER_WARDEN) ? VFX_WATER_ARMOR
                             : ((e.type == ENT_MOB_STONE_SENTINEL) ? VFX_STONE_AWAKEN
                             : ((e.type == ENT_MOB_GUARDIAN_STATUE || e.type == ENT_MOB_STONE_SHELL) ? VFX_STATUE_ARMOR
                             : ((e.type == ENT_MOB_EXILE_MONK) ? VFX_MONK_GUARD
                             : ((e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) ? VFX_BLIZZARD_PARRY
                             : ((e.type == ENT_BOSS_ANCIENT_GUARDIAN) ? VFX_GUARDIAN_PHASE : VFX_EARTH_CRACK))))));
            spawnVfx(guardVfx, e.x, e.y - 18.0f, e.facing, 0.28f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_GUARD_BLOCK, e.type, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
        }
    } else if (e.weakenedTimer > 0.0f &&
               e.type >= ENT_MOB_MIST_WRAITH && e.type <= ENT_ELITE_BLIZZARD_SWORDSMAN) {
        appliedDmg = std::max(1, static_cast<int32_t>(std::round(appliedDmg * 1.25f)));
    }
    res.finalDamage = appliedDmg;
    e.hp = std::max(0, e.hp - res.finalDamage);
    e.hurtTimer = 0.18f;
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    if (res.finalDamage > 0) {
        const int64_t nowMs = static_cast<int64_t>(envTimeSec_ * 1000.0f);
        if (!isSkill) {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SWORD_HIT, weaponIdx_, res.isCrit ? 1 : 0, nowMs, 0);
        } else {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_MOB_HIT, e.type, 0, nowMs, 0);
            if (res.isCrit) {
                ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_CRIT_HIT, weaponIdx_, 1, nowMs, 0);
            }
        }
    }
#endif

    // Combo counter & Rage accumulation (rate-limited for multi-hit skills)
    comboHitCount_++;
    comboCounterTimer_ = balance_.counterFadeSec;
    skills_.addRage(balance_.rageOnHit, isSkill, balance_);

    // Combined lifesteal: equipment (capped <= 12%) + Awakening (5%)
    int32_t totalHeal = (sum.totalLifesteal > 0.0f && res.finalDamage > 0)
        ? std::max(1, static_cast<int32_t>(std::round(res.finalDamage * sum.totalLifesteal)))
        : 0;
    if (totalHeal > 0 && heroDeadState_ == 0 && hp_ < maxHp_) {
        hp_ = std::min(maxHp_, hp_ + totalHeal);
        spawnPopup(px_, py_ - 34.0f, totalHeal, POPUP_HEAL);
        spawnVfx(VFX_LIFESTEAL, e.x, e.y - e.h * 0.5f, (px_ >= e.x ? 1 : -1), 0.42f);
    }
    // Blood Moon Blade passive: Crit restores 2% MaxMP
    if (res.isCrit && heroDeadState_ == 0 && mp_ < maxMp_) {
        const InventoryItem* wpn = equipment_.getSlot(SLOT_WEAPON);
        if (wpn && wpn->itemId == "eq_wpn_blood_moon_blade") {
            int32_t mpGain = std::max(1, static_cast<int32_t>(std::round(maxMp_ * 0.02f)));
            mp_ = std::min(maxMp_, mp_ + mpGain);
        }
    }

    int32_t popKind = (forcedPopupKind >= 0) ? forcedPopupKind
                                             : (res.isCrit ? POPUP_CRIT : POPUP_NORMAL);
    spawnPopup(e.x + (nextRand01() * 12.0f - 6.0f), e.y - e.h - 6.0f, res.finalDamage, popKind);
    spawnParticles(e.x, e.y - e.h * 0.5f, res.isCrit ? 0xfffde047 : 0xfff43f5e, res.isCrit ? 10 : 6, 85.0f);
    spawnVfx(e.hp <= 0 ? VFX_HIT_KILL : (res.isCrit ? VFX_HIT_CRIT : VFX_HIT_NORMAL),
             e.x, e.y - e.h * 0.5f, (knockDir >= 0.0f ? 1 : -1),
             e.hp <= 0 ? 0.26f : (res.isCrit ? 0.22f : 0.16f));

    if (e.hp <= 0) {
        onEntityKilled(e);
    } else if (e.type != ENT_MINI_BOSS_WOLF) {
        e.vx = knockDir * 55.0f;
    }
}

void ExpansionEngine::onEntityKilled(Entity& e) {
    if (!e.alive) return;
    e.alive = false;
    e.state = AI_DEAD;
    e.activeSkillId = MSKILL_NONE;
    e.guardTimer = 0.0f;
    e.counterReady = false;
    e.comboStage = 0;
    e.deathTimer = 0.72f;
    e.respawnTimer = (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN || e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD || e.type == ENT_ELITE_VAULT_WARDEN || e.type == ENT_ELITE_BLIZZARD_SWORDSMAN || e.summoned) ? 0.0f : 18.0f;

    // Strict guard: reward & item loot granted at most once and NEVER for summoned decoys!
    if (!e.rewardGranted && !e.summoned) {
        e.rewardGranted = true;
        killCount_++;
        if (quests_.isLoaded() && world_.isWorldMode()) {
            const char* ek = nullptr;
            if (e.type == ENT_MOB_WOLF) ek = "wolf";
            else if (e.type == ENT_MOB_WISP) ek = "wisp";
            else if (e.type == ENT_MOB_SHADOW_NINJA) ek = "shadow_ninja";
            else if (e.type == ENT_MOB_DEMON_SPIDER) ek = "demon_spider";
            if (ek) quests_.onKill(ek, mapId_, world_.progress());
            if (e.type == ENT_MOB_GUARDIAN_SPIDER) {
                quests_.onDefeat("spider_guardian_cocoon3", mapId_, world_.progress());
            } else if (e.type == ENT_ELITE_WATER_WARDEN) {
                quests_.onDefeat("water_guardian_107", mapId_, world_.progress());
            } else if (e.type == ENT_ELITE_TRAITOR_NINJA) {
                quests_.onDefeat("kurokage_108", mapId_, world_.progress());
            }
        }
#if defined(NS3_UNIFIED_DIFFICULTY_QA) && NS3_UNIFIED_DIFFICULTY_QA == 1
        {
            const bool isBoss = (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN ||
                                 e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD);
            const int32_t xuCat = isBoss ? 3 : 1;
            const int32_t expCat = isBoss ? 2 : 0;
            money_ += static_cast<int32_t>(ns3_diff_scale_reward_c(e.moneyReward, xuCat));
            addExp(static_cast<int32_t>(ns3_diff_scale_reward_c(e.expReward, expCat)));
        }
#else
        money_ += e.moneyReward;
        addExp(e.expReward);
#endif
        skills_.addRage(balance_.rageOnKill, false, balance_);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
        if (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN ||
            e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD) {
            ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BGM_BOSS_END, 1, e.type, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
        }
#endif
        spawnLootOrbs(e.x, e.y - 12.0f, (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN || e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD) ? 12 : 3);

        if (e.type == ENT_BOSS_SPIDER_QUEEN) {
            world_.progress().setSpiderQueenDefeated(true);
            world_.progress().setHasPoisonSeal(true); // Always recorded even if bag is full!
            if (quests_.isLoaded()) {
                quests_.onBossDefeat("spiderQueenDefeated", mapId_, world_.progress());
            }
            if (!world_.progress().isSpiderQueenRewardGranted()) {
                world_.progress().setSpiderQueenRewardGranted(true);
                recentRewards_.clear();
                recentRewardSource_ = "boss_spider_queen";
                const std::pair<std::string, int32_t> sqLoot[] = {
                    {"qst_an_doc", 1},
                    {"eq_rng_doc_nhan", 1},
                    {"mat_blood_stone", 8},
                    {"mat_spider_queen_silk", 3}
                };
                for (const auto& kv : sqLoot) {
                    inventory_.addItem(itemDb_, kv.first, kv.second, 0, false, true);
                    DroppedItem di; di.itemId = kv.first; di.qty = kv.second;
                    recentRewards_.push_back(di);
                }
                syncPotionCountsFromInventory();
            }
        } else if (e.type == ENT_ELITE_VAULT_WARDEN && isCaveVaultGateOpen()) {
            world_.progress().setVaultWardenDefeated(true);
            if (quests_.isLoaded()) {
                quests_.onBossDefeat("vaultWardenDefeated", mapId_, world_.progress());
            }
            spawnVfx(VFX_WARDEN_RING, e.x, e.y - 22.0f, e.facing, 1.25f);
            spawnParticles(e.x, e.y - 22.0f, 0xffef4444, 24, 110.0f);
            lastNoticeText_ = "Đã hạ Hộ Vệ Kho Huyết Nguyệt! Phong ấn Rương Huyết Nguyệt đã giải trừ!";
            hitStopTimer_ = 0.08f; shakeIntensity_ = 5.5f; shakeTimer_ = 0.25f;
        } else if (e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
            world_.progress().setBlizzardSwordsmanDefeated(true);
            if (quests_.isLoaded()) {
                quests_.onBossDefeat("blizzardSwordsmanDefeated", mapId_, world_.progress());
            }
            spawnVfx(VFX_BLIZZARD_GALE, e.x, e.y - 24.0f, e.facing, 1.10f);
            spawnParticles(e.x, e.y - 24.0f, 0xffbae6fd, 24, 110.0f);
            lastNoticeText_ = "Đã hạ Kiếm Sĩ Tuyết Phong! Bạn có thể mở khóa Tời Cáp đường tắt tại Am Đá!";
            hitStopTimer_ = 0.08f; shakeIntensity_ = 5.0f; shakeTimer_ = 0.24f;
        } else if (e.type == ENT_BOSS_WOLF_GOD) {
            wolfGodArenaTriggered_ = false;
            world_.progress().setWolfGodDefeated(true);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            ns3_audio40k2_push_reward_c("postgame_dawn_wolf_god", ns3::audio40k2::EVT_BGM_POSTGAME_DAWN, mapId_, static_cast<int64_t>(envTimeSec_ * 1000.0f));
#endif
            if (quests_.isLoaded()) {
                quests_.onBossDefeat("wolfGodDefeated", mapId_, world_.progress());
            }
            bool granted = tryGrantWolfGodReward();
            if (!granted && !world_.progress().isWolfGodRewardGranted()) {
                lastNoticeText_ = "Đã hạ Sói Thần! Túi đầy — hãy dọn 1 ô trống để tự động nhận Nanh Sói Thần!";
            }
        } else if (e.type == ENT_BOSS_ANCIENT_GUARDIAN && isTempleBossGateOpen()) {
            ancientGuardianArenaTriggered_ = false;
            world_.progress().setAncientGuardianDefeated(true);
            world_.progress().setHasBloodSeal(true);
            if (quests_.isLoaded()) {
                quests_.onBossDefeat("ancientGuardianDefeated", mapId_, world_.progress());
            }
            world_.progress().setHasBloodSeal(true); // Always recorded even if bag is full!
            if (!world_.progress().isAncientGuardianRewardGranted()) {
                world_.progress().setAncientGuardianRewardGranted(true);
                recentRewards_.clear();
                recentRewardSource_ = "boss_ancient_guardian";
                const std::pair<std::string, int32_t> agLoot[] = {
                    {"qst_an_huyet", 1},
                    {"mat_temple_seal_jade", 4},
                    {"mat_blood_stone", 10}
                };
                for (const auto& kv : agLoot) {
                    inventory_.addItem(itemDb_, kv.first, kv.second, 0, false, true);
                    DroppedItem di; di.itemId = kv.first; di.qty = kv.second;
                    recentRewards_.push_back(di);
                }
                syncPotionCountsFromInventory();
            }
        } else {
            bool isFirstBoss = (e.type == ENT_MINI_BOSS_WOLF && !bossFirstKillLootGranted_);
            auto drops = loot_.rollMonsterLoot(e.type, e.summoned, isFirstBoss, [this]() { return nextRand01(); });
            if (isFirstBoss) {
                bossFirstKillLootGranted_ = true;
            }
            if (!drops.empty()) {
                if (e.type == ENT_MINI_BOSS_WOLF) {
                    recentRewards_.clear();
                    recentRewardSource_ = "boss_blood_wolf";
                } else if (recentRewardSource_ != "chest_8001" && recentRewardSource_ != "boss_blood_wolf" && recentRewardSource_ != "boss_spider_queen") {
                    recentRewardSource_ = "monster";
                }
                for (const auto& d : drops) {
                    inventory_.addItem(itemDb_, d.itemId, d.qty, 0, false, true);
                    recentRewards_.push_back(d);
                }
                syncPotionCountsFromInventory();
            }
        }
    }

    if (e.type == ENT_MINI_BOSS_WOLF) {
        bossDefeated_ = true;
        dangerZones_.clear();
        spawnVfx(VFX_BOSS_DEATH, e.x, e.y, e.facing, 2.20f);
        pendingEvent_ = EV_BOSS_DEFEATED;
        hitStopTimer_ = 0.10f;
        shakeIntensity_ = 7.5f;
        shakeTimer_ = 0.35f;
    } else if (e.type == ENT_BOSS_SPIDER_QUEEN) {
        dangerZones_.clear();
        vfxList_.erase(std::remove_if(vfxList_.begin(), vfxList_.end(),
                                      [](const CombatVfx& v) { return v.kind == VFX_QUEEN_DROP_WARN; }),
                       vfxList_.end());
        spawnVfx(VFX_QUEEN_DEATH, e.x, e.y - 24.0f, e.facing, 2.20f);
        spawnParticles(e.x, e.y - 24.0f, 0xffc084fc, 28, 120.0f);
        syncMechanismSolids();
        lastNoticeText_ = "Đã hạ Jorōgumo – Nữ Vương Tơ Độc! Nhận Ấn Độc & mở lối tắt về Hang Nhện Quỷ!";
        pendingEvent_ = EV_BOSS_DEFEATED;
        hitStopTimer_ = 0.11f;
        shakeIntensity_ = 8.0f;
        shakeTimer_ = 0.38f;
    } else if (e.type == ENT_BOSS_WOLF_GOD) {
        wolfGodArenaTriggered_ = false;
        projectiles_.clear();
        dangerZones_.clear();
        vfxList_.clear();
        ultDarkenTimer_ = 0.0f;
        e.deathTimer = 1.85f;
        spawnVfx(VFX_WOLF_GOD_ECLIPSE, e.x, e.y - 36.0f, e.facing, 1.40f);
        spawnParticles(e.x, e.y - 36.0f, 0xffef4444, 38, 150.0f);
        if (world_.progress().isWolfGodRewardGranted()) {
            lastNoticeText_ = "Đã hạ Sói Thần! Xích phong ấn rơi xuống — nhận Nanh Sói Thần và mở đường về vĩnh viễn!";
        }
        pendingEvent_ = EV_BOSS_DEFEATED;
        hitStopTimer_ = 0.12f;
        shakeIntensity_ = 8.5f;
        shakeTimer_ = 0.45f;
    } else if (e.type == ENT_BOSS_ANCIENT_GUARDIAN) {
        ancientGuardianArenaTriggered_ = false;
        dangerZones_.clear();
        e.deathTimer = 1.65f;
        spawnVfx(VFX_GUARDIAN_PHASE, e.x, e.y - 30.0f, e.facing, 2.35f);
        spawnParticles(e.x, e.y - 30.0f, 0xffef4444, 34, 140.0f);
        syncMechanismSolids();
        lastNoticeText_ = "Đã hạ Hộ Vệ Cổ Đại! Nhận Ấn Huyết và giải phong ấn Đền Phong Ấn!";
        pendingEvent_ = EV_BOSS_DEFEATED;
        hitStopTimer_ = 0.12f;
        shakeIntensity_ = 8.5f;
        shakeTimer_ = 0.42f;
    } else if (e.type == ENT_MOB_WOLF) {
        spawnVfx(VFX_WOLF_DEATH, e.x, e.y - 14.0f, e.facing, 0.45f);
    } else if (e.type == ENT_MOB_WISP) {
        spawnVfx(VFX_WISP_DEATH, e.x, e.y - 16.0f, e.facing, 0.48f);
    } else if (e.type == ENT_MOB_SHADOW_NINJA) {
        spawnVfx(VFX_NINJA_SMOKE, e.x, e.y - 16.0f, e.facing, 0.44f);
    } else if (e.type == ENT_MOB_DEMON_SPIDER || e.type == ENT_MOB_SPIDERLING ||
               e.type == ENT_MOB_VENOM_SPIDER || e.type == ENT_MOB_GUARDIAN_SPIDER) {
        spawnVfx(VFX_SPIDER_DEATH, e.x, e.y - 12.0f, e.facing, 0.45f);
        if (e.type == ENT_MOB_GUARDIAN_SPIDER && mapId_ == 104) {
            world_.progress().solvedMechanismsMutable().insert("guardian_spider_104_defeated");
            lastNoticeText_ = "Đã hạ Nhện Hộ Vệ! Kết giới bảo vệ Kén Phong Ấn Vực Sâu đã tan biến!";
        }
    } else if (e.type == ENT_MOB_MIST_WRAITH || e.type == ENT_MOB_MIST_FOX ||
               e.type == ENT_MOB_MOSS_GOLEM || e.type == ENT_ELITE_MIST_MASK) {
        spawnVfx(e.type == ENT_ELITE_MIST_MASK ? VFX_MIST_BLINK : VFX_WISP_DEATH, e.x, e.y - 16.0f, e.facing, 0.50f);
        spawnParticles(e.x, e.y - 16.0f, 0xffbae6fd, e.type == ENT_ELITE_MIST_MASK ? 22 : 12, 85.0f);
        if (e.type == ENT_ELITE_MIST_MASK) {
            inventory_.addItem(itemDb_, "mat_mist_crystal", 2);
            lastNoticeText_ = "Đã hạ tinh anh Quỷ Diện Sương! Thu được 2 Tinh Thạch Sương.";
        } else if (nextRand01() < 0.45f) {
            inventory_.addItem(itemDb_, "mat_mist_crystal", 1);
        }
    } else if (e.type == ENT_MOB_WATER_SPIRIT || e.type == ENT_MOB_SPIRIT_FISH ||
               e.type == ENT_MOB_CRYSTAL_GUARD || e.type == ENT_ELITE_WATER_WARDEN) {
        spawnVfx(e.type == ENT_MOB_CRYSTAL_GUARD ? VFX_CRYSTAL_BEAM : VFX_WATER_SPLASH, e.x, e.y - 16.0f, e.facing, 0.50f);
        spawnParticles(e.x, e.y - 16.0f, 0xff67e8f9, e.type == ENT_ELITE_WATER_WARDEN ? 24 : 12, 85.0f);
        if (e.type == ENT_ELITE_WATER_WARDEN) {
            inventory_.addItem(itemDb_, "mat_water_spirit_essence", 2);
            inventory_.addItem(itemDb_, "mat_spirit_crystal_shard", 1);
            lastNoticeText_ = "Đã hạ tinh anh Thủy Vệ Cổ! Thu được Tinh Chất Thủy Linh & Mảnh Pha Lê.";
        } else if (e.type == ENT_MOB_CRYSTAL_GUARD) {
            if (nextRand01() < 0.55f) inventory_.addItem(itemDb_, "mat_spirit_crystal_shard", 1);
        } else if (nextRand01() < 0.45f) {
            inventory_.addItem(itemDb_, "mat_water_spirit_essence", 1);
        }
    } else if (e.type >= ENT_MOB_EXILE_NINJA && e.type <= ENT_ELITE_TRAITOR_NINJA) {
        int32_t dvfx = (e.type == ENT_MOB_STONE_SENTINEL) ? VFX_STONE_STOMP
                     : ((e.type == ENT_MOB_CLOCKWORK_PUPPET) ? VFX_PUPPET_STEAM
                     : ((e.type == ENT_ELITE_TRAITOR_NINJA) ? VFX_TRAITOR_CLONE : VFX_NINJA_SMOKE));
        spawnVfx(dvfx, e.x, e.y - 18.0f, e.facing, 0.55f);
        spawnParticles(e.x, e.y - 16.0f, e.type == ENT_ELITE_TRAITOR_NINJA ? 0xffef4444 : 0xffcbd5e1,
                       e.type == ENT_ELITE_TRAITOR_NINJA ? 26 : 12, 85.0f);
        if (e.type == ENT_ELITE_TRAITOR_NINJA && !e.summoned) {
            for (auto& other : entities_) {
                if (other.alive && other.type == ENT_ELITE_TRAITOR_NINJA && other.summoned) {
                    other.alive = false;
                    other.hp = 0;
                    other.state = AI_DEAD;
                    other.deathTimer = 0.25f;
                    other.rewardGranted = true;
                    spawnVfx(VFX_TRAITOR_CLONE, other.x, other.y - 18.0f, other.facing, 0.35f);
                }
            }
            world_.progress().solvedMechanismsMutable().insert("elite_traitor_ninja_108_defeated");
            lastNoticeText_ = "Đã hạ Tinh anh Ninja Phản Bội! Đại Sảnh Tàn Tích đã an toàn.";
        }
    }
}

void ExpansionEngine::damagePlayer(int32_t rawDmg, float knockDir, float slowSec, float stunSec) {
    if (heroDeadState_ != 0 || heroStatus_.isInvulnerable()) return;
    CombatStats st = currentHeroStats();
    DamageResult res = CombatSystem::computeEnemyDamage(rawDmg, 1.0f, st, balance_, nextRand01());
    if (res.dodged) {
        spawnPopup(px_, py_ - 34.0f, 0, POPUP_MP_RESTORE);
        return;
    }

    hp_ = std::max(0, hp_ - res.finalDamage);
    heroStatus_.hurtInvulnTimer = 0.48f;
    hurtAnimTimer_ = 0.22f;
    if (slowSec > 0.0f) StatusEffectsSystem::applyHeroSlow(heroStatus_, slowSec);
    if (stunSec > 0.0f) StatusEffectsSystem::applyHeroStun(heroStatus_, stunSec);
    skills_.addRage(balance_.rageOnTakeDmg, false, balance_);

    vx_ = knockDir * 75.0f;
    spawnPopup(px_, py_ - 32.0f, res.finalDamage, POPUP_PLAYER_TAKEN);
    spawnParticles(px_, py_ - 16.0f, 0xffef4444, 8, 70.0f);
    shakeIntensity_ = std::max(shakeIntensity_, 3.5f);
    shakeTimer_ = std::max(shakeTimer_, 0.15f);

    if (hp_ <= 0) {
        // Trigger full Death animation (Section XII)
        heroDeadState_ = 1;
        deathAnimTimer_ = balance_.deathAnimSec;
        heroAnimState_ = HERO_DEATH;
        attackTimer_ = 0.0f;
        dashTimer_ = 0.0f;
        castTimer_ = 0.0f;
        heroStatus_.resetAll();
        skills_.clones.clear();
        clearInputs();
    }
}

int32_t ExpansionEngine::countSummonedWolves() const {
    int32_t cnt = 0;
    for (const auto& e : entities_) {
        if (e.alive && e.summoned) cnt++;
    }
    return cnt;
}

void ExpansionEngine::updateEntities(float dt) {
    std::vector<Entity> pendingSummons;
    const bool playerDead = (heroDeadState_ != 0);

    for (auto& e : entities_) {
        if (!e.alive) {
            if (e.deathTimer > 0.0f) e.deathTimer = std::max(0.0f, e.deathTimer - dt);
            if (!e.summoned && e.type != ENT_MINI_BOSS_WOLF && e.respawnTimer > 0.0f) {
                e.respawnTimer -= dt;
                if (e.respawnTimer <= 0.0f) {
                    e.alive = true;
                    e.rewardGranted = false;
                    e.hp = e.maxHp;
                    e.x = e.homeX;
                    e.y = e.homeY;
                    e.state = AI_IDLE;
                    e.stunTimer = e.burnTimer = e.slowTimer = e.weakenedTimer = 0.0f;
                    e.activeSkillId = MSKILL_NONE;
                    e.guardTimer = 0.0f;
                    e.counterReady = false;
                    e.comboStage = 0;
                    for (int k = 0; k < 4; ++k) e.skillCd[k] = 0.0f;
                }
            }
            continue;
        }

        // Entity status effects (Burn DoT, Stun, Slow, Weakened)
        int32_t burnTick = StatusEffectsSystem::updateEntityStatuses(e, dt);
        if (burnTick > 0) {
            e.hp = std::max(0, e.hp - burnTick);
            spawnPopup(e.x, e.y - e.h - 4.0f, burnTick, POPUP_BURN);
            spawnParticles(e.x, e.y - 12.0f, 0xffff7a24, 4, 40.0f);
            if (e.hp <= 0) {
                onEntityKilled(e);
                continue;
            }
        }
        if (e.hurtTimer > 0.0f) e.hurtTimer = std::max(0.0f, e.hurtTimer - dt);
        if (e.stunTimer > 0.0f) {
            e.vx = 0.0f;
            e.state = AI_HURT;
            continue;
        }

        // Mini Boss AI delegated to BossAI module
        if (e.type == ENT_MINI_BOSS_WOLF) {
            BossCallbacks bcb = {
                [this](int32_t dmg, float kDir, float stunS) { damagePlayer(dmg, kDir, 0.0f, stunS); },
                [this](const Projectile& p) { projectiles_.push_back(p); },
                [this](const DangerZone& dz) {
                    dangerZones_.push_back(dz);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_DANGER_WARN, dz.isUlt ? 1 : 0, mapId_, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
                },
                [this](float x, float y, int32_t col, int32_t cnt, float spd) { spawnParticles(x, y, col, cnt, spd); },
                [this](int32_t kind, float x, float y, int32_t fac, float dur) { spawnVfx(kind, x, y, fac, dur); },
                [this](float hs, float sh) {
                    if (hs > hitStopTimer_) hitStopTimer_ = hs;
                    if (sh > shakeIntensity_ || shakeTimer_ <= 0.0f) { shakeIntensity_ = sh; shakeTimer_ = 0.25f; }
                },
                [this, &pendingSummons](float sx, bool isShadow) {
                    Entity w;
                    w.id = 9500 + static_cast<int32_t>(entities_.size() + pendingSummons.size());
                    w.type = ENT_MOB_WOLF;
                    w.x = w.homeX = sx;
                    w.y = w.homeY = groundAt(sx);
                    w.w = 24.0f;
                    w.h = 22.0f;
                    w.summoned = true;
                    w.expReward = isShadow ? 25 : 20;
                    w.moneyReward = 15;
                    HeroStatusState neutral;
                    CombatStats bs = CombatSystem::computeHeroStats(level_, weaponIdx_, balance_, neutral);
                    CombatSystem::scaleEntityForHero(w, maxHp_, bs, balance_);
                    pendingSummons.push_back(w);
                },
                [this, &pendingSummons]() { return countSummonedWolves() + static_cast<int32_t>(pendingSummons.size()); },
                [this](float x) { return groundAt(x); }
            };
            BossAI::updateBloodWolfBoss(e, dt, px_, py_, playerDead, balance_, bossPhase_, bcb);
            continue;
        }

        if (e.type == ENT_BOSS_SPIDER_QUEEN) {
            if (playerDead) {
                e.vx = 0.0f;
                continue;
            }
            SpiderQueenArenaConfig cfg;
            SpiderQueenOutput out = SpiderQueenAI::update(
                e, dt, px_, py_, cfg,
                countActiveSpiderlings() + static_cast<int32_t>(pendingSummons.size()),
                spiderQueenArenaTriggered_);
            bossPhase_ = e.phase;
            if (out.enteredPhase == 2) {
                lastNoticeText_ = "Jorōgumo bước vào Phase 2 – Tơ Độc Trỗi Dậy!";
                shakeIntensity_ = 6.5f; shakeTimer_ = 0.35f;
            } else if (out.enteredPhase == 3) {
                lastNoticeText_ = "Jorōgumo bước vào Phase 3 – Vạn Tơ Sát Trận!";
                shakeIntensity_ = 8.0f; shakeTimer_ = 0.45f;
            }
            if (out.hitPlayer && out.playerDmg > 0) {
                int32_t adj = (hasEquippedPoisonRing() && out.playerSlowSec > 0.0f)
                    ? std::max(1, static_cast<int32_t>(std::round(out.playerDmg * 0.60f)))
                    : out.playerDmg;
                damagePlayer(adj, out.playerKnockDir, out.playerSlowSec, 0.0f);
            }
            if (out.spawnSummon) {
                Entity s;
                s.id = static_cast<int32_t>(entities_.size()) + 2001 + static_cast<int32_t>(pendingSummons.size());
                s.type = ENT_MOB_SPIDERLING;
                s.x = out.summonX; s.y = out.summonY; s.homeX = out.summonX;
                s.w = 24.0f; s.h = 20.0f;
                s.summoned = true; s.alive = true;
                CombatStats bs = currentHeroStats();
                CombatSystem::scaleEntityForHero(s, maxHp_, bs, balance_);
                s.maxHp = std::max(45, s.maxHp / 2);
                s.hp = s.maxHp;
                pendingSummons.push_back(s);
            }
            if (out.shatterSidePlatforms) {
                platSys_.triggerShatterCollapsing();
            }
            for (const auto& p : out.newProjectiles) projectiles_.push_back(p);
            for (const auto& dz : out.newDangerZones) dangerZones_.push_back(dz);
            for (const auto& v : out.newVfx) vfxList_.push_back(v);
            continue;
        }

        if (e.type == ENT_BOSS_WOLF_GOD) {
            if (world_.progress().isWolfGodDefeated()) {
                e.alive = false;
                wolfGodArenaTriggered_ = false;
                continue;
            }
            WolfGodArenaConfig wcfg;
            bool wasTriggered = wolfGodArenaTriggered_;
            WolfGodOutput wout = WolfGodAI::update(
                e, dt, px_, py_, playerDead, wcfg, wolfGodArenaTriggered_);
            bossPhase_ = e.phase;
            if (!wasTriggered && wolfGodArenaTriggered_) {
                lastNoticeText_ = "Sói Thần thức tỉnh tại Huyết Đàn! Cổng đấu trường đã khóa!";
                shakeIntensity_ = 6.5f; shakeTimer_ = 0.35f;
            }
            if (wout.clearOldCombat) {
                projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
                    [](const Projectile& pr) { return !pr.fromPlayer; }), projectiles_.end());
                dangerZones_.clear();
            }
            if (wout.enteredPhase == 2) {
                lastNoticeText_ = "Sói Thần giật đứt xiềng xích — bước vào Pha 2: Đứt Xích!";
                shakeIntensity_ = 7.5f; shakeTimer_ = 0.40f;
            } else if (wout.enteredPhase == 3) {
                lastNoticeText_ = "Sói Thần giải phóng Nguyệt Thực — bước vào Pha 3: Nguyệt Thực!";
                shakeIntensity_ = 8.5f; shakeTimer_ = 0.45f;
            }
            if (wout.pillarCracked) {
                wolfGodPillarCracked_ = true;
                lastNoticeText_ = "Sói Thần lao trúng trụ đá — lộ sơ hở Suy Yếu!";
                shakeIntensity_ = 7.0f; shakeTimer_ = 0.32f;
            }
            if (wout.eclipseDimSec > 0.0f) {
                ultDarkenTimer_ = std::max(ultDarkenTimer_, std::min(wout.eclipseDimSec, 0.85f));
            }
            if (wout.hitPlayer && wout.playerDmg > 0) {
                damagePlayer(wout.playerDmg, wout.playerKnockDir, wout.playerSlowSec, 0.0f);
            }
            for (const auto& p : wout.newProjectiles) projectiles_.push_back(p);
            for (const auto& dz : wout.newDangerZones) {
                dangerZones_.push_back(dz);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BOSS_DANGER_WARN, dz.isUlt ? 1 : 0, mapId_, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
#endif
            }
            for (const auto& v : wout.newVfx) vfxList_.push_back(v);
            continue;
        }

        if (e.type == ENT_BOSS_ANCIENT_GUARDIAN) {
            if (!isTempleBossGateOpen()) {
                ancientGuardianArenaTriggered_ = false;
                e.state = AI_IDLE;
                e.activeSkillId = MSKILL_NONE;
                e.vx = 0.0f;
                continue;
            }
            if (playerDead) {
                e.vx = 0.0f;
                continue;
            }
            SpiderQueenArenaConfig cfg;
            cfg.minX = 6290.0f;
            cfg.maxX = 7680.0f;
            cfg.floorY = 1120.0f;
            cfg.triggerX = 6380.0f;
            bool wasTriggered = ancientGuardianArenaTriggered_;
            SpiderQueenOutput out = AncientGuardianAI::update(
                e, dt, px_, py_, cfg, ancientGuardianArenaTriggered_);
            bossPhase_ = e.phase;
            if (!wasTriggered && ancientGuardianArenaTriggered_) {
                lastNoticeText_ = "Hộ Vệ Cổ Đại thức tỉnh! Giao chiến bắt đầu!";
                shakeIntensity_ = 6.0f; shakeTimer_ = 0.32f;
            }
            if (out.enteredPhase == 2) {
                lastNoticeText_ = "Hộ Vệ Cổ Đại bước vào Phase 2 – Cổ Ấn Bội Tăng!";
                shakeIntensity_ = 7.0f; shakeTimer_ = 0.38f;
            } else if (out.enteredPhase == 3) {
                lastNoticeText_ = "Hộ Vệ Cổ Đại bước vào Phase 3 – Huyết Nguyệt Phong Ấn!";
                shakeIntensity_ = 8.5f; shakeTimer_ = 0.45f;
            }
            if (out.hitPlayer && out.playerDmg > 0) {
                damagePlayer(out.playerDmg, out.playerKnockDir, out.playerSlowSec, 0.0f);
            }
            for (const auto& p : out.newProjectiles) projectiles_.push_back(p);
            for (const auto& dz : out.newDangerZones) dangerZones_.push_back(dz);
            for (const auto& v : out.newVfx) vfxList_.push_back(v);
            continue;
        }

        // Standard & Elite mob AI
        const bool isFlyingMob = (e.type == ENT_MOB_WISP || e.type == ENT_MOB_MIST_WRAITH ||
                                  e.type == ENT_MOB_WATER_SPIRIT || e.type == ENT_MOB_SPIRIT_FISH ||
                                  e.type == ENT_MOB_BLOOD_HAWK);
        auto stepMobPosition = [&](float moveVx) {
            float totalDx = moveVx * dt;
            int subSteps = std::max(1, static_cast<int>(std::ceil(std::fabs(totalDx) / 5.5f)));
            float stepDx = totalDx / static_cast<float>(subSteps);
            float probeDir = (moveVx >= 0.0f) ? 1.0f : -1.0f;
            for (int si = 0; si < subSteps; ++si) {
                float nextX = std::clamp(e.x + stepDx, 36.0f, worldW_ - 36.0f);
                if (!multiLayer_) {
                    e.x = nextX;
                    if (!isFlyingMob) e.y = groundAt(e.x);
                    continue;
                }
                // Multi-layer safe movement: prevent wall clipping and prevent falling off ledges
                if (terrainCol_.hitsSolidPoint(nextX + probeDir * (e.w * 0.45f), e.y - 14.0f)) {
                    e.vx = 0.0f;
                    return;
                }
                if (isFlyingMob) {
                    e.x = nextX;
                    float targetY = e.homeY + std::sin(envTimeSec_ * 2.6f + e.id) * 10.0f;
                    if (!terrainCol_.hitsSolidPoint(e.x, targetY - 12.0f)) e.y = targetY;
                    continue;
                }
                float suppY = e.y;
                float edgeSuppY = e.y;
                float footMargin = std::max(8.0f, e.w * 0.35f);
                if (terrainCol_.findStaticSupportAt(nextX, e.y, e.w * 0.35f, e.h, 18.0f, 36.0f, suppY) &&
                    terrainCol_.findStaticSupportAt(nextX + probeDir * footMargin, e.y, e.w * 0.35f, e.h, 18.0f, 36.0f, edgeSuppY) &&
                    std::fabs(edgeSuppY - suppY) <= 18.0f) {
                    e.x = nextX;
                    e.y = suppY;
                } else {
                    e.vx = 0.0f;
                    return;
                }
            }
        };

        if (playerDead) {
            e.vx = 0.0f;
            e.state = AI_IDLE;
            e.activeSkillId = MSKILL_NONE;
            e.guardTimer = 0.0f;
            e.counterReady = false;
            continue;
        }
        if (multiLayer_) {
            float vDist = std::fabs(py_ - e.y);
            if (vDist > 140.0f || !terrainCol_.hasLineOfSight(e.x, e.y - 16.0f, px_, py_ - 16.0f)) {
                e.vx = 0.0f;
                e.activeSkillId = MSKILL_NONE;
                e.guardTimer = 0.0f;
                e.counterReady = false;
                if (e.state != AI_WEAKENED) e.state = AI_IDLE;
                continue;
            }
        }

        if (e.attackCd > 0.0f) e.attackCd = std::max(0.0f, e.attackCd - dt);
        if (e.dodgeCd > 0.0f) e.dodgeCd = std::max(0.0f, e.dodgeCd - dt);
        for (int k = 0; k < 4; ++k) {
            if (e.skillCd[k] > 0.0f) e.skillCd[k] = std::max(0.0f, e.skillCd[k] - dt);
        }
        if (e.weakenedTimer > 0.0f) {
            e.weakenedTimer = std::max(0.0f, e.weakenedTimer - dt);
            e.state = AI_WEAKENED;
            e.activeSkillId = MSKILL_NONE;
            e.guardTimer = 0.0f;
            e.counterReady = false;
            e.vx = 0.0f;
            if (e.weakenedTimer <= 0.0f) e.state = AI_IDLE;
            continue;
        }
        if (e.state == AI_TRANSFORM) {
            e.vx = 0.0f;
            e.stateTimer -= dt;
            if (e.stateTimer <= 0.0f) {
                e.state = AI_IDLE;
                e.attackCd = 0.35f;
            }
            continue;
        }
        if (e.guardTimer > 0.0f || e.state == AI_GUARD) {
            e.guardTimer = std::max(0.0f, e.guardTimer - dt);
            e.state = AI_GUARD;
            e.vx = 0.0f;
            if (e.guardTimer <= 0.0f) {
                e.counterReady = false;
                e.activeSkillId = MSKILL_NONE;
                e.state = AI_IDLE;
                e.attackCd = 0.45f;
            }
            continue;
        }

        float dx = px_ - e.x;
        float adx = std::fabs(dx);
        float ady = std::fabs(py_ - e.y);
        bool isLungeSkill = (e.activeSkillId == MSKILL_EXILE_THRUST ||
                             e.activeSkillId == MSKILL_PUPPET_CHARGE ||
                             e.activeSkillId == MSKILL_TRAITOR_LANCE ||
                             e.activeSkillId == MSKILL_FOX_DASH_STRIKE ||
                             e.activeSkillId == MSKILL_STATUE_CHARGE ||
                             e.activeSkillId == MSKILL_PUPPET_WHIRL_SLASH ||
                             e.activeSkillId == MSKILL_ONI_IAI_DRAW ||
                             e.activeSkillId == MSKILL_ONI_PIERCE_HEART ||
                             e.activeSkillId == MSKILL_BAT_DIVE ||
                             e.activeSkillId == MSKILL_SHELL_RAM ||
                             e.activeSkillId == MSKILL_WARDEN_LUNGE ||
                             e.activeSkillId == MSKILL_HAWK_DIVE ||
                             e.activeSkillId == MSKILL_HAWK_SWOOP ||
                             e.activeSkillId == MSKILL_MWOLF_POUNCE ||
                             e.activeSkillId == MSKILL_BLIZZARD_IAI);
        bool lockFacing = (e.state == AI_ATTACK) ||
                          (e.state == AI_DODGE) ||
                          (e.state == AI_TELEGRAPH && isLungeSkill);
        if (!lockFacing) {
            e.facing = (dx >= 0.0f) ? 1 : -1;
        }

        if (e.state == AI_TELEGRAPH) {
            e.stateTimer -= dt;
            e.vx = 0.0f;
            if (e.stateTimer <= 0.0f) {
                MonsterSkillSpec sp = getMonsterSkillSpec(e.activeSkillId);
                e.state = AI_ATTACK;
                e.stateTimer = (e.activeSkillId != MSKILL_NONE) ? sp.active
                             : ((e.type == ENT_ELITE_MIST_MASK || e.type == ENT_ELITE_WATER_WARDEN) ? 0.42f : 0.34f);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
                if (e.type == ENT_ELITE_MIST_MASK || e.type == ENT_ELITE_WATER_WARDEN || e.type == ENT_ELITE_TRAITOR_NINJA ||
                    e.type == ENT_ELITE_ONI_SAMURAI || e.type == ENT_ELITE_VAULT_WARDEN || e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
                    ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_ELITE_ATTACK, e.type, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
                }
#endif
                e.hitApplied = false;
                if (e.activeSkillId == MSKILL_WRAITH_DASH) {
                    e.vx = e.facing * 195.0f;
                    spawnVfx(VFX_MIST_BLINK, e.x, e.y - 16.0f, e.facing, 0.32f);
                } else if (e.activeSkillId == MSKILL_FOX_POUNCE) {
                    e.vx = e.facing * 175.0f;
                } else if (e.activeSkillId == MSKILL_FISH_LEAP || e.activeSkillId == MSKILL_FISH_DIVE) {
                    e.vx = e.facing * (e.activeSkillId == MSKILL_FISH_DIVE ? 150.0f : 138.0f);
                } else if (e.activeSkillId == MSKILL_MASK_BLINK && adx > 58.0f) {
                    float blinkX = std::clamp(px_ - e.facing * 42.0f, 44.0f, worldW_ - 44.0f);
                    float suppY = e.y;
                    if (!multiLayer_ || terrainCol_.findStaticSupportAt(blinkX, e.y, e.w * 0.35f, e.h, 24.0f, 36.0f, suppY)) {
                        spawnVfx(VFX_MIST_BLINK, e.x, e.y - 18.0f, e.facing, 0.34f);
                        e.x = blinkX;
                        if (multiLayer_) e.y = suppY;
                        spawnVfx(VFX_MIST_BLINK, e.x, e.y - 18.0f, e.facing, 0.34f);
                    }
                } else if (e.activeSkillId == MSKILL_EXILE_THRUST) {
                    e.vx = e.facing * 310.0f;
                    spawnVfx(VFX_NINJA_SMOKE, e.x - e.facing * 10.0f, e.y - 16.0f, e.facing, 0.28f);
                } else if (e.activeSkillId == MSKILL_PUPPET_CHARGE) {
                    e.vx = e.facing * 320.0f;
                    spawnVfx(VFX_PUPPET_SPIN, e.x, e.y - 18.0f, e.facing, 0.36f);
                } else if (e.activeSkillId == MSKILL_TRAITOR_LANCE) {
                    e.vx = e.facing * 410.0f;
                    spawnVfx(VFX_TRAITOR_LANCE, e.x + e.facing * 18.0f, e.y - 18.0f, e.facing, 0.42f);
                } else if (e.activeSkillId == MSKILL_TRAITOR_COUNTER) {
                    e.vx = e.facing * 145.0f;
                } else if (e.activeSkillId == MSKILL_TRAITOR_DUAL && !e.summoned) {
                    e.comboStage = 1;
                    e.phase = 1; // Starts 3-hit chain: 1=dual_slash_1 -> 2=dual_slash_2 -> 3=dual_slash_3 (9 reserved for clone)
                } else if (e.activeSkillId == MSKILL_FOX_DASH_STRIKE) {
                    e.vx = e.facing * 320.0f;
                    spawnVfx(VFX_FOX_CLAW, e.x + e.facing * 16.0f, e.y - 16.0f, e.facing, 0.32f);
                } else if (e.activeSkillId == MSKILL_STATUE_CHARGE) {
                    e.vx = e.facing * 290.0f;
                    spawnVfx(VFX_STATUE_HAMMER, e.x + e.facing * 18.0f, e.y - 20.0f, e.facing, 0.38f);
                } else if (e.activeSkillId == MSKILL_PUPPET_WHIRL_SLASH) {
                    e.vx = e.facing * 260.0f;
                    spawnVfx(VFX_PUPPET_WHIRL_SLASH, e.x, e.y - 24.0f, e.facing, 0.36f);
                } else if (e.activeSkillId == MSKILL_ONI_IAI_DRAW) {
                    e.vx = e.facing * 395.0f;
                    spawnVfx(VFX_ONI_IAI, e.x + e.facing * 22.0f, e.y - 34.0f, e.facing, 0.34f);
                } else if (e.activeSkillId == MSKILL_ONI_PIERCE_HEART) {
                    e.vx = e.facing * 430.0f;
                    spawnVfx(VFX_ONI_IAI, e.x + e.facing * 24.0f, e.y - 34.0f, e.facing, 0.38f);
                } else if (e.activeSkillId == MSKILL_ONI_TRIPLE_SLASH) {
                    e.comboStage = 1;
                    e.phase = 1;
                    e.vx = e.facing * 125.0f;
                } else if (e.activeSkillId == MSKILL_ONI_COUNTER) {
                    e.vx = e.facing * 165.0f;
                } else if (e.activeSkillId == MSKILL_BAT_DIVE) {
                    e.vx = e.facing * 270.0f;
                } else if (e.activeSkillId == MSKILL_SHELL_RAM) {
                    e.vx = e.facing * 310.0f;
                } else if (e.activeSkillId == MSKILL_WARDEN_DOUBLE) {
                    e.comboStage = 1;
                    e.phase = 1;
                    e.vx = e.facing * 115.0f;
                } else if (e.activeSkillId == MSKILL_WARDEN_LUNGE) {
                    e.vx = e.facing * 365.0f;
                } else if (e.activeSkillId == MSKILL_HAWK_DIVE) {
                    e.vx = e.facing * 290.0f;
                } else if (e.activeSkillId == MSKILL_HAWK_SWOOP) {
                    e.vx = e.facing * 235.0f;
                } else if (e.activeSkillId == MSKILL_MWOLF_POUNCE) {
                    e.vx = e.facing * 305.0f;
                } else if (e.activeSkillId == MSKILL_MWOLF_LEAP) {
                    e.vx = -e.facing * 175.0f;
                } else if (e.activeSkillId == MSKILL_BLIZZARD_IAI) {
                    e.vx = e.facing * 360.0f;
                } else if (e.activeSkillId == MSKILL_BLIZZARD_DOUBLE) {
                    e.comboStage = 1; e.phase = 1; e.vx = e.facing * 120.0f;
                } else if (e.type == ENT_MOB_WOLF || e.type == ENT_MOB_DEMON_SPIDER ||
                           e.type == ENT_MOB_MIST_WRAITH) {
                    e.vx = e.facing * 138.0f;
                }
            }
            continue;
        }

        if (e.state == AI_ATTACK) {
            e.stateTimer -= dt;
            MonsterSkillSpec sp = getMonsterSkillSpec(e.activeSkillId);
            int32_t lungeDmg = (e.activeSkillId != MSKILL_NONE && sp.dmgMult > 0.0f)
                             ? std::max(1, static_cast<int32_t>(std::round(e.atk * sp.dmgMult)))
                             : e.atk;
            // 3.5B6D1 Fix2: True multi-frame continuous lunge kinematics (dt-independent across 30/60/120Hz)
            if (e.activeSkillId == MSKILL_EXILE_THRUST ||
                e.activeSkillId == MSKILL_PUPPET_CHARGE ||
                e.activeSkillId == MSKILL_TRAITOR_LANCE ||
                e.activeSkillId == MSKILL_FOX_DASH_STRIKE ||
                e.activeSkillId == MSKILL_STATUE_CHARGE ||
                e.activeSkillId == MSKILL_PUPPET_WHIRL_SLASH ||
                e.activeSkillId == MSKILL_ONI_IAI_DRAW ||
                e.activeSkillId == MSKILL_ONI_PIERCE_HEART) {
                float elapsed = std::max(0.0f, sp.active - std::max(0.0f, e.stateTimer));
                float frac = (sp.active > 0.001f) ? std::clamp(elapsed / sp.active, 0.0f, 1.0f) : 1.0f;
                if (e.activeSkillId == MSKILL_EXILE_THRUST) {
                    e.vx = (frac < 0.72f) ? (e.facing * (310.0f - 85.0f * (frac / 0.72f)))
                                          : (e.facing * 90.0f * std::max(0.0f, 1.0f - (frac - 0.72f) / 0.28f));
                } else if (e.activeSkillId == MSKILL_PUPPET_CHARGE) {
                    if (frac < 0.30f) e.vx = e.facing * (240.0f + 130.0f * (frac / 0.30f));
                    else if (frac < 0.72f) e.vx = e.facing * 370.0f;
                    else e.vx = e.facing * 120.0f * std::max(0.0f, 1.0f - (frac - 0.72f) / 0.28f);
                } else if (e.activeSkillId == MSKILL_FOX_DASH_STRIKE) {
                    e.vx = (frac < 0.70f) ? (e.facing * (325.0f - 70.0f * (frac / 0.70f)))
                                          : (e.facing * 85.0f * std::max(0.0f, 1.0f - (frac - 0.70f) / 0.30f));
                } else if (e.activeSkillId == MSKILL_STATUE_CHARGE) {
                    if (frac < 0.25f) e.vx = e.facing * (210.0f + 125.0f * (frac / 0.25f));
                    else if (frac < 0.72f) e.vx = e.facing * 335.0f;
                    else e.vx = e.facing * 105.0f * std::max(0.0f, 1.0f - (frac - 0.72f) / 0.28f);
                } else if (e.activeSkillId == MSKILL_PUPPET_WHIRL_SLASH) {
                    e.vx = (frac < 0.74f) ? (e.facing * 265.0f)
                                          : (e.facing * 95.0f * std::max(0.0f, 1.0f - (frac - 0.74f) / 0.26f));
                } else if (e.activeSkillId == MSKILL_ONI_IAI_DRAW) {
                    e.vx = (frac < 0.72f) ? (e.facing * (410.0f - 80.0f * (frac / 0.72f)))
                                          : (e.facing * 80.0f * std::max(0.0f, 1.0f - (frac - 0.72f) / 0.28f));
                } else {
                    e.vx = (frac < 0.74f) ? (e.facing * (440.0f - 90.0f * (frac / 0.74f)))
                                          : (e.facing * 80.0f * std::max(0.0f, 1.0f - (frac - 0.74f) / 0.26f));
                }
                stepMobPosition(e.vx);
                // Recompute distance after moving this frame for accurate continuous lunge hitbox
                float curAdx = std::fabs(px_ - e.x);
                float curAdy = std::fabs(py_ - e.y);
                float hitReach = (e.activeSkillId == MSKILL_TRAITOR_LANCE) ? 54.0f
                               : ((e.activeSkillId == MSKILL_PUPPET_CHARGE) ? 48.0f : 44.0f);
                bool inFront = ((px_ - e.x) * e.facing >= -22.0f);
                if (!e.hitApplied && frac >= 0.08f && frac <= 0.80f && curAdx <= hitReach && curAdy <= 34.0f && inFront) {
                    e.hitApplied = true;
                    damagePlayer(lungeDmg, static_cast<float>(e.facing));
                    int32_t lvfx = (e.activeSkillId == MSKILL_TRAITOR_LANCE) ? VFX_TRAITOR_LANCE
                                 : ((e.activeSkillId == MSKILL_PUPPET_CHARGE) ? VFX_PUPPET_SPIN : VFX_EXILE_SLASH);
                    spawnVfx(lvfx, e.x + e.facing * 20.0f, e.y - 18.0f, e.facing, 0.34f);
                }
                if (e.stateTimer <= 0.0f) {
                    if (e.activeSkillId == MSKILL_PUPPET_CHARGE) {
                        e.weakenedTimer = 1.40f;
                        spawnVfx(VFX_PUPPET_STEAM, e.x, e.y - 26.0f, e.facing, 0.55f);
                    } else if (e.activeSkillId == MSKILL_TRAITOR_LANCE) {
                        e.weakenedTimer = 1.45f;
                    }
                    e.state = (e.weakenedTimer > 0.0f) ? AI_WEAKENED : AI_IDLE;
                    e.vx = 0.0f;
                    e.attackCd = sp.cooldown;
                    e.activeSkillId = MSKILL_NONE;
                }
                continue;
            }
            if (e.activeSkillId == MSKILL_TRAITOR_COUNTER && e.stateTimer < sp.active * 0.5f) {
                e.vx = 0.0f;
            }
            float triggerRemain = (e.activeSkillId != MSKILL_NONE) ? std::max(0.06f, sp.active - sp.hitTime) : 0.18f;
            if (!e.hitApplied && e.stateTimer <= triggerRemain) {
                e.hitApplied = true;
                int32_t skillDmg = (e.activeSkillId != MSKILL_NONE && sp.dmgMult > 0.0f)
                                 ? std::max(1, static_cast<int32_t>(std::round(e.atk * sp.dmgMult)))
                                 : e.atk;
                if (e.type == ENT_MOB_WISP || e.type == ENT_MOB_VENOM_SPIDER) {
                    Projectile p;
                    p.x = e.x + e.facing * 12.0f;
                    p.y = e.y - 14.0f;
                    p.vx = e.facing * (e.type == ENT_MOB_VENOM_SPIDER ? 155.0f : 135.0f);
                    p.life = 2.2f;
                    p.dmg = e.atk;
                    p.kind = (e.type == ENT_MOB_VENOM_SPIDER) ? PROJ_QUEEN_VENOM : PROJ_WISP_VENOM;
                    p.color = 0xff84cc16;
                    projectiles_.push_back(p);
                } else if (e.type == ENT_MOB_SHADOW_NINJA && adx > 52.0f) {
                    Projectile p;
                    p.x = e.x + e.facing * 12.0f;
                    p.y = e.y - 16.0f;
                    p.vx = e.facing * 195.0f;
                    p.life = 1.8f;
                    p.dmg = e.atk;
                    p.kind = PROJ_NINJA_SHURIKEN;
                    p.color = 0xffcbd5e1;
                    projectiles_.push_back(p);
                } else if (e.type == ENT_MOB_DEMON_SPIDER && adx > 56.0f) {
                    Projectile p;
                    p.x = e.x + e.facing * 12.0f;
                    p.y = e.y - 10.0f;
                    p.vx = e.facing * 165.0f;
                    p.life = 1.9f;
                    p.dmg = static_cast<int32_t>(e.atk * 0.85f);
                    p.kind = PROJ_SPIDER_WEB;
                    p.color = 0xffe2e8f0;
                    projectiles_.push_back(p);
                } else if (e.type == ENT_MOB_MIST_WRAITH) {
                    spawnVfx(VFX_MIST_CLAW, e.x + e.facing * 20.0f, e.y - 16.0f, e.facing, 0.34f);
                    if (adx <= 56.0f && ady <= 38.0f) {
                        damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_MOB_MIST_FOX) {
                    if (e.activeSkillId == MSKILL_FOX_CLONE) {
                        spawnVfx(VFX_MIST_CLONE, e.x - e.facing * 18.0f, e.y - 14.0f, e.facing, 0.48f);
                        Projectile ms;
                        ms.x = e.x + e.facing * 14.0f;
                        ms.y = e.y - 14.0f;
                        ms.vx = e.facing * 175.0f;
                        ms.life = 1.55f;
                        ms.dmg = skillDmg;
                        ms.kind = PROJ_MIST_SLASH;
                        ms.color = 0xffbae6fd;
                        projectiles_.push_back(ms);
                    } else {
                        spawnVfx(VFX_FOX_POUNCE, e.x + e.facing * 18.0f, e.y - 14.0f, e.facing, 0.34f);
                        if (adx <= 54.0f && ady <= 36.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_MOSS_GOLEM) {
                    if (e.activeSkillId == MSKILL_GOLEM_SLAM) {
                        spawnVfx(VFX_EARTH_CRACK, e.x + e.facing * 20.0f, e.y - 4.0f, e.facing, 0.50f);
                        Projectile sw;
                        sw.x = e.x + e.facing * 16.0f;
                        sw.y = e.y - 8.0f;
                        sw.vx = e.facing * 148.0f;
                        sw.life = 1.30f;
                        sw.dmg = skillDmg;
                        sw.kind = PROJ_SHOCKWAVE;
                        sw.color = 0xff86efac;
                        projectiles_.push_back(sw);
                        if (adx <= 54.0f && ady <= 30.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                        e.weakenedTimer = 1.60f;
                        spawnVfx(VFX_WEAK_CORE, e.x, e.y - 22.0f, e.facing, 0.60f);
                    } else {
                        spawnVfx(VFX_GROUND_SLAM, e.x + e.facing * 18.0f, e.y - 6.0f, e.facing, 0.40f);
                        if (adx <= 52.0f && ady <= 30.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_ELITE_MIST_MASK) {
                    if (e.activeSkillId == MSKILL_MASK_BLADE || e.activeSkillId == MSKILL_MASK_TRIPLE_3 || e.activeSkillId == MSKILL_MASK_COUNTER) {
                        spawnVfx(e.activeSkillId == MSKILL_MASK_BLADE ? VFX_MIST_CLAW : VFX_MIST_COMBO,
                                 e.x + e.facing * 22.0f, e.y - 18.0f, e.facing, 0.36f);
                        Projectile ms;
                        ms.x = e.x + e.facing * 16.0f;
                        ms.y = e.y - 16.0f;
                        ms.vx = e.facing * 198.0f;
                        ms.life = 1.65f;
                        ms.dmg = skillDmg;
                        ms.kind = PROJ_MIST_SLASH;
                        ms.color = 0xffbae6fd;
                        projectiles_.push_back(ms);
                    } else {
                        spawnVfx(VFX_MIST_COMBO, e.x + e.facing * 20.0f, e.y - 18.0f, e.facing, 0.30f);
                    }
                    if (adx <= 58.0f && ady <= 36.0f) {
                        damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                    if (e.activeSkillId == MSKILL_MASK_TRIPLE_3 || e.activeSkillId == MSKILL_MASK_COUNTER) {
                        e.weakenedTimer = 1.45f;
                        spawnVfx(VFX_WEAK_CORE, e.x, e.y - 20.0f, e.facing, 0.55f);
                    }
                } else if (e.type == ENT_MOB_WATER_SPIRIT) {
                    Projectile p;
                    p.x = e.x + e.facing * 12.0f;
                    p.y = e.y - 14.0f;
                    bool isBolt = (e.activeSkillId == MSKILL_WATER_BOLT);
                    p.vx = e.facing * (isBolt ? 165.0f : 148.0f);
                    p.life = 2.1f;
                    p.dmg = skillDmg;
                    p.kind = isBolt ? PROJ_WATER_BOLT : PROJ_WATER_ORB;
                    p.color = 0xff38bdf8;
                    projectiles_.push_back(p);
                    spawnVfx(isBolt ? VFX_WATER_SWEEP : VFX_WATER_SPLASH, e.x + e.facing * 12.0f, e.y - 12.0f, e.facing, 0.32f);
                } else if (e.type == ENT_MOB_SPIRIT_FISH) {
                    spawnVfx(e.activeSkillId == MSKILL_FISH_DIVE ? VFX_WATER_SWEEP : VFX_WATER_SPLASH,
                             e.x + e.facing * 16.0f, e.y - 10.0f, e.facing, 0.34f);
                    if (adx <= 54.0f && ady <= 36.0f) {
                        damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_MOB_CRYSTAL_GUARD) {
                    if (e.activeSkillId == MSKILL_CRYSTAL_SPIKE) {
                        DangerZone dz;
                        dz.x0 = px_ - 26.0f;
                        dz.x1 = px_ + 26.0f;
                        dz.y = e.y;
                        dz.timer = 0.80f;
                        dz.maxTimer = 0.80f;
                        dz.dmg = skillDmg;
                        dz.isUlt = false;
                        dz.impactVfx = VFX_CRYSTAL_SPIKE;
                        dangerZones_.push_back(dz);
                        e.weakenedTimer = 1.35f;
                        spawnVfx(VFX_CRYSTAL_SHATTER, e.x, e.y - 20.0f, e.facing, 0.50f);
                    } else {
                        for (int k = 0; k < 2; ++k) {
                            Projectile p;
                            p.x = e.x + e.facing * 14.0f;
                            p.y = e.y - 18.0f + k * 8.0f;
                            p.vx = e.facing * (165.0f + k * 24.0f);
                            p.vy = (k == 0) ? -14.0f : 6.0f;
                            p.life = 2.0f;
                            p.dmg = skillDmg;
                            p.kind = PROJ_CRYSTAL_SHARD;
                            p.color = 0xffa78bfa;
                            projectiles_.push_back(p);
                        }
                        spawnVfx(VFX_CRYSTAL_BEAM, e.x + e.facing * 14.0f, e.y - 18.0f, e.facing, 0.34f);
                    }
                } else if (e.type == ENT_ELITE_WATER_WARDEN) {
                    if (e.activeSkillId == MSKILL_WARDEN_PILLAR) {
                        DangerZone dz;
                        dz.x0 = px_ - 28.0f;
                        dz.x1 = px_ + 28.0f;
                        dz.y = e.y;
                        dz.timer = 0.85f;
                        dz.maxTimer = 0.85f;
                        dz.dmg = skillDmg;
                        dz.isUlt = false;
                        dz.impactVfx = VFX_WATER_PILLAR;
                        dangerZones_.push_back(dz);
                    } else if (e.activeSkillId == MSKILL_WARDEN_WAVE) {
                        spawnVfx(VFX_WATER_SWEEP, e.x + e.facing * 22.0f, e.y - 8.0f, e.facing, 0.44f);
                        Projectile wave;
                        wave.x = e.x + e.facing * 18.0f;
                        wave.y = e.y - 8.0f;
                        wave.vx = e.facing * 172.0f;
                        wave.life = 1.55f;
                        wave.dmg = skillDmg;
                        wave.kind = PROJ_TIDAL_WAVE;
                        wave.color = 0xff38bdf8;
                        projectiles_.push_back(wave);
                        if (adx <= 56.0f && ady <= 34.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                        e.weakenedTimer = 1.55f;
                        spawnVfx(VFX_WEAK_CORE, e.x, e.y - 22.0f, e.facing, 0.55f);
                    } else if (e.activeSkillId == MSKILL_WARDEN_SWEEP) {
                        spawnVfx(VFX_WATER_SWEEP, e.x + e.facing * 20.0f, e.y - 16.0f, e.facing, 0.38f);
                        Projectile bolt;
                        bolt.x = e.x + e.facing * 16.0f;
                        bolt.y = e.y - 16.0f;
                        bolt.vx = e.facing * 185.0f;
                        bolt.life = 1.65f;
                        bolt.dmg = skillDmg;
                        bolt.kind = PROJ_WATER_BOLT;
                        bolt.color = 0xff38bdf8;
                        projectiles_.push_back(bolt);
                        if (adx <= 56.0f && ady <= 34.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    } else {
                        spawnVfx(VFX_WATER_SWEEP, e.x + e.facing * 20.0f, e.y - 18.0f, e.facing, 0.34f);
                        if (adx <= 72.0f && ady <= 34.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_EXILE_NINJA) {
                    if (e.activeSkillId == MSKILL_EXILE_SHURIKEN) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 18.0f, px_, py_ - 18.0f)) {
                            Projectile sh;
                            sh.x = e.x + e.facing * 14.0f; sh.y = e.y - 18.0f;
                            sh.vx = e.facing * 205.0f; sh.vy = 0.0f;
                            sh.life = 1.6f; sh.dmg = skillDmg;
                            sh.kind = PROJ_NINJA_SHURIKEN; sh.color = 0xffcbd5e1;
                            projectiles_.push_back(sh);
                        }
                        spawnVfx(VFX_EXILE_SLASH, e.x + e.facing * 14.0f, e.y - 18.0f, e.facing, 0.28f);
                    } else {
                        float slashReach = (e.activeSkillId == MSKILL_EXILE_SLASH_2) ? 68.0f : 62.0f;
                        spawnVfx(VFX_EXILE_SLASH, e.x + e.facing * 18.0f, e.y - 18.0f, e.facing, 0.30f);
                        if (adx <= slashReach && ady <= 32.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_RUIN_ARCHER) {
                    if (e.activeSkillId == MSKILL_ARCHER_RAIN) {
                        if (!multiLayer_ || (ady <= 96.0f && terrainCol_.hasLineOfSight(e.x, e.y - 22.0f, px_, py_ - 18.0f))) {
                            DangerZone dz;
                            dz.x0 = px_ - 34.0f; dz.x1 = px_ + 34.0f;
                            dz.y = py_;
                            dz.timer = 0.85f; dz.maxTimer = 0.85f;
                            dz.dmg = skillDmg; dz.isUlt = false;
                            dz.impactVfx = VFX_ARROW_RAIN;
                            dangerZones_.push_back(dz);
                        }
                    } else {
                        // Strict line-of-sight check & bowstring-height origin matching facing direction
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 34.0f, px_, py_ - 18.0f)) {
                            Projectile ar;
                            ar.x = e.x + e.facing * 18.0f; ar.y = e.y - 34.0f;
                            float dxT = px_ - ar.x;
                            if (dxT * e.facing < 12.0f) dxT = e.facing * 120.0f;
                            float dyT = (py_ - 18.0f) - ar.y;
                            float len = std::max(1.0f, std::hypot(dxT, dyT));
                            ar.vx = (dxT / len) * 225.0f;
                            ar.vy = std::clamp((dyT / len) * 225.0f, -90.0f, 90.0f);
                            ar.life = 1.9f; ar.dmg = skillDmg;
                            ar.kind = PROJ_RUIN_ARROW; ar.color = 0xffe2e8f0;
                            projectiles_.push_back(ar);
                        }
                    }
                } else if (e.type == ENT_MOB_STONE_SENTINEL) {
                    if (e.activeSkillId == MSKILL_STONE_STOMP) {
                        spawnVfx(VFX_STONE_STOMP, e.x, e.y - 6.0f, e.facing, 0.48f);
                        Projectile sw;
                        sw.x = e.x + e.facing * 16.0f; sw.y = e.y - 8.0f;
                        sw.vx = e.facing * 155.0f; sw.life = 1.35f; sw.dmg = skillDmg;
                        sw.kind = PROJ_SHOCKWAVE; sw.color = 0xfff59e0b;
                        projectiles_.push_back(sw);
                        if (adx <= 72.0f && ady <= 34.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_STONE_CLEAVE, e.x + e.facing * 22.0f, e.y - 18.0f, e.facing, 0.42f);
                        if (adx <= 76.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_CLOCKWORK_PUPPET) {
                    if (e.activeSkillId == MSKILL_PUPPET_NEEDLE) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 18.0f, px_, py_ - 18.0f)) {
                            for (int k = -1; k <= 1; ++k) {
                                Projectile nd;
                                nd.x = e.x + e.facing * 16.0f; nd.y = e.y - 18.0f;
                                nd.vx = e.facing * 205.0f; nd.vy = k * 24.0f;
                                nd.life = 1.55f; nd.dmg = std::max(6, skillDmg - 2);
                                nd.kind = PROJ_POISON_NEEDLE; nd.color = 0xff4ade80;
                                projectiles_.push_back(nd);
                            }
                        }
                    } else {
                        spawnVfx(VFX_PUPPET_SPIN, e.x, e.y - 18.0f, e.facing, 0.42f);
                        if (adx <= 68.0f && ady <= 34.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_ELITE_TRAITOR_NINJA) {
                    if (e.activeSkillId == MSKILL_TRAITOR_STEP) {
                        float blinkX = std::clamp(px_ - e.facing * 48.0f, 36.0f, worldW_ - 36.0f);
                        blinkX = std::clamp(blinkX, 5180.0f, 6360.0f);
                        spawnVfx(VFX_TRAITOR_STEP, e.x, e.y - 20.0f, e.facing, 0.30f);
                        float suppY = e.y;
                        if (!multiLayer_ || (terrainCol_.hasClearance(blinkX, e.y, e.w * 0.5f, e.h) &&
                            terrainCol_.findStaticSupportAt(blinkX, e.y, e.w * 0.35f, e.h, 18.0f, 36.0f, suppY))) {
                            e.x = blinkX;
                            if (multiLayer_) e.y = suppY;
                        }
                        e.facing = (px_ >= e.x) ? 1 : -1;
                        spawnVfx(VFX_TRAITOR_STEP, e.x, e.y - 20.0f, e.facing, 0.38f);
                        if (std::fabs(px_ - e.x) <= 68.0f && ady <= 34.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else if (e.activeSkillId == MSKILL_TRAITOR_FAN) {
                        for (int k = -1; k <= 1; ++k) {
                            Projectile sf;
                            sf.x = e.x + e.facing * 16.0f; sf.y = e.y - 18.0f;
                            sf.vx = e.facing * 215.0f; sf.vy = k * 32.0f;
                            sf.life = 1.65f; sf.dmg = skillDmg;
                            sf.kind = PROJ_TRAITOR_FAN; sf.color = 0xffef4444;
                            projectiles_.push_back(sf);
                        }
                        spawnVfx(VFX_TRAITOR_CROSS, e.x + e.facing * 16.0f, e.y - 18.0f, e.facing, 0.34f);
                    } else if (e.activeSkillId == MSKILL_TRAITOR_COUNTER) {
                        // 3.5B6D1 Fix2: Authentic close-range crimson counter-slash (decoupled from fan shurikens!)
                        spawnVfx(VFX_TRAITOR_PARRY, e.x + e.facing * 14.0f, e.y - 18.0f, e.facing, 0.32f);
                        spawnVfx(VFX_TRAITOR_CROSS, e.x + e.facing * 24.0f, e.y - 18.0f, e.facing, 0.38f);
                        if (adx <= 84.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -20.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    } else if (e.activeSkillId == MSKILL_TRAITOR_CLONE && !e.summoned) {
                        // Spawn a real visible shadow-clone decoy entity (phase=9 visual tell) if none active!
                        int32_t activeClones = 0;
                        for (const auto& other : entities_) {
                            if (other.alive && other.type == ENT_ELITE_TRAITOR_NINJA && other.summoned) activeClones++;
                        }
                        spawnVfx(VFX_TRAITOR_CLONE, e.x, e.y - 20.0f, e.facing, 0.45f);
                        if (activeClones < 1) {
                            Entity cl = e;
                            cl.id = 9000 + e.id * 10 + (e.bossPatternStep % 5);
                            cl.summoned = true;
                            cl.phase = 9; // Visual tell: translucent violet clone decoy
                            cl.maxHp = 45;
                            cl.hp = 45;
                            cl.atk = std::max(8, e.atk / 2);
                            cl.expReward = 0;
                            cl.moneyReward = 0;
                            float cx = std::clamp(e.x - e.facing * 64.0f, 5180.0f, 6360.0f);
                            float suppY = e.y;
                            if (!multiLayer_ || (terrainCol_.hasClearance(cx, e.y, cl.w * 0.5f, cl.h) &&
                                terrainCol_.findStaticSupportAt(cx, e.y, cl.w * 0.35f, cl.h, 18.0f, 36.0f, suppY))) {
                                cl.x = cx;
                                if (multiLayer_) cl.y = suppY;
                            }
                            cl.state = AI_IDLE;
                            cl.activeSkillId = MSKILL_NONE;
                            cl.attackCd = 0.65f;
                            pendingSummons.push_back(cl);
                        }
                    } else {
                        spawnVfx(VFX_TRAITOR_CROSS, e.x + e.facing * 20.0f, e.y - 18.0f, e.facing, 0.36f);
                        if (adx <= 72.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_SHRINE_FOX) {
                    if (e.activeSkillId == MSKILL_FOX_FIREBALL) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 18.0f, px_, py_ - 18.0f)) {
                            Projectile ff;
                            ff.x = e.x + e.facing * 16.0f; ff.y = e.y - 18.0f;
                            ff.vx = e.facing * 210.0f; ff.vy = 0.0f;
                            ff.life = 1.75f; ff.dmg = skillDmg;
                            ff.kind = PROJ_FOX_FIRE; ff.color = 0xfff97316;
                            projectiles_.push_back(ff);
                        }
                        spawnVfx(VFX_FOX_FIRE, e.x + e.facing * 16.0f, e.y - 18.0f, e.facing, 0.32f);
                    } else {
                        spawnVfx(VFX_FOX_CLAW, e.x + e.facing * 18.0f, e.y - 16.0f, e.facing, 0.30f);
                        if (adx <= 72.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_CURSED_MIKO) {
                    if (e.activeSkillId == MSKILL_MIKO_BIND_CIRCLE) {
                        if (!multiLayer_ || (ady <= 96.0f && terrainCol_.hasLineOfSight(e.x, e.y - 20.0f, px_, py_ - 18.0f))) {
                            DangerZone dz;
                            dz.x0 = px_ - 36.0f; dz.x1 = px_ + 36.0f;
                            dz.y = py_;
                            dz.timer = 0.85f; dz.maxTimer = 0.85f;
                            dz.dmg = skillDmg; dz.isUlt = false;
                            dz.impactVfx = VFX_MIKO_SEAL;
                            dangerZones_.push_back(dz);
                            Projectile bp;
                            bp.x = e.x + e.facing * 16.0f; bp.y = e.y - 20.0f;
                            bp.vx = e.facing * 165.0f; bp.vy = 0.0f;
                            bp.life = 1.45f; bp.dmg = std::max(6, skillDmg - 2);
                            bp.kind = PROJ_MIKO_BIND; bp.color = 0xffa855f7;
                            projectiles_.push_back(bp);
                        }
                        spawnVfx(VFX_MIKO_SEAL, e.x + e.facing * 16.0f, e.y - 20.0f, e.facing, 0.36f);
                    } else if (e.activeSkillId == MSKILL_MIKO_HOMING_FIRE) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 20.0f, px_, py_ - 18.0f)) {
                            Projectile hf;
                            hf.x = e.x + e.facing * 16.0f; hf.y = e.y - 22.0f;
                            float dxT = px_ - hf.x;
                            if (dxT * e.facing < 12.0f) dxT = e.facing * 120.0f;
                            float dyT = (py_ - 18.0f) - hf.y;
                            float len = std::max(1.0f, std::hypot(dxT, dyT));
                            hf.vx = (dxT / len) * 185.0f;
                            hf.vy = std::clamp((dyT / len) * 185.0f, -80.0f, 80.0f);
                            hf.life = 2.0f; hf.dmg = skillDmg;
                            hf.kind = PROJ_MIKO_HOMING; hf.color = 0xff38bdf8;
                            projectiles_.push_back(hf);
                        }
                        spawnVfx(VFX_FOX_FIRE, e.x + e.facing * 16.0f, e.y - 22.0f, e.facing, 0.34f);
                    } else {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 20.0f, px_, py_ - 18.0f)) {
                            Projectile tl;
                            tl.x = e.x + e.facing * 16.0f; tl.y = e.y - 20.0f;
                            tl.vx = e.facing * 220.0f; tl.vy = 0.0f;
                            tl.life = 1.75f; tl.dmg = skillDmg;
                            tl.kind = PROJ_MIKO_TALISMAN; tl.color = 0xffef4444;
                            projectiles_.push_back(tl);
                        }
                        spawnVfx(VFX_MIKO_SEAL, e.x + e.facing * 16.0f, e.y - 20.0f, e.facing, 0.30f);
                    }
                } else if (e.type == ENT_MOB_GUARDIAN_STATUE) {
                    if (e.activeSkillId == MSKILL_STATUE_QUAKE) {
                        spawnVfx(VFX_STATUE_HAMMER, e.x, e.y - 8.0f, e.facing, 0.48f);
                        Projectile sw;
                        sw.x = e.x + e.facing * 18.0f; sw.y = e.y - 8.0f;
                        sw.vx = e.facing * 175.0f; sw.vy = 0.0f;
                        sw.life = 1.45f; sw.dmg = skillDmg;
                        sw.kind = PROJ_GUARDIAN_SHOCK; sw.color = 0xfff59e0b;
                        projectiles_.push_back(sw);
                        if (adx <= 82.0f && ady <= 36.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_STATUE_HAMMER, e.x + e.facing * 24.0f, e.y - 20.0f, e.facing, 0.42f);
                        if (adx <= 86.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_SEAL_PUPPET) {
                    if (e.activeSkillId == MSKILL_PUPPET_CORD_LASH) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 28.0f, px_, py_ - 18.0f)) {
                            Projectile pc;
                            pc.x = e.x + e.facing * 18.0f; pc.y = e.y - 28.0f;
                            pc.vx = e.facing * 225.0f; pc.vy = 0.0f;
                            pc.life = 1.45f; pc.dmg = skillDmg;
                            pc.kind = PROJ_PUPPET_CORD; pc.color = 0xff2dd4bf;
                            pc.ownerId = e.id;
                            pc.originX = e.x + e.facing * 14.0f;
                            pc.originY = e.y - 28.0f;
                            projectiles_.push_back(pc);
                        }
                        spawnVfx(VFX_PUPPET_CORD, e.x + e.facing * 18.0f, e.y - 28.0f, e.facing, 0.32f);
                    } else if (e.activeSkillId == MSKILL_PUPPET_SPIRIT_BURST) {
                        spawnVfx(VFX_PUPPET_BURST, e.x, e.y - 22.0f, e.facing, 0.46f);
                        if (adx <= 112.0f && ady <= 42.0f) {
                            damagePlayer(skillDmg, static_cast<float>(px_ >= e.x ? 1 : -1));
                        }
                    } else {
                        int32_t puppetVfx = (e.activeSkillId == MSKILL_PUPPET_WHIRL_SLASH) ? VFX_PUPPET_WHIRL_SLASH : VFX_PUPPET_TWIN_SLASH;
                        spawnVfx(puppetVfx, e.x + e.facing * 18.0f, e.y - 24.0f, e.facing, 0.34f);
                        if (adx <= 76.0f && ady <= 34.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_ELITE_ONI_SAMURAI) {
                    if (e.activeSkillId == MSKILL_ONI_AFTERIMAGE) {
                        float blinkX = std::clamp(px_ - e.facing * 48.0f, 36.0f, worldW_ - 36.0f);
                        if (mapId_ == 109 && !isTempleBossGateOpen()) blinkX = std::min(blinkX, 6190.0f);
                        spawnVfx(VFX_MIKO_BLINK, e.x, e.y - 26.0f, e.facing, 0.30f);
                        float suppY = e.y;
                        if (!multiLayer_ || (terrainCol_.hasClearance(blinkX, e.y, e.w * 0.5f, e.h) &&
                            terrainCol_.findStaticSupportAt(blinkX, e.y, e.w * 0.35f, e.h, 18.0f, 36.0f, suppY))) {
                            e.x = blinkX;
                            if (multiLayer_) e.y = suppY;
                        }
                        e.facing = (px_ >= e.x) ? 1 : -1;
                        spawnVfx(VFX_ONI_IAI, e.x + e.facing * 20.0f, e.y - 34.0f, e.facing, 0.34f);
                        if (std::fabs(px_ - e.x) <= 78.0f && ady <= 36.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else if (e.activeSkillId == MSKILL_ONI_SWORD_WAVE) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 30.0f, px_, py_ - 18.0f)) {
                            Projectile ow;
                            ow.x = e.x + e.facing * 22.0f; ow.y = e.y - 30.0f;
                            ow.vx = e.facing * 240.0f; ow.vy = 0.0f;
                            ow.life = 1.75f; ow.dmg = skillDmg;
                            ow.kind = PROJ_ONI_WAVE; ow.color = 0xffef4444;
                            projectiles_.push_back(ow);
                        }
                    } else if (e.activeSkillId == MSKILL_ONI_COUNTER) {
                        spawnVfx(VFX_ONI_PARRY, e.x + e.facing * 16.0f, e.y - 30.0f, e.facing, 0.34f);
                        spawnVfx(VFX_ONI_IAI, e.x + e.facing * 26.0f, e.y - 34.0f, e.facing, 0.36f);
                        if (adx <= 92.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -20.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    } else {
                        // 3.5B6D3 Fix4 (BUG-04): triple_1/2/3 sprites already bake full katana slash arcs
                        if (e.activeSkillId != MSKILL_ONI_TRIPLE_SLASH) {
                            spawnVfx(VFX_ONI_IAI, e.x + e.facing * 22.0f, e.y - 34.0f, e.facing, 0.34f);
                        }
                        if (adx <= 84.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_QUARTZ_BAT) {
                    if (e.activeSkillId == MSKILL_BAT_SONIC) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 16.0f, px_, py_ - 18.0f)) {
                            Projectile sw;
                            sw.x = e.x + e.facing * 14.0f; sw.y = e.y - 16.0f;
                            sw.vx = e.facing * 215.0f; sw.vy = 0.0f;
                            sw.life = 1.65f; sw.dmg = skillDmg;
                            sw.kind = PROJ_BAT_SONIC; sw.color = 0xff67e8f9;
                            projectiles_.push_back(sw);
                        }
                        spawnVfx(VFX_BAT_SONIC, e.x + e.facing * 14.0f, e.y - 20.0f, e.facing, 0.34f);
                    } else if (e.activeSkillId == MSKILL_BAT_SCATTER) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 16.0f, px_, py_ - 18.0f)) {
                            for (int k = -1; k <= 1; ++k) {
                                Projectile sh;
                                sh.x = e.x + e.facing * 14.0f; sh.y = e.y - 16.0f;
                                sh.vx = e.facing * 195.0f; sh.vy = k * 42.0f;
                                sh.life = 1.55f; sh.dmg = std::max(4, static_cast<int32_t>(skillDmg * 0.85f));
                                sh.kind = PROJ_BAT_SHARD; sh.color = 0xffa78bfa;
                                projectiles_.push_back(sh);
                            }
                        }
                        spawnVfx(VFX_BAT_SCATTER, e.x + e.facing * 14.0f, e.y - 20.0f, e.facing, 0.34f);
                    } else {
                        spawnVfx(VFX_BAT_DIVE, e.x + e.facing * 14.0f, e.y - 16.0f, e.facing, 0.32f);
                        if (adx <= 68.0f && ady <= 42.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_STONE_SHELL) {
                    if (e.activeSkillId == MSKILL_SHELL_SLAM) {
                        spawnVfx(VFX_SHELL_SLAM, e.x + e.facing * 14.0f, e.y - 10.0f, e.facing, 0.46f);
                        Projectile sw;
                        sw.x = e.x + e.facing * 18.0f; sw.y = e.y - 8.0f;
                        sw.vx = e.facing * 170.0f; sw.vy = 0.0f;
                        sw.life = 1.40f; sw.dmg = skillDmg;
                        sw.kind = PROJ_SHOCKWAVE; sw.color = 0xff94a3b8;
                        projectiles_.push_back(sw);
                        if (adx <= 84.0f && ady <= 36.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_SHELL_RAM, e.x + e.facing * 18.0f, e.y - 16.0f, e.facing, 0.34f);
                        if (adx <= 76.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -16.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_ELITE_VAULT_WARDEN) {
                    if (e.activeSkillId == MSKILL_WARDEN_CHAIN) {
                        if (!multiLayer_ || terrainCol_.hasLineOfSight(e.x, e.y - 22.0f, px_, py_ - 18.0f)) {
                            Projectile ch;
                            ch.x = e.x + e.facing * 18.0f; ch.y = e.y - 22.0f;
                            ch.vx = e.facing * 245.0f; ch.vy = 0.0f;
                            ch.life = 1.55f; ch.dmg = skillDmg;
                            ch.kind = PROJ_WARDEN_CHAIN; ch.color = 0xffef4444;
                            projectiles_.push_back(ch);
                        }
                        spawnVfx(VFX_WARDEN_CHAIN_CAST, e.x + e.facing * 18.0f, e.y - 24.0f, e.facing, 0.32f);
                    } else if (e.activeSkillId == MSKILL_WARDEN_RING) {
                        spawnVfx(VFX_WARDEN_RING, e.x, e.y - 14.0f, e.facing, 0.56f);
                        shakeIntensity_ = 4.2f; shakeTimer_ = 0.22f;
                        if (adx >= 42.0f && adx <= 156.0f && ady <= 34.0f) {
                            damagePlayer(skillDmg, static_cast<float>(px_ >= e.x ? 1 : -1));
                        }
                    } else if (e.activeSkillId == MSKILL_WARDEN_LUNGE) {
                        spawnVfx(VFX_WARDEN_LUNGE, e.x + e.facing * 24.0f, e.y - 26.0f, e.facing, 0.34f);
                        if (adx <= 94.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    } else {
                        int32_t slashVfx = (e.activeSkillId == MSKILL_WARDEN_DOUBLE && e.comboStage == 2)
                                ? VFX_WARDEN_SLASH_2 : VFX_WARDEN_SLASH;
                        spawnVfx(slashVfx, e.x + e.facing * 20.0f, e.y - 34.0f, e.facing, 0.32f);
                        if (adx <= 84.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) {
                            damagePlayer(skillDmg, static_cast<float>(e.facing));
                        }
                    }
                } else if (e.type == ENT_MOB_BLOOD_HAWK) {
                    if (e.activeSkillId == MSKILL_HAWK_FEATHER) {
                        for (int k = -1; k <= 1; ++k) {
                            Projectile f;
                            f.x = e.x + e.facing * 14.0f; f.y = e.y - 14.0f;
                            f.vx = e.facing * 230.0f; f.vy = 28.0f + k * 34.0f;
                            f.life = 1.6f; f.dmg = std::max(1, skillDmg * 8 / 10);
                            f.kind = PROJ_HAWK_FEATHER; f.color = 0xffef4444;
                            projectiles_.push_back(f);
                        }
                        spawnVfx(VFX_HAWK_SWOOP, e.x + e.facing * 14.0f, e.y - 16.0f, e.facing, 0.32f);
                    } else if (e.activeSkillId == MSKILL_HAWK_DIVE) {
                        spawnVfx(VFX_HAWK_DIVE, e.x + e.facing * 18.0f, e.y - 14.0f, e.facing, 0.36f);
                        if (adx <= 72.0f && ady <= 46.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_HAWK_SWOOP, e.x + e.facing * 16.0f, e.y - 14.0f, e.facing, 0.34f);
                        if (adx <= 68.0f && ady <= 42.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_MOB_MOUNTAIN_WOLF) {
                    if (e.activeSkillId == MSKILL_MWOLF_BITE) {
                        spawnVfx(VFX_MWOLF_BITE, e.x + e.facing * 18.0f, e.y - 16.0f, e.facing, 0.30f);
                        if (adx <= 66.0f && ady <= 34.0f && (px_ - e.x) * e.facing >= -16.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_MWOLF_POUNCE, e.x + e.facing * 20.0f, e.y - 16.0f, e.facing, 0.34f);
                        if (adx <= 78.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_MOB_EXILE_MONK) {
                    if (e.activeSkillId == MSKILL_MONK_SLAM) {
                        spawnVfx(VFX_MONK_SLAM, e.x + e.facing * 20.0f, e.y - 12.0f, e.facing, 0.44f);
                        shakeIntensity_ = 3.5f; shakeTimer_ = 0.18f;
                        Projectile sh;
                        sh.x = e.x + e.facing * 20.0f; sh.y = e.y - 10.0f;
                        sh.vx = e.facing * 210.0f; sh.vy = 0.0f;
                        sh.life = 1.45f; sh.dmg = skillDmg;
                        sh.kind = PROJ_MONK_SHOCK; sh.color = 0xfff59e0b;
                        projectiles_.push_back(sh);
                        if (adx <= 82.0f && ady <= 34.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_MONK_SWEEP, e.x + e.facing * 22.0f, e.y - 22.0f, e.facing, 0.36f);
                        if (adx <= 86.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -16.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else if (e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
                    if (e.activeSkillId == MSKILL_BLIZZARD_GALE) {
                        Projectile gw;
                        gw.x = e.x + e.facing * 22.0f; gw.y = e.y - 24.0f;
                        gw.vx = e.facing * 265.0f; gw.vy = 0.0f;
                        gw.life = 1.65f; gw.dmg = skillDmg;
                        gw.kind = PROJ_BLIZZARD_WAVE; gw.color = 0xff38bdf8;
                        projectiles_.push_back(gw);
                        spawnVfx(VFX_BLIZZARD_GALE, e.x + e.facing * 22.0f, e.y - 24.0f, e.facing, 0.42f);
                    } else if (e.activeSkillId == MSKILL_BLIZZARD_IAI) {
                        spawnVfx(VFX_BLIZZARD_IAI, e.x + e.facing * 28.0f, e.y - 24.0f, e.facing, 0.38f);
                        if (adx <= 96.0f && ady <= 38.0f && (px_ - e.x) * e.facing >= -20.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else if (e.activeSkillId == MSKILL_BLIZZARD_PARRY) {
                        spawnVfx(VFX_BLIZZARD_PARRY, e.x + e.facing * 20.0f, e.y - 24.0f, e.facing, 0.36f);
                        if (adx <= 86.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    } else {
                        spawnVfx(VFX_BLIZZARD_IAI, e.x + e.facing * 22.0f, e.y - 24.0f, e.facing, 0.34f);
                        if (adx <= 86.0f && ady <= 36.0f && (px_ - e.x) * e.facing >= -18.0f) damagePlayer(skillDmg, static_cast<float>(e.facing));
                    }
                } else {
                    if (e.type == ENT_MOB_WOLF) {
                        spawnVfx(VFX_WOLF_CLAW, e.x + e.facing * 20.0f, e.y - 16.0f, e.facing, 0.28f);
                    } else if (e.type == ENT_MOB_SHADOW_NINJA) {
                        spawnVfx(VFX_NINJA_SLASH, e.x + e.facing * 18.0f, e.y - 18.0f, e.facing, 0.26f);
                    }
                    if (adx <= 44.0f && ady <= 34.0f) {
                        damagePlayer(e.atk, static_cast<float>(e.facing));
                    }
                }
            }
            if (e.stateTimer <= 0.0f) {
                // Chain Elite Mist Mask Triple Slash (1 -> 2 -> 3) when player remains close
                if (e.type == ENT_ELITE_MIST_MASK && e.weakenedTimer <= 0.0f && adx <= 86.0f && ady <= 44.0f &&
                    (e.activeSkillId == MSKILL_MASK_TRIPLE_1 || e.activeSkillId == MSKILL_MASK_TRIPLE_2)) {
                    int32_t nextSkill = (e.activeSkillId == MSKILL_MASK_TRIPLE_1) ? MSKILL_MASK_TRIPLE_2 : MSKILL_MASK_TRIPLE_3;
                    e.activeSkillId = nextSkill;
                    e.state = AI_TELEGRAPH;
                    e.stateTimer = getMonsterSkillSpec(nextSkill).windup;
                    e.vx = 0.0f;
                    continue;
                }
                // 3.5B6D1 Fix2: Chain Elite Traitor Ninja Dual Slash (dual_slash_1 -> 2 -> 3) when player remains close
                if (e.type == ENT_ELITE_TRAITOR_NINJA && !e.summoned && e.activeSkillId == MSKILL_TRAITOR_DUAL &&
                    e.comboStage >= 1 && e.comboStage < 3 && adx <= 86.0f && ady <= 34.0f) {
                    e.comboStage++;
                    e.phase = e.comboStage;
                    e.state = AI_ATTACK;
                    e.stateTimer = 0.28f;
                    e.hitApplied = false;
                    e.vx = 0.0f;
                    continue;
                }
                if (e.type == ENT_ELITE_TRAITOR_NINJA && !e.summoned && e.activeSkillId == MSKILL_TRAITOR_DUAL) {
                    e.comboStage = 0;
                    e.phase = 1;
                }
                if (e.type == ENT_ELITE_ONI_SAMURAI && e.activeSkillId == MSKILL_ONI_TRIPLE_SLASH &&
                    e.comboStage >= 1 && e.comboStage < 3 && adx <= 92.0f && ady <= 36.0f) {
                    e.comboStage++;
                    e.phase = e.comboStage;
                    e.state = AI_ATTACK;
                    e.stateTimer = 0.28f;
                    e.hitApplied = false;
                    e.vx = e.facing * 95.0f;
                    continue;
                }
                if (e.type == ENT_ELITE_ONI_SAMURAI && e.activeSkillId == MSKILL_ONI_TRIPLE_SLASH) {
                    e.comboStage = 0;
                    e.phase = 1;
                }
                if (e.type == ENT_ELITE_VAULT_WARDEN && e.activeSkillId == MSKILL_WARDEN_DOUBLE &&
                    e.comboStage == 1 && adx <= 94.0f && ady <= 36.0f) {
                    e.comboStage = 2;
                    e.phase = 2;
                    e.state = AI_ATTACK;
                    e.stateTimer = 0.30f;
                    e.hitApplied = false;
                    e.vx = e.facing * 120.0f;
                    continue;
                }
                if (e.type == ENT_ELITE_VAULT_WARDEN && e.activeSkillId == MSKILL_WARDEN_DOUBLE) {
                    e.comboStage = 0;
                    e.phase = 2;
                }
                if (e.type == ENT_MOB_STONE_SHELL && (e.activeSkillId == MSKILL_SHELL_SLAM || e.activeSkillId == MSKILL_SHELL_RAM)) {
                    e.weakenedTimer = 1.25f;
                }
                if (e.type == ENT_ELITE_VAULT_WARDEN && e.activeSkillId == MSKILL_WARDEN_RING) {
                    e.weakenedTimer = 1.35f;
                }
                if (e.type == ENT_MOB_GUARDIAN_STATUE &&
                    (e.activeSkillId == MSKILL_STATUE_QUAKE || e.activeSkillId == MSKILL_STATUE_CHARGE)) {
                    e.weakenedTimer = 1.30f;
                }
                if (e.type == ENT_MOB_STONE_SENTINEL && e.activeSkillId == MSKILL_STONE_STOMP) {
                    e.weakenedTimer = 1.45f;
                } else if (e.type == ENT_MOB_STONE_SENTINEL && e.activeSkillId == MSKILL_STONE_CLEAVE) {
                    e.weakenedTimer = 1.25f;
                }
                e.state = (e.weakenedTimer > 0.0f) ? AI_WEAKENED : AI_IDLE;
                e.vx = 0.0f;
                e.attackCd = (e.activeSkillId != MSKILL_NONE) ? sp.cooldown
                           : ((e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_MIST_FOX) ? 1.15f
                           : ((e.type == ENT_MOB_MOSS_GOLEM || e.type == ENT_MOB_CRYSTAL_GUARD) ? 1.85f : 1.40f));
                e.activeSkillId = MSKILL_NONE;
            }
            stepMobPosition(e.vx);
            continue;
        }

        if (e.state == AI_DODGE) {
            e.stateTimer -= dt;
            stepMobPosition(e.vx);
            if (e.stateTimer <= 0.0f) {
                e.state = AI_IDLE;
                e.activeSkillId = MSKILL_NONE;
                e.vx = 0.0f;
            }
            continue;
        }

        // Shadow Ninja / Mist Fox / Water Spirit close-range evade
        if ((e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_MIST_FOX || e.type == ENT_MOB_WATER_SPIRIT) &&
            adx < 48.0f && ady <= 56.0f && e.dodgeCd <= 0.0f) {
            e.state = AI_DODGE;
            e.stateTimer = 0.26f;
            e.dodgeCd = 3.2f;
            e.vx = -e.facing * 145.0f;
            if (e.type == ENT_MOB_MIST_FOX) {
                e.activeSkillId = MSKILL_FOX_DODGE;
                spawnVfx(VFX_MIST_BLINK, e.x, e.y - 12.0f, e.facing, 0.35f);
            } else if (e.type == ENT_MOB_WATER_SPIRIT) {
                e.activeSkillId = MSKILL_WATER_EVADE;
                spawnVfx(VFX_WATER_SPLASH, e.x, e.y - 14.0f, e.facing, 0.32f);
            }
            continue;
        }

        // Aggro & skill selection (same floor check: ady <= 72 prevents attacking through floors)
        // Stone Sentinel starts dormant (phase==0) and awakens when Hero comes within 165px!
        if (e.type == ENT_MOB_STONE_SENTINEL && e.phase == 0) {
            if (adx <= 165.0f && ady <= 64.0f) {
                e.phase = 1;
                e.state = AI_TRANSFORM;
                e.stateTimer = 0.55f;
                spawnVfx(VFX_STONE_AWAKEN, e.x, e.y - 22.0f, e.facing, 0.55f);
                spawnParticles(e.x, e.y - 18.0f, 0xfff59e0b, 14, 70.0f);
            } else {
                e.vx = 0.0f; e.state = AI_IDLE;
            }
            continue;
        }
        float aggroRange = (e.type == ENT_ELITE_ONI_SAMURAI || e.type == ENT_ELITE_VAULT_WARDEN || e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) ? 295.0f
                         : ((e.type == ENT_ELITE_TRAITOR_NINJA) ? 270.0f
                         : ((e.type == ENT_ELITE_MIST_MASK || e.type == ENT_ELITE_WATER_WARDEN ||
                             (e.type >= ENT_MOB_SHRINE_FOX && e.type <= ENT_MOB_SEAL_PUPPET)) ? 260.0f : 220.0f));
        float attackRange = (e.type == ENT_MOB_CURSED_MIKO || e.type == ENT_ELITE_ONI_SAMURAI || e.type == ENT_ELITE_VAULT_WARDEN || e.type == ENT_MOB_QUARTZ_BAT || e.type == ENT_MOB_BLOOD_HAWK || e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) ? 230.0f
                          : ((e.type == ENT_MOB_MOUNTAIN_WOLF || e.type == ENT_MOB_EXILE_MONK) ? 165.0f
                          : ((e.type >= ENT_MOB_SHRINE_FOX && e.type <= ENT_MOB_SEAL_PUPPET) ? 190.0f
                          : ((e.type == ENT_MOB_WISP || e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_DEMON_SPIDER ||
                              e.type == ENT_MOB_WATER_SPIRIT || e.type == ENT_MOB_CRYSTAL_GUARD ||
                              e.type == ENT_ELITE_MIST_MASK || e.type == ENT_ELITE_WATER_WARDEN) ? 168.0f
                          : ((e.type >= ENT_MOB_EXILE_NINJA && e.type <= ENT_ELITE_TRAITOR_NINJA) ? 185.0f
                          : ((e.type == ENT_MOB_MIST_WRAITH || e.type == ENT_MOB_SPIRIT_FISH) ? 95.0f : (e.type == ENT_MOB_MIST_FOX ? 84.0f : 52.0f))))));
        if (adx <= attackRange && ady <= 72.0f && e.attackCd <= 0.0f) {
            int32_t chosenSkill = MSKILL_NONE;
            if (e.type == ENT_MOB_MIST_WRAITH) {
                chosenSkill = (adx > 64.0f && e.skillCd[1] <= 0.0f) ? MSKILL_WRAITH_DASH : MSKILL_WRAITH_CLAW;
                if (chosenSkill == MSKILL_WRAITH_DASH) e.skillCd[1] = 2.6f;
            } else if (e.type == ENT_MOB_MIST_FOX) {
                chosenSkill = (adx > 78.0f && e.skillCd[1] <= 0.0f) ? MSKILL_FOX_CLONE : MSKILL_FOX_POUNCE;
                if (chosenSkill == MSKILL_FOX_CLONE) e.skillCd[1] = 3.2f;
            } else if (e.type == ENT_MOB_MOSS_GOLEM) {
                if (e.hp * 100 < e.maxHp * 60 && e.skillCd[2] <= 0.0f) {
                    e.state = AI_GUARD;
                    e.activeSkillId = MSKILL_GOLEM_GUARD;
                    e.guardTimer = 0.90f;
                    e.skillCd[2] = 6.5f;
                    e.vx = 0.0f;
                    spawnVfx(VFX_EARTH_CRACK, e.x, e.y - 10.0f, e.facing, 0.35f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 1 || adx > 58.0f) ? MSKILL_GOLEM_SLAM : MSKILL_GOLEM_PUNCH;
            } else if (e.type == ENT_ELITE_MIST_MASK) {
                if (e.hp * 100 < e.maxHp * 75 && e.skillCd[3] <= 0.0f && adx <= 86.0f) {
                    e.state = AI_GUARD;
                    e.activeSkillId = MSKILL_MASK_COUNTER;
                    e.guardTimer = 0.85f;
                    e.counterReady = true;
                    e.skillCd[3] = 5.5f;
                    e.vx = 0.0f;
                    spawnVfx(VFX_MIST_BLINK, e.x, e.y - 18.0f, e.facing, 0.32f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (adx > 88.0f && e.bossPatternStep == 0) {
                    chosenSkill = MSKILL_MASK_BLINK;
                } else if (adx > 78.0f && e.bossPatternStep == 1) {
                    chosenSkill = MSKILL_MASK_BLADE;
                } else {
                    chosenSkill = MSKILL_MASK_TRIPLE_1;
                }
            } else if (e.type == ENT_MOB_WATER_SPIRIT) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 1) ? MSKILL_WATER_BOLT : MSKILL_WATER_ORB;
            } else if (e.type == ENT_MOB_SPIRIT_FISH) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 1) ? MSKILL_FISH_DIVE : MSKILL_FISH_LEAP;
                spawnVfx(VFX_WATER_SPLASH, e.x, e.y - 4.0f, e.facing, 0.30f);
            } else if (e.type == ENT_MOB_CRYSTAL_GUARD) {
                if (e.hp * 100 < e.maxHp * 65 && e.skillCd[1] <= 0.0f) {
                    e.state = AI_GUARD;
                    e.activeSkillId = MSKILL_CRYSTAL_SHIELD;
                    e.guardTimer = 1.05f;
                    e.skillCd[1] = 5.6f;
                    e.vx = 0.0f;
                    spawnVfx(VFX_CRYSTAL_SHIELD, e.x, e.y - 18.0f, e.facing, 0.45f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 1 && e.skillCd[2] <= 0.0f && ady <= 36.0f) ? MSKILL_CRYSTAL_SPIKE : MSKILL_CRYSTAL_VOLLEY;
                if (chosenSkill == MSKILL_CRYSTAL_SPIKE) e.skillCd[2] = 3.2f;
            } else if (e.type == ENT_ELITE_WATER_WARDEN) {
                if (e.hp * 100 < e.maxHp * 70 && e.skillCd[3] <= 0.0f) {
                    e.state = AI_GUARD;
                    e.activeSkillId = MSKILL_WARDEN_ARMOR;
                    e.guardTimer = 1.10f;
                    e.skillCd[3] = 6.0f;
                    e.vx = 0.0f;
                    spawnVfx(VFX_WATER_ARMOR, e.x, e.y - 18.0f, e.facing, 0.48f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 4;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_WARDEN_THRUST;
                else if (e.bossPatternStep == 1 && ady <= 36.0f) chosenSkill = MSKILL_WARDEN_PILLAR;
                else if (e.bossPatternStep == 2) chosenSkill = MSKILL_WARDEN_SWEEP;
                else chosenSkill = MSKILL_WARDEN_WAVE;
            } else if (e.type == ENT_MOB_EXILE_NINJA) {
                if (adx < 42.0f && e.dodgeCd <= 0.0f) {
                    e.state = AI_DODGE; e.activeSkillId = MSKILL_EXILE_DODGE;
                    e.stateTimer = 0.28f; e.dodgeCd = 3.0f;
                    e.vx = -e.facing * 135.0f;
                    spawnVfx(VFX_NINJA_SMOKE, e.x, e.y - 16.0f, e.facing, 0.28f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 4;
                if (adx > 96.0f) chosenSkill = (e.bossPatternStep % 2 == 0) ? MSKILL_EXILE_SHURIKEN : MSKILL_EXILE_THRUST;
                else chosenSkill = (e.bossPatternStep % 2 == 0) ? MSKILL_EXILE_SLASH_1 : MSKILL_EXILE_SLASH_2;
            } else if (e.type == ENT_MOB_RUIN_ARCHER) {
                if (adx < 58.0f && e.dodgeCd <= 0.0f) {
                    e.state = AI_DODGE; e.activeSkillId = MSKILL_ARCHER_KITE;
                    e.stateTimer = 0.30f; e.dodgeCd = 2.9f;
                    e.vx = -e.facing * 140.0f;
                    spawnVfx(VFX_NINJA_SMOKE, e.x, e.y - 16.0f, e.facing, 0.28f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                chosenSkill = (e.bossPatternStep == 2 && e.skillCd[1] <= 0.0f) ? MSKILL_ARCHER_RAIN : MSKILL_ARCHER_SHOT;
                if (chosenSkill == MSKILL_ARCHER_RAIN) e.skillCd[1] = 3.4f;
            } else if (e.type == ENT_MOB_STONE_SENTINEL) {
                if (e.skillCd[1] <= 0.0f && adx <= 88.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_STONE_GUARD;
                    e.guardTimer = 1.0f; e.skillCd[1] = 5.4f; e.vx = 0.0f;
                    spawnVfx(VFX_STONE_AWAKEN, e.x, e.y - 18.0f, e.facing, 0.36f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 1) ? MSKILL_STONE_STOMP : MSKILL_STONE_CLEAVE;
            } else if (e.type == ENT_MOB_CLOCKWORK_PUPPET) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (adx > 105.0f) chosenSkill = (e.bossPatternStep == 0) ? MSKILL_PUPPET_NEEDLE : MSKILL_PUPPET_CHARGE;
                else chosenSkill = (e.bossPatternStep == 0) ? MSKILL_PUPPET_SPIN : MSKILL_PUPPET_CHARGE;
            } else if (e.type == ENT_ELITE_TRAITOR_NINJA) {
                if (!e.summoned && e.skillCd[3] <= 0.0f && adx <= 92.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_TRAITOR_COUNTER;
                    e.guardTimer = 0.85f; e.counterReady = true; e.skillCd[3] = 4.8f; e.vx = 0.0f;
                    spawnVfx(VFX_TRAITOR_PARRY, e.x, e.y - 18.0f, e.facing, 0.36f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 5;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_TRAITOR_DUAL;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_TRAITOR_STEP;
                else if (e.bossPatternStep == 2) chosenSkill = MSKILL_TRAITOR_FAN;
                else if (e.bossPatternStep == 3 && !e.summoned && e.skillCd[2] <= 0.0f) {
                    chosenSkill = MSKILL_TRAITOR_CLONE; e.skillCd[2] = 6.2f;
                } else chosenSkill = MSKILL_TRAITOR_LANCE;
            } else if (e.type == ENT_MOB_SHRINE_FOX) {
                if (adx < 48.0f && e.dodgeCd <= 0.0f) {
                    e.state = AI_DODGE; e.activeSkillId = MSKILL_FOX_BACKSTEP;
                    e.stateTimer = 0.28f; e.dodgeCd = 2.8f;
                    e.vx = -e.facing * 145.0f;
                    spawnVfx(VFX_MIKO_BLINK, e.x, e.y - 16.0f, e.facing, 0.26f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (adx > 90.0f) chosenSkill = (e.bossPatternStep == 0) ? MSKILL_FOX_FIREBALL : MSKILL_FOX_DASH_STRIKE;
                else chosenSkill = (e.bossPatternStep == 0) ? MSKILL_FOX_SPIRIT_CLAW : ((e.bossPatternStep == 1) ? MSKILL_FOX_DASH_STRIKE : MSKILL_FOX_FIREBALL);
            } else if (e.type == ENT_MOB_CURSED_MIKO) {
                if (adx < 62.0f && e.dodgeCd <= 0.0f) {
                    e.state = AI_DODGE; e.activeSkillId = MSKILL_MIKO_TELEPORT;
                    e.stateTimer = 0.30f; e.dodgeCd = 3.1f;
                    float blinkX = std::clamp(e.x - e.facing * 84.0f, 44.0f, worldW_ - 44.0f);
                    float suppY = e.y;
                    spawnVfx(VFX_MIKO_BLINK, e.x, e.y - 20.0f, e.facing, 0.28f);
                    if (!multiLayer_ || (terrainCol_.hasClearance(blinkX, e.y, e.w * 0.5f, e.h) &&
                        terrainCol_.findStaticSupportAt(blinkX, e.y, e.w * 0.35f, e.h, 18.0f, 36.0f, suppY))) {
                        e.x = blinkX;
                        if (multiLayer_) e.y = suppY;
                    }
                    e.vx = 0.0f;
                    spawnVfx(VFX_MIKO_BLINK, e.x, e.y - 20.0f, e.facing, 0.28f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_MIKO_TALISMAN;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_MIKO_HOMING_FIRE;
                else chosenSkill = MSKILL_MIKO_BIND_CIRCLE;
            } else if (e.type == ENT_MOB_GUARDIAN_STATUE) {
                if (e.skillCd[1] <= 0.0f && adx <= 92.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_STATUE_ARMOR;
                    e.guardTimer = 1.05f; e.skillCd[1] = 5.2f; e.vx = 0.0f;
                    spawnVfx(VFX_STATUE_ARMOR, e.x, e.y - 20.0f, e.facing, 0.42f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_STATUE_HAMMER;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_STATUE_QUAKE;
                else chosenSkill = MSKILL_STATUE_CHARGE;
            } else if (e.type == ENT_MOB_SEAL_PUPPET) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 4;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_PUPPET_TWIN_BLADE;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_PUPPET_CORD_LASH;
                else if (e.bossPatternStep == 2) chosenSkill = MSKILL_PUPPET_WHIRL_SLASH;
                else chosenSkill = MSKILL_PUPPET_SPIRIT_BURST;
            } else if (e.type == ENT_ELITE_ONI_SAMURAI) {
                if (e.skillCd[3] <= 0.0f && adx <= 96.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_ONI_COUNTER;
                    e.guardTimer = 0.85f; e.counterReady = true; e.skillCd[3] = 4.6f; e.vx = 0.0f;
                    spawnVfx(VFX_ONI_PARRY, e.x, e.y - 22.0f, e.facing, 0.36f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 5;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_ONI_IAI_DRAW;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_ONI_TRIPLE_SLASH;
                else if (e.bossPatternStep == 2) chosenSkill = MSKILL_ONI_AFTERIMAGE;
                else if (e.bossPatternStep == 3) chosenSkill = MSKILL_ONI_SWORD_WAVE;
                else chosenSkill = MSKILL_ONI_PIERCE_HEART;
            } else if (e.type == ENT_MOB_QUARTZ_BAT) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_BAT_DIVE;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_BAT_SONIC;
                else chosenSkill = MSKILL_BAT_SCATTER;
            } else if (e.type == ENT_MOB_STONE_SHELL) {
                if (e.skillCd[1] <= 0.0f && adx <= 95.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_SHELL_GUARD;
                    e.guardTimer = 1.05f; e.skillCd[1] = 4.8f; e.vx = 0.0f;
                    spawnVfx(VFX_SHELL_GUARD, e.x, e.y - 18.0f, e.facing, 0.95f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 0) ? MSKILL_SHELL_RAM : MSKILL_SHELL_SLAM;
            } else if (e.type == ENT_ELITE_VAULT_WARDEN) {
                if (mapId_ == 110 && !isCaveVaultGateOpen()) { e.vx = 0.0f; e.state = AI_IDLE; continue; }
                e.bossPatternStep = (e.bossPatternStep + 1) % 4;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_WARDEN_DOUBLE;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_WARDEN_LUNGE;
                else if (e.bossPatternStep == 2) chosenSkill = MSKILL_WARDEN_CHAIN;
                else chosenSkill = MSKILL_WARDEN_RING;
            } else if (e.type == ENT_MOB_BLOOD_HAWK) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_HAWK_DIVE;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_HAWK_FEATHER;
                else chosenSkill = MSKILL_HAWK_SWOOP;
            } else if (e.type == ENT_MOB_MOUNTAIN_WOLF) {
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_MWOLF_POUNCE;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_MWOLF_BITE;
                else chosenSkill = MSKILL_MWOLF_LEAP;
            } else if (e.type == ENT_MOB_EXILE_MONK) {
                if (e.skillCd[1] <= 0.0f && adx <= 95.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_MONK_GUARD;
                    e.guardTimer = 1.0f; e.skillCd[1] = 4.6f; e.vx = 0.0f;
                    spawnVfx(VFX_MONK_GUARD, e.x, e.y - 20.0f, e.facing, 0.90f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 2;
                chosenSkill = (e.bossPatternStep == 0) ? MSKILL_MONK_SWEEP : MSKILL_MONK_SLAM;
            } else if (e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
                if (e.skillCd[3] <= 0.0f && adx <= 96.0f) {
                    e.state = AI_GUARD; e.activeSkillId = MSKILL_BLIZZARD_PARRY;
                    e.guardTimer = 0.85f; e.counterReady = true; e.skillCd[3] = 4.6f; e.vx = 0.0f;
                    spawnVfx(VFX_BLIZZARD_PARRY, e.x, e.y - 24.0f, e.facing, 0.42f);
                    continue;
                }
                e.bossPatternStep = (e.bossPatternStep + 1) % 3;
                if (e.bossPatternStep == 0) chosenSkill = MSKILL_BLIZZARD_IAI;
                else if (e.bossPatternStep == 1) chosenSkill = MSKILL_BLIZZARD_DOUBLE;
                else chosenSkill = MSKILL_BLIZZARD_GALE;
            }

            e.activeSkillId = chosenSkill;
            e.state = AI_TELEGRAPH;
            e.stateTimer = (chosenSkill != MSKILL_NONE) ? getMonsterSkillSpec(chosenSkill).windup
                         : ((e.type == ENT_MOB_MOSS_GOLEM || e.type == ENT_ELITE_WATER_WARDEN) ? 0.52f : 0.38f);
            e.vx = 0.0f;
        } else if (adx <= aggroRange) {
            float spd = (e.type == ENT_MOB_WOLF) ? 74.0f
                      : (e.type == ENT_MOB_SHADOW_NINJA || e.type == ENT_MOB_MIST_FOX ? 84.0f
                      : (e.type == ENT_MOB_MOSS_GOLEM || e.type == ENT_MOB_CRYSTAL_GUARD ? 38.0f : 60.0f));
            e.vx = e.facing * spd;
            e.state = (e.type == ENT_MOB_MIST_FOX || e.type == ENT_ELITE_MIST_MASK) ? AI_RUN : AI_WALK;
            stepMobPosition(e.vx);
        } else {
            e.vx = 0.0f;
            e.activeSkillId = MSKILL_NONE;
            e.state = AI_IDLE;
        }
    }

    for (auto& w : pendingSummons) {
        entities_.push_back(w);
    }
}

void ExpansionEngine::updateProjectiles(float dt) {
    for (size_t i = 0; i < projectiles_.size(); ) {
        auto& p = projectiles_[i];
        const bool isTether = (p.kind == PROJ_PUPPET_CORD || p.kind == PROJ_GUARDIAN_CHAIN || p.kind == PROJ_WOLF_GOD_CHAIN);
        p.life -= dt;
        if (p.hitIntervalTimer > 0.0f) p.hitIntervalTimer = std::max(0.0f, p.hitIntervalTimer - dt);

        bool remove = false;
        if (isTether && p.ownerId >= 0) {
            const Entity* owner = nullptr;
            for (const auto& oe : entities_) {
                if (oe.id == p.ownerId) { owner = &oe; break; }
            }
            if (!owner || !owner->alive) {
                remove = true;
            } else if (p.kind == PROJ_WOLF_GOD_CHAIN) {
                p.originX = owner->x + static_cast<float>(owner->facing) * 28.0f;
                p.originY = owner->y - 44.0f;
            } else if (p.kind == PROJ_PUPPET_CORD) {
                p.originX = owner->x + static_cast<float>(owner->facing) * 14.0f;
                p.originY = owner->y - 28.0f;
            } else {
                p.originX = owner->x + static_cast<float>(owner->facing) * 26.0f;
                float yOff = (p.y < owner->y - 75.0f) ? 82.0f : 68.0f;
                p.originY = owner->y - yOff;
            }
        }
        if (!remove) {
            if (isTether && !p.retracting && p.life <= 0.35f) {
                p.retracting = true;
                p.life = 0.45f;
            }
            if (isTether && p.retracting) {
                float rx = p.originX - p.x;
                float ry = p.originY - p.y;
                float dist = std::hypot(rx, ry);
                float step = 420.0f * dt;
                if (dist <= std::max(14.0f, step) || p.life <= 0.0f) {
                    remove = true;
                } else {
                    p.x += (rx / dist) * step;
                    p.y += (ry / dist) * step;
                }
            } else {
                p.x += p.vx * dt;
                p.y += p.vy * dt;
                remove = (p.life <= 0.0f || p.x < 8.0f || p.x > worldW_ - 8.0f || (multiLayer_ && (p.y < 4.0f || p.y > worldH_ - 4.0f)));
                if (!remove && mapId_ == 112 && !p.fromPlayer && p.x < 2215.0f) remove = true;
            }
        }
        if (!remove && !p.retracting && multiLayer_ && terrainCol_.hitsSolidPoint(p.x, p.y)) {
            int32_t dir = (p.vx >= 0 ? 1 : -1);
            if (p.kind == PROJ_QUEEN_VENOM) {
                spawnVfx(VFX_QUEEN_POISON_CLOUD, p.x, p.y, dir, 0.65f);
            } else if (p.kind == PROJ_WATER_ORB || p.kind == PROJ_WATER_BOLT || p.kind == PROJ_TIDAL_WAVE) {
                spawnVfx(VFX_WATER_SPLASH, p.x, p.y, dir, 0.30f);
            } else if (p.kind == PROJ_CRYSTAL_SHARD) {
                spawnVfx(VFX_CRYSTAL_SHATTER, p.x, p.y, dir, 0.30f);
            } else if (p.kind == PROJ_MIST_SLASH) {
                spawnVfx(VFX_MIST_BLINK, p.x, p.y, dir, 0.25f);
            } else if (p.kind == PROJ_WARDEN_CHAIN) {
                spawnVfx(VFX_WARDEN_CHAIN_CAST, p.x, p.y, -dir, 0.22f);
            } else if (p.kind == PROJ_ONI_WAVE) {
                spawnVfx(VFX_ONI_WAVE_IMPACT, p.x, p.y, dir, 0.28f);
            } else if (p.kind == PROJ_HAWK_FEATHER) {
                spawnVfx(VFX_HAWK_SWOOP, p.x, p.y, dir, 0.20f);
            } else if (p.kind == PROJ_MONK_SHOCK) {
                spawnVfx(VFX_MONK_SLAM, p.x, p.y, dir, 0.24f);
            } else if (p.kind == PROJ_BLIZZARD_WAVE) {
                spawnVfx(VFX_BLIZZARD_GALE, p.x, p.y, dir, 0.26f);
            }
            spawnParticles(p.x, p.y, p.color, 6, 45.0f);
            if (isTether) {
                p.retracting = true;
                p.life = 0.45f;
            } else {
                remove = true;
            }
        }

        // Fire Dragon explodes if hitting terrain
        if (!remove && p.kind == PROJ_FIRE_DRAGON && p.y >= groundAt(p.x)) {
            spawnVfx(VFX_FIRE_EXPLODE, p.x, groundAt(p.x), (p.vx >= 0 ? 1 : -1), 0.30f);
            spawnParticles(p.x, groundAt(p.x) - 8.0f, 0xffff7a24, 14, 90.0f);
            remove = true;
        }

        if (!remove && p.fromPlayer) {
            float hitR = (p.kind == PROJ_BLOOD_CRESCENT) ? 46.0f : 28.0f;
            for (auto& e : entities_) {
                if (!e.alive) continue;
                if (std::fabs(e.x - p.x) <= hitR + e.w * 0.4f && std::fabs((e.y - e.h * 0.5f) - p.y) <= 44.0f) {
                    if (p.kind == PROJ_BLOOD_CRESCENT) {
                        // Multi-hit ultimate: up to 5 hits spaced by 0.14s (total 650% ATK)
                        if (p.hitIntervalTimer <= 0.0f && p.remainingHits > 0) {
                            int32_t slashIdx = std::clamp(5 - p.remainingHits, 0, 4);
                            spawnVfx(VFX_ULT_SLASH_1 + slashIdx, e.x, e.y - e.h * 0.45f,
                                     (p.vx >= 0.0f) ? 1 : -1, slashIdx == 4 ? 0.46f : 0.24f);
                            damageEntity(e, p.dmg, (p.vx >= 0.0f) ? 1.0f : -1.0f, true, POPUP_SKILL);
                            p.remainingHits--;
                            p.hitIntervalTimer = 0.14f;
                            if (p.remainingHits == 0) {
                                hitStopTimer_ = std::max(hitStopTimer_, 0.085f);
                                shakeIntensity_ = 7.0f;
                                shakeTimer_ = 0.25f;
                            }
                        }
                    } else if (!p.piercing || e.id != p.lastHitEntityId) {
                        p.lastHitEntityId = e.id;
                        damageEntity(e, p.dmg, (p.vx >= 0.0f) ? 1.0f : -1.0f, true, POPUP_SKILL);
                        if (p.kind == PROJ_FIRE_DRAGON) {
                            spawnVfx(VFX_FIRE_HIT, e.x, e.y - e.h * 0.45f, (p.vx >= 0.0f) ? 1 : -1, 0.30f);
                        }
                        if (p.burnSec > 0.0f) {
                            StatusEffectsSystem::applyEntityBurn(e, p.burnSec, p.burnDmg);
                        }
                        p.remainingHits--;
                        if (p.remainingHits <= 0) { remove = true; break; }
                    }
                }
            }
        } else if (!remove && !p.fromPlayer && !p.retracting && heroDeadState_ == 0) {
            if (std::fabs(p.x - px_) <= 20.0f && std::fabs(p.y - (py_ - 16.0f)) <= 24.0f) {
                float slowS = (p.kind == PROJ_SPIDER_WEB) ? 2.2f : 0.0f;
                int32_t dir = (p.vx >= 0.0f) ? 1 : -1;
                int32_t dmg = p.dmg;
                if (p.kind == PROJ_WARDEN_CHAIN) {
                    float pullDx = -dir * 38.0f;
                    float nx = std::clamp(px_ + pullDx, 32.0f, worldW_ - 32.0f);
                    if (!multiLayer_ || terrainCol_.hasClearance(nx, py_, 10.0f, 30.0f)) px_ = nx;
                }
                if (p.kind == PROJ_WISP_VENOM || p.kind == PROJ_QUEEN_VENOM) {
                    if (hasEquippedPoisonRing()) dmg = std::max(1, static_cast<int32_t>(std::round(dmg * 0.60f)));
                    spawnVfx(p.kind == PROJ_QUEEN_VENOM ? VFX_QUEEN_POISON_CLOUD : VFX_WISP_EXPLODE, p.x, p.y, dir, 0.42f);
                } else if (p.kind == PROJ_SPIDER_WEB) {
                    spawnVfx(VFX_SPIDER_WEB_HIT, p.x, p.y, dir, 0.42f);
                } else if (p.kind == PROJ_ONI_WAVE) {
                    spawnVfx(VFX_ONI_WAVE_IMPACT, p.x, p.y, dir, 0.28f);
                } else if (p.kind == PROJ_HAWK_FEATHER) {
                    spawnVfx(VFX_HAWK_SWOOP, p.x, p.y, dir, 0.20f);
                } else if (p.kind == PROJ_MONK_SHOCK) {
                    spawnVfx(VFX_MONK_SLAM, p.x, p.y, dir, 0.24f);
                } else if (p.kind == PROJ_BLIZZARD_WAVE) {
                    spawnVfx(VFX_BLIZZARD_GALE, p.x, p.y, dir, 0.26f);
                }
                damagePlayer(dmg, static_cast<float>(dir), slowS);
                if (isTether) {
                    p.retracting = true;
                    p.life = 0.45f;
                } else {
                    remove = true;
                }
            }
        }

        if (remove) projectiles_.erase(projectiles_.begin() + i);
        else ++i;
    }
}

void ExpansionEngine::updateDangerZones(float dt) {
    for (size_t i = 0; i < dangerZones_.size(); ) {
        auto& dz = dangerZones_[i];
        dz.timer -= dt;
        if (dz.timer <= 0.0f && !dz.exploded) {
            dz.exploded = true;
            float cx = (dz.x0 + dz.x1) * 0.5f;
            if (dz.impactVfx > 0) {
                bool water = dz.impactVfx == VFX_WATER_PILLAR;
                spawnVfx(dz.impactVfx, cx, dz.y - (water ? 46.0f : 30.0f), 1, water ? 0.52f : 0.50f);
                spawnParticles(cx, dz.y - 12.0f, water ? 0xff38bdf8 : 0xffa78bfa, 16, 105.0f);
            } else if (dz.impactVfx == 0) {
                spawnVfx(dz.isUlt ? VFX_BOSS_ULT_PILLAR : VFX_BLOOD_NOVA, cx, dz.y, 1, dz.isUlt ? 0.52f : 0.42f);
                spawnParticles(cx, dz.y - 12.0f, 0xffff2e52, 16, 105.0f);
            } else {
                // 3.5B6E2 Fix1: Suppress legacy VFX_BLOOD_NOVA / VFX_BOSS_ULT_PILLAR while keeping ground spark burst & deterministic RNG parity
                spawnParticles(cx, dz.y - 12.0f, 0xffff2e52, 16, 105.0f);
            }
            if (heroDeadState_ == 0 && px_ >= dz.x0 && px_ <= dz.x1 && std::fabs(py_ - dz.y) <= 44.0f) {
                damagePlayer(dz.dmg, (px_ >= cx) ? 1.0f : -1.0f, 0.0f, dz.isUlt ? 0.35f : 0.0f);
            }
            dangerZones_.erase(dangerZones_.begin() + i);
        } else {
            ++i;
        }
    }
}

void ExpansionEngine::updateEffects(float dt) {
    for (size_t i = 0; i < popups_.size(); ) {
        popups_[i].life -= dt;
        popups_[i].y -= 26.0f * dt;
        if (popups_[i].life <= 0.0f) popups_.erase(popups_.begin() + i);
        else ++i;
    }
    for (size_t i = 0; i < particles_.size(); ) {
        auto& pt = particles_[i];
        pt.life -= dt;
        pt.x += pt.vx * dt;
        pt.y += pt.vy * dt;
        pt.vy += 180.0f * dt;
        if (pt.life <= 0.0f) particles_.erase(particles_.begin() + i);
        else ++i;
    }
    for (size_t i = 0; i < vfxList_.size(); ) {
        vfxList_[i].timer += dt;
        if (vfxList_[i].timer >= vfxList_[i].duration) vfxList_.erase(vfxList_.begin() + i);
        else ++i;
    }
    for (size_t i = 0; i < afterimages_.size(); ) {
        afterimages_[i].alpha -= dt * 3.8f;
        if (afterimages_[i].alpha <= 0.0f) afterimages_.erase(afterimages_.begin() + i);
        else ++i;
    }
    for (size_t i = 0; i < lootOrbs_.size(); ) {
        auto& orb = lootOrbs_[i];
        orb.life -= dt;
        float dx = px_ - orb.x;
        float dy = (py_ - 16.0f) - orb.y;
        float dist = std::hypot(dx, dy);
        if (dist > 1.0f) {
            orb.vx += (dx / dist) * 520.0f * dt;
            orb.vy += (dy / dist) * 520.0f * dt;
        }
        orb.x += orb.vx * dt;
        orb.y += orb.vy * dt;
        if (orb.life <= 0.0f || dist < 12.0f) {
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
            if (dist < 12.0f) {
                ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_ITEM_PICKUP, orb.kind, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
            }
#endif
            lootOrbs_.erase(lootOrbs_.begin() + i);
        }
        else ++i;
    }
}

void ExpansionEngine::spawnParticles(float x, float y, int32_t color, int32_t count, float speed) {
    // Hard particle cap for smooth SwiftShader / mobile FPS (Section XIV)
    if (particles_.size() >= 48) return;
    int32_t n = std::min(count, static_cast<int32_t>(48 - particles_.size()));
    for (int32_t i = 0; i < n; ++i) {
        Particle pt;
        pt.x = x;
        pt.y = y;
        float ang = nextRand01() * 6.28318f;
        float spd = speed * (0.4f + nextRand01() * 0.7f);
        pt.vx = std::cos(ang) * spd;
        pt.vy = std::sin(ang) * spd - 30.0f;
        pt.life = 0.25f + nextRand01() * 0.28f;
        pt.size = 1.5f + nextRand01() * 2.0f;
        pt.color = color;
        particles_.push_back(pt);
    }
}

void ExpansionEngine::spawnPopup(float x, float y, int32_t value, int32_t kind) {
    if (popups_.size() >= 24) popups_.erase(popups_.begin());
    popups_.push_back({ x, y, 0.85f, value, kind });
}

void ExpansionEngine::spawnVfx(int32_t kind, float x, float y, int32_t facing, float duration) {
    if (vfxList_.size() >= 20) vfxList_.erase(vfxList_.begin());
    vfxList_.push_back({ kind, x, y, facing, 0.0f, duration });
}

void ExpansionEngine::spawnAfterimage(float x, float y, int32_t facing, int32_t animState, int32_t colorTint) {
    if (afterimages_.size() >= 10) afterimages_.erase(afterimages_.begin());
    afterimages_.push_back({ x, y, facing, animState, 0.85f, colorTint });
}

void ExpansionEngine::spawnLootOrbs(float x, float y, int32_t count) {
    for (int32_t i = 0; i < count && lootOrbs_.size() < 20; ++i) {
        LootOrb o;
        o.x = x;
        o.y = y;
        o.vx = (nextRand01() * 2.0f - 1.0f) * 85.0f;
        o.vy = -70.0f - nextRand01() * 55.0f;
        o.life = 1.4f;
        o.kind = i % 2;
        lootOrbs_.push_back(o);
    }
}

void ExpansionEngine::addExp(int32_t amount) {
    exp_ += amount;
    int32_t need = level_ * 220;
    while (exp_ >= need) {
        exp_ -= need;
        level_++;
        baseMaxHp_ += 35;
        baseMaxMp_ += 15;
        refreshCharacterStats(true);
        spawnPopup(px_, py_ - 42.0f, level_, POPUP_HEAL);
        need = level_ * 220;
    }
}

void ExpansionEngine::packRenderData(std::vector<int32_t>& out) const {
    out.clear();
    out.reserve(512);

    // Header: 44 ints (indices 0..43)
    out.push_back(static_cast<int32_t>(std::round(camX_)));                 // 0
    out.push_back(static_cast<int32_t>(std::round(px_)));                   // 1
    out.push_back(static_cast<int32_t>(std::round(py_)));                   // 2
    out.push_back(facing_);                                                 // 3
    out.push_back(hp_);                                                     // 4
    out.push_back(maxHp_);                                                  // 5
    out.push_back(mp_);                                                     // 6
    out.push_back(maxMp_);                                                  // 7
    out.push_back(level_);                                                  // 8
    out.push_back(exp_);                                                    // 9
    out.push_back(money_);                                                  // 10
    out.push_back(hpPotions_);                                              // 11
    out.push_back(mpPotions_);                                              // 12
    out.push_back(poseFrame_);                                              // 13
    out.push_back(weaponFrame_);                                            // 14
    out.push_back(heroStatus_.isInvulnerable() ? 1 : 0);                    // 15
    out.push_back(chestOpened_ ? 1 : 0);                                    // 16
    out.push_back(bossDefeated_ ? 1 : 0);                                   // 17
    out.push_back(nearestInteractHint());                                   // 18
    out.push_back(zoneAt(px_));                                             // 19
    out.push_back(heroAnimState_);                                          // 20
    out.push_back(bossPhase_);                                              // 21
    out.push_back(comboStep_);                                              // 22
    out.push_back(heroStatus_.isSlowed() ? 1 : 0);                          // 23
    out.push_back(castTimer_ > 0.0f ? 1 : 0);                               // 24
    out.push_back(skills_.rage);                                            // 25
    out.push_back(static_cast<int32_t>(heroStatus_.awakeningTimer * 1000)); // 26
    out.push_back(comboHitCount_);                                          // 27
    out.push_back(heroDeadState_);                                          // 28
    out.push_back(static_cast<int32_t>(std::round(shakeOffX_ * 10.0f)));    // 29
    out.push_back(static_cast<int32_t>(std::round(shakeOffY_ * 10.0f)));    // 30
    out.push_back(static_cast<int32_t>(perfectDodgeBannerTimer_ * 1000));   // 31
    out.push_back(static_cast<int32_t>(dashCooldown_ * 1000));              // 32
    out.push_back(static_cast<int32_t>(skills_.slots[0].cooldown * 1000));  // 33
    out.push_back(static_cast<int32_t>(skills_.slots[1].cooldown * 1000));  // 34
    out.push_back(static_cast<int32_t>(skills_.slots[2].cooldown * 1000));  // 35
    out.push_back(static_cast<int32_t>(skills_.slots[3].cooldown * 1000));  // 36
    out.push_back(skills_.mpCostFor(0, maxMp_));                            // 37
    out.push_back(skills_.mpCostFor(1, maxMp_));                            // 38
    out.push_back(skills_.mpCostFor(2, maxMp_));                            // 39
    out.push_back(skills_.mpCostFor(3, maxMp_));                            // 40
    out.push_back(static_cast<int32_t>(std::round(vx_)));                   // 41
    out.push_back(static_cast<int32_t>(std::clamp(ultDarkenTimer_ / 1.2f, 0.0f, 1.0f) * 100.0f)); // 42

    int32_t bossWeakMs = 0;
    for (const auto& e : entities_) {
        if ((e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN || e.type == ENT_BOSS_WOLF_GOD) && e.alive) {
            bossWeakMs = static_cast<int32_t>(e.weakenedTimer * 1000);
            break;
        }
    }
    out.push_back(bossWeakMs);                                              // 43

    // 1. Entities (11 ints each)
    int32_t visEnts = 0;
    for (const auto& e : entities_) {
        if (e.alive || e.deathTimer > 0.0f) visEnts++;
    }
    out.push_back(visEnts);
    for (const auto& e : entities_) {
        if (!e.alive && e.deathTimer <= 0.0f) continue;
        int32_t flags = 0;
        if (e.stunTimer > 0.0f) flags |= 1;
        if (e.burnTimer > 0.0f) flags |= 2;
        if (e.weakenedTimer > 0.0f) flags |= 4;
        if (e.hurtTimer > 0.0f) flags |= 8;
        if (!e.alive) flags |= 16;
        if (e.state == AI_TELEGRAPH || e.state == AI_ULT_CHARGE) flags |= 32;
        if ((e.type == ENT_BOSS_SPIDER_QUEEN && spiderQueenArenaTriggered_) || (e.type == ENT_BOSS_ANCIENT_GUARDIAN && ancientGuardianArenaTriggered_) || (e.type == ENT_BOSS_WOLF_GOD && wolfGodArenaTriggered_)) flags |= 64;
        if (e.guardTimer > 0.0f || e.state == AI_GUARD) flags |= 128;
        out.push_back(e.id);
        out.push_back(e.type);
        out.push_back(static_cast<int32_t>(std::round(e.x)));
        out.push_back(static_cast<int32_t>(std::round(e.y)));
        out.push_back(e.facing);
        out.push_back(e.hp);
        out.push_back(e.maxHp);
        out.push_back(e.state);
        int32_t packedPhase = e.phase;
        if (e.type == ENT_BOSS_ANCIENT_GUARDIAN) {
            packedPhase = (e.phase & 0x0F) | ((e.comboStage & 0x03) << 4);
        }
        out.push_back(packedPhase);
        out.push_back(e.activeSkillId);
        out.push_back(flags);
    }

    // 2. Projectiles (5 ints each)
    out.push_back(static_cast<int32_t>(projectiles_.size()));
    for (const auto& p : projectiles_) {
        out.push_back(static_cast<int32_t>(std::round(p.x)));
        out.push_back(static_cast<int32_t>(std::round(p.y)));
        int32_t packedColor = p.color;
        if ((p.kind == PROJ_PUPPET_CORD || p.kind == PROJ_GUARDIAN_CHAIN || p.kind == PROJ_WOLF_GOD_CHAIN) && p.ownerId >= 0) {
            int32_t dx = std::clamp(static_cast<int32_t>(std::round(p.x - p.originX)), -1023, 1023);
            int32_t dy = std::clamp(static_cast<int32_t>(std::round(p.y - p.originY)), -511, 511);
            packedColor = static_cast<int32_t>(0xC0000000u | (static_cast<uint32_t>(dx + 1024) << 11) | static_cast<uint32_t>(dy + 512));
        }
        out.push_back(packedColor);
        out.push_back(p.kind);
        out.push_back(static_cast<int32_t>(std::round(p.vx)));
    }

    // 3. Popups (4 ints each)
    out.push_back(static_cast<int32_t>(popups_.size()));
    for (const auto& pp : popups_) {
        out.push_back(static_cast<int32_t>(std::round(pp.x)));
        out.push_back(static_cast<int32_t>(std::round(pp.y)));
        out.push_back(pp.value);
        out.push_back(pp.kind);
    }

    // 4. Particles (4 ints each)
    out.push_back(static_cast<int32_t>(particles_.size()));
    for (const auto& pt : particles_) {
        out.push_back(static_cast<int32_t>(std::round(pt.x)));
        out.push_back(static_cast<int32_t>(std::round(pt.y)));
        out.push_back(static_cast<int32_t>(std::round(pt.size)));
        out.push_back(pt.color);
    }

    // 5. Shadow Clones (4 ints each)
    out.push_back(static_cast<int32_t>(skills_.clones.size()));
    for (const auto& cl : skills_.clones) {
        out.push_back(static_cast<int32_t>(std::round(cl.x)));
        out.push_back(static_cast<int32_t>(std::round(cl.y)));
        out.push_back(cl.facing);
        out.push_back(cl.animState);
    }

    // 6. Afterimages (5 ints each)
    out.push_back(static_cast<int32_t>(afterimages_.size()));
    for (const auto& af : afterimages_) {
        out.push_back(static_cast<int32_t>(std::round(af.x)));
        out.push_back(static_cast<int32_t>(std::round(af.y)));
        out.push_back(af.facing);
        out.push_back(af.animState);
        out.push_back((static_cast<int32_t>(std::clamp(af.alpha, 0.0f, 1.0f) * 255.0f) << 24) | (af.colorTint & 0x00FFFFFF));
    }

    // 7. Combat VFX (5 ints each)
    out.push_back(static_cast<int32_t>(vfxList_.size()));
    for (const auto& v : vfxList_) {
        int32_t pct = static_cast<int32_t>(std::clamp(v.timer / std::max(0.01f, v.duration), 0.0f, 0.99f) * 100.0f);
        out.push_back(v.kind);
        out.push_back(static_cast<int32_t>(std::round(v.x)));
        out.push_back(static_cast<int32_t>(std::round(v.y)));
        out.push_back(v.facing);
        out.push_back(pct);
    }

    // 8. Boss Danger Zones (5 ints each)
    out.push_back(static_cast<int32_t>(dangerZones_.size()));
    for (const auto& dz : dangerZones_) {
        int32_t pct = static_cast<int32_t>(std::clamp(1.0f - (dz.timer / std::max(0.01f, dz.maxTimer)), 0.0f, 1.0f) * 100.0f);
        out.push_back(static_cast<int32_t>(std::round(dz.x0)));
        out.push_back(static_cast<int32_t>(std::round(dz.x1)));
        out.push_back(static_cast<int32_t>(std::round(dz.y)));
        out.push_back(pct);
        out.push_back(dz.isUlt ? 1 : 0);
    }

    // 9. Loot Orbs (3 ints each)
    out.push_back(static_cast<int32_t>(lootOrbs_.size()));
    for (const auto& o : lootOrbs_) {
        out.push_back(static_cast<int32_t>(std::round(o.x)));
        out.push_back(static_cast<int32_t>(std::round(o.y)));
        out.push_back(o.kind);
    }
}


// ============================================================================
// RPG Inventory, Equipment, Stats, Enhancement, Migration & JSON Sync (3.5B5)
// ============================================================================

namespace {
std::string escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else out.push_back(c);
    }
    return out;
}

bool jGetStr(const std::string& obj, const char* key, std::string& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = obj.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    size_t end = pos + 1;
    std::string r;
    while (end < obj.size() && obj[end] != '"') {
        if (obj[end] == '\\' && end + 1 < obj.size()) end++;
        r.push_back(obj[end++]);
    }
    if (end >= obj.size()) return false;
    out = r;
    return true;
}

bool jGetInt(const std::string& obj, const char* key, int32_t& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) pos++;
    char* ep = nullptr;
    long v = std::strtol(obj.c_str() + pos, &ep, 10);
    if (ep == obj.c_str() + pos) return false;
    out = static_cast<int32_t>(v);
    return true;
}

bool jGetBool(const std::string& obj, const char* key, bool& out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = obj.find(needle);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) pos++;
    if (obj.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (obj.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

std::vector<std::string> jSplitArrayObjects(const std::string& src, const char* key) {
    std::vector<std::string> res;
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = src.find(needle);
    if (pos == std::string::npos) return res;
    pos = src.find('[', pos + needle.size());
    if (pos == std::string::npos) return res;
    int depth = 0;
    bool inStr = false;
    size_t st = std::string::npos;
    for (size_t i = pos + 1; i < src.size(); ++i) {
        char c = src[i];
        if (c == '"' && (i == 0 || src[i - 1] != '\\')) { inStr = !inStr; continue; }
        if (inStr) continue;
        if (c == '{') { if (depth == 0) st = i; depth++; }
        else if (c == '}') {
            depth--;
            if (depth == 0 && st != std::string::npos) {
                res.push_back(src.substr(st, i - st + 1));
                st = std::string::npos;
            }
        } else if (c == ']' && depth == 0) break;
    }
    return res;
}
} // namespace

bool ExpansionEngine::loadRpgConfigsJson(const std::string& itemsJson, const std::string& equipJson,
                                         const std::string& setsJson, const std::string& enhanceJson,
                                         const std::string& lootJson) {
    bool ok = true;
    if (!itemsJson.empty()) ok &= itemDb_.loadItemsJson(itemsJson);
    if (!equipJson.empty()) ok &= itemDb_.loadEquipmentJson(equipJson);
    if (!setsJson.empty()) ok &= itemDb_.loadSetsJson(setsJson);
    if (!enhanceJson.empty()) ok &= enhancement_.loadEnhancementJson(enhanceJson);
    if (!lootJson.empty()) ok &= loot_.loadLootTablesJson(lootJson);
    refreshCharacterStats(false);
    return ok;
}

void ExpansionEngine::grantStarterGearIfEmpty() {
    if (!equipment_.isOccupied(SLOT_WEAPON) && inventory_.usedSlots() == 0) {
        InventoryItem starter;
        starter.uid = inventory_.allocUid();
        starter.itemId = "eq_wpn_katana";
        starter.qty = 1;
        starter.enhanceLevel = 0;
        starter.locked = false;
        starter.isNew = false;
        equipment_.setSlotDirect(SLOT_WEAPON, starter);

#if !defined(NS3_UNIFIED_ECONOMY_QA)
        if (hpPotions_ > 0) inventory_.addItem(itemDb_, "pot_hp_small", hpPotions_, 0, false, false);
        if (mpPotions_ > 0) inventory_.addItem(itemDb_, "pot_mp_small", mpPotions_, 0, false, false);
#endif
        inventory_.markAllSeen();
    }
}

void ExpansionEngine::syncPotionCountsFromInventory() {
    int32_t hpCnt = inventory_.countById("pot_hp_small") + inventory_.countById("pot_hp_large") +
                    inventory_.countById("ns3_pot_hp_small") + inventory_.countById("ns3_pot_hp_medium") +
                    inventory_.countById("ns3_pot_hp_large");
    int32_t mpCnt = inventory_.countById("pot_mp_small") + inventory_.countById("pot_mp_large") +
                    inventory_.countById("ns3_pot_mp_small") + inventory_.countById("ns3_pot_mp_medium") +
                    inventory_.countById("ns3_pot_mp_large");
    if (hpCnt > 0 || inventory_.usedSlots() > 0) hpPotions_ = hpCnt;
    if (mpCnt > 0 || inventory_.usedSlots() > 0) mpPotions_ = mpCnt;
}

void ExpansionEngine::applyUnifiedPotionResult(int32_t newHp, int32_t newMp, const std::string& consumedId,
                                               int32_t totalHpPots, int32_t totalMpPots) {
    int32_t clampedHp = std::clamp(newHp, 0, maxHp_);
    int32_t clampedMp = std::clamp(newMp, 0, maxMp_);
    if (clampedHp > hp_) {
        spawnPopup(px_, py_ - 30.0f, clampedHp - hp_, POPUP_HEAL);
    }
    if (clampedMp > mp_) {
        spawnPopup(px_, py_ - 30.0f, clampedMp - mp_, POPUP_MP_RESTORE);
    }
    hp_ = clampedHp;
    mp_ = clampedMp;
    if (!consumedId.empty() && inventory_.countById(consumedId) > 0) {
        inventory_.consumeById(consumedId, 1);
    }
    if (totalHpPots >= 0) hpPotions_ = totalHpPots;
    if (totalMpPots >= 0) mpPotions_ = totalMpPots;
}

void ExpansionEngine::refreshCharacterStats(bool allowFullHeal) {
    statsSummary_ = CharacterStatsCalculator::recompute(
        level_, weaponIdx_, baseMaxHp_, baseMaxMp_, balance_, heroStatus_, itemDb_, equipment_);
    maxHp_ = statsSummary_.totalMaxHp;
    maxMp_ = statsSummary_.totalMaxMp;
    if (allowFullHeal) {
        hp_ = maxHp_;
        mp_ = maxMp_;
    } else {
        // Strict rule: never grant free HP/MP heal on equip/unequip swap!
        hp_ = std::min(hp_, maxHp_);
        mp_ = std::min(mp_, maxMp_);
    }
}

void ExpansionEngine::applyRetroactiveMigrationIfNeeded() {
    bool grantedAny = false;
    if (chestOpened_ && !chestItemsGranted_) {
        chestItemsGranted_ = true;
        auto rewards = loot_.getChest8001Rewards();
        for (const auto& r : rewards) {
            inventory_.addItem(itemDb_, r.itemId, r.qty, 0, false, true);
            recentRewards_.push_back(r);
        }
        recentRewardSource_ = "migration";
        grantedAny = true;
    }
    if (bossDefeated_ && !bossFirstKillLootGranted_) {
        bossFirstKillLootGranted_ = true;
        auto rewards = loot_.getBossFirstKillRewards();
        for (const auto& r : rewards) {
            inventory_.addItem(itemDb_, r.itemId, r.qty, 0, false, true);
            recentRewards_.push_back(r);
        }
        if (recentRewardSource_.empty()) recentRewardSource_ = "migration";
        grantedAny = true;
    }
    // 3.5B6F Fix3: One-time retroactive compensation for legacy saves that already opened
    // Map 108 (8201-8206) or Map 109 (8301, 8302, 8304, 8305) chests when potion IDs were invalid.
    struct Fix3ChestComp { int32_t chestId; const char* item1; const char* item2; };
    static const Fix3ChestComp kFix3Comps[] = {
        {8201, "pot_hp_large", "pot_mp_large"},
        {8202, "pot_hp_small", nullptr},
        {8203, "pot_mp_large", nullptr},
        {8204, "pot_hp_large", "pot_mp_large"},
        {8205, "pot_hp_large", nullptr},
        {8206, "pot_hp_large", "pot_mp_large"},
        {8301, "pot_hp_small", nullptr},
        {8302, "pot_mp_large", nullptr},
        {8304, "pot_mp_large", nullptr},
        {8305, "pot_hp_small", nullptr},
    };
    for (const auto& comp : kFix3Comps) {
        const std::string key = "fix3_chest_pot_" + std::to_string(comp.chestId);
        if (world_.progress().isChestOpened(comp.chestId) && world_.progress().solvedMechanisms().count(key) == 0) {
            world_.progress().solvedMechanismsMutable().insert(key);
            const char* items[2] = {comp.item1, comp.item2};
            for (const char* iid : items) {
                if (!iid) continue;
                inventory_.addItem(itemDb_, iid, 1, 0, false, true);
                DroppedItem di; di.itemId = iid; di.qty = 1;
                recentRewards_.push_back(di);
            }
            if (recentRewardSource_.empty()) recentRewardSource_ = "migration";
            grantedAny = true;
        }
    }
    if (grantedAny) {
        syncPotionCountsFromInventory();
        refreshCharacterStats(false);
    }
}

bool ExpansionEngine::equipInventoryItem(int32_t uid) {
    if (!equipment_.equipFromInventory(itemDb_, inventory_, uid)) return false;
    refreshCharacterStats(false);
    return true;
}

bool ExpansionEngine::unequipSlot(int32_t slot) {
    if (!equipment_.unequipToInventory(itemDb_, inventory_, slot)) return false;
    refreshCharacterStats(false);
    return true;
}

bool ExpansionEngine::useInventoryItem(int32_t uid) {
    InventoryItem* item = inventory_.findByUid(uid);
    if (!item) return false;
    const ItemDef* def = itemDb_.find(item->itemId);
    if (!def) return false;

    if (def->category == CAT_EQUIPMENT) {
        return equipInventoryItem(uid);
    }
    if (def->category == CAT_SCROLL && def->passiveId == "anh_nguyet_tram") {
        if (passiveAnhNguyetTram_) return false;
        passiveAnhNguyetTram_ = true;
        inventory_.removeByUid(uid, 1);
        return true;
    }
    if (def->category == CAT_CONSUMABLE) {
        bool used = false;
        if (def->hpRestore > 0 && hp_ < maxHp_) {
            hp_ = std::min(maxHp_, hp_ + def->hpRestore);
            spawnPopup(px_, py_ - 34.0f, def->hpRestore, POPUP_HEAL);
            used = true;
        }
        if (def->mpRestore > 0 && mp_ < maxMp_) {
            mp_ = std::min(maxMp_, mp_ + def->mpRestore);
            spawnPopup(px_, py_ - 34.0f, def->mpRestore, POPUP_MP_RESTORE);
            used = true;
        }
        if (used) {
            inventory_.removeByUid(uid, 1);
            syncPotionCountsFromInventory();
        }
        return used;
    }
    return false;
}

EnhanceResult ExpansionEngine::enhanceEquipment(bool isEquipped, int32_t targetId) {
    EnhanceResult res = enhancement_.enhanceItem(
        itemDb_, inventory_, equipment_, isEquipped, targetId, money_, [this]() { return nextRand01(); });
    if (res.succeeded) {
        refreshCharacterStats(false);
    }
    return res;
}

SalvageResult ExpansionEngine::salvageInventoryItem(int32_t uid) {
    return enhancement_.salvageItem(itemDb_, inventory_, uid, money_);
}

bool ExpansionEngine::toggleItemLock(bool isEquipped, int32_t targetId) {
    if (isEquipped) return equipment_.toggleSlotLock(targetId);
    return inventory_.toggleLock(itemDb_, targetId);
}

void ExpansionEngine::sortInventory() {
    inventory_.sortItems(itemDb_);
}

int32_t ExpansionEngine::claimPendingRewards() {
    int32_t n = inventory_.claimPendingRewards(itemDb_);
    if (n > 0) syncPotionCountsFromInventory();
    return n;
}

void ExpansionEngine::getEquipmentVisualState(int32_t out6[6]) const {
    out6[0] = equipment_.weaponVisualCode(itemDb_);
    out6[1] = equipment_.cloakVisualCode(itemDb_);
    out6[2] = equipment_.weaponEnhanceLevel();
    out6[3] = equipment_.hasLegendaryAura(itemDb_) ? 1 : 0;
    out6[4] = showEquipmentVisuals_ ? 1 : 0;
    out6[5] = static_cast<int32_t>(recentRewards_.size() + inventory_.pendingRewards().size());
}

std::string ExpansionEngine::exportRpgStateJson() const {
    std::ostringstream oss;
    oss << "{";
    oss << "\"schemaVersion\":2,";
    // The main save includes equipped bonuses. Restore raw caps before recalculation.
    oss << "\"baseHpCap\":" << baseMaxHp_ << ",\"baseMpCap\":" << baseMaxMp_ << ",";
    oss << "\"chestItemsGranted\":" << (chestItemsGranted_ ? "true" : "false") << ",";
    oss << "\"bossFirstKillLootGranted\":" << (bossFirstKillLootGranted_ ? "true" : "false") << ",";
    oss << "\"passiveAnhNguyetTram\":" << (passiveAnhNguyetTram_ ? "true" : "false") << ",";
    oss << "\"showEquipmentVisuals\":" << (showEquipmentVisuals_ ? "true" : "false") << ",";
    oss << "\"nextUid\":" << inventory_.nextUid() << ",";

    oss << "\"equipped\":[";
    bool firstEq = true;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const InventoryItem* it = equipment_.getSlot(s);
        if (!it) continue;
        if (!firstEq) oss << ",";
        firstEq = false;
        oss << "{\"slot\":" << s
            << ",\"uid\":" << it->uid
            << ",\"id\":\"" << escapeJson(it->itemId) << "\""
            << ",\"enh\":" << it->enhanceLevel
            << ",\"lock\":" << (it->locked ? "true" : "false")
            << ",\"inv\":" << it->investedStones << "}";
    }
    oss << "],";

    oss << "\"inventory\":[";
    const auto& items = inventory_.items();
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& it = items[i];
        oss << "{\"uid\":" << it.uid
            << ",\"id\":\"" << escapeJson(it.itemId) << "\""
            << ",\"qty\":" << it.qty
            << ",\"enh\":" << it.enhanceLevel
            << ",\"lock\":" << (it.locked ? "true" : "false")
            << ",\"new\":" << (it.isNew ? "true" : "false")
            << ",\"inv\":" << it.investedStones << "}";
    }
    oss << "],";

    oss << "\"pending\":[";
    const auto& pend = inventory_.pendingRewards();
    for (size_t i = 0; i < pend.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"id\":\"" << escapeJson(pend[i].itemId) << "\",\"qty\":" << pend[i].qty
            << ",\"enh\":" << pend[i].enhanceLevel << "}";
    }
    oss << "]}";
    return oss.str();
}

bool ExpansionEngine::importRpgStateJson(const std::string& jsonText) {
    if (jsonText.empty()) {
        applyRetroactiveMigrationIfNeeded();
        return false;
    }
    int32_t schema = 1;
    jGetInt(jsonText, "schemaVersion", schema);
    if (schema < 2) {
        applyRetroactiveMigrationIfNeeded();
        return true;
    }

    inventory_.clear();
    equipment_.clear();

    jGetBool(jsonText, "chestItemsGranted", chestItemsGranted_);
    jGetBool(jsonText, "bossFirstKillLootGranted", bossFirstKillLootGranted_);
    jGetBool(jsonText, "passiveAnhNguyetTram", passiveAnhNguyetTram_);
    jGetBool(jsonText, "showEquipmentVisuals", showEquipmentVisuals_);
    int32_t nUid = 1001;
    if (jGetInt(jsonText, "nextUid", nUid)) inventory_.setNextUid(nUid);

    for (const auto& obj : jSplitArrayObjects(jsonText, "equipped")) {
        int32_t slot = -1;
        InventoryItem it;
        if (!jGetInt(obj, "slot", slot) || slot < 0 || slot >= SLOT_COUNT) continue;
        if (!jGetStr(obj, "id", it.itemId) || !itemDb_.find(it.itemId)) continue;
        jGetInt(obj, "uid", it.uid);
        jGetInt(obj, "enh", it.enhanceLevel);
        jGetBool(obj, "lock", it.locked);
        jGetInt(obj, "inv", it.investedStones);
        it.qty = 1;
        it.isNew = false;
        equipment_.setSlotDirect(slot, it);
        inventory_.setNextUid(it.uid + 1);
    }

    for (const auto& obj : jSplitArrayObjects(jsonText, "inventory")) {
        InventoryItem it;
        if (!jGetStr(obj, "id", it.itemId) || !itemDb_.find(it.itemId)) continue;
        jGetInt(obj, "uid", it.uid);
        jGetInt(obj, "qty", it.qty);
        jGetInt(obj, "enh", it.enhanceLevel);
        jGetBool(obj, "lock", it.locked);
        jGetBool(obj, "new", it.isNew);
        jGetInt(obj, "inv", it.investedStones);
        if (it.qty <= 0) it.qty = 1;
        const ItemDef* idef = itemDb_.find(it.itemId);
        inventory_.insertExistingItem(it, idef && idef->category == CAT_QUEST);
    }

    for (const auto& obj : jSplitArrayObjects(jsonText, "pending")) {
        PendingReward pr;
        if (!jGetStr(obj, "id", pr.itemId) || !itemDb_.find(pr.itemId)) continue;
        jGetInt(obj, "qty", pr.qty);
        jGetInt(obj, "enh", pr.enhanceLevel);
        if (pr.qty <= 0) pr.qty = 1;
        inventory_.pendingRewardsMutable().push_back(pr);
    }

    int32_t rawHp = 0, rawMp = 0;
    if (jGetInt(jsonText, "baseHpCap", rawHp) && rawHp >= 120) baseMaxHp_ = rawHp;
    if (jGetInt(jsonText, "baseMpCap", rawMp) && rawMp >= 80) baseMaxMp_ = rawMp;
    applyRetroactiveMigrationIfNeeded();
    grantStarterGearIfEmpty();
    syncPotionCountsFromInventory();
    refreshCharacterStats(false);
    return true;
}

std::string ExpansionEngine::exportStatsJson() const {
    CharacterStatsSummary s = CharacterStatsCalculator::recompute(
        level_, weaponIdx_, baseMaxHp_, baseMaxMp_, balance_, heroStatus_, itemDb_, equipment_);
    std::ostringstream oss;
    oss << "{";
    oss << "\"level\":" << level_ << ",";
    oss << "\"hp\":" << hp_ << ",\"maxHp\":" << s.totalMaxHp << ",\"baseMaxHp\":" << s.baseMaxHp << ",\"equipHp\":" << s.equipHp << ",";
    oss << "\"mp\":" << mp_ << ",\"maxMp\":" << s.totalMaxMp << ",\"baseMaxMp\":" << s.baseMaxMp << ",\"equipMp\":" << s.equipMp << ",";
    oss << "\"atk\":" << s.totalAtk << ",\"baseAtk\":" << s.baseAtk << ",\"equipAtk\":" << s.equipAtk << ",";
    oss << "\"def\":" << s.totalDef << ",\"baseDef\":" << s.baseDef << ",\"equipDef\":" << s.equipDef << ",";
    oss << "\"critPct\":" << static_cast<int32_t>(std::round(s.critRate * 100.0f)) << ",";
    oss << "\"critDmgPct\":" << static_cast<int32_t>(std::round(s.critDamage * 100.0f)) << ",";
    oss << "\"aspdPct\":" << static_cast<int32_t>(std::round(s.equipAspdBonus * 100.0f)) << ",";
    oss << "\"mspdPct\":" << static_cast<int32_t>(std::round(s.equipMspdBonus * 100.0f)) << ",";
    oss << "\"dodgePct\":" << static_cast<int32_t>(std::round(s.dodgeRate * 100.0f)) << ",";
    oss << "\"lifestealPct\":" << static_cast<int32_t>(std::round(s.equipLifesteal * 100.0f)) << ",";
    oss << "\"skillDmgPct\":" << static_cast<int32_t>(std::round(s.skillDamageBonus * 100.0f)) << ",";
    oss << "\"bloodMoonSetCount\":" << s.bloodMoonSetCount << ",";
    oss << "\"bloodMoonSetActive\":" << (s.bloodMoonSetActive ? "true" : "false") << ",";
    oss << "\"combatPower\":" << s.combatPower << ",";
    oss << "\"money\":" << money_ << ",";
    oss << "\"stones\":" << inventory_.countById("mat_blood_stone") << ",";
    oss << "\"bagUsed\":" << inventory_.usedSlots() << ",\"bagMax\":" << InventorySystem::MAX_SLOTS << ",";
    oss << "\"pendingCount\":" << inventory_.pendingRewards().size() << ",";
    oss << "\"passiveAnhNguyet\":" << (passiveAnhNguyetTram_ ? "true" : "false") << ",";
    oss << "\"showVisuals\":" << (showEquipmentVisuals_ ? "true" : "false") << ",";
    oss << "\"wpnVis\":" << equipment_.weaponVisualCode(itemDb_) << ",";
    oss << "\"clkVis\":" << equipment_.cloakVisualCode(itemDb_) << ",";
    oss << "\"wpnEnh\":" << equipment_.weaponEnhanceLevel() << ",";
    oss << "\"legAura\":" << (equipment_.hasLegendaryAura(itemDb_) ? "true" : "false");
    oss << "}";
    return oss.str();
}

std::string ExpansionEngine::consumeRecentRewardsJson() {
    if (recentRewards_.empty()) return "";
    std::ostringstream oss;
    oss << "{\"source\":\"" << escapeJson(recentRewardSource_) << "\",\"items\":[";
    for (size_t i = 0; i < recentRewards_.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& r = recentRewards_[i];
        const ItemDef* d = itemDb_.find(r.itemId);
        oss << "{\"id\":\"" << escapeJson(r.itemId) << "\""
            << ",\"name\":\"" << escapeJson(d ? d->name : r.itemId) << "\""
            << ",\"icon\":\"" << escapeJson(d ? d->icon : "mat_blood_stone") << "\""
            << ",\"rarity\":" << (d ? d->rarity : 0)
            << ",\"qty\":" << r.qty << "}";
    }
    oss << "]}";
    recentRewards_.clear();
    recentRewardSource_.clear();
    return oss.str();
}


// =========================================================================
// World Engine & Akane Shop Implementation (v0.7 Dot 3.5B6A)
// =========================================================================

void ExpansionEngine::clearTransientCombatObjects() {
    projectiles_.clear();
    dangerZones_.clear();
    vfxList_.clear();
    afterimages_.clear();
    lootOrbs_.clear();
    popups_.clear();
    particles_.clear();
    skills_.clones.clear();
    hitStopTimer_ = 0.0f;
    slowMoTimer_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeOffX_ = 0.0f;
    shakeOffY_ = 0.0f;
    ultDarkenTimer_ = 0.0f;
}

bool ExpansionEngine::loadWorldManifestJson(const std::string& jsonText) {
    return world_.loadWorldManifestJson(jsonText);
}

bool ExpansionEngine::registerWorldMapJson(const std::string& jsonText) {
    return world_.registerMapJson(jsonText);
}

bool ExpansionEngine::loadAkaneShopJson(const std::string& jsonText) {
    return world_.loadShopJson(jsonText);
}

bool ExpansionEngine::enterWorldMap(int32_t mapId, const std::string& targetPortalId) {
    // Only the entrance map can reopen the legacy route. Keep the live hero and RPG state.
    if (mapId == 100 && mapId_ == 101 && targetPortalId == "route_switch" && px_ <= 220 && heroDeadState_ == 0) {
        ExpansionEngine legacy;
        legacy.initDefaultBloodForest();
        if (!legacyMapJson_.empty() && !legacy.loadMapFromJson(legacyMapJson_)) return false;
        world_.setWorldMode(false);
        world_.transition().reset();
        clearTransientCombatObjects();
        mapId_ = 100;
        worldW_ = legacy.worldW_; groundY_ = legacy.groundY_;
        spawnX_ = legacy.spawnX_; spawnY_ = legacy.spawnY_;
        terrain_.swap(legacy.terrain_); platforms_.swap(legacy.platforms_);
        shrines_.swap(legacy.shrines_); zones_.swap(legacy.zones_); entities_.swap(legacy.entities_);
        worldH_ = 240.0f; camY_ = 0.0f; multiLayer_ = false;
        spiderQueenArenaTriggered_ = false; ancientGuardianArenaTriggered_ = false; wolfGodArenaTriggered_ = false; wolfGodPillarCracked_ = false; standingDynPlatIdx_ = -1;
        terrainCol_.clear(); platSys_.clear(); hazardSys_.clear(); mechSys_.clear();
        px_ = spawnX_; py_ = groundAt(px_); camX_ = vx_ = vy_ = 0;
        onGround_ = true; doubleJumpReady_ = true; airDashesUsed_ = 0;
        respawnX_ = legacy.respawnX_; respawnY_ = legacy.respawnY_;
        bossPhase_ = 1;
        if (bossDefeated_) for (auto& e : entities_) if (e.type == ENT_MINI_BOSS_WOLF) {
            e.alive=false; e.hp=0; e.state=AI_DEAD; e.rewardGranted=true;
        }
        rescaleAllEntities(); clearInputs(); return true;
    }
    if (!canEnterMap(mapId)) return false;
    if (!world_.setCurrentMap(mapId)) return false;

    const auto& m = world_.currentMap();
    mapId_ = m.mapId;
    worldW_ = m.width;
    groundY_ = m.groundY;
    spawnX_ = m.spawnX;
    spawnY_ = m.spawnY;
    terrain_ = m.terrain;
    platforms_ = m.platforms;
    shrines_.clear();
    for (const auto& sh : m.shrines) shrines_.push_back({sh.x, sh.y});
    zones_.clear();
    zones_.push_back({1, 0.0f, worldW_});

    // Clear old projectiles, danger zones, clones & VFX — preserve HP/MP/Rage/Level/EXP/Xu/Inventory/Cooldowns/Buffs!
    clearTransientCombatObjects();

    float arriveX = m.spawnX;
    float arriveY = m.spawnY;
    world_.portals().resolveArrival(m, targetPortalId, arriveX, arriveY);
    px_ = std::clamp(arriveX, 32.0f, worldW_ - 32.0f);
    py_ = arriveY;
    vx_ = 0.0f;
    vy_ = 0.0f;
    onGround_ = true;
    doubleJumpReady_ = true;
    airDashesUsed_ = 0;
    camX_ = std::clamp(px_ - viewW_ * 0.35f, 0.0f, std::max(0.0f, worldW_ - viewW_));
    clearInputs();

    // 3.5B6B Multi-Layer Subsystems Setup
    worldH_ = (m.height > 0.0f) ? m.height : 240.0f;
    multiLayer_ = m.multiLayer;
    spiderQueenArenaTriggered_ = false;
    ancientGuardianArenaTriggered_ = false;
    standingDynPlatIdx_ = -1;
    behindWaterfall_ = false;
    toxicMistRatio_ = 0.0f;
    deepWaterRecoverCd_ = 0.0f;
    if (multiLayer_) {
        terrainCol_.clear();
        terrainCol_.setWorldBounds(worldW_, worldH_, true);
        terrainCol_.setSolids(m.solids);
        terrainCol_.setPlatforms(m.platforms);
        platSys_.load(m.movingPlatforms);
        platSys_.fillCollisionRects(dynPlatBuf_);
        hazardSys_.load(m.hazards);
        mechSys_.load(m.mechanisms,
                      world_.progress().brokenCocoons(),
                      world_.progress().openedShortcuts(),
                      world_.progress().solvedMechanisms(),
                      world_.progress().caveMirrorAngles(),
                      world_.progress().hasSpiritSeal());
        syncMechanismSolids();
        vcam_.reset(px_, py_, viewW_, 240.0f, worldW_, worldH_);
        camX_ = vcam_.x();
        camY_ = vcam_.y();
    } else {
        terrainCol_.clear();
        platSys_.clear();
        hazardSys_.clear();
        mechSys_.clear();
        dynPlatBuf_.clear();
        camY_ = 0.0f;
    }

    // Spawn entities strictly from this map's SpawnManager (Map 102 safeZone = 0 mobs!)
    SpawnManager::spawnForMap(m, currentHeroStats(), maxHp_, balance_, entities_);
    if (mapId_ == 104 && world_.progress().solvedMechanisms().count("guardian_spider_104_defeated") > 0) {
        for (auto& e : entities_) {
            if (e.type == ENT_MOB_GUARDIAN_SPIDER) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
    }
    if (mapId_ == 105 && world_.progress().isSpiderQueenDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_BOSS_SPIDER_QUEEN) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
    }
    if (mapId_ == 109 && world_.progress().isAncientGuardianDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_BOSS_ANCIENT_GUARDIAN) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
    }
    if (mapId_ == 110 && world_.progress().isVaultWardenDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_ELITE_VAULT_WARDEN) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
    }
    if (mapId_ == 111 && world_.progress().isBlizzardSwordsmanDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_ELITE_BLIZZARD_SWORDSMAN) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
    }
    if (mapId_ == 112 && world_.progress().isWolfGodDefeated()) {
        for (auto& e : entities_) {
            if (e.type == ENT_BOSS_WOLF_GOD) {
                e.alive = false; e.hp = 0; e.state = AI_DEAD; e.rewardGranted = true;
            }
        }
        tryGrantWolfGodReward();
    }
    world_.progress().setSafePos(mapId_, px_, py_);

    // Anti-teleport-loop portal cooldown
    world_.portals().resetCooldown(0.65f);
    world_.transition().notifyLoadCommitted(m.name, m.subtitle);
    if (quests_.isLoaded()) quests_.onEnterMap(mapId_, world_.progress());
    return true;
}

bool ExpansionEngine::beginMapTransition(int32_t targetMapId, const std::string& targetPortalId, const std::string& destName) {
    // Preserve rollback and missing-map diagnostics for existing routes.
    if (targetMapId >= 111 && !canEnterMap(targetMapId)) return false;
    const bool started = world_.transition().begin(mapId_, targetMapId, targetPortalId, destName);
#if defined(NS3_UNIFIED_AUDIO_QA) && NS3_UNIFIED_AUDIO_QA == 1
    if (started) {
        ns3_audio40k2_clear_transient_c();
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_SCENE_TRANSITION, targetMapId, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
        ns3_audio40k2_push_event_c(ns3::audio40k2::EVT_BGM_MAP_CHANGE, targetMapId, 0, static_cast<int64_t>(envTimeSec_ * 1000.0f), 0);
    }
#endif
    return started;
}

std::string ExpansionEngine::nearestInteractLabel() const {
    if (!world_.isWorldMode()) {
        int32_t h = nearestInteractHint();
        if (h == 1) return "Về Làng";
        if (h == 2) return "Nói chuyện";
        if (h == 3) return "Mở Rương";
        if (h == 4) return "Bia Hồi Sinh";
        return "";
    }
    const auto& m = world_.currentMap();
    int32_t pIdx = world_.portals().findNearestPortal(m, px_, py_);
    if (pIdx >= 0) {
        const auto& pt = m.portals[static_cast<size_t>(pIdx)];
        if (isPortalEffectivelyLocked(pt)) return pt.label + " (Chưa mở)";
        return pt.label.empty() ? "Đi qua cổng" : ("Đi tới: " + pt.label);
    }
    if (multiLayer_) {
        std::string ml;
        if (mechSys_.hasNearbyInteractable(px_, py_, ml)) return ml;
    }
    for (const auto& n : m.npcs) {
        if (std::fabs(px_ - n.x) <= 46.0f && std::fabs(py_ - n.y) <= 42.0f) {
            if (n.role == "blacksmith") return "Lò rèn: " + n.name;
            if (n.role == "shop") return "Cửa hàng: " + n.name;
            return "Nói chuyện: " + n.name;
        }
    }
    for (const auto& ch : m.chests) {
        if (!world_.progress().isChestOpened(ch.id) && std::fabs(px_ - ch.x) <= 44.0f && std::fabs(py_ - ch.y) <= 38.0f) {
            return "Mở " + ch.name;
        }
    }
    for (const auto& sh : m.shrines) {
        if (std::fabs(px_ - sh.x) <= 44.0f && std::fabs(py_ - sh.y) <= 40.0f) {
            return sh.name.empty() ? "Bia Hồi Sinh" : sh.name;
        }
    }
    for (const auto& d : m.discoveries) {
        if (!world_.progress().isInteractableCompleted(d.id) && std::fabs(px_ - d.x) <= 44.0f && std::fabs(py_ - d.y) <= 38.0f) {
            return "Khám phá: " + d.name;
        }
    }
    return "";
}

ShopBuyResult ExpansionEngine::buyShopItem(const std::string& itemId) {
    ShopBuyResult res;
    res.itemId = itemId;
    const ShopOffer* found = nullptr;
    for (const auto& o : world_.akaneShop()) {
        if (o.itemId == itemId) { found = &o; break; }
    }
    if (!found) {
        res.reason = "not_in_shop";
        return res;
    }
    const ItemDef* def = itemDb_.find(found->itemId);
    if (!def || def->rarity >= RARITY_LEGENDARY) {
        res.reason = "invalid_item";
        return res;
    }
    if (money_ < found->price) {
        res.reason = "not_enough_xu";
        return res;
    }
    if (!inventory_.addItem(itemDb_, found->itemId, found->qty, 0, false, true)) {
        res.reason = "bag_full";
        return res;
    }
    money_ -= found->price;
    syncPotionCountsFromInventory();
    res.succeeded = true;
    res.xuSpent = found->price;
    res.reason = "ok";
    return res;
}

bool ExpansionEngine::previewShopOffer(const std::string& itemId, int32_t& outPrice, int32_t& outQty, std::string& outReason) const {
    const ShopOffer* found = nullptr;
    for (const auto& o : world_.akaneShop()) {
        if (o.itemId == itemId) { found = &o; break; }
    }
    if (!found) {
        outReason = "not_in_shop";
        return false;
    }
    const ItemDef* def = itemDb_.find(found->itemId);
    if (!def || def->rarity >= RARITY_LEGENDARY) {
        outReason = "invalid_item";
        return false;
    }
    outPrice = found->price;
    outQty = found->qty > 0 ? found->qty : 1;
    outReason = "ok";
    return true;
}

bool ExpansionEngine::canAcceptShopItem(const std::string& itemId, int32_t qty, std::string& outReason) const {
    const ItemDef* def = itemDb_.find(itemId);
    if (!def || def->rarity >= RARITY_LEGENDARY) {
        outReason = "invalid_item";
        return false;
    }
    if (qty <= 0) {
        outReason = "invalid_qty";
        return false;
    }
    InventorySystem dryRun = inventory_;
    if (!dryRun.addItem(itemDb_, itemId, qty, 0, false, true)) {
        outReason = "bag_full";
        return false;
    }
    outReason = "ok";
    return true;
}

ShopBuyResult ExpansionEngine::applyVerifiedShopPurchase(
    const std::string& itemId, int32_t qty, int32_t pricePaid, int64_t authoritativeNewXu) {
    ShopBuyResult res;
    res.itemId = itemId;
    if (!inventory_.addItem(itemDb_, itemId, qty > 0 ? qty : 1, 0, false, true)) {
        res.reason = "bag_full";
        return res;
    }
    money_ = authoritativeNewXu < 0 ? 0 : static_cast<int32_t>(authoritativeNewXu > 2000000000LL ? 2000000000LL : authoritativeNewXu);
    syncPotionCountsFromInventory();
    res.succeeded = true;
    res.xuSpent = pricePaid;
    res.reason = "ok";
    return res;
}

bool ExpansionEngine::applyLiveForgeMaterialDelta(int64_t newXu, int32_t bloodStonesConsumed) {
    if (bloodStonesConsumed > 0) {
        if (inventory_.countById("mat_blood_stone") < bloodStonesConsumed) {
            return false;
        }
        if (!inventory_.consumeById("mat_blood_stone", bloodStonesConsumed)) {
            return false;
        }
    }
    money_ = newXu < 0 ? 0 : static_cast<int32_t>(newXu > 2000000000LL ? 2000000000LL : newXu);
    syncPotionCountsFromInventory();
    return true;
}

void ExpansionEngine::queryLiveDifficultyGuards(
    bool& outInCombat, bool& outInBossFight, bool& outTransitioning, bool& outCutscene, bool& outHeroDead, int32_t& outMapId) const {
    outMapId = mapId_;
    outHeroDead = (heroDeadState_ != 0 || hp_ <= 0);
    outTransitioning = world_.transition().isActive();
    outCutscene = vcam_.isCutsceneActive();
    outInCombat = false;
    outInBossFight = false;
    for (const auto& e : entities_) {
        if (!e.alive) continue;
        const bool isBossEnt = (e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_SPIDER_QUEEN
            || e.type == ENT_BOSS_ANCIENT_GUARDIAN || e.type == ENT_BOSS_WOLF_GOD);
        if (isBossEnt) {
            outInBossFight = true;
            outInCombat = true;
        } else if (std::fabs(e.x - px_) <= 220.0f && std::fabs(e.y - py_) <= 140.0f) {
            outInCombat = true;
        }
    }
}

std::string ExpansionEngine::exportWorldProgressJson() const {
    return world_.progress().exportJson(mapId_);
}

bool ExpansionEngine::importWorldProgressJson(const std::string& jsonText) {
    // ExpansionHost restores world -> fields -> RPG. Only migrate after RPG
    // restoration, otherwise the bag reset erases compensation but leaves its flags.
    return world_.progress().importJson(jsonText);
}

std::string ExpansionEngine::exportWorldMapStateJson() const {
    return world_.exportWorldMapStateJson();
}

std::string ExpansionEngine::exportActiveMapStateJson() const {
    const auto& m = world_.currentMap();
    std::string out = "{\"mapId\":" + std::to_string(mapId_)
                    + ",\"worldMode\":" + std::string(world_.isWorldMode() ? "true" : "false")
                    + ",\"name\":\"" + m.name + "\""
                    + ",\"subtitle\":\"" + m.subtitle + "\""
                    + ",\"theme\":\"" + m.theme + "\""
                    + ",\"width\":" + std::to_string(static_cast<int32_t>(worldW_))
                    + ",\"safeZone\":" + std::string(m.safeZone ? "true" : "false")
                    + ",\"fadeAlpha\":" + std::to_string(static_cast<int32_t>(world_.transition().fadeAlpha() * 100.0f))
                    + ",\"bannerMs\":" + std::to_string(static_cast<int32_t>(world_.transition().bannerTimer() * 1000.0f))
                    + ",\"bannerTitle\":\"" + world_.transition().bannerTitle() + "\""
                    + ",\"bannerSubtitle\":\"" + world_.transition().bannerSubtitle() + "\""
                    + ",\"interactLabel\":\"" + nearestInteractLabel() + "\""
                    + ",\"activeNpcId\":\"" + activeNpcId_ + "\""
                    + ",\"lastNotice\":\"" + lastNoticeText_ + "\""
                    + ",\"openedChests\":[";
    bool first = true;
    for (int32_t cid : world_.progress().openedChests()) {
        if (!first) out += ",";
        out += std::to_string(cid);
        first = false;
    }
    out += "],\"completedDiscoveries\":[";
    first = true;
    for (const auto& did : world_.progress().completedInteractables()) {
        if (!first) out += ",";
        out += "\"" + did + "\"";
        first = false;
    }
    out += "]}";
    return out;
}

std::string ExpansionEngine::exportAkaneShopJson() const {
    std::string out = "{\"money\":" + std::to_string(money_)
                    + ",\"bagUsed\":" + std::to_string(inventory_.usedSlots())
                    + ",\"bagMax\":40"
                    + ",\"items\":[";
    for (size_t i = 0; i < world_.akaneShop().size(); ++i) {
        const auto& o = world_.akaneShop()[i];
        const ItemDef* d = itemDb_.find(o.itemId);
        if (i > 0) out += ",";
        out += "{\"itemId\":\"" + o.itemId + "\""
             + ",\"name\":\"" + (d ? d->name : o.itemId) + "\""
             + ",\"desc\":\"" + (d ? d->desc : "") + "\""
             + ",\"icon\":\"" + (d ? d->icon : o.itemId) + "\""
             + ",\"price\":" + std::to_string(o.price)
             + ",\"qty\":" + std::to_string(o.qty) + "}";
    }
    out += "]}";
    return out;
}


// ============================================================================
// Dot 3.5B6B: Multi-Layer Terrain, Vertical Camera, Mechanisms & Sub-Boss API
// ============================================================================

bool ExpansionEngine::canEnterMap(int32_t mapId) const {
    if (mapId == 112 && (!world_.progress().hasAllThreeSeals() || !world_.progress().isBlizzardSwordsmanDefeated())) return false;
    if (!world_.hasActiveMap(mapId)) return false;
    if (mapId == 111 && !world_.progress().hasAllThreeSeals()) return false;
    return true;
}

std::string ExpansionEngine::buildMissingSealsMessage() const {
    std::vector<std::string> missing;
    if (!world_.progress().hasPoisonSeal()) missing.push_back("Ấn Độc (Sào Huyệt Nhện - Map 105)");
    if (!world_.progress().hasSpiritSeal()) missing.push_back("Ấn Linh (Suối Linh Hồn - Map 107)");
    if (!world_.progress().hasBloodSeal())  missing.push_back("Ấn Huyết (Đền Phong Ấn - Map 109)");
    if (missing.empty()) return "Tam Ấn đã hợp nhất — có thể tiến lên Núi Huyết Nguyệt!";
    std::string msg = "Cổng Tam Ấn chưa mở — còn thiếu: ";
    for (size_t i = 0; i < missing.size(); ++i) {
        if (i > 0) msg += ", ";
        msg += missing[i];
    }
    msg += ".";
    return msg;
}

std::string ExpansionEngine::buildMissingMap112Message() const {
    std::vector<std::string> missing;
    if (!world_.progress().hasPoisonSeal()) missing.push_back("Ấn Độc (Map 105)");
    if (!world_.progress().hasSpiritSeal()) missing.push_back("Ấn Linh (Map 107)");
    if (!world_.progress().hasBloodSeal())  missing.push_back("Ấn Huyết (Map 109)");
    if (!world_.progress().isBlizzardSwordsmanDefeated()) missing.push_back("Hạ Kiếm Sĩ Tuyết Phong (Map 111)");
    if (missing.empty()) return "Cổng Lãnh Địa Sói Thần đã mở!";
    std::string msg = "Cổng Lãnh Địa Sói Thần còn bị phong ấn — thiếu: ";
    for (size_t i = 0; i < missing.size(); ++i) {
        if (i > 0) msg += ", ";
        msg += missing[i];
    }
    msg += ".";
    return msg;
}

bool ExpansionEngine::tryGrantWolfGodReward() {
    if (!world_.progress().isWolfGodDefeated()) return false;
    if (world_.progress().isWolfGodRewardGranted()) return false;
    // Check free slot explicitly so commemorative item is never lost when bag is full!
    if (inventory_.freeSlots() <= 0) return false;
    if (!inventory_.addItem(itemDb_, "item_wolf_god_fang", 1, 0, false, false)) {
        return false;
    }
    world_.progress().setWolfGodRewardGranted(true);
    if (quests_.isLoaded()) {
        quests_.onClaimWolfGodFang(mapId_, world_.progress());
    }
    recentRewards_.clear();
    recentRewardSource_ = "boss_wolf_god";
    DroppedItem di;
    di.itemId = "item_wolf_god_fang";
    di.qty = 1;
    recentRewards_.push_back(di);
    syncPotionCountsFromInventory();
    return true;
}

bool ExpansionEngine::isBehindMountainShelter(float x, float y) const {
    if (mapId_ != 111 || y > 995.0f) return false;
    return (x >= 2745.0f && x <= 2825.0f) ||
           (x >= 3205.0f && x <= 3285.0f) ||
           (x >= 3685.0f && x <= 3765.0f);
}

bool ExpansionEngine::isPortalEffectivelyLocked(const PortalDef& pt) const {
    if (pt.targetMapId > 0 && !canEnterMap(pt.targetMapId)) return true;
    if (pt.id == "p104_to_105" && world_.progress().brokenCocoons().size() >= 3) return false;
    if ((pt.id == "p105_shortcut_104" || pt.id == "p105_to_104_shortcut") && world_.progress().isSpiderQueenDefeated()) return false;
    if (pt.requiresSpiderQueen && !world_.progress().isSpiderQueenDefeated()) return true;
    if (pt.requiresCocoons > 0 && static_cast<int32_t>(world_.progress().brokenCocoons().size()) < pt.requiresCocoons) return true;
    if (!pt.requiresMech.empty() && world_.progress().solvedMechanisms().count(pt.requiresMech) == 0) return true;
    return pt.locked;
}

bool ExpansionEngine::isTempleBossGateOpen() const {
    const auto& s = world_.progress().solvedMechanisms();
    if (mapId_ == 109 && mechSys_.isTempleBossGateReady()) return true;
    return (s.count("temple_lanterns_done") > 0 &&
            s.count("temple_bell_done") > 0 &&
            s.count("temple_crypt_array_done") > 0);
}

bool ExpansionEngine::isCaveVaultGateOpen() const {
    if (mapId_ == 110 && mechSys_.isCaveMirrorsSolved()) return true;
    return world_.progress().solvedMechanisms().count("cave_mirrors_done") > 0;
}

int32_t ExpansionEngine::countNeededBagSlots(const std::vector<std::string>& itemIds) const {
    std::set<std::string> countedStackIds;
    int32_t needed = 0;
    for (const auto& id : itemIds) {
        const ItemDef* def = itemDb_.find(id);
        bool stackable = (def && def->stackable);
        if (stackable) {
            if (inventory_.hasItem(id) || countedStackIds.count(id) > 0) continue;
            countedStackIds.insert(id);
            needed++;
        } else {
            needed++;
        }
    }
    return needed;
}

void ExpansionEngine::syncMechanismSolids() {
    if (!multiLayer_) return;
    const auto& m = world_.currentMap();
    const auto& solved = world_.progress().solvedMechanisms();
    std::vector<SolidRect> resolvedSolids = m.solids;
    for (auto& sr : resolvedSolids) {
        if (!sr.revealedByMech.empty()) {
            sr.active = (solved.count(sr.revealedByMech) > 0);
        }
    }
    terrainCol_.setSolids(resolvedSolids);
    for (const auto& mech : mechSys_.mechanisms()) {
        if (mech.def.kind == MECH_FAKE_WALL && mech.state < 2) {
            SolidRect s;
            s.x = mech.def.x;
            s.y = mech.def.y;
            s.w = mech.def.w;
            s.h = mech.def.h;
            s.kind = 1;
            s.active = true;
            terrainCol_.addDynamicSolid(s);
        } else if ((mech.def.kind == MECH_SHORTCUT_LEVER || mech.def.kind == MECH_STATUE_ROTATE) && mech.state < 2 && mech.def.gateX > 0.0f && mech.def.w > 4.0f && mech.def.h > 4.0f) {
            SolidRect s;
            s.x = mech.def.gateX;
            s.y = mech.def.gateY;
            s.w = mech.def.w;
            s.h = mech.def.h;
            s.kind = 1;
            s.active = true;
            terrainCol_.addDynamicSolid(s);
        } else if ((mech.def.kind == MECH_MIST_BELL || mech.def.kind == MECH_CRYSTAL_PRISM) &&
                   mech.state < 2 && mech.def.gateX > 0.0f && mech.def.w > 4.0f && mech.def.h > 4.0f) {
            SolidRect s;
            s.x = mech.def.gateX;
            s.y = mech.def.gateY;
            s.w = mech.def.w;
            s.h = mech.def.h;
            s.kind = 1;
            s.active = true;
            terrainCol_.addDynamicSolid(s);
        }
    }
    if (mapId_ == 109 && !isTempleBossGateOpen()) {
        SolidRect gate;
        gate.x = 6234.0f;
        gate.y = 44.0f;
        gate.w = 40.0f;
        gate.h = 1776.0f;
        gate.kind = 1;
        gate.active = true;
        terrainCol_.addDynamicSolid(gate);
    }
    if (mapId_ == 110 && !isCaveVaultGateOpen()) {
        SolidRect gate;
        gate.x = 3840.0f;
        gate.y = 44.0f;
        gate.w = 42.0f;
        gate.h = 1320.0f;
        gate.kind = 1;
        gate.active = true;
        terrainCol_.addDynamicSolid(gate);
    }
    hazardSys_.syncSolvedMechanisms(solved);
    platSys_.syncSolvedMechanisms(solved);
}

int32_t ExpansionEngine::countActiveSpiderlings() const {
    int32_t cnt = 0;
    for (const auto& e : entities_) {
        if (e.alive && e.type == ENT_MOB_SPIDERLING && e.summoned) cnt++;
    }
    return cnt;
}

bool ExpansionEngine::hasEquippedPoisonRing() const {
    for (int i = 0; i < SLOT_COUNT; ++i) {
        const InventoryItem* it = equipment_.getSlot(i);
        if (it && it->itemId == "eq_rng_doc_nhan") return true;
    }
    return false;
}

void ExpansionEngine::packCameraAndWorldState(int32_t out12[12]) const {
    int32_t cocoons = static_cast<int32_t>(world_.progress().brokenCocoons().size());
    out12[0] = static_cast<int32_t>(std::round(camX_));
    out12[1] = static_cast<int32_t>(std::round(camY_));
    out12[2] = static_cast<int32_t>(std::round(worldW_));
    out12[3] = static_cast<int32_t>(std::round(worldH_));
    out12[4] = multiLayer_ ? 1 : 0;
    out12[5] = (mapId_ == 109) ? mechSys_.countTempleMechanismsDone()
             : ((mapId_ == 110) ? mechSys_.countCaveMirrorsMatched() : cocoons);
    out12[6] = (mapId_ == 109) ? (isTempleBossGateOpen() ? 1 : 0)
             : ((mapId_ == 110) ? ((isCaveVaultGateOpen() ? 1 : 0)
                                 | (world_.progress().isVaultWardenDefeated() ? 2 : 0)
                                 | (world_.progress().openedShortcuts().count("mech_110_shortcut_return") > 0 ? 4 : 0)
                                 | (world_.progress().isChestOpened(8401) ? 8 : 0)
                                 | (world_.progress().isCaveShrineActivated() ? 16 : 0))
             : ((mapId_ == 111) ? ((world_.progress().isBlizzardSwordsmanDefeated() ? 1 : 0)
                                 | (world_.progress().isMountainWinchUnlocked() ? 2 : 0)
                                 | (mountainWindState_ == HSTATE_WARN ? 4 : 0)
                                 | (mountainWindState_ == HSTATE_ACTIVE ? 8 : 0))
                                : ((cocoons >= 3) ? 1 : 0)));
    if (mapId_ == 111 && canEnterMap(112)) out12[6] |= 16;
    if (mapId_ == 112) {
        out12[6] = (world_.progress().isWolfGodDefeated() ? 1 : 0)
                 | (wolfGodArenaTriggered_ ? 2 : 0)
                 | (wolfGodPillarCracked_ ? 4 : 0)
                 | (world_.progress().respawnMapId() == 112 ? 8 : 0);
    }
    out12[7] = world_.progress().isSpiderQueenDefeated() ? 1 : 0;
    int32_t sealMask = (world_.progress().hasPoisonSeal() ? 1 : 0)
                     | (world_.progress().hasSpiritSeal() ? 2 : 0)
                     | (world_.progress().hasBloodSeal() ? 4 : 0);
    out12[8] = sealMask;
    out12[9] = vcam_.isCutsceneActive() ? 1 : 0;
    out12[10] = uiPaused_ ? 1 : 0;
    int32_t bossDir = 0;
    for (const auto& e : entities_) {
        if (e.alive && (e.type == ENT_BOSS_SPIDER_QUEEN || e.type == ENT_MINI_BOSS_WOLF || e.type == ENT_BOSS_ANCIENT_GUARDIAN || (e.type == ENT_BOSS_WOLF_GOD && wolfGodArenaTriggered_))) {
            if (e.x < camX_ - 16.0f) bossDir = 1;
            else if (e.x > camX_ + viewW_ + 16.0f) bossDir = 2;
            else if (e.y < camY_ - 16.0f) bossDir = 3;
            else if (e.y > camY_ + 240.0f + 16.0f) bossDir = 4;
            break;
        }
    }
    out12[11] = bossDir;
}

void ExpansionEngine::packDynamicWorldData(std::vector<int32_t>& out) const {
    out.clear();
    if (!multiLayer_) {
        out.push_back(0); out.push_back(0); out.push_back(0);
        return;
    }
    // 1) Dynamic Platforms: count, then [x, y, w, h, kind, collapseState] * count
    const auto& plats = platSys_.platforms();
    out.push_back(static_cast<int32_t>(plats.size()));
    for (const auto& p : plats) {
        out.push_back(static_cast<int32_t>(std::round(p.x)));
        out.push_back(static_cast<int32_t>(std::round(p.y)));
        out.push_back(static_cast<int32_t>(std::round(p.def.w)));
        out.push_back(static_cast<int32_t>(std::round(p.def.h)));
        out.push_back(p.def.kind);
        out.push_back(p.collapseState);
    }
    // 2) Hazards: count, then [x, y, w, h, kind, state] * count
    const auto& haz = hazardSys_.hazards();
    out.push_back(static_cast<int32_t>(haz.size()));
    for (const auto& h : haz) {
        out.push_back(static_cast<int32_t>(std::round(h.curX)));
        out.push_back(static_cast<int32_t>(std::round(h.curY)));
        out.push_back(static_cast<int32_t>(std::round(h.def.w)));
        out.push_back(static_cast<int32_t>(std::round(h.def.h)));
        out.push_back(h.def.kind);
        out.push_back(h.state);
    }
    // 3) Mechanisms: count, then [x, y, w, h, kind, state] * count
    const auto& mechs = mechSys_.mechanisms();
    out.push_back(static_cast<int32_t>(mechs.size()));
    for (const auto& mc : mechs) {
        out.push_back(static_cast<int32_t>(std::round(mc.def.x)));
        out.push_back(static_cast<int32_t>(std::round(mc.def.y)));
        out.push_back(static_cast<int32_t>(std::round(mc.def.w)));
        out.push_back(static_cast<int32_t>(std::round(mc.def.h)));
        out.push_back(mc.def.kind);
        out.push_back(mc.state);
    }
}

std::string ExpansionEngine::exportCaveMapJson() const {
    const auto& m = world_.currentMap();
    const auto& prog = world_.progress();
    int32_t cocoons = static_cast<int32_t>(prog.brokenCocoons().size());
    std::string s = "{";
    s += "\"mapId\":" + std::to_string(mapId_);
    s += ",\"worldW\":" + std::to_string(static_cast<int32_t>(worldW_));
    s += ",\"worldH\":" + std::to_string(static_cast<int32_t>(worldH_));
    s += ",\"px\":" + std::to_string(static_cast<int32_t>(px_));
    s += ",\"py\":" + std::to_string(static_cast<int32_t>(py_));
    s += ",\"cocoonsBroken\":" + std::to_string(cocoons);
    s += ",\"map105Unlocked\":" + std::string(cocoons >= 3 ? "true" : "false");
    s += ",\"spiderQueenDefeated\":" + std::string(prog.isSpiderQueenDefeated() ? "true" : "false");
    s += ",\"hasPoisonSeal\":" + std::string(prog.hasPoisonSeal() ? "true" : "false");
    s += ",\"hasSpiritSeal\":" + std::string(prog.hasSpiritSeal() ? "true" : "false");
    s += ",\"hasBloodSeal\":" + std::string(prog.hasBloodSeal() ? "true" : "false");
    s += ",\"ancientGuardianDefeated\":" + std::string(prog.isAncientGuardianDefeated() ? "true" : "false");
    s += ",\"templeMechsDone\":" + std::to_string(mechSys_.countTempleMechanismsDone());
    s += ",\"caveMirrorsDone\":" + std::string(isCaveVaultGateOpen() ? "true" : "false");
    s += ",\"vaultWardenDefeated\":" + std::string(prog.isVaultWardenDefeated() ? "true" : "false");
    s += ",\"blizzardSwordsmanDefeated\":" + std::string(prog.isBlizzardSwordsmanDefeated() ? "true" : "false");
    s += ",\"canEnterMap112\":" + std::string(canEnterMap(112) ? "true" : "false");
    s += ",\"wolfGodDefeated\":" + std::string(prog.isWolfGodDefeated() ? "true" : "false");
    s += ",\"wolfGodRewardGranted\":" + std::string(prog.isWolfGodRewardGranted() ? "true" : "false");
    s += ",\"wolfGodArenaActive\":" + std::string(wolfGodArenaTriggered_ ? "true" : "false");
    s += ",\"wolfGodPillarCracked\":" + std::string(wolfGodPillarCracked_ ? "true" : "false");
    s += ",\"rooms\":[";
    bool first = true;
    for (const auto& rm : m.rooms) {
        bool visited = (prog.visitedRooms().count(rm.id) > 0);
        if (rm.secret && !visited) continue; // Hide unvisited secret rooms!
        if (!first) s += ",";
        first = false;
        s += "{\"id\":\"" + rm.id + "\",\"name\":\"" + rm.name + "\",\"tier\":" + std::to_string(rm.tier)
          + ",\"x\":" + std::to_string(static_cast<int32_t>(rm.x0))
          + ",\"y\":" + std::to_string(static_cast<int32_t>(rm.y0))
          + ",\"w\":" + std::to_string(static_cast<int32_t>(rm.x1 - rm.x0))
          + ",\"h\":" + std::to_string(static_cast<int32_t>(rm.y1 - rm.y0))
          + ",\"secret\":" + std::string(rm.secret ? "true" : "false")
          + ",\"visited\":" + std::string(visited ? "true" : "false") + "}";
    }
    s += "],\"shrines\":[";
    for (size_t i = 0; i < m.shrines.size(); ++i) {
        if (i > 0) s += ",";
        s += "{\"x\":" + std::to_string(static_cast<int32_t>(m.shrines[i].x))
          + ",\"y\":" + std::to_string(static_cast<int32_t>(m.shrines[i].y)) + "}";
    }
    s += "],\"portals\":[";
    for (size_t i = 0; i < m.portals.size(); ++i) {
        if (i > 0) s += ",";
        bool effLocked = isPortalEffectivelyLocked(m.portals[i]);
        s += "{\"x\":" + std::to_string(static_cast<int32_t>(m.portals[i].x))
          + ",\"y\":" + std::to_string(static_cast<int32_t>(m.portals[i].y))
          + ",\"target\":" + std::to_string(m.portals[i].targetMapId)
          + ",\"locked\":" + std::string(effLocked ? "true" : "false") + "}";
    }
    s += "],\"chests\":[";
    bool firstCh = true;
    for (const auto& ch : m.chests) {
        if (!prog.isChestOpened(ch.id)) continue;
        if (!firstCh) s += ",";
        firstCh = false;
        s += "{\"id\":" + std::to_string(ch.id)
          + ",\"x\":" + std::to_string(static_cast<int32_t>(ch.x))
          + ",\"y\":" + std::to_string(static_cast<int32_t>(ch.y)) + ",\"opened\":true}";
    }
    s += "],\"mechanisms\":[";
    bool firstMc = true;
    for (const auto& mc : mechSys_.mechanisms()) {
        if (mc.state < 2) continue;
        if (!firstMc) s += ",";
        firstMc = false;
        s += "{\"kind\":" + std::to_string(mc.def.kind) + ",\"active\":true"
          + ",\"x\":" + std::to_string(static_cast<int32_t>(mc.def.x))
          + ",\"y\":" + std::to_string(static_cast<int32_t>(mc.def.y)) + "}";
    }
    s += "]}";
    return s;
}


// 3.6C Story & Quest System API
bool ExpansionEngine::loadQuestConfigsJson(const std::string& questsJson, const std::string& cutscenesJson) {
    bool okQ = quests_.loadQuestsJson(questsJson);
    bool okC = cutscenesJson.empty() ? true : quests_.loadCutscenesJson(cutscenesJson);
    if (okQ && world_.isWorldMode()) {
        quests_.onEnterMap(mapId_, world_.progress());
    }
    return okQ && okC;
}

bool ExpansionEngine::appendQuestConfigsJson(const std::string& questsJson, const std::string& cutscenesJson) {
    bool okQ = quests_.appendQuestsJson(questsJson);
    bool okC = cutscenesJson.empty() ? true : quests_.appendCutscenesJson(cutscenesJson);
    if (okQ && world_.isWorldMode()) {
        quests_.refreshAvailability(mapId_, world_.progress());
    }
    return okQ && okC;
}

std::string ExpansionEngine::exportQuestSaveJson() const {
    return quests_.exportSaveJson();
}

bool ExpansionEngine::importQuestSaveJson(const std::string& jsonText) {
    return quests_.importSaveJson(jsonText, world_.progress(), mapId_);
}

std::string ExpansionEngine::exportQuestUiSnapshotJson() const {
    return quests_.exportUiSnapshotJson(mapId_, inventory_, &world_.progress());
}

QuestActionResult ExpansionEngine::questAccept(const std::string& qid) {
    return quests_.acceptQuest(qid, mapId_, world_.progress());
}

QuestActionResult ExpansionEngine::questDeliverItem(const std::string& qid, const std::string& stepId, const std::string& npcId) {
    QuestActionResult r = quests_.requestDeliverItem(qid, stepId, npcId, mapId_, inventory_, itemDb_, world_.progress());
    if (r.ok) {
        syncPotionCountsFromInventory();
        lastNoticeText_ = r.message;
    }
    return r;
}

QuestActionResult ExpansionEngine::questClaimReward(const std::string& qid) {
    QuestActionResult r = quests_.claimQuestReward(qid, mapId_, inventory_, itemDb_, money_, world_.progress(), recentRewards_, recentRewardSource_);
    if (r.ok) {
        syncPotionCountsFromInventory();
        lastNoticeText_ = r.message;
    }
    return r;
}

QuestActionResult ExpansionEngine::questCompleteCutscene(const std::string& csId, bool skipped) {
    QuestActionResult r = quests_.completeCutscene(csId, skipped, mapId_, world_.progress());
    if (r.ok) lastNoticeText_ = r.message;
    return r;
}

bool ExpansionEngine::questSetTracked(const std::string& qid) {
    return quests_.setTrackedQuest(qid);
}


void ExpansionEngine::syncHeroStateFromTrialArena(
    int32_t hp, int32_t mp, int32_t returnMapId, float returnX, float returnY, bool heroDead) {
    hp_ = std::clamp(hp, 0, maxHp_);
    mp_ = std::clamp(mp, 0, maxMp_);
    if (heroDead || hp_ <= 0) {
        hp_ = 0;
        heroDeadState_ = 2;
        heroAnimState_ = 11;
    } else {
        heroDeadState_ = 0;
    }
    if (returnMapId == mapId_) {
        px_ = std::clamp(returnX, 16.0f, std::max(16.0f, worldW_ - 16.0f));
        py_ = returnY;
        vx_ = 0.0f;
        vy_ = 0.0f;
        onGround_ = true;
    }
    clearInputs();
}

void ExpansionEngine::fillSkillUnlockContext(int32_t out8[8]) const {
    if (!out8) return;
    const auto& wp = world_.progress();
    const bool oshinVisited = wp.isMapExplored(102) || wp.isMapExplored(103) || wp.isMapExplored(104) ||
                              wp.hasPoisonSeal() || (mapId_ >= 102 && mapId_ <= 112);
    const bool toyotomiCleared = wp.isSpiderQueenDefeated() || wp.hasPoisonSeal();
    const bool hasPhoenixFeather = wp.isMapExplored(105) || wp.isMapExplored(106);
    const bool dragonFlameCleared = wp.isAncientGuardianDefeated() || wp.hasBloodSeal() || wp.isVaultWardenDefeated();
    const bool phongNguyetCleared = wp.isBlizzardSwordsmanDefeated() || wp.hasSpiritSeal();
    const bool atMap109 = (mapId_ == 109);
    const int32_t seals = (wp.hasPoisonSeal() ? 1 : 0) + (wp.hasSpiritSeal() ? 1 : 0) + (wp.hasBloodSeal() ? 1 : 0);
    int32_t milestones = 0;
    if (wp.isSpiderQueenDefeated()) milestones |= (1 << 0);
    if (wp.hasPoisonSeal()) milestones |= (1 << 1);
    if (wp.hasSpiritSeal()) milestones |= (1 << 2);
    if (wp.hasBloodSeal()) milestones |= (1 << 3);
    if (wp.isAncientGuardianDefeated()) milestones |= (1 << 4);
    if (wp.isVaultWardenDefeated()) milestones |= (1 << 5);
    if (wp.isBlizzardSwordsmanDefeated()) milestones |= (1 << 6);
    if (wp.isWolfGodDefeated()) milestones |= (1 << 7);

    out8[0] = oshinVisited ? 1 : 0;
    out8[1] = toyotomiCleared ? 1 : 0;
    out8[2] = hasPhoenixFeather ? 1 : 0;
    out8[3] = dragonFlameCleared ? 1 : 0;
    out8[4] = phongNguyetCleared ? 1 : 0;
    out8[5] = atMap109 ? 1 : 0;
    out8[6] = seals;
    out8[7] = milestones;
}

} // namespace ns3exp
