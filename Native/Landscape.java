package local.ns3;

/** The three planes are built once on entry. Artwork has no effect on terrain data. */
final class Landscape extends Winter {
 final int map;
 final boolean snow,cave,grove,night,autumn,inside;
 final int zenith,haze,light,shadow;
 Landscape(int id){
 map=id; snow=id==0||id==1||id==7||id==19;
 cave=id==8||id==10||id==14||id==20;
 grove=id==9||id==15||id==17;
 inside=id==16||id==21;
 night=id==1||id==9||id==11||id==15||id==20||id==22;
 autumn=id==5||id==6||id==13||id==17||id==18;
 int[] tones;
 if(cave)tones=id==10||id==20?new int[]{0x0f122a,0x296687,0x73fbec,0x111a34}:new int[]{0x21132c,0xb44b3b,0xffab50,0x301926};
 else if(inside)tones=new int[]{0x170f24,0x683143,0xffcd67,0x211628};
 else if(night)tones=new int[]{0x121739,0x6585b8,0xffedca,0x18234a};
 else if(autumn)tones=new int[]{0x634163,0xffb06d,0xffedbe,0x512639};
 else if(id==4||id==12)tones=new int[]{0x294f78,0xc5d3be,0xffecbb,0x143944};
 else tones=new int[]{0x20587b,0xb8e7de,0xffedba,0x23485b};
 zenith=tones[0];haze=tones[1];light=tones[2];shadow=tones[3];
 }
 void rect(int x,int y,int w,int h,int c){for(int j=0;j<h;j++)row(x,y+j,w,c);}
 void disk(int x,int y,int r,int color){
 for(int i=-r;i<=r;i++){int a=(int)Math.sqrt(r*r-i*i);row(x-a,y+i,2*a+1,color);}
 }
 void lantern(int x,int y){
 rect(x,y-18,1,18,shadow);rect(x-5,y,11,13,0xa63538);
 rect(x-4,y+1,9,10,0xff8543);rect(x-2,y+1,5,10,light);
 rect(x-5,y-1,11,2,shadow);rect(x-5,y+12,11,2,shadow);rect(x,y+14,1,7,0xff6736);
 }
 int[] sky(int w){
 if(map==0)return super.sky(w);
 random.setSeed(4861+map*733);
 width=w;pixels=new int[w*H];int sx=w*(28+(map*17)%44)/100,sy=82+map%4*11;
 for(int y=0;y<H;y++){
 int color=mix(zenith,haze,Math.min(1,y/223.));
 row(0,y,w,color);
 }
 if(cave||inside)return pixels;
 for(int i=0;i<(night?180:32);i++){
 int x=random.nextInt(w),y=random.nextInt(120);pixel(x,y,light);
 if(i%18==0){row(x-2,y,5,light);rect(x,y-2,1,5,light);}
 }
 for(int r=62;r>=28;r-=3){
 for(int y=-r;y<=r;y++){
 int a=(int)Math.sqrt(r*r-y*y);
 int col=mix(zenith,haze,(sy+y)/223.);
 row(sx-a,sy+y,a*2+1,mix(col,light,(65-r)*.008));
 }}
 disk(sx,sy,28,light);
 if(night){disk(sx-10,sy-10,5,0xf7dbb4);disk(sx+1,sy-15,3,0xf7dbb4);}
 for(int i=0;i<20;i++){
 int x=random.nextInt(w),y=30+random.nextInt(122),size=random.nextInt(80)+20;
 if(Math.abs(sx-x)<size&&Math.abs(y-sy)<26)continue;
 int col=mix(haze,light,night?.04:.27);
 rect(x-size/2,y-2,size,6,col);
 for(int j=0;j<12;j++){
 int a=x-size/2+size*j/12,k=3+random.nextInt(7);
 disk(a,y-1,k,col);row(a-k/2,y-k-1,k,mix(light,col,.56));
 }
 row(x-size/2-8,y+4,size+16,col);row(x-size/3,y+9,size/2,col);
 }
 return pixels;
 }
 void crystals(int x,int y,int h,int dir){
 int half=h/6+2;
 for(int i=0;i<h;i++){
 int w=(int)(half*Math.min(1,(h-i)*3./h));
 int a=x+i*dir/4;
 row(a-w,y-i,w,mix(shadow,light,.25+i*.26/h));
 row(a,y-i,w,mix(shadow,light,.11+i*.16/h));
 pixel(a-w,y-i,light);pixel(a,y-i,mix(light,haze,.5));
 }}
 int[] peaks(){
 if(map==0)return super.peaks();
 width=W;pixels=new int[W*H];
 if(inside){
 for(int x=0;x<W;x+=96){
 rect(x+5,20,85,290,0x382235);
 for(int i=0;i<6;i++)for(int j=0;j<8;j++)rect(x+10+i*13,70+j*22,11,20,mix(0x97452c,light,.6-.07*j));
 }return pixels;}
 if(cave){
 for(int a=0;a<W;a+=18+random.nextInt(37)){
 int length=35+random.nextInt(155),w=10+random.nextInt(19);
 for(int y=0;y<length;y++){
 int span=w*(length-y)/length;
 row(a-span,y,span,mix(shadow,haze,.3+y*.0015));
 row(a,y,span,mix(shadow,haze,.45+y*.0015));
 }}
 for(int x=0;x<W;x++){
 int n=(int)(65+20*noise(x,8,map)+14*noise(x,21,0)+55*Math.pow(Math.abs(noise(x,30,0)),10));
 int bottom=260+(int)(48*noise(x,9,0)+20*noise(x,28,0));
 int tone=mix(shadow,haze,.13+.09*noise(x,44,0));
 rect(x,0,1,n,tone);rect(x,bottom,1,H-bottom,tone);
 rect(x,bottom,1,3,mix(light,haze,.42));
 }
 for(int x=0;x<W;x+=28+random.nextInt(60))crystals(x,314+random.nextInt(24),52+random.nextInt(95),random.nextBoolean()?1:-1);
 return pixels;
 }
 for(int layer=0;layer<2;layer++)for(int x=0;x<W;x++){
 double theta=TAU*x*(layer==0?6:4)/W+map+layer*2;
 int crest=(int)(100+layer*60+78*Math.abs(Math.sin(theta*.5))+16*noise(x,9,map)+6*noise(x,44,2)+2*noise(x,173,0));
 for(int y=crest;y<370;y++){
 double side=Math.sin(theta)+noise(x+y/2,30,2)*.24+noise(x-y/3,87,0)*.12;
 double glow=(side>0?.30:.54)+(layer==0?.18:0);
 int c=mix(shadow,haze,glow);
 if((snow||layer==0)&&y-crest<13+10*noise(x+y/2,25,1)+6*noise(x,98,0))c=mix(c,light,side<0?.79:.35);
 pixel(x,y,mix(c,haze,Math.max(0,y-crest-14)/165.));
 }}
 if(grove)for(int x=0;x<W;x+=18+random.nextInt(19))bamboo(x,4+random.nextInt(7),mix(shadow,haze,.48));
 return pixels;
 }
 void bamboo(int x,int w,int c){
 int bend=random.nextInt(61)-30;
 for(int y=0;y<H;y++){
 int a=x+bend*y/420;row(a,y,w,c);row(a,y,2,mix(c,haze,.27));
 if(y%47==0){row(a-1,y,w+2,shadow);
 for(int i=0;i<27;i++)row(a+i,y-i/2,Math.min(4,27-i),c);}
 }}
 void crown(int x,int y,int size,int color){
 for(int i=0;i<20;i++){
 int a=x+random.nextInt(size*2)-size,b=y+random.nextInt(size)-size/2;
 int r=3+random.nextInt(size/3);
 disk(a,b,r,color);row(a-r/2,b-r,r,mix(color,light,.23));}
 }
 int[] forest(){
 if(map==0)return super.forest();
 width=W;pixels=new int[W*H];
 if(inside){
 for(int x=0;x<W;x+=96){
 rect(x-7,0,14,H,shadow);rect(x-4,0,2,H,0x964a40);
 rect(x,0,96,50,shadow);rect(x,48,96,4,0xb2784c);
 lantern(x+48,67);
 for(int j=0;j<6;j++)rect(x+j*16,280,3,48,shadow);
 rect(x,275,96,8,shadow);
 }return pixels;}
 if(cave){
 for(int x=0;x<W;x++){
 int h=(int)(22+11*noise(x,11,map)+48*Math.pow(Math.abs(noise(x,26,0)),9));
 rect(x,0,1,h,shadow);
 if(x%4==0)pixel(x,h,mix(shadow,light,.4));
 int k=(int)(315+22*noise(x,7,map)+20*noise(x,15,4));rect(x,k,1,H-k,shadow);
 }
 for(int x=0;x<W;x+=256){lantern(x+35,45);crystals(x,374,76,1);crystals(x+30,375,53,-1);}
 return pixels;}
 for(int x=0;x<W;x++){
 int y=(int)(260+24*noise(x,5,map)+20*noise(x,9,2));rect(x,y,1,H-y,mix(shadow,haze,.24));
 }
 for(int x=0;x<W;x+=10+random.nextInt(10)){
 int y=(int)(270+24*noise(x,5,map)+20*noise(x,9,2));
 pine(x,y,34+random.nextInt(69),mix(shadow,haze,.12),mix(shadow,haze,.32));
 }
 if(grove){
 for(int x=20;x<W;x+=130+random.nextInt(95)){bamboo(x,14,shadow);bamboo(x+23,7,mix(shadow,haze,.18));crown(x,26,65,shadow);}
 }else{
 for(int x=170;x<W;x+=512){
 temple(x,251);lantern(x+45,241);
 for(int j=0;j<2;j++){
 int a=x+130+j*54;rect(a,234,11,81,shadow);rect(a+1,235,5,75,0x9e4735);
 }
 rect(x+113,217,100,6,shadow);rect(x+119,223,88,6,0xc55838);
 rect(x+126,237,75,6,0x9e4735);rect(x+158,228,10,14,shadow);
 lantern(x+121,245);
 }}
 if(autumn||map==3||map==12)for(int x=0;x<W;x+=68){
 rect(x,288,7,72,shadow);crown(x,277,42,autumn?0xa94c32:0x276054);
 crown(x-8,253,27,autumn?0xe67a35:0x4d9274);
 }
 return pixels;
 }
}
