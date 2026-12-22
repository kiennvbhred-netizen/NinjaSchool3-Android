package local.ns3.expansion;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.KeyEvent;
import java.io.InputStream;

/**
 * Dedicated multi-touch landscape combat controller for the Blood Moon expansion.
 * Leaves base-game Controls.java 100% untouched while preserving the left-side
 * joystick (joyY=106) and providing ergonomic non-overlapping right-side Attack,
 * Jump, Dash, 4 Skill buttons (also bound to keys 1, 3, 7, 9), Interact & Defeat buttons.
 */
public final class CombatControls {
    private static final String ICON_DIR = "expansion/huyet_nguyet/sprites/ui/skills/";

    public final SkillButton btnAttack   = new SkillButton(NativeExpansion.IN_ATTACK,   "",  0f,  false);
    public final SkillButton btnJump     = new SkillButton(NativeExpansion.IN_JUMP,     "",  0f,  false);
    public final SkillButton btnDash     = new SkillButton(NativeExpansion.IN_DASH,     "", 1.2f, false);
    public final SkillButton btnSkill1   = new SkillButton(NativeExpansion.IN_SKILL1,   "1", 4f,  false);
    public final SkillButton btnSkill2   = new SkillButton(NativeExpansion.IN_SKILL2,   "3", 7f,  false);
    public final SkillButton btnSkill3   = new SkillButton(NativeExpansion.IN_SKILL3,   "7", 15f, false);
    public final SkillButton btnSkill4   = new SkillButton(NativeExpansion.IN_SKILL4,   "9", 30f, true);
    public final SkillButton btnInteract = new SkillButton(NativeExpansion.IN_INTERACT, "",  0f,  false);

    private final SkillButton[] allButtons = {
        btnAttack, btnJump, btnDash, btnSkill1, btnSkill2, btnSkill3, btnSkill4, btnInteract
    };

    // Defeat screen buttons
    public final RectF btnRespawnRect = new RectF();
    public final RectF btnExitBaseRect = new RectF();

    private int keyMask = 0;
    private int latchedTaps = 0;
    private boolean iconsLoaded = false;
    private int lastWorldW = -1;

    public void loadIcons(Context ctx) {
        if (iconsLoaded) return;
        btnAttack.icon   = decode(ctx, ICON_DIR + "icon_attack.png");
        btnJump.icon     = decode(ctx, ICON_DIR + "icon_jump.png");
        btnDash.icon     = decode(ctx, ICON_DIR + "icon_dash.png");
        btnSkill1.icon   = decode(ctx, ICON_DIR + "icon_loi_dinh.png");
        btnSkill2.icon   = decode(ctx, ICON_DIR + "icon_hoa_long.png");
        btnSkill3.icon   = decode(ctx, ICON_DIR + "icon_phan_than.png");
        btnSkill4.icon   = decode(ctx, ICON_DIR + "icon_huyet_nguyet.png");
        btnInteract.icon = decode(ctx, ICON_DIR + "icon_interact.png");
        iconsLoaded = true;
    }

    public void release() {
        for (SkillButton b : allButtons) {
            if (b.icon != null && !b.icon.isRecycled()) b.icon.recycle();
            b.icon = null;
        }
        iconsLoaded = false;
        cancelAll();
    }

    private Bitmap decode(Context ctx, String path) {
        try (InputStream in = ctx.getAssets().open(path)) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inScaled = false;
            return BitmapFactory.decodeStream(in, null, opt);
        } catch (Exception ignored) {
            return null;
        }
    }

    public void layout(int w) {
        if (w == lastWorldW) return;
        lastWorldW = w;
        // Ergonomic non-overlapping right-side arc (logical height = 240)
        // 4.0BK Fix1 (BUG-40BK-05): Compact horizontal cluster on 16:9 (w <= 460) to clear Map 101 Lao Moc Su
        if (w <= 460) {
            btnAttack.setBounds(w - 28f, 202f, 20f);
            btnJump.setBounds(w - 66f, 212f, 14.5f);
            btnDash.setBounds(w - 66f, 176f, 14.0f);

            btnSkill1.setBounds(w - 98f, 212f, 13.0f);  // Key 1: Loi Dinh Tram (left edge = w - 111 = 316)
            btnSkill2.setBounds(w - 98f, 178f, 13.0f);  // Key 3: Hoa Long Kiem
            btnSkill3.setBounds(w - 66f, 140f, 13.0f);  // Key 7: Anh Phan Than
            btnSkill4.setBounds(w - 28f, 154f, 15.5f);  // Key 9: Huyet Nguyet Tram (Ultimate)
            btnInteract.setBounds(w - 28f, 112f, 13.5f);
        } else {
            btnAttack.setBounds(w - 34f, 198f, 23f);
            btnJump.setBounds(w - 82f, 208f, 17f);
            btnDash.setBounds(w - 82f, 166f, 16f);

            btnSkill1.setBounds(w - 122f, 208f, 14.5f); // Key 1: Loi Dinh Tram
            btnSkill2.setBounds(w - 122f, 170f, 14.5f); // Key 3: Hoa Long Kiem
            btnSkill3.setBounds(w - 82f,  126f, 14.5f); // Key 7: Anh Phan Than
            btnSkill4.setBounds(w - 34f,  146f, 17.5f); // Key 9: Huyet Nguyet Tram (Ultimate)
            btnInteract.setBounds(w - 34f, 102f, 15f);
        }

        // Defeat overlay buttons
        float cx = w * 0.5f;
        btnRespawnRect.set(cx - 108f, 136f, cx - 8f, 166f);
        btnExitBaseRect.set(cx + 8f, 136f, cx + 108f, 166f);
    }

    public void cancelAll() {
        for (SkillButton b : allButtons) {
            b.pointerId = -1;
            b.pressed = false;
        }
        keyMask = 0;
        latchedTaps = 0;
    }

    /**
     * Handle right-side combat button touch. Returns true if consumed so left joystick
     * does not steal right-side presses (full multi-touch supported!).
     */
    public boolean onTouch(int pointerId, float lx, float ly, boolean down, boolean up, boolean interactVisible) {
        if (up) {
            boolean consumed = false;
            for (SkillButton b : allButtons) {
                if (b.pointerId == pointerId) {
                    b.pointerId = -1;
                    b.pressed = false;
                    consumed = true;
                }
            }
            return consumed;
        }
        if (down) {
            for (SkillButton b : allButtons) {
                if (b == btnInteract && !interactVisible) continue;
                if (b.hitTest(lx, ly)) {
                    b.pointerId = pointerId;
                    b.pressed = true;
                    latchedTaps |= b.inputBit;
                    return true;
                }
            }
            return false;
        }
        // Move event: keep owned pointer bound
        for (SkillButton b : allButtons) {
            if (b.pointerId == pointerId) {
                b.pressed = b.hitTest(lx, ly);
                return true;
            }
        }
        return false;
    }

    /** Direct hardware/emulator key support: 1=Skill1, 3=Skill2, 7=Skill3, 9=Skill4, Shift/K=Dash */
    public boolean onKey(int keyCode, boolean down) {
        int bit = 0;
        if (keyCode == KeyEvent.KEYCODE_1 || keyCode == KeyEvent.KEYCODE_NUMPAD_1) bit = NativeExpansion.IN_SKILL1;
        else if (keyCode == KeyEvent.KEYCODE_3 || keyCode == KeyEvent.KEYCODE_NUMPAD_3) bit = NativeExpansion.IN_SKILL2;
        else if (keyCode == KeyEvent.KEYCODE_7 || keyCode == KeyEvent.KEYCODE_NUMPAD_7) bit = NativeExpansion.IN_SKILL3;
        else if (keyCode == KeyEvent.KEYCODE_9 || keyCode == KeyEvent.KEYCODE_NUMPAD_9) bit = NativeExpansion.IN_SKILL4;
        else if (keyCode == KeyEvent.KEYCODE_SHIFT_LEFT || keyCode == KeyEvent.KEYCODE_K) bit = NativeExpansion.IN_DASH;
        else if (keyCode == KeyEvent.KEYCODE_J) bit = NativeExpansion.IN_ATTACK;
        else if (keyCode == KeyEvent.KEYCODE_SPACE) bit = NativeExpansion.IN_JUMP;
        if (bit == 0) return false;
        if (down) {
            keyMask |= bit;
            latchedTaps |= bit;
        } else {
            keyMask &= ~bit;
        }
        return true;
    }

    public int pollMask() {
        int m = keyMask | latchedTaps;
        latchedTaps = 0;
        for (SkillButton b : allButtons) {
            if (b.pressed) m |= b.inputBit;
        }
        return m;
    }

    public void render(Canvas c, Paint p, Paint pxPaint, int w, int[] r, long nowMs) {
        layout(w);
        int curMp = r[6];
        int curRage = r[25];
        int interactHint = r[18];
        int dashCd = r[32];
        int s1Cd = r[33], s2Cd = r[34], s3Cd = r[35], s4Cd = r[36];
        int s1Mp = r[37], s2Mp = r[38], s3Mp = r[39], s4Mp = r[40];

        btnAttack.draw(c, p, pxPaint, 0, 0, curMp, curRage, nowMs);
        btnJump.draw(c, p, pxPaint, 0, 0, curMp, curRage, nowMs);
        btnDash.draw(c, p, pxPaint, dashCd, 0, curMp, curRage, nowMs);
        btnSkill1.draw(c, p, pxPaint, s1Cd, s1Mp, curMp, curRage, nowMs);
        btnSkill2.draw(c, p, pxPaint, s2Cd, s2Mp, curMp, curRage, nowMs);
        btnSkill3.draw(c, p, pxPaint, s3Cd, s3Mp, curMp, curRage, nowMs);
        btnSkill4.draw(c, p, pxPaint, s4Cd, s4Mp, curMp, curRage, nowMs);
        if (interactHint > 0) {
            btnInteract.draw(c, p, pxPaint, 0, 0, curMp, curRage, nowMs);
        }
    }
}
