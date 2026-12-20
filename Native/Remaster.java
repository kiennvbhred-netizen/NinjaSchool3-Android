package local.ns3;

import android.graphics.*;
import android.os.SystemClock;
import java.util.*;

/** Keep MIDP source rectangles and camera units independent of texture resolution. */
final class Remaster {
 final Hero hero=new Hero();
 private Bitmap sky,peaks,forest;
 final InterfaceArt ui=new InterfaceArt();
 private Landscape gen;
 private final int width;

 private final ArrayList<Bitmap> variants=new ArrayList<>();
 private final Paint ink=new Paint();
 private int snow=-1,camX,camY;
 boolean enabled,wintry;
 private final Rect dest=new Rect();
 Remaster(int w){
 width=w;
 variants.add(null);
 }
 static Bitmap surface(int[] data,int w){
 Bitmap b=Bitmap.createBitmap(data,w,data.length/w,Bitmap.Config.ARGB_8888);
 b.setDensity(Bitmap.DENSITY_NONE);return b;
 }
 void begin(boolean hd,int x,int y){hero.reset();enabled=hd;camX=x;camY=y;wintry=false;}
 void register(String path,int id,Bitmap img){
 ui.register(id,path,img);
 if(path.equals("tuyet.png"))snow=id;
 boolean sprite=path.startsWith("cp/")||path.startsWith("mob/")||path.startsWith("npc/")||path.startsWith("e/")||path.startsWith("c/");
 boolean tile=path.equals("t/t.png");
 Bitmap hi=sprite||Palette.kind(path)!=0?enlarge(img,tile,path):null;
 if(sprite)hero.register(id,path,hi);
 variants.add(hi);
 }
 Bitmap texture(int id){return enabled?variants.get(id):null;}
 void plane(Canvas cv,Bitmap layer,int x,int lift){
 for(int start=-Math.floorMod(x,Winter.W);start<width*2;start+=Winter.W){
 dest.set(start,lift,start+Winter.W,lift+Winter.H);
 cv.drawBitmap(layer,null,dest,null);
 }}
 boolean intercept(Canvas cv,int id){return wintry&&id==snow;}
 boolean panorama(Canvas cv,int map){
 if(!enabled||map<0||map>22||map==21)return false;
 if(gen==null||gen.map!=map){
 gen=new Landscape(map);
 sky=surface(gen.sky(2*width),2*width);
 peaks=surface(gen.peaks(),Winter.W);forest=surface(gen.forest(),Winter.W);
 gen.pixels=null;
 }
 wintry=gen.snow;
 cv.save();cv.scale(.5f,.5f);
 dest.set(0,0,width*2,Winter.H);cv.drawBitmap(sky,null,dest,null);
 int offset=Math.max(-26,Math.min(26,((map==0?506:240)-camY)/10));
 plane(cv,peaks,camX/5,offset);
 plane(cv,forest,camX/2,offset*2);
 long time=SystemClock.uptimeMillis();
 for(int i=0;i<width/(wintry?4:10);i++){
 int drift=12+i%21;
 int x=Math.floorMod(i*137+(int)(time*drift/2300)-camX/(2+i%4),width*2);
 int y=Math.floorMod(i*73+(int)(time*drift/(wintry?1000:-1500)),400);
 int r=i%5==0?3:i%3==0?2:1;
 ink.setColor(wintry?(i%3==0?0xeafff9e8:0xafffffff):(0xaf000000|gen.light));
 cv.drawRect(x,y,x+r,y+r,ink);
 }
 cv.restore();return true;
 }
 // Scale2x, with atlas boundaries kept separate. Cold shadows for the snow tiles.
 static Bitmap enlarge(Bitmap src,boolean tile,String path){
 int w=src.getWidth(),h=src.getHeight();
 int[] in=new int[w*h],out=new int[w*h*4];
 src.getPixels(in,0,w,0,0,w,h);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
 int idx=y*w+x,v=in[idx];
 int u=y==0||tile&&y%24==0?v:in[idx-w], d=y==h-1||tile&&y%24==23?v:in[idx+w];
 int l=x==0?v:in[idx-1],r=x==w-1?v:in[idx+1];
 boolean edge=u!=d&&l!=r;
 int a=edge&&l==u?l:v,b=edge&&r==u?r:v,c=edge&&l==d?l:v,e=edge&&r==d?r:v;
 int index=4*y*w+x*2;
 if(tile&&y/24>=86&&y/24<=93){
 a=frost(a);b=frost(b);c=frost(c);e=frost(e);
 if(y%24==0&&(y/24==86||y/24==90||y/24==92)&&(a>>>24)!=0)a=b=0xfffff3d9;
 }
 out[index]=a;out[index+1]=b;out[index+2*w]=c;out[index+2*w+1]=e;
 }
 return surface(Palette.light(path,out,2*w),2*w);
 }
 static int frost(int color){
 if(color>>>24==0)return color;
 int r=Color.red(color),g=Color.green(color),b=Color.blue(color);
 if(g>r&&b>r)return Color.rgb(Math.min(255,r+8),g,Math.min(255,b+15));
 if(r>228&&g>222)return color;
 int lum=(r+g+b)/3;
 return Color.rgb(18+lum*7/10,22+lum*7/10,46+lum*8/10);
 }
}
