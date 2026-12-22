#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ns3unified {

enum class FieldStatus : int32_t {
    MATCH = 0,
    BASE_ONLY = 1,
    EXPANSION_ONLY = 2,
    CONFLICT = 3,
    MISSING = 4,
    INVALID = 5,
    UNVERIFIED = 6
};

enum class FieldSource : int32_t {
    NONE = 0,
    ORIGINAL_GAME = 1,
    EXPANSION_HD = 2,
    BOTH_AGREED = 3,
    DERIVED = 4
};

enum class IdentityRelation : int32_t {
    MISSING_BOTH = 0,
    SINGLE_SOURCE_ORIGINAL = 1,
    SINGLE_SOURCE_EXPANSION = 2,
    CONFIRMED_SAME = 3,
    UNVERIFIED_RELATION = 4
};

enum class OriginalSourceKind : int32_t {
    MISSING = 0,
    RMS_VERIFIED = 1,
    RMS_UNVERIFIED = 2,
    LIVE_BRIDGE_SNAPSHOT = 3
};

enum class BalancePolicy : int32_t {
    KEEP_ORIGINAL_BASE_FIRST_ENTRY = 0,   // Option A
    KEEP_HP_MP_RATIO = 1,                 // Option B
    SHARED_BASE_RECOMPUTE_EQUIP = 2       // Option C (Recommended for 4.0C+ design)
};

enum class OriginalMilestonePhase : int32_t {
    INVALID_STAGE = -1,
    PROLOGUE_AKAI = 0,              // G[62] = 0..1
    EARLY_MISSIONS = 1,             // G[62] = 2..4
    PRE_KHOI_MOUNT_AND_ASHIKO = 2,  // G[62] = 11 (Tim thu cuoi), 12 (Dung Ashiko gat can cuu Khoi)
    POST_KHOI_RESCUE = 3,           // G[62] = 5..6
    OSHIN_TOYOTOMI = 4,             // G[62] = 7
    POST_SACRED_BOOK = 5,           // G[62] = 8
    POST_PHOENIX_FEATHER = 6,       // G[62] = 9
    PRE_MUMUTARO_FINALE = 7         // G[62] = 10
};

inline const char* fieldStatusToString(FieldStatus s) {
    switch (s) {
        case FieldStatus::MATCH:          return "MATCH";
        case FieldStatus::BASE_ONLY:      return "BASE_ONLY";
        case FieldStatus::EXPANSION_ONLY: return "EXPANSION_ONLY";
        case FieldStatus::CONFLICT:       return "CONFLICT";
        case FieldStatus::MISSING:        return "MISSING";
        case FieldStatus::INVALID:        return "INVALID";
        case FieldStatus::UNVERIFIED:     return "UNVERIFIED";
    }
    return "UNVERIFIED";
}

inline const char* fieldSourceToString(FieldSource s) {
    switch (s) {
        case FieldSource::NONE:          return "NONE";
        case FieldSource::ORIGINAL_GAME: return "ORIGINAL_GAME";
        case FieldSource::EXPANSION_HD:  return "EXPANSION_HD";
        case FieldSource::BOTH_AGREED:   return "BOTH_AGREED";
        case FieldSource::DERIVED:       return "DERIVED";
    }
    return "NONE";
}

inline const char* identityRelationToString(IdentityRelation r) {
    switch (r) {
        case IdentityRelation::MISSING_BOTH:            return "MISSING_BOTH";
        case IdentityRelation::SINGLE_SOURCE_ORIGINAL:  return "SINGLE_SOURCE_ORIGINAL";
        case IdentityRelation::SINGLE_SOURCE_EXPANSION: return "SINGLE_SOURCE_EXPANSION";
        case IdentityRelation::CONFIRMED_SAME:          return "CONFIRMED_SAME";
        case IdentityRelation::UNVERIFIED_RELATION:     return "UNVERIFIED_RELATION";
    }
    return "UNVERIFIED_RELATION";
}

inline const char* originalSourceKindToString(OriginalSourceKind k) {
    switch (k) {
        case OriginalSourceKind::MISSING:              return "MISSING";
        case OriginalSourceKind::RMS_VERIFIED:         return "RMS_VERIFIED";
        case OriginalSourceKind::RMS_UNVERIFIED:       return "RMS_UNVERIFIED";
        case OriginalSourceKind::LIVE_BRIDGE_SNAPSHOT: return "LIVE_BRIDGE_SNAPSHOT";
    }
    return "MISSING";
}

// Safe clamp helper that never invokes UB with inverted bounds (lo > hi) or 64-bit truncation.
inline bool safeClampInt32(int64_t val, int32_t lo, int32_t hi, int32_t& out) {
    if (lo > hi) {
        return false;
    }
    if (val < static_cast<int64_t>(lo)) {
        out = lo;
        return true;
    }
    if (val > static_cast<int64_t>(hi)) {
        out = hi;
        return true;
    }
    out = static_cast<int32_t>(val);
    return true;
}

inline OriginalMilestonePhase classifyOriginalQuestStage(int32_t g62) {
    // Non-linear milestone mapping verified by Codex 4.0A Fix1:
    // G[62]=11 ("Tim thu cuoi") and G[62]=12 ("Dung Ashiko gat can cuu Khoi")
    // occur BEFORE G[62]=5/6 (post Khoi rescue), NEVER after G[62]=10!
    switch (g62) {
        case 0:
        case 1:  return OriginalMilestonePhase::PROLOGUE_AKAI;
        case 2:
        case 3:
        case 4:  return OriginalMilestonePhase::EARLY_MISSIONS;
        case 11:
        case 12: return OriginalMilestonePhase::PRE_KHOI_MOUNT_AND_ASHIKO;
        case 5:
        case 6:  return OriginalMilestonePhase::POST_KHOI_RESCUE;
        case 7:  return OriginalMilestonePhase::OSHIN_TOYOTOMI;
        case 8:  return OriginalMilestonePhase::POST_SACRED_BOOK;
        case 9:  return OriginalMilestonePhase::POST_PHOENIX_FEATHER;
        case 10: return OriginalMilestonePhase::PRE_MUMUTARO_FINALE;
        default: return OriginalMilestonePhase::INVALID_STAGE;
    }
}

inline const char* originalQuestStageLabel(int32_t g62) {
    switch (g62) {
        case 0:  return "Khoi dau tai Truong / Lang Akai";
        case 1:  return "Nhiem vu dau (Lang Akai / Rung Aiko)";
        case 2:  return "Tien do G[62]=2";
        case 3:  return "Tien do G[62]=3";
        case 4:  return "Tien do G[62]=4";
        case 5:  return "Sau Hang nui Kurai (cuu Khoi)";
        case 6:  return "Sau cuu Khoi / chuan bi di Lang Oshin";
        case 7:  return "Da gap Co Toyotomi tai Lang Oshin (Sach Than)";
        case 8:  return "Da hoan thanh Sach Than (ha Ca Mot Sung)";
        case 9:  return "Da hoan thanh Long Phuong Hoang Lua";
        case 10: return "Moc truoc Quy Vuong Mumutaro tai Ounio";
        case 11: return "Tim thu cuoi (moc dac biet truoc cuu Khoi)";
        case 12: return "Dung Ashiko nhay len vach da gat can cuu Khoi (moc dac biet)";
        default: return "INVALID_G62";
    }
}

template <typename T>
struct TrackedField {
    T value{};
    bool hasValue = false;
    FieldSource source = FieldSource::NONE;
    FieldStatus status = FieldStatus::MISSING;
    std::string note;

    void set(const T& v, FieldSource src, FieldStatus st, const std::string& n = "") {
        value = v;
        hasValue = true;
        source = src;
        status = st;
        note = n;
    }

    void markMissing(const std::string& n = "") {
        hasValue = false;
        source = FieldSource::NONE;
        status = FieldStatus::MISSING;
        note = n;
    }

    void markInvalid(const std::string& n) {
        hasValue = false;
        source = FieldSource::NONE;
        status = FieldStatus::INVALID;
        note = n;
    }

    void markUnverified(const std::string& n) {
        hasValue = false;
        source = FieldSource::NONE;
        status = FieldStatus::UNVERIFIED;
        note = n;
    }
};

struct FieldConflict {
    std::string fieldName;
    std::string category;
    std::string originalValue;
    std::string expansionValue;
    FieldStatus status = FieldStatus::CONFLICT;
    std::string reason;
    std::string policyRule;
};

struct ValidationIssue {
    std::string severity; // "ERROR" or "WARNING"
    std::string source;   // "ORIGINAL", "EXPANSION", "UNIFIED"
    std::string fieldName;
    std::string message;
};

} // namespace ns3unified
