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
import local.ns3.FgRuntimeBridge;

/**
 * Compact non-overlapping HUD Overlay for 4.0F/4.0G Link Quests & Portal Interact Prompt.
 * Verified clear of Joystick, Skill buttons, and HD/H.Nguyet buttons on both 16:9 (w=427) and 20:9 (w=533).
 */
public final class FgLinkHudOverlay {
    private static final String DIR = "expansion/huyet_nguyet/sprites/fg/";

    private Bitmap linkUiIcons; // 1024x256 (4 x 256x256)
    private Bitmap buaIcon;     // 256x256
    private boolean loaded = false;

    private final Paint spritePaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint bgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Rect src = new Rect();
    private final RectF dst = new RectF();
    private final RectF interactBtnRect = new RectF();
    private boolean interactVisible = false;

    public FgLinkHudOverlay() {
        textPaint.setTypeface(Typeface.DEFAULT_BOLD);
        textPaint.setColor(0xFFFFE6B5);
    }

    public void load(Context ctx) {
        if (loaded || ctx == null) return;
        linkUiIcons = decode(ctx, DIR + "fg_link_quest_ui_hd.png");
        buaIcon = decode(ctx, DIR + "fg_bua_thanh_tay_hd.png");
        loaded = true;
    }

    public void release() {
        recycleSafe(linkUiIcons); linkUiIcons = null;
        recycleSafe(buaIcon);     buaIcon = null;
        loaded = false;
    }

    public void render(Canvas cv, float worldW, int[] hud) {
        if (hud == null || hud.length < FgRuntimeBridge.HUD_LEN || hud[0] == 0) {
            interactVisible = false;
            return;
        }
        int sealState = hud[1];
        int anchor = hud[10];
        int hasTalisman = hud[12];
        int completedCount = hud[13];
        int recoveryBlocked = hud[14];

        if (recoveryBlocked != 0) {
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(8f);
            cv.drawText("Không thể khôi phục lưu", worldW * 0.5f, 45f, textPaint);
        }
        // BUG-PORTAL14-01 fallback fix: place interact button cleanly ABOVE original bottom HP/MP bar (y=164..188)
        if (anchor != FgRuntimeBridge.ANCHOR_NONE) {
            interactVisible = true;
            interactBtnRect.set(worldW * 0.5f - 50f, 164f, worldW * 0.5f + 50f, 188f);
            bgPaint.setColor(0xE87A1F24);
            cv.drawRoundRect(interactBtnRect, 8f, 8f, bgPaint);
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(9f);
            cv.drawText(anchorLabel(anchor), interactBtnRect.centerX(), interactBtnRect.centerY() + 3f, textPaint);
        } else {
            interactVisible = false;
        }
    }

    public boolean hitTestInteract(float lx, float ly) {
        return interactVisible && interactBtnRect.contains(lx, ly);
    }

    private static String anchorLabel(int anchor) {
        switch (anchor) {
            case FgRuntimeBridge.ANCHOR_TOYOTOMI_MAP11:   return "Gặp Cô Toyotomi";
            case FgRuntimeBridge.ANCHOR_TORII_ECHO_MAP11: return "Chạm Trụ Bùa";
            case FgRuntimeBridge.ANCHOR_RITUAL_MAP14:     return "Mở Phong Ấn";
            case FgRuntimeBridge.ANCHOR_PORTAL_14_TO_101: return "Qua Huyết Nguyệt";
            case FgRuntimeBridge.ANCHOR_PORTAL_101_TO_14: return "Về Ounio Map 14";
            default: return "Tương tác";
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
