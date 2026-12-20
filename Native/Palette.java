package local.ns3;

/** Lighting and pixel edge pass for individual frames. Source images remain untouched. */
final class Palette {
 static final int TILE=1, BEAST=2, DRAGON=3, ICE=4, VENOM=5, FIRE=6, GUARD=7, SPIRIT=8, GOLD=9, NPC=10, TRIM=11;
 static int kind(String path){
 if(path.startsWith("t/"))return TILE;
 if(path.startsWith("npc/"))return NPC;
 if(path.startsWith("u/")||path.startsWith("i/"))return TRIM;
 if(!path.startsWith("mob/"))return 0;
 String s=path.substring(4);
 if(s.startsWith("rong"))return DRAGON;
 if(s.startsWith("cho"))return ICE;
 if(s.startsWith("nhen"))return VENOM;
 if(s.startsWith("p"))return FIRE;
 if(s.startsWith("r"))return GUARD;
 if(s.startsWith("s")||s.startsWith("t"))return SPIRIT;
 if(s.startsWith("cao"))return GOLD;
 return BEAST;
 }
 static int blend(int a,int b,int amount){
 int left=256-amount;
 return (((a&0xff00ff)*left+(b&0xff00ff)*amount)>>>8&0xff00ff)|(((a&0xff00)*left+(b&0xff00)*amount)>>>8&0xff00);
 }
 static int tint(int kind,int c,int x,int y,int w,boolean top,boolean edge){
 if(c>>>24==0)return c;
 int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
 int v=(r*3+g*6+b)/10;
 int shade=0x11182d,glint=0xffe9ab;
 if(kind==DRAGON){shade=0x4a172f;glint=0xffe992;}
 if(kind==VENOM){shade=0x281431;glint=0xbaf5e7;}
 if(kind==ICE){shade=0x142c60;glint=0xb0faff;}
 if(kind==GOLD){shade=0x5e2234;glint=0xffdca1;}
 if(kind==SPIRIT){shade=0x1d1539;glint=0xd4adff;}
 if(kind==GUARD){shade=0x371738;glint=0xffad76;}
 if(kind==TILE){
 if(y/48>=86&&y/48<=93&&w==48)return c;
 int col;
 if(b>r+26&&g>r+15)col=blend(c,0x76e7fa,36);
 else if(g>r&&g>b)col=blend(c,v>135?0x9fcf56:0x114352,60);
 else if(r>g+30)col=blend(c,v>130?0xd49157:0x451d32,50);
 else col=blend(c,v>130?0xc5cde1:0x1c2740,58);
 if(v<46)col=blend(col,0x121529,77);
 if(top&&v>48)col=blend(col,0xffebc1,63);
 if(v>50&&v<200&&((x*17+y*7+x*y)%31)==0)col=blend(col,0xffedd3,35);
 return (c&0xff000000)|col;
 }
 if(kind==TRIM)return (c&0xff000000)|blend(c,v>135?0xffd994:0x152839,34);
 int col=c;
 if(kind==VENOM&&g>r+8)col=blend(0x0d1933,0x35f0bf,Math.min(222,20+g*2));
 else if(v<28)col=blend(shade,c,64);
 else if(kind==FIRE)col=blend(c,g>133?0xffea75:0xff3547,78);
 else if(kind==DRAGON&&r>g&&g>b)col=blend(c,v>145?0xffb32f:0xca402c,124);
 else if(kind==VENOM&&g>r)col=blend(c,0x1ed9b1,90);
 else if(kind==ICE)col=blend(c,v>174?0xc6fcff:0x386dc3,62);
 else if(kind==SPIRIT&&b>r)col=blend(c,0x8b57df,83);
 else col=blend(c,v<125?shade:glint,v<125?48:25);
 if(top&&kind!=FIRE)col=blend(col,glint,v<28?55:115);
 else if(edge&&v>40)col=blend(col,shade,74);
 if(kind>=DRAGON&&kind<=GOLD&&v>45&&v<190){
 if((x+2*y)%11==0)col=blend(col,glint,46);
 if((x+2*y)%11==1)col=blend(col,shade,36);
 }
 return (c&0xff000000)|col;
 }
 static int[] light(String path,int[] src,int w){
 int k=kind(path);if(k==0)return src;
 int[] out=src.clone();
 for(int i=0;i<src.length;i++){
 boolean top=i<w||src[i-w]>>>24==0;
 boolean edge=i+w>=src.length||src[i+w]>>>24==0;
 out[i]=tint(k,src[i],i%w,i/w,w,top,edge);
 }
 if(k>=BEAST&&k<=GOLD)details(k,src,out,w,path);
 return out;
 }
 // Use the areas painted in the source frames as masks, so markings follow each pose.
 static void details(int k,int[] src,int[] out,int w,String path){
 int h=src.length/w;
 boolean crest=path.matches("mob/nhen[01]\\.png");
 for(int i=0;i<src.length;i++){
 int x=i%w,y=i/w,a=src[i];
 if(a>>>24==0)continue;
 int r=a>>16&255,g=a>>8&255,b=a&255;
 if(k==DRAGON&&r>130&&g>=70&&g<190&&b<70){
 int v=(x+((y/5)%2)*4)%8,u=y%5;
 if(u==4-Math.abs(v-4)/2)out[i]=0xff9c3933;
 if(u==3-Math.abs(v-4)/2)out[i]=0xffffcc5c;
 }
 if(k==ICE&&r>92&&g>120&&b>=g&&y>h/3){
 if((x+y*2)%18<2)out[i]=0xff97efff;
 if((x+y*2)%18==2)out[i]=0xff5080a3;
 }
 if(crest&&g>r+8&&x<14&&y<43){
 int d=Math.abs(y-22)+x*2;
 if(d==17||d==18||d==24)out[i]=0xff55ffbc;
 if(d<10)out[i]=d<6?0xffe9fe9b:0xff158d81;
 }
 if(k==GOLD&&r>140&&g>55&&b<40&&(x+3*y)%15<2)out[i]=0xffffd763;
 if(k==GUARD&&r>110&&g<75&&y%6==1)out[i]=0xffffa347;
 if((k==BEAST||k==VENOM||k==DRAGON||k==GOLD||k==ICE)&&r>145&&g<48&&b<58){
 if(k==DRAGON&&y>h*.42)continue;
 if(k==BEAST&&a!=0xffa42430)continue;
 int eye=k==ICE?0x54fbff:k==VENOM?0xbaff65:0xff5c27;
 out[i]=0xff000000|eye;
 if(y>0&&src[i-w]!=a)out[i]=0xfffff9b5;
 if(y+1<h&&src[i+w]!=a)out[i]=0xffce2334;
 }
 if(k==BEAST&&g>65&&r>130&&r>g&&b<70&&i>=w&&i+w<src.length){
 if((x+y)%13==0)out[i]=0xff000000|blend(out[i],0xffe186,65);
 }
 }
 }
}
