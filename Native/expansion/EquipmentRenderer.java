package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Independent Equipment Visual Layer (v0.7 Dot 3.5B5).
 * Draws equipped Cloak & Legendary Aura BEHIND Hero HD and equipped Weapon IN FRONT,
 * preserving Hero.java, OriginalHeroArt.java, and Hero HD sprite sheets 100% untouched.
 */
public final class EquipmentRenderer {
    // Visual snapshot: [weaponVis, cloakVis, weaponEnh, legAura, showVisuals, badgeCount]
    private final int[] visState = new int[] { 0, 0, 0, 0, 1, 0 };
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint glowPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF dst = new RectF();

    public void syncFromNative() {
        NativeExpansion.nativeFillVisualState(visState);
    }

    public int getWeaponVisual() { return visState[0]; }
    public int getCloakVisual() { return visState[1]; }
    public int getWeaponEnhance() { return visState[2]; }
    public boolean hasLegendaryAura() { return visState[3] != 0; }
    public boolean isShowVisuals() { return visState[4] != 0; }
    public int getBadgeCount() { return visState[5]; }

    /** Draws Legendary / Blood Moon aura & equipped Cloak BEHIND Hero HD. */
    public void drawBehindHero(Canvas c, ItemIconAtlas atlas, float px, float py,
                               int facing, int heroAnimState, long nowMs) {
        if (visState[4] == 0 || atlas == null || atlas.equipSheet == null || atlas.equipSheet.isRecycled()) return;
        if (heroAnimState == NativeExpansion.HERO_DEATH) return;

        // 1. Legendary / Blood Moon 2-piece crimson aura ring
        if (visState[3] != 0) {
            Rect auraSrc = atlas.getEquipRect("vfx_legendary_aura");
            if (auraSrc != null) {
                float pulse = 36f + (float) Math.sin(nowMs * 0.007) * 3.5f;
                float rot = (nowMs * 0.05f) % 360f;
                c.save();
                c.translate(px, py - 19f);
                c.rotate(rot);
                bmpPaint.setAlpha(175);
                dst.set(-pulse * 0.5f, -pulse * 0.5f, pulse * 0.5f, pulse * 0.5f);
                c.drawBitmap(atlas.equipSheet, auraSrc, dst, bmpPaint);
                bmpPaint.setAlpha(255);
                c.restore();
            }
        }

        // 2. Equipped Cloak (1=Black, 2=Red Wind, 3=Blood Moon)
        int clk = visState[1];
        if (clk > 0) {
            String key = (clk == 3) ? "layer_clk_blood_moon"
                    : ((clk == 2) ? "layer_clk_red_wind" : "layer_clk_black");
            Rect src = atlas.getEquipRect(key);
            if (src != null) {
                boolean moving = (heroAnimState == NativeExpansion.HERO_RUN || heroAnimState == NativeExpansion.HERO_DASH);
                float sway = (float) Math.sin(nowMs * (moving ? 0.018 : 0.006)) * (moving ? 6.5f : 2.5f);
                float bobY = (heroAnimState == NativeExpansion.HERO_RUN) ? (float) Math.abs(Math.sin(nowMs * 0.02)) * 1.8f : 0f;
                c.save();
                c.translate(px, py - 18f - bobY);
                if (facing < 0) c.scale(-1f, 1f);
                c.rotate(moving ? -10f + sway : sway);
                dst.set(-28f, -13f, 6f, 17f);
                c.drawBitmap(atlas.equipSheet, src, dst, bmpPaint);
                c.restore();
            }
        }
    }

    /** Draws equipped Weapon overlay (Katana / Shadow Blade / Blood Moon Blade) + Enhance +5/+10 glint. */
    public void drawInFrontOfHero(Canvas c, ItemIconAtlas atlas, float px, float py,
                                  int facing, int heroAnimState, long nowMs) {
        if (visState[4] == 0 || atlas == null || atlas.equipSheet == null || atlas.equipSheet.isRecycled()) return;
        if (heroAnimState == NativeExpansion.HERO_DEATH) return;

        // OriginalHeroArt already draws a blade at the correct strike angle.
        if (heroAnimState == NativeExpansion.HERO_ATK1 || heroAnimState == NativeExpansion.HERO_ATK2
                || heroAnimState == NativeExpansion.HERO_ATK3 || heroAnimState == NativeExpansion.HERO_AIR_ATK) return;
        int wpn = visState[0]; // 0=katana, 1=shadow, 2=blood_moon
        String key = (wpn == 2) ? "layer_wpn_blood_moon"
                : ((wpn == 1) ? "layer_wpn_shadow" : "layer_wpn_katana");
        Rect src = atlas.getEquipRect(key);
        if (src == null) return;

        float angle = -12f;
        float offX = 8f;
        float offY = -18f;
        if (heroAnimState == NativeExpansion.HERO_ATK1) {
            angle = 36f; offX = 14f; offY = -17f;
        } else if (heroAnimState == NativeExpansion.HERO_ATK2) {
            angle = -42f; offX = 13f; offY = -20f;
        } else if (heroAnimState == NativeExpansion.HERO_ATK3 || heroAnimState == NativeExpansion.HERO_AIR_ATK) {
            angle = 54f; offX = 16f; offY = -16f;
        } else if (heroAnimState == NativeExpansion.HERO_RUN) {
            angle = -24f + (float) Math.sin(nowMs * 0.018) * 6f; offX = 7f; offY = -17f;
        } else if (heroAnimState == NativeExpansion.HERO_DASH) {
            angle = -35f; offX = 6f; offY = -17f;
        } else {
            angle = -10f + (float) Math.sin(nowMs * 0.005) * 3f;
        }

        c.save();
        c.translate(px, py);
        if (facing < 0) c.scale(-1f, 1f);
        c.translate(offX, offY);
        c.rotate(angle);

        // +5 / +10 Enhancement weapon glow
        int enh = visState[2];
        if (enh >= 5) {
            float pulse = 0.65f + 0.35f * (float) Math.sin(nowMs * 0.014);
            glowPaint.setStyle(Paint.Style.FILL);
            glowPaint.setColor(enh >= 10
                    ? (((int) (pulse * 120) << 24) | 0x00FF2A4B)
                    : (((int) (pulse * 85) << 24) | 0x00FDE047));
            c.drawCircle(9f, -9f, enh >= 10 ? 11.5f : 7.5f, glowPaint);
        }

        dst.set(-8f, -22f, 22f, 8f);
        c.drawBitmap(atlas.equipSheet, src, dst, bmpPaint);
        c.restore();
    }
}
