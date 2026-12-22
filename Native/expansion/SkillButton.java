package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Japanese Dark Fantasy forged combat / skill medallion button (Dot 3.6UI).
 * Uses AI-generated forged combat frames (combat_btn_norm / combat_btn_active)
 * paired with 128x128 HD AI skill icons, radial cooldown sweep, seconds readout,
 * low-MP / Rage lock indicator, and tactile press feedback (zero per-frame alloc).
 */
public final class SkillButton {
    public final int inputBit;
    public final String keyBadge;
    public final float maxCdSec;
    public final boolean requiresFullRage;

    public float cx, cy, radius;
    public Bitmap icon;
    public int pointerId = -1;
    public boolean pressed = false;

    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final RectF frameR = new RectF();
    private final RectF arcR = new RectF();
    private final RectF badgeR = new RectF();

    public SkillButton(int inputBit, String keyBadge, float maxCdSec, boolean requiresFullRage) {
        this.inputBit = inputBit;
        this.keyBadge = keyBadge;
        this.maxCdSec = maxCdSec;
        this.requiresFullRage = requiresFullRage;
    }

    public void setBounds(float cx, float cy, float radius) {
        this.cx = cx;
        this.cy = cy;
        this.radius = radius;
    }

    public boolean hitTest(float x, float y) {
        float dx = x - cx;
        float dy = y - cy;
        float r = radius + 4f;
        return dx * dx + dy * dy <= r * r;
    }

    public void draw(Canvas c, Paint p, Paint pxPaint, int cdMs, int mpCost, int curMp, int curRage, long nowMs) {
        boolean onCd = cdMs > 0;
        boolean lowMp = mpCost > 0 && curMp < mpCost;
        boolean rageLocked = requiresFullRage && curRage < 100;
        boolean rageReady = requiresFullRage && curRage >= 100 && !onCd && !lowMp;
        float scale = pressed ? 0.91f : 1.0f;
        float r = radius * scale;
        UiArtKit kit = UiArtKit.shared();

        // Pulsing crimson-gold aura when Ultimate (Huyet Nguyet Tram) has 100% Rage
        if (rageReady) {
            float pulse = 0.55f + 0.45f * (float) Math.sin(nowMs * 0.008);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(2.2f);
            p.setColor(((int) (130 + 120 * pulse) << 24) | 0x00FF3B62);
            c.drawCircle(cx, cy, r + 2.8f, p);
            p.setStyle(Paint.Style.FILL);
        }

        // AI-generated forged combat medallion frame
        float fr = r * 1.16f;
        frameR.set(cx - fr, cy - fr, cx + fr, cy + fr);
        if (kit.isReady()) {
            String frameKey = (pressed || rageReady) ? "combat_btn_active" : "combat_btn_norm";
            if (lowMp || rageLocked) {
                kit.drawRegionDimmed(c, frameKey, frameR);
            } else {
                kit.drawRegion(c, frameKey, frameR, 248);
            }
        } else {
            p.setStyle(Paint.Style.FILL);
            p.setColor(pressed ? 0xD8501A28 : 0xB8121422);
            c.drawCircle(cx, cy, r, p);
        }

        // 128x128 HD AI skill icon nestled cleanly inside the forged rim
        if (icon != null && !icon.isRecycled()) {
            float ir = r * 0.80f;
            srcR.set(0, 0, icon.getWidth(), icon.getHeight());
            dstR.set(cx - ir, cy - ir, cx + ir, cy + ir);
            pxPaint.setAlpha((lowMp || rageLocked) ? 110 : 245);
            c.drawBitmap(icon, srcR, dstR, pxPaint);
            pxPaint.setAlpha(255);
        }

        // Cooldown radial sweep + crisp seconds readout
        if (onCd && maxCdSec > 0f) {
            float ratio = Math.min(1f, (cdMs / 1000f) / maxCdSec);
            float sweepR = r * 0.86f;
            arcR.set(cx - sweepR, cy - sweepR, cx + sweepR, cy + sweepR);
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xC209060E);
            c.drawArc(arcR, -90f, 360f * ratio, true, p);

            String secText = (cdMs >= 1000)
                    ? String.valueOf((cdMs + 999) / 1000)
                    : ("." + Math.max(1, cdMs / 100));
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(r * 0.62f);
            p.setColor(0xE0000000);
            c.drawText(secText, cx + 0.7f, cy + r * 0.22f + 0.7f, p);
            p.setColor(0xFFFDF5E6);
            c.drawText(secText, cx, cy + r * 0.22f, p);
        } else if (lowMp || rageLocked) {
            p.setStyle(Paint.Style.FILL);
            p.setColor(0x5808060E);
            c.drawCircle(cx, cy, r * 0.84f, p);
            if (kit.isReady()) {
                kit.drawIconFit(c, "ico_locked", cx + r * 0.56f, cy + r * 0.56f, r * 0.58f, 225);
            }
        } else if (rageReady && kit.isReady()) {
            kit.drawIconFit(c, "ico_starburst", cx - r * 0.65f, cy - r * 0.65f, r * 0.65f, 235);
        }

        // Key badge (1, 3, 7, 9) mounted on a forged bronze seal
        if (keyBadge != null && !keyBadge.isEmpty()) {
            float bx = cx + r * 0.70f;
            float by = cy - r * 0.70f;
            if (kit.isReady()) {
                badgeR.set(bx - 6.2f, by - 6.2f, bx + 6.2f, by + 6.2f);
                kit.drawRegion(c, "btn_round_frame", badgeR, 245);
            } else {
                p.setStyle(Paint.Style.FILL);
                p.setColor(0xD80A0C16);
                c.drawCircle(bx, by, 5.2f, p);
            }
            p.setColor(rageReady ? 0xFFFFE699 : 0xFFF5E6C8);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.6f);
            c.drawText(keyBadge, bx, by + 2.3f, p);
        }
    }
}
