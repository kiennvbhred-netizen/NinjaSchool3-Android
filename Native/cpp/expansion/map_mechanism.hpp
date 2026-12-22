#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace ns3exp {

enum MechanismKind : int32_t {
    MECH_SEAL_COCOON    = 0,
    MECH_STONE_RUNE     = 1,
    MECH_SHORTCUT_LEVER = 2,
    MECH_FAKE_WALL      = 3,
    MECH_MIST_BELL      = 4,
    MECH_CRYSTAL_PRISM  = 5,
    MECH_ELEVATOR_LEVER = 6,
    MECH_STATUE_ROTATE  = 7,
    // 3.5B6D2: Map 109 internal temple mechanisms
    MECH_TEMPLE_LANTERN   = 8,
    MECH_TEMPLE_BELL      = 9,
    MECH_TEMPLE_RUNE_DISC = 10,
    // 3.5B6D3: Map 109->110 Secret Cave Mechanisms
    MECH_CAVE_HIDDEN_LANTERN = 11,
    MECH_CAVE_CLUE_TABLET    = 12,
    MECH_CAVE_MIRROR_DIAL    = 13,
    // 3.5B6E1: Map 111 Mountain Two-Way Winch Shortcut
    MECH_MOUNTAIN_WINCH      = 14,
    // 3.5B6F Fix1: Map 107 Spirit Seal Ritual (2 Pillars + Central Altar)
    MECH_SPIRIT_SEAL_PILLAR  = 15,
    MECH_SPIRIT_SEAL_ALTAR   = 16
};

struct MechanismDef {
    std::string id;
    int32_t kind = MECH_SEAL_COCOON;
    float x = 0.0f;
    float y = 0.0f;
    float w = 40.0f;
    float h = 64.0f;
    float gateX = 0.0f;
    float gateY = 0.0f;
    int32_t hp = 120;
    int32_t order = 0; // for stone_rune / mirror_dial (1, 2, 3)
    int32_t targetState = 0; // for cave_mirror_dial target angle (0..3)
    std::string name;
    std::string requiresMech;
    std::string hint;
};

struct MechanismRuntime {
    MechanismDef def;
    int32_t hp = 120;
    int32_t state = 0; // 0=intact/closed, 1=cracked/activated, 2=broken/done
    size_t linkedSolidIdx = static_cast<size_t>(-1);
};

struct MechanismEvent {
    bool cocoonBroken = false;
    bool allCocoonsBroken = false;
    bool puzzleCompleted = false;
    bool shortcutOpened = false;
    bool fakeWallBroken = false;
    bool mistBellRung = false;
    bool crystalPrismActivated = false;
    bool elevatorCalled = false;
    bool statueRotated = false;
    bool templeLanternLit = false;
    bool templeBellRung = false;
    bool templeRuneActivated = false;
    bool templeBossGateOpened = false;
    bool caveLanternLit = false;
    bool caveClueRead = false;
    bool caveMirrorRotated = false;
    bool caveMirrorsSolved = false;
    bool caveShortcutUsed = false;
    bool mountainWinchUsed = false;
    bool mountainWinchUnlocked = false;
    int32_t mountainWinchOrder = 0;
    bool spiritPillarLit = false;
    bool spiritAltarClaimed = false;
    int32_t spiritPillarsLitCount = 0;
    std::string targetElevatorId;
    int32_t elevatorPreferEnd = -1;
    std::string message;
    std::string brokenId;
    int32_t expReward = 0;
    int32_t moneyReward = 0;
};

class MapMechanismSystem {
public:
    MapMechanismSystem() = default;

    void clear();
    void load(const std::vector<MechanismDef>& defs,
              const std::set<std::string>& brokenCocoons,
              const std::set<std::string>& openedShortcuts,
              const std::set<std::string>& solvedMechs,
              const int32_t* caveMirrorAngles = nullptr,
              bool hasSpiritSeal = false);

    // Melee slash can break Kén Phong Ấn and Fake Walls!
    MechanismEvent applyMeleeSlash(float minX, float maxX, float minY, float maxY, int32_t dmg,
                                   std::set<std::string>& brokenCocoons,
                                   std::set<std::string>& solvedMechs);

    // Player interact button can activate Stone Runes and One-Way Shortcut Levers!
    MechanismEvent tryInteract(float px, float py,
                               std::set<std::string>& openedShortcuts,
                               std::set<std::string>& solvedMechs,
                               int32_t* caveMirrorAngles = nullptr,
                               bool hasSpiritSeal = false);
    int32_t countSpiritPillarsLit() const;

    bool hasNearbyInteractable(float px, float py, std::string& outLabel) const;

    int32_t countBrokenCocoons() const;
    int32_t totalCocoons() const;
    int32_t puzzleMask() const;
    int32_t shortcutsMask() const;
    bool isPuzzleSolved() const { return puzzleSolved_; }
    bool isTempleBossGateReady() const;
    int32_t countTempleMechanismsDone() const;
    int32_t countCaveMirrorsMatched() const;
    bool isCaveMirrorsSolved() const;

    const std::vector<MechanismRuntime>& mechanisms() const { return mechs_; }
    std::vector<MechanismRuntime>& mechanismsMutable() { return mechs_; }

private:
    std::vector<MechanismRuntime> mechs_;
    int32_t runeNextOrder_ = 1;
    bool puzzleSolved_ = false;
};

} // namespace ns3exp
