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
 boolean unifiedLayout=false;
 void layout(int w,int left,int right){
 cancel();width=w;int edge=w-right;
 if(unifiedLayout){
  // 4.0HI Fix1: Low thumb-friendly joystick + bottom-right HD combat cluster matching UnifiedUiHud 1-to-1
  joyX=(w<=450)?Math.max(44,left+48):Math.max(50,left+56);
  joyY=194;
  // Use the HD combat arc. Keep the original key codes, including 0 (swap) and 8 (stomp).
  extraX=edge-138;
  CX[0]=left+36;CX[1]=edge-36;
  CX[2]=edge-65;CX[3]=edge-24;
  boolean compact=w<=460;
  int[] x=compact?new int[]{28,28,66,66,98,98,66,28}:new int[]{34,34,82,82,122,122,82,34};
  int[] y=compact?new int[]{112,202,212,176,212,178,140,154}:new int[]{102,198,208,166,208,170,126,146};
  int[] rad=compact?new int[]{14,20,14,14,13,13,13,15}:new int[]{15,23,17,16,14,14,14,17};
  for(int i=0;i<8;i++){CX[i+4]=edge-x[i];CY[i+4]=y[i];R[i+4]=rad[i];}
  return;
 }
 joyX=left+55;joyY=142;extraX=edge-153;
 CX[0]=left+36;CX[1]=edge-36;
 CX[2]=edge-65;CX[3]=edge-24;CX[4]=edge-109;CY[4]=101;R[4]=21;
 CX[5]=edge-44;CY[5]=153;R[5]=29;CX[6]=edge-57;CY[6]=98;R[6]=21;CX[7]=edge-101;CY[7]=157;R[7]=20;
 CX[8]=CX[4];CY[8]=101;R[8]=22;CX[9]=CX[6];CY[9]=98;R[9]=22;CX[10]=CX[7];CY[10]=157;R[10]=22;CX[11]=CX[5];CY[11]=153;R[11]=26;
 }
 void state(int value){
 int m=value>=101?value:value==-1?-1:value==1?1:0;
 if(mode==m)return;
 cancel();mode=m;expanded=false;
 }
 boolean visible(int n){if(unifiedLayout&&mode==1)return n>=4&&(needed==0||n<8);return mode==1?(n<4||(expanded?n>=8:n<8)):n==5||mode!=-1&&n<2;}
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
 int toggleY=unifiedLayout?184:129;
 if(!unifiedLayout&&mode==1&&needed==0&&Math.hypot(x-extraX,y-toggleY)<19)return TOGGLE;
 if(!unifiedLayout){
  if(y>=209&&x<CX[0]+37)return 0;
  if(y>=209&&x>CX[1]-37)return 1;
  if(y>=212&&Math.abs(x-width*.5f)<40)return 5;
 }
 int startIdx=unifiedLayout?4:2;
 for(int n=startIdx;n<CODES.length;n++){
 if(visible(n)&&Math.hypot(x-CX[n],y-CY[n])<=R[n]+3)return n;
 }
 if(Math.hypot(x-joyX,y-joyY)<(unifiedLayout?44:54))return STICK;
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
