package local.ns3;

import java.util.Random;

/** Pixel artwork in three independently scrolling planes, generated once per session. */
class Winter {
 static final int W=1536,H=480;
 static final double TAU=Math.PI*2;
 final Random random=new Random(73191);
 int[] pixels;
 int width;
 int mix(int a,int b,double t){
 t=Math.max(0,Math.min(1,t));
 int c=0;
 for(int shift=0;shift<=16;shift+=8){
 int s=(a>>shift)&255;
 c|=(s+(int)((((b>>shift)&255)-s)*t))<<shift;
 }
 return c;
 }
 void pixel(int x,int y,int col){
 if(y>=0&&y<H)pixels[y*width+Math.floorMod(x,width)]=0xff000000|col;
 }
 void row(int x,int y,int n,int col){for(int i=0;i<n;i++)pixel(x+i,y,col);}
 int[] sky(int w){
 width=w;pixels=new int[w*H];
 int sx=w*42/100,sy=118;
 for(int y=0;y<H;y++){
 int base=y<119?mix(0x304880,0xcf98ac,y/119.):mix(0xcf98ac,0xffd9ac,(y-119)/60.);
 for(int x=0;x<w;x++){
 double r=Math.hypot(x-sx,y-sy);
 int color=mix(base,0xffb574,Math.exp(-r*r/11300)*.95);
 if(r<37)color=0xffda99;
 if(r<34)color=mix(0xfff9ce,0xffd987,(y-sy+34)/68.);
 pixel(x,y,color);
 }}
 for(int i=0;i<w/15;i++){
 int x=random.nextInt(w),y=random.nextInt(90);
 pixel(x,y,0xffebce);
 if(i%10==0){row(x-1,y,3,0xffecca);pixel(x,y-1,0xffecca);pixel(x,y+1,0xffecca);}
 }
 for(int k=0;k<22;k++){
 int x=random.nextInt(w),y=25+random.nextInt(118),len=20+random.nextInt(124);
 if(Math.abs(x-sx)<len/2+45&&y<133)continue;
 int color=mix(0xb685a8,0xffc19f,y/145.);
 for(int q=0;q<12;q++){
 int a=x+random.nextInt(len)-len/2,r=3+random.nextInt(len/4);
 for(int j=0;j<=r/4;j++){
 int n=(int)Math.sqrt(r*r-16*j*j);
 row(a-n,y-j,n*2,color);
 }}
 row(x-len/2,y+1,len,0xffd6ad);
 row(x-len/3,y+4,len/2,color);
 }
 return pixels;
 }
 double noise(int x,int f,double phase){return Math.sin(TAU*x*f/W+phase);}
 int[] peaks(){
 width=W;pixels=new int[W*H];
 for(int layer=0;layer<2;layer++){
 for(int x=0;x<W;x++){
 double rough=6*noise(x,39,0)+3*noise(x,83,2)+1.8*noise(x,151,4)+noise(x,243,3);
 double p=TAU*x*(layer==0?6:5)/W+layer*1.8;
 int top=(int)(105+layer*36+Math.abs(Math.sin(p/2))*86+noise(x,8,1)*15+rough*.65);
 for(int y=top;y<H;y++){
 int depth=y-top;
 double ridge=Math.sin(p+(depth*.013))+noise(x+y/2,24,1)*.21+noise(x-y/3,60,0)*.09;
 int rock=ridge<-.35?0x8995bc:ridge<.1?0x747fac:0x596a97;
 int snow=ridge<-.12?0xffdbbe:ridge<.17?0xd4cad2:0x9faccc;
 double cut=20+noise(x+y/2,32,0)*13+noise(x-y/2,75,3)*8+noise(x,131,0)*3;
 int color=depth<cut||depth<5?snow:rock;
 pixel(x,y,mix(color,0xffcebb,(layer==0?.32:.04)+Math.max(0,y-166)*.005));
 }}}
 return pixels;
 }
 void pine(int x,int base,int size,int body,int ice){
 for(int y=base-size;y<base;y++)row(x-1,y,3,body);
 for(int l=0;l<7;l++){
 int y=base-size+l*size/9;
 int a=(l+3)*size/50+1;
 for(int i=0;i<a;i++){
 int radius=(int)(i*.8)+random.nextInt(3);
 int u=x-radius;
 row(u,y+i,radius*2+1,body);
 if(i<a*.6)row(u,y+i,1+radius,ice);
 if(i%3==0)row(u-2,y+i,4,ice);
 }}
 }
 void temple(int x,int base){
 int ink=0x343354;
 for(int y=base-104;y<base;y++)row(x-11,y,23,ink);
 for(int y=base-131;y<base-96;y++)pixel(x,y,ink);
 for(int i=0;i<6;i++)row(x-2,base-122+i*3,5,ink);
 for(int level=0;level<4;level++){
 int y=base-91+level*23,w=26+level*6;
 for(int j=0;j<24;j++)row(x-w/2,y+j,w,ink);
 for(int i=-w/2+3;i<w/2-1;i+=5)
 for(int j=5;j<12;j++)row(x+i,y+j,3,j==5?0xff9161:0xffd797);
 for(int i=-w;i<=w;i++){
 double t=Math.abs((double)i/w);
 int h=(int)(-16*(1-t)*(1-t)-6*Math.pow(t,9));
 for(int j=h;j<=3;j++)pixel(x+i,y+j,j==h?0xffdbcb:j<h+3?0xb4c6dd:ink);
 if(i%6==0)pixel(x+i,y+4,ink);
 }
 for(int dir:new int[]{-1,1}){
 int a=x+w*dir;
 for(int j=2;j<=9;j++)pixel(a,y+j,ink);
 for(int j=9;j<14;j++)row(a-1,y+j,3,0xff9856);
 }}
 }
 int[] forest(){
 width=W;pixels=new int[W*H];
 for(int layer=0;layer<2;layer++){
 int[] heights=new int[W];
 for(int x=0;x<W;x++){
 int h=heights[x]=(int)(260+layer*46+25*noise(x,5,layer*2)+22*noise(x,2,4)+6*noise(x,19,4));
 for(int y=h;y<H;y++)pixel(x,y,layer==0?0x6879a0:0x41557a);
 }
 for(int a=0;a<3&&layer==0;a++){int x=158+a*512;temple(x,heights[x]+12);}
 for(int x=0;x<W;x+=3+random.nextInt(10)){
 int z=layer==0?24:62;
 pine(x,heights[x]+10,z+random.nextInt(z),layer==0?0x586b91:0x31496a,layer==0?0x8599b7:0x587893);
 }
 for(int y=220+layer*57;y<H;y++)for(int x=0;x<W;x++){
 int n=y*W+x;if(pixels[n]!=0)pixels[n]=0xff000000|mix(pixels[n],0xb1c8df,(y-220-layer*57)*.008);
 }}
 return pixels;
 }
}
