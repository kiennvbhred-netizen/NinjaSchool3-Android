package local.ns3;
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
 Remaster art;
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
 protected void onPause(){view.pad.cancel();paused=true;super.onPause();}
 protected void onResume(){super.onResume();paused=false;}
 protected void onDestroy(){closed=true;super.onDestroy();}
 public void onBackPressed(){keys.offer(0x100fff9);keys.offer(0x200fff9);}
 String path(String s){return s.startsWith("/")?s.substring(1):s;}
 byte[] io(int op,String s,byte[] bytes){
 try{
 String file="rms_"+android.util.Base64.encodeToString(s.getBytes("UTF-8"),11);
 if(op==3){deleteFile(file);return bytes;}
 if(op==2){try(FileOutputStream out=openFileOutput(file,0)){out.write(bytes);}return bytes;}
 try(InputStream in=op==0?getAssets().open(path(s)):openFileInput(file)){
 ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] buf=new byte[4096];int n;
 while((n=in.read(buf))>0)out.write(buf,0,n);return out.toByteArray();}
 }catch(Exception ex){return null;}}
 void stopAudio(){if(music!=null){music.release();music=null;}}
 int anchor(int x,int w,int flags,int center,int end){return x-((flags&end)!=0?w:(flags&center)!=0?w/2:0);}
 int bridge(int op,String s,int b,int c,int d,int e,int f,int g,int h,int i,int j){
 switch(op){
 case 0:
 if(paused&&!closed){boolean resume=music!=null&&music.isPlaying();if(resume)music.pause();while(paused&&!closed)SystemClock.sleep(40);if(resume)music.start();}
 if(closed)return -1;Integer key=keys.poll();return key==null?0:key;
 case 1:{boolean before=art.enabled;art.begin(hd,b,c);cv=new Canvas(frame);cv.scale(2,2);tx=ty=0;p.setColor(Color.BLACK);return before==art.enabled?0:1;}
 case 9:return worldWidth;
 case 2:scene=c>0?200+c:b;synchronized(front){buffer.drawBitmap(frame,0,0,null);}view.postInvalidate();break;
 case 3:
 if(ids.containsKey(s))return ids.get(s);
 try(InputStream in=getAssets().open(path(s))){Bitmap img=BitmapFactory.decodeStream(in);if(img==null)return 0;int id=images.size();art.register(path(s),id,img);images.add(img);ids.put(s,id);return id;}catch(Exception ex){return 0;}
 case 4:return images.get(b).getWidth();
 case 5:return images.get(b).getHeight();
 case 6:return (int)Math.ceil(p.measureText(s));
 case 7:stopAudio();try(AssetFileDescriptor fd=getAssets().openFd(path(s))){music=new MediaPlayer();music.setDataSource(fd.getFileDescriptor(),fd.getStartOffset(),fd.getLength());music.prepare();music.start();}catch(Exception ex){stopAudio();}break;
 case 8:stopAudio();break;
 case 23:return art.panorama(cv,b)?1:0;
 case 25:if(!art.enabled)return 0;art.ui.money=b;art.ui.hpCount=c;art.ui.mpCount=d;return 1;
 case 24:art.ui.hud(cv,worldWidth,j,b,c,d,e,f,g,h,images.get(i));return 1;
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
 final Rect viewport=new Rect();
 float switchX;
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
 viewport.set(0,0,worldWidth,240);
 pad.layout(worldWidth,Math.min(margin,(int)Math.ceil(safeLeft/sx)),Math.min(margin,(int)Math.ceil(safeRight/sx)));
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
 }
 protected void onDraw(Canvas canvas){
 if(front==null)return;
 int mode=scene,needed=mode>200?mode-200:0;if(needed!=0)mode=1;long now=SystemClock.uptimeMillis();
 if(mode==-1)lastDialogue=now;
 if(mode==1&&now-lastDialogue<200)mode=-1;
 pad.state(mode);pad.prompt(mode==1?needed:0);
 canvas.save();canvas.scale(sx,sy);
 synchronized(front){canvas.drawBitmap(front,null,viewport,null);}
 out=canvas;overlay.hd=hd;overlay.render(pad);
 switchVisible=mode==1||mode==3;
 if(switchVisible){
 brush.setColor(hd?0xe6ffdda2:0xcae0e6ee);
 canvas.drawRoundRect(switchX-23,11,switchX+23,35,10,10,brush);
 brush.setColor(hd?0xe821344b:0xe62c3444);
 canvas.drawRoundRect(switchX-22,12,switchX+22,34,9,9,brush);
 overlay.label(hd?"HD":"Classic",switchX,23,hd?12:9,hd?0xffffe6b5:Color.WHITE);
 }
 out=null;canvas.restore();
 }
 public boolean onTouchEvent(MotionEvent e){
 int action=e.getActionMasked();
 if(action==MotionEvent.ACTION_CANCEL){graphicsPointer=-1;pad.cancel();invalidate();return true;}
 boolean down=action==0||action==5,up=action==1||action==6;
 for(int k=0;k<e.getPointerCount();k++){
 if(action!=2&&k!=e.getActionIndex())continue;
 int pointer=e.getPointerId(k);
 if(down&&switchVisible&&Math.abs(e.getX(k)/sx-switchX)<=25&&Math.abs(e.getY(k)/sy-23)<=16){
 graphicsPointer=pointer;hd=!hd;getPreferences(0).edit().putBoolean("hd",hd).apply();
 continue;
 }
 if(pointer==graphicsPointer){if(up)graphicsPointer=-1;continue;}
 pad.touch(pointer,e.getX(k)/sx,e.getY(k)/sy,down,up);
 }
 invalidate();return true;
 }
 }
}
