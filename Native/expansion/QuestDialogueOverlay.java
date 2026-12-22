package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONObject;

/**
 * Japanese Washi Scroll NPC Quest Dialogue Overlay (Dot 3.6UI).
 * Uses UiArtKit horizontal scroll, ornate portrait frame, bronze nameplate,
 * typewriter text reveal, AI-crafted action buttons, and zero Vietnamese clipping.
 */
public final class QuestDialogueOverlay {
    public boolean open = false;
    private String npcId = "";
    private String questId = "";
    private String mode = "idle"; // accept, inProgress, turnIn, idle
    private final List<QuestUiState.DialogueLine> lines = new ArrayList<QuestUiState.DialogueLine>();
    private int lineIdx = 0;
    private long lineOpenMs = 0L;
    private boolean revealFullLine = false;
    private String deliverStepId = "";
    private String deliverItemId = "";
    private int deliverNeed = 0;
    private int deliverHave = 0;
    private String statusBanner = "";

    private static final float CHARS_PER_SEC = 55f;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint portraitPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF boxRect = new RectF();
    private final RectF portraitRect = new RectF();
    private final RectF nameplateRect = new RectF();
    private final RectF primaryBtn = new RectF();
    private final RectF serviceBtn = new RectF();
    private final RectF closeBtn = new RectF();
    private final RectF tmpDst = new RectF();
    private final Rect tmpSrc = new Rect();

    public static final class DialogueOutcome {
        public boolean handled = true;
        public boolean closed = false;
        public boolean mutated = false;
        public boolean openShop = false;
        public boolean openBlacksmith = false;
        public String notice = "";
    }

    public QuestDialogueOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
        portraitPaint.setDither(true);
    }

    public boolean openForNpc(String targetNpcId, QuestUiState state, List<String> fallbackLines, String fallbackPortrait, String fallbackSpeaker) {
        if (state == null) return false;
        state.syncFromNative();
        this.npcId = targetNpcId != null ? targetNpcId : "";
        this.lines.clear();
        this.lineIdx = 0;
        this.lineOpenMs = System.currentTimeMillis();
        this.revealFullLine = false;
        this.statusBanner = "";
        this.deliverStepId = "";
        this.deliverItemId = "";
        this.deliverNeed = 0;
        this.deliverHave = 0;

        QuestUiState.QuestInfo q = state.findBestQuestForNpc(this.npcId);
        if (q != null) {
            this.questId = q.id;
            QuestUiState.DialogueSet ds = state.dialogues.get(q.dialogueId);
            if ("READY_TO_TURN_IN".equals(q.state)) {
                this.mode = "turnIn";
                if (ds != null && !ds.turnIn.isEmpty()) this.lines.addAll(ds.turnIn);
            } else if ("AVAILABLE".equals(q.state)) {
                this.mode = "accept";
                if (ds != null && !ds.accept.isEmpty()) this.lines.addAll(ds.accept);
            } else {
                this.mode = "inProgress";
                if (ds != null && !ds.inProgress.isEmpty()) this.lines.addAll(ds.inProgress);
                for (int i = 0; i < q.steps.size(); i++) {
                    QuestUiState.StepInfo st = q.steps.get(i);
                    if (!st.isDone() && this.npcId.equals(st.deliveryNpcId) && st.deliveryQty > 0) {
                        this.deliverStepId = st.stepId;
                        this.deliverItemId = st.deliveryItemId;
                        this.deliverNeed = st.deliveryQty;
                        this.deliverHave = st.haveQty;
                        break;
                    }
                }
            }
            if (this.lines.isEmpty()) {
                QuestUiState.DialogueLine dl = new QuestUiState.DialogueLine();
                dl.speaker = fallbackSpeaker != null ? fallbackSpeaker : "NPC";
                dl.line = q.journalActive;
                dl.portraitKey = fallbackPortrait != null ? fallbackPortrait : "npc";
                dl.expression = "calm";
                this.lines.add(dl);
            }
            this.open = true;
            return true;
        }

        this.questId = "";
        this.mode = "idle";
        if (fallbackLines != null && !fallbackLines.isEmpty()) {
            for (int i = 0; i < fallbackLines.size(); i++) {
                QuestUiState.DialogueLine dl = new QuestUiState.DialogueLine();
                dl.speaker = fallbackSpeaker != null ? fallbackSpeaker : "Dân làng";
                dl.line = fallbackLines.get(i);
                dl.portraitKey = fallbackPortrait != null ? fallbackPortrait : "npc";
                dl.expression = "calm";
                this.lines.add(dl);
            }
            this.open = true;
            return true;
        }
        return false;
    }

    public void close() {
        open = false;
        lines.clear();
        lineIdx = 0;
        revealFullLine = false;
        statusBanner = "";
    }

    private void computeLayout(int worldW) {
        boxRect.set(16f, 148f, worldW - 16f, 232f);
        portraitRect.set(32f, 160f, 82f, 210f);
        nameplateRect.set(88f, 142f, 214f, 160f);
        closeBtn.set(boxRect.right - 26f, boxRect.top + 8f, boxRect.right - 10f, boxRect.top + 24f);
        primaryBtn.set(boxRect.right - 104f, boxRect.bottom - 24f, boxRect.right - 18f, boxRect.bottom - 7f);
        serviceBtn.set(primaryBtn.left - 78f, boxRect.bottom - 24f, primaryBtn.left - 6f, boxRect.bottom - 7f);
    }

    public DialogueOutcome onTouch(QuestUiState state, float lx, float ly, boolean down, int worldW) {
        DialogueOutcome out = new DialogueOutcome();
        if (!open || !down) return out;
        computeLayout(worldW);

        if (closeBtn.contains(lx, ly)) {
            close();
            out.closed = true;
            return out;
        }

        boolean hasService = "npc_akane".equals(npcId) || "npc_tetsuya".equals(npcId);
        if (hasService && serviceBtn.contains(lx, ly)) {
            close();
            out.closed = true;
            if ("npc_akane".equals(npcId)) out.openShop = true;
            else out.openBlacksmith = true;
            return out;
        }

        // Tap anywhere inside dialogue box while text is still revealing -> reveal full line first
        QuestUiState.DialogueLine cur = (!lines.isEmpty()) ? lines.get(Math.min(lineIdx, lines.size() - 1)) : null;
        if (cur != null && !revealFullLine && !primaryBtn.contains(lx, ly)) {
            float elapsed = (System.currentTimeMillis() - lineOpenMs) / 1000f;
            if ((int) (elapsed * CHARS_PER_SEC) < (cur.line != null ? cur.line.length() : 0)) {
                revealFullLine = true;
                return out;
            }
        }

        boolean onLastLine = (lineIdx + 1 >= lines.size());
        if (primaryBtn.contains(lx, ly) || !boxRect.contains(lx, ly)) {
            if (!onLastLine) {
                lineIdx++;
                lineOpenMs = System.currentTimeMillis();
                revealFullLine = false;
                return out;
            }
            if ("accept".equals(mode) && !questId.isEmpty()) {
                String raw = NativeExpansion.nativeQuestAccept(questId);
                applyNativeResult(raw, state, out, true);
                return out;
            } else if ("turnIn".equals(mode) && !questId.isEmpty()) {
                String raw = NativeExpansion.nativeQuestClaimReward(questId);
                applyNativeResult(raw, state, out, true);
                return out;
            } else if ("inProgress".equals(mode) && !deliverStepId.isEmpty()) {
                String raw = NativeExpansion.nativeQuestDeliverItem(questId, deliverStepId, npcId);
                applyNativeResult(raw, state, out, false);
                if (out.mutated && state != null) {
                    QuestUiState.QuestInfo q = state.findQuest(questId);
                    if (q != null && "READY_TO_TURN_IN".equals(q.state)) {
                        String claimRaw = NativeExpansion.nativeQuestClaimReward(questId);
                        applyNativeResult(claimRaw, state, out, true);
                    }
                }
                return out;
            } else {
                close();
                out.closed = true;
                return out;
            }
        }

        // Tapping box body advances dialogue line
        if (!onLastLine) {
            lineIdx++;
            lineOpenMs = System.currentTimeMillis();
            revealFullLine = false;
        }
        return out;
    }

    private void applyNativeResult(String raw, QuestUiState state, DialogueOutcome out, boolean closeOnOk) {
        try {
            JSONObject o = new JSONObject(raw != null && !raw.isEmpty() ? raw : "{}");
            boolean ok = o.optBoolean("ok", false);
            String msg = o.optString("message", "");
            out.notice = msg;
            if (state != null) state.syncFromNative();
            if (ok) {
                out.mutated = true;
                if (closeOnOk) {
                    close();
                    out.closed = true;
                } else {
                    statusBanner = msg;
                }
            } else {
                statusBanner = msg;
            }
        } catch (Exception ignored) {
            close();
            out.closed = true;
        }
    }

    public void render(Canvas c, PixelArtAtlas atlas, AnimationRegistry animReg, MapAssetManager mapAssets, int worldW) {
        if (!open || lines.isEmpty()) return;
        computeLayout(worldW);
        UiArtKit kit = UiArtKit.shared();
        QuestUiState.DialogueLine dl = lines.get(Math.min(lineIdx, lines.size() - 1));

        // Subtle focus veil (does not obscure hero/NPC sprites above the scroll)
        p.setStyle(Paint.Style.FILL);
        p.setColor(0x5205040A);
        c.drawRect(0f, 0f, worldW, 240f, p);

        // Ornate Japanese Washi Scroll Dialogue Frame
        kit.drawScrollHoriz(c, boxRect);

        // Portrait Frame + HD Portrait
        kit.drawPortraitFrame(c, portraitRect);
        drawPortrait(c, dl.portraitKey, atlas, animReg, mapAssets, portraitRect);

        // Bronze Speaker Nameplate
        String speaker = (dl.speaker != null && !dl.speaker.isEmpty()) ? dl.speaker : "Nhân vật";
        nameplateRect.right = Math.min(closeBtn.left - 8f, nameplateRect.left + Math.max(88f, p.measureText(speaker) + 28f));
        kit.drawNameplate(c, nameplateRect);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(7.5f);
        p.setColor(0xFFFDE68A);
        c.drawText(speaker, nameplateRect.centerX(), nameplateRect.centerY() + 2.5f, p);

        // Expression & line counter badge
        p.setTextAlign(Paint.Align.RIGHT);
        p.setTextSize(6.2f);
        p.setColor(0xFF6B3E26);
        c.drawText((lineIdx + 1) + "/" + lines.size(), closeBtn.left - 6f, boxRect.top + 17f, p);

        // Close button (AI forged-iron X emblem)
        kit.drawRegion(c, "btn_round_frame", closeBtn, 245);
        kit.drawIconFit(c, "ico_close", closeBtn.centerX(), closeBtn.centerY(), 10f, 250);

        // Typewriter Vietnamese Dialogue Text (dark sumi ink on aged washi paper)
        float textLeft = portraitRect.right + 10f;
        float textMaxW = boxRect.right - textLeft - 24f;
        String fullText = dl.line != null ? dl.line : "";
        float elapsed = (System.currentTimeMillis() - lineOpenMs) / 1000f;
        int shownLen = revealFullLine ? fullText.length() : Math.min(fullText.length(), Math.max(1, (int) (elapsed * CHARS_PER_SEC)));
        String shownText = fullText.substring(0, shownLen);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.5f);
        p.setColor(0xFF23130D);
        drawWrapped(c, shownText, textLeft, boxRect.top + 28f, textMaxW, 10.2f, 3);

        // Delivery status or error banner
        if (statusBanner != null && !statusBanner.isEmpty()) {
            p.setTextSize(6.4f);
            p.setColor(0xFF991B1B);
            c.drawText(statusBanner, textLeft, boxRect.bottom - 11f, p);
        } else if (!deliverStepId.isEmpty()) {
            p.setTextSize(6.4f);
            p.setColor(deliverHave >= deliverNeed ? 0xFF065F46 : 0xFF92400E);
            c.drawText("Vật phẩm giao: " + deliverHave + "/" + deliverNeed, textLeft, boxRect.bottom - 11f, p);
        }

        // Optional Service Button (Akane Shop / Tetsuya Forge)
        boolean hasService = "npc_akane".equals(npcId) || "npc_tetsuya".equals(npcId);
        if (hasService) {
            kit.drawButton(c, "btn_cancel", serviceBtn, false, false);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.5f);
            p.setColor(0xFFFFF1D0);
            c.drawText("npc_akane".equals(npcId) ? "Cửa hàng" : "Cường hóa", serviceBtn.centerX(), serviceBtn.centerY() + 2.3f, p);
        }

        // Primary Action Button
        boolean onLastLine = (lineIdx + 1 >= lines.size());
        String btnStyle = "btn_confirm";
        String btnText = "Tiếp tục";
        String btnIcon = "ico_next";
        boolean locked = false;
        if (onLastLine) {
            if ("accept".equals(mode)) {
                btnStyle = "btn_confirm";
                btnText = "Nhận NV";
                btnIcon = "ico_q_avail";
            } else if ("turnIn".equals(mode)) {
                btnStyle = "btn_reward";
                btnText = "Nhận thưởng";
                btnIcon = "ico_q_ready";
            } else if ("inProgress".equals(mode) && !deliverStepId.isEmpty()) {
                btnStyle = deliverHave >= deliverNeed ? "btn_reward" : "btn_cancel";
                btnText = "Giao đồ";
                btnIcon = "ico_q_ready";
                locked = (deliverHave < deliverNeed);
            } else {
                btnStyle = "btn_cancel";
                btnText = "Đóng";
                btnIcon = "ico_close";
            }
        }
        kit.drawButton(c, btnStyle, primaryBtn, false, locked);
        kit.drawIconFit(c, btnIcon, primaryBtn.right - 11f, primaryBtn.centerY(), 10f, 245);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.6f);
        p.setColor("btn_reward".equals(btnStyle) ? 0xFF2B1206 : 0xFFFFF5DC);
        c.drawText(btnText, primaryBtn.centerX() - 5f, primaryBtn.centerY() + 2.3f, p);
    }

    private void drawPortrait(Canvas c, String key, PixelArtAtlas atlas, AnimationRegistry animReg,
                              MapAssetManager mapAssets, RectF frame) {
        tmpDst.set(frame.left + 5f, frame.top + 5f, frame.right - 5f, frame.bottom - 5f);
        if ("hero".equals(key)) {
            if (animReg != null) {
                AnimationRegistry.AnimClip clip = animReg.getClip("hero", "idle");
                if (clip != null && clip.sheet != null && !clip.sheet.isRecycled()) {
                    tmpSrc.set(0, 0, Math.min(clip.frameWidth, clip.sheet.getWidth()), Math.min(clip.frameHeight, clip.sheet.getHeight()));
                    c.drawBitmap(clip.sheet, tmpSrc, tmpDst, portraitPaint);
                    return;
                }
            }
        }
        Bitmap bmp = (mapAssets != null && key != null) ? mapAssets.getNpcPortrait(key) : null;
        if (bmp == null && atlas != null) bmp = animReg != null && animReg.npcPortrait != null ? animReg.npcPortrait : atlas.npcElder;
        if (bmp != null && !bmp.isRecycled()) {
            c.drawBitmap(bmp, null, tmpDst, portraitPaint);
        }
    }

    private void drawWrapped(Canvas c, String text, float x, float y, float maxW, float lineH, int maxLines) {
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
                if (cur.length() > 0) {
                    c.drawText(cur.toString(), x, y + line * lineH, p);
                    line++;
                    if (line >= maxLines) return;
                }
                cur.setLength(0);
                cur.append(words[i]);
            }
        }
        if (cur.length() > 0 && line < maxLines) {
            c.drawText(cur.toString(), x, y + line * lineH, p);
        }
    }
}
