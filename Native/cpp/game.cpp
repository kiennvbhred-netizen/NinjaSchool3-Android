#include <jni.h>
#include <atomic>
#include "difficulty/difficulty_adapter.hpp"
static std::atomic<bool> newDifficultyPrompt{false};
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeTakeDifficultyPrompt(JNIEnv*,jclass) {
    return newDifficultyPrompt.exchange(false);
}
#include <mutex>
#include <algorithm>
#include <vector>
#include <memory>
#include <unordered_map>
#include <thread>
#include <chrono>
#include <codecvt>
#include <locale>
#include <string>
#include <cstdlib>
#include <cstdio>
#include "expansion/expansion_jni.hpp"
#include "fg/fg_runtime_manager.hpp"
#include "unified/post_mumutaro_handler.hpp"
#include "unified/unified_save_coordinator.hpp"
#include "unified_economy/unified_economy_engine.hpp"
#include <android/log.h>
#include <filesystem>
static bool g_b3_recovery_blocked = false;
static bool g_b3_post_mumutaro_applied = false;
static bool g_b3_pending_mumutaro_retry = false;
static bool g_b3_last_new_game_failed = false;
static bool ns3IsRecoveryWriteBlockedRuntime() {
    if (!ns3unified::g_unified_journey_enabled) return false;
    return g_b3_recovery_blocked || !ns3unified::hasValidBoundSaveRootDir() || ns3unified::isBoundSaveRootRecoveryBlocked();
}
static bool ns3IsActiveJourneyPostMumutaroCompleted() {
    if (!ns3unified::g_unified_journey_enabled || !ns3unified::hasValidBoundSaveRootDir()) return false;
    const std::string dir = ns3unified::getBoundAndroidSaveRootDir();
    const std::string activeId = ns3unified::resolveOrCreateActiveJourneyId(dir);
    if (activeId.empty()) return false;
    auto st = ns3unified::PostMumutaroCompletionHandler::loadPostMumutaroState(dir, false, activeId);
    return (st.found && st.baseGameCompleted);
}
static bool ns3OnNewGameIsolated() {
    if (!ns3unified::g_unified_journey_enabled) return true;
    if (!ns3unified::hasValidBoundSaveRootDir() || ns3IsRecoveryWriteBlockedRuntime()) {
        g_b3_last_new_game_failed = true;
        __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "newGame isolated BLOCKED (unbound or recovery blocked); aborting fn242");
        return false;
    }
    const std::string dir = ns3unified::getBoundAndroidSaveRootDir();
    const std::string nextId = ns3unified::startNewJourneyIsolated(dir, "NEW_GAME");
    if (nextId.empty()) {
        g_b3_last_new_game_failed = true;
        __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "newGame isolated FAILED to persist/verify ID; aborting fn242 to protect existing save (retryable)");
        return false;
    }
    g_b3_post_mumutaro_applied = false;
    g_b3_pending_mumutaro_retry = false;
    g_b3_last_new_game_failed = false;
    if (ns3economy::g_unified_economy_enabled) {
        ns3economy::UnifiedEconomyEngine econ(dir);
        econ.startupRecoverAndLoad();
        auto er = econ.startNewJourneyIsolated(nextId, "newgame_econ_" + nextId);
        if (!er.ok) {
            g_b3_last_new_game_failed = true;
            __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyet40H", "newGame economy isolate failed: %s", er.message.c_str());
            return false;
        }
    }
    if (ns3_diff_is_active_c()) {
        auto& difficulty = ns3::difficulty::globalDifficultyEngine();
        difficulty.bindActiveJourney(nextId);
        if (difficulty.registerNewGameJourney(nextId)) newDifficultyPrompt.store(true);
        else __android_log_print(ANDROID_LOG_ERROR,"HuyetNguyet40K","difficulty register failed");
    }
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "newGame isolated journeyId=%s", nextId.c_str());
    return true;
}
static ns3unified::BoundDirectoryInspection ns3InspectCurrentBoundPlan(const std::string& dir) {
    ns3unified::UnifiedSaveCoordinator coord(dir);
    return coord.inspectBoundDirectory();
}
extern "C" JNIEXPORT void JNICALL Java_local_ns3_Game_nativeSetUnifiedJourneyEnabled(JNIEnv*, jclass, jboolean enabled) {
    ns3unified::g_unified_journey_enabled = (enabled == JNI_TRUE);
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "setEnabled=%d mode=%s", ns3unified::g_unified_journey_enabled ? 1 : 0, ns3unified::unifiedJourneyBuildMode());
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeIsUnifiedJourneyEnabled(JNIEnv*, jclass) {
    return ns3unified::g_unified_journey_enabled ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeBindSaveRootDir(JNIEnv* env, jclass, jstring jdir) {
    if (!jdir) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(jdir, nullptr);
    bool ok = c ? ns3unified::bindAndroidSaveRootDir(c) : false;
    if (c) env->ReleaseStringUTFChars(jdir, c);
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "bindSaveRootDir ok=%d", ok ? 1 : 0);
    return ok ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeRunStartupRecovery(JNIEnv*, jclass) {
    if (!ns3unified::g_unified_journey_enabled) return JNI_TRUE;
    if (!ns3unified::hasValidBoundSaveRootDir()) { g_b3_recovery_blocked = true; return JNI_FALSE; }
    ns3unified::UnifiedSaveCoordinator coord(ns3unified::getBoundAndroidSaveRootDir());
    auto rep = coord.startupRecover();
    g_b3_recovery_blocked = (!rep.recoveredCleanly || rep.recoveryBlockedWrites);
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "startupRecover clean=%d blocked=%d msg=%s", rep.recoveredCleanly ? 1 : 0, g_b3_recovery_blocked ? 1 : 0, rep.actionSummary.c_str());
    return (rep.recoveredCleanly && !rep.recoveryBlockedWrites) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeIsRecoveryBlocked(JNIEnv*, jclass) {
    return ns3IsRecoveryWriteBlockedRuntime() ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeRetryStartupRecovery(JNIEnv* env, jclass cls) {
    return Java_local_ns3_Game_nativeRunStartupRecovery(env, cls);
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeIsPostMumutaroCompleted(JNIEnv*, jclass) {
    return ns3IsActiveJourneyPostMumutaroCompleted() ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jstring JNICALL Java_local_ns3_Game_nativeGetActiveJourneyId(JNIEnv* env, jclass) {
    if (!ns3unified::g_unified_journey_enabled || !ns3unified::hasValidBoundSaveRootDir()) {
        return env->NewStringUTF("");
    }
    const std::string id = ns3unified::resolveOrCreateActiveJourneyId(ns3unified::getBoundAndroidSaveRootDir());
    return env->NewStringUTF(id.c_str());
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeIsActiveJourneyHdInitialized(JNIEnv*, jclass) {
    if (!ns3unified::g_unified_journey_enabled) return JNI_TRUE;
    if (!ns3unified::hasValidBoundSaveRootDir()) return JNI_FALSE;
    return ns3unified::isActiveJourneyHdInitializedForDir(ns3unified::getBoundAndroidSaveRootDir()) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeCanLoadHdSaveForActiveJourney(JNIEnv* env, jclass, jstring jHdJson) {
    if (!ns3unified::g_unified_journey_enabled) return JNI_TRUE;
    if (!ns3unified::hasValidBoundSaveRootDir() || !jHdJson) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(jHdJson, nullptr);
    if (!c) return JNI_FALSE;
    std::string hdJson(c);
    env->ReleaseStringUTFChars(jHdJson, c);
    return ns3unified::canLoadHdSaveForActiveJourney(ns3unified::getBoundAndroidSaveRootDir(), hdJson) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeRetryPendingMumutaroCommit(JNIEnv*, jclass) {
    if (!ns3unified::g_unified_journey_enabled || !g_b3_pending_mumutaro_retry) return JNI_TRUE;
    if (ns3IsRecoveryWriteBlockedRuntime()) return JNI_FALSE;
    auto res = ns3unified::PostMumutaroCompletionHandler::onNativeMumutaroVictoryBound(false);
    if (res.commitVerified) {
        g_b3_pending_mumutaro_retry = false;
        __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "Pending Mumutaro commit retried and verified.");
        return JNI_TRUE;
    }
    __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "Pending Mumutaro retry failed: %s", res.errorMessage.c_str());
    return JNI_FALSE;
}
extern "C" JNIEXPORT jint JNICALL Java_local_ns3_Game_nativeInspectUnifiedSavePlan(JNIEnv*, jclass) {
    if (!ns3unified::g_unified_journey_enabled || !ns3unified::hasValidBoundSaveRootDir()) return -1;
    if (ns3IsRecoveryWriteBlockedRuntime()) return static_cast<jint>(ns3unified::SaveClassification::CASE_H_CORRUPT_OR_TRUNCATED);
    auto insp = ns3InspectCurrentBoundPlan(ns3unified::getBoundAndroidSaveRootDir());
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "inspectAndPlan class=%s origValid=%d expValid=%d allowAutoMerge=%d",
        ns3unified::saveClassificationToString(insp.plan.classification),
        insp.origValid ? 1 : 0, insp.expValid ? 1 : 0, insp.plan.allowAutoMerge ? 1 : 0);
    return static_cast<jint>(insp.plan.classification);
}
extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeCommitUnifiedHdSave(JNIEnv* env, jclass, jstring jHdJson) {
    if (!ns3unified::g_unified_journey_enabled || !jHdJson) return JNI_FALSE;
    if (ns3IsRecoveryWriteBlockedRuntime()) {
        __android_log_print(ANDROID_LOG_WARN, "HuyetNguyetB3", "Blocked nativeCommitUnifiedHdSave while recovery is blocked.");
        return JNI_FALSE;
    }
    const char* c = env->GetStringUTFChars(jHdJson, nullptr);
    if (!c) return JNI_FALSE;
    std::string rawHdJson(c);
    env->ReleaseStringUTFChars(jHdJson, c);

    const std::string dir = ns3unified::getBoundAndroidSaveRootDir();
    const std::string activeId = ns3unified::resolveOrCreateActiveJourneyId(dir);
    if (activeId.empty()) {
        __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "Blocked nativeCommitUnifiedHdSave: active journeyId unavailable.");
        return JNI_FALSE;
    }

    // Stamp & verify ownership against active journeyId (rejects foreign journeyId).
    std::string hdJson;
    if (!ns3unified::stampJourneyIdIntoHdJson(rawHdJson, activeId, hdJson)) {
        __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "Rejected nativeCommitUnifiedHdSave: foreign or malformed journeyId.");
        return JNI_FALSE;
    }

    // Validate incoming HD JSON via B2 + B1 before writing.
    auto incomingProg = ns3unified::ExpansionProgressAdapter::fromJson(hdJson, "expansion_huyet_nguyet.json", false);
    ns3unified::ExpansionHeroSnapshot incomingHero;
    std::string heroErr;
    if (!incomingProg.valid ||
        !ns3unified::UnifiedSaveCoordinator::parseExpansionHeroSnapshotFromJson(hdJson, incomingProg, incomingHero, heroErr)) {
        __android_log_print(ANDROID_LOG_ERROR, "HuyetNguyetB3", "Rejected invalid HD JSON in nativeCommitUnifiedHdSave: %s", heroErr.c_str());
        return JNI_FALSE;
    }

    auto insp = ns3InspectCurrentBoundPlan(dir);
    if (insp.plan.requiresRecoveryFirst) return JNI_FALSE;

    ns3unified::SaveFilePayload hdPayload;
    hdPayload.logicalName = "expansion_huyet_nguyet.json";
    hdPayload.data.assign(hdJson.begin(), hdJson.end());
    hdPayload.byteSize = hdPayload.data.size();
    hdPayload.fnv1a64 = ns3unified::computeBytesFnv1a64(hdPayload.data);

    ns3unified::SaveTransactionManager txMgr(dir);
    uint64_t liveGen = 0;
    std::string genErr;
    if (!txMgr.readLiveGenerationFromDiskStrict(liveGen, genErr)) return JNI_FALSE;

    // Never auto-merge two unverified saves: if original save exists without verified identity, commit ONLY HD atomically.
    if (insp.origPresent && !insp.plan.allowAutoMerge &&
        insp.plan.classification != ns3unified::SaveClassification::CASE_I_POST_MUMUTARO_VERIFIED) {
        ns3unified::TransactionRequest req;
        req.txId = "HD_ISOLATED_G" + std::to_string(liveGen + 1);
        req.expectedCurrentGeneration = liveGen;
        req.nextGeneration = liveGen + 1;
        req.files.push_back(hdPayload);
        auto txRes = txMgr.execute(req, liveGen);
        if (txRes.success) {
            if (!ns3unified::markActiveJourneyHdInitialized(dir, activeId)) return JNI_FALSE;
        }
        return txRes.success ? JNI_TRUE : JNI_FALSE;
    }

    ns3unified::UnifiedJourneyLinkV2 link;
    link.journeyId = activeId;
    link.activeWorld = "EXPANSION_HD";
    link.lastStableWorld = "EXPANSION_HD";
    link.originalSourcePresent = insp.origPresent;
    link.originalSourceValid = insp.origValid;
    link.expansionSourcePresent = true;
    link.expansionSourceValid = true;
    link.identityVerificationState = insp.plan.identityState;
    link.transactionId = "HD_UNIFIED_G" + std::to_string(liveGen + 1);
    ns3unified::UnifiedSaveCoordinator coord(dir);
    auto out = coord.commitUnifiedState(link, {hdPayload}, liveGen, insp.plan);
    if (out.txResult.success) {
        if (!ns3unified::markActiveJourneyHdInitialized(dir, activeId)) return JNI_FALSE;
    }
    return out.txResult.success ? JNI_TRUE : JNI_FALSE;
}
using namespace std;
struct Fault{};
struct Stop{};
struct Obj;
struct V{
 int64_t n=0;
 shared_ptr<Obj> p;
 V(int64_t x=0):n(x){}
 int i()const{return (int)n;}
 Obj* operator->() const{if(!p)throw Fault{};return p.get();}
};
struct Obj{
 vector<V> a;
 unordered_map<int,V> fields;
 u16string t;
 string bytes;
 int pos=0,id=0;
 V& at(int i){if(unsigned(i)>=a.size())throw Fault{};return a[i];}
};
V G[1000],screen;
V obj(){V x;x.p=make_shared<Obj>();return x;}
V txt(u16string t){V x=obj();x->t=t;return x;}
wstring_convert<codecvt_utf8_utf16<char16_t>,char16_t> conv;
V str(string t){return txt(conv.from_bytes(t));}
string utf(V v){return v.p?conv.to_bytes(v->t):"null";}
V arr(int d,V*a){
 V v=obj();int n=a->i();if(n<0||n>2000000)throw Fault{};
 v->a.resize(n);if(d>1)for(auto& x:v->a)x=arr(d-1,a+1);return v;
}
V ext(string,V*,int);
extern "C" {
int32_t ns3_unified_combat_eval_original_shop_weapon_c(int32_t originalShopIndex, int32_t* outLinkedArenaId);
const char* ns3_unified_combat_original_shop_hint_c(int32_t originalShopIndex);
}
void tick();
struct Frame{
 vector<V> locals;
 V s[64];int h=0;
 Frame(int n,int count,V*a):locals(n){for(int i=0;i<count;i++)locals[i]=a[i];}
 void push(V x){if(h>=64)throw Fault{};s[h++]=std::move(x);}
 V pop(){if(!h)throw Fault{};return std::move(s[--h]);}
 void reset(){h=0;push(obj());}
 void load(int j){push(locals[j]);}
 void store(int j){locals[j]=pop();}
 void inc(int j,int k){locals[j]=int(locals[j].i()+k);}
 void dup(){push(s[h-1]);}
 void dup2(){push(s[h-2]);push(s[h-2]);}
 void swap(){std::swap(s[h-1],s[h-2]);}
 void dup_x1(){auto a=pop(),b=pop();push(a);push(b);push(a);}
 void dup_x2(){auto a=pop(),b=pop(),c=pop();push(a);push(c);push(b);push(a);}
 void make(int d){h-=d;push(arr(d,s+h));}
 void arraylength(){push(pop()->a.size());}
 void aload(char){int j=pop().i();push(pop()->at(j));}
 void astore(char t){auto a=pop();int j=pop().i();if(t=='b')a=int8_t(a.i());if(t=='s')a=int16_t(a.i());if(t=='c')a=uint16_t(a.i());pop()->at(j)=a;}
 void getstatic(int j){push(G[j]);}
 void putstatic(int j){G[j]=pop();}
 void getfield(int j){push(pop()->fields[j]);}
 void putfield(int j){V a=pop();pop()->fields[j]=a;}
 void call(V(*fn)(V*),int n,int ret){h-=n;auto a=fn(s+h);if(ret)push(a);}
 void call(const char*k,int n,int ret){h-=n;auto a=ext(k,s+h,n);if(ret)push(a);}
 bool test(int op,bool two){V b=two?pop():V(),a=pop();if(a.p||b.p)return (a.p==b.p)==(op==0);int x=a.i(),y=b.i();return op==0?x==y:op==1?x!=y:op==2?x<y:op==3?x<=y:op==4?x>y:x>=y;}
 void i2b(){push(int8_t(pop().i()));}
 void i2c(){push(uint16_t(pop().i()));}
 void l2i(){push(pop().i());}
 void ineg(){push(-pop().i());}
#define BIN(name,expr) void name(){int64_t y=pop().n,x=pop().n;push(expr);}
 BIN(iadd,int(x+y)) BIN(isub,int(x-y)) BIN(imul,int(x*y)) BIN(iand,int(x&y)) BIN(ior,int(x|y))
 BIN(ishl,int(unsigned(x)<<(y&31))) BIN(ishr,int(x)>>(y&31)) BIN(iushr,int(unsigned(x)>>(y&31)))
 BIN(ladd,x+y) BIN(lsub,x-y) BIN(lcmp,(x>y)-(x<y))
 BIN(idiv,y?int(x/y):throw Fault{}) BIN(irem,y?int(x%y):throw Fault{})
 BIN(ldiv,y?x/y:throw Fault{}) BIN(lrem,y?x%y:throw Fault{})
};
bool initialized[19]={};
bool dialogue=false;
bool panorama();
bool drawMeters();
void heroPose();
void heroEnd();
static bool ns3ApplyPostMumutaroOnContinue() {
    if (!ns3unified::g_unified_journey_enabled || !ns3unified::hasValidBoundSaveRootDir()) return false;
    const std::string dir = ns3unified::getBoundAndroidSaveRootDir();
    const std::string activeId = ns3unified::resolveOrCreateActiveJourneyId(dir);
    if (activeId.empty()) return false;
    auto st = ns3unified::PostMumutaroCompletionHandler::loadPostMumutaroState(dir, false, activeId);
    if (!st.found || !st.baseGameCompleted) return false;
    G[113] = V(st.spawnMapId);
    G[48] = V(st.spawnX);
    G[49] = V(st.spawnY);
    if (G[62].i() < 10) G[62] = V(10);
    G[442] = V(0);
    G[477] = V(0);
    G[97] = V(1);
    G[881] = V(0);
    g_b3_post_mumutaro_applied = true;
    __android_log_print(ANDROID_LOG_INFO, "HuyetNguyetB3", "Applied post-Mumutaro Continue state journey=%s map=%d pos=(%d,%d)", st.journeyId.c_str(), st.spawnMapId, st.spawnX, st.spawnY);
    return true;
}
#include "game.inc"
JNIEnv* env;
jobject app;
jmethodID bridge,io;
// Snapshot on the game thread. A zero-HP Mumutaro still owns the QTE.
static int mumutaroAudioActive(){
 return G[113].i()==14 && G[97].i()==0 && G[476].i()>0 &&
        (G[477].i()>0 || G[169].i()!=0 || G[183].i()!=0);
}
int send(int op,V t={},int b=0,int c=0,int d=0,int e=0,int f=0,int g=0,int h=0,int i=0,int j=0){
 jstring st=t.p?env->NewString((const jchar*)t->t.data(),t->t.size()):nullptr;
 int r=env->CallIntMethod(app,bridge,op,st,b,c,d,e,f,g,h,i,j);
 if(st)env->DeleteLocalRef(st);
 if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();throw Fault{};}
 return r;
}
// Hook only h.b(Graphics), after the visibility gates and before the HUD.
void heroPose(){send(21,{},G[48].i(),G[49].i(),G[50].i(),G[43].i(),G[78].i());}
void heroEnd(){send(22);}
bool panorama(){
 // Keep intentional blackouts, lightning and low-detail mode.
 if(G[113].i()==21||G[116].i()!=0||(G[113].i()==15&&G[648].i()>=0))return false;
 return send(23,{},G[113].i())==1;
}
bool drawMeters(){
 try{
  int lv=G[46].i(),next=G[377]->at(lv-24).i();
  V bag=G[374]->at(0);
  int count[2]={};
  for(int j=0;j<6;j++)count[j/3]+=bag->at(j).i();
  int icon=G[821]->at(G[79].i())->id;
  if(!send(25,{},G[61].i(),count[0],count[1]))return false;
  return send(24,{},lv,G[30].i(),G[29].i(),G[32].i(),G[31].i(),G[47].i(),next,icon,G[808].i())!=0;
 }catch(Fault&){return false;}
}
string data(int op,V name,string bytes=""){
 jstring k=env->NewString((const jchar*)name->t.data(),name->t.size());
 auto buf=env->NewByteArray(bytes.size());
 if(bytes.size())env->SetByteArrayRegion(buf,0,bytes.size(),(jbyte*)bytes.data());
 auto r=(jbyteArray)env->CallObjectMethod(app,io,op,k,buf);
 env->DeleteLocalRef(k);env->DeleteLocalRef(buf);
 if(!r)throw Fault{};
 string out(env->GetArrayLength(r),0);
 if(out.size())env->GetByteArrayRegion(r,0,out.size(),(jbyte*)out.data());
 env->DeleteLocalRef(r);return out;
}
bool loading=false;
void tick(){
 while(ns3exp::g_expansion_active.load(std::memory_order_acquire)){
  if(send(0)==-1)throw Stop{};
  this_thread::sleep_for(chrono::milliseconds(20));
 }
 if(loading){loading=false;fn21(&G[19]);}
 for(int n=0;n<24;n++){
 int e=send(0);if(e==-1)throw Stop{};if(!e)break;
 V a[]={screen,int16_t(e),0};
 if((e>>24)>=3){a[1]=(e>>12)&4095;a[2]=e&4095;}
 switch(e>>24){case 1:keyPressed(a);break;case 2:keyReleased(a);break;case 3:pointerPressed(a);break;case 4:pointerReleased(a);break;case 5:pointerDragged(a);}
 }
}
V bytesArray(string s){auto v=obj();for(char b:s)v->a.emplace_back(int8_t(b));return v;}
string raw(V a,int i,int n){string t;while(n-->0)t+=char(a->at(i++).i());return t;}
V ext(string k,V*a,int n){
 V x=n?a[0]:V(),y=n>1?a[1]:V();int b=y.i(),c=n>2?a[2].i():0,d=n>3?a[3].i():0,e=n>4?a[4].i():0;
 auto is=[&](const char*s){return k.find(s)==0;};
 if(is("Graphics.")){
 if(is("Graphics.drawRegion"))return send(10,{},y->id,c,d,e,a[5].i(),a[6].i(),a[7].i(),a[8].i(),a[9].i());
 if(is("Graphics.drawImage"))return send(11,{},y->id,c,d,e);
 if(is("Graphics.drawString"))return send(12,y,c,d,e);
 if(is("Graphics.setFont"))return {};
 return send(is("Graphics.setColor")?13:is("Graphics.setClip")?14:is("Graphics.translate")?15:is("Graphics.getTranslateX")?16:is("Graphics.getTranslateY")?17:is("Graphics.drawLine")?18:is("Graphics.drawRect")?19:20,{},b,c,d,e);
 }
 if(k=="Canvas.serviceRepaints"){
  try{
   int lv=G[46].i(),hp=G[30].i(),mhp=G[29].i(),mp=G[32].i(),mmp=G[31].i();
   int hpPot=0,mpPot=0;
   int hpT[3]={0,0,0}, mpT[3]={0,0,0};
   if(G[374].p && G[374]->a.size()>0 && G[374]->at(0).p && G[374]->at(0)->a.size()>=6){
    V bag=G[374]->at(0);
    for(int j=0;j<3;j++){hpT[j]=bag->at(j).i(); hpPot+=hpT[j];}
    for(int j=0;j<3;j++){mpT[j]=bag->at(j+3).i(); mpPot+=mpT[j];}
   }
   ns3exp::updateBaseHeroSnapshot(lv,hp,mhp,mp,mmp,G[47].i(),G[61].i(),G[79].i(),hpPot,mpPot,G[113].i());
   int _g76_14 = (G[76].p && G[76]->a.size()>14) ? G[76]->at(14).i() : 0;
   bool _bossAlive = (G[113].i()==14 && (G[442].i()!=0 || G[477].i()!=0));
   ns3fg::updateLiveBaseSnapshotHook(G[113].i(),G[48].i(),G[49].i(),G[62].i(),_g76_14,lv,hp,mhp,mp,mmp,G[47].i(),G[61].i(),hpPot,mpPot,_bossAlive,hpT[0],hpT[1],hpT[2],mpT[0],mpT[1],mpT[2]);
   ns3fg::PendingBaseWorldWarp _fgWarp;
   if(ns3fg::consumePendingBaseWorldWarpHook(_fgWarp)){
    G[113]=V(_fgWarp.mapId); G[48]=V(_fgWarp.heroX); G[49]=V(_fgWarp.heroY);
    G[30]=V(_fgWarp.stats.hp); G[29]=V(_fgWarp.stats.maxHp);
    G[32]=V(_fgWarp.stats.mp); G[31]=V(_fgWarp.stats.maxMp);
    G[47]=V(_fgWarp.stats.exp); G[61]=V(_fgWarp.stats.xu);
    if(G[374].p && G[374]->a.size()>0 && G[374]->at(0).p && G[374]->at(0)->a.size()>=6){
     V bag=G[374]->at(0);
     if(_fgWarp.stats.hasProjectedTiers){
      bag->a[0]=V(_fgWarp.stats.hpTier0); bag->a[1]=V(_fgWarp.stats.hpTier1); bag->a[2]=V(_fgWarp.stats.hpTier2);
      bag->a[3]=V(_fgWarp.stats.mpTier0); bag->a[4]=V(_fgWarp.stats.mpTier1); bag->a[5]=V(_fgWarp.stats.mpTier2);
     }
    }
   }
  }catch(Fault&){}
dialogue=false;if(send(1,{},G[178].i(),G[179].i()))G[132]=1;V p[]={screen,obj()};paint(p);// Match both numbered input windows in q.run (offsets 626 and 866).
 int state=G[140].i(),digit=G[328].i();
 bool prompt=state==1&&!dialogue&&(G[169].i()||G[183].i())&&G[325].i()<G[327].i()&&digit>=1&&digit<=9;
 send(2,{},dialogue?-1:state==10?(G[967].i()?102:101):state,prompt?digit:0,G[16].i(),mumutaroAudioActive());return {};}
 if(k=="Displayable.getWidth")return send(9);
 if(k=="Displayable.getHeight")return 240;
 if(k=="Canvas.getKeyCodeI")return -5;
 if(is("Image.create")){auto v=obj();v->id=send(3,x);if(!v->id)throw Fault{};return v;}
 if(is("Image.get"))return send(k=="Image.getWidth"?4:5,{},x->id);
 if(k=="Font.getHeight")return 14;
 if(is("Font.stringWidth"))return send(6,y);
 if(is("Class.getResource")){V v=obj();v->bytes=data(0,y);v->t=y->t;return v;}
 if(k=="InputStream.read")return x->pos<(int)x->bytes.size()?(unsigned char)x->bytes[x->pos++]:-1;
 if(is("RecordStore.open")){auto v=txt(x->t);try{v->bytes=data(1,v);}catch(Fault&){if(!b)throw;}return v;}
 if(is("RecordStore.delete")){if(ns3IsRecoveryWriteBlockedRuntime()){__android_log_print(ANDROID_LOG_WARN,"HuyetNguyetB3","Blocked native RecordStore.delete while recovery is blocked");return {};}data(3,x);return {};}
 if(is("RecordStore.getNum"))return !x->bytes.empty();
 if(is("RecordStore.getRecord"))return bytesArray(x->bytes);
 if(is("RecordStore.add")||is("RecordStore.set")){if(ns3IsRecoveryWriteBlockedRuntime()){__android_log_print(ANDROID_LOG_WARN,"HuyetNguyetB3","Blocked native RecordStore write while recovery is blocked");return 1;}x->bytes=raw(a[n-3],a[n-2].i(),a[n-1].i());data(2,x,x->bytes);if(ns3unified::g_unified_journey_enabled&&ns3unified::hasValidBoundSaveRootDir()&&x->t==u"ninjasave"){const std::string _d=ns3unified::getBoundAndroidSaveRootDir();const std::string _j=ns3unified::getBoundActiveJourneyIdForDir(_d);if(_j.empty()||!ns3unified::markActiveJourneyRmsInitialized(_d,_j))throw Fault{};}return 1;}
 if(k=="System.currentTimeMillis")return chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
 if(is("Thread.<init>")){x->id=(y.p==G[19].p);return {};}
 if(k=="Thread.start"){if(x->id)loading=true;return {};}
 if(k=="Thread.yield"||k=="Thread.sleepJ"){this_thread::sleep_for(chrono::milliseconds(n?min(2000,max(0,x.i())):1));return {};}
 if(is("Vector.")){
 auto&v=x->a;
 if(is("Vector.add"))v.push_back(y);
 if(is("Vector.size"))return v.size();
 if(is("Vector.element"))return x->at(b);
 if(is("Vector.last"))return x->at(v.size()-1);
 if(is("Vector.removeAll"))v.clear();
 if(is("Vector.removeElement")){x->at(b);v.erase(v.begin()+b);}
 return {};
 }
 if(is("StringBuffer.")){
 if(is("StringBuffer.toString"))return txt(x->t);
 if(k=="StringBuffer.appendC")x->t+=char16_t(b);
 else if(k=="StringBuffer.appendZ")x->t+=b?u"true":u"false";
 else if(n>1)x->t+=is("StringBuffer.appendI")||is("StringBuffer.appendJ")?conv.from_bytes(to_string(y.n)):y.p?y->t:u"null";
 return x;}
 if(is("String.valueOf"))return k=="String.valueOfI"?str(to_string(x.i())):x.p?x:str("null");
 if(is("String.")){
 auto&t=x->t;
 if(is("String.<init>")){t=conv.from_bytes(raw(y,0,y->a.size()));return {};}
 if(is("String.length"))return t.size();
 if(is("String.charAt")){if(unsigned(b)>=t.size())throw Fault{};return t[b];}
 if(is("String.equals"))return y.p&&t==y->t;
 if(is("String.startsWith"))return t.find(y->t)==0;
 if(is("String.indexOf"))return int(y.p?t.find(y->t):t.find(char16_t(b)));
 if(is("String.substring")){if(b<0||c<b||unsigned(c)>t.size())throw Fault{};return txt(t.substr(b,c-b));}
 if(is("String.getBytes"))return bytesArray(utf(x));
 if(is("String.toLower")){auto s=t;for(auto&ch:s)if(ch>=65&&ch<=90)ch+=32;return txt(s);}
 }
 if(is("Integer.parse")){try{return stoi(utf(x));}catch(...){throw Fault{};}}
 if(is("Random.next"))return b>0?rand()%b:0;
 if(is("Math.abs"))return abs(x.i());
 if(is("Command.<init>"))x->t=y->t;
 if(is("Command.getLabel"))return x;
 if(is("TextBox.getString"))return str("");
 if(is("Manager.create"))return x;
 if(is("Player.start"))send(7,x,G[16].i(),mumutaroAudioActive());
 if(is("Player.stop"))send(8,x,G[16].i());
 if(is("Connector.")||is("MessageConnection.")||is("MIDlet.platform"))throw Fault{};
 if(is("MIDlet.notify"))throw Stop{};
 if(is("Object.getClass")||is("Display.get")||is("Font.get")||is("Controllable."))return obj();
 return {};
}
extern "C" JNIEXPORT jint JNICALL Java_local_ns3_Game_play(JNIEnv* j,jobject self){
 // Android may recreate the Activity in the same process. Image handles belong to one Activity.
 static std::mutex session;
 std::lock_guard<std::mutex> guard(session);
 std::fill_n(initialized,19,false);
 std::fill_n(G,1000,V{});
 screen={};loading=false;dialogue=false;
 env=j;app=self;auto cl=j->GetObjectClass(self);
 bridge=j->GetMethodID(cl,"bridge","(ILjava/lang/String;IIIIIIIII)I");
 io=j->GetMethodID(cl,"io","(ILjava/lang/String;[B)[B");
 try{boot();}catch(Stop&){return 0;}catch(...){return 1;}return 0;
}

extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeGetOriginalRmsPotions(JNIEnv* e, jclass, jintArray out6) {
    if (!out6 || e->GetArrayLength(out6) < 6) return JNI_FALSE;
    jint buf[6] = {0, 0, 0, 0, 0, 0};
    try {
        if (G[374].p && G[374]->a.size() > 0 && G[374]->at(0).p && G[374]->at(0)->a.size() >= 6) {
            V bag = G[374]->at(0);
            for (int i = 0; i < 6; ++i) buf[i] = bag->at(i).i();
            e->SetIntArrayRegion(out6, 0, 6, buf);
            return JNI_TRUE;
        }
    } catch (...) {}
    return JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_local_ns3_Game_nativeApplyOriginalUnifiedPotion(
    JNIEnv* e, jclass, jint newHp, jint newMp, jintArray in6) {
    try {
        if (newHp >= 0) G[30] = V(std::min(newHp, G[29].i()));
        if (newMp >= 0) G[32] = V(std::min(newMp, G[31].i()));
        if (in6 && e->GetArrayLength(in6) >= 6 &&
            G[374].p && G[374]->a.size() > 0 && G[374]->at(0).p && G[374]->at(0)->a.size() >= 6) {
            jint buf[6] = {0, 0, 0, 0, 0, 0};
            e->GetIntArrayRegion(in6, 0, 6, buf);
            V bag = G[374]->at(0);
            for (int i = 0; i < 6; ++i) bag->a[i] = V(std::max(0, static_cast<int>(buf[i])));
        }
        return JNI_TRUE;
    } catch (...) {
        return JNI_FALSE;
    }
}
