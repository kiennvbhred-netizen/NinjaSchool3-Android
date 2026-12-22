package local.ns3.expansion;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;

/**
 * Renders all 4 remastered HD monsters (Sói Hắc Ám, Oán Linh Sương Độc, Ninja Bóng Đêm, Nhện Quỷ),
 * remastered NPC Lão Mộc Sư, and HD monster VFX/projectiles (v0.7 Dot 3.5B4B).
 *
 * Uses vfx_monsters_hd.png (384x384, 4x4 of 96x96) + venom_orb.png with zero per-frame allocations.
 */
public final class MonsterRenderer {
    private final Rect srcR = new Rect();
    private final RectF dstR = new RectF();
    private final Paint pxPaint = new Paint();
    private final Paint hdPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint fxPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint uiPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    public MonsterRenderer() {
        pxPaint.setFilterBitmap(false);
        pxPaint.setDither(false);
        hdPaint.setDither(true);
        fxPaint.setDither(true);
    }

    /** Legacy 13-arg overload kept for gallery/backward compatibility. */
    public void renderMonster(Canvas c, AnimationRegistry reg, SpriteAnimator anim, EffectPool fx,
                              int type, int ex, int ey, int facing, int hp, int maxHp,
                              int state, boolean hurt, int qualityLevel) {
        renderMonster(c, reg, null, anim, fx, type, ex, ey, facing, hp, maxHp, state, 0, hurt, 0L, qualityLevel);
    }

    public void renderMonster(Canvas c, AnimationRegistry reg, VfxRegistry vfx, SpriteAnimator anim, EffectPool fx,
                              int type, int ex, int ey, int facing, int hp, int maxHp,
                              int state, int phase, boolean hurt, long nowMs, int qualityLevel) {
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;

        boolean highRes = clip.frameWidth >= 128;
        float scale = scaleFor(type, clip.frameWidth);
        float drawW = clip.frameWidth * scale;
        float drawH = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        if (state != NativeExpansion.AI_DEAD && type != NativeExpansion.ENT_MOB_WISP && type != NativeExpansion.ENT_MOB_MIST_WRAITH && type != NativeExpansion.ENT_MOB_WATER_SPIRIT && type != NativeExpansion.ENT_MOB_SPIRIT_FISH) {
            fx.drawGroundShadow(c, ex, ey, drawW * 0.30f, 3.0f);
        }

        Bitmap mSheet = (vfx != null && vfx.monstersHd != null && !vfx.monstersHd.isRecycled()) ? vfx.monstersHd : null;

        // Pre-sprite ambient/telegraph VFX (zero duplicate hurt spam; C++ owns VFX_HIT_*)
        if (qualityLevel >= 1 && state != NativeExpansion.AI_DEAD) {
            if (type == NativeExpansion.ENT_MOB_WISP && mSheet != null) {
                // Emerald ghost flame ring behind Wisp + toxic mist underneath
                float pulse = (float) Math.sin(nowMs * 0.008 + ex * 0.05) * 2.2f;
                drawCell(c, mSheet, 0, 1, ex, ey - drawH * 0.45f, 36f + pulse, 36f + pulse, 1, 155);
                drawCell(c, mSheet, 3, 1, ex, ey + 2f, 32f, 20f, 1, 130);
                if (state == NativeExpansion.AI_TELEGRAPH) {
                    drawCell(c, mSheet, 1, 1, ex + facing * 10f, ey - drawH * 0.45f, 22f, 22f, 1, 220);
                }
            } else if (type == NativeExpansion.ENT_MOB_WOLF) {
                // Night hunter red eye pulse & lunge warning trail on telegraph
                if (state == NativeExpansion.AI_TELEGRAPH && mSheet != null) {
                    drawCell(c, mSheet, 2, 0, ex + facing * 24f, ey - 14f, 44f, 22f, facing, 175);
                    if ((nowMs / 120L) % 2L == 0L) {
                        fx.spawnDust(ex - facing * 10f, ey - 2f, -facing * 24f, 0x99cbd5e1, 1.8f, false);
                    }
                } else if ((state == NativeExpansion.AI_RUN || state == NativeExpansion.AI_WALK) && (nowMs / 160L) % 3L == 0L) {
                    boolean inWater = (ex >= EnvironmentRenderer.Z3_WATER_X0 && ex <= EnvironmentRenderer.Z3_WATER_X1 && ey >= 200);
                    fx.spawnDust(ex - facing * 10f, ey - 2f, -facing * 20f, inWater ? 0xaa93e5fa : 0x88b45309, 1.8f, true);
                }
            } else if (type == NativeExpansion.ENT_MOB_DEMON_SPIDER) {
                if (state == NativeExpansion.AI_TELEGRAPH && mSheet != null) {
                    drawCell(c, mSheet, 2, 3, ex + facing * 11f, ey - 12f, 22f, 22f, facing, 215);
                } else if (state == NativeExpansion.AI_RUN && (nowMs / 140L) % 3L == 0L) {
                    fx.spawnDust(ex - facing * 8f, ey - 1f, -facing * 18f, 0x7794a3b8, 1.5f, false);
                }
            } else if (type == NativeExpansion.ENT_MOB_SHADOW_NINJA) {
                if (state == NativeExpansion.AI_TELEGRAPH && mSheet != null) {
                    drawCell(c, mSheet, 3, 2, ex + facing * 12f, ey - 18f, 22f, 22f, facing, 210);
                }
            }
        }

        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        int col = f % clip.columns;
        int row = f / clip.columns;
        srcR.set(col * clip.frameWidth, row * clip.frameHeight,
                (col + 1) * clip.frameWidth, (row + 1) * clip.frameHeight);
        c.save();
        c.translate(ex, ey);
        int normFacing = (facing < 0) ? -1 : 1;
        if (normFacing != nativeFacingFor(type)) c.scale(-1f, 1f);
        dstR.set(-ax, -ay, drawW - ax, drawH - ay);
        Paint drawP = highRes ? hdPaint : pxPaint;
        if (type == NativeExpansion.ENT_ELITE_TRAITOR_NINJA && phase == 9) {
            drawP.setAlpha(168);
            FrameRegions.draw(c, clip, f, srcR, dstR, drawP);
            drawP.setAlpha(255);
        } else {
            FrameRegions.draw(c, clip, f, srcR, dstR, drawP);
        }
        c.restore();

        // Subtle glowing eye glint on Wolf & Spider (idle / telegraph)
        if (qualityLevel >= 1 && state != NativeExpansion.AI_DEAD) {
            if (type == NativeExpansion.ENT_MOB_WOLF) {
                int ea = (state == NativeExpansion.AI_TELEGRAPH) ? 0xee : (int) (0x66 + Math.sin(nowMs * 0.008) * 0x38);
                uiPaint.setColor((ea << 24) | 0x00ff2244);
                c.drawCircle(ex + facing * 12f, ey - 19f, state == NativeExpansion.AI_TELEGRAPH ? 2.6f : 1.7f, uiPaint);
            } else if (type == NativeExpansion.ENT_MOB_DEMON_SPIDER) {
                int ea = (state == NativeExpansion.AI_TELEGRAPH) ? 0xee : 0x99;
                uiPaint.setColor((ea << 24) | 0x00ff3355);
                c.drawCircle(ex + facing * 9f, ey - 11f, 1.8f, uiPaint);
            }
        }

        // 3.5B6C Fix3: HD Sprite Telegraph / Guard / Weakened Overlays (zero primitive circles)
        if (qualityLevel >= 1 && vfx != null && state != NativeExpansion.AI_DEAD && type >= NativeExpansion.ENT_MOB_MIST_WRAITH) {
            int cf = (int) ((nowMs / 95L) % 4L);
            if (state == NativeExpansion.AI_WEAKENED) {
                if (type == NativeExpansion.ENT_MOB_CLOCKWORK_PUPPET && vfx.ruinsCombatHd != null && !vfx.ruinsCombatHd.isRecycled()) {
                    float pulse = 38f + (float) Math.sin(nowMs * 0.016) * 5f;
                    drawCell128(c, vfx.ruinsCombatHd, 0, 2, ex, ey - drawH * 0.56f, pulse, pulse, facing, 210);
                } else {
                    Bitmap coreSheet = (type == NativeExpansion.ENT_MOB_CRYSTAL_GUARD) ? vfx.crystalCombatHd : vfx.earthCombatHd;
                    if (coreSheet != null && !coreSheet.isRecycled()) {
                        float pulse = 36f + (float) Math.sin(nowMs * 0.014) * 5f;
                        drawCell128(c, coreSheet, cf, 3, ex, ey - drawH * 0.46f, pulse, pulse, facing, 215);
                    }
                }
            } else if (state == NativeExpansion.AI_GUARD) {
                if (type == NativeExpansion.ENT_ELITE_ONI_SAMURAI && vfx.templeCombatHd != null && !vfx.templeCombatHd.isRecycled()) {
                    float pulse = 40f + (float) Math.sin(nowMs * 0.018) * 6f;
                    drawCell128(c, vfx.templeCombatHd, 1, 2, ex + facing * 10f, ey - drawH * 0.50f, pulse, pulse, facing, 230);
                } else if (type == NativeExpansion.ENT_MOB_GUARDIAN_STATUE && vfx.templeCombatHd != null && !vfx.templeCombatHd.isRecycled()) {
                    drawCell128(c, vfx.templeCombatHd, 1, 1, ex + facing * 4f, ey - drawH * 0.48f, 54f, 54f, facing, 210);
                } else if (type == NativeExpansion.ENT_ELITE_TRAITOR_NINJA && vfx.ruinsCombatHd != null && !vfx.ruinsCombatHd.isRecycled()) {
                    // Authentic crimson parry glint for Traitor Ninja (NEVER Moss Golem green rock shield!)
                    float pulse = 36f + (float) Math.sin(nowMs * 0.018) * 6f;
                    drawCell128(c, vfx.ruinsCombatHd, 0, 3, ex + facing * 10f, ey - drawH * 0.50f, pulse, pulse, facing, 225);
                } else if (type == NativeExpansion.ENT_MOB_STONE_SENTINEL && vfx.ruinsCombatHd != null && !vfx.ruinsCombatHd.isRecycled()) {
                    drawCell128(c, vfx.ruinsCombatHd, 2, 3, ex + facing * 4f, ey - drawH * 0.46f, 48f, 44f, facing, 195);
                } else {
                    Bitmap shieldSheet = (type == NativeExpansion.ENT_MOB_CRYSTAL_GUARD) ? vfx.crystalCombatHd
                            : ((type == NativeExpansion.ENT_ELITE_WATER_WARDEN) ? vfx.waterCombatHd
                            : ((type == NativeExpansion.ENT_ELITE_MIST_MASK) ? vfx.mistCombatHd : vfx.earthCombatHd));
                    int shieldRow = (type == NativeExpansion.ENT_MOB_CRYSTAL_GUARD) ? 2
                            : ((type == NativeExpansion.ENT_ELITE_WATER_WARDEN) ? 3
                            : ((type == NativeExpansion.ENT_ELITE_MIST_MASK) ? 1 : 1));
                    if (shieldSheet != null && !shieldSheet.isRecycled()) {
                        drawCell128(c, shieldSheet, cf, shieldRow, ex + facing * 4f, ey - drawH * 0.48f, 52f, 52f, facing, 210);
                    }
                }
            } else if (state == NativeExpansion.AI_TELEGRAPH) {
                Bitmap tSheet = (type >= NativeExpansion.ENT_MOB_SHRINE_FOX)
                        ? vfx.templeCombatHd
                        : ((type >= NativeExpansion.ENT_MOB_EXILE_NINJA)
                        ? vfx.ruinsCombatHd
                        : ((type == NativeExpansion.ENT_MOB_MIST_WRAITH || type == NativeExpansion.ENT_MOB_MIST_FOX || type == NativeExpansion.ENT_ELITE_MIST_MASK)
                        ? vfx.mistCombatHd
                        : ((type == NativeExpansion.ENT_MOB_MOSS_GOLEM) ? vfx.earthCombatHd
                        : ((type == NativeExpansion.ENT_MOB_CRYSTAL_GUARD) ? vfx.crystalCombatHd : vfx.waterCombatHd))));
                if (tSheet != null && !tSheet.isRecycled()) {
                    drawCell128(c, tSheet, cf, 1, ex + facing * 14f, ey - drawH * 0.46f, 34f, 34f, facing, 190);
                }
            }
        }

        // HP bar for living monsters (distinct golden-framed Elite bar vs standard compact bar; never uses Boss HUD)
        if (type != NativeExpansion.ENT_BOSS_WOLF_GOD && state != NativeExpansion.AI_DEAD && hp > 0) {
            boolean isElite = (type == NativeExpansion.ENT_ELITE_MIST_MASK || type == NativeExpansion.ENT_ELITE_WATER_WARDEN
                    || (type == NativeExpansion.ENT_ELITE_TRAITOR_NINJA && phase != 9)
                    || type == NativeExpansion.ENT_ELITE_ONI_SAMURAI
                    || type == NativeExpansion.ENT_ELITE_VAULT_WARDEN
                    || type == NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN);
            float bw = isElite ? 52f : 28f;
            float bh = isElite ? 4.8f : 3.2f;
            float frac = Math.max(0f, Math.min(1f, hp / (float) Math.max(1, maxHp)));
            float top = ey - ay - (isElite ? 6f : 3f);
            if (isElite) {
                uiPaint.setColor(0xEE1E1B4B);
                c.drawRect(ex - bw * 0.5f - 1.5f, top - 1.5f, ex + bw * 0.5f + 1.5f, top + bh + 1.5f, uiPaint);
                uiPaint.setColor(0xFFF59E0B);
                c.drawCircle(ex - bw * 0.5f - 3.5f, top + bh * 0.5f, 2.6f, uiPaint);
                uiPaint.setTextAlign(Paint.Align.CENTER);
                uiPaint.setTextSize(6.6f);
                uiPaint.setColor(0xFFFFF3C4);
                String eTitle = (type == NativeExpansion.ENT_ELITE_MIST_MASK) ? "★ Quỷ Diện Sương"
                        : ((type == NativeExpansion.ENT_ELITE_WATER_WARDEN) ? "★ Thủy Vệ Cổ"
                        : ((type == NativeExpansion.ENT_ELITE_ONI_SAMURAI) ? "★ Võ Sĩ Quỷ Giáp"
                        : ((type == NativeExpansion.ENT_ELITE_VAULT_WARDEN) ? "★ Thủ Vệ Huyết Nguyệt"
                        : ((type == NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN) ? "★ Kiếm Sĩ Tuyết Phong" : "★ Ninja Phản Bội"))));
                c.drawText(eTitle, ex, top - 3.2f, uiPaint);
            } else {
                uiPaint.setColor(0xbb000000);
                c.drawRect(ex - bw * 0.5f, top, ex + bw * 0.5f, top + bh, uiPaint);
            }
            boolean isClone = (type == NativeExpansion.ENT_ELITE_TRAITOR_NINJA && phase == 9);
            uiPaint.setColor(hurt ? 0xffffffff : (isElite ? 0xFFF59E0B : (isClone ? 0xAA9333EA : 0xffef4444)));
            c.drawRect(ex - bw * 0.5f, top, ex - bw * 0.5f + bw * frac, top + bh, uiPaint);
        }
    }

    /** Visual-only spider web snare around Hero's feet when Hero is actually slowed in C++. */
    public void drawHeroStatusEffects(Canvas c, VfxRegistry vfx, float px, float py, boolean slowed, long nowMs) {
        if (!slowed || vfx == null || vfx.monstersHd == null || vfx.monstersHd.isRecycled()) return;
        float pulse = (float) Math.sin(nowMs * 0.012) * 1.5f;
        drawCell(c, vfx.monstersHd, 1, 3, px, py - 8f, 34f + pulse, 24f, 1, 210);
    }

    public void renderNpc(Canvas c, AnimationRegistry reg, SpriteAnimator anim, EffectPool fx,
                          int x, int y, String name, long nowMs) {
        AnimationRegistry.AnimClip clip = anim.getClip();
        if (clip == null || clip.sheet == null || clip.sheet.isRecycled()) return;

        boolean highRes = clip.frameWidth >= 100;
        float scale = highRes ? 0.28f : 0.58f;
        float drawW = clip.frameWidth * scale;
        float drawH = clip.frameHeight * scale;
        float ax = clip.anchorX * scale;
        float ay = clip.anchorY * scale;

        fx.drawGroundShadow(c, x, y, 12.5f, 3.2f);

        int f = Math.max(0, Math.min(clip.frameCount - 1, anim.getFrame()));
        int col = f % clip.columns;
        int row = f / clip.columns;
        srcR.set(col * clip.frameWidth, row * clip.frameHeight,
                (col + 1) * clip.frameWidth, (row + 1) * clip.frameHeight);
        dstR.set(x - ax, y - ay, x + drawW - ax, y + drawH - ay);
        c.drawBitmap(clip.sheet, srcR, dstR, highRes ? hdPaint : pxPaint);

        if (reg.npcQuestIcon != null && !reg.npcQuestIcon.isRecycled()) {
            int qf = (int) ((nowMs / 180L) % 4L);
            srcR.set(qf * 24, 0, (qf + 1) * 24, 24);
            dstR.set(x - 7f, y - ay - 22f, x + 7f, y - ay - 8f);
            c.drawBitmap(reg.npcQuestIcon, srcR, dstR, pxPaint);
        }

        uiPaint.setTextAlign(Paint.Align.CENTER);
        uiPaint.setTextSize(7.2f);
        uiPaint.setColor(0xffffe4a0);
        c.drawText(name, x, y - ay - 1f, uiPaint);
    }

    public void renderProjectile(Canvas c, AnimationRegistry reg, VfxRegistry vfx,
                                 int x, int y, int vx, int col, boolean fromPlayer, int kind,
                                 long nowMs, boolean glow, int vaultX, int vaultY) {
        Bitmap mSheet = (vfx != null && vfx.monstersHd != null && !vfx.monstersHd.isRecycled()) ? vfx.monstersHd : null;
        int dir = vx >= 0 ? 1 : -1;

        if (kind == NativeExpansion.PROJ_WISP_VENOM) {
            if (mSheet != null) {
                // Waving toxic smoke tail + glowing emerald core
                drawCell(c, mSheet, 3, 1, x - dir * 10f, y + (float) Math.sin(nowMs * 0.02) * 2f, 20f, 16f, dir, 145);
                drawCell(c, mSheet, 1, 1, x, y, 24f, 24f, dir, 240);
                return;
            }
            if (reg.fxVenomOrb != null && !reg.fxVenomOrb.isRecycled()) {
                int f = (int) ((nowMs / 65L) % 8L);
                int gx = (f % 4) * 64;
                int gy = (f / 4) * 64;
                srcR.set(gx, gy, gx + 64, gy + 64);
                dstR.set(x - 10f, y - 10f, x + 10f, y + 10f);
                c.drawBitmap(reg.fxVenomOrb, srcR, dstR, hdPaint);
                return;
            }
        }

        if (kind == NativeExpansion.PROJ_NINJA_SHURIKEN && mSheet != null) {
            // Tapered feathered motion streak + crisp spinning 4-blade metallic shuriken (zero drawRect)
            if (glow) {
                uiPaint.setStyle(Paint.Style.STROKE);
                uiPaint.setStrokeCap(Paint.Cap.ROUND);
                uiPaint.setColor(0x38a855f7);
                uiPaint.setStrokeWidth(3.2f);
                c.drawLine(x - dir * 18f, y, x - dir * 3f, y, uiPaint);
                uiPaint.setColor(0x70e9d5ff);
                uiPaint.setStrokeWidth(1.5f);
                c.drawLine(x - dir * 11f, y, x - dir * 2f, y, uiPaint);
                uiPaint.setStyle(Paint.Style.FILL);
            }
            float rot = (nowMs * 0.9f) % 360f;
            srcR.set(0, 2 * 96, 96, 3 * 96);
            c.save();
            c.translate(x, y);
            c.rotate(dir >= 0 ? rot : -rot);
            dstR.set(-10f, -10f, 10f, 10f);
            c.drawBitmap(mSheet, srcR, dstR, fxPaint);
            c.restore();
            return;
        }

        if (kind == NativeExpansion.PROJ_SPIDER_WEB && mSheet != null) {
            drawCell(c, mSheet, 0, 3, x, y, 28f, 22f, dir, 235);
            return;
        }

        if (kind == NativeExpansion.PROJ_QUEEN_VENOM && vfx != null && vfx.queenPoisonOrb != null && !vfx.queenPoisonOrb.isRecycled()) {
            srcR.set(0, 0, vfx.queenPoisonOrb.getWidth(), vfx.queenPoisonOrb.getHeight());
            dstR.set(x - 16f, y - 16f, x + 16f, y + 16f);
            fxPaint.setAlpha(240);
            c.drawBitmap(vfx.queenPoisonOrb, srcR, dstR, fxPaint);
            fxPaint.setAlpha(255);
            return;
        }

        int pFrame = (int) ((nowMs / 75L) % 4L);
        if (kind == NativeExpansion.PROJ_MIST_SLASH && vfx != null && vfx.mistCombatHd != null && !vfx.mistCombatHd.isRecycled()) {
            drawCell128(c, vfx.mistCombatHd, pFrame, 2, x, y, 46f, 38f, dir, 245);
            return;
        }
        if ((kind == NativeExpansion.PROJ_WATER_ORB || kind == NativeExpansion.PROJ_WATER_BOLT)
                && vfx != null && vfx.waterCombatHd != null && !vfx.waterCombatHd.isRecycled()) {
            boolean isBolt = (kind == NativeExpansion.PROJ_WATER_BOLT);
            drawCell128(c, vfx.waterCombatHd, pFrame, 0, x, y, isBolt ? 44f : 34f, isBolt ? 24f : 34f, dir, 245);
            return;
        }
        if (kind == NativeExpansion.PROJ_TIDAL_WAVE && vfx != null && vfx.waterCombatHd != null && !vfx.waterCombatHd.isRecycled()) {
            drawCell128(c, vfx.waterCombatHd, pFrame, 3, x, y - 6f, 58f, 44f, dir, 245);
            return;
        }
        if (kind == NativeExpansion.PROJ_CRYSTAL_SHARD && vfx != null && vfx.crystalCombatHd != null && !vfx.crystalCombatHd.isRecycled()) {
            drawCell128(c, vfx.crystalCombatHd, pFrame, 0, x, y, 36f, 26f, dir, 245);
            return;
        }
        if (kind == NativeExpansion.PROJ_SHOCKWAVE && vfx != null && vfx.earthCombatHd != null && !vfx.earthCombatHd.isRecycled()) {
            drawCell128(c, vfx.earthCombatHd, pFrame, 2, x, y - 4f, 52f, 32f, dir, 240);
            return;
        }
        if (vfx != null && vfx.ruinsCombatHd != null && !vfx.ruinsCombatHd.isRecycled()) {
            if (kind == NativeExpansion.PROJ_RUIN_ARROW) {
                drawCell128(c, vfx.ruinsCombatHd, 1, 0, x, y, 42f, 20f, dir, 250);
                return;
            }
            if (kind == NativeExpansion.PROJ_DART_TRAP) {
                drawCell128(c, vfx.ruinsCombatHd, 3, 0, x, y, 40f, 18f, dir, 250);
                return;
            }
            if (kind == NativeExpansion.PROJ_POISON_NEEDLE) {
                drawCell128(c, vfx.ruinsCombatHd, 3, 1, x, y, 40f, 28f, dir, 245);
                return;
            }
            if (kind == NativeExpansion.PROJ_TRAITOR_FAN) {
                drawCell128(c, vfx.ruinsCombatHd, 3, 2, x, y, 42f, 42f, dir, 245);
                return;
            }
        }

        // 3.5B6E2: Map 112 Boss Sói Thần HD Animated Projectiles & Neck-Tethered Chain (PROJ 33..36, zero bare circles)
        if (kind == NativeExpansion.PROJ_WOLF_GOD_CHAIN
                && vfx != null && vfx.wolfGodProjHd != null && !vfx.wolfGodProjHd.isRecycled()) {
            float startX = x - (vx >= 0 ? 120f : -120f);
            float startY = y - 24f;
            if ((col & 0xC0000000) == 0xC0000000) {
                int dxEnc = ((col >>> 11) & 0x7FF) - 1024;
                int dyEnc = (col & 0x3FF) - 512;
                startX = x - dxEnc;
                startY = y - dyEnc;
            }
            float dx = x - startX;
            float dy = y - startY;
            float dist = (float) Math.hypot(dx, dy);
            if (dist > 6f) {
                float angleDeg = (float) Math.toDegrees(Math.atan2(dy, dx));
                int wfIdx = ((int) (nowMs / 75L)) & 3;
                int wolfFrame = (wfIdx == 3) ? 1 : wfIdx; // 3.5B6E2 Fix1: 0->1->2->1 intact crackling chain (no shatter mid-flight)
                srcR.set(wolfFrame * 256, 3 * 256, (wolfFrame + 1) * 256, 4 * 256);
                c.save();
                c.translate(startX, startY);
                c.rotate(angleDeg);
                dstR.set(0f, -20f, dist, 20f);
                c.drawBitmap(vfx.wolfGodProjHd, srcR, dstR, hdPaint);
                c.restore();
            }
            return;
        }
        if (kind >= NativeExpansion.PROJ_WOLF_GOD_FANG && kind <= NativeExpansion.PROJ_WOLF_GOD_CLONE
                && vfx != null && vfx.wolfGodProjHd != null && !vfx.wolfGodProjHd.isRecycled()) {
            int row = kind - NativeExpansion.PROJ_WOLF_GOD_FANG;
            int wfIdx = ((int) (nowMs / 70L)) & 3;
            // 3.5B6E2 Fix1: Fang & Wave loop intact flight frames (0->1->2->1) without flashing shatter col 3 mid-flight; Clone runs 4-frame stride (0..3)
            int wolfFrame = (kind == NativeExpansion.PROJ_WOLF_GOD_CLONE) ? wfIdx : ((wfIdx == 3) ? 1 : wfIdx);
            float pw = (kind == NativeExpansion.PROJ_WOLF_GOD_CLONE) ? 108f : ((kind == NativeExpansion.PROJ_WOLF_GOD_WAVE) ? 74f : 56f);
            float ph = (kind == NativeExpansion.PROJ_WOLF_GOD_CLONE) ? 68f : ((kind == NativeExpansion.PROJ_WOLF_GOD_WAVE) ? 64f : 52f);
            srcR.set(wolfFrame * 256, row * 256, (wolfFrame + 1) * 256, (row + 1) * 256);
            c.save();
            c.translate(x, y);
            if (vx < 0) c.scale(-1f, 1f);
            dstR.set(-pw * 0.5f, -ph * 0.5f, pw * 0.5f, ph * 0.5f);
            c.drawBitmap(vfx.wolfGodProjHd, srcR, dstR, hdPaint);
            c.restore();
            return;
        }
        // 3.5B6E1 Fix1 (BUG-E1-03): Map 111 HD Animated Projectiles — stable flight loop (cols 0..2 ONLY; col 3 is impact-only)
        if (kind >= NativeExpansion.PROJ_HAWK_FEATHER && kind <= NativeExpansion.PROJ_BLIZZARD_WAVE
                && vfx != null && vfx.mountainProjHd != null && !vfx.mountainProjHd.isRecycled()) {
            int row = (kind == NativeExpansion.PROJ_HAWK_FEATHER) ? 0
                    : ((kind == NativeExpansion.PROJ_MONK_SHOCK) ? 1 : 2);
            int flightPhase = (int) ((nowMs / 85L) & 3L);
            int mountainFrame = (flightPhase == 3) ? 1 : flightPhase; // 0 -> 1 -> 2 -> 1 (never shatter col 3 mid-flight)
            float pw = (kind == NativeExpansion.PROJ_BLIZZARD_WAVE) ? 62f : ((kind == NativeExpansion.PROJ_MONK_SHOCK) ? 54f : 42f);
            float ph = (kind == NativeExpansion.PROJ_BLIZZARD_WAVE) ? 56f : ((kind == NativeExpansion.PROJ_MONK_SHOCK) ? 44f : 32f);
            drawSheetCell(c, vfx.mountainProjHd, 4, 4, mountainFrame, row, x, y, pw, ph, dir, 0f, 250);
            return;
        }

        // 3.5B6D3 Fix2: Map 110 HD Animated Projectiles & Iron Chain (zero bare geometry)
        if (kind == NativeExpansion.PROJ_BAT_SONIC && vfx != null && vfx.caveBatHd != null && !vfx.caveBatHd.isRecycled()) {
            int sFrame = (int) ((nowMs / 85L) % 2L);
            drawCell128(c, vfx.caveBatHd, 0, 3, x - dir * 11f, y, 36f, 32f, dir, 125);
            drawCell128(c, vfx.caveBatHd, sFrame, 3, x, y, 44f, 40f, dir, 248);
            return;
        }
        if (kind == NativeExpansion.PROJ_BAT_SHARD && vfx != null && vfx.caveBatHd != null && !vfx.caveBatHd.isRecycled()) {
            int shFrame = 2 + (int) ((nowMs / 70L) % 2L);
            float rot = ((nowMs * 0.45f) % 360f) * dir;
            int cellW = vfx.caveBatHd.getWidth() / 4;
            int cellH = vfx.caveBatHd.getHeight() / 4;
            srcR.set(shFrame * cellW, 3 * cellH, (shFrame + 1) * cellW, 4 * cellH);
            fxPaint.setAlpha(248);
            c.save();
            c.translate(x, y);
            c.rotate(rot);
            dstR.set(-16f, -16f, 16f, 16f);
            c.drawBitmap(vfx.caveBatHd, srcR, dstR, fxPaint);
            c.restore();
            fxPaint.setAlpha(255);
            return;
        }
        if (kind == NativeExpansion.PROJ_WARDEN_CHAIN && vfx != null && vfx.caveChainPartsHd != null && !vfx.caveChainPartsHd.isRecycled()) {
            renderWardenChain(c, vfx, vaultX + dir * 18f, vaultY - 22f, x, y, dir, 250);
            return;
        }

        // 3.5B6D3 Fix3: Map 109 HD Animated Projectiles & Live Tethers (PROJ 19..26, zero bare geometry)
        if (vfx != null && vfx.templeProjA != null && !vfx.templeProjA.isRecycled()) {
            int f4 = (int) ((nowMs / 75L) % 4L);
            if (kind == NativeExpansion.PROJ_FOX_FIRE) {
                drawSheetCell(c, vfx.templeProjA, 4, 4, f4, 0, x, y, 42f, 34f, dir, 0f, 250);
                return;
            }
            if (kind == NativeExpansion.PROJ_MIKO_TALISMAN) {
                float tilt = (float) Math.sin(nowMs * 0.012) * 3.0f * dir;
                drawSheetCell(c, vfx.templeProjA, 4, 4, f4, 1, x, y, 36f, 34f, dir, tilt, 250);
                return;
            }
            if (kind == NativeExpansion.PROJ_MIKO_HOMING) {
                float bobY = (float) Math.sin(nowMs * 0.018) * 2.5f;
                drawSheetCell(c, vfx.templeProjA, 4, 4, f4, 2, x, y + bobY, 38f, 38f, dir, 0f, 250);
                return;
            }
            if (kind == NativeExpansion.PROJ_MIKO_BIND) {
                float rot = ((nowMs * 0.14f) % 360f) * dir;
                drawSheetCell(c, vfx.templeProjA, 4, 4, f4, 3, x, y, 48f, 48f, 1, rot, 248);
                return;
            }
        }
        if (vfx != null && vfx.templeProjB != null && !vfx.templeProjB.isRecycled()) {
            if (kind == NativeExpansion.PROJ_ONI_WAVE) {
                // 3.5B6D3 Fix4 (BUG-03): Flight uses only frames 0..2 ping-pong; frame 3 (shatter) is reserved for VFX_ONI_WAVE_IMPACT
                int step = (int) ((nowMs / 75L) % 4L);
                int wf = (step == 3) ? 1 : step;
                drawSheetCell(c, vfx.templeProjB, 4, 2, wf, 0, x, y, 56f, 54f, dir, 0f, 252);
                return;
            }
            if (kind == NativeExpansion.PROJ_GUARDIAN_SHOCK) {
                // 3.5B6D3 Fix4: Smooth 6-step ping-pong (0,1,2,3,2,1) for continuous ground wave
                int step = (int) ((nowMs / 70L) % 6L);
                int sf = (step <= 3) ? step : (6 - step);
                drawSheetCell(c, vfx.templeProjB, 4, 2, sf, 1, x, y - 4f, 60f, 40f, dir, 0f, 250);
                return;
            }
        }
        if ((kind == NativeExpansion.PROJ_PUPPET_CORD || kind == NativeExpansion.PROJ_GUARDIAN_CHAIN)
                && vfx != null && vfx.templeTethers != null && !vfx.templeTethers.isRecycled()) {
            float startX = x - dir * 64f;
            float startY = y;
            if ((col & 0xFF000000) == 0xC0000000) {
                int relDx = ((col >>> 11) & 0x7FF) - 1024;
                int relDy = (col & 0x3FF) - 512;
                startX = x - relDx;
                startY = y - relDy;
            }
            renderTempleTether(c, vfx, kind == NativeExpansion.PROJ_GUARDIAN_CHAIN, startX, startY, x, y, 252);
            return;
        }

        // Legacy fallback
        if (glow) {
            uiPaint.setColor((0x38 << 24) | (col & 0x00ffffff));
            c.drawCircle(x, y, 8.5f, uiPaint);
        }
        uiPaint.setColor(col);
        c.drawCircle(x, y, fromPlayer ? 5.5f : 4f, uiPaint);
        uiPaint.setColor(0xffffffff);
        c.drawCircle(x, y, 2f, uiPaint);
    }

    private void drawCell(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                          float dw, float dh, int facing, int alpha) {
        srcR.set(col * 96, row * 96, (col + 1) * 96, (row + 1) * 96);
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    private void drawSheetCell(Canvas c, Bitmap sheet, int cols, int rows, int col, int row,
                               float cx, float cy, float dw, float dh, int facing, float rotDeg, int alpha) {
        int cw = sheet.getWidth() / cols;
        int ch = sheet.getHeight() / rows;
        srcR.set(col * cw, row * ch, (col + 1) * cw, (row + 1) * ch);
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (rotDeg != 0f) c.rotate(rotDeg);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    /** 3.5B6D3 Fix3: Renders live owner-connected jade puppet cord (row 0) or gold-crimson guardian chain (row 1). */
    public void renderTempleTether(Canvas c, VfxRegistry vfx, boolean isGuardianChain,
                                   float startX, float startY, float headX, float headY, int alpha) {
        if (vfx == null || vfx.templeTethers == null || vfx.templeTethers.isRecycled()) return;
        Bitmap sheet = vfx.templeTethers;
        int halfW = sheet.getWidth() / 2;
        int halfH = sheet.getHeight() / 2;
        int rowY0 = isGuardianChain ? halfH : 0;
        int rowY1 = rowY0 + halfH;
        float dx = headX - startX;
        float dy = headY - startY;
        float dist = (float) Math.hypot(dx, dy);
        if (dist < 4f) dist = 4f;
        float angleDeg = (float) Math.toDegrees(Math.atan2(dy, dx));
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));

        // Tile seamless braided cord / ornate chain links from live owner origin to spearhead
        float segLen = isGuardianChain ? 24f : 20f;
        float halfThickness = isGuardianChain ? 10.5f : 8.5f;
        float span = Math.max(0f, dist - 12f);
        int count = Math.max(1, (int) Math.ceil(span / segLen));
        srcR.set(halfW, rowY0, sheet.getWidth(), rowY1);
        c.save();
        c.translate(startX, startY);
        c.rotate(angleDeg);
        if (dx < 0f) {
            // 3.5B6D3 Fix4 (BUG-05): Keep tassels & hanging charms upright (hanging down) when firing left
            c.scale(1f, -1f);
        }
        for (int i = 0; i < count; i++) {
            float sx0 = i * segLen;
            float sx1 = Math.min(span, sx0 + segLen + 3f);
            if (sx1 <= sx0) break;
            dstR.set(sx0, -halfThickness, sx1, halfThickness);
            c.drawBitmap(sheet, srcR, dstR, fxPaint);
        }
        // Draw spearhead / jade seal head at exact tip (dist)
        float headHalfW = isGuardianChain ? 20f : 18f;
        float headHalfH = isGuardianChain ? 14f : 12f;
        srcR.set(0, rowY0, halfW, rowY1);
        dstR.set(dist - headHalfW, -headHalfH, dist + headHalfW, headHalfH);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    /** 3.5B6D3 Fix2: Draws forged interlocking iron chain links + barbed crimson-rune hook from hand to head. */
    public void renderWardenChain(Canvas c, VfxRegistry vfx, float startX, float startY,
                                  float headX, float headY, int dir, int alpha) {
        if (vfx == null || vfx.caveChainPartsHd == null || vfx.caveChainPartsHd.isRecycled()) return;
        Bitmap sheet = vfx.caveChainPartsHd;
        int halfW = sheet.getWidth() / 2;
        int h = sheet.getHeight();
        float dx = headX - startX;
        float dy = headY - startY;
        float dist = (float) Math.hypot(dx, dy);
        float angleDeg = (float) Math.toDegrees(Math.atan2(dy, dx));
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));

        // Interlocking iron links tiled smoothly from start to head
        float segLen = 22f;
        float chainSpan = Math.max(0f, dist - 10f);
        int count = Math.max(1, (int) Math.ceil(chainSpan / segLen));
        srcR.set(halfW, 0, sheet.getWidth(), h);
        c.save();
        c.translate(startX, startY);
        c.rotate(angleDeg);
        for (int i = 0; i < count; i++) {
            float sx0 = i * segLen;
            float sx1 = Math.min(chainSpan, sx0 + segLen + 2f);
            if (sx1 <= sx0) break;
            dstR.set(sx0, -9f, sx1, 9f);
            c.drawBitmap(sheet, srcR, dstR, fxPaint);
        }
        c.restore();

        // Barbed grappling hook spearhead at (headX, headY)
        srcR.set(0, 0, halfW, h);
        c.save();
        c.translate(headX, headY);
        c.rotate(angleDeg);
        dstR.set(-20f, -13f, 20f, 13f);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    private void drawCell128(Canvas c, Bitmap sheet, int col, int row, float cx, float cy,
                             float dw, float dh, int facing, int alpha) {
        int cellW = sheet.getWidth() / 4;
        int cellH = sheet.getHeight() / 4;
        srcR.set(col * cellW, row * cellH, (col + 1) * cellW, (row + 1) * cellH);
        fxPaint.setAlpha(Math.max(0, Math.min(255, alpha)));
        c.save();
        c.translate(cx, cy);
        if (facing < 0) c.scale(-1f, 1f);
        dstR.set(-dw * 0.5f, -dh * 0.5f, dw * 0.5f, dh * 0.5f);
        c.drawBitmap(sheet, srcR, dstR, fxPaint);
        c.restore();
        fxPaint.setAlpha(255);
    }

    /** Native facing of raw sprite sheets: Map 108 sheets are drawn facing RIGHT (+1); legacy Map 101-107 sheets face LEFT (-1). */
    public static int nativeFacingFor(int type) {
        if (type >= NativeExpansion.ENT_MOB_EXILE_NINJA && type <= NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN) {
            return 1;
        }
        return -1;
    }

    public static float scaleFor(int type, int frameWidth) {
        switch (type) {
            case NativeExpansion.ENT_MOB_WOLF:         return (frameWidth >= 128) ? 0.33f : 0.62f;
            case NativeExpansion.ENT_MOB_WISP:         return (frameWidth >= 128) ? 0.25f : 0.60f;
            case NativeExpansion.ENT_MOB_SHADOW_NINJA: return (frameWidth >= 128) ? 0.285f : 0.62f;
            case NativeExpansion.ENT_MOB_DEMON_SPIDER:    return (frameWidth >= 128) ? 0.275f : 0.64f;
            case NativeExpansion.ENT_MOB_SPIDERLING:      return (frameWidth >= 128) ? 0.21f : 0.50f;
            case NativeExpansion.ENT_MOB_VENOM_SPIDER:    return (frameWidth >= 128) ? 0.28f : 0.62f;
            case NativeExpansion.ENT_MOB_GUARDIAN_SPIDER: return (frameWidth >= 128) ? 0.34f : 0.74f;
            case NativeExpansion.ENT_MOB_MIST_WRAITH:     return 0.27f;
            case NativeExpansion.ENT_MOB_MIST_FOX:        return 0.27f;
            case NativeExpansion.ENT_MOB_MOSS_GOLEM:      return 0.34f;
            case NativeExpansion.ENT_ELITE_MIST_MASK:     return 0.37f;
            case NativeExpansion.ENT_MOB_WATER_SPIRIT:    return 0.26f;
            case NativeExpansion.ENT_MOB_SPIRIT_FISH:     return 0.23f;
            case NativeExpansion.ENT_MOB_CRYSTAL_GUARD:   return 0.31f;
            case NativeExpansion.ENT_ELITE_WATER_WARDEN:  return 0.38f;
            case NativeExpansion.ENT_MOB_EXILE_NINJA:     return 0.31f;
            case NativeExpansion.ENT_MOB_RUIN_ARCHER:     return 0.31f;
            case NativeExpansion.ENT_MOB_STONE_SENTINEL:  return 0.36f;
            case NativeExpansion.ENT_MOB_CLOCKWORK_PUPPET:return 0.31f;
            case NativeExpansion.ENT_ELITE_TRAITOR_NINJA: return 0.37f;
            case NativeExpansion.ENT_MOB_SHRINE_FOX:      return 0.30f;
            case NativeExpansion.ENT_MOB_CURSED_MIKO:     return 0.32f;
            case NativeExpansion.ENT_MOB_GUARDIAN_STATUE: return 0.38f;
            case NativeExpansion.ENT_MOB_SEAL_PUPPET:     return 0.32f;
            case NativeExpansion.ENT_ELITE_ONI_SAMURAI:   return 0.40f;
            case NativeExpansion.ENT_MOB_QUARTZ_BAT:      return 0.29f;
            case NativeExpansion.ENT_MOB_STONE_SHELL:     return 0.33f;
            case NativeExpansion.ENT_ELITE_VAULT_WARDEN:  return 0.42f;
            case NativeExpansion.ENT_MOB_BLOOD_HAWK:      return 0.34f;
            case NativeExpansion.ENT_MOB_MOUNTAIN_WOLF:   return 0.36f;
            case NativeExpansion.ENT_MOB_EXILE_MONK:      return 0.38f;
            case NativeExpansion.ENT_ELITE_BLIZZARD_SWORDSMAN: return 0.42f;
            case NativeExpansion.ENT_BOSS_WOLF_GOD:            return (frameWidth >= 512) ? 0.30f : 0.60f;
            default:                                      return 0.60f;
        }
    }
}
