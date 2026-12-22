package local.ns3;

import android.graphics.*;
import local.ns3.expansion.AnimationRegistry;

/** Bake the base HD costume into the existing animation timeline at map entry. */
final class OriginalHeroArt implements AnimationRegistry.HeroArt {
    final Bitmap head, closed, armor;
    final Bitmap[] legs = new Bitmap[7];
    final Paint pen = new Paint();
    OriginalHeroArt(Hero hero, Bitmap h, Bitmap b, Bitmap[] l, int hid, int bid, int lid) {
        head=hero.costume(hid,h);
        closed=hero.closedEyes();
        armor=hero.costume(bid,b);
        for(int i=0;i<7;i++) legs[i]=hero.costume(lid+i,l[i]);
    }
    void stroke(Canvas c,int color,float width,float x,float y,float u,float v){
        pen.setColor(color);pen.setStrokeWidth(width);c.drawLine(x,y,u,v,pen);
    }
    void katana(Canvas c,float angle){
        c.save();c.translate(15,-20);c.rotate(angle);
        stroke(c,0xff090d20,6,-10,0,30,0);
        stroke(c,0xff556985,3,-9,0,4,0);
        stroke(c,0xffffb747,3,4,-5,4,5);
        stroke(c,0xff87dafa,4,6,0,30,0);
        stroke(c,0xfffff9df,2,6,-1,31,-1);
        stroke(c,0xffffcd80,5,-3,0,2,0);c.restore();
    }
    public Bitmap sheet(String action,int w,int h,int count,int ax,int ay){
        Bitmap strip=Bitmap.createBitmap(w*count,h,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(strip);
        boolean run=action.equals("run"),dash=action.equals("dash"),dead=action.equals("death");
        boolean air=action.equals("jump")||action.equals("fall")||action.equals("air_attack");
        boolean slash=action.contains("attack"),cast=action.equals("cast");
        for(int i=0;i<count;i++){
            float t=i/(float)Math.max(1,count-1);
            double phase=i*2*Math.PI/count;
            float lift=(float)Math.sin(Math.PI*t);
            c.save();c.clipRect(i*w,0,(i+1)*w,h);c.translate(i*w+ax,ay);
            int leg=run?new int[]{2,3,5,1,4,3,5,1}[i%8]:air?6:dash?4:slash?3:0;
            if(dead){c.translate(-6*t,-10*t);c.rotate(-66*t);}
            Bitmap feet=legs[leg];
            c.drawBitmap(feet,-feet.getWidth()/2f,-feet.getHeight(),null);
            float bob=run?(float)Math.cos(2*phase)*2:(float)Math.sin(phase);
            if(action.equals("crouch"))bob+=8;
            if(action.equals("land"))bob+=7*lift;
            if(action.equals("hurt"))c.rotate(-14*lift);
            if(dash||run)c.rotate(dash?18:6,0,-12);
            if(slash)c.rotate(7*lift,0,-12);
            c.translate(0,Math.round(bob));
            // Two fluttering red silk tails, anchored to the headband.
            int len=dash?45:run?39:32;
            for(int j=len;j>=0;j--){
                float q=j/(float)len;
                float y=-43+q*(float)(Math.sin(phase+q*6)*4+(run||dash?-4:7));
                stroke(c,0xff80172e,2,-10-j,y,-10-j,y+6);
                stroke(c,0xffed3442,2,-10-j,y,-10-j,y+4);
                if(j%8<4)stroke(c,0xffff9063,2,-10-j,y,-10-j,y+1);
            }
            if(!slash){
                stroke(c,0xff0a0f26,6,-24,-9,17,-29);
                stroke(c,0xff486488,2,-23,-10,17,-30);
                stroke(c,0xffffbf55,3,12,-31,15,-25);
            }
            c.drawBitmap(armor,-21,-36,null);
            Bitmap face=(closed!=null&&(dead||(action.equals("idle")&&i==count-1)))?closed:head;
            c.drawBitmap(face,-20,-68,null);
            if(slash){
                float angle=action.equals("attack2")?44-120*t:action.equals("attack3")?-123+162*t:-70+105*t;
                katana(c,angle);
            }
            if(cast)stroke(c,0xff9cecff,4,14,-22,19+6*lift,-26-8*lift);
            c.restore();
        }
        return strip;
    }
}
