#include <jni.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include "expansion_engine.hpp"

#include "expansion_jni.hpp"
namespace ns3exp {

std::atomic<bool> g_expansion_active{false};

static std::mutex g_snap_mtx;
static HeroSnapshot g_base_snap;

void updateBaseHeroSnapshot(
    int32_t level, int32_t hp, int32_t maxHp, int32_t mp, int32_t maxMp,
    int32_t exp, int32_t money, int32_t weaponIdx, int32_t hpPot, int32_t mpPot, int32_t mapId) {
    std::lock_guard<std::mutex> lock(g_snap_mtx);
    g_base_snap.level = level;
    g_base_snap.hp = hp;
    g_base_snap.maxHp = maxHp;
    g_base_snap.mp = mp;
    g_base_snap.maxMp = maxMp;
    g_base_snap.exp = exp;
    g_base_snap.money = money;
    g_base_snap.weaponIdx = weaponIdx;
    g_base_snap.hpPotions = hpPot;
    g_base_snap.mpPotions = mpPot;
    g_base_snap.baseMapId = mapId;
    g_base_snap.valid = (maxHp > 20 && level > 0);
}

HeroSnapshot readBaseHeroSnapshot() {
    std::lock_guard<std::mutex> lock(g_snap_mtx);
    return g_base_snap;
}

} // namespace ns3exp

namespace {
std::mutex gExpMutex;
ns3exp::ExpansionEngine gEngine;
std::vector<int32_t> gRenderBuf;
}

extern "C" {

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeSetActive(JNIEnv*, jclass, jboolean active) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    ns3exp::g_expansion_active.store(active == JNI_TRUE, std::memory_order_release);
    gEngine.clearInputs();
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeEnterBloodForest(JNIEnv*, jclass, jboolean inheritFromBase) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine = ns3exp::ExpansionEngine{};
    gEngine.initDefaultBloodForest();
    if (inheritFromBase == JNI_TRUE) {
        ns3exp::HeroSnapshot snap;
        snap = ns3exp::readBaseHeroSnapshot();
        gEngine.applyHeroSnapshot(snap);
    }
    gEngine.clearInputs();
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadMapJson(JNIEnv* env, jclass, jstring jsonStr) {
    if (!jsonStr) return JNI_FALSE;
    const char* chars = env->GetStringUTFChars(jsonStr, nullptr);
    std::string text(chars ? chars : "");
    if (chars) env->ReleaseStringUTFChars(jsonStr, chars);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadMapFromJson(text) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadCombatJson(JNIEnv* env, jclass, jstring jsonStr) {
    if (!jsonStr) return JNI_FALSE;
    const char* chars = env->GetStringUTFChars(jsonStr, nullptr);
    std::string text(chars ? chars : "");
    if (chars) env->ReleaseStringUTFChars(jsonStr, chars);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadCombatBalanceJson(text) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeApplySave(JNIEnv* env, jclass, jintArray fields) {
    if (!fields) return;
    jsize len = env->GetArrayLength(fields);
    if (len < 16) return;
    jint buf[20] = {0};
    env->GetIntArrayRegion(fields, 0, len > 20 ? 20 : len, buf);

    ns3exp::SaveState st;
    st.schemaVersion = buf[0];
    st.mapId         = buf[1];
    st.playerX       = static_cast<float>(buf[2]);
    st.playerY       = static_cast<float>(buf[3]);
    st.respawnX      = static_cast<float>(buf[4]);
    st.respawnY      = static_cast<float>(buf[5]);
    st.level         = buf[6];
    st.hp            = buf[7];
    st.maxHp         = buf[8];
    st.mp            = buf[9];
    st.maxMp         = buf[10];
    st.exp           = buf[11];
    st.money         = buf[12];
    st.hpPotions     = buf[13];
    st.mpPotions     = buf[14];
    st.chestOpened   = (buf[15] != 0);
    if (len >= 17) st.bossDefeated = (buf[16] != 0);
    if (len >= 18) st.killCount    = buf[17];

    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.applySaveState(st);
}

JNIEXPORT jintArray JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeExportSave(JNIEnv* env, jclass) {
    ns3exp::SaveState st;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        st = gEngine.exportSaveState();
    }
    jint buf[18] = {
        st.schemaVersion, st.mapId,
        static_cast<jint>(st.playerX), static_cast<jint>(st.playerY),
        static_cast<jint>(st.respawnX), static_cast<jint>(st.respawnY),
        st.level, st.hp, st.maxHp, st.mp, st.maxMp,
        st.exp, st.money, st.hpPotions, st.mpPotions,
        st.chestOpened ? 1 : 0, st.bossDefeated ? 1 : 0, st.killCount
    };
    jintArray arr = env->NewIntArray(18);
    if (arr) env->SetIntArrayRegion(arr, 0, 18, buf);
    return arr;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeStep(JNIEnv*, jclass, jfloat dtSeconds, jint inputMask, jint viewportWidth) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return static_cast<jint>(gEngine.step(dtSeconds, inputMask, viewportWidth));
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeInteract(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return static_cast<jint>(gEngine.triggerInteract());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRespawn(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.triggerRespawn() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jintArray JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetRenderData(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.packRenderData(gRenderBuf);
    jsize n = static_cast<jsize>(gRenderBuf.size());
    jintArray arr = env->NewIntArray(n);
    if (arr && n > 0) {
        env->SetIntArrayRegion(arr, 0, n, reinterpret_cast<const jint*>(gRenderBuf.data()));
    }
    return arr;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeFillRenderData(JNIEnv* env, jclass, jintArray outBuf) {
    if (!outBuf) return 0;
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.packRenderData(gRenderBuf);
    jsize cap = env->GetArrayLength(outBuf);
    jsize n = static_cast<jsize>(gRenderBuf.size());
    if (n > cap) n = cap;
    if (n > 0) {
        env->SetIntArrayRegion(outBuf, 0, n, reinterpret_cast<const jint*>(gRenderBuf.data()));
    }
    return n;
}


static std::string jstrToStd(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadRpgConfigs(
    JNIEnv* env, jclass, jstring itemsJ, jstring equipJ, jstring setsJ, jstring enhJ, jstring lootJ) {
    std::string iS = jstrToStd(env, itemsJ);
    std::string eS = jstrToStd(env, equipJ);
    std::string sS = jstrToStd(env, setsJ);
    std::string enS = jstrToStd(env, enhJ);
    std::string lS = jstrToStd(env, lootJ);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadRpgConfigsJson(iS, eS, sS, enS, lS) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeExportRpgJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportRpgStateJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeImportRpgJson(JNIEnv* env, jclass, jstring jsonStr) {
    std::string s = jstrToStd(env, jsonStr);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.importRpgStateJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetRpgStatsJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportStatsJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeFillVisualState(JNIEnv* env, jclass, jintArray out6) {
    if (!out6 || env->GetArrayLength(out6) < 6) return;
    int32_t buf[6] = {0};
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        gEngine.getEquipmentVisualState(buf);
    }
    jint jbuf[6] = {buf[0], buf[1], buf[2], buf[3], buf[4], buf[5]};
    env->SetIntArrayRegion(out6, 0, 6, jbuf);
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgEquip(JNIEnv*, jclass, jint uid) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.equipInventoryItem(static_cast<int32_t>(uid)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgUnequip(JNIEnv*, jclass, jint slot) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.unequipSlot(static_cast<int32_t>(slot)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeApplyUnifiedPotionResult(
    JNIEnv* env, jclass, jint newHp, jint newMp, jstring consumedId, jint totalHpPots, jint totalMpPots) {
    std::string cid;
    if (consumedId) {
        const char* c = env->GetStringUTFChars(consumedId, nullptr);
        if (c) { cid = c; env->ReleaseStringUTFChars(consumedId, c); }
    }
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.applyUnifiedPotionResult(newHp, newMp, cid, totalHpPots, totalMpPots);
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgUseItem(JNIEnv*, jclass, jint uid) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.useInventoryItem(static_cast<int32_t>(uid)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgEnhance(JNIEnv* env, jclass, jboolean isEquipped, jint targetId) {
    ns3exp::EnhanceResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.enhanceEquipment(isEquipped == JNI_TRUE, static_cast<int32_t>(targetId));
    }
    std::string out = "{\"attempted\":" + std::string(r.attempted ? "true" : "false")
                    + ",\"succeeded\":" + std::string(r.succeeded ? "true" : "false")
                    + ",\"newLevel\":" + std::to_string(r.newLevel)
                    + ",\"xuSpent\":" + std::to_string(r.xuSpent)
                    + ",\"stonesSpent\":" + std::to_string(r.stonesSpent)
                    + ",\"reason\":\"" + r.reason + "\"}";
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgSalvage(JNIEnv* env, jclass, jint uid) {
    ns3exp::SalvageResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.salvageInventoryItem(static_cast<int32_t>(uid));
    }
    std::string out = "{\"succeeded\":" + std::string(r.succeeded ? "true" : "false")
                    + ",\"stonesGained\":" + std::to_string(r.stonesGained)
                    + ",\"xuGained\":" + std::to_string(r.xuGained)
                    + ",\"reason\":\"" + r.reason + "\"}";
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgToggleLock(JNIEnv*, jclass, jboolean isEquipped, jint targetId) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.toggleItemLock(isEquipped == JNI_TRUE, static_cast<int32_t>(targetId)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgSort(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.sortInventory();
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgClaimPending(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return static_cast<jint>(gEngine.claimPendingRewards());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRpgToggleVisuals(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    bool nv = !gEngine.showEquipmentVisuals();
    gEngine.setShowEquipmentVisuals(nv);
    return nv ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeConsumeRecentRewardsJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.consumeRecentRewardsJson();
    }
    return env->NewStringUTF(s.c_str());
}


// v0.7 Dot 3.5B6A: World Engine & Akane Shop JNI API
JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadWorldManifest(JNIEnv* env, jclass, jstring jsonStr) {
    std::string s = jstrToStd(env, jsonStr);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadWorldManifestJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeRegisterWorldMap(JNIEnv* env, jclass, jstring jsonStr) {
    std::string s = jstrToStd(env, jsonStr);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.registerWorldMapJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadAkaneShop(JNIEnv* env, jclass, jstring jsonStr) {
    std::string s = jstrToStd(env, jsonStr);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadAkaneShopJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeEnterWorldMap(JNIEnv* env, jclass, jint mapId, jstring portalId) {
    std::string pid = jstrToStd(env, portalId);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.enterWorldMap(static_cast<int32_t>(mapId), pid) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeExportWorldProgressJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportWorldProgressJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeImportWorldProgressJson(JNIEnv* env, jclass, jstring jsonStr) {
    std::string s = jstrToStd(env, jsonStr);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.importWorldProgressJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetWorldMapStateJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportWorldMapStateJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetActiveMapStateJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportActiveMapStateJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetAkaneShopJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportAkaneShopJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeShopBuyItem(JNIEnv* env, jclass, jstring itemId) {
    std::string id = jstrToStd(env, itemId);
    ns3exp::ShopBuyResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.buyShopItem(id);
    }
    std::string out = "{\"succeeded\":" + std::string(r.succeeded ? "true" : "false")
                    + ",\"xuSpent\":" + std::to_string(r.xuSpent)
                    + ",\"itemId\":\"" + r.itemId + "\""
                    + ",\"reason\":\"" + r.reason + "\"}";
    return env->NewStringUTF(out.c_str());
}


JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeFillCameraAndWorld(JNIEnv* env, jclass, jintArray outArr) {
    if (!outArr || env->GetArrayLength(outArr) < 12) return JNI_FALSE;
    int32_t buf[12] = {0};
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        gEngine.packCameraAndWorldState(buf);
    }
    env->SetIntArrayRegion(outArr, 0, 12, buf);
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeFillDynamicWorld(JNIEnv* env, jclass, jintArray outArr) {
    if (!outArr) return 0;
    jsize cap = env->GetArrayLength(outArr);
    std::vector<int32_t> tmp;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        gEngine.packDynamicWorldData(tmp);
    }
    jsize count = std::min<jsize>(cap, static_cast<jsize>(tmp.size()));
    if (count > 0) env->SetIntArrayRegion(outArr, 0, count, tmp.data());
    return count;
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeSetUiPaused(JNIEnv*, jclass, jboolean paused) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.setUiPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeSkipCutscene(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.skipCutscene();
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetCaveMapJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportCaveMapJson();
    }
    return env->NewStringUTF(s.c_str());
}


// 3.6C Story & Quest System JNI API
static std::string questActionResultToJson(const ns3exp::QuestActionResult& r) {
    auto quote = [](const std::string& value) {
        return char(34) + ns3exp::qjson::escape(value) + char(34);
    };
    std::string out = R"({"ok":)" + std::string(r.ok ? "true" : "false")
                    + R"(,"code":)" + quote(r.code)
                    + R"(,"message":)" + quote(r.message)
                    + R"(,"questId":)" + quote(r.questId)
                    + R"(,"grantedXu":)" + std::to_string(r.grantedXu)
                    + R"(,"grantedItems":[)";
    for (size_t i = 0; i < r.grantedItems.size(); ++i) {
        if (i > 0) out += ",";
        out += R"({"itemId":)" + quote(r.grantedItems[i].itemId)
             + R"(,"qty":)" + std::to_string(r.grantedItems[i].qty) + "}";
    }
    out += "]}";
    return out;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeLoadQuestConfigs(JNIEnv* env, jclass, jstring questsJson, jstring cutscenesJson) {
    std::string qj = jstrToStd(env, questsJson);
    std::string cj = jstrToStd(env, cutscenesJson);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.loadQuestConfigsJson(qj, cj) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeAppendQuestConfigs(JNIEnv* env, jclass, jstring questsJson, jstring cutscenesJson) {
    std::string qj = jstrToStd(env, questsJson);
    std::string cj = jstrToStd(env, cutscenesJson);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.appendQuestConfigsJson(qj, cj) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeExportQuestSaveJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportQuestSaveJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeImportQuestSaveJson(JNIEnv* env, jclass, jstring jsonText) {
    std::string s = jstrToStd(env, jsonText);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.importQuestSaveJson(s) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeGetQuestUiSnapshotJson(JNIEnv* env, jclass) {
    std::string s;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        s = gEngine.exportQuestUiSnapshotJson();
    }
    return env->NewStringUTF(s.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeQuestAccept(JNIEnv* env, jclass, jstring questId) {
    std::string qid = jstrToStd(env, questId);
    ns3exp::QuestActionResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.questAccept(qid);
    }
    std::string out = questActionResultToJson(r);
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeQuestDeliverItem(JNIEnv* env, jclass, jstring questId, jstring stepId, jstring npcId) {
    std::string qid = jstrToStd(env, questId);
    std::string sid = jstrToStd(env, stepId);
    std::string nid = jstrToStd(env, npcId);
    ns3exp::QuestActionResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.questDeliverItem(qid, sid, nid);
    }
    std::string out = questActionResultToJson(r);
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeQuestClaimReward(JNIEnv* env, jclass, jstring questId) {
    std::string qid = jstrToStd(env, questId);
    ns3exp::QuestActionResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.questClaimReward(qid);
    }
    std::string out = questActionResultToJson(r);
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jstring JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeQuestCompleteCutscene(JNIEnv* env, jclass, jstring cutsceneId, jboolean skipped) {
    std::string cid = jstrToStd(env, cutsceneId);
    ns3exp::QuestActionResult r;
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        r = gEngine.questCompleteCutscene(cid, skipped == JNI_TRUE);
    }
    std::string out = questActionResultToJson(r);
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jboolean JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeQuestSetTracked(JNIEnv* env, jclass, jstring questId) {
    std::string qid = jstrToStd(env, questId);
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.questSetTracked(qid) ? JNI_TRUE : JNI_FALSE;
}


JNIEXPORT void JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeSyncHeroFromTrialArena(
    JNIEnv*, jclass, jint hp, jint mp, jint returnMapId, jint returnX, jint returnY, jboolean heroDead) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.syncHeroStateFromTrialArena(
        hp, mp, returnMapId, static_cast<float>(returnX), static_cast<float>(returnY), heroDead == JNI_TRUE);
}

JNIEXPORT jint JNICALL
Java_local_ns3_expansion_NativeExpansion_nativeFillSkillUnlockContext(JNIEnv* env, jclass, jintArray outArr) {
    if (!outArr || env->GetArrayLength(outArr) < 8) return 0;
    int32_t ctx[8] = {0};
    {
        std::lock_guard<std::mutex> lock(gExpMutex);
        gEngine.fillSkillUnlockContext(ctx);
    }
    env->SetIntArrayRegion(outArr, 0, 8, reinterpret_cast<const jint*>(ctx));
    return 8;
}

} // extern "C"



namespace ns3exp {

LiveForgeResourceSnapshot getLiveForgeResourceSnapshot() {
    LiveForgeResourceSnapshot snap;
    std::lock_guard<std::mutex> lock(gExpMutex);
    snap.xu = static_cast<int64_t>(gEngine.playerMoney());
    snap.bloodStones = gEngine.inventory().countById("mat_blood_stone");
    snap.bagUsed = gEngine.inventory().usedSlots();
    snap.bagMax = InventorySystem::MAX_SLOTS;
    snap.hasKazumaAmulet = gEngine.inventory().hasItem("qst_kazuma_amulet")
                        || gEngine.inventory().hasItem("kazuma_amulet");
    snap.wolfDefeated = gEngine.world().progress().isWolfGodDefeated();
    snap.map110Discovered = gEngine.world().progress().isMapExplored(110);
    return snap;
}

bool applyLiveForgeMaterialDeltaHook(int64_t newXu, int32_t bloodStonesConsumed) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.applyLiveForgeMaterialDelta(newXu, bloodStonesConsumed);
}

LiveDifficultyGuardSnapshot getLiveDifficultyGuardSnapshot() {
    LiveDifficultyGuardSnapshot snap;
    snap.expansionActive = g_expansion_active.load();
    std::lock_guard<std::mutex> lock(gExpMutex);
    gEngine.queryLiveDifficultyGuards(
        snap.inCombat, snap.inBossFight, snap.worldTransitioning,
        snap.inCutsceneOrQte, snap.heroDead, snap.currentMapId);
    return snap;
}

bool previewLiveShopOfferHook(const std::string& itemId, int32_t& outPrice, int32_t& outQty, std::string& outReason) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.previewShopOffer(itemId, outPrice, outQty, outReason);
}

bool canAcceptLiveShopItemHook(const std::string& itemId, int32_t qty, std::string& outReason) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.canAcceptShopItem(itemId, qty, outReason);
}

ShopBuyResult applyVerifiedLiveShopPurchaseHook(const std::string& itemId, int32_t qty, int32_t pricePaid, int64_t authoritativeNewXu) {
    std::lock_guard<std::mutex> lock(gExpMutex);
    return gEngine.applyVerifiedShopPurchase(itemId, qty, pricePaid, authoritativeNewXu);
}

} // namespace ns3exp
