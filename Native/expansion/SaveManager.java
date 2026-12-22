package local.ns3.expansion;

import android.content.Context;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import org.json.JSONObject;

/**
 * Isolated save system for the Huyet Nguyet expansion (schemaVersion = 2).
 * Uses atomic write (temp -> rename) + .bak.json backup recovery.
 * NEVER touches base game rms_* files!
 */
public final class SaveManager {
    private static final String FILE_NAME = "expansion_huyet_nguyet.json";
    private static final String BACKUP_NAME = "expansion_huyet_nguyet.bak.json";
    private static final String TEMP_NAME = "expansion_huyet_nguyet.tmp";
    public static final int CURRENT_SCHEMA = 4;

    public static final class LoadedSave {
        public int[] fields;
        public String rpgJson;
        public String worldProgressJson;
        public String questJson;
        public int schemaVersion;
    }

    private final Context context;

    public SaveManager(Context ctx) {
        this.context = ctx.getApplicationContext();
    }

    public boolean saveFields(int[] fields) {
        return saveAll(fields, null);
    }

    public boolean saveAll(int[] fields, String rpgJson) {
        return saveAll(fields, rpgJson, null);
    }

    public boolean saveAll(int[] fields, String rpgJson, String worldProgressJson) {
        return saveAll(fields, rpgJson, worldProgressJson, null);
    }

    public boolean saveAll(int[] fields, String rpgJson, String worldProgressJson, String questJson) {
        if (local.ns3.Game.isJourneySaveBlocked() || (UnifiedEconomyBridge.isEnabled() && !UnifiedEconomyBridge.startupRecoverIfEnabled())) {
            android.util.Log.w("HuyetNguyetB3", "Blocked SaveManager.saveAll() while recovery is blocked");
            return false;
        }
        if (fields == null || fields.length < 16) return false;
        try {
            JSONObject root = new JSONObject();
            root.put("schemaVersion", CURRENT_SCHEMA);
            root.put("mapId", fields[1]);
            root.put("playerX", fields[2]);
            root.put("playerY", fields[3]);
            root.put("respawnX", fields[4]);
            root.put("respawnY", fields[5]);
            root.put("level", fields[6]);
            root.put("hp", fields[7]);
            root.put("maxHp", fields[8]);
            root.put("mp", fields[9]);
            root.put("maxMp", fields[10]);
            root.put("exp", fields[11]);
            root.put("money", fields[12]);
            root.put("hpPotions", fields[13]);
            root.put("mpPotions", fields[14]);
            root.put("chestOpened", fields[15] != 0);
            root.put("bossDefeated", fields.length >= 17 && fields[16] != 0);
            root.put("killCount", fields.length >= 18 ? fields[17] : 0);
            if (rpgJson != null && !rpgJson.isEmpty()) {
                root.put("rpg", new JSONObject(rpgJson));
            }
            if (worldProgressJson != null && !worldProgressJson.isEmpty()) {
                root.put("worldProgress", new JSONObject(worldProgressJson));
            }
            if (questJson != null && !questJson.isEmpty()) {
                root.put("questState", new JSONObject(questJson));
            }
            root.put("updatedAtMs", System.currentTimeMillis());

            if (local.ns3.Game.unifiedJourneyEnabled) {
                String activeJid = local.ns3.Game.nativeGetActiveJourneyId();
                if (activeJid == null || activeJid.isEmpty()) {
                    android.util.Log.e("HuyetNguyetB3", "Blocked SaveManager.saveAll(): missing active journeyId");
                    return false;
                }
                root.put("journeyId", activeJid);
                return local.ns3.Game.nativeCommitUnifiedHdSave(root.toString(2));
            }
            byte[] payload = root.toString(2).getBytes(StandardCharsets.UTF_8);
            File dir = context.getFilesDir();
            File mainFile = new File(dir, FILE_NAME);
            File bakFile = new File(dir, BACKUP_NAME);
            File tmpFile = new File(dir, TEMP_NAME);

            try (FileOutputStream fos = new FileOutputStream(tmpFile)) {
                fos.write(payload);
                fos.getFD().sync();
            }

            if (mainFile.exists()) {
                copyFile(mainFile, bakFile);
            }
            if (!tmpFile.renameTo(mainFile)) {
                copyFile(tmpFile, mainFile);
                tmpFile.delete();
            }
            return true;
        } catch (Exception ignored) {
            return false;
        }
    }

    public int[] loadFields() {
        LoadedSave ls = loadAll();
        return ls != null ? ls.fields : null;
    }

    public LoadedSave loadAll() {
        if (local.ns3.Game.isJourneySaveBlocked() || (local.ns3.Game.unifiedJourneyEnabled && !local.ns3.Game.nativeIsActiveJourneyHdInitialized())) {
            android.util.Log.i("HuyetNguyetB3", "SaveManager.loadAll() skipped: active journey has fresh HD state");
            return null;
        }
        File dir = context.getFilesDir();
        LoadedSave res = tryReadAll(new File(dir, FILE_NAME));
        if (res != null) return res;
        return tryReadAll(new File(dir, BACKUP_NAME));
    }

    private LoadedSave tryReadAll(File f) {
        if (!f.exists() || f.length() <= 0 || f.length() > 524288) return null;
        try {
            byte[] raw = readBytes(f);
            String jsonText = new String(raw, StandardCharsets.UTF_8);
            if (local.ns3.Game.unifiedJourneyEnabled && !local.ns3.Game.nativeCanLoadHdSaveForActiveJourney(jsonText)) {
                android.util.Log.w("HuyetNguyetB3", "SaveManager.tryReadAll() rejected foreign/unowned HD save: " + f.getName());
                return null;
            }
            JSONObject root = new JSONObject(jsonText);
            int schema = root.optInt("schemaVersion", 1);
            if (schema < 1 || schema > CURRENT_SCHEMA) return null;

            int[] fields = new int[18];
            fields[0] = schema;
            fields[1] = root.optInt("mapId", 100);
            fields[2] = root.optInt("playerX", 96);
            fields[3] = root.optInt("playerY", 192);
            fields[4] = root.optInt("respawnX", 220);
            fields[5] = root.optInt("respawnY", 192);
            fields[6] = Math.max(1, root.optInt("level", 1));
            fields[7] = Math.max(1, root.optInt("hp", 120));
            fields[8] = Math.max(120, root.optInt("maxHp", 120));
            fields[9] = Math.max(0, root.optInt("mp", 80));
            fields[10] = Math.max(80, root.optInt("maxMp", 80));
            fields[11] = Math.max(0, root.optInt("exp", 0));
            fields[12] = Math.max(0, root.optInt("money", 0));
            fields[13] = Math.max(0, root.optInt("hpPotions", 3));
            fields[14] = Math.max(0, root.optInt("mpPotions", 3));
            fields[15] = root.optBoolean("chestOpened", false) ? 1 : 0;
            fields[16] = root.optBoolean("bossDefeated", false) ? 1 : 0;
            fields[17] = Math.max(0, root.optInt("killCount", 0));

            LoadedSave ls = new LoadedSave();
            ls.fields = fields;
            ls.schemaVersion = schema;
            JSONObject rpgObj = root.optJSONObject("rpg");
            ls.rpgJson = (rpgObj != null) ? rpgObj.toString() : "";
            JSONObject wpObj = root.optJSONObject("worldProgress");
            ls.worldProgressJson = (wpObj != null) ? wpObj.toString() : "";
            JSONObject qObj = root.optJSONObject("questState");
            ls.questJson = (qObj != null) ? qObj.toString() : "";
            return ls;
        } catch (Exception ignored) {
            return null;
        }
    }

    private static byte[] readBytes(File f) throws Exception {
        try (FileInputStream fis = new FileInputStream(f);
             ByteArrayOutputStream bos = new ByteArrayOutputStream()) {
            byte[] buf = new byte[4096];
            int n;
            while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
            return bos.toByteArray();
        }
    }

    private static void copyFile(File src, File dst) throws Exception {
        byte[] data = readBytes(src);
        try (FileOutputStream fos = new FileOutputStream(dst)) {
            fos.write(data);
        }
    }
}
