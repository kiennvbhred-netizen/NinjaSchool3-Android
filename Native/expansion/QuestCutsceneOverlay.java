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
 * Cinematic Japanese Anime Cutscene Overlay (Dot 3.6UI).
 * Renders original AI-painted widescreen cutscene backgrounds (CS_00..CS_04),
 * smooth Ken-Burns pan, drifting embers, framed HD NPC portraits, washi scroll
 * dialogue box with typewriter reveal, and AI-crafted Skip / Continue buttons.
 */
public final class QuestCutsceneOverlay {
    public boolean open = false;
    private String cutsceneId = "";
    private QuestUiState.CutsceneScript script = null;
    private final List<QuestUiState.CutscenePanel> activePanels = new ArrayList<QuestUiState.CutscenePanel>();
    private int panelIdx = 0;
    private float panelElapsed = 0f;
    private boolean revealFullLine = false;

    private static final float CHARS_PER_SEC = 48f;

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF sceneRect = new RectF();
    private final RectF skipBtn = new RectF();
    private final RectF nextBtn = new RectF();
    private final RectF subBox = new RectF();
    private final RectF portraitRect = new RectF();
    private final RectF nameplateRect = new RectF();
    private final RectF tmpDst = new RectF();
    private final Rect tmpSrc = new Rect();

    public static final class CutsceneOutcome {
        public boolean handled = true;
        public boolean finished = false;
        public boolean skipped = false;
        public String notice = "";
    }

    public QuestCutsceneOverlay() {
        p.setTypeface(Typeface.DEFAULT_BOLD);
        bmpPaint.setDither(true);
    }

    public boolean start(String csId, QuestUiState state) {
        if (csId == null || csId.isEmpty() || state == null) return false;
        QuestUiState.CutsceneScript sc = state.cutscenes.get(csId);
        if (sc == null || sc.panels.isEmpty()) return false;
        activePanels.clear();
        for (int i = 0; i < sc.panels.size(); i++) {
            QuestUiState.CutscenePanel cp = sc.panels.get(i);
            if (cp.requireFlag != null && !cp.requireFlag.isEmpty()) {
                Boolean flagVal = state.flags.get(cp.requireFlag);
                if (flagVal == null || !flagVal.booleanValue()) continue;
            }
            activePanels.add(cp);
        }
        if (activePanels.isEmpty()) return false;
        this.cutsceneId = csId;
        this.script = sc;
        this.panelIdx = 0;
        this.panelElapsed = 0f;
        this.revealFullLine = false;
        this.open = true;
        return true;
    }

    public void close() {
        open = false;
        cutsceneId = "";
        script = null;
        activePanels.clear();
        panelIdx = 0;
        panelElapsed = 0f;
        revealFullLine = false;
    }

    public void update(float dt) {
        if (!open || script == null) return;
        panelElapsed += dt;
    }

    private void computeLayout(int worldW) {
        sceneRect.set(0f, 16f, worldW, 224f);
        skipBtn.set(worldW - 76f, 5f, worldW - 8f, 23f);
        subBox.set(14f, 158f, worldW - 14f, 230f);
        portraitRect.set(28f, 168f, 74f, 214f);
        nameplateRect.set(78f, 152f, 198f, 170f);
        nextBtn.set(subBox.right - 72f, subBox.bottom - 22f, subBox.right - 14f, subBox.bottom - 6f);
    }

    public CutsceneOutcome onTouch(QuestUiState state, float lx, float ly, boolean down, int worldW) {
        CutsceneOutcome out = new CutsceneOutcome();
        if (!open || !down || script == null) return out;
        computeLayout(worldW);

        if (script.skippable && skipBtn.contains(lx, ly)) {
            finishCutscene(state, true, out);
            return out;
        }

        QuestUiState.CutscenePanel cur = activePanels.get(Math.min(panelIdx, activePanels.size() - 1));
        int fullLen = cur.line != null ? cur.line.length() : 0;
        int shown = revealFullLine ? fullLen : Math.min(fullLen, (int) (panelElapsed * CHARS_PER_SEC));
        if (!revealFullLine && shown < fullLen) {
            revealFullLine = true;
            return out;
        }

        if (panelIdx + 1 < activePanels.size()) {
            panelIdx++;
            panelElapsed = 0f;
            revealFullLine = false;
        } else {
            finishCutscene(state, false, out);
        }
        return out;
    }

    public CutsceneOutcome skipNow(QuestUiState state) {
        CutsceneOutcome out = new CutsceneOutcome();
        if (!open || script == null || !script.skippable) return out;
        finishCutscene(state, true, out);
        return out;
    }

    private void finishCutscene(QuestUiState state, boolean skipped, CutsceneOutcome out) {
        String id = this.cutsceneId;
        String raw = NativeExpansion.nativeQuestCompleteCutscene(id, skipped);
        close();
        if (state != null) state.syncFromNative();
        out.finished = true;
        out.skipped = skipped;
        try {
            JSONObject o = new JSONObject(raw != null && !raw.isEmpty() ? raw : "{}");
            out.notice = o.optString("message", "");
        } catch (Exception ignored) {}
    }

    public void render(Canvas c, PixelArtAtlas atlas, AnimationRegistry animReg, MapAssetManager mapAssets, EnvironmentAssets env, int worldW, long now) {
        if (!open || script == null || activePanels.isEmpty()) return;
        computeLayout(worldW);
        UiArtKit kit = UiArtKit.shared();
        QuestUiState.CutscenePanel panel = activePanels.get(Math.min(panelIdx, activePanels.size() - 1));

        // 1. Deep cinema backdrop
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xFF07050A);
        c.drawRect(0f, 0f, worldW, 240f, p);

        // 2. Original AI-painted widescreen cutscene illustration with subtle Ken-Burns pan
        float pan = (float) Math.sin(panelElapsed * 0.35f + panelIdx * 0.8f);
        int fadeAlpha = Math.min(255, (int) (panelElapsed * 540f));
        if (fadeAlpha < 40) fadeAlpha = 40;
        String artId = (panel.artKey != null && !panel.artKey.isEmpty()) ? panel.artKey : cutsceneId;
        boolean drewAiArt = kit.drawCutsceneBackground(c, artId, sceneRect, pan, fadeAlpha);
        if (!drewAiArt) {
            drawSceneLayers(c, panel, atlas, mapAssets, env, worldW, pan * 8f, 0f, now);
        }

        // Subtle atmospheric mood veil (never flat opaque replacement)
        int moodTint = 0x1E0A0410;
        if ("crimson_flash".equals(panel.mood) || "forge_glow".equals(panel.mood)) moodTint = 0x263B0A0A;
        else if ("village_lantern".equals(panel.mood)) moodTint = 0x18101628;
        else if ("snow_storm".equals(panel.mood)) moodTint = 0x1C142236;
        else if ("spirit_glow".equals(panel.mood)) moodTint = 0x1A0C2430;
        else if ("dawn_gold".equals(panel.mood)) moodTint = 0x1A3A240C;
        p.setColor(moodTint);
        c.drawRect(sceneRect, p);

        // Soft drifting embers/sakura particles for life
        for (int i = 0; i < 12; i++) {
            float seed = i * 37.3f + panelIdx * 11f;
            float px = ((seed * 19.7f + panelElapsed * (14f + (i % 4) * 5f)) % (worldW + 20f)) - 10f;
            float py = 195f - ((seed * 11.3f + panelElapsed * (9f + (i % 3) * 4f)) % 175f);
            p.setColor((i % 2 == 0) ? 0xBBF97316 : 0xAAEF4444);
            c.drawCircle(px, py, 1.1f + (i % 2) * 0.6f, p);
        }

        // Cinema letterbox bars
        p.setColor(0xF0050308);
        c.drawRect(0f, 0f, worldW, 18f, p);
        c.drawRect(0f, 224f, worldW, 240f, p);

        // Top title plaque
        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.8f);
        p.setColor(0xFFFDE68A);
        String title = script.name + "  (" + (panelIdx + 1) + "/" + activePanels.size() + ")";
        float room = (script.skippable ? skipBtn.left : worldW) - 22f;
        float measured = p.measureText(title);
        if (measured > room) p.setTextSize(p.getTextSize() * room / measured);
        c.drawText(title, 12f, 12.2f, p);

        // Skip button (AI crafted frame + skip icon)
        if (script.skippable) {
            kit.drawButton(c, "btn_cancel", skipBtn, false, false);
            kit.drawIconFit(c, "ico_skip", skipBtn.left + 12f, skipBtn.centerY(), 11f, 245);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(6.8f);
            p.setColor(0xFFFFF1D0);
            c.drawText("Bỏ qua", skipBtn.centerX() + 6f, skipBtn.centerY() + 2.4f, p);
        }

        // 3. Japanese Washi Scroll Subtitle Box
        kit.drawScrollHoriz(c, subBox);

        // Portrait frame + character portrait
        boolean hasPortrait = panel.portrait != null && !panel.portrait.isEmpty()
                && !"narrator".equals(panel.portrait) && !"mystery".equals(panel.portrait);
        float textLeft = subBox.left + 26f;
        if (hasPortrait) {
            kit.drawPortraitFrame(c, portraitRect);
            drawSpeakerPortrait(c, panel.portrait, atlas, animReg, mapAssets, portraitRect);
            textLeft = portraitRect.right + 8f;
        }

        // Speaker Nameplate plaque
        String speakerLabel = (panel.speaker != null && !panel.speaker.isEmpty()) ? panel.speaker : "Dẫn chuyện";
        nameplateRect.left = textLeft - 2f;
        nameplateRect.right = Math.min(subBox.right - 22f, nameplateRect.left + Math.max(82f, p.measureText(speakerLabel) + 26f));
        kit.drawNameplate(c, nameplateRect);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(7.4f);
        p.setColor(0xFFFDE68A);
        c.drawText(speakerLabel, nameplateRect.centerX(), nameplateRect.centerY() + 2.5f, p);

        // Typewriter Vietnamese dialogue on warm aged washi parchment (dark ink for crisp contrast!)
        String fullText = panel.line != null ? panel.line : "";
        int shownLen = revealFullLine ? fullText.length() : Math.min(fullText.length(), Math.max(1, (int) (panelElapsed * CHARS_PER_SEC)));
        String shownText = fullText.substring(0, shownLen);

        p.setTextAlign(Paint.Align.LEFT);
        p.setTextSize(7.6f);
        p.setColor(0xFF24130D);
        float maxW = subBox.right - textLeft - 22f;
        drawWrappedText(c, shownText, textLeft, subBox.top + 25f, maxW, 10.2f, 4);

        // Continue button (AI crafted confirm button + bronze arrow icon)
        kit.drawButton(c, "btn_confirm", nextBtn, false, false);
        kit.drawIconFit(c, "ico_next", nextBtn.right - 11f, nextBtn.centerY(), 10f, 245);
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(6.6f);
        p.setColor(0xFFFFF5DC);
        String nextTxt = (panelIdx + 1 < activePanels.size()) ? "Tiếp" : "Xong";
        c.drawText(nextTxt, nextBtn.centerX() - 5f, nextBtn.centerY() + 2.3f, p);
    }

    private final Rect cloudSrc = new Rect();
    private void drawLandscape(Canvas c, Bitmap image, int w, float top, float bottom, float dx, float dy) {
        if (image == null || image.isRecycled()) return;
        float scale = Math.max((w + 40f) / image.getWidth(), (bottom - top) / image.getHeight());
        float half = image.getWidth() * scale * 0.5f;
        float center = w * 0.5f + dx;
        tmpDst.set(center - half, top + dy, center + half, top + dy + image.getHeight() * scale);
        c.drawBitmap(image, null, tmpDst, bmpPaint);
    }

    private void drawSceneLayers(Canvas c, QuestUiState.CutscenePanel panel, PixelArtAtlas atlas, MapAssetManager mapAssets, EnvironmentAssets env, int worldW, float panX, float panY, long now) {
        // Reuse the HD environment loaded by the map renderer.
        boolean village = panel.backdrop != null && panel.backdrop.startsWith("map_102_");
        Bitmap valley = village && mapAssets != null ? mapAssets.getWorldBitmap("village_sky_valley") : null;
        if (valley != null && !valley.isRecycled()) {
            drawLandscape(c, valley, worldW, 18f, 202f, panX, panY);
        } else {
            boolean memory = "CS_00".equals(cutsceneId);
            int horizon = memory ? 5 : 3;
            env.ensureZoneLoaded(horizon);
            EnvironmentAssets.ZonePack zone = env.getZone(horizon);
            if (env.skyMoon != null && !env.skyMoon.isRecycled()) {
                float mx = worldW * (memory ? 0.32f : 0.76f) + panX * 0.18f;
                tmpDst.set(mx - 48f, 28f, mx + 48f, 124f);
                c.drawBitmap(env.skyMoon, null, tmpDst, bmpPaint);
            }
            if (env.skyClouds != null && !env.skyClouds.isRecycled()) {
                for (int i = 0; i < 3; i++) {
                    float x = (i * 0.38f - 0.07f) * worldW + panX * 0.6f;
                    float y = (i == 1 ? 6f : 19f) + panY;
                    cloudSrc.set(i * 192, 0, (i + 1) * 192, 128);
                    tmpDst.set(x, y, x + 145f, y + 96f);
                    c.drawBitmap(env.skyClouds, cloudSrc, tmpDst, bmpPaint);
                }
            }
            if (zone != null) {
                drawLandscape(c, zone.mountains, worldW, memory ? 46f : 54f, 200f, panX * 0.35f, panY * 0.35f);
            }
            env.ensureZoneLoaded(1);
            drawLandscape(c, env.getZone(1).forest, worldW, memory ? 125f : 91f, memory ? 273f : 239f, panX, panY);
        }

        // Focal real HD sprite per cutscene backdrop
        if (mapAssets != null) {
            if ("flashback_wolf_moon".equals(panel.backdrop) && atlas != null && atlas.bossBloodWolf != null && !atlas.bossBloodWolf.isRecycled()) {
                // Giant wolf silhouette framed against the crimson moon
                tmpDst.set(worldW * 0.5f - 68f + panX * 0.4f, 44f + panY * 0.4f, worldW * 0.5f + 68f + panX * 0.4f, 166f + panY * 0.4f);
                bmpPaint.setAlpha(190);
                c.drawBitmap(atlas.bossBloodWolf, null, tmpDst, bmpPaint);
                bmpPaint.setAlpha(255);
            } else if ("flashback_forge_hands".equals(panel.backdrop)) {
                Bitmap forge = mapAssets.getWorldBitmap("village_forge");
                if (forge != null && !forge.isRecycled()) {
                    tmpDst.set(worldW * 0.5f - 95f + panX * 0.4f, 44f, worldW * 0.5f + 95f + panX * 0.4f, 174f);
                    c.drawBitmap(forge, null, tmpDst, bmpPaint);
                }
            } else if ("map_101_torii".equals(panel.backdrop) || "flashback_rift_flash".equals(panel.backdrop)) {
                Bitmap rift = mapAssets.getWorldBitmap("portal_rift");
                if (rift != null && !rift.isRecycled()) {
                    float pulse = (float) Math.sin(now * 0.008) * 3f;
                    tmpDst.set(worldW * 0.5f - 52f - pulse, 50f - pulse, worldW * 0.5f + 52f + pulse, 166f + pulse);
                    c.drawBitmap(rift, null, tmpDst, bmpPaint);
                }
            } else if ("map_102_dojo".equals(panel.backdrop)) {
                Bitmap dojo = mapAssets.getWorldBitmap("village_dojo");
                if (dojo != null && !dojo.isRecycled()) {
                    tmpDst.set(worldW * 0.5f - 104f + panX * 0.4f, 38f, worldW * 0.5f + 104f + panX * 0.4f, 174f);
                    c.drawBitmap(dojo, null, tmpDst, bmpPaint);
                }
            } else if ("map_102_shop".equals(panel.backdrop)) {
                Bitmap shop = mapAssets.getWorldBitmap("village_shop");
                if (shop != null && !shop.isRecycled()) {
                    tmpDst.set(worldW * 0.5f - 98f + panX * 0.4f, 44f, worldW * 0.5f + 98f + panX * 0.4f, 174f);
                    c.drawBitmap(shop, null, tmpDst, bmpPaint);
                }
            }
        }
    }

    private void drawSpeakerPortrait(Canvas c, String key, PixelArtAtlas atlas, AnimationRegistry animReg,
                                     MapAssetManager mapAssets, RectF frame) {
        tmpDst.set(frame.left + 4.5f, frame.top + 4.5f, frame.right - 4.5f, frame.bottom - 4.5f);
        Bitmap bmp = null;
        if ("hero".equals(key)) {
            if (animReg != null) {
                AnimationRegistry.AnimClip clip = animReg.getClip("hero", "idle");
                if (clip != null && clip.sheet != null && !clip.sheet.isRecycled()) {
                    tmpSrc.set(0, 0, Math.min(clip.frameWidth, clip.sheet.getWidth()), Math.min(clip.frameHeight, clip.sheet.getHeight()));
                    c.drawBitmap(clip.sheet, tmpSrc, tmpDst, bmpPaint);
                    return;
                }
            }
        } else if (mapAssets != null) {
            bmp = mapAssets.getNpcPortrait(key);
        }
        if (bmp == null && "npc".equals(key) && atlas != null) {
            bmp = animReg != null && animReg.npcPortrait != null ? animReg.npcPortrait : atlas.npcElder;
        }
        if (bmp != null && !bmp.isRecycled()) {
            c.drawBitmap(bmp, null, tmpDst, bmpPaint);
        }
    }

    private void drawWrappedText(Canvas c, String text, float x, float y, float maxW, float lineH, int maxLines) {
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
