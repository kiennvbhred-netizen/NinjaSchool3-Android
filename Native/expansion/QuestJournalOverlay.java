package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONObject;

/**
 * Japanese Ninja Journey Grimoire / Quest Journal Overlay (Dot 3.6UI).
 * Uses UiArtKit lacquered window + vertical washi scroll, title ribbon,
 * ornate tabs, blood-moon divider, AI quest-state icons, and reward buttons.
 * Strictly hides LOCKED / unimplemented quests to prevent spoilers.
 */
public final class QuestJournalOverlay {
    public boolean open = false;
    private int tab = 0; // 0=Đang làm, 1=Khả dụng, 2=Hoàn thành
    private int selectedIdx = 0;
    private int scrollOffset = 0;
    private String feedbackMsg = "";

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF panelRect = new RectF();
    private final RectF titleRibbonRect = new RectF();
    private final RectF rightScrollRect = new RectF();
    private final RectF closeBtn = new RectF();
    private final RectF[] tabBtns = { new RectF(), new RectF(), new RectF() };
    private final RectF[] rowBtns = { new RectF(), new RectF(), new RectF(), new RectF(), new RectF() };
    private final RectF trackBtn = new RectF();
    private final RectF actionBtn = new RectF();
    private final RectF upBtn = new RectF();
    private final RectF downBtn = new RectF();

    public static final class TouchOutcome {
        public boolean handled = true;
        public boolean closed = false;
        public boolean mutated = false;
        public String notice = "";
    }

    public QuestJournalOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
    }

    public void show(QuestUiState state) {
        open = true;
        feedbackMsg = "";
        scrollOffset = 0;
        selectedIdx = 0;
        if (state != null) {
            state.syncFromNative();
            List<QuestUiState.QuestInfo> active = filterByTab(state, 0);
            if (!active.isEmpty()) {
                tab = 0;
                for (int i = 0; i < active.size(); i++) {
                    if (active.get(i).id.equals(state.trackedQuestId)) {
                        selectedIdx = i;
                        break;
                    }
                }
            } else if (!filterByTab(state, 1).isEmpty()) {
                tab = 1;
            } else {
                tab = 2;
            }
        }
    }

    public void close() {
        open = false;
        feedbackMsg = "";
    }

    private static List<QuestUiState.QuestInfo> filterByTab(QuestUiState state, int t) {
        List<QuestUiState.QuestInfo> out = new ArrayList<QuestUiState.QuestInfo>();
        if (state == null) return out;
        for (int i = 0; i < state.quests.size(); i++) {
            QuestUiState.QuestInfo q = state.quests.get(i);
            if ("LOCKED".equals(q.state)) continue;
            if ("HIDDEN".equals(q.type) && "AVAILABLE".equals(q.state)) continue;
            if (t == 0 && ("ACTIVE".equals(q.state) || "READY_TO_TURN_IN".equals(q.state))) out.add(q);
            else if (t == 1 && "AVAILABLE".equals(q.state)) out.add(q);
            else if (t == 2 && "COMPLETED".equals(q.state)) out.add(q);
        }
        return out;
    }

    private void computeLayout(int worldW) {
        float w = Math.min(396f, worldW - 24f);
        float left = (worldW - w) * 0.5f;
        panelRect.set(left, 14f, left + w, 228f);
        titleRibbonRect.set(panelRect.centerX() - 96f, 6f, panelRect.centerX() + 96f, 30f);
        closeBtn.set(panelRect.right - 24f, panelRect.top + 8f, panelRect.right - 6f, panelRect.top + 26f);

        float tabY = panelRect.top + 22f;
        float tabW = 76f;
        for (int i = 0; i < 3; i++) {
            float tx = panelRect.left + 16f + i * (tabW + 5f);
            tabBtns[i].set(tx, tabY, tx + tabW, tabY + 17f);
        }

        float listLeft = panelRect.left + 16f;
        float listW = w * 0.44f - 16f;
        float listTop = tabY + 21f;
        float rowH = 26f;
        for (int i = 0; i < rowBtns.length; i++) {
            float ry = listTop + i * (rowH + 3f);
            rowBtns[i].set(listLeft, ry, listLeft + listW, ry + rowH);
        }
        upBtn.set(listLeft + listW - 36f, panelRect.bottom - 20f, listLeft + listW - 19f, panelRect.bottom - 7f);
        downBtn.set(listLeft + listW - 17f, panelRect.bottom - 20f, listLeft + listW, panelRect.bottom - 7f);

        rightScrollRect.set(listLeft + listW + 8f, listTop - 3f, panelRect.right - 14f, panelRect.bottom - 10f);
        trackBtn.set(rightScrollRect.left + 12f, rightScrollRect.bottom - 24f, rightScrollRect.left + 84f, rightScrollRect.bottom - 7f);
        actionBtn.set(rightScrollRect.right - 92f, rightScrollRect.bottom - 24f, rightScrollRect.right - 12f, rightScrollRect.bottom - 7f);
    }

    public TouchOutcome onTouch(QuestUiState state, float lx, float ly, boolean down, int worldW) {
        TouchOutcome out = new TouchOutcome();
        if (!open || !down) return out;
        computeLayout(worldW);

        if (closeBtn.contains(lx, ly) || !panelRect.contains(lx, ly)) {
            close();
            out.closed = true;
            return out;
        }

        for (int i = 0; i < 3; i++) {
            if (tabBtns[i].contains(lx, ly)) {
                tab = i;
                selectedIdx = 0;
                scrollOffset = 0;
                feedbackMsg = "";
                return out;
            }
        }

        List<QuestUiState.QuestInfo> list = filterByTab(state, tab);
        if (upBtn.contains(lx, ly) && scrollOffset > 0) {
            scrollOffset--;
            return out;
        }
        if (downBtn.contains(lx, ly) && scrollOffset + rowBtns.length < list.size()) {
            scrollOffset++;
            return out;
        }

        for (int i = 0; i < rowBtns.length; i++) {
            int idx = scrollOffset + i;
            if (idx < list.size() && rowBtns[i].contains(lx, ly)) {
                selectedIdx = idx;
                feedbackMsg = "";
                return out;
            }
        }

        if (selectedIdx >= 0 && selectedIdx < list.size()) {
            QuestUiState.QuestInfo sel = list.get(selectedIdx);
            if (trackBtn.contains(lx, ly) && !"COMPLETED".equals(sel.state)) {
                if (NativeExpansion.nativeQuestSetTracked(sel.id)) {
                    if (state != null) state.syncFromNative();
                    feedbackMsg = "Đang theo dõi: " + sel.name;
                    out.mutated = true;
                }
                return out;
            }
            if (actionBtn.contains(lx, ly)) {
                String raw = "";
                if ("AVAILABLE".equals(sel.state)) raw = NativeExpansion.nativeQuestAccept(sel.id);
                else if ("READY_TO_TURN_IN".equals(sel.state)) raw = NativeExpansion.nativeQuestClaimReward(sel.id);
                if (!raw.isEmpty()) {
                    try {
                        JSONObject o = new JSONObject(raw);
                        feedbackMsg = o.optString("message", "");
                        out.notice = feedbackMsg;
                        if (o.optBoolean("ok", false)) {
                            out.mutated = true;
                            if (state != null) state.syncFromNative();
                        }
                    } catch (Exception ignored) {}
                }
                return out;
            }
        }
        return out;
    }

    public void render(Canvas c, QuestUiState state, MapAssetManager mapAssets, int worldW) {
        if (!open) return;
        computeLayout(worldW);
        UiArtKit kit = UiArtKit.shared();

        // Dim backdrop
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xA605040A);
        c.drawRect(0f, 0f, worldW, 240f, p);

        // Main Japanese Lacquered Window Frame
        kit.drawWindow(c, panelRect);

        // Title Ribbon
        kit.drawTitleRibbon(c, titleRibbonRect);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(8.2f);
        p.setColor(0xFFFDE68A);
        c.drawText("BÍ KÍP HÀNH TRÌNH", titleRibbonRect.centerX(), titleRibbonRect.centerY() + 2.8f, p);

        // Close Button
        kit.drawRegion(c, "btn_round_frame", closeBtn, 250);
        kit.drawIconFit(c, "ico_close", closeBtn.centerX(), closeBtn.centerY(), 11f, 255);

        // 3 Tabs
        int c0 = filterByTab(state, 0).size();
        int c1 = filterByTab(state, 1).size();
        int c2 = filterByTab(state, 2).size();
        String[] tabLabels = { "Đang làm (" + c0 + ")", "Khả dụng (" + c1 + ")", "Xong (" + c2 + ")" };
        for (int i = 0; i < 3; i++) {
            kit.drawTab(c, tabBtns[i], tab == i);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.3f);
            p.setColor(tab == i ? 0xFFFFF5DC : 0xFFCBD5E1);
            c.drawText(tabLabels[i], tabBtns[i].centerX(), tabBtns[i].centerY() + 2.2f, p);
        }

        // Left list of quests
        List<QuestUiState.QuestInfo> list = filterByTab(state, tab);
        if (selectedIdx >= list.size()) selectedIdx = Math.max(0, list.size() - 1);

        if (list.isEmpty()) {
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(7f);
            p.setColor(0xFF94A3B8);
            c.drawText("Chưa có nhiệm vụ nào ở mục này.", (rowBtns[0].left + rowBtns[0].right) * 0.5f, rowBtns[1].centerY(), p);
        } else {
            for (int i = 0; i < rowBtns.length; i++) {
                int idx = scrollOffset + i;
                if (idx >= list.size()) break;
                QuestUiState.QuestInfo q = list.get(idx);
                boolean isSel = (idx == selectedIdx);
                kit.drawTab(c, rowBtns[i], isSel);

                // Quest type / state AI icon
                String ico = "ico_q_main";
                if ("READY_TO_TURN_IN".equals(q.state)) ico = "ico_q_ready";
                else if ("COMPLETED".equals(q.state)) ico = "ico_q_done";
                else if ("AVAILABLE".equals(q.state)) ico = "ico_q_avail";
                else if ("SIDE".equals(q.type)) ico = "ico_q_side";
                else if ("HIDDEN".equals(q.type)) ico = "ico_q_hidden";
                kit.drawIconFit(c, ico, rowBtns[i].left + 13f, rowBtns[i].centerY(), 15f, 255);

                boolean tracked = state != null && q.id.equals(state.trackedQuestId);
                if (tracked) {
                    kit.drawIconFit(c, "ico_starburst", rowBtns[i].right - 10f, rowBtns[i].centerY(), 11f, 245);
                }

                p.setTextAlign(Paint.Align.LEFT);
                p.setTextSize(6.6f);
                p.setColor(isSel ? 0xFFFDE68A : 0xFFE2E8F0);
                c.drawText(ellipsize(q.name, rowBtns[i].width() - 38f), rowBtns[i].left + 23f, rowBtns[i].top + 11.5f, p);

                p.setTextSize(5.6f);
                p.setColor("READY_TO_TURN_IN".equals(q.state) ? 0xFFFBBF24 : 0xFF94A3B8);
                String tag = "MAIN".equals(q.type) ? "Chính tuyến" : ("HIDDEN".equals(q.type) ? "Ẩn" : "Phụ");
                c.drawText(tag + " • Map " + q.mapId, rowBtns[i].left + 23f, rowBtns[i].top + 20.5f, p);
            }
        }

        // Scroll arrows if list > 5
        if (list.size() > rowBtns.length) {
            kit.drawButton(c, "btn_cancel", upBtn, false, scrollOffset <= 0);
            kit.drawButton(c, "btn_cancel", downBtn, false, scrollOffset + rowBtns.length >= list.size());
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.5f);
            p.setColor(0xFFFFF1D0);
            c.drawText("▲", upBtn.centerX(), upBtn.centerY() + 2.3f, p);
            c.drawText("▼", downBtn.centerX(), downBtn.centerY() + 2.3f, p);
        }

        // Right Detail Pane: Ornate Vertical Washi Scroll
        kit.drawScrollVert(c, rightScrollRect);
        if (selectedIdx >= 0 && selectedIdx < list.size()) {
            QuestUiState.QuestInfo q = list.get(selectedIdx);
            float dx = rightScrollRect.left + 22f;
            float dw = rightScrollRect.width() - 44f;
            float dy = rightScrollRect.top + 30f;

            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(7.6f);
            p.setColor(0xFF6B141E);
            c.drawText(ellipsize(q.name, dw), dx, dy, p);

            kit.drawDivider(c, dx - 2f, dx + dw + 2f, dy + 6f, 10f);

            p.setTextSize(6.3f);
            p.setColor(0xFF28160E);
            String desc = "COMPLETED".equals(q.state) ? q.journalCompleted : q.journalActive;
            float afterDesc = drawWrapped(c, desc, dx, dy + 17f, dw, 8.6f, 4);

            // Steps list
            float sy = afterDesc + 4f;
            for (int i = 0; i < q.steps.size() && i < 3; i++) {
                QuestUiState.StepInfo st = q.steps.get(i);
                kit.drawIconFit(c, st.isDone() ? "ico_q_done" : "ico_q_avail", dx + 4f, sy - 2f, 8.5f, 240);
                p.setTextSize(6.1f);
                p.setColor(st.isDone() ? 0xFF065F46 : 0xFF3F1D0B);
                String optTag = st.optional ? " (Tùy chọn)" : "";
                String suffix = optTag + " [" + st.progress + "/" + st.target + "]";
                c.drawText(ellipsize(st.action, dw - 14f - p.measureText(suffix)) + suffix, dx + 12f, sy, p);
                sy += 9.5f;
            }

            // Reward line
            StringBuilder rew = new StringBuilder("Thưởng: +" + q.rewardXu + " Xu");
            for (int i = 0; i < q.rewardItems.size(); i++) {
                QuestUiState.RewardItemInfo item = q.rewardItems.get(i);
                rew.append(", ").append(item.qty).append("× ").append(QuestUiState.friendlyItemName(item.itemId));
            }
            p.setTextSize(6.2f);
            p.setColor(0xFF572307);
            String reward = rew.toString();
            float rewardWidth = p.measureText(reward);
            if (rewardWidth > dw) p.setTextSize(6.2f * dw / rewardWidth);
            c.drawText(reward, dx, rightScrollRect.bottom - 50f, p);

            if (feedbackMsg != null && !feedbackMsg.isEmpty()) {
                p.setTextSize(6.0f);
                p.setColor(0xFF991B1B);
                c.drawText(ellipsize(feedbackMsg, dw), dx, rightScrollRect.bottom - 60f, p);
            }

            // Action Buttons
            if (!"COMPLETED".equals(q.state)) {
                kit.drawButton(c, "btn_cancel", trackBtn, false, false);
                p.setTextAlign(Paint.Align.CENTER);
                p.setTextSize(6.3f);
                p.setColor(0xFFFFF1D0);
                c.drawText("Theo dõi", trackBtn.centerX(), trackBtn.centerY() + 2.2f, p);
            }
            if ("AVAILABLE".equals(q.state) || "READY_TO_TURN_IN".equals(q.state)) {
                boolean isClaim = "READY_TO_TURN_IN".equals(q.state);
                kit.drawButton(c, isClaim ? "btn_reward" : "btn_confirm", actionBtn, false, false);
                p.setTextAlign(Paint.Align.CENTER);
                p.setTextSize(6.3f);
                p.setColor(isClaim ? 0xFF2B1206 : 0xFFFFF5DC);
                c.drawText(isClaim ? "Nhận thưởng" : "Nhận NV", actionBtn.centerX(), actionBtn.centerY() + 2.2f, p);
            }
        }
    }

    private String ellipsize(String s, float maxW) {
        if (s == null) return "";
        if (p.measureText(s) <= maxW) return s;
        StringBuilder sb = new StringBuilder(s);
        while (sb.length() > 3 && p.measureText(sb.toString() + "…") > maxW) {
            sb.setLength(sb.length() - 1);
        }
        return sb.toString() + "…";
    }

    private float drawWrapped(Canvas c, String text, float x, float y, float maxW, float lh, int maxLines) {
        if (text == null || text.isEmpty()) return y;
        String[] words = text.split("\\s+");
        StringBuilder cur = new StringBuilder();
        int line = 0;
        for (int i = 0; i < words.length; i++) {
            String cand = cur.length() == 0 ? words[i] : cur.toString() + " " + words[i];
            if (p.measureText(cand) <= maxW) {
                cur.setLength(0);
                cur.append(cand);
            } else {
                c.drawText(cur.toString(), x, y + line * lh, p);
                line++;
                if (line >= maxLines) return y + line * lh;
                cur.setLength(0);
                cur.append(words[i]);
            }
        }
        if (cur.length() > 0 && line < maxLines) {
            c.drawText(cur.toString(), x, y + line * lh, p);
            line++;
        }
        return y + line * lh;
    }
}
