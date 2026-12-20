package local.ns3;

// Logical pixels. The bottom 49 pixels belong to the original status bar.
abstract class Overlay {
 boolean hd;
 abstract void circle(float x,float y,float radius,int color);
 abstract void label(String s,float x,float y,float size,int color);
 abstract void poly(int color,float... vertices);
 final int white=0xfffff6db, dark=0xb0111928, rim=0xb9f6e3ba;
 void key(Controls c,int n,int tone){
 float x=c.CX[n],y=c.CY[n],r=c.R[n];boolean down=c.active(c.CODES[n]);
 if(hd){
 circle(x,y+1,r+1,0x88081523);
 circle(x,y,r,down?0xfffff7c9:0xe2eac78a);
 circle(x,y,r-1,0xd3162538);
 circle(x,y,r-2.6f,down?0xfaaf532c:tone);
 if(r>=20){
 poly(0xfff4cf85,x-3,y-r+1,x,y-r-1,x+3,y-r+1,x,y-r+3);
 poly(0xfff4cf85,x-3,y+r-1,x,y+r+1,x+3,y+r-1,x,y+r-3);
 }
 return;
 }
 circle(x,y+1.4f,r+1,0x65111928);
 circle(x,y,r,down?0xffffffff:rim);
 circle(x,y,r-1.2f,down?0xf0d47634:tone);
 }
 void render(Controls c){
 int x=c.CX[5],y=c.CY[5];
 if(c.mode>=101){
 poly(0xff0e1823,0,121,c.width,121,c.width,240,0,240);
 label(c.mode==101?"Bật âm thanh?":"Chất lượng hình ảnh",c.width*.5f,145,14,white);
 for(int i=0;i<2;i++){
 int u=c.width/2+(i==0?-54:54);
 int fill=c.active(c.CODES[i])?0xff9c4325:0xff1b303d;
 for(int layer=0;layer<2;layer++){
 int color=layer==0?0xffd5b47e:fill,r=18-layer;
 circle(u-26,194,r,color);circle(u+26,194,r,color);
 poly(color,u-26,194-r,u+26,194-r,u+26,194+r,u-26,194+r);
 }
 label(c.mode==101?(i==0?"Bật":"Tắt"):(i==0?"Cao":"Thấp"),u,194,12,white);
 }
 return;
 }
 if(c.mode==-1){
 circle(x,163,23,0xafffe1a6);circle(x,163,22,c.active(-5)?0xeea34c21:dark);
 label("Tiếp",x,162,11,white);return;
 }
 float j=c.joyX,k=c.joyY;
 circle(j,k,44,hd?0xd0f1ca87:0x99f9ebcb);circle(j,k,43,0x76101c2b);
 circle(j,k,32,0x65e5c994);circle(j,k,31,0x99102134);
 for(int i=0;i<4;i++){
 float vx=i==0?1:i==1?-1:0,vy=i==2?1:i==3?-1:0;
 float a=j+vx*39,b=k+vy*39;
 poly(white,a+vx*2,b+vy*2,a-vx*3+vy*4,b-vy*3+vx*4,a-vx*3-vy*4,b-vy*3-vx*4);
 }
 j+=c.dx;k+=c.dy;
 circle(j,k+1,19,0x88111824);circle(j,k,18,0xeaffdfa2);circle(j,k,16.6f,0xe3284351);circle(j,k-1,13,0xb14c7182);
 if(c.mode==1){
 for(int n=2;n<=3;n++){
 key(c,n,n==2?0xd28b2232:0xd21b4f91);
 label(n==2?"HP":"MP",c.CX[n],24,10,white);
 }
 if(c.needed==0){
 circle(c.extraX,129,16,rim);circle(c.extraX,129,14.8f,dark);
 label(c.expanded?"×":"123",c.extraX,129,c.expanded?16:10,white);
 }
 if(c.expanded){
 for(int n=8;n<=11;n++){key(c,n,0xd11f405b);label(""+(char)c.CODES[n],c.CX[n],c.CY[n],18,white);}
 return;
 }
 key(c,4,0xd02a364b);label("Đổi",c.CX[4],c.CY[4],11,white);
 }
 if(c.needed>0){
 circle(x,y,31,0xffffd478);key(c,5,0xf1973916);
 label(""+c.needed,x,y,24,white);
 }else{
 key(c,5,hd?0xdc9f322b:0xd38e341e);
 if(c.mode==0){label("OK",x,y,14,white);return;}
 // Sword, guard and grip.
 poly(white,x-7,y+1,x+8,y-15,x+15,y-17,x+13,y-10,x-3,y+5);
 poly(0xffffcd74,x-12,y,x-10,y-2,x+1,y+9,x-1,y+11);
 poly(white,x-14,y+9,x-8,y+3,x-5,y+6,x-11,y+12);
 label("ĐÁNH",x,y+17,8.5f,white);
 }
 for(int n=6;n<=7;n++){
 int u=c.CX[n],v=c.CY[n],dir=n==6?-1:1;
 key(c,n,n==6?0xcf075755:0xc32b3245);
 poly(white,u-8,v+dir*2,u,v+dir*10,u+8,v+dir*2,u+5,v-dir,u,v+dir*4,u-5,v-dir);
 label(n==6?"Nhảy":"Đạp",u,v-dir*7,9,white);
 }
 }
}
