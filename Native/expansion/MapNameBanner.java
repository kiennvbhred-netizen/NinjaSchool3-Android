package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * Japanese calligraphy-style map title & subtitle banner (Dot 3.6UI).
 * Renders on the AI-painted crimson lacquer title_ribbon with antique bronze ink accents.
 */
public final class MapNameBanner {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF bannerR = new RectF();

    public MapNameBanner() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
    }

    // Keep the ribbon below the rage label, including its decorative tips.
    public static float topOffset(int worldW) {
        return worldW * 0.5f - 132f < 130f ? 10f : 0f;
    }

    public void render(Canvas canvas, int worldW, int bannerMs, String title, String subtitle) {
        if (bannerMs <= 0 || title == null || title.isEmpty()) return;
        float alpha = 1f;
        if (bannerMs < 450) alpha = bannerMs / 450f;
        else if (bannerMs > 2050) alpha = (2400 - bannerMs) / 350f;
        alpha = Math.max(0f, Math.min(1f, alpha));
        int aArt = (int) (alpha * 252);
        int aGold = (int) (alpha * 250);
        int aSub = (int) (alpha * 235);
        int aShadow = (int) (alpha * 210);

        float cx = worldW * 0.5f;
        float bw = 132f;
        float top = 38f + topOffset(worldW);
        boolean hasSub = (subtitle != null && !subtitle.isEmpty());
        float bot = top + (hasSub ? 40f : 29f);
        bannerR.set(cx - bw, top, cx + bw, bot);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawNineSlice(canvas, "title_ribbon", bannerR, aArt);
        } else {
            p.setStyle(Paint.Style.FILL);
            p.setColor(((int) (alpha * 212) << 24) | 0x00120916);
            canvas.drawRoundRect(bannerR, 9f, 9f, p);
        }

        p.setStyle(Paint.Style.FILL);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(11.4f);
        p.setColor((aShadow << 24) | 0x00120408);
        canvas.drawText(title, cx + 0.8f, top + 18.8f, p);
        p.setColor((aGold << 24) | 0x00FFF3D4);
        canvas.drawText(title, cx, top + 18.0f, p);

        if (hasSub) {
            p.setTextSize(7.5f);
            p.setColor((aShadow << 24) | 0x00120408);
            canvas.drawText(subtitle, cx + 0.5f, top + 31.2f, p);
            p.setColor((aSub << 24) | 0x00FDE2B8);
            canvas.drawText(subtitle, cx, top + 30.6f, p);
        }
    }
}
