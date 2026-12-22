#pragma once
#include "unified_combat_types.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace ns3 {
namespace combat {

struct UnifiedCombatSaveBlob {
    int32_t schemaVersion = 2;
    int32_t equippedSwordId = static_cast<int32_t>(SwordId::KATANA);
    uint32_t ownedSwordsMask = 0x01u; // Bit 0 = Katana always owned
    std::array<int32_t, 4> trialStates{0, 0, 0, 0}; // 0=locked,1=available,2=in_progress,3=completed
    uint32_t trialRewardClaimedMask = 0u; // Bit 0..3 = reward claimed for arena 201..204
    std::array<int32_t, 4> skillLevels{0, 0, 0, 0}; // keys 1,3,7,9 (0..5)
    int32_t skillPointsEarned = 0;
    int32_t skillPointsSpent = 0;
    uint32_t skillPointMilestonesMask = 0u; // Monotonic bitmask of gameplay SP milestones claimed (max 16)
    std::array<int32_t, 4> skillCooldownMs{0, 0, 0, 0};
    bool legacyShopOwnershipPreserved = false;
    std::string journeyId;

    int32_t availableSkillPoints() const {
        const int32_t rem = skillPointsEarned - skillPointsSpent;
        return rem > 0 ? rem : 0;
    }

    bool ownsSword(SwordId id) const {
        const int32_t idx = static_cast<int32_t>(id);
        if (idx < 0 || idx >= kMaxSwords) {
            return false;
        }
        return (ownedSwordsMask & (1u << static_cast<uint32_t>(idx))) != 0u;
    }

    void grantSword(SwordId id) {
        const int32_t idx = static_cast<int32_t>(id);
        if (idx >= 0 && idx < kMaxSwords) {
            ownedSwordsMask |= (1u << static_cast<uint32_t>(idx));
        }
    }
};

// Decoupled interface for durable persistence (both standalone atomic file bridge & 4.0B3 adapter)
class IUnifiedPersistenceBridge {
public:
    virtual ~IUnifiedPersistenceBridge() = default;
    virtual bool isDurable() const { return false; }
    virtual bool isWritePermitted() const { return true; }
    virtual bool loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) = 0;
    virtual bool saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) = 0;
    virtual std::string serializeBlob(const UnifiedCombatSaveBlob& blob) const = 0;
    virtual bool deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const = 0;
};

// RAM-only test double (never reported as durableSave=1)
class InMemoryPersistenceBridge : public IUnifiedPersistenceBridge {
public:
    bool isDurable() const override { return false; }
    bool loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) override;
    bool saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) override;
    std::string serializeBlob(const UnifiedCombatSaveBlob& blob) const override;
    bool deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const override;

    void clear();

private:
    std::string lastJourneyId_;
    std::string serializedPayload_;
};

/**
 * 4.0CDE Fix5 — Independent Atomic File Persistence Bridge keyed strictly by authoritative journeyId.
 * - Uses temp file + fsync + .bak backup + atomic rename (never touches base RMS or B3 files).
 * - Rejects hardcoded/synthetic placeholder journeyIds ("journey_default_active", "qa_in_memory_session").
 * - Validates FNV-1a checksum, schema v2, and exact journeyId match on BOTH main and .bak files.
 * - Never auto-adopts ownerless legacy data or cross-owner .bak backups.
 * - Refuses all loads/saves if identityVerified == false or recoveryLocked == true.
 */
class FilePersistenceBridge : public IUnifiedPersistenceBridge {
public:
    FilePersistenceBridge(std::string saveRootDir, bool identityVerified, bool recoveryLocked);

    static bool isForbiddenPlaceholderJourneyId(const std::string& journeyId);

    bool isDurable() const override { return !saveRootDir_.empty() && identityVerified_ && !recoveryLocked_; }
    bool isWritePermitted() const override { return isDurable(); }

    void setSecurityGate(bool identityVerified, bool recoveryLocked);
    void setFaultInjectKillBeforeRename(bool enable) { faultKillBeforeRename_ = enable; }

    bool loadCombatBlob(const std::string& journeyId, UnifiedCombatSaveBlob& outBlob) override;
    bool saveCombatBlob(const std::string& journeyId, const UnifiedCombatSaveBlob& blob) override;
    std::string serializeBlob(const UnifiedCombatSaveBlob& blob) const override;
    bool deserializeBlob(const std::string& data, UnifiedCombatSaveBlob& outBlob) const override;

    std::string mainPathForJourney(const std::string& journeyId) const;
    std::string backupPathForJourney(const std::string& journeyId) const;

private:
    static std::string sanitizeJourneyId(const std::string& journeyId);
    static uint32_t fnv1a32(const std::string& s);
    bool tryReadVerified(const std::string& filePath, const std::string& expectedJourneyId, UnifiedCombatSaveBlob& outBlob) const;

    std::string saveRootDir_;
    bool identityVerified_ = false;
    bool recoveryLocked_ = false;
    bool faultKillBeforeRename_ = false;
};

} // namespace combat
} // namespace ns3
