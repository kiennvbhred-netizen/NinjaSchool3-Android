package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;

/**
 * Zero-allocation floating combat damage & status popup renderer (v0.7 Dot 3.5B4A):
 * - 0 White (Normal), 1 Gold Outlined (Crit), 2 Red (Player Taken),
 *   3 Green (Heal/Lifesteal), 4 Blue (MP Restore), 5 Violet (Skill),
 *   6 Cyan (Perfect Dodge), 7 Orange (Burn), 8 Purple (Poison).
 * - Anti-overlap fanning when multiple hits land simultaneously so numbers stay crisp
 *   and never obscure Hero or HP bars.
 */
public final class DamagePopup {
    public static final int POPUP_NORMAL        = 0;
    public static final int POPUP_CRIT          = 1;
    public static final int POPUP_PLAYER_TAKEN  = 2;
    public static final int POPUP_HEAL          = 3;
    public static final int POPUP_MP_RESTORE    = 4;
    public static final int POPUP_SKILL         = 5;
    public static final int POPUP_PERFECT_DODGE = 6;
    public static final int POPUP_BURN          = 7;
    public static final int POPUP_POISON        = 8;

    private static final int MAX_TRACK = 16;
    private final float[] recentX = new float[MAX_TRACK];
    private final float[] recentY = new float[MAX_TRACK];
    private int recentCount = 0;

    public void beginFrame() {
        recentCount = 0;
    }

    public void draw(Canvas c, Paint p, int x, int y, int value, int kind) {
        String text;
        int color;
        int outlineCol = 0xE6080A14;
        float size = 9.0f;
        boolean boldOutline = false;

        switch (kind) {
            case POPUP_CRIT:
                text = value + "!";
                color = 0xFFFFE047;
                outlineCol = 0xF0581C0C;
                size = 12.2f;
                boldOutline = true;
                break;
            case POPUP_PLAYER_TAKEN:
                text = "-" + value;
                color = 0xFFFF4D5E;
                size = 9.8f;
                break;
            case POPUP_HEAL:
                text = "+" + value;
                color = 0xFF4ADE80;
                size = 9.2f;
                break;
            case POPUP_MP_RESTORE:
                text = value > 0 ? ("+" + value + " MP") : "NÉ";
                color = 0xFF60A5FA;
                size = 8.6f;
                break;
            case POPUP_SKILL:
                text = String.valueOf(value);
                color = 0xFFC4B5FD;
                size = 10.4f;
                boldOutline = true;
                break;
            case POPUP_PERFECT_DODGE:
                text = "NÉ HOÀN HẢO!";
                color = 0xFF7CE8FF;
                outlineCol = 0xEE0C2A42;
                size = 10.2f;
                boldOutline = true;
                break;
            case POPUP_BURN:
                text = String.valueOf(value);
                color = 0xFFFB923C;
                outlineCol = 0xE6431407;
                size = 8.8f;
                break;
            case POPUP_POISON:
                text = String.valueOf(value);
                color = 0xFFA855F7;
                outlineCol = 0xE62E1065;
                size = 8.8f;
                break;
            default:
                text = String.valueOf(value);
                color = 0xFFFFFFFF;
                size = 8.8f;
                break;
        }

        // Smart anti-overlap spread for simultaneous multi-hit popups
        float dx = x;
        float dy = y;
        int collisions = 0;
        for (int i = 0; i < recentCount; i++) {
            if (Math.abs(recentX[i] - dx) < 18f && Math.abs(recentY[i] - dy) < 11f) {
                collisions++;
            }
        }
        if (collisions > 0) {
            dx += ((collisions % 2 == 1) ? 1f : -1f) * (9f + (collisions / 2) * 7f);
            dy -= collisions * 8.5f;
        }
        if (dy < 36f) dy = 36f; // Keep clear of top Boss HP bar

        if (recentCount < MAX_TRACK) {
            recentX[recentCount] = dx;
            recentY[recentCount] = dy;
            recentCount++;
        }

        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(size);
        p.setColor(outlineCol);
        if (boldOutline) {
            c.drawText(text, dx - 0.9f, dy, p);
            c.drawText(text, dx + 0.9f, dy, p);
            c.drawText(text, dx, dy - 0.9f, p);
            c.drawText(text, dx, dy + 0.9f, p);
        } else {
            c.drawText(text, dx + 0.9f, dy + 0.9f, p);
        }
        p.setColor(color);
        c.drawText(text, dx, dy, p);
    }
}
