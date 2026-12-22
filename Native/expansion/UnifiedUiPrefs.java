package local.ns3.expansion;

import android.content.Context;
import android.content.SharedPreferences;

/**
 * 4.0I Unified UI Preferences (Java 8).
 * Persists UI/display/audio/control customization cleanly in SharedPreferences
 * WITHOUT touching character save data, RMS, or 4.0B3 journey files.
 */
public final class UnifiedUiPrefs {
    private static final String PREF_NAME = "ns3_unified_ui_40i";

    public boolean hdMode = true;
    public int sfxVolume = 85;        // 0..100
    public int bgmVolume = 75;        // 0..100
    public int graphicsQuality = 1;   // 0=Thấp, 1=Trung bình, 2=Cao
    public boolean vfxEnabled = true;
    public int hudOpacityPct = 92;    // 50..100
    public int controlScalePct = 100; // 85..120

    public void load(Context ctx) {
        if (ctx == null) return;
        SharedPreferences sp = ctx.getSharedPreferences(PREF_NAME, Context.MODE_PRIVATE);
        hdMode = sp.getBoolean("hdMode", true);
        sfxVolume = clamp(sp.getInt("sfxVolume", 85), 0, 100);
        bgmVolume = clamp(sp.getInt("bgmVolume", 75), 0, 100);
        graphicsQuality = clamp(sp.getInt("graphicsQuality", 1), 0, 2);
        vfxEnabled = sp.getBoolean("vfxEnabled", true);
        hudOpacityPct = clamp(sp.getInt("hudOpacityPct", 92), 50, 100);
        controlScalePct = clamp(sp.getInt("controlScalePct", 100), 85, 120);
    }

    public void save(Context ctx) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREF_NAME, Context.MODE_PRIVATE).edit()
                .putBoolean("hdMode", hdMode)
                .putInt("sfxVolume", clamp(sfxVolume, 0, 100))
                .putInt("bgmVolume", clamp(bgmVolume, 0, 100))
                .putInt("graphicsQuality", clamp(graphicsQuality, 0, 2))
                .putBoolean("vfxEnabled", vfxEnabled)
                .putInt("hudOpacityPct", clamp(hudOpacityPct, 50, 100))
                .putInt("controlScalePct", clamp(controlScalePct, 85, 120))
                .apply();
    }

    public void restoreDefaults(Context ctx) {
        hdMode = true;
        sfxVolume = 85;
        bgmVolume = 75;
        graphicsQuality = 1;
        vfxEnabled = true;
        hudOpacityPct = 92;
        controlScalePct = 100;
        save(ctx);
    }

    private static int clamp(int v, int lo, int hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }
}
