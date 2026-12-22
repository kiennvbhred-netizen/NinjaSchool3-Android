#pragma once

#include "expansion_types.hpp"
#include "status_effects.hpp"
#include "combat_system.hpp"
#include "skill_system.hpp"
#include "boss_ai.hpp"
#include "item_database.hpp"
#include "inventory_system.hpp"
#include "equipment_system.hpp"
#include "character_stats.hpp"
#include "loot_system.hpp"
#include "enhancement_system.hpp"
#include "world_manager.hpp"
#include "spawn_manager.hpp"
#include "vertical_camera.hpp"
#include "terrain_collision.hpp"
#include "platform_system.hpp"
#include "hazard_system.hpp"
#include "map_mechanism.hpp"
#include "spider_queen_ai.hpp"
#include "quest_system.hpp"
#include <string>
#include <vector>

namespace ns3exp {

class ExpansionEngine {
public:
    ExpansionEngine();

    void initDefaultBloodForest();
    bool loadMapFromJson(const std::string& jsonText);
    bool loadCombatBalanceJson(const std::string& jsonText);

    void applyHeroSnapshot(const HeroSnapshot& snap);
    void applySaveState(const SaveState& st);
    SaveState exportSaveState() const;

    void clearInputs();
    int32_t step(float dtSeconds, int32_t inputMask, int32_t viewportWidth);
    int32_t triggerInteract();
    bool triggerRespawn();
    // 4.0CDE Fix5 (BUG-40CDE-F4-02 & BUG-40CDE-F4-03):
    void syncHeroStateFromTrialArena(int32_t hp, int32_t mp, int32_t returnMapId, float returnX, float returnY, bool heroDead);
    void fillSkillUnlockContext(int32_t out8[8]) const;

    void packRenderData(std::vector<int32_t>& out) const;

    float groundAt(float x, bool* outIsWater = nullptr) const;
    int32_t zoneAt(float x) const;

    // Accessors for unit tests & simulation
    float worldWidth() const { return worldW_; }
    float playerX() const { return px_; }
    float playerY() const { return py_; }
    int32_t playerHp() const { return hp_; }
    int32_t playerMaxHp() const { return maxHp_; }
    int32_t playerMp() const { return mp_; }
    int32_t playerMaxMp() const { return maxMp_; }
    int32_t playerMoney() const { return money_; }
    int32_t playerExp() const { return exp_; }
    int32_t playerRage() const { return skills_.rage; }
    int32_t comboStep() const { return comboStep_; }
    int32_t comboHitCount() const { return comboHitCount_; }
    int32_t heroAnimState() const { return heroAnimState_; }
    int32_t heroDeadState() const { return heroDeadState_; }
    int32_t bossPhase() const { return bossPhase_; }
    int32_t currentZoneId() const { return zoneAt(px_); }
    bool isAwakened() const { return heroStatus_.isAwakened(); }
    bool isChestOpened() const { return chestOpened_; }
    bool isBossDefeated() const { return bossDefeated_; }
    int32_t killCount() const { return killCount_; }
    int32_t cloneCount() const { return static_cast<int32_t>(skills_.clones.size()); }
    int32_t nearestInteractHint() const;
    CombatStats currentHeroStats() const;
    const CombatBalance& balance() const { return balance_; }
    const SkillRuntime& skillRuntime() const { return skills_; }
    const HeroStatusState& heroStatus() const { return heroStatus_; }
    const std::vector<Entity>& entities() const { return entities_; }
    std::vector<Entity>& entitiesMutable() { return entities_; }
    const std::vector<CombatVfx>& vfxList() const { return vfxList_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }

    // RPG Inventory, Equipment, Stats, Enhancement & Loot API (v0.7 Dot 3.5B5)
    bool loadRpgConfigsJson(const std::string& itemsJson, const std::string& equipJson,
                            const std::string& setsJson, const std::string& enhanceJson,
                            const std::string& lootJson);
    void refreshCharacterStats(bool allowFullHeal = false);
    void applyRetroactiveMigrationIfNeeded();

    bool equipInventoryItem(int32_t uid);
    bool unequipSlot(int32_t slot);
    bool useInventoryItem(int32_t uid);
    void applyUnifiedPotionResult(int32_t newHp, int32_t newMp, const std::string& consumedId, int32_t totalHpPots, int32_t totalMpPots);
    EnhanceResult enhanceEquipment(bool isEquipped, int32_t targetId);
    SalvageResult salvageInventoryItem(int32_t uid);
    bool toggleItemLock(bool isEquipped, int32_t targetId);
    void sortInventory();
    int32_t claimPendingRewards();
    void setShowEquipmentVisuals(bool show) { showEquipmentVisuals_ = show; }
    bool showEquipmentVisuals() const { return showEquipmentVisuals_; }
    bool hasPassiveAnhNguyetTram() const { return passiveAnhNguyetTram_; }
    float anhNguyetCooldown() const { return anhNguyetCd_; }
    bool isChestItemsGranted() const { return chestItemsGranted_; }
    bool isBossFirstKillLootGranted() const { return bossFirstKillLootGranted_; }

    void getEquipmentVisualState(int32_t out6[6]) const;
    std::string exportRpgStateJson() const;
    bool importRpgStateJson(const std::string& jsonText);
    std::string exportStatsJson() const;
    std::string consumeRecentRewardsJson();

    const ItemDatabase& itemDb() const { return itemDb_; }
    const InventorySystem& inventory() const { return inventory_; }
    InventorySystem& inventoryMutable() { return inventory_; }
    const EquipmentSystem& equipment() const { return equipment_; }
    const CharacterStatsSummary& statsSummary() const { return statsSummary_; }
    const EnhancementSystem& enhancement() const { return enhancement_; }
    const LootSystem& lootSystem() const { return loot_; }
    void debugSetMoney(int32_t m) { money_ = m; }
    void debugSetChestOpenedOnly(bool v) { chestOpened_ = v; }
    void debugSetBossDefeatedOnly(bool v) { bossDefeated_ = v; }
    void debugSetAnhNguyetCd(float s) { anhNguyetCd_ = s; }

    // Test helper: directly set player position/rage/hp for deterministic unit tests
    void debugSetPlayerPos(float x, float y) { px_ = x; py_ = y; onGround_ = true; vy_ = 0.0f; }
    void debugSetRage(int32_t r) { skills_.rage = r; }
    void debugSetHp(int32_t h) { hp_ = h; }

    // World Engine API (v0.7 Dot 3.5B6A)
    bool loadWorldManifestJson(const std::string& jsonText);
    bool registerWorldMapJson(const std::string& jsonText);
    bool loadAkaneShopJson(const std::string& jsonText);
    bool enterWorldMap(int32_t mapId, const std::string& targetPortalId = "");
    bool beginMapTransition(int32_t targetMapId, const std::string& targetPortalId, const std::string& destName);
    bool isWorldMode() const { return world_.isWorldMode(); }
    int32_t currentMapId() const { return mapId_; }
    const WorldManager& world() const { return world_; }
    WorldManager& worldMutable() { return world_; }
    std::string nearestInteractLabel() const;
    const std::string& activeNpcId() const { return activeNpcId_; }
    const std::string& lastNoticeText() const { return lastNoticeText_; }
    ShopBuyResult buyShopItem(const std::string& itemId);
    // 4.0BK Fix1 (BUG-40BK-02): Single-source offer preview & bag precheck + verified apply
    bool previewShopOffer(const std::string& itemId, int32_t& outPrice, int32_t& outQty, std::string& outReason) const;
    bool canAcceptShopItem(const std::string& itemId, int32_t qty, std::string& outReason) const;
    ShopBuyResult applyVerifiedShopPurchase(const std::string& itemId, int32_t qty, int32_t pricePaid, int64_t authoritativeNewXu);
    // 4.0BK Fix1 (BUG-40BK-01): Atomic post-game forge resource delta (never touches unique/quest items)
    bool applyLiveForgeMaterialDelta(int64_t newXu, int32_t bloodStonesConsumed);
    // 4.0BK Fix1 (BUG-40BK-03): Live runtime combat/boss/cutscene/transition guard query
    void queryLiveDifficultyGuards(bool& outInCombat, bool& outInBossFight, bool& outTransitioning, bool& outCutscene, bool& outHeroDead, int32_t& outMapId) const;
    std::string exportWorldProgressJson() const;
    bool importWorldProgressJson(const std::string& jsonText);
    std::string exportWorldMapStateJson() const;
    std::string exportActiveMapStateJson() const;
    std::string exportAkaneShopJson() const;

    // 3.5B6B Multi-Layer Terrain, Vertical Camera, Hazards, Mechanisms & Sub-Boss API
    float worldHeight() const { return worldH_; }
    float cameraX() const { return camX_; }
    float cameraY() const { return camY_; }
    bool isMultiLayer() const { return multiLayer_; }
    void setUiPaused(bool paused) { uiPaused_ = paused; }
    bool isUiPaused() const { return uiPaused_; }
    void skipCutscene() { vcam_.skipCutscene(); }
    void packCameraAndWorldState(int32_t out12[12]) const;
    void packDynamicWorldData(std::vector<int32_t>& out) const;
    std::string exportCaveMapJson() const;
    const TerrainCollision& terrainCollision() const { return terrainCol_; }
    const PlatformSystem& platformSystem() const { return platSys_; }
    const HazardSystem& hazardSystem() const { return hazardSys_; }
    const MapMechanismSystem& mechanismSystem() const { return mechSys_; }
    const VerticalCamera& verticalCamera() const { return vcam_; }
    int32_t countActiveSpiderlings() const;
    bool hasEquippedPoisonRing() const;

    // 3.6C Story & Quest System API (extensible to all 93 quests)
    bool loadQuestConfigsJson(const std::string& questsJson, const std::string& cutscenesJson);
    bool appendQuestConfigsJson(const std::string& questsJson, const std::string& cutscenesJson);
    std::string exportQuestSaveJson() const;
    bool importQuestSaveJson(const std::string& jsonText);
    std::string exportQuestUiSnapshotJson() const;
    QuestActionResult questAccept(const std::string& qid);
    QuestActionResult questDeliverItem(const std::string& qid, const std::string& stepId, const std::string& npcId);
    QuestActionResult questClaimReward(const std::string& qid);
    QuestActionResult questCompleteCutscene(const std::string& csId, bool skipped);
    bool questSetTracked(const std::string& qid);
    const QuestSystem& questSystem() const { return quests_; }
    QuestSystem& questSystemMutable() { return quests_; }


private:
    void fixedUpdate(float realDt, float worldDt);
    void updatePlayer(float dt);
    void updateEntities(float dt);
    void updateProjectiles(float dt);
    void updateDangerZones(float dt);
    void updateEffects(float dt);

    void startMeleeAttack(bool isAir, bool isPlunge);
    void applyMeleeHit();
    bool startDash();
    bool checkPerfectDodgeThreat() const;
    bool castSkillSlot(int32_t skillIdx);

    void damageEntity(Entity& e, int32_t rawDmg, float knockDir, bool isSkill, int32_t forcedPopupKind);
    void damagePlayer(int32_t rawDmg, float knockDir, float slowSec = 0.0f, float stunSec = 0.0f);
    void onEntityKilled(Entity& e);
    void rescaleAllEntities();
    void findNearestShrine(float& outX, float& outY) const;

    void spawnParticles(float x, float y, int32_t color, int32_t count, float speed);
    void spawnPopup(float x, float y, int32_t value, int32_t kind);
    void spawnVfx(int32_t kind, float x, float y, int32_t facing, float duration);
    void spawnAfterimage(float x, float y, int32_t facing, int32_t animState, int32_t colorTint);
    void spawnLootOrbs(float x, float y, int32_t count);
    void addExp(int32_t amount);
    int32_t countSummonedWolves() const;
    float nextRand01();

    // Map geometry
    int32_t mapId_ = 100;
    float worldW_ = 4200.0f;
    float groundY_ = 192.0f;
    float spawnX_ = 96.0f;
    float spawnY_ = 192.0f;
    float entryPortalX_ = 48.0f;
    float returnPortalX_ = 4120.0f;
    float npcX_ = 324.0f;
    float chestX_ = 2970.0f;
    float chestY_ = 108.0f;
    int32_t chestRewardMoney_ = 450;
    int32_t chestRewardExp_ = 240;
    float bossHomeX_ = 3840.0f;

    std::vector<TerrainSegment> terrain_;
    std::vector<Platform> platforms_;
    std::vector<ShrinePoint> shrines_;
    std::vector<ZoneSpan> zones_;

    // Balance, status & skills
    CombatBalance balance_;
    HeroStatusState heroStatus_;
    SkillRuntime skills_;

    // Player physics & combat state
    float px_ = 96.0f;
    float py_ = 192.0f;
    float vx_ = 0.0f;
    float vy_ = 0.0f;
    float respawnX_ = 220.0f;
    float respawnY_ = 192.0f;
    float camX_ = 0.0f;
    float viewW_ = 427.0f;
    int32_t facing_ = 1;
    bool onGround_ = true;
    bool doubleJumpReady_ = true;
    int32_t airDashesUsed_ = 0;

    // Animation & combo state
    int32_t poseFrame_ = 0;
    int32_t weaponFrame_ = -1;
    int32_t heroAnimState_ = HERO_IDLE;
    int32_t comboStep_ = 0;          // 0=none, 1=Hoanh Tram, 2=Nghich Tram, 3=Pha Son Tram
    float comboResetTimer_ = 0.0f;   // 0.9s reset window
    float attackBufferTimer_ = 0.0f; // 140ms input buffer
    int32_t comboHitCount_ = 0;
    float comboCounterTimer_ = 0.0f;
    float animTimer_ = 0.0f;
    float attackTimer_ = 0.0f;
    float attackDuration_ = 0.28f;
    float attackHitRatio_ = 0.38f;
    bool attackIsAir_ = false;
    bool attackIsPlunge_ = false;
    bool meleeHitApplied_ = false;
    std::vector<int32_t> swingHitIds_; // Each swing hits each target at most once!

    // Dash, cast, hurt, death & screen-feel timers
    float dashTimer_ = 0.0f;
    float dashCooldown_ = 0.0f;
    float dashDir_ = 1.0f;
    float afterimageAcc_ = 0.0f;
    float castTimer_ = 0.0f;
    float landTimer_ = 0.0f;
    float hurtAnimTimer_ = 0.0f;
    float dropThruTimer_ = 0.0f;
    int32_t heroDeadState_ = 0; // 0=alive, 1=playing death anim, 2=defeat screen
    float deathAnimTimer_ = 0.0f;

    // Non-blocking hit-stop, slow-mo & camera shake
    float hitStopTimer_ = 0.0f;
    float slowMoTimer_ = 0.0f;
    float perfectDodgeBannerTimer_ = 0.0f;
    float ultDarkenTimer_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float shakeOffX_ = 0.0f;
    float shakeOffY_ = 0.0f;

    int32_t bossPhase_ = 1;

    // Inherited & progression stats
    int32_t level_ = 10;
    int32_t hp_ = 1200;
    int32_t maxHp_ = 1200;
    int32_t mp_ = 400;
    int32_t maxMp_ = 400;
    int32_t exp_ = 0;
    int32_t money_ = 0;
    int32_t weaponIdx_ = 1;
    int32_t hpPotions_ = 3;
    int32_t mpPotions_ = 3;
    bool chestOpened_ = false;
    bool bossDefeated_ = false;
    int32_t killCount_ = 0;

    int32_t inputMask_ = 0;
    int32_t prevInputMask_ = 0;
    float accumulator_ = 0.0f;
    int32_t pendingEvent_ = EV_NONE;
    uint32_t rng_ = 0x13579BDFu;

    std::vector<Entity> entities_;
    std::vector<Projectile> projectiles_;
    std::vector<DangerZone> dangerZones_;
    std::vector<CombatVfx> vfxList_;
    std::vector<Afterimage> afterimages_;
    std::vector<LootOrb> lootOrbs_;
    std::vector<DamagePopup> popups_;
    std::vector<Particle> particles_;

    // RPG Systems (v0.7 Dot 3.5B5)
    ItemDatabase itemDb_;
    InventorySystem inventory_;
    EquipmentSystem equipment_;
    EnhancementSystem enhancement_;
    LootSystem loot_;
    CharacterStatsSummary statsSummary_;
    int32_t baseMaxHp_ = 1200;
    int32_t baseMaxMp_ = 400;
    bool chestItemsGranted_ = false;
    bool bossFirstKillLootGranted_ = false;
    bool passiveAnhNguyetTram_ = false;
    float anhNguyetCd_ = 0.0f;
    bool showEquipmentVisuals_ = true;
    std::vector<DroppedItem> recentRewards_;
    std::string recentRewardSource_;

    void syncPotionCountsFromInventory();
    void grantStarterGearIfEmpty();

    // World Engine (v0.7 Dot 3.5B6A)
    WorldManager world_;
    std::string legacyMapJson_;
    std::string activeNpcId_;
    std::string lastNoticeText_;
    void clearTransientCombatObjects();

    // 3.5B6B Subsystems
    float worldH_ = 240.0f;
    float camY_ = 0.0f;
    bool multiLayer_ = false;
    bool uiPaused_ = false;
    bool spiderQueenArenaTriggered_ = false;
    bool ancientGuardianArenaTriggered_ = false;
    bool wolfGodArenaTriggered_ = false;
    bool wolfGodPillarCracked_ = false;
    bool tryGrantWolfGodReward();
    std::string buildMissingMap112Message() const;
    int32_t standingDynPlatIdx_ = -1;
    VerticalCamera vcam_;
    TerrainCollision terrainCol_;
    PlatformSystem platSys_;
    HazardSystem hazardSys_;
    MapMechanismSystem mechSys_;
    std::vector<DynPlatformRect> dynPlatBuf_;
    bool isPortalEffectivelyLocked(const PortalDef& pt) const;
    bool isTempleBossGateOpen() const;
    bool isCaveVaultGateOpen() const;
    bool canEnterMap(int32_t mapId) const;
    std::string buildMissingSealsMessage() const;
    bool isBehindMountainShelter(float x, float y) const;
    int32_t mountainWindState_ = 0;
    int32_t countNeededBagSlots(const std::vector<std::string>& itemIds) const;
    void resolveSafeMultiLayerPos(float candX, float candY, float& outX, float& outY) const;
    void syncMechanismSolids();

    // 3.5B6C environmental states
    bool behindWaterfall_ = false;
    float toxicMistRatio_ = 0.0f;
    float deepWaterRecoverCd_ = 0.0f;
    QuestSystem quests_;

public:
    bool isBehindWaterfall() const { return behindWaterfall_; }
    float toxicMistRatio() const { return toxicMistRatio_; }
    float envTimeSec_ = 0.0f;
};

} // namespace ns3exp
