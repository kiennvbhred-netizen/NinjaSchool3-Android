#include "map_loader.hpp"
#include <cctype>
#include <cstdlib>

namespace ns3exp {

namespace {

bool extractStringAfter(const std::string& src, size_t startPos, const char* key, std::string& out, size_t endPos = std::string::npos) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = src.find(pat, startPos);
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos = src.find(':', pos + pat.size());
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos++;
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) pos++;
    if (pos >= src.size() || src[pos] != '"') return false;
    pos++;
    std::string val;
    while (pos < src.size() && src[pos] != '"') {
        if (src[pos] == '\\' && pos + 1 < src.size()) {
            pos++;
            if (src[pos] == 'n') val.push_back('\n');
            else val.push_back(src[pos]);
        } else {
            val.push_back(src[pos]);
        }
        pos++;
    }
    out = val;
    return true;
}

bool extractNumberAfter(const std::string& src, size_t startPos, const char* key, float& out, size_t endPos = std::string::npos) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = src.find(pat, startPos);
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos = src.find(':', pos + pat.size());
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos++;
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) pos++;
    char* endPtr = nullptr;
    float v = std::strtof(src.c_str() + pos, &endPtr);
    if (endPtr == src.c_str() + pos) return false;
    out = v;
    return true;
}

bool extractIntAfter(const std::string& src, size_t startPos, const char* key, int32_t& out, size_t endPos = std::string::npos) {
    float f = 0.0f;
    if (!extractNumberAfter(src, startPos, key, f, endPos)) return false;
    out = static_cast<int32_t>(f);
    return true;
}

bool extractBoolAfter(const std::string& src, size_t startPos, const char* key, bool& out, size_t endPos = std::string::npos) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = src.find(pat, startPos);
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos = src.find(':', pos + pat.size());
    if (pos == std::string::npos || (endPos != std::string::npos && pos >= endPos)) return false;
    pos++;
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) pos++;
    if (src.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (src.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

size_t findMatchingBracket(const std::string& s, size_t openPos, char openCh, char closeCh) {
    int depth = 0;
    bool inStr = false;
    for (size_t i = openPos; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"' && (i == 0 || s[i - 1] != '\\')) inStr = !inStr;
        if (inStr) continue;
        if (c == openCh) depth++;
        else if (c == closeCh) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return std::string::npos;
}

bool findArrayRange(const std::string& src, const char* key, size_t& outStart, size_t& outEnd, size_t searchFrom = 0, size_t searchLimit = std::string::npos) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = src.find(pat, searchFrom);
    if (pos == std::string::npos || (searchLimit != std::string::npos && pos >= searchLimit)) return false;
    size_t lb = src.find('[', pos + pat.size());
    if (lb == std::string::npos || (searchLimit != std::string::npos && lb >= searchLimit)) return false;
    size_t rb = findMatchingBracket(src, lb, '[', ']');
    if (rb == std::string::npos) return false;
    outStart = lb + 1;
    outEnd = rb;
    return true;
}

void parseStringArray(const std::string& src, size_t a0, size_t a1, std::vector<std::string>& out) {
    out.clear();
    size_t p = a0;
    while (p < a1) {
        size_t q0 = src.find('"', p);
        if (q0 == std::string::npos || q0 >= a1) break;
        q0++;
        std::string v;
        while (q0 < a1 && src[q0] != '"') {
            if (src[q0] == '\\' && q0 + 1 < a1) { q0++; v.push_back(src[q0]); }
            else v.push_back(src[q0]);
            q0++;
        }
        out.push_back(v);
        p = q0 + 1;
    }
}

void parseIntArray(const std::string& src, size_t a0, size_t a1, std::vector<int32_t>& out) {
    out.clear();
    size_t p = a0;
    while (p < a1) {
        while (p < a1 && !std::isdigit(static_cast<unsigned char>(src[p])) && src[p] != '-') p++;
        if (p >= a1) break;
        char* endPtr = nullptr;
        long v = std::strtol(src.c_str() + p, &endPtr, 10);
        if (endPtr == src.c_str() + p) break;
        out.push_back(static_cast<int32_t>(v));
        p = static_cast<size_t>(endPtr - src.c_str());
    }
}

std::vector<std::pair<size_t, size_t>> extractObjectsInArray(const std::string& src, size_t a0, size_t a1) {
    std::vector<std::pair<size_t, size_t>> objs;
    size_t p = a0;
    while (p < a1) {
        size_t ob = src.find('{', p);
        if (ob == std::string::npos || ob >= a1) break;
        size_t cb = findMatchingBracket(src, ob, '{', '}');
        if (cb == std::string::npos || cb > a1) break;
        objs.push_back({ob, cb});
        p = cb + 1;
    }
    return objs;
}

} // namespace

bool MapLoader::parseWorldManifest(const std::string& jsonText, std::vector<WorldRegistryEntry>& outEntries) {
    size_t a0 = 0, a1 = 0;
    if (!findArrayRange(jsonText, "maps", a0, a1)) return false;
    auto objs = extractObjectsInArray(jsonText, a0, a1);
    if (objs.empty()) return false;
    outEntries.clear();
    for (const auto& r : objs) {
        WorldRegistryEntry e;
        if (!extractIntAfter(jsonText, r.first, "id", e.mapId, r.second)) continue;
        extractStringAfter(jsonText, r.first, "code", e.code, r.second);
        extractStringAfter(jsonText, r.first, "name", e.name, r.second);
        std::string status;
        extractStringAfter(jsonText, r.first, "status", status, r.second);
        e.active = (status == "active");
        extractBoolAfter(jsonText, r.first, "safe", e.safeZone, r.second);
        extractBoolAfter(jsonText, r.first, "hasShrine", e.hasShrine, r.second);
        extractNumberAfter(jsonText, r.first, "mapX", e.mapX, r.second);
        extractNumberAfter(jsonText, r.first, "mapY", e.mapY, r.second);
        size_t l0 = 0, l1 = 0;
        if (findArrayRange(jsonText, "links", l0, l1, r.first, r.second)) {
            parseIntArray(jsonText, l0, l1, e.links);
        }
        size_t n0 = 0, n1 = 0;
        if (findArrayRange(jsonText, "npcs", n0, n1, r.first, r.second)) {
            parseStringArray(jsonText, n0, n1, e.npcs);
        }
        outEntries.push_back(e);
    }
    return !outEntries.empty();
}

bool MapLoader::parseMapJson(const std::string& jsonText, MapDefinition& outMap) {
    if (jsonText.size() < 20) return false;
    MapDefinition m;
    if (!extractIntAfter(jsonText, 0, "mapId", m.mapId)) return false;
    if (!extractNumberAfter(jsonText, 0, "width", m.width) || m.width < 320.0f) return false;
    extractNumberAfter(jsonText, 0, "height", m.height);
    extractNumberAfter(jsonText, 0, "groundY", m.groundY);
    extractStringAfter(jsonText, 0, "code", m.code);
    extractStringAfter(jsonText, 0, "name", m.name);
    extractStringAfter(jsonText, 0, "subtitle", m.subtitle);
    extractStringAfter(jsonText, 0, "theme", m.theme);
    extractStringAfter(jsonText, 0, "weather", m.weather);
    extractBoolAfter(jsonText, 0, "safeZone", m.safeZone);
    extractBoolAfter(jsonText, 0, "multiLayer", m.multiLayer);

    size_t spPos = jsonText.find("\"spawn\"");
    if (spPos != std::string::npos) {
        size_t ob = jsonText.find('{', spPos);
        if (ob != std::string::npos) {
            size_t cb = findMatchingBracket(jsonText, ob, '{', '}');
            if (cb != std::string::npos) {
                extractNumberAfter(jsonText, ob, "x", m.spawnX, cb);
                extractNumberAfter(jsonText, ob, "y", m.spawnY, cb);
            }
        }
    }

    size_t a0 = 0, a1 = 0;
    if (findArrayRange(jsonText, "terrain", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            TerrainSegment seg;
            extractNumberAfter(jsonText, r.first, "x0", seg.x0, r.second);
            extractNumberAfter(jsonText, r.first, "x1", seg.x1, r.second);
            extractNumberAfter(jsonText, r.first, "y", seg.y, r.second);
            extractBoolAfter(jsonText, r.first, "water", seg.water, r.second);
            if (seg.x1 > seg.x0) m.terrain.push_back(seg);
        }
    }
    if (m.terrain.empty()) {
        m.terrain.push_back({0.0f, m.width, m.groundY, false});
    }

    if (findArrayRange(jsonText, "platforms", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            Platform pl;
            extractNumberAfter(jsonText, r.first, "x", pl.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", pl.y, r.second);
            extractNumberAfter(jsonText, r.first, "w", pl.w, r.second);
            extractIntAfter(jsonText, r.first, "tile", pl.tile, r.second);
            if (pl.w > 8.0f) m.platforms.push_back(pl);
        }
    }

    if (findArrayRange(jsonText, "portals", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            PortalDef pt;
            extractStringAfter(jsonText, r.first, "id", pt.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", pt.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", pt.y, r.second);
            extractIntAfter(jsonText, r.first, "targetMapId", pt.targetMapId, r.second);
            extractStringAfter(jsonText, r.first, "targetPortalId", pt.targetPortalId, r.second);
            pt.spawnX = pt.x;
            pt.spawnY = pt.y;
            extractNumberAfter(jsonText, r.first, "spawnX", pt.spawnX, r.second);
            extractNumberAfter(jsonText, r.first, "spawnY", pt.spawnY, r.second);
            extractStringAfter(jsonText, r.first, "label", pt.label, r.second);
            extractBoolAfter(jsonText, r.first, "locked", pt.locked, r.second);
            extractStringAfter(jsonText, r.first, "lockedMessage", pt.lockedMessage, r.second);
            extractIntAfter(jsonText, r.first, "requiresCocoons", pt.requiresCocoons, r.second);
            extractBoolAfter(jsonText, r.first, "requiresSpiderQueen", pt.requiresSpiderQueen, r.second);
            extractStringAfter(jsonText, r.first, "requiresMech", pt.requiresMech, r.second);
            if (!pt.id.empty()) m.portals.push_back(pt);
        }
    }

    if (findArrayRange(jsonText, "shrines", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            ShrineDef sh;
            extractStringAfter(jsonText, r.first, "id", sh.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", sh.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", sh.y, r.second);
            extractStringAfter(jsonText, r.first, "name", sh.name, r.second);
            m.shrines.push_back(sh);
        }
    }

    if (findArrayRange(jsonText, "chests", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            ChestDef ch;
            extractIntAfter(jsonText, r.first, "id", ch.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", ch.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", ch.y, r.second);
            extractStringAfter(jsonText, r.first, "name", ch.name, r.second);
            extractIntAfter(jsonText, r.first, "moneyReward", ch.moneyReward, r.second);
            extractIntAfter(jsonText, r.first, "expReward", ch.expReward, r.second);
            extractBoolAfter(jsonText, r.first, "rare", ch.rare, r.second);
            size_t i0 = 0, i1 = 0;
            if (findArrayRange(jsonText, "items", i0, i1, r.first, r.second)) {
                parseStringArray(jsonText, i0, i1, ch.items);
            }
            m.chests.push_back(ch);
        }
    }

    if (findArrayRange(jsonText, "discoveries", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            DiscoveryDef d;
            extractStringAfter(jsonText, r.first, "id", d.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", d.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", d.y, r.second);
            extractStringAfter(jsonText, r.first, "name", d.name, r.second);
            extractIntAfter(jsonText, r.first, "expReward", d.expReward, r.second);
            extractIntAfter(jsonText, r.first, "moneyReward", d.moneyReward, r.second);
            extractStringAfter(jsonText, r.first, "desc", d.desc, r.second);
            if (!d.id.empty()) m.discoveries.push_back(d);
        }
    }

    if (findArrayRange(jsonText, "npcs", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            NpcDef n;
            extractStringAfter(jsonText, r.first, "id", n.id, r.second);
            extractStringAfter(jsonText, r.first, "name", n.name, r.second);
            extractStringAfter(jsonText, r.first, "sprite", n.sprite, r.second);
            extractStringAfter(jsonText, r.first, "portrait", n.portrait, r.second);
            extractNumberAfter(jsonText, r.first, "x", n.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", n.y, r.second);
            extractStringAfter(jsonText, r.first, "role", n.role, r.second);
            size_t d0 = 0, d1 = 0;
            if (findArrayRange(jsonText, "dialogues", d0, d1, r.first, r.second)) {
                parseStringArray(jsonText, d0, d1, n.dialogues);
            }
            if (!n.id.empty()) m.npcs.push_back(n);
        }
    }

    if (findArrayRange(jsonText, "spawns", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            SpawnPointDef sp;
            extractIntAfter(jsonText, r.first, "type", sp.type, r.second);
            extractNumberAfter(jsonText, r.first, "x", sp.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", sp.y, r.second);
            extractBoolAfter(jsonText, r.first, "elite", sp.elite, r.second);
            if (!m.safeZone) m.spawns.push_back(sp);
        }
    }

    if (findArrayRange(jsonText, "landmarks", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            LandmarkDef lm;
            extractStringAfter(jsonText, r.first, "kind", lm.kind, r.second);
            extractNumberAfter(jsonText, r.first, "x", lm.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", lm.y, r.second);
            extractNumberAfter(jsonText, r.first, "w", lm.w, r.second);
            extractNumberAfter(jsonText, r.first, "h", lm.h, r.second);
            if (!lm.kind.empty()) m.landmarks.push_back(lm);
        }
    }


    if (findArrayRange(jsonText, "solids", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            SolidRect sr;
            extractNumberAfter(jsonText, r.first, "x", sr.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", sr.y, r.second);
            extractNumberAfter(jsonText, r.first, "w", sr.w, r.second);
            extractNumberAfter(jsonText, r.first, "h", sr.h, r.second);
            std::string k;
            extractStringAfter(jsonText, r.first, "kind", k, r.second);
            sr.kind = (k == "wall") ? 1 : ((k == "ceiling") ? 2 : 0);
            extractStringAfter(jsonText, r.first, "revealedByMech", sr.revealedByMech, r.second);
            sr.active = sr.revealedByMech.empty();
            if (sr.w > 2.0f && sr.h > 2.0f) m.solids.push_back(sr);
        }
    }

    if (findArrayRange(jsonText, "movingPlatforms", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            MovingPlatformDef mp;
            extractStringAfter(jsonText, r.first, "id", mp.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", mp.baseX, r.second);
            extractNumberAfter(jsonText, r.first, "y", mp.baseY, r.second);
            extractNumberAfter(jsonText, r.first, "w", mp.w, r.second);
            extractNumberAfter(jsonText, r.first, "h", mp.h, r.second);
            extractNumberAfter(jsonText, r.first, "dx", mp.rangeX, r.second);
            extractNumberAfter(jsonText, r.first, "dy", mp.rangeY, r.second);
            extractNumberAfter(jsonText, r.first, "rangeX", mp.rangeX, r.second);
            extractNumberAfter(jsonText, r.first, "rangeY", mp.rangeY, r.second);
            extractNumberAfter(jsonText, r.first, "speed", mp.speed, r.second);
            extractNumberAfter(jsonText, r.first, "warnSec", mp.warnSec, r.second);
            extractNumberAfter(jsonText, r.first, "respawnSec", mp.respawnSec, r.second);
            extractNumberAfter(jsonText, r.first, "pauseSec", mp.pauseSec, r.second);
            extractStringAfter(jsonText, r.first, "requiresMech", mp.requiresMech, r.second);
            std::string k;
            extractStringAfter(jsonText, r.first, "kind", k, r.second);
            if (k == "collapsing") mp.kind = MPLAT_COLLAPSING;
            else if (k == "moving_silk") mp.kind = MPLAT_SILK;
            else if (k == "elevator") mp.kind = MPLAT_ELEVATOR;
            else mp.kind = MPLAT_STONE;
            m.movingPlatforms.push_back(mp);
        }
    }

    if (findArrayRange(jsonText, "hazards", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            HazardDef hz;
            extractStringAfter(jsonText, r.first, "id", hz.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", hz.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", hz.y, r.second);
            extractNumberAfter(jsonText, r.first, "w", hz.w, r.second);
            extractNumberAfter(jsonText, r.first, "h", hz.h, r.second);
            extractIntAfter(jsonText, r.first, "dmg", hz.dmg, r.second);
            extractIntAfter(jsonText, r.first, "hp", hz.hp, r.second);
            extractNumberAfter(jsonText, r.first, "tickSec", hz.tickSec, r.second);
            extractNumberAfter(jsonText, r.first, "triggerDist", hz.triggerDist, r.second);
            extractNumberAfter(jsonText, r.first, "radius", hz.radius, r.second);
            extractNumberAfter(jsonText, r.first, "cycleSec", hz.cycleSec, r.second);
            extractStringAfter(jsonText, r.first, "disabledByMech", hz.disabledByMech, r.second);
            std::string k;
            extractStringAfter(jsonText, r.first, "kind", k, r.second);
            if (k == "sticky_web") hz.kind = HZ_STICKY_WEB;
            else if (k == "stalactite") hz.kind = HZ_STALACTITE;
            else if (k == "poison_sac") hz.kind = HZ_POISON_SAC;
            else if (k == "spider_egg") hz.kind = HZ_SPIDER_EGG;
            else if (k == "toxic_mist") hz.kind = HZ_TOXIC_MIST;
            else if (k == "deep_water") hz.kind = HZ_DEEP_WATER;
            else if (k == "shallow_water") hz.kind = HZ_SHALLOW_WATER;
            else if (k == "waterfall_curtain") hz.kind = HZ_WATERFALL_CURTAIN;
            else if (k == "wind_vent") hz.kind = HZ_WIND_VENT;
            else if (k == "dart_trap") hz.kind = HZ_DART_TRAP;
            else hz.kind = HZ_POISON_POOL;
            m.hazards.push_back(hz);
        }
    }

    if (findArrayRange(jsonText, "mechanisms", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            MechanismDef mc;
            extractStringAfter(jsonText, r.first, "id", mc.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", mc.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", mc.y, r.second);
            extractNumberAfter(jsonText, r.first, "w", mc.w, r.second);
            extractNumberAfter(jsonText, r.first, "h", mc.h, r.second);
            extractNumberAfter(jsonText, r.first, "gateX", mc.gateX, r.second);
            extractNumberAfter(jsonText, r.first, "gateY", mc.gateY, r.second);
            extractIntAfter(jsonText, r.first, "hp", mc.hp, r.second);
            extractIntAfter(jsonText, r.first, "order", mc.order, r.second);
            extractIntAfter(jsonText, r.first, "targetState", mc.targetState, r.second);
            extractStringAfter(jsonText, r.first, "name", mc.name, r.second);
            extractStringAfter(jsonText, r.first, "requiresMech", mc.requiresMech, r.second);
            extractStringAfter(jsonText, r.first, "hint", mc.hint, r.second);
            std::string k;
            extractStringAfter(jsonText, r.first, "kind", k, r.second);
            if (k == "stone_rune") mc.kind = MECH_STONE_RUNE;
            else if (k == "shortcut_lever") mc.kind = MECH_SHORTCUT_LEVER;
            else if (k == "fake_wall") mc.kind = MECH_FAKE_WALL;
            else if (k == "mist_bell") mc.kind = MECH_MIST_BELL;
            else if (k == "crystal_prism") mc.kind = MECH_CRYSTAL_PRISM;
            else if (k == "elevator_lever") mc.kind = MECH_ELEVATOR_LEVER;
            else if (k == "statue_rotate") mc.kind = MECH_STATUE_ROTATE;
            else if (k == "temple_lantern") mc.kind = MECH_TEMPLE_LANTERN;
            else if (k == "temple_bell") mc.kind = MECH_TEMPLE_BELL;
            else if (k == "temple_rune_disc") mc.kind = MECH_TEMPLE_RUNE_DISC;
            else if (k == "cave_hidden_lantern") mc.kind = MECH_CAVE_HIDDEN_LANTERN;
            else if (k == "cave_clue_tablet") mc.kind = MECH_CAVE_CLUE_TABLET;
            else if (k == "cave_mirror_dial") mc.kind = MECH_CAVE_MIRROR_DIAL;
            else if (k == "mountain_winch") mc.kind = MECH_MOUNTAIN_WINCH;
            else if (k == "spirit_seal_pillar") mc.kind = MECH_SPIRIT_SEAL_PILLAR;
            else if (k == "spirit_ritual_altar") mc.kind = MECH_SPIRIT_SEAL_ALTAR;
            else mc.kind = MECH_SEAL_COCOON;
            m.mechanisms.push_back(mc);
        }
    }

    if (findArrayRange(jsonText, "rooms", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            RoomDef rm;
            extractStringAfter(jsonText, r.first, "id", rm.id, r.second);
            extractStringAfter(jsonText, r.first, "name", rm.name, r.second);
            extractIntAfter(jsonText, r.first, "tier", rm.tier, r.second);
            extractNumberAfter(jsonText, r.first, "x0", rm.x0, r.second);
            extractNumberAfter(jsonText, r.first, "y0", rm.y0, r.second);
            extractNumberAfter(jsonText, r.first, "x1", rm.x1, r.second);
            extractNumberAfter(jsonText, r.first, "y1", rm.y1, r.second);
            extractBoolAfter(jsonText, r.first, "secret", rm.secret, r.second);
            m.rooms.push_back(rm);
        }
    }

    if (findArrayRange(jsonText, "storyAnchors", a0, a1)) {
        for (const auto& r : extractObjectsInArray(jsonText, a0, a1)) {
            StoryAnchorDef sa;
            extractStringAfter(jsonText, r.first, "id", sa.id, r.second);
            extractNumberAfter(jsonText, r.first, "x", sa.x, r.second);
            extractNumberAfter(jsonText, r.first, "y", sa.y, r.second);
            extractStringAfter(jsonText, r.first, "role", sa.role, r.second);
            extractStringAfter(jsonText, r.first, "note", sa.note, r.second);
            if (!sa.id.empty()) m.storyAnchors.push_back(sa);
        }
    }

    size_t baPos = jsonText.find("\"bossArena\"");
    if (baPos != std::string::npos) {
        size_t ob = jsonText.find('{', baPos);
        if (ob != std::string::npos) {
            size_t cb = findMatchingBracket(jsonText, ob, '{', '}');
            if (cb != std::string::npos) {
                m.hasBossArena = true;
                extractIntAfter(jsonText, ob, "bossType", m.bossArena.bossType, cb);
                extractNumberAfter(jsonText, ob, "triggerX", m.bossArena.triggerX, cb);
                extractNumberAfter(jsonText, ob, "minX", m.bossArena.minX, cb);
                extractNumberAfter(jsonText, ob, "maxX", m.bossArena.maxX, cb);
                extractNumberAfter(jsonText, ob, "floorY", m.bossArena.floorY, cb);
                extractNumberAfter(jsonText, ob, "ceilingY", m.bossArena.ceilingY, cb);
            }
        }
    }
    outMap = m;
    return true;
}

bool MapLoader::parseShopJson(const std::string& jsonText, std::vector<ShopOffer>& outOffers) {
    size_t a0 = 0, a1 = 0;
    if (!findArrayRange(jsonText, "items", a0, a1)) return false;
    auto objs = extractObjectsInArray(jsonText, a0, a1);
    if (objs.empty()) return false;
    outOffers.clear();
    for (const auto& r : objs) {
        ShopOffer o;
        extractStringAfter(jsonText, r.first, "itemId", o.itemId, r.second);
        extractIntAfter(jsonText, r.first, "price", o.price, r.second);
        extractIntAfter(jsonText, r.first, "qty", o.qty, r.second);
        if (!o.itemId.empty() && o.price > 0) outOffers.push_back(o);
    }
    return !outOffers.empty();
}

std::vector<WorldRegistryEntry> MapLoader::defaultWorldRegistry() {
    return {
        {101, "huyet_nguyet:101", "Cổng Huyết Nguyệt", true, false, false, 0.10f, 0.56f, {102}, {"Lão Mộc Sư"}},
        {102, "huyet_nguyet:102", "Làng Phong Nguyệt", true, true, true, 0.23f, 0.52f, {101, 103}, {"Trưởng làng Genzo", "Thợ rèn Tetsuya", "Thương nhân Akane", "Ninja Hayate", "Dân làng Haru"}},
        {103, "huyet_nguyet:103", "Rừng Lá Máu", true, false, true, 0.37f, 0.50f, {102, 104, 106}, {}},
        {104, "huyet_nguyet:104", "Hang Nhện Quỷ", true, false, true, 0.50f, 0.68f, {103, 105}, {}},
        {105, "huyet_nguyet:105", "Sào Huyệt Nhện", true, false, true, 0.63f, 0.72f, {104, 108}, {}},
        {106, "huyet_nguyet:106", "Thung Lũng Sương", true, false, true, 0.50f, 0.34f, {103, 107}, {}},
        {107, "huyet_nguyet:107", "Suối Linh Hồn", true, false, true, 0.63f, 0.30f, {106, 108}, {}},
        {108, "huyet_nguyet:108", "Phế Tích Cổ", true, false, true, 0.73f, 0.50f, {105, 107, 109}, {}},
        {109, "huyet_nguyet:109", "Đền Phong Ấn", true, false, true, 0.81f, 0.48f, {108, 110, 111}, {}},
        {110, "huyet_nguyet:110", "Hang Bí Mật", false, false, false, 0.81f, 0.72f, {109}, {}},
        {111, "huyet_nguyet:111", "Núi Huyết Nguyệt", true, false, true, 0.89f, 0.38f, {109, 112}, {}},
        {112, "huyet_nguyet:112", "Lãnh Địa Sói Thần", true, false, true, 0.94f, 0.24f, {111}, {}}
    };
}

MapDefinition MapLoader::buildDefaultMap101() {
    MapDefinition m;
    m.mapId = 101;
    m.code = "huyet_nguyet:101";
    m.name = "Cổng Huyết Nguyệt";
    m.subtitle = "Cánh cổng giữa hai cõi";
    m.theme = "blood_gate";
    m.width = 1440.0f;
    m.groundY = 192.0f;
    m.safeZone = false;
    m.weather = "mist_leaves";
    m.spawnX = 116.0f;
    m.spawnY = 192.0f;
    m.terrain = { {0.0f, 460.0f, 192.0f, false}, {460.0f, 620.0f, 196.0f, true}, {620.0f, 1440.0f, 192.0f, false} };
    m.platforms = { {468.0f, 182.0f, 144.0f, 2}, {490.0f, 146.0f, 92.0f, 2}, {620.0f, 116.0f, 170.0f, 2}, {830.0f, 144.0f, 96.0f, 2} };
    m.portals = {
        {"p101_to_base", 54.0f, 192.0f, 0, "", 116.0f, 192.0f, "Trở về Làng Gốc", false, ""},
        {"p101_to_102", 1384.0f, 192.0f, 102, "p102_from_101", 1296.0f, 192.0f, "Làng Phong Nguyệt", false, ""}
    };
    m.discoveries = {
        {"disc_101_rift_stone", 706.0f, 116.0f, "Bia Cổ Khe Nứt", 60, 45, "Khám phá Bia Cổ Khe Nứt!"}
    };
    m.npcs = {
        {"lao_moc_su", "Lão Mộc Sư", "npc", "npc", 330.0f, 192.0f, "dialogue", {
            "Lão Mộc Sư: Cổng Huyết Nguyệt đã mở lại, hãy đi về phía đông tới Làng Phong Nguyệt."
        }}
    };
    m.spawns = {
        {ENT_MOB_WOLF, 1020.0f, 192.0f, false},
        {ENT_MOB_WOLF, 1165.0f, 192.0f, false},
        {ENT_MOB_WOLF, 1270.0f, 192.0f, false}
    };
    return m;
}

MapDefinition MapLoader::buildDefaultMap102() {
    MapDefinition m;
    m.mapId = 102;
    m.code = "huyet_nguyet:102";
    m.name = "Làng Phong Nguyệt";
    m.subtitle = "Thung lũng lá phong yên bình";
    m.theme = "maple_village";
    m.width = 2200.0f;
    m.groundY = 192.0f;
    m.safeZone = true;
    m.weather = "sakura_maple";
    m.spawnX = 136.0f;
    m.spawnY = 192.0f;
    m.terrain = { {0.0f, 940.0f, 192.0f, false}, {940.0f, 1090.0f, 198.0f, true}, {1090.0f, 2200.0f, 192.0f, false} };
    m.platforms = {
        {236.0f, 134.0f, 164.0f, 2}, {450.0f, 146.0f, 110.0f, 2},
        {640.0f, 124.0f, 210.0f, 2}, {690.0f, 78.0f, 112.0f, 2},
        {946.0f, 182.0f, 136.0f, 2}, {1140.0f, 132.0f, 166.0f, 2},
        {1480.0f, 134.0f, 156.0f, 2}, {1790.0f, 134.0f, 164.0f, 2}
    };
    m.portals = {
        {"p102_from_101", 56.0f, 192.0f, 101, "p101_to_102", 136.0f, 192.0f, "Cổng Huyết Nguyệt", false, ""},
        {"p102_to_103", 2138.0f, 192.0f, 103, "p103_from_102", 2050.0f, 192.0f, "Rừng Lá Máu", false, ""}
    };
    m.shrines = { {"shrine_102_village", 584.0f, 192.0f, "Bia Phong Nguyệt"} };
    m.discoveries = {
        {"disc_102_dojo_crest", 746.0f, 78.0f, "Nóc Võ Đường Phong Nguyệt", 75, 60, "Khám phá Nóc Võ Đường Phong Nguyệt!"}
    };
    m.npcs = {
        {"npc_genzo", "Trưởng làng Genzo", "npc_genzo", "npc_genzo", 470.0f, 192.0f, "dialogue", {"Trưởng làng Genzo: Chào mừng đến Làng Phong Nguyệt."}},
        {"npc_hayate", "Ninja hướng dẫn Hayate", "npc_hayate", "npc_hayate", 815.0f, 192.0f, "dialogue", {"Ninja Hayate: Hãy tận dụng Nhảy Đôi ở Rừng Lá Máu."}},
        {"npc_tetsuya", "Thợ rèn Tetsuya", "npc_tetsuya", "npc_tetsuya", 1225.0f, 192.0f, "blacksmith", {"Thợ rèn Tetsuya: Đưa trang bị đây ta rèn cho!"}},
        {"npc_akane", "Thương nhân Akane", "npc_akane", "npc_akane", 1560.0f, 192.0f, "shop", {"Thương nhân Akane: Mời xem dược phẩm và Huyết Thạch!"}},
        {"npc_haru", "Dân làng Haru", "npc_haru", "npc_haru", 1870.0f, 192.0f, "dialogue", {"Dân làng Haru: Đèn lồng đỏ giúp mọi người an tâm hơn."}}
    };
    return m;
}

MapDefinition MapLoader::buildDefaultMap103() {
    MapDefinition m;
    m.mapId = 103;
    m.code = "huyet_nguyet:103";
    m.name = "Rừng Lá Máu";
    m.subtitle = "Rừng phong rậm rạp chia hai ngã";
    m.theme = "crimson_forest";
    m.width = 2640.0f;
    m.groundY = 192.0f;
    m.safeZone = false;
    m.weather = "light_rain";
    m.spawnX = 132.0f;
    m.spawnY = 192.0f;
    m.terrain = {
        {0.0f, 920.0f, 192.0f, false}, {920.0f, 1060.0f, 198.0f, true},
        {1060.0f, 1740.0f, 192.0f, false}, {1740.0f, 1880.0f, 198.0f, true},
        {1880.0f, 2640.0f, 192.0f, false}
    };
    m.platforms = {
        {290.0f, 144.0f, 118.0f, 2}, {480.0f, 118.0f, 124.0f, 2}, {670.0f, 88.0f, 156.0f, 2},
        {928.0f, 180.0f, 124.0f, 2}, {1260.0f, 142.0f, 128.0f, 2}, {1450.0f, 118.0f, 132.0f, 2},
        {1620.0f, 92.0f, 140.0f, 2}, {1750.0f, 182.0f, 120.0f, 2}, {2020.0f, 144.0f, 130.0f, 2},
        {2230.0f, 136.0f, 136.0f, 2}, {2420.0f, 118.0f, 190.0f, 2}
    };
    m.portals = {
        {"p103_from_102", 56.0f, 192.0f, 102, "p102_to_103", 132.0f, 192.0f, "Làng Phong Nguyệt", false, ""},
        {"p103_to_104", 2555.0f, 192.0f, 104, "p104_from_103", 2460.0f, 192.0f, "Hang Nhện Quỷ", true,
         "Lối vào Hang Nhện Quỷ bị mạng nhện phong ấn — sẽ mở ở Đợt 3.5B6B."},
        {"p103_to_106", 2525.0f, 118.0f, 106, "p106_from_103", 2450.0f, 118.0f, "Thung Lũng Sương", true,
         "Sương độc dày đặc chắn lối Thung Lũng Sương — sẽ mở ở Đợt 3.5B6B."}
    };
    m.shrines = { {"shrine_103_forest", 1145.0f, 192.0f, "Bia Rừng Lá Máu"} };
    m.chests = { {8103, 1690.0f, 92.0f, "Rương Gỗ Rừng Sâu", 180, 110, false, {"pot_hp_small", "pot_mp_small", "mat_blood_stone"}} };
    m.discoveries = {
        {"disc_103_tree_hollow", 748.0f, 88.0f, "Hốc Cây Phong Cổ", 80, 55, "Khám phá Hốc Cây Phong Cổ!"},
        {"disc_103_seal_shrine", 1516.0f, 118.0f, "Miếu Hoang Bùa Chú", 90, 65, "Khám phá Miếu Hoang Bùa Chú!"}
    };
    m.spawns = {
        {ENT_MOB_WOLF, 420.0f, 192.0f, false}, {ENT_MOB_WOLF, 580.0f, 192.0f, false},
        {ENT_MOB_WISP, 730.0f, 152.0f, false}, {ENT_MOB_WOLF, 850.0f, 192.0f, false},
        {ENT_MOB_WOLF, 1310.0f, 192.0f, false}, {ENT_MOB_WISP, 1470.0f, 150.0f, false},
        {ENT_MOB_WOLF, 1610.0f, 192.0f, false}, {ENT_MOB_WISP, 1940.0f, 152.0f, false},
        {ENT_MOB_WOLF, 2050.0f, 192.0f, false}, {ENT_MOB_SHADOW_NINJA, 2180.0f, 192.0f, true},
        {ENT_MOB_WOLF, 2310.0f, 192.0f, false}, {ENT_MOB_WISP, 2370.0f, 146.0f, false}
    };
    return m;
}

std::vector<ShopOffer> MapLoader::defaultAkaneShop() {
    return {
        {"pot_hp_small", 40, 1},
        {"pot_hp_large", 120, 1},
        {"pot_mp_small", 40, 1},
        {"pot_mp_large", 120, 1},
        {"mat_blood_stone", 90, 1}
    };
}

} // namespace ns3exp
