#include "difficulty_persistence.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

namespace ns3 {
namespace difficulty {

namespace {

bool ensureDir(const std::string& path) {
    if (path.empty()) return false;
    struct stat st{};
    if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return true;
    size_t pos = 1;
    while ((pos = path.find('/', pos)) != std::string::npos) {
        std::string sub = path.substr(0, pos);
        mkdir(sub.c_str(), 0755);
        pos++;
    }
    return mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
}

bool readFileText(const std::string& path, std::string& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool fileExists(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0;
}

bool extractJsonString(const std::string& src, const char* key, std::string& out) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = src.find(needle);
    if (pos == std::string::npos) return false;
    pos = src.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = src.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    size_t end = src.find('"', pos + 1);
    if (end == std::string::npos) return false;
    out = src.substr(pos + 1, end - pos - 1);
    return true;
}

bool extractJsonInt64(const std::string& src, const char* key, int64_t& out) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = src.find(needle);
    if (pos == std::string::npos) return false;
    pos = src.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t')) pos++;
    if (pos >= src.size()) return false;
    char* endPtr = nullptr;
    long long v = std::strtoll(src.c_str() + pos, &endPtr, 10);
    if (endPtr == src.c_str() + pos) return false;
    out = static_cast<int64_t>(v);
    return true;
}

bool extractJsonBool(const std::string& src, const char* key, bool& out) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = src.find(needle);
    if (pos == std::string::npos) return false;
    pos = src.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t')) pos++;
    if (src.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (src.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

} // namespace

DifficultyPersistence::DifficultyPersistence(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir) {}

void DifficultyPersistence::bindSaveRootDir(const std::string& saveRootDir) {
    saveRootDir_ = saveRootDir;
}

std::string DifficultyPersistence::sanitizeJourneyId(const std::string& journeyId) {
    if (journeyId.empty()) return "legacy_default";
    std::string out;
    out.reserve(journeyId.size());
    for (char c : journeyId) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-') {
            out.push_back(c);
        } else {
            out.push_back('_');
        }
    }
    return out.empty() ? "legacy_default" : out;
}

std::string DifficultyPersistence::recordFilePath(const std::string& journeyId) const {
    const std::string safeId = sanitizeJourneyId(journeyId);
    return saveRootDir_ + "/difficulty_journeys/" + safeId + ".json";
}

bool DifficultyPersistence::recoverOnStartup(std::string* outNote) {
    if (saveRootDir_.empty()) {
        if (outNote) *outNote = "NO_SAVE_ROOT";
        return false;
    }
    ensureDir(saveRootDir_ + "/difficulty_journeys");
    if (outNote) *outNote = "DIFFICULTY_RECOVERY_READY";
    return true;
}

bool DifficultyPersistence::parseRecordJson(const std::string& jsonText,
                                            const std::string& expectedJourneyId,
                                            DifficultyStateRecord& outRec) {
    outRec = DifficultyStateRecord{};
    outRec.journeyId = expectedJourneyId;
    if (jsonText.empty() || jsonText.front() != '{' || jsonText.find('}') == std::string::npos) {
        outRec.level = DifficultyLevel::NORMAL;
        outRec.recoveredFromFallback = true;
        return false;
    }

    std::string storedJid;
    if (!extractJsonString(jsonText, "journeyId", storedJid) || storedJid != expectedJourneyId) {
        // Never inherit another journey's difficulty!
        outRec.level = DifficultyLevel::NORMAL;
        outRec.recoveredFromFallback = true;
        return false;
    }

    std::string diffCode;
    bool fb = false;
    if (extractJsonString(jsonText, "difficulty", diffCode)) {
        outRec.level = difficultyFromCodeSafe(diffCode, &fb);
    } else {
        int64_t diffId = -1;
        if (extractJsonInt64(jsonText, "difficultyId", diffId)) {
            outRec.level = difficultyFromIntSafe(static_cast<int32_t>(diffId), &fb);
        } else {
            fb = true;
            outRec.level = DifficultyLevel::NORMAL;
        }
    }

    bool selected = false;
    if (extractJsonBool(jsonText, "userExplicitlySelected", selected)) {
        outRec.userExplicitlySelected = selected;
    }
    int64_t wd = 0;
    if (extractJsonInt64(jsonText, "worldDomain", wd) && wd >= 0 && wd <= 2) {
        outRec.worldDomain = static_cast<int32_t>(wd);
    }
    int64_t rev = 0;
    if (extractJsonInt64(jsonText, "revision", rev) && rev >= 0) {
        outRec.revision = static_cast<uint64_t>(rev);
    }
    outRec.recoveredFromFallback = fb;
    return !fb;
}

std::string DifficultyPersistence::serializeRecordJson(const DifficultyStateRecord& rec) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"schemaVersion\": 1,\n"
        << "  \"milestone\": \"4.0K\",\n"
        << "  \"journeyId\": \"" << rec.journeyId << "\",\n"
        << "  \"difficulty\": \"" << difficultyCode(rec.level) << "\",\n"
        << "  \"difficultyId\": " << static_cast<int32_t>(rec.level) << ",\n"
        << "  \"userExplicitlySelected\": " << (rec.userExplicitlySelected ? "true" : "false") << ",\n"
        << "  \"worldDomain\": " << rec.worldDomain << ",\n"
        << "  \"revision\": " << rec.revision << "\n"
        << "}\n";
    return oss.str();
}

bool DifficultyPersistence::writeAtomicFile(const std::string& finalPath,
                                            const std::string& content,
                                            PersistenceFaultPoint fault,
                                            std::string* outError) {
    const std::string tmpPath = finalPath + ".tmp";
    const std::string bakPath = finalPath + ".bak";

    // Backup existing valid file before overwriting
    if (fileExists(finalPath)) {
        std::string existing;
        if (readFileText(finalPath, existing) && !existing.empty()) {
            int bfd = ::open(bakPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (bfd >= 0) {
                (void)::write(bfd, existing.data(), existing.size());
                ::fsync(bfd);
                ::close(bfd);
            }
        }
    }

    int fd = ::open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        if (outError) *outError = "OPEN_TMP_FAILED";
        return false;
    }
    const ssize_t written = ::write(fd, content.data(), content.size());
    if (written != static_cast<ssize_t>(content.size())) {
        ::close(fd);
        ::unlink(tmpPath.c_str());
        if (outError) *outError = "WRITE_TMP_FAILED";
        return false;
    }
    ::fsync(fd);
    ::close(fd);

    if (fault == PersistenceFaultPoint::CRASH_AFTER_TMP_WRITE ||
        fault == PersistenceFaultPoint::CRASH_BEFORE_RENAME) {
        // Simulate crash mid-save: remove incomplete tmp and leave original intact (atomic rollback)
        ::unlink(tmpPath.c_str());
        if (outError) *outError = "FAULT_INJECTED_ATOMIC_ROLLBACK";
        return false;
    }

    if (::rename(tmpPath.c_str(), finalPath.c_str()) != 0) {
        ::unlink(tmpPath.c_str());
        if (outError) *outError = "ATOMIC_RENAME_FAILED";
        return false;
    }

    if (fault == PersistenceFaultPoint::CORRUPT_PRIMARY_FILE) {
        int cfd = ::open(finalPath.c_str(), O_WRONLY | O_TRUNC, 0644);
        if (cfd >= 0) {
            const char* junk = "{corrupt_half_written";
            (void)::write(cfd, junk, std::strlen(junk));
            ::close(cfd);
        }
        if (outError) *outError = "FAULT_INJECTED_CORRUPT_PRIMARY";
        return false;
    }

    return true;
}

DifficultyStateRecord DifficultyPersistence::loadForJourney(const std::string& journeyId) const {
    DifficultyStateRecord rec;
    rec.journeyId = journeyId;
    rec.level = DifficultyLevel::NORMAL;
    rec.userExplicitlySelected = false;
    if (saveRootDir_.empty() || journeyId.empty()) {
        return rec;
    }

    const std::string path = recordFilePath(journeyId);
    const std::string bakPath = path + ".bak";
    const std::string tmpPath = path + ".tmp";

    // Clean any orphaned tmp file from an interrupted crash
    if (fileExists(tmpPath)) {
        ::unlink(tmpPath.c_str());
    }

    std::string raw;
    if (readFileText(path, raw)) {
        if (parseRecordJson(raw, journeyId, rec)) {
            return rec;
        }
        // Primary corrupt -> try .bak rollback
        std::string bakRaw;
        DifficultyStateRecord bakRec;
        if (readFileText(bakPath, bakRaw) && parseRecordJson(bakRaw, journeyId, bakRec)) {
            bakRec.recoveredFromFallback = true;
            return bakRec;
        }
        // Both corrupt -> safe fallback to NORMAL
        rec.journeyId = journeyId;
        rec.level = DifficultyLevel::NORMAL;
        rec.recoveredFromFallback = true;
        return rec;
    }

    // No file exists -> legacy save defaults safely to NORMAL without blocking
    return rec;
}

bool DifficultyPersistence::registerNewJourney(const std::string& newJourneyId,
                                               PersistenceFaultPoint fault) {
    if (saveRootDir_.empty() || newJourneyId.empty()) return false;
    ensureDir(saveRootDir_ + "/difficulty_journeys");
    DifficultyStateRecord rec;
    rec.journeyId = newJourneyId;
    rec.level = DifficultyLevel::NORMAL;
    rec.userExplicitlySelected = false; // triggers New Game selection UI once
    rec.worldDomain = 0;
    rec.revision = 1;
    return saveForJourney(rec, fault, nullptr);
}

bool DifficultyPersistence::saveForJourney(const DifficultyStateRecord& rec,
                                           PersistenceFaultPoint fault,
                                           std::string* outError) {
    if (saveRootDir_.empty() || rec.journeyId.empty()) {
        if (outError) *outError = "EMPTY_SAVE_ROOT_OR_JOURNEY_ID";
        return false;
    }
    ensureDir(saveRootDir_ + "/difficulty_journeys");
    const std::string path = recordFilePath(rec.journeyId);
    const std::string payload = serializeRecordJson(rec);
    return writeAtomicFile(path, payload, fault, outError);
}

bool DifficultyPersistence::needsNewGameSelection(const std::string& journeyId) const {
    if (saveRootDir_.empty() || journeyId.empty()) return false;
    const std::string path = recordFilePath(journeyId);
    if (!fileExists(path)) {
        // Legacy save (no difficulty record file) defaults directly to NORMAL without forcing popup
        return false;
    }
    const DifficultyStateRecord rec = loadForJourney(journeyId);
    return !rec.userExplicitlySelected;
}

} // namespace difficulty
} // namespace ns3
