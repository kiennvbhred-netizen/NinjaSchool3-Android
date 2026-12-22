package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * Compact, collapsible Japanese ninja-scroll Quest Tracker HUD (Dot 3.6UI).
 * Preserves Codex's verified bottom-center safe-zone lane (zero overlap with
 * hero bars, top bar, joystick, skills, Boss HUD, and Boss arrows at 16:9 & 20:9)
 * while rendering entirely with UiArtKit AI-painted scroll & quest icons.
 */
public final class QuestTrackerHud {
    public static final int ACTION_NONE = 0;
    public static final int ACTION_TOGGLED = 1;
    public static final int ACTION_OPEN_JOURNAL = 2;

    public boolean collapsed = false;
    public final RectF panelRect = new RectF();
    public final RectF toggleRect = new RectF();
    public final RectF journalBtnRect = new RectF();

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);

    public QuestTrackerHud() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
    }

    public void updateLayout(int worldW) {
        float width = Math.min(collapsed ? 110f : 170f, worldW - 282f);
        float left = (worldW - width) * 0.5f - 5f;
        float right = left + width;
        if (collapsed) {
            panelRect.set(left, 212f, right, 234f);
            toggleRect.set(left, 212f, right - 34f, 234f);
            journalBtnRect.set(right - 34f, 212f, right, 234f);
        } else {
            panelRect.set(left, 186f, right, 234f);
            toggleRect.set(right - 18f, 186f, right, 202f);
            journalBtnRect.set(right - 56f, 186f, right - 18f, 202f);
        }
    }

    public int onTouch(float lx, float ly, boolean down, int worldW) {
        if (!down) return ACTION_NONE;
        updateLayout(worldW);
        if (!panelRect.contains(lx, ly)) return ACTION_NONE;
        if (journalBtnRect.contains(lx, ly)) return ACTION_OPEN_JOURNAL;
        if (toggleRect.contains(lx, ly)) {
            collapsed = !collapsed;
            updateLayout(worldW);
            return ACTION_TOGGLED;
        }
        return ACTION_OPEN_JOURNAL;
    }

    public void render(Canvas c, QuestUiState state, int worldW) {
        if (state == null || state.quests.isEmpty()) return;
        updateLayout(worldW);
        UiArtKit kit = UiArtKit.shared();
        QuestUiState.QuestInfo q = state.getTrackedQuest();
        int readyCount = state.countReadyToTurnIn();

        if (collapsed) {
            kit.drawScrollHoriz(c, panelRect);
            kit.drawIconFit(c, readyCount > 0 ? "ico_q_ready" : "ico_journal", panelRect.left + 16f, panelRect.centerY(), 13f, 250);
            p.setTextAlign(Paint.Align.LEFT);
            p.setTextSize(6.8f);
            p.setColor(0xFF28140D);
            c.drawText("Nhiệm vụ", panelRect.left + 25f, panelRect.centerY() + 2.4f, p);

            // Journal mini button on right end
            kit.drawButton(c, "btn_confirm", journalBtnRect, false, false);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.1f);
            p.setColor(0xFFFFF5DC);
            c.drawText("Sổ", journalBtnRect.centerX(), journalBtnRect.centerY() + 2.1f, p);
            return;
        }

        // Expanded Japanese Washi Ninja Scroll Tracker
        kit.drawScrollHoriz(c, panelRect);

        // Quest type / status icon on left
        String iconKey = "ico_q_main";
        if (q != null) {
            if ("READY_TO_TURN_IN".equals(q.state)) iconKey = "ico_q_ready";
            else if ("AVAILABLE".equals(q.state)) iconKey = "ico_q_avail";
            else if ("SIDE".equals(q.type)) iconKey = "ico_q_side";
            else if ("HIDDEN".equals(q.type)) iconKey = "ico_q_hidden";
        }
        kit.drawIconFit(c, iconKey, panelRect.left + 19f, panelRect.top + 13.5f, 13f, 255);

        // Quest Title
        String title = (q != null && q.name != null && !q.name.isEmpty()) ? q.name : "Nhiệm vụ";
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(6.9f);
        p.setColor(0xFF6B141E);
        c.drawText(ellipsize(title, panelRect.width() - 88f), panelRect.left + 28f, panelRect.top + 16f, p);

        // Journal button + Collapse icon on top right
        kit.drawButton(c, readyCount > 0 ? "btn_reward" : "btn_confirm", journalBtnRect, false, false);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(5.8f);
        p.setColor(readyCount > 0 ? 0xFF2A1205 : 0xFFFFF5DC);
        c.drawText(readyCount > 0 ? "Trả (" + readyCount + ")" : "Nhật ký", journalBtnRect.centerX(), journalBtnRect.centerY() + 2f, p);

        kit.drawIconFit(c, "ico_close", toggleRect.centerX() - 2f, toggleRect.centerY() + 1f, 8.5f, 220);

        // Objective text in dark ink on washi paper
        String objLine = "";
        if (q != null) {
            if ("READY_TO_TURN_IN".equals(q.state)) {
                objLine = "Hoàn thành! Mở Nhật ký nhận thưởng";
            } else {
                String stepHint = buildObjectiveLine(q);
                objLine = (stepHint != null && !stepHint.isEmpty()) ? stepHint : q.hudText;
            }
        }
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(6.4f);
        p.setColor(0xFF24130D);
        float maxW = panelRect.width() - 36f;
        drawTwoLines(c, objLine, panelRect.left + 18f, panelRect.top + 28f, maxW, 8.8f);
    }

    private static String buildObjectiveLine(QuestUiState.QuestInfo q) {
        for (int i = 0; i < q.steps.size(); i++) {
            QuestUiState.StepInfo st = q.steps.get(i);
            if (!st.isDone() && !st.optional) {
                if (st.target > 1) {
                    return q.hudText.contains("(") ? replaceCounter(q.hudText, st.progress, st.target)
                            : (q.hudText + " (" + st.progress + "/" + st.target + ")");
                }
                return q.hudText;
            }
        }
        return q.hudText;
    }

    private static String replaceCounter(String s, int cur, int max) {
        int a = s.lastIndexOf('(');
        int b = s.lastIndexOf(')');
        if (a >= 0 && b > a) {
            return s.substring(0, a) + "(" + cur + "/" + max + ")" + s.substring(b + 1);
        }
        return s + " (" + cur + "/" + max + ")";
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

    private void drawTwoLines(Canvas c, String text, float x, float y, float maxW, float lh) {
        if (text == null || text.isEmpty()) return;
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
                if (line >= 2) return;
                cur.setLength(0);
                cur.append(words[i]);
            }
        }
        if (cur.length() > 0 && line < 2) {
            c.drawText(ellipsize(cur.toString(), maxW), x, y + line * lh, p);
        }
    }
}
