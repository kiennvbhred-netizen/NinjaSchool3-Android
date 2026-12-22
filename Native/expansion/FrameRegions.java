package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import org.json.JSONArray;

// Optional atlas corrections in source pixels. Each piece is a 1-based cell,
// inclusive left, exclusive right and destination left relative to the anchor cell.
final class FrameRegions {
    static int[][] read(JSONArray rows, int count, int width) {
        if (rows == null || rows.length() != count) return null;
        int[][] parts = new int[count][];
        for (int i=0; i<count; i++) {
            JSONArray a = rows.optJSONArray(i);
            if (a == null || a.length()==0 || a.length()%4 != 0) continue;
            int[] v = new int[a.length()];
            for (int j=0; j<v.length; j++) v[j] = a.optInt(j,-1);
            for (int j=0; j<v.length; j+=4) {
                if (v[j]<1 || v[j]>count || v[j+1]<0 || v[j+2]>width ||
                    v[j+2]<=v[j+1] || v[j+3]<0 || v[j+3]+v[j+2]-v[j+1]>width) return null;
            }
            parts[i] = v;
        }
        return parts;
    }

    static void draw(Canvas canvas, AnimationRegistry.AnimClip clip, int frame,
                     Rect src, RectF dst, Paint paint) {
        int[] v = clip.regions == null ? null : clip.regions[frame];
        if (v == null) {
            canvas.drawBitmap(clip.sheet,src,dst,paint);
            return;
        }
        float left = dst.left, right = dst.right, scale = (right-left)/clip.frameWidth;
        for (int j=0; j<v.length; j+=4) {
            int cell = v[j]-1;
            int x = cell%clip.columns*clip.frameWidth, y = cell/clip.columns*clip.frameHeight;
            src.set(x+v[j+1],y,x+v[j+2],y+clip.frameHeight);
            dst.left = left+scale*v[j+3];
            dst.right = left+scale*(v[j+3]+src.width());
            canvas.drawBitmap(clip.sheet,src,dst,paint);
        }
        dst.left=left;
        dst.right=right;
    }
}
