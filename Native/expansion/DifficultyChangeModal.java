package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0K In-Game Difficulty Change Confirmation Modal (Menu -> Cài đặt -> Độ khó).
 * Never placed on HUD. Enforces confirmation + safe-state checks via UnifiedDifficultyBridge.
 */
public final class DifficultyChangeModal {
    public interface Listener {
        void onRequestApplyDifficulty(int targetLevel, boolean confirmed);
        void onCloseModal();
    }

    private static final String[] LABELS = { "DỄ (EXP/Xu +20%)", "THƯỜNG (100%)", "KHÓ (EXP +10%, Xu +15%)" };
    private boolean visible = false;
    private int currentLevel = UnifiedDifficultyBridge.DIFF_NORMAL;
    private int pendingLevel = UnifiedDifficultyBridge.DIFF_NORMAL;
    private String statusMessageVi = "Ưu tiên đổi độ khó tại làng hoặc miếu thờ.";

    private final RectF panelRect = new RectF();
    private final RectF[] optionRects = { new RectF(), new RectF(), new RectF() };
    private final RectF confirmRect = new RectF();
    private final RectF cancelRect = new RectF();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint borderPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint notePaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public DifficultyChangeModal() {
        fillPaint.setStyle(Paint.Style.FILL);
        borderPaint.setStyle(Paint.Style.STROKE);
        textPaint.setTypeface(Typeface.DEFAULT_BOLD);
        textPaint.setTextAlign(Paint.Align.CENTER);
        textPaint.setColor(0xFFFFF1D0);
        textPaint.setTextSize(8.0f);

        notePaint.setTextAlign(Paint.Align.CENTER);
        notePaint.setColor(0xFFFDE68A);
        notePaint.setTextSize(6.2f);
    }

    public void show(int activeLevel, boolean inSafeZone) {
        this.currentLevel = activeLevel;
        this.pendingLevel = activeLevel;
        this.statusMessageVi = inSafeZone
            ? "Đang ở khu vực an toàn. Đổi độ khó không hồi HP/MP hay reset Boss/rương."
            : "Khuyến nghị đổi tại làng/miếu thờ. Không thể đổi khi giao tranh hoặc gặp Boss.";
        this.visible = true;
    }

    public void setStatusMessageVi(String msg) {
        this.statusMessageVi = msg != null ? msg : "";
    }

    public void hide() {
        visible = false;
    }

    public boolean isVisible() {
        return visible;
    }

    public void render(Canvas canvas, float vw, float vh) {
        if (!visible) return;
        fillPaint.setColor(0xCC07090F);
        canvas.drawRect(0f, 0f, vw, vh, fillPaint);

        float pw = Math.min(260f, vw - 40f);
        float ph = 156f;
        panelRect.set((vw - pw) * 0.5f, (vh - ph) * 0.5f, (vw + pw) * 0.5f, (vh + ph) * 0.5f);

        if (UiArtKit.shared().isReady()) UiArtKit.shared().drawWindow(canvas,panelRect); else {
            fillPaint.setColor(0xF0171A24);
            canvas.drawRect(panelRect, fillPaint);
            borderPaint.setStrokeWidth(1.5f);
            borderPaint.setColor(0xFFD9B26F);
            canvas.drawRect(panelRect, borderPaint);
        }

        textPaint.setTextSize(9.2f);
        canvas.drawText("ĐỔI ĐỘ KHÓ HÀNH TRÌNH", panelRect.centerX(), panelRect.top + 18f, textPaint);

        float optW = pw - 28f;
        float optH = 22f;
        for (int i = 0; i < 3; i++) {
            float top = panelRect.top + 28f + i * 26f;
            optionRects[i].set(panelRect.left + 14f, top, panelRect.left + 14f + optW, top + optH);
            boolean sel = (i == pendingLevel);
            fillPaint.setColor(sel ? 0xFF7F1D1D : 0xFF232836);
            if (UiArtKit.shared().isReady()) UiArtKit.shared().drawButton(canvas,sel?"btn_confirm":"btn_cancel",optionRects[i],false,false); else { canvas.drawRect(optionRects[i], fillPaint);
            borderPaint.setStrokeWidth(sel ? 1.8f : 1.0f);
            borderPaint.setColor(sel ? 0xFFFDE68A : 0x8894A3B8);
            canvas.drawRect(optionRects[i], borderPaint); }

            textPaint.setTextSize(7.4f);
            String suffix = (i == currentLevel) ? " • Đang dùng" : "";
            canvas.drawText(LABELS[i] + suffix, optionRects[i].centerX(), optionRects[i].centerY() + 2.8f, textPaint);
        }

        canvas.drawText(statusMessageVi, panelRect.centerX(), panelRect.bottom - 34f, notePaint);

        float bw = (pw - 36f) * 0.5f;
        confirmRect.set(panelRect.left + 14f, panelRect.bottom - 26f, panelRect.left + 14f + bw, panelRect.bottom - 6f);
        cancelRect.set(panelRect.right - 14f - bw, panelRect.bottom - 26f, panelRect.right - 14f, panelRect.bottom - 6f);

        fillPaint.setColor(0xFF991B1B);
        UiArtKit.shared().drawButton(canvas,"btn_confirm",confirmRect,false,false);
        fillPaint.setColor(0xFF334155);
        UiArtKit.shared().drawButton(canvas,"btn_cancel",cancelRect,false,false);

        textPaint.setTextSize(7.5f);
        canvas.drawText("Xác nhận đổi", confirmRect.centerX(), confirmRect.centerY() + 2.8f, textPaint);
        canvas.drawText("Hủy", cancelRect.centerX(), cancelRect.centerY() + 2.8f, textPaint);
    }

    public boolean handleTap(float lx, float ly, Listener listener) {
        if (!visible) return false;
        for (int i = 0; i < 3; i++) {
            if (optionRects[i].contains(lx, ly)) {
                pendingLevel = i;
                Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_SELECT);
                return true;
            }
        }
        if (confirmRect.contains(lx, ly)) {
            Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_CONFIRM);
            if (listener != null) {
                listener.onRequestApplyDifficulty(pendingLevel, true);
            }
            return true;
        }
        if (cancelRect.contains(lx, ly) || !panelRect.contains(lx, ly)) {
            Audio40K2Manager.cue(Audio40K2Bridge.EVT_UI_BACK);
            visible = false;
            if (listener != null) {
                listener.onCloseModal();
            }
            return true;
        }
        return true;
    }
}
