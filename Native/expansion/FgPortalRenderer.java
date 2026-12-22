package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import java.io.InputStream;

/**
 * HD Sprite Renderer for 4.0G Ounio Portal (4 seal states), Map 11 Torii Echo Pillar,
 * and 4-frame Dimensional Vortex World Transition.
 * Strictly renders real HD PNG sprites from assets/expansion/huyet_nguyet/sprites/fg/
 * with ZERO primitive Canvas shapes replacing art.
 */
public final class FgPortalRenderer {
    private static final String DIR = "expansion/huyet_nguyet/sprites/fg/";

    private Bitmap portalStatesSheet;   // 1024x256 (4 x 256x256): LOCKED, CLUE/RECOG, CRACKED, OPEN_PERMANENT
    private Bitmap toriiEchoPillar;     // 192x256
    private Bitmap sealCollapseVfx;     // 1024x256 (4 x 256x256)
    private Bitmap transitionVortex;    // 1024x256 (4 x 256x256)
    private boolean loaded = false;

    private final Paint spritePaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect src = new Rect();
    private final RectF dst = new RectF();

    private boolean transitionActive = false;
    private float transitionTimerSec = 0f;
    private static final float TRANSITION_DURATION_SEC = 1.2f;

    public void load(Context ctx) {
        if (loaded || ctx == null) return;
        portalStatesSheet = decode(ctx, DIR + "fg_ounio_portal_states_hd.png");
        toriiEchoPillar = decode(ctx, DIR + "fg_torii_echo_pillar_hd.png");
        sealCollapseVfx = decode(ctx, DIR + "fg_seal_collapse_vfx_hd.png");
        transitionVortex = decode(ctx, DIR + "fg_world_transition_vortex_hd.png");
        loaded = true;
    }

    public void release() {
        recycleSafe(portalStatesSheet); portalStatesSheet = null;
        recycleSafe(toriiEchoPillar);   toriiEchoPillar = null;
        recycleSafe(sealCollapseVfx);   sealCollapseVfx = null;
        recycleSafe(transitionVortex);  transitionVortex = null;
        loaded = false;
    }

    public void startWorldTransition() {
        transitionActive = true;
        transitionTimerSec = 0f;
    }

    public boolean isTransitionActive() {
        return transitionActive;
    }

    public void renderMap14OunioPortal(Canvas cv, float screenX, float groundY, int sealState, float animTimeSec) {
        if (portalStatesSheet == null) return;
        // Map PortalSealState (0..4) to 4 distinct frames (0..3)
        int frame = 0;
        if (sealState == 1 || sealState == 2) frame = 1;
        else if (sealState == 3) frame = 2;
        else if (sealState >= 4) frame = 3;

        src.set(frame * 256, 0, (frame + 1) * 256, 256);
        float drawW = 72f;
        float drawH = 72f;
        dst.set(screenX - drawW * 0.5f, groundY - drawH, screenX + drawW * 0.5f, groundY);
        cv.drawBitmap(portalStatesSheet, src, dst, spritePaint);

        // Subtle VFX overlay when CRACKED (miasma plume) or OPEN_PERMANENT (vortex pulse)
        if (sealState == 3 && sealCollapseVfx != null) {
            int vfxFrame = ((int) (animTimeSec * 4f)) % 2; // frames 0 & 1: crack burst & dark miasma
            src.set(vfxFrame * 256, 0, (vfxFrame + 1) * 256, 256);
            spritePaint.setAlpha(185);
            dst.set(screenX - 38f, groundY - 76f, screenX + 38f, groundY);
            cv.drawBitmap(sealCollapseVfx, src, dst, spritePaint);
            spritePaint.setAlpha(255);
        } else if (sealState >= 4 && transitionVortex != null) {
            int vFrame = ((int) (animTimeSec * 6f)) % 4;
            src.set(vFrame * 256, 0, (vFrame + 1) * 256, 256);
            spritePaint.setAlpha(160);
            dst.set(screenX - 24f, groundY - 52f, screenX + 24f, groundY - 4f);
            cv.drawBitmap(transitionVortex, src, dst, spritePaint);
            spritePaint.setAlpha(255);
        }
    }

    public void renderMap11ToriiEchoPillar(Canvas cv, float screenX, float groundY, float animTimeSec) {
        if (toriiEchoPillar == null) return;
        float bob = (float) Math.sin(animTimeSec * 2.4f) * 1.5f;
        src.set(0, 0, toriiEchoPillar.getWidth(), toriiEchoPillar.getHeight());
        float drawW = 46f;
        float drawH = 62f;
        dst.set(screenX - drawW * 0.5f, groundY - drawH + bob, screenX + drawW * 0.5f, groundY + bob);
        cv.drawBitmap(toriiEchoPillar, src, dst, spritePaint);
    }

    public void renderWorldTransitionOverlay(Canvas cv, float worldW, float worldH, float dtSec) {
        if (!transitionActive) return;
        transitionTimerSec += dtSec;
        if (transitionTimerSec >= TRANSITION_DURATION_SEC) {
            transitionActive = false;
            return;
        }
        float p = transitionTimerSec / TRANSITION_DURATION_SEC;
        int alpha = (int) (Math.sin(p * Math.PI) * 230f);
        cv.drawARGB(Math.max(0, Math.min(240, alpha)), 20, 6, 18);

        if (transitionVortex != null) {
            int frame = Math.min(3, (int) (p * 4f));
            src.set(frame * 256, 0, (frame + 1) * 256, 256);
            float sz = 110f + 50f * (float) Math.sin(p * Math.PI);
            dst.set(worldW * 0.5f - sz * 0.5f, worldH * 0.5f - sz * 0.5f,
                    worldW * 0.5f + sz * 0.5f, worldH * 0.5f + sz * 0.5f);
            cv.drawBitmap(transitionVortex, src, dst, spritePaint);
        }
    }

    private static Bitmap decode(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    private static void recycleSafe(Bitmap bm) {
        if (bm != null && !bm.isRecycled()) bm.recycle();
    }
}
