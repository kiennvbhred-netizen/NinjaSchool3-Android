#include "unified_economy_engine.hpp"
#include "unified/unified_save_types.hpp"
#include "expansion/expansion_jni.hpp"
#include <memory>
#include <mutex>

#if defined(__ANDROID__) || defined(NS3_BUILD_JNI)
#include <jni.h>
#include <android/log.h>

namespace {
std::mutex g_econMutex;
std::unique_ptr<ns3economy::UnifiedEconomyEngine> g_econEngine;
std::string g_econBoundDir;

ns3economy::UnifiedEconomyEngine* ensureEngineLocked() {
    if (!ns3economy::g_unified_economy_enabled) return nullptr;
    if (!ns3unified::hasValidBoundSaveRootDir()) return nullptr;
    const std::string dir = ns3unified::getBoundAndroidSaveRootDir();
    if (dir.empty()) return nullptr;
    if (!g_econEngine || g_econBoundDir != dir) {
        g_econEngine = std::make_unique<ns3economy::UnifiedEconomyEngine>(dir);
        g_econBoundDir = dir;
        g_econEngine->startupRecoverAndLoad();
    }
    return g_econEngine.get();
}

std::string fromJString(JNIEnv* env, jstring js) {
    if (!js) return "";
    const char* c = env->GetStringUTFChars(js, nullptr);
    if (!c) return "";
    std::string out(c);
    env->ReleaseStringUTFChars(js, c);
    return out;
}
} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeIsEnabled(JNIEnv*, jclass) {
    return ns3economy::g_unified_economy_enabled ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeSetEnabled(JNIEnv*, jclass, jboolean enabled) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    ns3economy::g_unified_economy_enabled = (enabled == JNI_TRUE);
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyet40H", "UnifiedEconomy setEnabled=%d mode=%s",
                        ns3economy::g_unified_economy_enabled ? 1 : 0,
                        ns3economy::unifiedEconomyBuildMode());
}

JNIEXPORT jboolean JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeStartupRecover(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return JNI_FALSE;
    auto rep = eng->startupRecoverAndLoad();
    return (rep.recoveredCleanly && !rep.recoveryBlockedWrites) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeBindOrInitializeJourney(
    JNIEnv* env, jclass, jstring jJourneyId, jstring jTxId, jlong initialXu) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->bindOrInitializeJourney(
        fromJString(env, jJourneyId), fromJString(env, jTxId), static_cast<int64_t>(initialXu));
    return static_cast<jint>(res.code);
}

JNIEXPORT jlong JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeGetXuBalance(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return 0;
    return static_cast<jlong>(eng->state().xuBalance);
}

JNIEXPORT jlong JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeGetBloodStoneBalance(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return 0;
    return static_cast<jlong>(eng->state().bloodStoneBalance);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeBuyItem(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jint worldCode, jstring jItemId, jint qty) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->buyItem(fromJString(env, jTxId), fromJString(env, jJourneyId),
                            static_cast<ns3economy::WorldOrigin>(worldCode),
                            fromJString(env, jItemId), static_cast<int32_t>(qty));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeSellItem(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jint worldCode, jstring jItemOrUid, jint qty) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->sellItem(fromJString(env, jTxId), fromJString(env, jJourneyId),
                             static_cast<ns3economy::WorldOrigin>(worldCode),
                             fromJString(env, jItemOrUid), static_cast<int32_t>(qty));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeUsePotion(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jstring jPotionId,
    jint hp, jint maxHp, jint mp, jint maxMp, jintArray outHpMp) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    int32_t ioHp = static_cast<int32_t>(hp);
    int32_t ioMp = static_cast<int32_t>(mp);
    auto res = eng->usePotion(fromJString(env, jTxId), fromJString(env, jJourneyId),
                              fromJString(env, jPotionId),
                              ioHp, static_cast<int32_t>(maxHp),
                              ioMp, static_cast<int32_t>(maxMp));
    if (outHpMp && env->GetArrayLength(outHpMp) >= 2) {
        jint tmp[2] = { static_cast<jint>(ioHp), static_cast<jint>(ioMp) };
        env->SetIntArrayRegion(outHpMp, 0, 2, tmp);
    }
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeEquipItem(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jlong uid) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->equipItem(fromJString(env, jTxId), fromJString(env, jJourneyId),
                              static_cast<int64_t>(uid));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeUnequipSlot(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jint slotIndex) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->unequipSlot(fromJString(env, jTxId), fromJString(env, jJourneyId),
                                static_cast<int32_t>(slotIndex));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeEnhanceItem(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jlong uidOrSlot, jboolean isEquipped, jfloat roll01) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->enhanceItem(fromJString(env, jTxId), fromJString(env, jJourneyId),
                                static_cast<int64_t>(uidOrSlot), (isEquipped == JNI_TRUE),
                                static_cast<float>(roll01));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeSalvageItem(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jlong uid) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->salvageItem(fromJString(env, jTxId), fromJString(env, jJourneyId),
                                static_cast<int64_t>(uid));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeClaimPendingRewards(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->claimPendingRewards(fromJString(env, jTxId), fromJString(env, jJourneyId));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeSyncWorldSwitch(
    JNIEnv* env, jclass, jstring jTxId, jstring jJourneyId, jint fromWorld, jint toWorld) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    // The legacy no-payload call has no evidence of an empty RMS inventory.
    if (fromWorld == 0) return static_cast<jint>(ns3economy::EconomyErrorCode::INVALID_RMS_SIZE);
    ns3economy::OriginalRmsInventoryView rmsView;
    rmsView.xu = eng->state().xuBalance;
    auto res = eng->syncWorldSwitch(fromJString(env, jTxId), fromJString(env, jJourneyId),
                                    static_cast<ns3economy::WorldOrigin>(fromWorld),
                                    static_cast<ns3economy::WorldOrigin>(toWorld),
                                    rmsView);
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeStartNewJourneyIsolated(
    JNIEnv* env, jclass, jstring jNewJourneyId, jstring jTxId) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->startNewJourneyIsolated(fromJString(env, jNewJourneyId), fromJString(env, jTxId));
    return static_cast<jint>(res.code);
}

JNIEXPORT jint JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeRestoreArchivedJourney(
    JNIEnv* env, jclass, jstring jTargetJourneyId, jstring jTxId) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    auto res = eng->restoreArchivedJourney(fromJString(env, jTargetJourneyId), fromJString(env, jTxId));
    return static_cast<jint>(res.code);
}

JNIEXPORT jstring JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeExportStateJson(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng) return env->NewStringUTF("{}");
    std::string json = ns3economy::UnifiedEconomyLedgerStorage::serializeJson(eng->state());
    return env->NewStringUTF(json.c_str());
}


JNIEXPORT jstring JNICALL Java_local_ns3_expansion_UnifiedEconomyBridge_nativeAtomicShopBuy(
    JNIEnv* env, jclass, jstring txId, jstring journeyId, jint worldOrigin, jstring itemId, jint requestedQty) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto makeJson = [](bool ok, int32_t code, const std::string& reason, int32_t xuSpent, int64_t newXu, bool dup) {
        return std::string("{\"succeeded\":") + (ok ? "true" : "false")
             + ",\"code\":" + std::to_string(code)
             + ",\"reason\":\"" + reason + "\""
             + ",\"xuSpent\":" + std::to_string(xuSpent)
             + ",\"newXu\":" + std::to_string(newXu)
             + ",\"idempotentDuplicate\":" + (dup ? "true" : "false") + "}";
    };
    auto* eng = ensureEngineLocked();
    if (!eng) {
        return env->NewStringUTF(makeJson(false, static_cast<int32_t>(ns3economy::EconomyErrorCode::FEATURE_DISABLED), "econ_disabled", 0, 0, false).c_str());
    }
    const std::string sTx = fromJString(env, txId);
    const std::string sJid = fromJString(env, journeyId);
    const std::string sItem = fromJString(env, itemId);

    // 1. Pre-check authoritative Akane offer & ExpansionEngine bag capacity BEFORE mutating H ledger!
    int32_t offerPrice = 0;
    int32_t offerQty = requestedQty > 0 ? static_cast<int32_t>(requestedQty) : 1;
    std::string preReason;
    if (!ns3exp::previewLiveShopOfferHook(sItem, offerPrice, offerQty, preReason)) {
        return env->NewStringUTF(makeJson(false, static_cast<int32_t>(ns3economy::EconomyErrorCode::INVALID_ITEM), preReason, 0, eng->state().xuBalance, false).c_str());
    }
    if (!ns3exp::canAcceptLiveShopItemHook(sItem, offerQty, preReason)) {
        int32_t errCode = (preReason == "bag_full")
            ? static_cast<int32_t>(ns3economy::EconomyErrorCode::BAG_FULL)
            : static_cast<int32_t>(ns3economy::EconomyErrorCode::INVALID_ITEM);
        return env->NewStringUTF(makeJson(false, errCode, preReason, 0, eng->state().xuBalance, false).c_str());
    }

    // 2. Execute durable atomic transaction in UnifiedEconomyEngine (handles txId idempotency, recovery lock, journeyId, Xu)
    auto r = eng->buyItem(sTx, sJid, static_cast<ns3economy::WorldOrigin>(worldOrigin), sItem, offerQty);
    if (!r.ok) {
        std::string reason = "econ_error";
        if (r.code == ns3economy::EconomyErrorCode::INSUFFICIENT_XU) reason = "not_enough_xu";
        else if (r.code == ns3economy::EconomyErrorCode::BAG_FULL) reason = "bag_full";
        else if (r.code == ns3economy::EconomyErrorCode::RECOVERY_BLOCKED) reason = "recovery_locked";
        else if (r.code == ns3economy::EconomyErrorCode::JOURNEY_MISMATCH) reason = "journey_mismatch";
        return env->NewStringUTF(makeJson(false, static_cast<int32_t>(r.code), reason, 0, eng->state().xuBalance, r.idempotentDuplicate).c_str());
    }
    if (r.idempotentDuplicate) {
        return env->NewStringUTF(makeJson(true, 0, "idempotent_duplicate", 0, eng->state().xuBalance, true).c_str());
    }

    // 3. Apply exact verified item & authoritative Xu to ExpansionEngine
    auto expRes = ns3exp::applyVerifiedLiveShopPurchaseHook(sItem, offerQty, offerPrice, r.newXuBalance);
    if (!expRes.succeeded) {
        // Compensating rollback: reload H ledger / refund via atomic recovery if live engine unexpectedly rejected
        eng->startupRecoverAndLoad();
        return env->NewStringUTF(makeJson(false, static_cast<int32_t>(ns3economy::EconomyErrorCode::BAG_FULL), expRes.reason, 0, eng->state().xuBalance, false).c_str());
    }
    return env->NewStringUTF(makeJson(true, 0, "ok", offerPrice, r.newXuBalance, false).c_str());
}


JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedEconomyBridge_nativeGetTotalHpPotionCount(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng || !ns3economy::g_unified_economy_enabled) return -1;
    if (!eng->state().rmsBaselineImported) return -1;
    return eng->state().countTotalHpPotions();
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedEconomyBridge_nativeGetTotalMpPotionCount(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng || !ns3economy::g_unified_economy_enabled) return -1;
    if (!eng->state().rmsBaselineImported) return -1;
    return eng->state().countTotalMpPotions();
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_UnifiedEconomyBridge_nativeGetActiveQuickPotionId(JNIEnv* env, jclass, jboolean isHp) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng || !ns3economy::g_unified_economy_enabled) return env->NewStringUTF("");
    std::string id = eng->state().selectQuickPotionId(isHp == JNI_TRUE);
    return env->NewStringUTF(id.c_str());
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_UnifiedEconomyBridge_nativeSyncRmsPotions(
    JNIEnv* env, jclass, jstring txId, jstring journeyId, jint fromWorld, jint toWorld, jintArray rms6, jlong xu) {
    std::lock_guard<std::mutex> lk(g_econMutex);
    auto* eng = ensureEngineLocked();
    if (!eng || !ns3economy::g_unified_economy_enabled) return static_cast<jint>(ns3economy::EconomyErrorCode::FEATURE_DISABLED);
    if (!rms6 || env->GetArrayLength(rms6) != 6)
        return static_cast<jint>(ns3economy::EconomyErrorCode::INVALID_RMS_SIZE);
    ns3economy::OriginalRmsInventoryView view;
    view.potionsOnly = true;
    view.rmsByteLength = ns3economy::kOriginalRmsByteSize;
    view.xu = static_cast<int64_t>(xu);
    jint buf[6] = {0, 0, 0, 0, 0, 0};
    if (rms6 && env->GetArrayLength(rms6) >= 6) {
        env->GetIntArrayRegion(rms6, 0, 6, buf);
        for (int i = 0; i < 3; ++i) {
            view.hpPotions[static_cast<size_t>(i)] = buf[i];
            view.mpPotions[static_cast<size_t>(i)] = buf[i + 3];
        }
    }
    auto r = eng->syncWorldSwitch(
        fromJString(env, txId),
        fromJString(env, journeyId),
        static_cast<ns3economy::WorldOrigin>(fromWorld),
        static_cast<ns3economy::WorldOrigin>(toWorld),
        view);
    if (r.ok && rms6 && env->GetArrayLength(rms6) >= 6) {
        for (int i = 0; i < 3; ++i) {
            buf[i] = view.hpPotions[static_cast<size_t>(i)];
            buf[i + 3] = view.mpPotions[static_cast<size_t>(i)];
        }
        env->SetIntArrayRegion(rms6, 0, 6, buf);
    }
    return static_cast<jint>(r.code);
}

} // extern "C"
#endif
