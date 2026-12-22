package local.ns3;

import android.graphics.*;
import android.os.SystemClock;
import java.util.HashMap;
import local.ns3.expansion.UnifiedCombatBridge;

/** HD art and secondary motion. The native simulation owns every pose and hit test. */
final class Hero {
 private static final int INK=0xff0b1227,SLATE=0xff24324c,BLUE=0xff395777,ICE=0xff91d6ef,
 GOLD=0xffffbe50,LIGHT=0xffffedab,RED=0xffed3442,WINE=0xff8d193a;
 private final HashMap<Integer,String> parts=new HashMap<>();
 private final HashMap<Integer,Bitmap> costumes=new HashMap<>();
 private final Paint paint=new Paint();
 private final Path path=new Path();

 private Bitmap blink;
 private final Bitmap emptyBladeStub=Bitmap.createBitmap(1,1,Bitmap.Config.ARGB_8888);
 private boolean customBladeActive;
 private Canvas ink;
 private void polygon(int color,float... pts){
 paint.setColor(color);path.reset();path.moveTo(pts[0],pts[1]);
 for(int i=2;i<pts.length;i+=2)path.lineTo(pts[i],pts[i+1]);
 path.close();ink.drawPath(path,paint);
 }
 private void box(int color,float x,float y,float w,float h){
 paint.setColor(color);ink.drawRect(x,y,x+w,y+h,paint);
 }
 private Bitmap head(int height,boolean shut,boolean tense){
 Bitmap b=Bitmap.createBitmap(42,height,Bitmap.Config.ARGB_8888);
 ink=new Canvas(b);ink.translate(0,height-38);
 // Wind-swept hair, light on the upper ridges.
 polygon(INK,9,23,2,20,6,17,1,9,10,12,7,4,16,9,20,0,24,8,32,1,31,9,39,6,36,13,42,12,38,18,41,26,35,24,13,32);
 polygon(SLATE,6,13,14,15,10,8,18,12,20,4,24,12,30,6,28,13,36,9,32,16,39,14,33,21,11,22);
 polygon(BLUE,6,12,14,14,17,17,11,16);
 polygon(BLUE,19,12,21,5,22,12,24,15);
 polygon(BLUE,26,13,30,6,28,13,25,16);
 polygon(ICE,10,7,15,10,14,11);
 polygon(ICE,33,11,38,7,35,11);
 // Face, ear and the shadow under the headband.
 polygon(INK,11,20,35,18,36,28,33,35,28,38,17,37,12,32,9,31,8,26);
 polygon(0xffb15c46,14,22,34,20,34,28,32,34,28,36,18,35,13,30,10,29,10,26,14,26);
 polygon(0xffffb26c,18,22,33,22,33,30,30,34,24,35,18,31);
 polygon(0xffffdb90,22,26,33,24,34,30,30,33,26,32);
 polygon(INK,7,19,22,17,35,16,37,22,32,21,29,26,29,21,23,20,18,28,18,21,14,30,12,25,9,27);
 polygon(WINE,4,18,26,14,35,16,34,20,21,19,7,23);
 polygon(RED,5,18,25,15,35,16,34,18,21,17,7,21);
 box(0xffff7953,11,18,7,1);
 polygon(INK,21,14,32,14,31,20,21,21);
 polygon(GOLD,22,15,31,15,30,19,22,20);
 polygon(LIGHT,22,15,30,15,23,17);
 polygon(WINE,25,17,27,15,29,17,27,19);
 box(LIGHT,26,17,2,1);
 if(!shut){
 polygon(0xfffff6df,19,24,26,26,26,30,21,29);
 polygon(0xfffff6df,30,26,34,23,33,29,30,29);
 box(INK,23,25,3,5);box(INK,31,24,2,5);
 box(0xff4bbedc,24,28,2,1);box(0xffffffff,24,26,1,1);
 polygon(INK,18,22,27,25,27,27,20,25);
 polygon(INK,30,25,35,22,34,25,30,27);
 }else{box(INK,20,27,6,1);box(INK,30,27,4,1);}
 // Navy face wrap with a thin reflected edge.
 polygon(INK,15,29,28,30,34,28,33,34,28,38,19,36);
 polygon(SLATE,18,30,27,32,33,30,30,34,25,36,20,34);
 polygon(BLUE,20,31,27,32,32,30,28,34);
 if(tense)box(GOLD,28,32,3,1);
 ink=null;return b;
 }
 private Bitmap tunic(){
 Bitmap b=Bitmap.createBitmap(42,22,Bitmap.Config.ARGB_8888);ink=new Canvas(b);
 polygon(INK,3,9,11,1,29,1,37,5,41,14,36,18,31,16,31,22,12,22,10,18,3,19,0,14);
 polygon(SLATE,10,5,29,3,34,10,29,20,12,20);
 polygon(BLUE,15,4,22,8,29,3,25,14,21,18);
 polygon(GOLD,12,4,16,4,27,15,25,16);
 polygon(INK,30,4,36,6,39,11,36,16,31,14);
 polygon(RED,29,4,36,6,37,9,30,8);
 polygon(0xffeda364,35,10,39,12,38,15,34,15,33,12);
 polygon(WINE,3,8,11,3,17,7,14,15,7,18,2,15);
 polygon(RED,3,8,10,4,16,6,13,11,4,12);
 polygon(GOLD,3,8,9,4,15,5,12,7,7,7,3,10);
 box(LIGHT,7,5,5,1);
 polygon(SLATE,5,13,13,12,16,15,11,19,5,17);
 box(ICE,7,13,5,1);box(BLUE,6,15,6,1);
 box(WINE,13,17,17,4);box(RED,13,17,18,2);
 box(INK,22,16,7,6);box(GOLD,23,17,5,4);box(LIGHT,23,17,3,1);box(WINE,25,18,2,2);
 polygon(WINE,11,0,29,0,31,4,21,7,14,5);
 polygon(RED,11,0,29,0,28,3,20,5,13,3);
 box(0xffff8553,15,1,10,1);
 ink=null;return b;
 }
 void register(int id,String name,Bitmap hi){
 if(!name.startsWith("cp/c")&&!name.startsWith("c/w"))return;
 parts.put(id,name);
 if(name.matches("cp/ch[012]x?\\.png")){
 costumes.put(id,head(hi.getHeight(),false,name.contains("ch2")));
 if(name.equals("cp/ch0.png"))blink=head(38,true,false);
 }else if(name.equals("cp/cb1.png"))costumes.put(id,tunic());
 else if(name.startsWith("cp/cb")||name.startsWith("cp/cl")||name.startsWith("cp/ch")){
 int w=hi.getWidth(),h=hi.getHeight();int[] data=new int[w*h];hi.getPixels(data,0,w,0,0,w,h);
 boolean pants=name.startsWith("cp/cl"),armor=name.startsWith("cp/cb");
 for(int n=0;n<data.length;n++){
 int color=data[n];if((color>>>24)==0)continue;
 int r=Color.red(color),g=Color.green(color),b=Color.blue(color);
 if(armor&&(color==0xffd87840||color==0xffd88040))data[n]=BLUE;
 else if(armor&&(color==0xff884838||color==0xff885038))data[n]=SLATE;
 else if(armor&&color==0xff9b2700)data[n]=WINE;
 else if(armor&&color==0xffbf1900)data[n]=RED;
 else if(r<34&&g<34&&b<34)data[n]=INK;
 else if(r>105&&g<51)data[n]=pants?(r>195?BLUE:r>160?SLATE:0xff19233e):(r>196?RED:WINE);
 else if(r>204&&g>165&&b<72)data[n]=GOLD;
 else if(r==g&&r==b&&r<=105)data[n]=r<55?SLATE:BLUE;
 else if(pants&&b>r&&b>150)data[n]=ICE;
 }
 costumes.put(id,Remaster.surface(data,w));
 }
 }
 private int x,y,prevX,prevY,dir,vx,vy,pose,weapon,oldWeapon=-1,cameraX,cameraY;
 private long time,previous,landed=-1000,step=-1000;
 private int landX,landY,footX,footY,footDir;
 private boolean drawing,ground;
 private long sweepTime=-1000;
 private int sweepX,sweepY,sweepDir;
 private float bob;
 // Reuse the original HD artwork without advancing the base game's animation.
 Bitmap costume(int id, Bitmap fallback) {
   Bitmap b=costumes.get(id);
   return b==null?fallback:b;
 }
 Bitmap closedEyes(){return blink;}
 void reset(){drawing=false;}
 void start(Canvas cv,int wx,int wy,int direction,int frame,int blade,int tx,int ty){
 drawing=true;time=SystemClock.uptimeMillis();dir=direction==1?1:-1;
 pose=frame;weapon=blade;cameraX=tx;cameraY=ty;x=wx+tx;y=wy+ty;
 int dx=wx-prevX,dy=wy-prevY;
 boolean cut=previous==0||time-previous>350||Math.abs(dx)>32||Math.abs(dy)>45;
 if(cut){landed=step=sweepTime=-1000;oldWeapon=-1;vy=0;dx=dy=0;}
 if(dy==0&&vy>2){landX=wx;landY=wy;landed=time;}
 prevX=wx;prevY=wy;previous=time;vx=dx;vy=dy;
 ground=dy==0;
 if(ground&&dx!=0&&time-step>140){step=time;footX=wx;footY=wy;footDir=dir;}
 bob=weapon<0&&ground&&pose<13?(dx==0?(float)Math.sin(time*.004)*.52f:(float)Math.sin(wx*.30)*.65f):0;
 ink=cv;
 if(ground){paint.setColor(0x55322346);cv.drawOval(x-10,y-1.9f,x+10,y+1,paint);}
 puff(landX,landY,time-landed,0);
 puff(footX,footY,time-step,footDir);
 UnifiedCombatBridge bridge=UnifiedCombatBridge.getSharedInstance();
 customBladeActive=(weapon>=0&&bridge!=null&&bridge.shouldReplaceOriginalBlade(weapon));
 if(customBladeActive){bridge.drawOriginalGameWeapon(cv,wx,wy,dir,weapon,tx,ty,true);}
 }
 private void puff(int wx,int wy,long age,int side){
 if(age>=300)return;
 float t=age/300f;
 for(int n=0;n<(side==0?12:6);n++){
 float dx=(side==0?(n%2==0?-1:1):-side)*(4+t*(5+n));
 float dy=(float)(Math.sin(t*Math.PI)*(2+n%5));
 float r=1.9f*(1-t)+.35f;
 box((((int)(205*(1-t)))<<24)|0xd9f5ff,wx+cameraX+dx,wy+cameraY-dy-r,r,r);
 }
 }
 float offset(int id){
 if(!drawing)return 0;
 String n=parts.get(id);return n==null||n.startsWith("cp/cl")?0:bob;
 }
 Bitmap part(int id,Bitmap base,int left,int top,int width,int height){
 if(!drawing)return base;
 String name=parts.get(id);if(name==null)return base;
 if(customBladeActive&&name.startsWith("c/w"))return emptyBladeStub;
 if(name.startsWith("cp/ch")&&height<=21&&height>=18){
 float a=left+(dir==1?5:width-5),b=top+height-5+bob;
 float len=14+Math.min(12,Math.abs(vx)*2)+(weapon>=0?5:0);
 for(int i=(int)(len*2);i>=0;i--){
 float t=i/(len*2);
 float off=(float)(Math.sin(t*6-time*.011)*(1+t*1.7)+t*(Math.abs(vx)>0?-3:4)-t*vy*.38f);
 float xx=a-dir*i*.5f,yy=b+off;
 box(WINE,xx,yy,.66f,3.8f-t*2);
 box(RED,xx,yy,.66f,2.25f-t);
 if(i%12<8)box(0xffff8453,xx,yy,.6f,.55f);
 if(t<.88f)box(0xffa71c38,xx,yy+2+t*4,.65f,1.3f);
 }
 if(blink!=null&&name.equals("cp/ch0.png")&&time%3550<100&&weapon<0&&vx==0)return blink;
 }
 Bitmap custom=costumes.get(id);return custom!=null?custom:base;
 }
 private void arc(float radius,float start,float sweep,float thickness,int color){
 path.reset();
 for(int i=0;i<=32;i++){
 double a=start+sweep*i/32.;
 float u=radius*(float)Math.cos(a),v=radius*(float)Math.sin(a)*.77f;
 if(i==0)path.moveTo(u,v);else path.lineTo(u,v);
 }
 for(int i=32;i>=0;i--){
 double a=start+sweep*i/32.;
 float r=radius-thickness*(float)Math.sin(i*Math.PI/32);
 path.lineTo(r*(float)Math.cos(a),r*(float)Math.sin(a)*.77f);
 }
 path.close();paint.setColor(color);ink.drawPath(path,paint);
 }
 void finish(){
 if(!drawing)return;
 // A short, world-anchored falloff follows the end of a swing.
 if(weapon<0&&time-sweepTime<155){
 float fade=1-(time-sweepTime)/155f;
 for(int i=0;i<7;i++){
 float px=sweepX+cameraX+sweepDir*(20+(i%3)*3+(1-fade)*(7+i));
 float py=sweepY+cameraY-21+i*3-(1-fade)*((i*7)%13);
 box(((int)(190*fade)<<24)|(i%2==0?0xffdd7a:0x8dfaff),px,py,1+fade*2,1);
 }}
 if(customBladeActive&&weapon>=0&&weapon<=14){
 UnifiedCombatBridge bridge=UnifiedCombatBridge.getSharedInstance();
 if(bridge!=null){bridge.drawOriginalGameWeapon(ink,prevX,prevY,dir,weapon,cameraX,cameraY,false);}
 if(weapon>=2&&oldWeapon!=weapon){sweepTime=time;sweepX=prevX;sweepY=prevY;sweepDir=dir;}
 }else if(weapon>=0&&weapon<=14){
 ink.save();ink.translate(x+dir*2,y-15);ink.scale(dir,1);
 if(weapon>=6){
 if(weapon<12){
 float t=(weapon-6)*.2f;
 ink.translate(4,1);
 arc(24+9*t,1.9f-t*1.6f,-1.95f,6.4f,0x967a81ff);
 arc(25+9*t,1.9f-t*1.6f,-1.95f,2.5f,0xffc0fdff);
 arc(20+9*t,1.65f-t*1.6f,-1.45f,1.4f,0xccfff3b0);
 }else{
 float t=(weapon-12)*.5f;
 for(int n=-1;n<=1;n++){
 float yy=n*(4+t*2);
 polygon(n==0?0xf6fffad7:0xcc5de8ff,7,yy,24,yy-1.6f,34+11*t,yy,22,yy+1);
 }
 }
 }else if(weapon<2){
 float a=weapon==0?3:5;
 polygon(0xa1ffdd8f,-12-a,-5,-12,-6,-12,-6-a,-11,-6,-11+a,-5,-11,-4,-12,-4+a,-12,-4);
 }else{
 float start=-2.6f+(weapon-2)*.56f,sweep=weapon==2?1.65f:2.24f;
 float r=weapon==2?24:weapon==3?29:32;
 arc(r+2,start,sweep,8,0x463ee9ff);
 arc(r,start,sweep,4.7f,0xbc43cde5);
 arc(r-.7f,start,sweep,1.9f,0xffe5ffff);
 arc(r-6,start+.63f,sweep*.72f,1.3f,0xe9ffd980);
 for(int n=0;n<9;n++){
 double a=start+sweep*(.2+(n*37%78)*.01);
 float dist=r+3+(n%4)*1.8f;
 float px=(float)Math.cos(a)*dist,py=(float)Math.sin(a)*dist*.77f;
 box(n%2==0?0xffffe096:0xffc4ffff,px,py,n%3==0?2.2f:1,1);
 }
 }
 if(weapon>=2&&oldWeapon!=weapon){
 sweepTime=time;sweepX=prevX;sweepY=prevY;sweepDir=dir;
 }
 ink.restore();
 }
 oldWeapon=weapon;drawing=false;ink=null;
 }
}
