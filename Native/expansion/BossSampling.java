package local.ns3.expansion;

import android.graphics.Bitmap;

/** One pass per decoded K3 sheet, before caching. Samples cannot cross a frame boundary. */
final class BossSampling {
    private BossSampling() {}

    static void prepare(Bitmap sheet, int w, int h, boolean wolf) {
        if (w < 10 || h < 10 || sheet.getWidth() % w != 0 || sheet.getHeight() % h != 0) return;
        int[] src = new int[w*h];
        int[] row = new int[w];
        for (int y = 0; y < sheet.getHeight(); y += h) {
            for (int x = 0; x < sheet.getWidth(); x += w) {
                sheet.getPixels(src,0,w,x,y,w,h);
                filter(src,row,w,h,wolf);
                sheet.setPixels(src,0,w,x,y,w,h);
            }
        }
    }

    static void filter(int[] p, int[] row, int w, int h, boolean wolf) {
        // Previous row is retained for the symmetric wolf filter. Guardian uses only
        // alpha from adjacent rows, which remains unchanged throughout this pass.
        for (int y=0, i=0; y<h; ++y) {
            int left=0;
            for (int x=0; x<w; ++x,++i) {
                int c=p[i], a=c>>>24;
                if (wolf) {
                    int top=row[x];
                    row[x]=c;
                    if (a>=240 && x>0 && y>0 && x+1<w && y+1<h) {
                        int right=p[i+1], down=p[i+w];
                        if (((top & left & right & down)>>>24)>=240) {
                            // 3/4 centre + 1/16 at each axis neighbour, in separate RGB lanes.
                            final int rb=0xff00ff, g=0xff00;
                            int u=(c&rb)*12+(left&rb)+(right&rb)+(top&rb)+(down&rb)+0x80008;
                            int v=(c&g)*12+(left&g)+(right&g)+(top&g)+(down&g)+0x800;
                            p[i]=(c&0xff000000)|((u>>>4)&rb)|((v>>>4)&g);
                        }
                    }
                    left=c;
                } else if (a!=0) {
                    int r=(c>>>16)&255, g=(c>>>8)&255, b=c&255;
                    int lo=Math.min(r,Math.min(g,b)), hi=Math.max(r,Math.max(g,b));
                    // Avoid red fire, gold armour and dark contours.
                    if (lo<104 || hi-lo>62) continue;
                    int d=1;
                    for (;d<=4;d++) {
                        if(x<d || x+d>=w || y<d || y+d>=h) break;
                        int dy=d*w;
                        if ((p[i-d]>>>24)<48 || (p[i+d]>>>24)<48 ||
                            (p[i-dy]>>>24)<48 || (p[i+dy]>>>24)<48) break;
                        int k=(d*3+2)/4, j=k*w;
                        if ((p[i-j-k]>>>24)<48 || (p[i-j+k]>>>24)<48 ||
                            (p[i+j-k]>>>24)<48 || (p[i+j+k]>>>24)<48) break;
                    }
                    if (d>4) continue;
                    // Subtract only the neutral matte, fading inward to keep metal highlights.
                    int strength=(d==1?224:d==2?196:d==3?126:56);
                    if (hi-lo>44) strength=strength*(62-hi+lo)/18;
                    int remove=((lo-96)*strength)>>8;
                    p[i]=c-remove*0x010101;
                }
            }
        }
    }
}
