#include "save_transaction_manager.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <sstream>
#include <sys/file.h>
#include <unordered_map>
#include <unordered_set>
#include <unistd.h>

namespace fs = std::filesystem;

namespace ns3unified {

namespace {
// Process-wide lock registry keyed by canonical directory so multiple
// SaveTransactionManager instances on the same directory cannot both lock.
std::mutex g_dirRegistryMutex;
std::unordered_map<std::string, bool> g_dirLocked;

bool acquireDirRegistryLock(const std::string& canonDir) {
    std::lock_guard<std::mutex> lk(g_dirRegistryMutex);
    auto it = g_dirLocked.find(canonDir);
    if (it != g_dirLocked.end() && it->second) return false;
    g_dirLocked[canonDir] = true;
    return true;
}

void releaseDirRegistryLock(const std::string& canonDir) {
    std::lock_guard<std::mutex> lk(g_dirRegistryMutex);
    g_dirLocked[canonDir] = false;
}

bool parsePhaseString(const std::string& s, TransactionPhase& out) {
    if (s == "IDLE") { out = TransactionPhase::IDLE; return true; }
    if (s == "PREPARE") { out = TransactionPhase::PREPARE; return true; }
    if (s == "SNAPSHOT") { out = TransactionPhase::SNAPSHOT; return true; }
    if (s == "WRITE_TEMP") { out = TransactionPhase::WRITE_TEMP; return true; }
    if (s == "VALIDATE") { out = TransactionPhase::VALIDATE; return true; }
    if (s == "COMMIT") { out = TransactionPhase::COMMIT; return true; }
    if (s == "COMMITTED") { out = TransactionPhase::COMMITTED; return true; }
    if (s == "READ_BACK_VERIFY") { out = TransactionPhase::READ_BACK_VERIFY; return true; }
    if (s == "FINALIZE") { out = TransactionPhase::FINALIZE; return true; }
    if (s == "ROLLED_BACK") { out = TransactionPhase::ROLLED_BACK; return true; }
    if (s == "FAILED") { out = TransactionPhase::FAILED; return true; }
    return false;
}

bool hexToUint64(const std::string& h, uint64_t& out) {
    if (h.empty() || h.size() > 16) return false;
    errno = 0;
    char* ep = nullptr;
    unsigned long long v = std::strtoull(h.c_str(), &ep, 16);
    if (errno != 0 || ep != h.c_str() + h.size()) return false;
    out = static_cast<uint64_t>(v);
    return true;
}

std::vector<std::string> splitJsonObjectsInArray(const std::string& arr) {
    std::vector<std::string> out;
    int depth = 0;
    size_t start = std::string::npos;
    bool inStr = false;
    bool esc = false;
    for (size_t i = 0; i < arr.size(); ++i) {
        char c = arr[i];
        if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') { inStr = true; continue; }
        if (c == '{') {
            if (depth == 0) start = i;
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 0 && start != std::string::npos) {
                out.push_back(arr.substr(start, i - start + 1));
                start = std::string::npos;
            }
        }
    }
    return out;
}
} // namespace

std::string TransactionJournal::serializeJson() const {
    std::ostringstream oss;
    oss << "{"
        << "\"schemaVersion\":" << schemaVersion
        << ",\"txId\":\"" << jsonEscape(txId) << "\""
        << ",\"oldGeneration\":" << oldGeneration
        << ",\"newGeneration\":" << newGeneration
        << ",\"phase\":\"" << toString(phase) << "\""
        << ",\"snapshotDir\":\"" << jsonEscape(snapshotDir) << "\""
        << ",\"files\":[";
    for (size_t i = 0; i < files.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& f = files[i];
        oss << "{"
            << "\"logicalName\":\"" << jsonEscape(f.logicalName) << "\""
            << ",\"existedBefore\":" << (f.existedBefore ? "true" : "false")
            << ",\"oldByteSize\":" << f.oldByteSize
            << ",\"oldFnv1a64\":\"" << toHex64(f.oldFnv1a64) << "\""
            << ",\"newByteSize\":" << f.newByteSize
            << ",\"newFnv1a64\":\"" << toHex64(f.newFnv1a64) << "\""
            << ",\"backupFilename\":\"" << jsonEscape(f.backupFilename) << "\""
            << ",\"tempFilename\":\"" << jsonEscape(f.tempFilename) << "\""
            << "}";
    }
    oss << "]}";
    return oss.str();
}

bool TransactionJournal::parseJson(const std::string& json, TransactionJournal& out, std::string& err) {
    if (!isValidJsonObject(json, err)) return false;
    out = TransactionJournal{};
    uint64_t sv = 0;
    if (!jsonExtractUint64(json, "schemaVersion", sv) || sv < 2) {
        err = "Journal missing valid schemaVersion >= 2.";
        return false;
    }
    out.schemaVersion = static_cast<int32_t>(sv);
    if (!jsonExtractString(json, "txId", out.txId) || out.txId.empty()) {
        err = "Journal missing txId.";
        return false;
    }
    if (!jsonExtractUint64(json, "oldGeneration", out.oldGeneration) ||
        !jsonExtractUint64(json, "newGeneration", out.newGeneration)) {
        err = "Journal missing oldGeneration/newGeneration.";
        return false;
    }
    std::string phaseStr;
    if (!jsonExtractString(json, "phase", phaseStr) || !parsePhaseString(phaseStr, out.phase)) {
        err = "Journal has invalid phase.";
        return false;
    }
    jsonExtractString(json, "snapshotDir", out.snapshotDir);

    size_t filesKey = json.find("\"files\"");
    if (filesKey == std::string::npos) {
        err = "Journal missing files array.";
        return false;
    }
    size_t arrStart = json.find('[', filesKey);
    size_t arrEnd = json.rfind(']');
    if (arrStart == std::string::npos || arrEnd == std::string::npos || arrEnd < arrStart) {
        err = "Journal has malformed files array.";
        return false;
    }
    std::string arr = json.substr(arrStart, arrEnd - arrStart + 1);
    for (const auto& obj : splitJsonObjectsInArray(arr)) {
        JournalFileEntry e;
        if (!jsonExtractString(obj, "logicalName", e.logicalName) || !isSafeRelativeSaveFilename(e.logicalName)) {
            err = "Journal contains unsafe or missing logicalName.";
            return false;
        }
        if (!jsonExtractBool(obj, "existedBefore", e.existedBefore)) {
            err = "Journal entry missing existedBefore.";
            return false;
        }
        jsonExtractUint64(obj, "oldByteSize", e.oldByteSize);
        std::string oldHex, newHex;
        if (jsonExtractString(obj, "oldFnv1a64", oldHex) && !hexToUint64(oldHex, e.oldFnv1a64)) {
            err = "Journal entry has invalid oldFnv1a64.";
            return false;
        }
        jsonExtractUint64(obj, "newByteSize", e.newByteSize);
        if (!jsonExtractString(obj, "newFnv1a64", newHex) || !hexToUint64(newHex, e.newFnv1a64)) {
            err = "Journal entry has invalid newFnv1a64.";
            return false;
        }
        jsonExtractString(obj, "backupFilename", e.backupFilename);
        jsonExtractString(obj, "tempFilename", e.tempFilename);
        out.files.push_back(e);
    }
    return true;
}

SaveTransactionManager::SaveTransactionManager(const std::string& saveRootDir)
    : saveRootDir_(saveRootDir),
      canonicalDir_(canonicalizeSaveDir(saveRootDir)),
      snapshotMgr_(saveRootDir) {}

SaveTransactionManager::~SaveTransactionManager() {
    if (holdsLock_) releaseAutosaveLock();
}

std::string SaveTransactionManager::journalPath() const {
    return (fs::path(saveRootDir_) / JOURNAL_FILENAME).string();
}

std::string SaveTransactionManager::generationPath() const {
    return (fs::path(saveRootDir_) / GENERATION_FILENAME).string();
}

std::string SaveTransactionManager::lockPath() const {
    return (fs::path(saveRootDir_) / LOCK_FILENAME).string();
}

std::string SaveTransactionManager::tempPathFor(const std::string& logicalName, uint64_t generation) const {
    return (fs::path(saveRootDir_) / (logicalName + ".gen" + std::to_string(generation) + ".tmp")).string();
}


bool SaveTransactionManager::readLiveGenerationFromDiskStrict(uint64_t& outGen, std::string& outErr) const {
    outGen = 0;
    std::error_code ec;
    const std::string gp = generationPath();
    if (fs::exists(gp, ec)) {
        std::vector<uint8_t> raw;
        if (!readFileFully(gp, raw)) {
            outErr = "Generation marker file exists but is unreadable.";
            return false;
        }
        std::string text(raw.begin(), raw.end());
        std::string jErr;
        uint64_t gen = 0;
        if (!isValidJsonObject(text, jErr) || !jsonExtractUint64(text, "generation", gen)) {
            outErr = "Generation marker file is corrupt; refusing to reset generation to 0.";
            return false;
        }
        outGen = gen;
        return true;
    }
    const std::string lp = (fs::path(saveRootDir_) / "unified_journey_link.json").string();
    if (fs::exists(lp, ec)) {
        std::vector<uint8_t> raw;
        if (!readFileFully(lp, raw)) {
            outErr = "Link file exists but is unreadable.";
            return false;
        }
        std::string text(raw.begin(), raw.end());
        std::string jErr;
        uint64_t lcg = 0;
        if (isValidJsonObject(text, jErr) && jsonExtractUint64(text, "lastCommittedGeneration", lcg) && lcg > 0) {
            outGen = lcg;
            return true;
        }
    }
    return true;
}

uint64_t SaveTransactionManager::readLiveGenerationFromDisk() const {
    std::vector<uint8_t> raw;
    if (readFileFully(generationPath(), raw)) {
        std::string text(raw.begin(), raw.end());
        std::string err;
        uint64_t gen = 0;
        if (isValidJsonObject(text, err) && jsonExtractUint64(text, "generation", gen)) {
            return gen;
        }
    }
    // Fallback check: unified_journey_link.json if present
    std::vector<uint8_t> linkRaw;
    if (readFileFully((fs::path(saveRootDir_) / "unified_journey_link.json").string(), linkRaw)) {
        std::string text(linkRaw.begin(), linkRaw.end());
        std::string err;
        uint64_t lcg = 0;
        if (isValidJsonObject(text, err) && jsonExtractUint64(text, "lastCommittedGeneration", lcg) && lcg > 0) {
            return lcg;
        }
    }
    return 0;
}

bool SaveTransactionManager::tryAcquireAutosaveLock() {
    if (holdsLock_) return false;
    std::error_code ec;
    fs::create_directories(saveRootDir_, ec);
    if (!acquireDirRegistryLock(canonicalDir_)) return false;

    int fd = ::open(lockPath().c_str(), O_RDWR | O_CREAT, 0600);
    if (fd < 0) {
        releaseDirRegistryLock(canonicalDir_);
        return false;
    }
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        ::close(fd);
        releaseDirRegistryLock(canonicalDir_);
        return false;
    }
    lockFd_ = fd;
    holdsLock_ = true;
    return true;
}

void SaveTransactionManager::releaseAutosaveLock() {
    if (!holdsLock_) return;
    if (lockFd_ >= 0) {
        ::flock(lockFd_, LOCK_UN);
        ::close(lockFd_);
        lockFd_ = -1;
    }
    holdsLock_ = false;
    releaseDirRegistryLock(canonicalDir_);
}

bool SaveTransactionManager::writeJournalFile(const std::string& saveRootDir,
                                              const TransactionJournal& journal,
                                              FaultInjectionPoint fault) {
    if (fault == FaultInjectionPoint::JOURNAL_WRITE_FAIL) return false;
    const std::string jText = journal.serializeJson();
    std::vector<uint8_t> jBytes(jText.begin(), jText.end());
    const std::string jTmp = (fs::path(saveRootDir) / (std::string(JOURNAL_FILENAME) + ".wtmp")).string();
    const std::string jDst = (fs::path(saveRootDir) / JOURNAL_FILENAME).string();
    FaultInjectionPoint jFault = (fault == FaultInjectionPoint::FSYNC_DIR_FAIL)
                                     ? FaultInjectionPoint::FSYNC_DIR_FAIL
                                     : FaultInjectionPoint::NONE;
    if (!writeFileFullyWithSync(jTmp, jBytes, jFault)) return false;
    if (::rename(jTmp.c_str(), jDst.c_str()) != 0) {
        std::error_code ec;
        fs::remove(jTmp, ec);
        return false;
    }
    return fsyncDirectory(saveRootDir, fault);
}

bool SaveTransactionManager::writeGenerationFile(const std::string& saveRootDir,
                                                 uint64_t generation,
                                                 const std::string& txId,
                                                 FaultInjectionPoint fault) {
    if (fault == FaultInjectionPoint::MISSING_GEN_FILE) {
        std::error_code ec;
        const std::string dst = (fs::path(saveRootDir) / GENERATION_FILENAME).string();
        fs::remove(dst, ec);
        fsyncDirectory(saveRootDir, FaultInjectionPoint::NONE);
        return false;
    }
    std::ostringstream oss;
    oss << "{\"schemaVersion\":1,\"generation\":" << generation
        << ",\"txId\":\"" << jsonEscape(txId) << "\"}";
    const std::string text = oss.str();
    std::vector<uint8_t> bytes(text.begin(), text.end());
    const std::string tmp = (fs::path(saveRootDir) / (std::string(GENERATION_FILENAME) + ".wtmp")).string();
    const std::string dst = (fs::path(saveRootDir) / GENERATION_FILENAME).string();
    FaultInjectionPoint gFault = (fault == FaultInjectionPoint::FSYNC_DIR_FAIL)
                                     ? FaultInjectionPoint::FSYNC_DIR_FAIL
                                     : FaultInjectionPoint::NONE;
    if (!writeFileFullyWithSync(tmp, bytes, gFault)) return false;
    if (::rename(tmp.c_str(), dst.c_str()) != 0) {
        std::error_code ec;
        fs::remove(tmp, ec);
        return false;
    }
    return fsyncDirectory(saveRootDir, fault);
}

TransactionResult SaveTransactionManager::execute(const TransactionRequest& req,
                                                  uint64_t liveCurrentGenerationHint) {
    TransactionResult res;
    if (isRecoveryWritesBlockedForDir(saveRootDir_)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Blocked write: recovery failed for save directory; journal and backups preserved.";
        return res;
    }
    std::error_code ec;
    if (fs::exists(journalPath(), ec)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Blocked write: unrecovered transaction journal exists on disk; run startup recovery first.";
        return res;
    }
    fs::create_directories(saveRootDir_, ec);

    if (req.fault == FaultInjectionPoint::CONCURRENT_AUTOSAVE) {
        res.rejectedConcurrentAutosave = true;
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Fault injected: CONCURRENT_AUTOSAVE";
        return res;
    }
    if (req.fault == FaultInjectionPoint::OUT_OF_SPACE || req.fault == FaultInjectionPoint::WRITE_FAILURE ||
        req.fault == FaultInjectionPoint::KILL_BEFORE_WRITE) {
        res.finalPhase = TransactionPhase::PREPARE;
        res.errorMessage = "Fault injected before commit.";
        return res;
    }

    // Block concurrent writes across instances AND processes.
    if (!tryAcquireAutosaveLock()) {
        res.rejectedConcurrentAutosave = true;
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Concurrent transaction/autosave lock held for save directory.";
        return res;
    }
    struct LockGuard {
        SaveTransactionManager* self;
        ~LockGuard() { self->releaseAutosaveLock(); }
    } guard{this};

    // Never allow a new transaction while an unresolved recovery journal exists.
    if (fs::exists(journalPath(), ec)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Unresolved transaction journal exists; run startup recovery first.";
        return res;
    }

    // Authoritative generation check against disk (NOT trusting caller hint alone!).
    uint64_t diskGen = 0;
    std::string genErr;
    if (!readLiveGenerationFromDiskStrict(diskGen, genErr)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = genErr;
        return res;
    }
    const uint64_t authoritativeGen = std::max(diskGen, liveCurrentGenerationHint);
    if (req.txId.empty() || !isSafeRelativeSaveFilename(req.txId)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Invalid or unsafe txId.";
        return res;
    }
    if (req.expectedCurrentGeneration != diskGen ||
        req.expectedCurrentGeneration != authoritativeGen ||
        req.nextGeneration <= req.expectedCurrentGeneration ||
        req.nextGeneration != req.expectedCurrentGeneration + 1) {
        res.rejectedStaleGeneration = true;
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Stale or invalid generation (expected=" +
                           std::to_string(req.expectedCurrentGeneration) +
                           ", disk=" + std::to_string(diskGen) +
                           ", next=" + std::to_string(req.nextGeneration) + ").";
        return res;
    }
    if (req.files.empty()) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Transaction contains no files.";
        return res;
    }

    // Phase 1: PREPARE & strict content validation (checksum alone is NOT enough!).
    std::unordered_set<std::string> seenNames;
    for (const auto& f : req.files) {
        if (!seenNames.insert(f.logicalName).second) {
            res.finalPhase = TransactionPhase::FAILED;
            res.errorMessage = "Duplicate logical filename in transaction: " + f.logicalName;
            return res;
        }
        std::string vErr;
        if (!validateSavePayloadContent(f, vErr)) {
            res.finalPhase = TransactionPhase::FAILED;
            res.errorMessage = vErr;
            return res;
        }
    }

    // Build durable journal entries capturing pre-transaction state for EVERY file.
    TransactionJournal journal;
    journal.txId = req.txId;
    journal.oldGeneration = diskGen;
    journal.newGeneration = req.nextGeneration;
    journal.phase = TransactionPhase::PREPARE;

    const std::string backupDir = (fs::path(saveRootDir_) / ".unified_backups" / (req.txId + "_g" + std::to_string(diskGen))).string();
    journal.snapshotDir = backupDir;

    std::vector<std::string> existingFileNames;
    for (const auto& f : req.files) {
        JournalFileEntry je;
        je.logicalName = f.logicalName;
        je.newByteSize = f.byteSize;
        je.newFnv1a64 = f.fnv1a64;
        je.tempFilename = f.logicalName + ".gen" + std::to_string(req.nextGeneration) + ".tmp";

        const std::string targetPath = (fs::path(saveRootDir_) / f.logicalName).string();
        if (fs::exists(targetPath, ec)) {
            std::vector<uint8_t> oldBytes;
            if (!readFileFully(targetPath, oldBytes)) {
                res.finalPhase = TransactionPhase::FAILED;
                res.errorMessage = "Cannot read existing file before snapshot: " + f.logicalName;
                return res;
            }
            je.existedBefore = true;
            je.oldByteSize = oldBytes.size();
            je.oldFnv1a64 = computeBytesFnv1a64(oldBytes);
            je.backupFilename = f.logicalName + ".bak";
            existingFileNames.push_back(f.logicalName);
        } else {
            je.existedBefore = false;
        }
        journal.files.push_back(je);
    }

    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::FAILED;
        res.errorMessage = "Failed to write PREPARE journal.";
        return res;
    }

    if (req.fault == FaultInjectionPoint::KILL_BEFORE_SNAPSHOT) {
        res.finalPhase = TransactionPhase::PREPARE;
        res.errorMessage = "Fault injected: KILL_BEFORE_SNAPSHOT";
        return res;
    }

    // Phase 2: SNAPSHOT (durable backup of EVERY pre-existing file in this tx).
    journal.phase = TransactionPhase::SNAPSHOT;
    fs::create_directories(backupDir, ec);
    res.snapshot = SnapshotManifest{};
    res.snapshot.generation = diskGen;
    res.snapshot.txId = req.txId;
    res.snapshot.snapshotDir = backupDir;
    for (const auto& je : journal.files) {
        if (!je.existedBefore) continue;
        const std::string src = (fs::path(saveRootDir_) / je.logicalName).string();
        const std::string dst = (fs::path(backupDir) / je.backupFilename).string();
        std::vector<uint8_t> oldBytes;
        if (!readFileFully(src, oldBytes)) {
            res.finalPhase = TransactionPhase::SNAPSHOT;
            res.errorMessage = "Failed to read live file for backup: " + je.logicalName;
            return res;
        }
        std::vector<uint8_t> toWrite = oldBytes;
        if (req.fault == FaultInjectionPoint::CORRUPT_BACKUP && !toWrite.empty()) {
            toWrite[0] ^= 0xFF;
        }
        if (!writeFileFullyWithSync(dst, toWrite, req.fault)) {
            res.finalPhase = TransactionPhase::SNAPSHOT;
            res.errorMessage = "Failed to write durable backup for: " + je.logicalName;
            return res;
        }
        // Read back and verify every backup file before proceeding!
        std::vector<uint8_t> bakVerify;
        if (!readFileFully(dst, bakVerify) ||
            bakVerify.size() != je.oldByteSize ||
            computeBytesFnv1a64(bakVerify) != je.oldFnv1a64) {
            res.finalPhase = TransactionPhase::SNAPSHOT;
            res.errorMessage = "Backup verification failed (corrupt backup): " + je.logicalName;
            return res;
        }
        res.snapshot.files.push_back(je.backupFilename);
        res.snapshot.checksums[je.backupFilename] = je.oldFnv1a64;
        res.snapshot.sizes[je.backupFilename] = static_cast<size_t>(je.oldByteSize);
    }
    // Also persist backup manifest inside backupDir
    {
        std::string mText = journal.serializeJson();
        std::vector<uint8_t> mBytes(mText.begin(), mText.end());
        const std::string mPath = (fs::path(backupDir) / "manifest.json").string();
        if (!writeFileFullyWithSync(mPath, mBytes, req.fault) || !fsyncDirectory(backupDir, req.fault)) {
            res.finalPhase = TransactionPhase::SNAPSHOT;
            res.errorMessage = "Failed to sync backup manifest.";
            return res;
        }
    }
    res.snapshot.complete = true;

    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::SNAPSHOT;
        res.errorMessage = "Failed to persist SNAPSHOT journal.";
        return res;
    }

    // Phase 3: WRITE_TEMP (write & fsync all temp files).
    journal.phase = TransactionPhase::WRITE_TEMP;
    std::vector<std::string> tempPaths;
    for (size_t i = 0; i < req.files.size(); ++i) {
        const auto& f = req.files[i];
        const std::string tp = (fs::path(saveRootDir_) / journal.files[i].tempFilename).string();
        if (req.fault == FaultInjectionPoint::KILL_MID_WRITE_TEMP && i > 0) {
            res.finalPhase = TransactionPhase::WRITE_TEMP;
            res.errorMessage = "Fault injected: KILL_MID_WRITE_TEMP";
            return res;
        }
        if (req.fault == FaultInjectionPoint::TRUNCATED_TEMP ||
            !writeFileFullyWithSync(tp, f.data, req.fault)) {
            res.finalPhase = TransactionPhase::WRITE_TEMP;
            res.errorMessage = "Failed to write temp file: " + tp;
            return res;
        }
        tempPaths.push_back(tp);
    }
    if (!fsyncDirectory(saveRootDir_, req.fault)) {
        res.finalPhase = TransactionPhase::WRITE_TEMP;
        res.errorMessage = "Failed to fsync save directory after temp writes.";
        return res;
    }
    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::WRITE_TEMP;
        res.errorMessage = "Failed to persist WRITE_TEMP journal.";
        return res;
    }

    // Phase 4: VALIDATE (read back every temp file and verify checksum + content).
    journal.phase = TransactionPhase::VALIDATE;
    for (size_t i = 0; i < req.files.size(); ++i) {
        std::vector<uint8_t> readBack;
        if (!readFileFully(tempPaths[i], readBack)) {
            res.finalPhase = TransactionPhase::VALIDATE;
            res.errorMessage = "Failed reading back temp file: " + tempPaths[i];
            return res;
        }
        if (req.fault == FaultInjectionPoint::CORRUPT_TEMP_READBACK && i == 0 && !readBack.empty()) {
            readBack[0] ^= 0xFF;
        }
        SaveFilePayload rbPayload;
        rbPayload.logicalName = req.files[i].logicalName;
        rbPayload.data = readBack;
        rbPayload.byteSize = readBack.size();
        rbPayload.fnv1a64 = computeBytesFnv1a64(readBack);
        if (rbPayload.fnv1a64 != req.files[i].fnv1a64 || rbPayload.byteSize != req.files[i].byteSize) {
            res.finalPhase = TransactionPhase::VALIDATE;
            res.errorMessage = "Temp readback checksum mismatch for: " + req.files[i].logicalName;
            return res;
        }
        std::string vErr;
        if (!validateSavePayloadContent(rbPayload, vErr)) {
            res.finalPhase = TransactionPhase::VALIDATE;
            res.errorMessage = "Temp readback validation failed: " + vErr;
            return res;
        }
    }
    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::VALIDATE;
        res.errorMessage = "Failed to persist VALIDATE journal.";
        return res;
    }

    if (req.fault == FaultInjectionPoint::KILL_BEFORE_COMMIT ||
        req.fault == FaultInjectionPoint::KILL_AFTER_TEMP_WRITE ||
        req.fault == FaultInjectionPoint::TRUNCATED_TEMP ||
        req.fault == FaultInjectionPoint::CORRUPT_JSON ||
        req.fault == FaultInjectionPoint::BAD_RMS_SIZE ||
        req.fault == FaultInjectionPoint::CHECKSUM_MISMATCH) {
        res.finalPhase = TransactionPhase::VALIDATE;
        res.errorMessage = "Fault injected: KILL_BEFORE_COMMIT";
        return res;
    }

    // Phase 5: COMMIT (atomic rename of each temp file -> target file).
    journal.phase = TransactionPhase::COMMIT;
    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::COMMIT;
        res.errorMessage = "Failed to persist COMMIT journal.";
        return res;
    }

    for (size_t i = 0; i < req.files.size(); ++i) {
        if (req.fault == FaultInjectionPoint::KILL_MID_COMMIT_REPLACE && i == 1) {
            // Simulate hard process death right after replacing file 0, leaving mixed state on disk!
            res.finalPhase = TransactionPhase::COMMIT;
            res.errorMessage = "Fault injected: KILL_MID_COMMIT_REPLACE";
            return res;
        }
        if (req.fault == FaultInjectionPoint::RENAME_FAIL && i == 0) {
            res.finalPhase = TransactionPhase::COMMIT;
            res.errorMessage = "Fault injected: RENAME_FAIL";
            return res;
        }
        const std::string dst = (fs::path(saveRootDir_) / req.files[i].logicalName).string();
        if (::rename(tempPaths[i].c_str(), dst.c_str()) != 0) {
            res.finalPhase = TransactionPhase::COMMIT;
            res.errorMessage = "rename() failed for " + req.files[i].logicalName + ": " + std::strerror(errno);
            return res;
        }
    }

    if (!fsyncDirectory(saveRootDir_, req.fault)) {
        res.finalPhase = TransactionPhase::COMMIT;
        res.errorMessage = "fsyncDirectory() failed after commit renames.";
        return res;
    }

    // Update authoritative generation marker on disk BEFORE marking COMMITTED.
    if (!writeGenerationFile(saveRootDir_, req.nextGeneration, req.txId, req.fault)) {
        res.finalPhase = TransactionPhase::COMMIT;
        res.errorMessage = "Failed to persist generation file.";
        return res;
    }

    journal.phase = TransactionPhase::COMMITTED;
    if (!writeJournalFile(saveRootDir_, journal, req.fault)) {
        res.finalPhase = TransactionPhase::COMMIT;
        res.errorMessage = "Failed to persist COMMITTED journal.";
        return res;
    }

    if (req.fault == FaultInjectionPoint::KILL_AFTER_COMMIT_BEFORE_VERIFY ||
        req.fault == FaultInjectionPoint::KILL_AFTER_COMMIT) {
        res.finalPhase = TransactionPhase::COMMITTED;
        res.errorMessage = "Fault injected: KILL_AFTER_COMMIT_BEFORE_VERIFY";
        return res;
    }

    // Phase 6: READ_BACK_VERIFY (confirm EVERY live file on disk matches new generation).
    journal.phase = TransactionPhase::READ_BACK_VERIFY;
    for (const auto& f : req.files) {
        const std::string dst = (fs::path(saveRootDir_) / f.logicalName).string();
        std::vector<uint8_t> rb;
        if (!readFileFully(dst, rb) || rb.size() != f.byteSize || computeBytesFnv1a64(rb) != f.fnv1a64) {
            res.finalPhase = TransactionPhase::READ_BACK_VERIFY;
            res.errorMessage = "Post-commit readback mismatch for: " + f.logicalName;
            return res;
        }
    }

    if (req.fault == FaultInjectionPoint::KILL_BEFORE_JOURNAL_CLEAR) {
        res.success = true;
        res.journalCleared = false;
        res.committedGeneration = req.nextGeneration;
        res.finalPhase = TransactionPhase::READ_BACK_VERIFY;
        res.errorMessage = "Fault injected: KILL_BEFORE_JOURNAL_CLEAR";
        return res;
    }
    if (req.fault == FaultInjectionPoint::KILL_AFTER_VERIFY_BEFORE_FINALIZE) {
        res.finalPhase = TransactionPhase::READ_BACK_VERIFY;
        res.errorMessage = "Fault injected: KILL_AFTER_VERIFY_BEFORE_FINALIZE";
        return res;
    }

    // Phase 7: FINALIZE (remove journal and fsync directory).
    fs::remove(journalPath(), ec);
    if (!fsyncDirectory(saveRootDir_, req.fault)) {
        res.finalPhase = TransactionPhase::FINALIZE;
        res.errorMessage = "Failed to fsync directory after journal removal.";
        return res;
    }

    res.success = true;
    res.journalCleared = true;
    res.finalPhase = TransactionPhase::FINALIZE;
    res.committedGeneration = req.nextGeneration;
    return res;
}

} // namespace ns3unified
