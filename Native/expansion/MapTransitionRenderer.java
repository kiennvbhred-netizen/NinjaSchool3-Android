package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;

/**
 * Renders smooth 0.25s fade-out / fade-in veil during World Engine map transitions.
 */
public final class MapTransitionRenderer {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);

    public void render(Canvas canvas, int worldW, int worldH, int fadeAlphaPct) {
        if (fadeAlphaPct <= 0) return;
        int alpha = Math.min(255, Math.max(0, (fadeAlphaPct * 255) / 100));
        p.setColor((alpha << 24) | 0x0007040C);
        canvas.drawRect(0f, 0f, worldW, worldH, p);
    }
}
