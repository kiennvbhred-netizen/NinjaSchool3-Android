package local.ns3;
import local.ns3.expansion.UnifiedDifficultyBridge;
import local.ns3.expansion.DifficultySelectOverlay;
import android.app.*;
import android.graphics.*;
import android.os.*;
import android.view.*;
import android.media.MediaPlayer;
import android.content.res.AssetFileDescriptor;
import java.io.*;
import java.util.*;
import java.util.concurrent.ConcurrentLinkedQueue;

public class Game extends Activity{
 static {System.loadLibrary("game");}
 native int play();
 volatile boolean closed,paused;
 final ConcurrentLinkedQueue<Integer> keys=new ConcurrentLinkedQueue<>();
 volatile boolean hd;
 public volatile boolean unifiedCombatActive;
 public static native boolean nativeIsUnifiedCombatActive();
 Remaster art;
 ExpansionHost expansion;
 final local.ns3.expansion.FgPortalRenderer fgPortalRenderer=new local.ns3.expansion.FgPortalRenderer();
 final local.ns3.expansion.FgCutsceneOverlay fgCutsceneOverlay=new local.ns3.expansion.FgCutsceneOverlay();
 final local.ns3.expansion.FgLinkHudOverlay fgHudOverlay=new local.ns3.expansion.FgLinkHudOverlay();
 final int[] fgHudBuf=new int[FgRuntimeBridge.HUD_LEN];
 Bitmap frame,front;
 final Rect source=new Rect();
 final RectF target=new RectF();
 Canvas buffer,cv;
 int worldWidth;
 volatile int scene;
 final Paint p=new Paint();
 final ArrayList<Bitmap> images=new ArrayList<>();
 final Map<String,Integer> ids=new HashMap<>();
 Pad view;
 int tx,ty;
 MediaPlayer music;
 protected void onCreate(Bundle state){
 super.onCreate(state);hd=getPreferences(0).getBoolean("hd",true);images.add(null);p.setTextSize(12);p.setColor(Color.BLACK);
 bootstrapUnifiedJourney();
 try{unifiedCombatActive=nativeIsUnifiedCombatActive();}catch(Throwable ignored){unifiedCombatActive=false;}
 FgRuntimeBridge.bootstrap(this);
 local.ns3.expansion.UnifiedDifficultyBridge.bootstrap(getFilesDir().getAbsolutePath(), getAssets());
 bindDifficultyPicker();
 expansion=new ExpansionHost(this);
 if(expansion!=null&&unifiedCombatActive)expansion.initUnifiedCombatIfActive();
 if(Build.VERSION.SDK_INT>=28){
 WindowManager.LayoutParams lp=getWindow().getAttributes();
 lp.layoutInDisplayCutoutMode=Build.VERSION.SDK_INT>=30?3:1;
 getWindow().setAttributes(lp);
 }
 immersive();
 view=new Pad();setContentView(view);getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
 }
 void startGame(int width){
 worldWidth=width;
 frame=Bitmap.createBitmap(width*2,480,Bitmap.Config.ARGB_8888);
 front=Bitmap.createBitmap(width*2,480,Bitmap.Config.ARGB_8888);
 buffer=new Canvas(front);cv=new Canvas(frame);
 new Thread(null,()->{art=new Remaster(width);int status=play();stopAudio();if(!closed)runOnUiThread(()->{
 if(status!=0)new AlertDialog.Builder(this).setMessage("Game gặp lỗi khi chạy.").setPositiveButton("Đóng",(d,w)->finish()).show();else finish();});},"ns3",8388608).start();
 }
 @Override public boolean onKeyDown(int code,android.view.KeyEvent e){if(expansion!=null&&expansion.active&&expansion.onKey(code,true))return true;return super.onKeyDown(code,e);}
 @Override public boolean onKeyUp(int code,android.view.KeyEvent e){if(expansion!=null&&expansion.active&&expansion.onKey(code,false))return true;return super.onKeyUp(code,e);}
 protected void onPause(){view.pad.cancel();if(origUiHost!=null)origUiHost.onPause();if(FgRuntimeBridge.isEnabled())FgRuntimeBridge.nativeReleaseInteractButton();if(expansion!=null)expansion.onPause();local.ns3.expansion.Audio40K2Manager a40k2=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);if(a40k2!=null)a40k2.onAppPause();paused=true;super.onPause();}
 protected void onResume(){super.onResume();paused=false;local.ns3.expansion.Audio40K2Manager a40k2=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);if(a40k2!=null)a40k2.onAppResume();if(expansion!=null&&unifiedUiActive)expansion.onUnifiedUiResume();if(unifiedJourneyEnabled&&!isJourneySaveBlocked()){try{nativeRetryPendingMumutaroCommit();}catch(Throwable ignored){}}if(expansion!=null&&unifiedCombatActive){expansion.invalidateJourneyBindState("onResume");expansion.ensureUnifiedCombatJourneyBound();}}
 protected void onDestroy(){if(expansion!=null&&expansion.active)expansion.exitToBaseGame();local.ns3.expansion.Audio40K2Manager a40k2=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);if(a40k2!=null)a40k2.release();closed=true;super.onDestroy();}
 public void onBackPressed(){
 if(expansion!=null&&expansion.active&&expansion.onBackPressed()){view.invalidate();return;}
 if(unifiedUiActive&&origUiHost!=null&&origUiHost.onBackPressed()){view.pad.cancel();view.invalidate();return;}
 keys.offer(0x100fff9);keys.offer(0x200fff9);
 }
 public static volatile boolean unifiedJourneyEnabled=false;
 public static volatile boolean inMumutaroEndFlow=false;
 public static volatile boolean recoveryBlocked=false;
 public static volatile boolean postMumutaroCompleted=false;
 public static volatile boolean unifiedUiActive=false;
 public static native boolean nativeIsUnifiedUiActive();
 public static native boolean nativeGetOriginalRmsPotions(int[] out6);
 public static native boolean nativeApplyOriginalUnifiedPotion(int newHp, int newMp, int[] in6);
 local.ns3.expansion.UnifiedUiHost origUiHost;
 volatile int origLv=1, origHp=100, origMaxHp=100, origMp=50, origMaxMp=50, origExp=0, origExpNext=100, origXu=0, origHpPot=0, origMpPot=0;

 local.ns3.expansion.UnifiedUiHost getOrInitOriginalUiHost(){
  if(!unifiedUiActive)return null;
  if(origUiHost==null){
   origUiHost=new local.ns3.expansion.UnifiedUiHost(this,getAssets());
   origUiHost.onViewportChanged(worldWidth,240);
   origUiHost.setCallbacks(new local.ns3.expansion.UnifiedUiHost.Callbacks(){
    @Override public void onClearHeldInputs(){view.pad.cancel();if(FgRuntimeBridge.isEnabled())FgRuntimeBridge.nativeReleaseInteractButton();}
    @Override public void onQuickUsePotion(boolean isHp){useOriginalQuickPotion(isHp);}
    @Override public void onContextInteract(){triggerOriginalFgInteract();}
    @Override public void onOpenSacredSwordsAndArenas(){origUiHost.showToast("Vào Huyết Nguyệt HD để mở Đấu Trường Thử Kiếm.",2000);}
    @Override public void onOpenSkillBook(){origUiHost.showToast("Phím 1/3/7/9 dùng kỹ năng trực tiếp trong thế giới gốc.",2000);}
    @Override public void onOpenHdGallery(){origUiHost.showToast("Phòng trưng bày mỹ thuật mở trong Huyết Nguyệt HD.",2000);}
    @Override public void onSaveAndExitRequested(){keys.offer(0x100fffa);keys.offer(0x200fffa);origUiHost.closeAllOverlays();}
    @Override public void onFastTravelRequested(int mapId){origUiHost.showToast("Dùng Cổng Ounio Map 14 để sang Huyết Nguyệt HD.",2000);}
    @Override public void onBagUseItem(String itemId){
     if(itemId!=null&&itemId.contains("pot_"))useOriginalQuickPotion(!itemId.contains("mp"));
     else origUiHost.showToast("Vật phẩm này chỉ sử dụng được tại Huyết Nguyệt HD.",2000);
    }
    @Override public void onBagEquipItem(String itemId){origUiHost.showToast("Trang bị HD được đồng bộ khi sang Huyết Nguyệt.",2000);}
    @Override public void onBagSellItem(String itemId){origUiHost.showToast("Hãy gặp thương nhân tại làng để bán vật phẩm.",2000);}
    @Override public void onBagClaimPendingRewards(){
     if(local.ns3.expansion.UnifiedEconomyBridge.isEnabled()){
      String jid=local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
      int rc=local.ns3.expansion.UnifiedEconomyBridge.claimPendingRewardsIfEnabled(local.ns3.expansion.UnifiedEconomyBridge.nextTxId("orig_claim"),jid);
      origUiHost.showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc),1800);
     }
    }
    @Override public void onQuestToggleTrack(String questId){}
    @Override public void onDialogueContinue(){keys.offer(0x100fffb);keys.offer(0x200fffb);}
    @Override public void onDialogueSkip(){if(FgRuntimeBridge.isEnabled()&&fgHudBuf[11]>0)FgRuntimeBridge.nativeCompleteOrSkipCutscene(fgHudBuf[11],true);}
    @Override public void onDialogueBack(){}
    @Override public void onOpenDifficultySettings(){
     if(UnifiedDifficultyBridge.isFeatureActive())bindDifficultyPicker();
    }
    @Override public void onPrefsApplied(local.ns3.expansion.UnifiedUiPrefs p){
     if(p!=null){hd=(p.graphicsQuality!=0);getPreferences(0).edit().putBoolean("hd",hd).apply();}
    }
   });
  }
  return origUiHost;
 }

 boolean syncOriginalPotions(String jid, int[] tiers){
  if(isJourneySaveBlocked() || !nativeGetOriginalRmsPotions(tiers))return false;
  int rc=local.ns3.expansion.UnifiedEconomyBridge.bindOrInitIfEnabled(jid,origXu);
  if(rc==0)rc=local.ns3.expansion.UnifiedEconomyBridge.nativeSyncRmsPotions(
    local.ns3.expansion.UnifiedEconomyBridge.nextTxId("rms_in"),jid,0,1,tiers,origXu);
  if(rc!=0&&origUiHost!=null)origUiHost.showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc),1800);
  return rc==0;
 }

 void useOriginalQuickPotion(boolean isHp){
  if(local.ns3.expansion.UnifiedEconomyBridge.isEnabled()){
   String jid=local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
   int[] rms6=new int[6];
   if(!syncOriginalPotions(jid,rms6))return;
   String potId=local.ns3.expansion.UnifiedEconomyBridge.getActiveQuickPotionIdSafe(isHp);
   int[] outHpMp=new int[]{origHp,origMp};
   int rc=local.ns3.expansion.UnifiedEconomyBridge.usePotionIfEnabled(
    local.ns3.expansion.UnifiedEconomyBridge.nextTxId("orig_pot"),jid,potId,origHp,Math.max(1,origMaxHp),origMp,Math.max(1,origMaxMp),outHpMp);
   if(rc!=local.ns3.expansion.UnifiedEconomyBridge.ERR_OK){
    if(origUiHost!=null)origUiHost.showToast(local.ns3.expansion.UnifiedEconomyBridge.describeErrorVi(rc),1600);
    return;
   }
   if(local.ns3.expansion.UnifiedEconomyBridge.nativeSyncRmsPotions(
    local.ns3.expansion.UnifiedEconomyBridge.nextTxId("orig_postsync"),jid,1,0,rms6,origXu)!=0)return;
   nativeApplyOriginalUnifiedPotion(outHpMp[0],outHpMp[1],rms6);
   return;
  }
  int code=isHp?42:35;
  keys.offer((1<<24)|code);keys.offer((2<<24)|code);
 }

 void triggerOriginalFgInteract(){
  if(!FgRuntimeBridge.isEnabled())return;
  if(local.ns3.expansion.UnifiedEconomyBridge.isEnabled()){
   String jid=local.ns3.expansion.UnifiedEconomyBridge.resolveActiveJourneyId();
   int[] rms6=new int[6];
   if(!syncOriginalPotions(jid,rms6))return;
  }
  String res=FgRuntimeBridge.nativeInteractBaseWorld(SystemClock.uptimeMillis(),true,fgHudBuf[15]!=0,false);
  if(res!=null&&res.startsWith("OK:TRANSIT_OK:14_TO_101")){
   fgPortalRenderer.startWorldTransition();
   if(expansion!=null)expansion.enter(true);
  }
 }

 static String fgAnchorLabelVi(int anchor){
  switch(anchor){
   case FgRuntimeBridge.ANCHOR_TOYOTOMI_MAP11:return "Gặp Cô Toyotomi";
   case FgRuntimeBridge.ANCHOR_TORII_ECHO_MAP11:return "Chạm Trụ Bùa";
   case FgRuntimeBridge.ANCHOR_RITUAL_MAP14:return "Mở Phong Ấn";
   case FgRuntimeBridge.ANCHOR_PORTAL_14_TO_101:return "Qua Huyết Nguyệt";
   case FgRuntimeBridge.ANCHOR_PORTAL_101_TO_14:return "Về Ounio Map 14";
   default:return "";
  }
 }
 static native boolean nativeTakeDifficultyPrompt();
 final DifficultySelectOverlay difficultyPicker = new DifficultySelectOverlay();
 String difficultyJid = "";
 void bindDifficultyPicker(){
    if(!UnifiedDifficultyBridge.isFeatureActive() || !unifiedJourneyEnabled || isJourneySaveBlocked())return;
    difficultyJid=nativeGetActiveJourneyId();
    if(difficultyJid==null || difficultyJid.isEmpty())return;
    UnifiedDifficultyBridge.nativeBindActiveJourney(difficultyJid);
    if(UnifiedDifficultyBridge.nativeNeedsDifficultySelection(difficultyJid)){
        difficultyPicker.loadAssets(getAssets());
        difficultyPicker.showForNewGame();
    }
 }
 public static volatile boolean postGameActive=false;
 public static native boolean nativeIsPostGameActive();
 public static native void nativeSetUnifiedJourneyEnabled(boolean enabled);
 public static native boolean nativeIsUnifiedJourneyEnabled();
 public static native boolean nativeBindSaveRootDir(String absPath);
 public static native boolean nativeRunStartupRecovery();
 public static native boolean nativeIsRecoveryBlocked();
 public static native boolean nativeRetryStartupRecovery();
 public static native boolean nativeIsPostMumutaroCompleted();
 public static native boolean nativeRetryPendingMumutaroCommit();
 public static native int nativeInspectUnifiedSavePlan();
 public static native boolean nativeCommitUnifiedHdSave(String hdJson);
 public static native String nativeGetActiveJourneyId();
 public static native boolean nativeIsActiveJourneyHdInitialized();
 public static native boolean nativeCanLoadHdSaveForActiveJourney(String hdJson);
 public static boolean isJourneySaveBlocked(){if(!unifiedJourneyEnabled)return false;if(recoveryBlocked)return true;try{if(nativeIsRecoveryBlocked()){recoveryBlocked=true;return true;}}catch(Throwable t){recoveryBlocked=true;return true;}return false;}
 public static boolean retryUnifiedRecovery(){if(!unifiedJourneyEnabled)return true;try{boolean ok=nativeRetryStartupRecovery();recoveryBlocked=!ok;if(ok){postMumutaroCompleted=nativeIsPostMumutaroCompleted();nativeInspectUnifiedSavePlan();}android.util.Log.i("HuyetNguyetB3","retryRecovery ok="+ok+" blocked="+recoveryBlocked);return ok;}catch(Throwable t){recoveryBlocked=true;android.util.Log.e("HuyetNguyetB3","retryRecovery failed",t);return false;}}
 void bootstrapUnifiedJourney(){try{unifiedJourneyEnabled=nativeIsUnifiedJourneyEnabled();boolean bound=nativeBindSaveRootDir(getFilesDir().getAbsolutePath());boolean recOk=!unifiedJourneyEnabled||(bound&&nativeRunStartupRecovery());recoveryBlocked=unifiedJourneyEnabled&&!recOk;postMumutaroCompleted=unifiedJourneyEnabled&&recOk&&nativeIsPostMumutaroCompleted();if(unifiedJourneyEnabled&&recOk){nativeInspectUnifiedSavePlan();}unifiedUiActive=nativeIsUnifiedUiActive();android.util.Log.i("HuyetNguyet40I","unifiedUiActive="+unifiedUiActive);postGameActive=nativeIsPostGameActive();android.util.Log.i("HuyetNguyet40J","postGameActive="+postGameActive);android.util.Log.i("HuyetNguyetB3","bootstrap enabled="+unifiedJourneyEnabled+" bound="+bound+" recOk="+recOk+" blocked="+recoveryBlocked+" postMumutaro="+postMumutaroCompleted);}catch(Throwable t){if(unifiedJourneyEnabled){recoveryBlocked=true;}android.util.Log.e("HuyetNguyetB3","bootstrap failed",t);}}
 String path(String s){return s.startsWith("/")?s.substring(1):s;}
 byte[] io(int op,String s,byte[] bytes){
 try{
 String file="rms_"+android.util.Base64.encodeToString(s.getBytes("UTF-8"),11);
 if(op!=0&&isJourneySaveBlocked()){android.util.Log.w("HuyetNguyetB3","Blocked Game.io op="+op+" key="+s+" while recovery is blocked");return null;}
 if(op==3){if(unifiedJourneyEnabled&&inMumutaroEndFlow&&("rms_c2F2ZWQ".equals(file)||"rms_bmluamFzYXZl".equals(file)))return bytes;deleteFile(file);return bytes;}
 if(op==2){try(FileOutputStream out=openFileOutput(file,0)){out.write(bytes);out.flush();out.getFD().sync();}return bytes;}
 try(InputStream in=op==0?getAssets().open(path(s)):openFileInput(file)){
 ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] buf=new byte[4096];int n;
 while((n=in.read(buf))>0)out.write(buf,0,n);return out.toByteArray();}
 }catch(Exception ex){return null;}}
 void stopAudio(){if(music!=null){music.release();music=null;}}
 int anchor(int x,int w,int flags,int center,int end){return x-((flags&end)!=0?w:(flags&center)!=0?w/2:0);}
 private volatile boolean baseSoundOff;
 private boolean bossMusicActive;
 private void syncBossMusic(boolean battle) {
  if(bossMusicActive==battle)return;
  bossMusicActive=battle;
  if(expansion!=null && expansion.active)return;
  local.ns3.expansion.Audio40K2Manager audio=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);
  if(audio!=null)audio.onMumutaroBattleChanged(battle,hd,baseSoundOff);
 }
 int bridge(int op,String s,int b,int c,int d,int e,int f,int g,int h,int i,int j){
 switch(op){
 case 0:
 if(paused&&!closed){boolean resume=music!=null&&music.isPlaying();if(resume)music.pause();while(paused&&!closed)SystemClock.sleep(40);if(resume)music.start();}
 if(closed)return -1;Integer key=keys.poll();return key==null?0:key;
 case 1:{boolean before=art.enabled;art.begin(hd,b,c);cv=new Canvas(frame);cv.scale(2,2);tx=ty=0;p.setColor(Color.BLACK);return before==art.enabled?0:1;}
 case 9:return worldWidth;
 case 2:baseSoundOff=d!=0;syncBossMusic(e!=0);scene=c>0?200+c:b;synchronized(front){buffer.drawBitmap(frame,0,0,null);}view.postInvalidate();break;
 case 3:
 if(ids.containsKey(s))return ids.get(s);
 try(InputStream in=getAssets().open(path(s))){Bitmap img=BitmapFactory.decodeStream(in);if(img==null)return 0;int id=images.size();art.register(path(s),id,img);images.add(img);ids.put(s,id);return id;}catch(Exception ex){return 0;}
 case 4:return images.get(b).getWidth();
 case 5:return images.get(b).getHeight();
 case 6:return (int)Math.ceil(p.measureText(s));
 case 7:{stopAudio();bossMusicActive=c!=0;boolean baseMuted=(b!=0);local.ns3.expansion.Audio40K2Manager a40k2=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);if(a40k2!=null&&a40k2.onOriginalBaseMusicRequest(path(s),scene,hd,baseMuted,bossMusicActive))break;try(AssetFileDescriptor fd=getAssets().openFd(path(s))){music=new MediaPlayer();music.setDataSource(fd.getFileDescriptor(),fd.getStartOffset(),fd.getLength());music.prepare();if(a40k2!=null){float v=a40k2.getEffectiveBgmGain();music.setVolume(v,v);}music.start();}catch(Exception ex){stopAudio();}}break;
 case 8:{stopAudio();local.ns3.expansion.Audio40K2Manager a40k2=local.ns3.expansion.Audio40K2Manager.getOrCreate(this);if(a40k2!=null)a40k2.onOriginalBaseMusicStop(b!=0);}break;
 case 23:return art.panorama(cv,b)?1:0;
 case 25:origXu=b;origHpPot=c;origMpPot=d;if(unifiedUiActive)return 1;if(!art.enabled)return 0;art.ui.money=b;art.ui.hpCount=c;art.ui.mpCount=d;return 1;
 case 24:origLv=b;origHp=c;origMaxHp=d;origMp=e;origMaxMp=f;origExp=g;origExpNext=h;if(unifiedUiActive)return 1;art.ui.hud(cv,worldWidth,j,b,c,d,e,f,g,h,images.get(i));return 1;
 case 21:if(art.enabled)art.hero.start(cv,b,c,d,e,f,tx,ty);break;
 case 22:art.hero.finish();break;
 case 10:case 11:{
 if(art.intercept(cv,b))return 0;
 Bitmap img=images.get(b);
 if(op==11){h=c;i=d;j=e;c=d=g=0;e=img.getWidth();f=img.getHeight();}
 if(e<=0||f<=0)return 0;
 int w=g>=4?f:e,z=g>=4?e:f;
 int x=anchor(h,w,j,1,8)+tx,y=anchor(i,z,j,2,32)+ty;
 if(art.enabled)art.ui.aura(cv,b,x,y,w,z);
 Bitmap hi=art.hero.part(b,art.texture(b),x,y,w,z);
 cv.save();cv.translate(x+w*.5f,y+z*.5f+art.hero.offset(b));
 if(g==3||g==1)cv.rotate(180);else if(g==5||g==7)cv.rotate(90);else if(g==6||g==4)cv.rotate(-90);
 if(g==1||g==2||g==4||g==7)cv.scale(-1,1);
 int mult=hi==null?1:2;
 source.set(c*mult,d*mult,(c+e)*mult,(d+f)*mult);
 target.set(-e*.5f,-f*.5f,e*.5f,f*.5f);
 cv.drawBitmap(hi==null?img:hi,source,target,null);cv.restore();break;}
 case 12:if(s!=null)cv.drawText(s,anchor(b,(int)p.measureText(s),d,1,8)+tx,c+ty+((d&64)!=0?0:(d&32)!=0?-3:11),p);break;
 case 13:
 if(art.enabled)switch(b){
 case 0x642200:b=0x233951;break;
 case 0x4a1900:b=0x122135;break;
 case 0xbb6610:case 0xbb6611:b=0xc49b61;break;
 case 0x440022:case 0x330011:b=0x192c46;break;
 case 0xd37a1f:b=0xe3b66d;break;
 case 0xeba53e:case 0xeb953e:b=0x54abbb;break;
 }
 p.setColor(0xff000000|b);break;
 case 14:cv.restoreToCount(1);cv.save();cv.clipRect(b+tx,c+ty,b+tx+Math.max(0,d),c+ty+Math.max(0,e));break;
 case 15:tx+=b;ty+=c;break;
 case 16:return tx;
 case 17:return ty;
 case 18:cv.drawLine(b+tx,c+ty,d+tx,e+ty,p);break;
 case 19:case 20:p.setStyle(op==19?Paint.Style.STROKE:Paint.Style.FILL);cv.drawRect(tx+b,ty+c,tx+b+d,ty+c+e,p);p.setStyle(Paint.Style.FILL);break;
 }return 0;}
 void immersive(){
 getWindow().getDecorView().setSystemUiVisibility(
 View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|
 View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|
 View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
 }
 public void onWindowFocusChanged(boolean focus){
 super.onWindowFocusChanged(focus);
 if(focus)immersive();
 else if(view!=null)view.pad.cancel();
 }
 class Pad extends View{
 final Controls pad=new Controls(keys);
 final Paint brush=new Paint(Paint.ANTI_ALIAS_FLAG);
 final Path shape=new Path();
 Canvas out;
 float sx=1,sy=1;
 int safeLeft,safeRight;
 long lastDialogue;
 private int lastPromptSound;
 final Rect viewport=new Rect();
 float switchX,expX;
 int graphicsPointer=-1;
 boolean switchVisible;
 final Overlay overlay=new Overlay(){
 void circle(float x,float y,float r,int color){brush.setColor(color);out.drawCircle(x,y,r,brush);}
 void label(String value,float x,float y,float size,int color){
 brush.setColor(color);brush.setTextSize(size);
 out.drawText(value,x,y-(brush.ascent()+brush.descent())/2,brush);
 }
 void poly(int color,float... coords){
 brush.setColor(color);shape.reset();shape.moveTo(coords[0],coords[1]);
 for(int i=2;i<coords.length;i+=2)shape.lineTo(coords[i],coords[i+1]);
 shape.close();out.drawPath(shape,brush);
 }
 };
 Pad(){super(Game.this);brush.setTextAlign(Paint.Align.CENTER);brush.setTypeface(Typeface.DEFAULT_BOLD);}
 void position(){
 if(worldWidth==0)return;
 int margin=Math.min(35,Math.max(0,(worldWidth-290)/2));
 switchX=30+Math.min(margin,(int)Math.ceil(safeLeft/sx));
 expX=switchX+54;
 viewport.set(0,0,worldWidth,240);
 pad.unifiedLayout=unifiedUiActive;pad.layout(worldWidth,Math.min(margin,(int)Math.ceil(safeLeft/sx)),Math.min(margin,(int)Math.ceil(safeRight/sx)));
 }
 public WindowInsets onApplyWindowInsets(WindowInsets insets){
 if(Build.VERSION.SDK_INT>=28){
 DisplayCutout cut=insets.getDisplayCutout();
 safeLeft=cut==null?0:cut.getSafeInsetLeft();safeRight=cut==null?0:cut.getSafeInsetRight();position();
 }
 return super.onApplyWindowInsets(insets);
 }
 protected void onSizeChanged(int w,int h,int ow,int oh){
 if(w<=0||h<=0||w<h)return;
 if(front==null)startGame(Math.max(240,Math.round(w*240f/h)));
 sx=w/(float)worldWidth;sy=h/240f;
 position();
 if(origUiHost!=null)origUiHost.onViewportChanged(worldWidth,240);
 if(unifiedUiActive&&expansion!=null&&expansion.unifiedUiHost!=null)expansion.unifiedUiHost.onViewportChanged(worldWidth,240);
 }
 protected void onDraw(Canvas canvas){
 if(front==null)return;
 if(UnifiedDifficultyBridge.isFeatureActive() && nativeTakeDifficultyPrompt())bindDifficultyPicker();
 if(expansion!=null&&expansion.active){
 canvas.save();canvas.scale(sx,sy);
 out=canvas;
 expansion.stepAndRender(canvas,pad,overlay,worldWidth,hd,switchX,expX);
 out=null;canvas.restore();
 if(expansion.active)postInvalidateOnAnimation();
 return;
 }
 int mode=scene,needed=mode>200?mode-200:0;if(needed!=0)mode=1;long now=SystemClock.uptimeMillis();
 if(mode==-1)lastDialogue=now;
 if(mode==1&&now-lastDialogue<200)mode=-1;
 pad.state(mode);pad.prompt(mode==1?needed:0);
 int shownDigit=mode==1?needed:0;
 local.ns3.expansion.Audio40K2Manager audio=local.ns3.expansion.Audio40K2Manager.getOrCreate(Game.this);
 if(audio!=null){
  audio.syncBaseMute(baseSoundOff);
  if(shownDigit>0 && shownDigit!=lastPromptSound)
   local.ns3.expansion.Audio40K2Manager.cueWithParams(local.ns3.expansion.Audio40K2Bridge.EVT_QTE_PROMPT,shownDigit,0,3);
 }
 lastPromptSound=shownDigit;
 canvas.save();canvas.scale(sx,sy);
 synchronized(front){canvas.drawBitmap(front,null,viewport,null);}
 out=canvas;
 if(FgRuntimeBridge.isEnabled()){
  fgPortalRenderer.load(Game.this);fgCutsceneOverlay.load(Game.this);fgHudOverlay.load(Game.this);
  FgRuntimeBridge.nativePollBaseTriggers(now);
  FgRuntimeBridge.nativeFillHudSnapshot(fgHudBuf);
  float animSec=(now%600000L)/1000f;
  float heroWorldX=fgHudBuf[4];
  if(fgHudBuf[8]!=0){float sx11=worldWidth*0.5f+(688f-heroWorldX);if(sx11>=-64f&&sx11<=worldWidth+64f)fgPortalRenderer.renderMap11ToriiEchoPillar(canvas,sx11,184f,animSec);}
  if(fgHudBuf[9]!=0){float portalWX=(fgHudBuf[15]!=0)?384f:360f;float sx14=worldWidth*0.5f+(portalWX-heroWorldX);if(sx14>=-64f&&sx14<=worldWidth+64f)fgPortalRenderer.renderMap14OunioPortal(canvas,sx14,192f,fgHudBuf[1],animSec);}
 }
 if(unifiedUiActive){
  switchVisible=false;
  local.ns3.expansion.UnifiedUiHost uih=getOrInitOriginalUiHost();
  if(uih!=null){
   int hpDisplay=local.ns3.expansion.UnifiedEconomyBridge.getTotalHpPotionsSafe(origHpPot);
   int mpDisplay=local.ns3.expansion.UnifiedEconomyBridge.getTotalMpPotionsSafe(origMpPot);
   int linkDone=(FgRuntimeBridge.isEnabled()&&fgHudBuf[0]!=0)?fgHudBuf[13]:-1;
   boolean recBlk=(FgRuntimeBridge.isEnabled()&&fgHudBuf[14]!=0);
   int anchor=(FgRuntimeBridge.isEnabled()&&fgHudBuf[0]!=0)?fgHudBuf[10]:0;
   boolean showInt=(anchor!=FgRuntimeBridge.ANCHOR_NONE && shownDigit==0 && mode==1);
   uih.adapter.syncFromOriginalWorld(fgHudBuf[3],origLv,origHp,origMaxHp,origMp,origMaxMp,origExp,origExpNext,origXu,hpDisplay,mpDisplay,linkDone,recBlk,showInt,fgAnchorLabelVi(anchor));
   uih.drawOriginalWorldHud(canvas,worldWidth,240,pad.mode,pad.needed,pad.expanded,pad.extraX,pad.CX,pad.CY,pad.R,pad.CODES,pad.mask,pad.joyX,pad.joyY,pad.dx,pad.dy,pad.stick>=0);
   uih.drawOverlaysOnly(canvas,worldWidth,240);
  }
 }else{
  overlay.hd=hd;overlay.render(pad);
  switchVisible=mode==1||mode==3;
  if(switchVisible){
   brush.setColor(hd?0xe6ffdda2:0xcae0e6ee);
   canvas.drawRoundRect(switchX-23,11,switchX+23,35,10,10,brush);
   brush.setColor(hd?0xe821344b:0xe62c3444);
   canvas.drawRoundRect(switchX-22,12,switchX+22,34,9,9,brush);
   overlay.label(hd?"HD":"Classic",switchX,23,hd?12:9,hd?0xffffe6b5:Color.WHITE);
   brush.setColor(0xe6f4cf85);
   canvas.drawRoundRect(expX-28,11,expX+28,35,10,10,brush);
   brush.setColor(0xe87f1d1d);
   canvas.drawRoundRect(expX-27,12,expX+27,34,9,9,brush);
   overlay.label("H.Nguyệt",expX,23,9.2f,0xffffe6b5);
  }
  if(FgRuntimeBridge.isEnabled())fgHudOverlay.render(canvas,worldWidth,fgHudBuf);
 }
 if(FgRuntimeBridge.isEnabled()){
  if(fgHudBuf[11]>0)fgCutsceneOverlay.render(canvas,worldWidth,240f,fgHudBuf[11],0.033f);
  fgPortalRenderer.renderWorldTransitionOverlay(canvas,worldWidth,240f,0.033f);
 }
 if(difficultyPicker.isVisible())difficultyPicker.render(canvas,worldWidth,240);
 out=null;canvas.restore();
 }
 public boolean onTouchEvent(MotionEvent e){
 if(difficultyPicker.isVisible() && (expansion==null||!expansion.active)){
    if(e.getActionMasked()==MotionEvent.ACTION_UP) difficultyPicker.handleTap(e.getX()/sx,e.getY()/sy,level->{
        if(!isJourneySaveBlocked() && difficultyJid.equals(nativeGetActiveJourneyId()) &&
           UnifiedDifficultyBridge.nativeConfirmNewGameDifficulty(difficultyJid,level))difficultyPicker.hide(); else difficultyPicker.showForNewGame();
    });
    pad.cancel();invalidate();return true;
 }
 int action=e.getActionMasked();
 // The portal DOWN enters HD immediately. Its UP can be consumed by the HD overlay.
 if((action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP||action==MotionEvent.ACTION_CANCEL)&&FgRuntimeBridge.isEnabled())FgRuntimeBridge.nativeReleaseInteractButton();
 if(action==MotionEvent.ACTION_CANCEL){graphicsPointer=-1;pad.cancel();if(expansion!=null&&expansion.active)expansion.cancelTouch();invalidate();return true;}
 if(unifiedUiActive&&expansion!=null&&expansion.active&&expansion.onUnifiedUiTouchEvent(e,sx,sy,worldWidth,240)){invalidate();return true;}
 if(unifiedUiActive&&(expansion==null||!expansion.active)){
  local.ns3.expansion.UnifiedUiHost uih=getOrInitOriginalUiHost();
  if(uih!=null&&uih.isAnyModalOrMenuOpen()){
   pad.cancel();
   uih.onTouchEvent(e,sx,sy,0f,0f,worldWidth,240);
   invalidate();return true;
  }
  if(uih!=null&&pad.mode==1&&(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN)){
   int idx=e.getActionIndex();
   float tlx=e.getX(idx)/sx, tly=e.getY(idx)/sy;
   int hit=uih.hitTestHud(tlx,tly);
   if(hit==local.ns3.expansion.UnifiedUiHud.HIT_MENU){pad.cancel();uih.openMenu();invalidate();return true;}
   if(hit==local.ns3.expansion.UnifiedUiHud.HIT_POTION_HP){useOriginalQuickPotion(true);invalidate();return true;}
   if(hit==local.ns3.expansion.UnifiedUiHud.HIT_POTION_MP){useOriginalQuickPotion(false);invalidate();return true;}
   if(hit==local.ns3.expansion.UnifiedUiHud.HIT_INTERACT){triggerOriginalFgInteract();invalidate();return true;}
  }
 }
 boolean down=action==0||action==5,up=action==1||action==6;
 for(int k=0;k<e.getPointerCount();k++){
 if(action!=2&&k!=e.getActionIndex())continue;
 int pointer=e.getPointerId(k);
 float lx=e.getX(k)/sx,ly=e.getY(k)/sy;
 if(FgRuntimeBridge.isEnabled()&&!(expansion!=null&&expansion.active)){
  if(down&&fgCutsceneOverlay.hitTestSkip(lx,ly)){FgRuntimeBridge.nativeCompleteOrSkipCutscene(fgHudBuf[11],true);invalidate();continue;}
  if(down&&fgHudOverlay.hitTestInteract(lx,ly)){
   String res=FgRuntimeBridge.nativeInteractBaseWorld(SystemClock.uptimeMillis(),true,fgHudBuf[15]!=0,false);
   if(res!=null&&res.startsWith("OK:TRANSIT_OK:14_TO_101")){fgPortalRenderer.startWorldTransition();if(expansion!=null)expansion.enter(true);}
   invalidate();continue;
  }
 }
 if(expansion!=null&&expansion.active&&expansion.isGalleryOpen()){expansion.onCombatTouch(pointer,lx,ly,down,up);keys.clear();continue;}
 boolean topVisible=switchVisible||(expansion!=null&&expansion.active);
 if(down&&topVisible&&Math.abs(lx-switchX)<=25&&Math.abs(ly-23)<=16){
 graphicsPointer=pointer;hd=!hd;getPreferences(0).edit().putBoolean("hd",hd).apply();
 continue;
 }
 if(down&&topVisible&&Math.abs(lx-expX)<=29&&Math.abs(ly-23)<=16){
 graphicsPointer=pointer;
 if(expansion!=null){if(expansion.active)expansion.exitToBaseGame();else expansion.enter();}
 continue;
 }
 if(expansion!=null&&expansion.active&&expansion.isTrialArenaActive()&&down&&expansion.onArenaHudTouch(lx,ly)){
 graphicsPointer=pointer;keys.clear();continue;
 }
 if(expansion!=null&&expansion.active&&!expansion.isTrialArenaActive()&&down&&ly>=40&&ly<=66&&Math.abs(lx-worldWidth*.5f)<=60){
 graphicsPointer=pointer;expansion.onInteractTap();continue;
 }
 if(pointer==graphicsPointer){if(up)graphicsPointer=-1;continue;}
 if(expansion!=null&&expansion.active&&pad.mode==-1&&down){
 expansion.onDialogueAdvance();continue;
 }
 if(expansion!=null&&expansion.active&&expansion.onCombatTouch(pointer,lx,ly,down,up)){keys.clear();continue;}
 pad.touch(pointer,lx,ly,down,up);
 if(expansion!=null&&expansion.active){if(down)expansion.rememberPress(pad);keys.clear();}
 }
 invalidate();return true;
 }
 }
}
