package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Renders the remastered 96x96 HD Ninja Hero with fixed foot anchor,
 * ~18-20% larger heroic scale, soft ground shadow, dash/run dust,
 * sword slash arcs at weaponAnchor, and motion afterimages.
 */
public final class CharacterRenderer {
    // 96x96 HD frame scaled to ~46x46 logical units (~18-20% larger than 34px Classic Hero)
    private static final float SCALE = 0.54f;

    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final Paint pxPaint = new Paint();

    private float dustTimer = 0f;
    private float afterimageTimer = 0f;

    public CharacterRenderer() {
        pxPaint.setFilterBitmap(false);
        pxPaint.setDither(false);
    }

    public void render(Canvas c, AnimationRegistry reg, SpriteAnimator anim, EffectPool fx,
                       int px, int py, int facing, int heroState, boolean invuln,
                       long nowMs, float dt, boolean inWater, int qualityLevel) {
        if (invuln && ((nowMs / 70L) % 2L == 0L)) return;
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null) return;

        // Soft ground shadow directly under feet
        fx.drawGroundShadow(c, px, py, 10.5f, 3.0f);

        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        float drawW = clip.frameWidth * SCALE;
        float drawH = clip.frameHeight * SCALE;
        float anchorOffX = clip.anchorX * SCALE;
        float anchorOffY = clip.anchorY * SCALE;

        // Running dust / water ripples / dash leaves
        if (heroState == NativeExpansion.HERO_RUN || heroState == NativeExpansion.HERO_DASH) {
            dustTimer -= dt;
            if (dustTimer <= 0f) {
                dustTimer = (heroState == NativeExpansion.HERO_DASH) ? 0.04f : 0.11f;
                int col = inWater ? 0xff67e8f9 : 0xff94a3b8;
                fx.spawnDust(px - facing * 6f, py - 2f, -facing * 24f, col, inWater ? 2.4f : 2.0f, true);
            }
            if (qualityLevel >= 2 || heroState == NativeExpansion.HERO_DASH) {
                afterimageTimer -= dt;
                if (afterimageTimer <= 0f) {
                    afterimageTimer = 0.055f;
                    fx.spawnAfterimage(clip.sheet, f, clip.frameWidth, clip.frameHeight,
                            px - anchorOffX, py - anchorOffY, drawW, drawH, facing < 0);
                }
            }
        }

        // Sword slash arc VFX synchronized to clip.effectFrame at weaponAnchor
        if (anim.consumeEffectFrame() &&
            (heroState == NativeExpansion.HERO_ATK1 || heroState == NativeExpansion.HERO_ATK2 ||
             heroState == NativeExpansion.HERO_ATK3 || heroState == NativeExpansion.HERO_AIR_ATK)) {
            float wx = px + (facing >= 0 ? 1 : -1) * ((clip.weaponAnchorX - clip.anchorX) * SCALE + 10f);
            float wy = py - (clip.anchorY - clip.weaponAnchorY) * SCALE;
            fx.spawnSpriteFx(reg.fxSlashArc, 6, 64, 64, wx, wy, 0.56f, facing < 0, 0.22f);
        }

        srcR.set(f * clip.frameWidth, 0, (f + 1) * clip.frameWidth, clip.frameHeight);
        c.save();
        c.translate(px, py);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-anchorOffX, -anchorOffY, drawW - anchorOffX, drawH - anchorOffY);
        c.drawBitmap(clip.sheet, srcR, dstR, pxPaint);
        c.restore();
    }
}
