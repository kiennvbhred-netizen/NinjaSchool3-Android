package local.ns3.expansion;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

/**
 * 4.0I Unified HUD Renderer (Java 8 Android Canvas, logical 240p landscape).
 * Matches Reference/Menu/hud16.png & hud20.png across BOTH Ninja School 3 & Huyet Nguyet HD:
 * - Top-Left:  HP / MP / Rage + Level + compact status badges (x=4..134, y=4..47)
 * - Top-Right: Single Menu button + Quick HP & MP potions with real counts (x=vw-130..vw-4, y=4..38)
 * - Top-Center: Boss HUD when in combat OR transient map name banner (x=138..vw-138, y=4..34 — zero overlap!)
 * - Bottom-Left: Low thumb-friendly joystick (y >= 152, never floating in mid-screen)
 * - Bottom-Right: Attack, Jump, Dash, 4 Skills (1/3/7/9), contextual Interact button
 */
public final class UnifiedUiHud {
    public static final int HIT_NONE = 0;
    public static final int HIT_MENU = 1;
    public static final int HIT_POTION_HP = 2;
    public static final int HIT_POTION_MP = 3;
    public static final int HIT_INTERACT = 4;

    private final RectF heroFrame = new RectF();
    private final RectF barTmp = new RectF();
    private final RectF menuBtn = new RectF();
    private final RectF potHpBtn = new RectF();
    private final RectF potMpBtn = new RectF();
    private final RectF bossFrame = new RectF();
    private final RectF mapBannerRect = new RectF();
    private final RectF interactBtn = new RectF();
    private final RectF joyRingRect = new RectF();
    private final RectF joyKnobRect = new RectF();

    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint countPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public UnifiedUiHud() {
        p.setStyle(Paint.Style.FILL);
        textPaint.setTypeface(Typeface.DEFAULT_BOLD);
        countPaint.setTypeface(Typeface.DEFAULT_BOLD);
        countPaint.setTextAlign(Paint.Align.CENTER);
        countPaint.setTextSize(6.6f);
    }

    public void layout(int vw, int vh, float scalePct) {
        float sc = Math.max(0.85f, Math.min(1.20f, scalePct / 100f));
        float potSize = 26f * sc;
        float rightEdge = vw - 6f;

        // Top-Right: MP potion, HP potion, single Menu button
        potMpBtn.set(rightEdge - potSize, 6f, rightEdge, 6f + potSize);
        potHpBtn.set(potMpBtn.left - 5f - potSize, 6f, potMpBtn.left - 5f, 6f + potSize);
        float menuW = 56f * sc;
        menuBtn.set(potHpBtn.left - 6f - menuW, 6f, potHpBtn.left - 6f, 6f + potSize);

        // Top-Left: Hero HP/MP/Rage frame
        heroFrame.set(4f, 4f, 134f, 47f);

        // Top-Center: Safe band strictly between Top-Left (134) and Top-Right (menuBtn.left)
        // 4.0BK Fix1 (BUG-40BK-05): Keep >= 10px breathing gap from Hero frame ("NỘ 0%") at 1280x720
        float safeL = Math.max(144f, (vw - 164f) * 0.5f);
        float safeR = Math.min(menuBtn.left - 6f, safeL + 164f);
        if (safeR < safeL + 106f) {
            safeL = 142f;
            safeR = Math.max(safeL + 96f, menuBtn.left - 4f);
        }
        bossFrame.set(safeL, 4f, safeR, 34f);
        mapBannerRect.set(safeL + 8f, 6f, safeR - 8f, 25f);

        // Contextual Interact button sits cleanly above right action cluster without blocking Hero
        interactBtn.set(vw - 196f, vh - 78f, vw - 122f, vh - 58f);
    }

    public void draw(Canvas c, int vw, int vh, UnifiedUiAdapter.HudSnapshot snap, UnifiedUiPrefs prefs,
                     float joyX, float joyY, float joyDx, float joyDy, boolean joyActive) {
        if (c == null || snap == null) return;
        int hudAlpha = (prefs != null) ? Math.round(255f * (prefs.hudOpacityPct / 100f)) : 240;
        layout(vw, vh, prefs != null ? prefs.controlScalePct : 100f);
        UiArtKit kit = UiArtKit.shared();

        // 1. Top-Left Hero Status Frame (HP / MP / Rage / Level)
        if (kit.isReady()) {
            kit.drawRegion(c, "hud_hero_frame", heroFrame, hudAlpha);
        } else {
            p.setColor(0xCC120B16);
            c.drawRoundRect(heroFrame, 5f, 5f, p);
        }
        textPaint.setTextAlign(Paint.Align.LEFT);
        textPaint.setTextSize(7.1f);
        textPaint.setColor(0xFFF5E6C8);
        c.drawText("LV." + snap.level + "  HP " + snap.hp + "/" + snap.maxHp, 22f, 12.2f, textPaint);

        drawBar(c, kit, "bar_fill_hp", 20f, 16.5f, 106f, 6.0f, snap.hp / (float) Math.max(1, snap.maxHp), 0xFFDC2626, hudAlpha);
        drawBar(c, kit, "bar_fill_mp", 20f, 24.5f, 106f, 5.2f, snap.mp / (float) Math.max(1, snap.maxMp), 0xFF38BDF8, hudAlpha);
        if (snap.rageUnlocked) {
            drawBar(c, kit, "bar_fill_rage", 20f, 32.0f, 106f, 4.8f, snap.rage / 100f, 0xFFF59E0B, hudAlpha);
            textPaint.setTextAlign(Paint.Align.RIGHT);
            textPaint.setTextSize(6.0f);
            textPaint.setColor(0xFFFDE68A);
            c.drawText("NỘ " + snap.rage + "%", 121.0f, 42.8f, textPaint);
        } else {
            float expRatio = snap.exp / (float) Math.max(1, snap.expNext);
            drawBar(c, kit, "bar_fill_rage", 20f, 32.0f, 106f, 4.8f, expRatio, 0xFFEAB308, hudAlpha);
            textPaint.setTextAlign(Paint.Align.RIGHT);
            textPaint.setTextSize(5.8f);
            textPaint.setColor(0xFFFDE68A);
            int expPct = Math.max(0, Math.min(100, Math.round(expRatio * 100f)));
            c.drawText("EXP " + expPct + "%", 121.0f, 42.8f, textPaint);
        }

        // 2. Top-Right: Single Menu Button + Quick HP/MP Potions with real counts
        if (kit.isReady()) {
            kit.drawTab(c, menuBtn, false);
            kit.drawIconFit(c, "ico_settings", menuBtn.left + 12f, menuBtn.centerY(), 15f, hudAlpha);
        } else {
            p.setColor(0xD81D2130);
            c.drawRoundRect(menuBtn, 5f, 5f, p);
        }
        textPaint.setTextAlign(Paint.Align.LEFT);
        textPaint.setTextSize(8.2f);
        textPaint.setColor(0xFFFFEBC0);
        c.drawText("Menu", menuBtn.left + 23f, menuBtn.centerY() + 2.8f, textPaint);

        drawQuickPotion(c, kit, potHpBtn, "ico_pot_hp", snap.hpPotionCount, hudAlpha);
        drawQuickPotion(c, kit, potMpBtn, "ico_pot_mp", snap.mpPotionCount, hudAlpha);

        // 3. Top-Center: Boss HUD (priority) OR transient Map Name Banner (strictly never overlapping)
        if (snap.bossActive && snap.bossMaxHp > 0) {
            if (kit.isReady()) {
                kit.drawRegion(c, "hud_boss_frame", bossFrame, hudAlpha);
            } else {
                p.setColor(0xD81C0E16);
                c.drawRoundRect(bossFrame, 5f, 5f, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(7.0f);
            textPaint.setColor(0xFFFFE4A0);
            textPaint.setShadowLayer(1.2f, 0f, 0.5f, 0xFF180C08);
            c.drawText(snap.bossNameVi + " · P" + snap.bossPhase, bossFrame.centerX(), bossFrame.top + 14f, textPaint);
            textPaint.clearShadowLayer();
            drawBar(c, kit, "bar_fill_hp", bossFrame.left + 10f, bossFrame.top + 17f,
                    bossFrame.width() - 20f, 6.2f, snap.bossHp / (float) snap.bossMaxHp, 0xFFDC2626, hudAlpha);
        } else if (snap.mapBannerAlpha > 8 && snap.mapNameVi != null && !snap.mapNameVi.isEmpty()) {
            if (kit.isReady()) {
                kit.drawNameplate(c, mapBannerRect);
            } else {
                p.setColor(0xCC140E1A);
                c.drawRoundRect(mapBannerRect, 5f, 5f, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(7.4f);
            textPaint.setColor(0xFFFFF1D0);
            c.drawText(snap.mapNameVi, mapBannerRect.centerX(), mapBannerRect.centerY() + 2.6f, textPaint);
        } else if (snap.recoveryBlocked) {
            // BUG-PORTAL14-01: Compact Link Quest tracker sits strictly in top-center safe band (clear of Menu & HP/MP potions)
            if (kit.isReady()) {
                kit.drawNameplate(c, mapBannerRect);
            } else {
                p.setColor(snap.recoveryBlocked ? 0xDD6A1111 : 0xCC1A1320);
                c.drawRoundRect(mapBannerRect, 5f, 5f, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(7.0f);
            textPaint.setColor(snap.recoveryBlocked ? 0xFFFCA5A5 : 0xFFFFE6B5);
            String linkTxt = "Không thể khôi phục lưu";
            c.drawText(linkTxt, mapBannerRect.centerX(), mapBannerRect.centerY() + 2.5f, textPaint);
        }

        // 4. Bottom-Left: Low Thumb-Friendly Joystick (clamped low, y >= 152)
        float clampedJoyY = Math.max(176f, Math.min(vh - 38f, joyY));
        float clampedJoyX = (vw <= 450) ? Math.max(40f, Math.min(72f, joyX)) : Math.max(44f, Math.min(82f, joyX));
        float baseRing = (vw <= 450) ? 32f : 36f;
        float baseKnob = (vw <= 450) ? 14.0f : 15.5f;
        float ringR = baseRing * ((prefs != null ? prefs.controlScalePct : 100f) / 100f);
        float knobR = baseKnob * ((prefs != null ? prefs.controlScalePct : 100f) / 100f);
        joyRingRect.set(clampedJoyX - ringR, clampedJoyY - ringR, clampedJoyX + ringR, clampedJoyY + ringR);
        joyKnobRect.set(clampedJoyX + joyDx - knobR, clampedJoyY + joyDy - knobR,
                clampedJoyX + joyDx + knobR, clampedJoyY + joyDy + knobR);
        if (kit.isReady()) {
            kit.drawRegion(c, "joy_ring", joyRingRect, joyActive ? hudAlpha : Math.round(hudAlpha * 0.8f));
            kit.drawRegion(c, "joy_knob", joyKnobRect, joyActive ? 252 : Math.round(hudAlpha * 0.9f));
        }

        if (snap.worldMode == UnifiedUiAdapter.WORLD_ORIGINAL_NS3 && vw>460)
            interactBtn.offset(-26f,0);
        // 5. Contextual Interact Button (only when near NPC/Portal/Chest/Mechanism)
        if (snap.interactVisible && snap.interactLabelVi != null && !snap.interactLabelVi.isEmpty()) {
            if (kit.isReady()) {
                kit.drawNameplate(c, interactBtn);
            } else {
                p.setColor(0xDC1B1424);
                c.drawRoundRect(interactBtn, 5f, 5f, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(7.0f);
            textPaint.setColor(0xFFFFF1D0);
            c.drawText(snap.interactLabelVi, interactBtn.centerX(), interactBtn.centerY() + 2.4f, textPaint);
        }
    }

    private void drawQuickPotion(Canvas c, UiArtKit kit, RectF dst, String iconKey, int qty, int alpha) {
        if (kit.isReady()) {
            kit.drawRegion(c, "btn_round_frame", dst, alpha);
            kit.drawIconFit(c, iconKey, dst.centerX(), dst.centerY(), dst.width() * 0.62f, qty > 0 ? alpha : 110);
        } else {
            p.setColor(0xCC1E1826);
            c.drawOval(dst, p);
        }
        p.setColor(0xCC0D0710);
        barTmp.set(dst.right - 13f, dst.bottom - 9f, dst.right + 1f, dst.bottom + 1f);
        c.drawRoundRect(barTmp, 3f, 3f, p);
        countPaint.setColor(qty > 0 ? 0xFFFFFBEB : 0xFF94A3B8);
        c.drawText(String.valueOf(Math.max(0, qty)), barTmp.centerX(), barTmp.bottom - 1.8f, countPaint);
    }

    private void drawBar(Canvas c, UiArtKit kit, String key, float x, float y, float w, float h,
                         float ratio, int fallbackCol, int alpha) {
        float r = Math.max(0f, Math.min(1f, ratio));
        barTmp.set(x, y, x + w, y + h);
        p.setColor(0xCC1A0A10);
        c.drawRect(barTmp, p);
        if (kit.isReady()) {
            kit.drawBarFill(c, key, barTmp, r, alpha);
        } else {
            barTmp.right = x + w * r;
            p.setColor(fallbackCol);
            c.drawRect(barTmp, p);
        }
    }

    public int hitTest(float lx, float ly, boolean interactVisible) {
        if (menuBtn.contains(lx, ly)) return HIT_MENU;
        if (potHpBtn.contains(lx, ly)) return HIT_POTION_HP;
        if (potMpBtn.contains(lx, ly)) return HIT_POTION_MP;
        if (interactVisible && interactBtn.contains(lx, ly)) return HIT_INTERACT;
        return HIT_NONE;
    }

    public RectF getMenuBtnRect() { return menuBtn; }
    public RectF getBossFrameRect() { return bossFrame; }

    /**
     * 4.0HI Fix1: Renders the Original NS3 bottom-right combat cluster, contextual 1/3/7/9 keypad,
     * Mumutaro QTE prompt, dialogue advance button, and startup sound/quality cards using UiArtKit HD art.
     * Coordinates match Controls.java unifiedLayout 1-to-1 (zero invisible hitboxes).
     */
    public void drawOriginalWorldControls(Canvas c, int vw, int vh, int mode, int needed, boolean expanded,
                                          int extraX, int[] cx, int[] cy, int[] r, int[] codes, int activeMask,
                                          UnifiedUiPrefs prefs) {
        if (c == null) return;
        int alpha = (prefs != null) ? Math.round(255f * (prefs.hudOpacityPct / 100f)) : 242;
        UiArtKit kit = UiArtKit.shared();

        // Startup prompts (mode 101: Bật âm thanh?, mode 102: Chất lượng hình ảnh)
        if (mode >= 101) {
            barTmp.set(vw * 0.5f - 122f, 118f, vw * 0.5f + 122f, 224f);
            if (kit.isReady()) {
                kit.drawWindow(c, barTmp);
            } else {
                p.setColor(0xE8120D18);
                c.drawRoundRect(barTmp, 8f, 8f, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(11.5f);
            textPaint.setColor(0xFFFFF1D0);
            c.drawText(mode == 101 ? "Bật âm thanh?" : "Chất lượng hình ảnh", vw * 0.5f, 146f, textPaint);
            for (int i = 0; i < 2; i++) {
                float u = vw * 0.5f + (i == 0 ? -54f : 54f);
                barTmp.set(u - 44f, 176f, u + 44f, 210f);
                boolean pressed = isKeyActive(activeMask, codes[i]);
                if (kit.isReady()) {
                    kit.drawButton(c, "btn_confirm", barTmp, i == 0 || pressed, false);
                } else {
                    p.setColor(pressed ? 0xFF9C4325 : 0xFF1F2B3D);
                    c.drawRoundRect(barTmp, 6f, 6f, p);
                }
                textPaint.setTextSize(10.5f);
                textPaint.setColor(0xFFFFF6E0);
                c.drawText(mode == 101 ? (i == 0 ? "Bật" : "Tắt") : (i == 0 ? "Cao" : "Thấp"), u, 196.5f, textPaint);
            }
            return;
        }

        // Dialogue advance (mode == -1)
        if (mode == -1) {
            float x = cx[5], y = 188f, rad = 24f;
            barTmp.set(x - rad, y - rad, x + rad, y + rad);
            if (kit.isReady()) {
                kit.drawRegion(c, "btn_round_frame", barTmp, alpha);
            } else {
                p.setColor(0xDD1A1424);
                c.drawOval(barTmp, p);
            }
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTextSize(9.5f);
            textPaint.setColor(0xFFFFEBC0);
            c.drawText("Tiếp", x, y + 3.2f, textPaint);
            return;
        }

        if (mode == 0) {
            // Original in-game menu OK button styled with UiArtKit
            drawHdCircleBtn(c, kit, cx[5], cy[5], r[5], "OK", "ico_sword", isKeyActive(activeMask, codes[5]), alpha, false);
            return;
        }

        if (mode != 1) return;
        if (originalButtons == null) {
            CombatControls art = new CombatControls();
            art.loadIcons(originalContext);
            originalButtons = new SkillButton[]{null, art.btnAttack, art.btnJump, null,
                art.btnSkill1, art.btnSkill2, art.btnSkill3, art.btnSkill4};
        }
        // Original-only actions keep their names and use the HD combat frame.
        drawHdCircleBtn(c, kit, cx[4], cy[4], r[4], "Đổi", null, isKeyActive(activeMask,codes[4]),alpha,false);
        drawHdCircleBtn(c, kit, cx[7], cy[7], r[7], "Đạp", null, isKeyActive(activeMask,codes[7]),alpha,false);
        long now = android.os.SystemClock.uptimeMillis();
        for (int n=5; n<=(needed>0?6:11); ++n) {
            if(n==5 && needed>0){
                drawHdCircleBtn(c,kit,cx[n],cy[n],r[n],String.valueOf(needed),null,isKeyActive(activeMask,codes[n]),255,true);
                continue;
            }
            SkillButton btn=originalButtons[n-4];
            if(btn==null) continue;
            btn.setBounds(cx[n],cy[n],r[n]);
            btn.pressed=isKeyActive(activeMask,codes[n]);
            btn.draw(c,p,originalIconPaint,0,0,0,100,now);
        }
    }

    private android.content.Context originalContext;
    private SkillButton[] originalButtons;
    private final Paint originalIconPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    void setOriginalContext(android.content.Context ctx){originalContext=ctx;}

    private void drawHdCircleBtn(Canvas c, UiArtKit kit, float x, float y, float rad,
                                 String label, String iconKey, boolean pressed, int alpha, boolean qteHighlight) {
        barTmp.set(x - rad, y - rad, x + rad, y + rad);
        if (qteHighlight) {
            p.setColor(0xCCFFD478);
            c.drawCircle(x, y, rad + 3f, p);
        }
        if (kit.isReady()) {
            kit.drawRegion(c, pressed ? "combat_btn_active" : "combat_btn_norm", barTmp, alpha);
            if (iconKey != null && !qteHighlight) {
                kit.drawIconFit(c, iconKey, x, y - 3.5f, rad * 1.05f, alpha);
            }
        } else {
            p.setColor(qteHighlight ? 0xF0973916 : (pressed ? 0xE89C4325 : 0xD01C2232));
            c.drawOval(barTmp, p);
        }
        textPaint.setTextAlign(Paint.Align.CENTER);
        textPaint.setTextSize(qteHighlight ? 18f : (iconKey != null ? 6.8f : 8.5f));
        textPaint.setColor(0xFFFFF6DB);
        float ty = qteHighlight ? (y + 6.2f) : (iconKey != null ? (y + rad * 0.56f) : (y + 3.0f));
        c.drawText(label, x, ty, textPaint);
    }

    private static boolean isKeyActive(int mask, int code) {
        int bitIdx = (code == -5 ? 14 : code == -6 ? 12 : code == -7 ? 13 : code == 42 ? 10 : code == 35 ? 11 : code - 48);
        if (bitIdx < 0 || bitIdx > 30) return false;
        return (mask & (1 << bitIdx)) != 0;
    }
}
