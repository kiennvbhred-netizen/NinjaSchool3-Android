package local.ns3.expansion;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Runtime Java view-model for the 3.6C Story & Quest System (extensible to 93 quests).
 * Parses C++ engine snapshots plus dialogues_36c.json and cutscenes_36c.json.
 */
public final class QuestUiState {

    public static final class StepInfo {
        public String stepId = "";
        public String action = "";
        public int progress = 0;
        public int target = 1;
        public boolean optional = false;
        public String deliveryNpcId = "";
        public String deliveryItemId = "";
        public int deliveryQty = 0;
        public int haveQty = 0;

        public boolean isDone() {
            return progress >= target;
        }
    }

    public static final class RewardItemInfo {
        public String itemId = "";
        public int qty = 1;
    }

    public static final class QuestInfo {
        public String id = "";
        public String type = "MAIN";
        public String name = "";
        public String chapter = "";
        public String arc = "";
        public String giver = "";
        public int mapId = 0;
        public String state = "LOCKED";
        public boolean rewardClaimed = false;
        public String hudText = "";
        public String journalActive = "";
        public String journalCompleted = "";
        public String dialogueId = "";
        public int rewardXu = 0;
        public final List<RewardItemInfo> rewardItems = new ArrayList<RewardItemInfo>();
        public final List<StepInfo> steps = new ArrayList<StepInfo>();
    }

    public static final class DialogueLine {
        public String speaker = "";
        public String line = "";
        public String portraitKey = "npc";
        public String expression = "calm";
    }

    public static final class DialogueSet {
        public final List<DialogueLine> accept = new ArrayList<DialogueLine>();
        public final List<DialogueLine> inProgress = new ArrayList<DialogueLine>();
        public final List<DialogueLine> turnIn = new ArrayList<DialogueLine>();
    }

    public static final class CutscenePanel {
        public String backdrop = "";
        public String artKey = "";
        public String requireFlag = "";
        public String mood = "blood_dusk";
        public String speaker = "";
        public String portrait = "narrator";
        public String expression = "calm";
        public String cameraPan = "hold";
        public float durationSec = 4.0f;
        public String line = "";
    }

    public static final class CutsceneScript {
        public String id = "";
        public String name = "";
        public int mapId = 0;
        public boolean skippable = true;
        public final List<CutscenePanel> panels = new ArrayList<CutscenePanel>();
    }

    public int currentMapId = 101;
    public String pendingCutsceneId = "";
    public String trackedQuestId = "";
    public final Map<String, Boolean> flags = new HashMap<String, Boolean>();
    public final List<QuestInfo> quests = new ArrayList<QuestInfo>();
    public final Map<String, DialogueSet> dialogues = new HashMap<String, DialogueSet>();
    public final Map<String, String> speakerPortraits = new HashMap<String, String>();
    public final Map<String, CutsceneScript> cutscenes = new HashMap<String, CutsceneScript>();

    public void loadStaticAssets(String dialoguesJson, String cutscenesJson) {
        dialogues.clear();
        speakerPortraits.clear();
        cutscenes.clear();
        appendStaticAssets(dialoguesJson, cutscenesJson);
    }

    public void appendStaticAssets(String dialoguesJson, String cutscenesJson) {
        try {
            if (dialoguesJson != null && !dialoguesJson.isEmpty()) {
                JSONObject root = new JSONObject(dialoguesJson);
                JSONObject sp = root.optJSONObject("speakerPortraits");
                if (sp != null) {
                    JSONArray names = sp.names();
                    if (names != null) {
                        for (int i = 0; i < names.length(); i++) {
                            String k = names.optString(i);
                            speakerPortraits.put(k, sp.optString(k, "npc"));
                        }
                    }
                }
                JSONObject dlgs = root.optJSONObject("dialogues");
                if (dlgs != null) {
                    JSONArray keys = dlgs.names();
                    if (keys != null) {
                        for (int i = 0; i < keys.length(); i++) {
                            String did = keys.optString(i);
                            JSONObject dObj = dlgs.optJSONObject(did);
                            if (dObj == null) continue;
                            DialogueSet ds = new DialogueSet();
                            parseLines(dObj.optJSONArray("accept"), ds.accept);
                            parseLines(dObj.optJSONArray("inProgress"), ds.inProgress);
                            parseLines(dObj.optJSONArray("turnIn"), ds.turnIn);
                            dialogues.put(did, ds);
                        }
                    }
                }
            }
        } catch (Exception ignored) {}

        try {
            if (cutscenesJson != null && !cutscenesJson.isEmpty()) {
                JSONObject root = new JSONObject(cutscenesJson);
                JSONArray arr = root.optJSONArray("cutscenes");
                if (arr != null) {
                    for (int i = 0; i < arr.length(); i++) {
                        JSONObject cObj = arr.optJSONObject(i);
                        if (cObj == null) continue;
                        CutsceneScript cs = new CutsceneScript();
                        cs.id = cObj.optString("id", "");
                        cs.name = cObj.optString("name", "");
                        cs.mapId = cObj.optInt("mapId", 101);
                        cs.skippable = cObj.optBoolean("skippable", true);
                        JSONArray panels = cObj.optJSONArray("panels");
                        if (panels != null) {
                            for (int j = 0; j < panels.length(); j++) {
                                JSONObject pObj = panels.optJSONObject(j);
                                if (pObj == null) continue;
                                CutscenePanel cp = new CutscenePanel();
                                cp.backdrop = pObj.optString("backdrop", "");
                                cp.artKey = pObj.optString("artKey", "");
                                cp.requireFlag = pObj.optString("requireFlag", "");
                                cp.mood = pObj.optString("mood", "blood_dusk");
                                cp.speaker = pObj.optString("speaker", "");
                                cp.portrait = pObj.optString("portrait", "narrator");
                                cp.expression = pObj.optString("expression", "calm");
                                cp.cameraPan = pObj.optString("cameraPan", "hold");
                                cp.durationSec = (float) pObj.optDouble("durationSec", 4.0);
                                cp.line = pObj.optString("line", "");
                                cs.panels.add(cp);
                            }
                        }
                        if (!cs.id.isEmpty()) cutscenes.put(cs.id, cs);
                    }
                }
            }
        } catch (Exception ignored) {}
    }

    private void parseLines(JSONArray arr, List<DialogueLine> out) {
        if (arr == null) return;
        for (int i = 0; i < arr.length(); i++) {
            JSONObject o = arr.optJSONObject(i);
            if (o == null) continue;
            DialogueLine dl = new DialogueLine();
            dl.speaker = o.optString("speaker", "");
            dl.line = o.optString("line", "");
            dl.portraitKey = resolvePortrait(dl.speaker);
            dl.expression = inferExpression(dl.speaker, dl.line);
            out.add(dl);
        }
    }

    public String resolvePortrait(String speaker) {
        if (speaker == null) return "npc";
        String key = speakerPortraits.get(speaker);
        if (key != null) return key;
        if (speaker.contains("Hakuro")) return "npc_hakuro";
        if (speaker.contains("Tuyết Phong")) return "npc_blizzard";
        if (speaker.contains("Genzo")) return "npc_genzo";
        if (speaker.contains("Haru")) return "npc_haru";
        if (speaker.contains("Hayate")) return "npc_hayate";
        if (speaker.contains("Tetsuya")) return "npc_tetsuya";
        if (speaker.contains("Akane")) return "npc_akane";
        if (speaker.contains("Mizuki")) return "npc_mizuki";
        if (speaker.contains("Kaito")) return "npc_kaito";
        if (speaker.contains("Mộc Sư")) return "npc";
        if (speaker.contains("Nhân vật chính")) return "hero";
        if (speaker.contains("Hồi tưởng")) return "mystery";
        return "narrator";
    }

    private static String inferExpression(String speaker, String line) {
        if (line == null) return "calm";
        if (line.contains("Á!") || line.contains("suýt tắt")) return "startled";
        if (line.contains("!") && speaker != null && speaker.contains("Haru")) return "cheerful";
        if (line.contains("!") && speaker != null && speaker.contains("Akane")) return "bright";
        if (line.contains("dấu triện") || line.contains("kiếm nhẫn giả")) return "focused";
        if (line.contains("Xin lỗi") || line.contains("đau")) return "sorrow";
        return "calm";
    }

    public void syncFromNative() {
        String raw = NativeExpansion.nativeGetQuestUiSnapshotJson();
        if (raw == null || raw.isEmpty()) return;
        try {
            JSONObject root = new JSONObject(raw);
            currentMapId = root.optInt("currentMapId", currentMapId);
            pendingCutsceneId = root.optString("pendingCutsceneId", "");
            trackedQuestId = root.optString("trackedQuestId", "");
            flags.clear();
            JSONObject fl = root.optJSONObject("flags");
            if (fl != null) {
                JSONArray names = fl.names();
                if (names != null) {
                    for (int i = 0; i < names.length(); i++) {
                        String k = names.optString(i);
                        flags.put(k, fl.optBoolean(k, false));
                    }
                }
            }
            quests.clear();
            JSONArray qArr = root.optJSONArray("quests");
            if (qArr != null) {
                for (int i = 0; i < qArr.length(); i++) {
                    JSONObject qo = qArr.optJSONObject(i);
                    if (qo == null) continue;
                    QuestInfo q = new QuestInfo();
                    q.id = qo.optString("id", "");
                    q.type = qo.optString("type", "MAIN");
                    q.name = qo.optString("name", "");
                    q.chapter = qo.optString("chapter", "");
                    q.arc = qo.optString("arc", "");
                    q.giver = qo.optString("giver", "");
                    q.mapId = qo.optInt("mapId", 0);
                    q.state = qo.optString("state", "LOCKED");
                    q.rewardClaimed = qo.optBoolean("rewardClaimed", false);
                    q.hudText = qo.optString("hudText", "");
                    q.journalActive = qo.optString("journalActive", "");
                    q.journalCompleted = qo.optString("journalCompleted", "");
                    q.dialogueId = qo.optString("dialogueId", "");
                    q.rewardXu = qo.optInt("rewardXu", 0);
                    JSONArray rArr = qo.optJSONArray("rewardItems");
                    if (rArr != null) {
                        for (int j = 0; j < rArr.length(); j++) {
                            JSONObject ro = rArr.optJSONObject(j);
                            if (ro == null) continue;
                            RewardItemInfo ri = new RewardItemInfo();
                            ri.itemId = ro.optString("itemId", "");
                            ri.qty = ro.optInt("qty", 1);
                            q.rewardItems.add(ri);
                        }
                    }
                    JSONArray sArr = qo.optJSONArray("steps");
                    if (sArr != null) {
                        for (int j = 0; j < sArr.length(); j++) {
                            JSONObject so = sArr.optJSONObject(j);
                            if (so == null) continue;
                            StepInfo st = new StepInfo();
                            st.stepId = so.optString("stepId", "");
                            st.action = so.optString("action", "");
                            st.progress = so.optInt("progress", 0);
                            st.target = Math.max(1, so.optInt("target", 1));
                            st.optional = so.optBoolean("optional", false);
                            st.deliveryNpcId = so.optString("deliveryNpcId", "");
                            st.deliveryItemId = so.optString("deliveryItemId", "");
                            st.deliveryQty = so.optInt("deliveryQty", 0);
                            st.haveQty = so.optInt("haveQty", 0);
                            q.steps.add(st);
                        }
                    }
                    quests.add(q);
                }
            }
        } catch (Exception ignored) {}
    }

    public QuestInfo findQuest(String qid) {
        if (qid == null) return null;
        for (int i = 0; i < quests.size(); i++) {
            if (qid.equals(quests.get(i).id)) return quests.get(i);
        }
        return null;
    }

    public QuestInfo getTrackedQuest() {
        QuestInfo q = findQuest(trackedQuestId);
        if (q != null && !"LOCKED".equals(q.state) && !"COMPLETED".equals(q.state)) return q;
        for (int i = 0; i < quests.size(); i++) {
            QuestInfo cand = quests.get(i);
            if ("READY_TO_TURN_IN".equals(cand.state) || "ACTIVE".equals(cand.state) || "AVAILABLE".equals(cand.state)) {
                return cand;
            }
        }
        return null;
    }

    public int countReadyToTurnIn() {
        int c = 0;
        for (int i = 0; i < quests.size(); i++) {
            if ("READY_TO_TURN_IN".equals(quests.get(i).state)) c++;
        }
        return c;
    }

    public QuestInfo findBestQuestForNpc(String npcId) {
        if (npcId == null || npcId.isEmpty()) return null;
        // Priority: READY_TO_TURN_IN -> ACTIVE (delivery or interact) -> AVAILABLE
        for (int pass = 0; pass < 3; pass++) {
            for (int i = 0; i < quests.size(); i++) {
                QuestInfo q = quests.get(i);
                boolean matchesNpc = npcId.equals(q.giver);
                if (!matchesNpc) {
                    for (int s = 0; s < q.steps.size(); s++) {
                        if (npcId.equals(q.steps.get(s).deliveryNpcId)) {
                            matchesNpc = true;
                            break;
                        }
                    }
                }
                if (!matchesNpc) continue;
                if (pass == 0 && "READY_TO_TURN_IN".equals(q.state)) return q;
                if (pass == 1 && "ACTIVE".equals(q.state)) return q;
                if (pass == 2 && "AVAILABLE".equals(q.state)) return q;
            }
        }
        return null;
    }

    public static String friendlyItemName(String itemId) {
        if ("pot_hp_small".equals(itemId)) return "Bình HP nhỏ";
        if ("pot_mp_small".equals(itemId)) return "Bình MP nhỏ";
        if ("pot_hp_large".equals(itemId)) return "Bình HP lớn";
        if ("pot_mp_large".equals(itemId)) return "Bình MP lớn";
        if ("mat_blood_stone".equals(itemId)) return "Huyết Thạch";
        if ("mat_wisp_essence".equals(itemId)) return "Tinh Hoa Sương Độc";
        if ("qst_scout_armband".equals(itemId)) return "Mảnh Băng Tay Trinh Sát";
        return itemId;
    }
}
