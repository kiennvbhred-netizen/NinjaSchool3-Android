package local.ns3;
import android.graphics.*;
import android.os.SystemClock;
import java.util.HashMap;

final class InterfaceArt {
 final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
 final HashMap<Integer,Bitmap> weapons=new HashMap<>();
 final HashMap<Integer,Integer> glow=new HashMap<>();
 final RectF icon=new RectF();
 int hpCount,mpCount,money;
 InterfaceArt(){p.setTypeface(Typeface.DEFAULT_BOLD);}
 void register(int id,String name,Bitmap src){
 if(name.matches("u/wpt[0-6]\\.png"))weapons.put(name.charAt(5)-48,src);
 if(name.matches("mob/rong[0-5]\\.png"))glow.put(id,0xff8034);
 else if(name.matches("mob/cho[01]\\.png"))glow.put(id,0x5deaff);
 else if(name.matches("mob/nhen[01]\\.png"))glow.put(id,0x76ffb0);
 else if(name.matches("mob/r[023]\\.png"))glow.put(id,0xff4657);
 else if(name.matches("mob/cao[0-2]\\.png"))glow.put(id,0xffb449);
 else if(name.startsWith("mob/p"))glow.put(id,0xff7830);
 else if(name.startsWith("mob/t"))glow.put(id,0xb474ff);
 }
 void aura(Canvas g,int id,int x,int y,int w,int h){
 Integer rgb=glow.get(id);if(rgb==null||w<7||h<7)return;
 float cx=x+w*.5f,cy=y+h*.5f;
 float t=SystemClock.uptimeMillis()*.0036f;
 float radius=(.62f+.055f*(float)Math.sin(t))*Math.max(w,h);
 for(int n=0;n<4;n++){
 p.setColor((0x0b000000+n*0x06000000)|rgb);
 g.drawCircle(cx,cy,radius*(1.28f-.17f*n),p);
 }
 for(int j=0;j<4;j++){
 float a=t+j*1.571f;
 float u=cx+(float)Math.cos(a)*radius,v=cy+(float)Math.sin(a)*radius*.79f;
 p.setColor(0xb0000000|rgb);g.drawRect(u-1,v-.5f,u+1,v+.5f,p);
 }
 }
 void panel(Canvas c,float x,float y,float w,float h,float r,int color){
 p.setColor(color);c.drawRoundRect(x,y,x+w,y+h,r,r,p);
 }
 void text(Canvas c,String s,float x,float y,float z,int col){
 p.setTextAlign(Paint.Align.CENTER);p.setColor(col);p.setTextSize(z);
 c.drawText(s,x,y-(p.ascent()+p.descent())*.5f,p);
 }
 void meter(Canvas c,int x,int y,int w,int value,int max,int primary,int accent,String name){
 panel(c,x,y,w,11,3,0xff283850);
 float f=Math.max(0,Math.min(1,value/(float)Math.max(1,max)));
 float active=(w-2)*f;
 if(active>0){
 panel(c,x+1,y+1,active,9,2,primary);
 panel(c,x+1,y+1,active,2,1,accent);
 }
 text(c,name,x-13,y+5.5f,8,accent);
 text(c,value+" / "+max,x+w/2f,y+5.5f,8,0xfffff7df);
 }
 void hud(Canvas c,int width,int y,int level,int hp,int maxHp,int mp,int maxMp,int xp,int next,Bitmap weapon){
 c.save();c.translate(0,y);
 panel(c,0,0,width,33,0,0xff101929);
 panel(c,0,0,width,1,0,0xffdbb976);
 panel(c,4,5,32,23,4,0xff26364a);
 text(c,"CẤP",20,11,6.6f,0xffcdb389);text(c,""+level,20,21,10,0xffffdc94);
 panel(c,40,5,23,23,4,0xffa38658);panel(c,41,6,21,21,3,0xff172638);
 if(weapon!=null){icon.set(43,8,61,26);c.drawBitmap(weapon,null,icon,null);}
 int x=89,w=width-161;
 meter(c,x,3,w,hp,maxHp,0xffae3045,0xffff876f,"HP");
 meter(c,x,15,w,mp,maxMp,0xff2269a1,0xff73d0ff,"MP");
 panel(c,x,28,w,2,1,0xff364151);
 panel(c,x,28,w*Math.min(1f,Math.max(0,xp/(float)Math.max(1,next))),2,1,0xffffc65e);
 text(c,"EXP",x-13,28,5.7f,0xfff2c56d);
 panel(c,width-67,4,63,25,4,0xff213048);
 text(c,"◆  "+money,width-36,10,8,0xffffcf78);
 text(c,"+"+hpCount,width-51,22,8,0xffff9186);
 text(c,"+"+mpCount,width-20,22,8,0xff89d9ff);
 c.restore();
 }
}
