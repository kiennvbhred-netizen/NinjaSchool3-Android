package local.ns3;
import java.util.*;
import java.util.concurrent.ConcurrentLinkedQueue;

// All coordinates are in the same space as the game canvas.
final class Controls {
 static final int HEIGHT=240;
 static final int STICK=-1,SCREEN=-2,NONE=-3,TOGGLE=-4;
 final int[] CODES={-6,-7,42,35,48,-5,50,56,49,51,55,57};
 final int[] CX=new int[12], CY={222,222,24,24,101,153,98,157,101,98,157,153};
 final int[] R={36,36,16,16,21,29,21,20,22,22,22,26};
 int width=427,joyX=55,joyY=142,mode=0,extraX;
 boolean expanded;
 int needed;
 void prompt(int digit){
 if(needed==digit)return;
 releaseButtons();needed=digit;expanded=false;
 CODES[5]=digit==0?-5:48+digit;
 }
 void releaseButtons(){
 for(Iterator<Integer> it=pointers.values().iterator();it.hasNext();)if(it.next()>=0)it.remove();
 update();
 }
 void layout(int w,int left,int right){
 cancel();width=w;int edge=w-right;
 joyX=left+55;extraX=edge-153;
 CX[0]=left+36;CX[1]=edge-36;
 CX[2]=edge-65;CX[3]=edge-24;CX[4]=edge-109;
 CX[5]=edge-44;CX[6]=edge-57;CX[7]=edge-101;
 CX[8]=CX[4];CX[9]=CX[6];CX[10]=CX[7];CX[11]=CX[5];
 }
 void state(int value){
 int m=value>=101?value:value==-1?-1:value==1?1:0;
 if(mode==m)return;
 cancel();mode=m;expanded=false;
 }
 boolean visible(int n){return mode==1?(n<4||(expanded?n>=8:n<8)):n==5||mode!=-1&&n<2;}
 final Map<Integer,Integer> pointers=new HashMap<>();
 final ConcurrentLinkedQueue<Integer> events;
 int stick=-1,screen=-1,mask=0;
 float dx,dy;
 Controls(ConcurrentLinkedQueue<Integer> queue){events=queue;layout(427,0,0);}
 int bit(int code){return 1<<(code==-5?14:code==-6?12:code==-7?13:code==42?10:code==35?11:code-48);}
 boolean active(int code){return (mask&bit(code))!=0;}
 void update(){
 int next=0;
 for(int n:pointers.values())if(n>=0)next|=bit(CODES[n]);
 float length=(float)Math.hypot(dx,dy);
 if(length>7){
 if(Math.abs(dx)>length*.42f)next|=bit(dx>0?54:52);
 if(Math.abs(dy)>length*.42f)next|=bit(dy>0?56:50);
 }
 for(int pass=0;pass<2;pass++)for(int k=0;k<15;k++){
 int b=1<<k;
 if(((next^mask)&b)==0||((next&b)!=0)!=(pass==1))continue;
 int code=k<10?k+48:k==10?42:k==11?35:k==12?-6:-7;
 if(k==14)code=-5;
 events.offer(((pass==1?1:2)<<24)|(code&65535));
 }
 mask=next;
 }
 int hit(float x,float y){
 if(mode==-1)return 5;
 if(mode>=101)return y>=166?(x<width*.5f?0:1):SCREEN;
 if(mode==1&&needed==0&&Math.hypot(x-extraX,y-129)<19)return TOGGLE;
 if(y>=209&&x<CX[0]+37)return 0;
 if(y>=209&&x>CX[1]-37)return 1;
 if(y>=212&&Math.abs(x-width*.5f)<40)return 5;
 for(int n=2;n<CODES.length;n++){
 if(visible(n)&&Math.hypot(x-CX[n],y-CY[n])<=R[n]+3)return n;
 }
 if(Math.hypot(x-joyX,y-joyY)<54)return STICK;
 return SCREEN;
 }
 int lastX,lastY;
 void touch(int id,float x,float y,boolean down,boolean up){
 if(down){
 int n=hit(x,y);
 // A held joystick direction must not swallow a fresh numbered prompt.
 if(n==5&&needed>0&&active(CODES[5]))events.offer((1<<24)|CODES[5]);
 if(n==TOGGLE){releaseButtons();expanded=!expanded;return;}
 if(n==STICK){if(stick>=0)return;stick=id;}
 if(n==SCREEN){if(screen>=0)return;screen=id;}
 pointers.put(id,n);
 }
 if(!pointers.containsKey(id))return;
 if(id==stick){
 float vx=x-joyX,vy=y-joyY;
 float m=up?0:25f/Math.max(25f,(float)Math.hypot(vx,vy));
 dx=vx*m;dy=vy*m;if(up)stick=-1;
 }else if(id==screen){
 lastX=Math.max(0,Math.min(width-1,(int)x));
 lastY=Math.max(0,Math.min(HEIGHT-1,(int)y));
 events.offer(((up?4:down?3:5)<<24)|(lastX<<12)|lastY);
 if(up)screen=-1;
 }else if(!up&&mode!=-1){
 int n=hit(x,y);pointers.put(id,n>=0?n:NONE);
 }
 if(up)pointers.remove(id);
 update();
 }
 void cancel(){
 if(screen>=0)events.offer((4<<24)|(lastX<<12)|lastY);
 pointers.clear();dx=dy=0;stick=screen=-1;update();
 }
}
