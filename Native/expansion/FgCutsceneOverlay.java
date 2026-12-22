package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.io.InputStream;

/**
 * Cutscene Overlay for 4.0F Story Link cutscenes (CS_LINK_001, CS_LINK_003, CS_LINK_004, CS_LINK_005).
 * Uses real HD artwork (fg_post_mumutaro_bg_hd.png, fg_seal_collapse_vfx_hd.png, fg_bua_thanh_tay_hd.png)
 * and provides a guaranteed non-softlocking Skip button.
 */
public final class FgCutsceneOverlay {
    private static final String DIR = "expansion/huyet_nguyet/sprites/fg/";

    private Bitmap postMumutaroBg;
    private Bitmap sealCollapseVfx;
    private Bitmap buaThanhTay;
    private boolean loaded = false;

    private final Paint spritePaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint panelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Rect src = new Rect();
    private final RectF dst = new RectF();
    private final RectF skipBtnRect = new RectF();

    private float elapsedSec = 0f;
    private int lastCutsceneId = 0;

    public FgCutsceneOverlay() {
        textPaint.setTypeface(Typeface.DEFAULT_BOLD);
        textPaint.setColor(0xFFFFF1D6);
        panelPaint.setColor(0xD0140A12);
    }

    public void load(Context ctx) {
        if (loaded || ctx == null) return;
        postMumutaroBg = decode(ctx, DIR + "fg_post_mumutaro_bg_hd.png");
        sealCollapseVfx = decode(ctx, DIR + "fg_seal_collapse_vfx_hd.png");
        buaThanhTay = decode(ctx, DIR + "fg_bua_thanh_tay_hd.png");
        loaded = true;
    }

    public void release() {
        recycleSafe(postMumutaroBg);  postMumutaroBg = null;
        recycleSafe(sealCollapseVfx); sealCollapseVfx = null;
        recycleSafe(buaThanhTay);     buaThanhTay = null;
        loaded = false;
    }

    public void render(Canvas cv, float worldW, float worldH, int cutsceneId, float dtSec) {
        if (cutsceneId <= 0) {
            lastCutsceneId = 0;
            elapsedSec = 0f;
            return;
        }
        if (cutsceneId != lastCutsceneId) {
            lastCutsceneId = cutsceneId;
            elapsedSec = 0f;
        }
        elapsedSec += dtSec;

        // Camera shake during CS_LINK_004 (Phong An Sup Do)
        float shakeX = 0f;
        float shakeY = 0f;
        if (cutsceneId == 3 && elapsedSec < 4.5f) {
            shakeX = (float) Math.sin(elapsedSec * 42f) * 3.2f;
            shakeY = (float) Math.cos(elapsedSec * 37f) * 2.2f;
        }

        cv.save();
        cv.translate(shakeX, shakeY);
        if (postMumutaroBg != null) {
            src.set(0, 0, postMumutaroBg.getWidth(), postMumutaroBg.getHeight());
            dst.set(0f, 0f, worldW, worldH);
            cv.drawBitmap(postMumutaroBg, src, dst, spritePaint);
        } else {
            cv.drawARGB(220, 22, 8, 16);
        }

        // Overlay HD VFX / Talisman sprite depending on cutscene
        if (cutsceneId == 2 && buaThanhTay != null) {
            src.set(0, 0, buaThanhTay.getWidth(), buaThanhTay.getHeight());
            dst.set(worldW * 0.5f - 44f, worldH * 0.42f - 44f, worldW * 0.5f + 44f, worldH * 0.42f + 44f);
            cv.drawBitmap(buaThanhTay, src, dst, spritePaint);
        } else if ((cutsceneId == 3 || cutsceneId == 4) && sealCollapseVfx != null) {
            int frame = (cutsceneId == 3) ? (((int) (elapsedSec * 3f)) % 2) : (2 + (((int) (elapsedSec * 3f)) % 2));
            src.set(frame * 256, 0, (frame + 1) * 256, 256);
            dst.set(worldW * 0.5f - 64f, worldH * 0.40f - 64f, worldW * 0.5f + 64f, worldH * 0.40f + 64f);
            cv.drawBitmap(sealCollapseVfx, src, dst, spritePaint);
        }
        cv.restore();

        // Subtitle bar
        cv.drawRect(0f, worldH - 46f, worldW, worldH, panelPaint);
        textPaint.setTextAlign(Paint.Align.CENTER);
        textPaint.setTextSize(10f);
        cv.drawText(subtitleFor(cutsceneId), worldW * 0.5f, worldH - 20f, textPaint);

        // Skip button at top-right (non-overlapping)
        skipBtnRect.set(worldW - 68f, 10f, worldW - 10f, 32f);
        panelPaint.setColor(0xE06E1820);
        cv.drawRoundRect(skipBtnRect, 6f, 6f, panelPaint);
        panelPaint.setColor(0xD0140A12);
        textPaint.setTextSize(9.5f);
        cv.drawText("Bỏ qua >>", skipBtnRect.centerX(), skipBtnRect.centerY() + 3.5f, textPaint);
    }

    public boolean hitTestSkip(float lx, float ly) {
        return lastCutsceneId > 0 && skipBtnRect.contains(lx, ly);
    }

    private static String subtitleFor(int csId) {
        switch (csId) {
            case 1: return "Điềm báo Trăng Đỏ: Ánh nguyệt thực lóe lên từ phía Đông...";
            case 2: return "Ngọn Lửa Thanh Tẩy: Cô Toyotomi khắc ấn Bùa Thanh Tẩy (giữ nguyên Lông Phượng Hoàng).";
            case 3: return "Phong Ấn Sụp Đổ: Mặt đất rung chuyển, bầu trời hóa đỏ, tiếng sói tru vang từ vết nứt Ounio!";
            case 4: return "Cánh Cổng Bị Lãng Quên: Bùa Thanh Tẩy quét sạch hắc khí — Cổng Ounio mở vĩnh viễn!";
            default: return "";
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
