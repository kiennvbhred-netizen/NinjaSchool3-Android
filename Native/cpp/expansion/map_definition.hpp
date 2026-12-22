#pragma once

#include "expansion_types.hpp"
#include "terrain_collision.hpp"
#include "platform_system.hpp"
#include "hazard_system.hpp"
#include "map_mechanism.hpp"
#include "spider_queen_ai.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace ns3exp {

// Extended World Events for 3.5B6A World Engine (compatible with EV_NONE..EV_AWAKENING_START)
enum WorldEngineEvent : int32_t {
    EV_MAP_TRANSITION_START = 10,
    EV_MAP_CHANGED          = 11,
    EV_PORTAL_LOCKED        = 12,
    EV_OPEN_SHOP            = 13,
    EV_OPEN_BLACKSMITH      = 14,
    EV_DISCOVERY_FOUND       = 15,
    EV_SPIDER_QUEEN_DEFEATED = 16,
    EV_COCOON_BROKEN         = 17,
    EV_MECHANISM_ACTIVATED   = 18,
    EV_ANCIENT_GUARDIAN_DEFEATED = 19
};

// Contextual interact hint codes (packed in renderData[18])
enum InteractHintCode : int32_t {
    HINT_NONE         = 0,
    HINT_PORTAL_BASE  = 1,
    HINT_NPC          = 2,
    HINT_CHEST        = 3,
    HINT_SHRINE       = 4,
    HINT_PORTAL_MAP   = 5,
    HINT_PORTAL_LOCKED = 6,
    HINT_DISCOVERY    = 7,
    HINT_MECHANISM    = 8
};

struct PortalDef {
    std::string id;
    float x = 56.0f;
    float y = 192.0f;
    int32_t targetMapId = 0; // 0 = base game, 101..112 = world maps
    std::string targetPortalId;
    float spawnX = 120.0f;
    float spawnY = 192.0f;
    std::string label;
    bool locked = false;
    std::string lockedMessage;
    int32_t requiresCocoons = 0;
    bool requiresSpiderQueen = false;
    std::string requiresMech;
};

struct NpcDef {
    std::string id;
    std::string name;
    std::string sprite;
    std::string portrait;
    float x = 320.0f;
    float y = 192.0f;
    std::string role = "dialogue"; // "dialogue", "blacksmith", "shop"
    std::vector<std::string> dialogues;
};

struct ChestDef {
    int32_t id = 8103;
    float x = 1690.0f;
    float y = 92.0f;
    std::string name;
    int32_t moneyReward = 180;
    int32_t expReward = 110;
    bool rare = false;
    std::vector<std::string> items;
};

struct DiscoveryDef {
    std::string id;
    float x = 700.0f;
    float y = 116.0f;
    std::string name;
    int32_t expReward = 60;
    int32_t moneyReward = 45;
    std::string desc;
};

struct SpawnPointDef {
    int32_t type = ENT_MOB_WOLF;
    float x = 600.0f;
    float y = 192.0f;
    bool elite = false;
};

struct LandmarkDef {
    std::string kind;
    float x = 0.0f;
    float y = 192.0f;
    float w = 120.0f;
    float h = 100.0f;
};

struct RoomDef {
    std::string id;
    std::string name;
    int32_t tier = 1;
    float x0 = 0.0f, y0 = 0.0f, x1 = 400.0f, y1 = 240.0f;
    bool secret = false;
};

struct ShrineDef {
    std::string id;
    float x = 584.0f;
    float y = 192.0f;
    std::string name;
};

// 3.5B6C: Stable location anchors prepared for future 3.6 Story & Quest System (inactive in 3.5B6C)
struct StoryAnchorDef {
    std::string id;
    float x = 0.0f;
    float y = 0.0f;
    std::string role;
    std::string note;
};

struct MapDefinition {
    int32_t mapId = 101;
    std::string code = "huyet_nguyet:101";
    std::string name = "Cổng Huyết Nguyệt";
    std::string subtitle;
    std::string theme = "blood_gate";
    float width = 1440.0f;
    float height = 240.0f;
    float groundY = 192.0f;
    bool safeZone = false;
    std::string weather = "mist_leaves";
    float spawnX = 116.0f;
    float spawnY = 192.0f;

    std::vector<TerrainSegment> terrain;
    std::vector<Platform> platforms;
    std::vector<PortalDef> portals;
    std::vector<ShrineDef> shrines;
    std::vector<ChestDef> chests;
    std::vector<DiscoveryDef> discoveries;
    std::vector<NpcDef> npcs;
    std::vector<SpawnPointDef> spawns;
    std::vector<LandmarkDef> landmarks;
    bool multiLayer = false;
    std::vector<SolidRect> solids;
    std::vector<MovingPlatformDef> movingPlatforms;
    std::vector<HazardDef> hazards;
    std::vector<MechanismDef> mechanisms;
    std::vector<RoomDef> rooms;
    std::vector<StoryAnchorDef> storyAnchors;
    bool hasBossArena = false;
    SpiderQueenArenaConfig bossArena;
};

struct WorldRegistryEntry {
    int32_t mapId = 101;
    std::string code;
    std::string name;
    bool active = false; // true for 101..103, false for 104..112
    bool safeZone = false;
    bool hasShrine = false;
    float mapX = 0.5f;
    float mapY = 0.5f;
    std::vector<int32_t> links;
    std::vector<std::string> npcs;
};

struct ShopOffer {
    std::string itemId;
    int32_t price = 40;
    int32_t qty = 1;
};

struct ShopBuyResult {
    bool succeeded = false;
    int32_t xuSpent = 0;
    std::string itemId;
    std::string reason;
};

} // namespace ns3exp
