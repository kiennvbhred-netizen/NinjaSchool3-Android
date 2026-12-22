package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;

/**
 * 4.0I Unified Quest Journal & Dialogue/Cutscene Renderer (Java 8 Android Canvas, logical 240p).
 * - Journal unifies Original + 6 LINK + 93 HD quests in 4 groups: Chính tuyến, Phụ, Ẩn, Liên kết.
 * - Strictly hides undiscovered hidden quests (group == QUEST_HIDDEN && !discovered).
 * - Never exposes raw JSON quest keys or internal IDs to players.
 * - Dialogue/Cutscene renders portrait frame, long-name-safe nameplate, Vietnamese breakText wrapping,
 *   Continue / Skip / Back buttons, and a non-overlapping top cutscene progress bar.
 */
public final class UnifiedUiQuestDialogueOverlay {
    public interface Listener {
        void onToggleTrackQuest(String questId);
        void onDialogueContinue();
        void onDialogueSkip();
        void onDialogueBack();
    }

    private static final String[] GROUP_LABELS = {
        "Chính tuyến", "Phụ", "Ẩn", "Liên kết"
    };

    private boolean journalVisible = false;
    private int activeGroup = UnifiedUiAdapter.QUEST_MAIN;
    private int selectedIndex = 0;

    private final List<UnifiedUiAdapter.QuestEntry> filtered = new ArrayList<UnifiedUiAdapter.QuestEntry>();

    // Journal rects
    private final RectF panelRect = new RectF();
    private final RectF ribbonRect = new RectF();
    private final RectF closeRect = new RectF();
    private final RectF[] groupTabRects = new RectF[4];
    private final RectF listArea = new RectF();
    private final RectF detailArea = new RectF();
    private final RectF[] rowRects = new RectF[6];
    private final RectF trackBtnRect = new RectF();

    // Dialogue & Cutscene rects
    private final RectF cutsceneBarRect = new RectF();
    private final RectF dlgBoxRect = new RectF();
    private final RectF dlgPortraitRect = new RectF();
    private final RectF dlgNameplateRect = new RectF();
    private final RectF dlgContinueRect = new RectF();
    private final RectF dlgSkipRect = new RectF();
    private final RectF dlgBackRect = new RectF();

    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bodyPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint subPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiQuestDialogueOverlay() {
        for (int i = 0; i < 4; i++) groupTabRects[i] = new RectF();
        for (int i = 0; i < 6; i++) rowRects[i] = new RectF();

        fillPaint.setStyle(Paint.Style.FILL);
        titlePaint.setTypeface(Typeface.DEFAULT_BOLD);
        titlePaint.setTextAlign(Paint.Align.CENTER);
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        bodyPaint.setTypeface(Typeface.DEFAULT_BOLD);
        bodyPaint.setTextAlign(Paint.Align.LEFT);
        bodyPaint.setColor(0xFFF4EAD5);
        bodyPaint.setTextSize(7.4f);

        subPaint.setTypeface(Typeface.DEFAULT);
        subPaint.setTextAlign(Paint.Align.LEFT);
        subPaint.setColor(0xFFC8BCA4);
        subPaint.setTextSize(6.8f);
    }

    public boolean isJournalVisible() { return journalVisible; }
    public void openJournal() { this.journalVisible = true; this.selectedIndex = 0; }
    public void closeJournal() { this.journalVisible = false; }

    public void layoutJournal(int vw, int vh) {
        float pw = Math.min(368f, vw - 22f);
        float ph = Math.min(208f, vh - 18f);
        float px = (vw - pw) * 0.5f;
        float py = (vh - ph) * 0.5f;
        panelRect.set(px, py, px + pw, py + ph);
        ribbonRect.set(px + pw * 0.25f, py - 5f, px + pw * 0.75f, py + 15f);
        closeRect.set(px + pw - 24f, py + 4f, px + pw - 4f, py + 24f);

        float tabY = py + 20f;
        float tabW = (pw - 24f - 12f) / 4f;
        for (int i = 0; i < 4; i++) {
            float tx = px + 12f + i * (tabW + 4f);
            groupTabRects[i].set(tx, tabY, tx + tabW, tabY + 16f);
        }

        float top = tabY + 21f;
        float bot = py + ph - 12f;
        listArea.set(px + 12f, top, px + 12f + pw * 0.48f, bot);
        detailArea.set(listArea.right + 8f, top, px + pw - 12f, bot);

        float rowH = (listArea.height() - 12f) / 6f;
        for (int i = 0; i < 6; i++) {
            float ry = listArea.top + 6f + i * rowH;
            rowRects[i].set(listArea.left + 6f, ry, listArea.right - 6f, ry + rowH - 3f);
        }
        trackBtnRect.set(detailArea.left + 12f, detailArea.bottom - 26f, detailArea.right - 12f, detailArea.bottom - 8f);
    }

    public void layoutDialogue(int vw, int vh) {
        float barW = Math.min(180f, vw * 0.42f);
        cutsceneBarRect.set((vw - barW) * 0.5f, 8f, (vw + barW) * 0.5f, 19f);

        float boxW = Math.min(390f, vw - 24f);
        float boxH = 74f;
        float bx = (vw - boxW) * 0.5f;
        float by = vh - boxH - 8f;
        dlgBoxRect.set(bx, by, bx + boxW, by + boxH);
        dlgPortraitRect.set(bx + 8f, by + 8f, bx + 60f, by + boxH - 8f);
        dlgNameplateRect.set(dlgPortraitRect.right + 8f, by - 9f, dlgPortraitRect.right + 156f, by + 11f);

        float btnW = 54f;
        float btnH = 16f;
        float btnY = by + boxH - btnH - 6f;
        dlgContinueRect.set(bx + boxW - btnW - 8f, btnY, bx + boxW - 8f, btnY + btnH);
        dlgSkipRect.set(dlgContinueRect.left - btnW - 6f, btnY, dlgContinueRect.left - 6f, btnY + btnH);
        dlgBackRect.set(dlgSkipRect.left - btnW - 6f, btnY, dlgSkipRect.left - 6f, btnY + btnH);
    }

    private void rebuildFilteredQuests(UnifiedUiAdapter adapter) {
        filtered.clear();
        for (int i = 0; i < adapter.quests.size(); i++) {
            UnifiedUiAdapter.QuestEntry q = adapter.quests.get(i);
            // Strictly hide undiscovered hidden quests
            if (q.group == UnifiedUiAdapter.QUEST_HIDDEN && !q.discovered) continue;
            if (q.group == activeGroup) filtered.add(q);
        }
        if (selectedIndex >= filtered.size()) selectedIndex = Math.max(0, filtered.size() - 1);
    }

    public void drawJournal(Canvas c, UnifiedUiAdapter adapter, int vw, int vh) {
        if (!journalVisible || c == null || adapter == null) return;
        layoutJournal(vw, vh);
        rebuildFilteredQuests(adapter);

        fillPaint.setColor(0xB8090B14);
        c.drawRect(0f, 0f, vw, vh, fillPaint);

        UiArtKit kit = UiArtKit.shared();
        if (kit.isReady()) {
            kit.drawWindow(c, panelRect);
            kit.drawTitleRibbon(c, ribbonRect);
            kit.drawIconFit(c, "ico_close", closeRect.centerX(), closeRect.centerY(), 16f, 255);
            for (int i = 0; i < 4; i++) kit.drawTab(c, groupTabRects[i], i == activeGroup);
            kit.drawWindow(c, listArea);
            kit.drawWindow(c, detailArea);
        }
        c.drawText("SỔ NHIỆM VỤ", ribbonRect.centerX(), ribbonRect.centerY() + 3.2f, titlePaint);

        for (int i = 0; i < 4; i++) {
            titlePaint.setTextSize(6.8f);
            titlePaint.setColor(i == activeGroup ? 0xFFFFF4D6 : 0xFFB8AE9C);
            c.drawText(GROUP_LABELS[i], groupTabRects[i].centerX(), groupTabRects[i].centerY() + 2.4f, titlePaint);
        }
        titlePaint.setColor(0xFFFFF1D0);
        titlePaint.setTextSize(9.5f);

        for (int i = 0; i < 6 && i < filtered.size(); i++) {
            UnifiedUiAdapter.QuestEntry q = filtered.get(i);
            RectF rr = rowRects[i];
            if (kit.isReady()) {
                kit.drawButton(c, i == selectedIndex ? "btn_confirm" : "btn_cancel", rr, i == selectedIndex, false);
                String qIcon = q.completed ? "ico_q_done" : (q.tracked ? "ico_q_ready" : "ico_q_avail");
                kit.drawIconFit(c, qIcon, rr.left + 10f, rr.centerY(), 10f, 255);
            }
            bodyPaint.setColor(q.completed ? 0xFF9DE8A8 : 0xFFF5EBD6);
            bodyPaint.setTextSize(7.0f);
            UnifiedUiArt.drawWrappedVi(c, q.titleVi, rr.left + 18f, rr.centerY() + 2.4f, rr.width() - 22f, 9f, 1, bodyPaint);
        }
        if (filtered.isEmpty()) {
            subPaint.setColor(0xFFA89F8E);
            c.drawText("Chưa có nhiệm vụ trong mục này.", listArea.left + 10f, listArea.top + 20f, subPaint);
        }

        UnifiedUiAdapter.QuestEntry sel = (selectedIndex >= 0 && selectedIndex < filtered.size())
                ? filtered.get(selectedIndex) : null;
        if (sel != null) {
            float dx = detailArea.left + 10f;
            float dy = detailArea.top + 15f;
            bodyPaint.setColor(0xFFFFEAB5);
            bodyPaint.setTextSize(7.8f);
            float nextY = UnifiedUiArt.drawWrappedVi(c, sel.titleVi, dx, dy, detailArea.width() - 20f, 10.5f, 2, bodyPaint);
            subPaint.setColor(0xFFF2E7D2);
            nextY = UnifiedUiArt.drawWrappedVi(c, "Mục tiêu: " + sel.objectiveVi, dx, nextY + 4f,
                    detailArea.width() - 20f, 10f, 4, subPaint);
            if (sel.hintVi != null && !sel.hintVi.isEmpty()) {
                subPaint.setColor(0xFFB8B0A0);
                UnifiedUiArt.drawWrappedVi(c, "Gợi ý: " + sel.hintVi, dx, nextY + 4f,
                        detailArea.width() - 20f, 9.5f, 3, subPaint);
            }
            if (!sel.completed) {
                if (kit.isReady()) kit.drawButton(c, sel.tracked ? "btn_reward" : "btn_confirm", trackBtnRect, false, false);
                titlePaint.setTextSize(7.4f);
                c.drawText(sel.tracked ? "Đang theo dõi" : "Theo dõi mục tiêu",
                        trackBtnRect.centerX(), trackBtnRect.centerY() + 2.5f, titlePaint);
                titlePaint.setTextSize(9.5f);
            }
        }
    }

    public void drawDialogue(Canvas c, UnifiedUiAdapter adapter, int vw, int vh) {
        if (c == null || adapter == null || !adapter.dialogue.active) return;
        layoutDialogue(vw, vh);
        UnifiedUiAdapter.DialogueSnapshot dlg = adapter.dialogue;
        UiArtKit kit = UiArtKit.shared();

        // Non-overlapping top cutscene progress bar
        if (dlg.cutsceneMode && dlg.stepTotal > 1) {
            if (kit.isReady()) kit.drawNameplate(c, cutsceneBarRect);
            float ratio = Math.min(1f, (float) (dlg.stepIndex + 1) / (float) dlg.stepTotal);
            fillPaint.setColor(0xFFD6A44A);
            c.drawRect(cutsceneBarRect.left + 6f, cutsceneBarRect.bottom - 3.5f,
                    cutsceneBarRect.left + 6f + (cutsceneBarRect.width() - 12f) * ratio,
                    cutsceneBarRect.bottom - 1.5f, fillPaint);
            titlePaint.setTextSize(6.6f);
            c.drawText("Phân cảnh " + (dlg.stepIndex + 1) + "/" + dlg.stepTotal,
                    cutsceneBarRect.centerX(), cutsceneBarRect.centerY() + 1.5f, titlePaint);
            titlePaint.setTextSize(9.5f);
        }

        if (kit.isReady()) {
            kit.drawWindow(c, dlgBoxRect);
            kit.drawPortraitFrame(c, dlgPortraitRect);
            kit.drawNameplate(c, dlgNameplateRect);
            if (dlg.portraitKey != null && !dlg.portraitKey.isEmpty()) {
                kit.drawIconFit(c, dlg.portraitKey, dlgPortraitRect.centerX(), dlgPortraitRect.centerY(), 38f, 255);
            }
            kit.drawButton(c, "btn_confirm", dlgContinueRect, false, false);
            if (dlg.canSkip) kit.drawButton(c, "btn_cancel", dlgSkipRect, false, false);
            if (dlg.canGoBack) kit.drawButton(c, "btn_cancel", dlgBackRect, false, false);
        }

        // Long-name-safe Vietnamese speaker nameplate
        bodyPaint.setColor(0xFFFFEAB5);
        bodyPaint.setTextSize(7.4f);
        UnifiedUiArt.drawWrappedVi(c, dlg.speakerNameVi, dlgNameplateRect.left + 8f,
                dlgNameplateRect.centerY() + 2.5f, dlgNameplateRect.width() - 16f, 9f, 1, bodyPaint);

        // Wrapped dialogue body
        subPaint.setColor(0xFFF6EEDC);
        subPaint.setTextSize(7.3f);
        UnifiedUiArt.drawWrappedVi(c, dlg.bodyTextVi, dlgPortraitRect.right + 10f, dlgBoxRect.top + 22f,
                dlgBoxRect.right - dlgPortraitRect.right - 20f, 10.8f, 3, subPaint);
        subPaint.setTextSize(6.8f);

        titlePaint.setTextSize(6.8f);
        c.drawText("Tiếp tục", dlgContinueRect.centerX(), dlgContinueRect.centerY() + 2.3f, titlePaint);
        if (dlg.canSkip) {
            c.drawText("Bỏ qua", dlgSkipRect.centerX(), dlgSkipRect.centerY() + 2.3f, titlePaint);
        }
        if (dlg.canGoBack) {
            c.drawText("Quay lại", dlgBackRect.centerX(), dlgBackRect.centerY() + 2.3f, titlePaint);
        }
        titlePaint.setTextSize(9.5f);
    }

    public boolean handleJournalTouchUp(float x, float y, UnifiedUiAdapter adapter, Listener listener) {
        if (!journalVisible || adapter == null) return false;
        rebuildFilteredQuests(adapter);
        if (closeRect.contains(x, y) || !panelRect.contains(x, y)) {
            closeJournal();
            return true;
        }
        for (int i = 0; i < 4; i++) {
            if (groupTabRects[i].contains(x, y)) {
                activeGroup = i;
                selectedIndex = 0;
                return false;
            }
        }
        for (int i = 0; i < 6 && i < filtered.size(); i++) {
            if (rowRects[i].contains(x, y)) {
                selectedIndex = i;
                return false;
            }
        }
        if (selectedIndex >= 0 && selectedIndex < filtered.size() && trackBtnRect.contains(x, y)) {
            UnifiedUiAdapter.QuestEntry q = filtered.get(selectedIndex);
            if (!q.completed && listener != null) listener.onToggleTrackQuest(q.questId);
        }
        return false;
    }

    public boolean handleDialogueTouchUp(float x, float y, UnifiedUiAdapter adapter, Listener listener) {
        if (adapter == null || !adapter.dialogue.active) return false;
        UnifiedUiAdapter.DialogueSnapshot dlg = adapter.dialogue;
        if (dlgContinueRect.contains(x, y)) {
            if (listener != null) listener.onDialogueContinue();
            return true;
        }
        if (dlg.canSkip && dlgSkipRect.contains(x, y)) {
            if (listener != null) listener.onDialogueSkip();
            return true;
        }
        if (dlg.canGoBack && dlgBackRect.contains(x, y)) {
            if (listener != null) listener.onDialogueBack();
            return true;
        }
        // Clicking inside dialogue box advances safely; consumes all touch so no click-through
        if (dlgBoxRect.contains(x, y) && listener != null) {
            listener.onDialogueContinue();
        }
        return true;
    }
}
