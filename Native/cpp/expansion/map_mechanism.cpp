#include "map_mechanism.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

void MapMechanismSystem::clear() {
    mechs_.clear();
    runeNextOrder_ = 1;
    puzzleSolved_ = false;
}

void MapMechanismSystem::load(const std::vector<MechanismDef>& defs,
                              const std::set<std::string>& brokenCocoons,
                              const std::set<std::string>& openedShortcuts,
                              const std::set<std::string>& solvedMechs,
                              const int32_t* caveMirrorAngles,
                              bool hasSpiritSeal) {
    mechs_.clear();
    mechs_.reserve(defs.size());
    puzzleSolved_ = (solvedMechs.count("puzzle_ruins_done") > 0);
    runeNextOrder_ = puzzleSolved_ ? 4 : 1;

    for (const auto& d : defs) {
        MechanismRuntime rt;
        rt.def = d;
        rt.hp = d.hp;
        rt.state = 0;
        if (d.kind == MECH_SEAL_COCOON && brokenCocoons.count(d.id) > 0) {
            rt.state = 2;
            rt.hp = 0;
        } else if (d.kind == MECH_SHORTCUT_LEVER && openedShortcuts.count(d.id) > 0) {
            rt.state = (d.id == "mech_110_shortcut_return") ? 1 : 2;
        } else if (d.kind == MECH_STONE_RUNE && puzzleSolved_) {
            rt.state = 2;
        } else if (d.kind == MECH_FAKE_WALL && solvedMechs.count(d.id) > 0) {
            rt.state = 2;
            rt.hp = 0;
        } else if ((d.kind == MECH_MIST_BELL || d.kind == MECH_CRYSTAL_PRISM || d.kind == MECH_STATUE_ROTATE ||
                    d.kind == MECH_TEMPLE_LANTERN || d.kind == MECH_TEMPLE_BELL || d.kind == MECH_TEMPLE_RUNE_DISC) && solvedMechs.count(d.id) > 0) {
            rt.state = 2;
        } else if (d.kind == MECH_TEMPLE_RUNE_DISC && solvedMechs.count("temple_crypt_array_done") > 0) {
            rt.state = 2;
        } else if (d.kind == MECH_ELEVATOR_LEVER && (solvedMechs.count(d.id) > 0 || solvedMechs.count(d.requiresMech) > 0)) {
            rt.state = 1; // unlocked & reusable from both ends
        } else if (d.kind == MECH_CAVE_HIDDEN_LANTERN && solvedMechs.count(d.id) > 0) {
            rt.state = 2;
        } else if (d.kind == MECH_CAVE_CLUE_TABLET) {
            rt.state = (solvedMechs.count(d.id) > 0) ? 1 : 0;
        } else if (d.kind == MECH_MOUNTAIN_WINCH) {
            rt.state = (solvedMechs.count("mountain_winch_unlocked") > 0 || openedShortcuts.count("mech_111_winch") > 0) ? 1 : 0;
        } else if (d.kind == MECH_CAVE_MIRROR_DIAL) {
            if (solvedMechs.count("cave_mirrors_done") > 0) {
                rt.state = d.targetState;
            } else if (caveMirrorAngles && d.order >= 1 && d.order <= 3) {
                rt.state = ((caveMirrorAngles[d.order - 1] % 4) + 4) % 4;
            } else {
                rt.state = 0;
            }
        }
        else if (d.kind == MECH_SPIRIT_SEAL_PILLAR) {
            rt.state = (hasSpiritSeal || solvedMechs.count(d.id) > 0) ? 2 : 0;
        } else if (d.kind == MECH_SPIRIT_SEAL_ALTAR) {
            rt.state = (hasSpiritSeal || solvedMechs.count("spirit_seal_altar_claimed") > 0) ? 2 : 0;
        }
        mechs_.push_back(rt);
    }
    // Sync Spirit Seal altar readiness (state=1) if both pillars are lit and not yet claimed
    int32_t spiritLit = countSpiritPillarsLit();
    for (auto& m : mechs_) {
        if (m.def.kind == MECH_SPIRIT_SEAL_ALTAR && m.state < 2) {
            m.state = (spiritLit >= 2) ? 1 : 0;
        }
    }
}

MechanismEvent MapMechanismSystem::applyMeleeSlash(float minX, float maxX, float minY, float maxY, int32_t dmg,
                                                   std::set<std::string>& brokenCocoons,
                                                   std::set<std::string>& solvedMechs) {
    MechanismEvent ev;
    for (auto& m : mechs_) {
        if (m.state == 2) continue;
        if (m.def.kind == MECH_SEAL_COCOON) {
            float cx0 = m.def.x - 24.0f, cx1 = m.def.x + 24.0f;
            float cy0 = m.def.y - 60.0f, cy1 = m.def.y;
            if (maxX >= cx0 && minX <= cx1 && maxY >= cy0 && minY <= cy1) {
                if (!m.def.requiresMech.empty() && solvedMechs.count(m.def.requiresMech) == 0) {
                    if (m.def.requiresMech == "guardian_spider_104_defeated") {
                        ev.message = "Kén Vực Sâu được bảo vệ bởi Nhện Hộ Vệ — hãy hạ gục Nhện Hộ Vệ trước!";
                    } else {
                        ev.message = "Kén được bảo vệ bởi kết giới Phế Tích — hãy kích hoạt 3 Cơ Quan Đá (I → II → III)!";
                    }
                    return ev;
                }
                m.hp -= std::max(15, dmg);
                if (m.hp <= m.def.hp / 2 && m.hp > 0) m.state = 1;
                if (m.hp <= 0) {
                    m.hp = 0;
                    m.state = 2;
                    bool firstTime = (brokenCocoons.count(m.def.id) == 0);
                    brokenCocoons.insert(m.def.id);
                    ev.cocoonBroken = true;
                    ev.brokenId = m.def.id;
                    if (firstTime) {
                        ev.expReward = 140;
                        ev.moneyReward = 95;
                    }
                    int32_t broken = countBrokenCocoons();
                    int32_t total = totalCocoons();
                    if (total > 0 && broken >= total) {
                        ev.allCocoonsBroken = true;
                        ev.message = "Đã phá đủ 3/3 Kén Phong Ấn! Cổng đá Sào Huyệt Nhện Chúa đã mở!";
                    } else {
                        ev.message = "Đã phá " + m.def.name + " (" + std::to_string(broken) + "/" + std::to_string(total) + ")!";
                    }
                    return ev;
                }
            }
        } else if (m.def.kind == MECH_FAKE_WALL) {
            float wx0 = m.def.x, wx1 = m.def.x + m.def.w;
            float wy0 = m.def.y, wy1 = m.def.y + m.def.h;
            if (maxX >= wx0 && minX <= wx1 && maxY >= wy0 && minY <= wy1) {
                m.hp -= std::max(15, dmg);
                if (m.hp <= 0) {
                    m.hp = 0;
                    m.state = 2;
                    solvedMechs.insert(m.def.id);
                    ev.fakeWallBroken = true;
                    ev.brokenId = m.def.id;
                    ev.message = "Phá vỡ tường đá giả! Lối đi bí mật đã lộ diện.";
                    return ev;
                }
            }
        } else if (m.def.kind == MECH_MIST_BELL) {
            float bx0 = m.def.x - 28.0f, bx1 = m.def.x + 28.0f;
            float by0 = m.def.y - 68.0f, by1 = m.def.y + 8.0f;
            if (maxX >= bx0 && minX <= bx1 && maxY >= by0 && minY <= by1) {
                m.state = 2;
                solvedMechs.insert(m.def.id);
                ev.mistBellRung = true;
                ev.brokenId = m.def.id;
                ev.message = "Tiếng " + (m.def.name.empty() ? std::string("Chuông Tịnh Sương") : m.def.name) + " ngân vang! Sương mù xung quanh tan dần.";
                return ev;
            }
        } else if (m.def.kind == MECH_CRYSTAL_PRISM) {
            float px0 = m.def.x - 26.0f, px1 = m.def.x + 26.0f;
            float py0 = m.def.y - 58.0f, py1 = m.def.y + 8.0f;
            if (maxX >= px0 && minX <= px1 && maxY >= py0 && minY <= py1) {
                m.state = 2;
                solvedMechs.insert(m.def.id);
                ev.crystalPrismActivated = true;
                ev.brokenId = m.def.id;
                ev.message = "Ánh sáng pha lê phản chiếu! Lối đi bí mật trong hang đã mở.";
                return ev;
            }
        }
    }
    return ev;
}

MechanismEvent MapMechanismSystem::tryInteract(float px, float py,
                                               std::set<std::string>& openedShortcuts,
                                               std::set<std::string>& solvedMechs,
                                               int32_t* caveMirrorAngles,
                                               bool hasSpiritSeal) {
    MechanismEvent ev;
    for (auto& m : mechs_) {
        if (m.state == 2 && m.def.kind != MECH_CAVE_MIRROR_DIAL && m.def.kind != MECH_CAVE_CLUE_TABLET
            && m.def.kind != MECH_MOUNTAIN_WINCH
            && m.def.kind != MECH_SPIRIT_SEAL_PILLAR && m.def.kind != MECH_SPIRIT_SEAL_ALTAR) continue;
        if (m.def.kind == MECH_SPIRIT_SEAL_PILLAR || m.def.kind == MECH_SPIRIT_SEAL_ALTAR) {
            // Strict same-floor & horizontal reach check for Spirit Seal ritual
            if (std::fabs(px - m.def.x) > 56.0f || std::fabs(py - m.def.y) > 32.0f) continue;
        } else {
            float dist = std::hypot(px - m.def.x, py - m.def.y);
            if (dist > 56.0f) continue;
        }

        if (m.def.kind == MECH_STONE_RUNE) {
            if (m.def.order == runeNextOrder_) {
                m.state = 2;
                runeNextOrder_++;
                if (runeNextOrder_ > 3) {
                    puzzleSolved_ = true;
                    solvedMechs.insert("puzzle_ruins_done");
                    ev.puzzleCompleted = true;
                    ev.expReward = 120;
                    ev.moneyReward = 80;
                    ev.message = "Giải mã thành công Cơ Quan Phế Tích! Kết giới bảo vệ Kén Phong Ấn đã tan biến.";
                } else {
                    ev.message = "Đã kích hoạt " + m.def.name + " (" + std::to_string(runeNextOrder_ - 1) + "/3).";
                }
                return ev;
            } else {
                // Wrong order: reset runes with clear visual clue
                runeNextOrder_ = 1;
                for (auto& r : mechs_) {
                    if (r.def.kind == MECH_STONE_RUNE) r.state = 0;
                }
                ev.message = "Sai thứ tự ấn chú! Hãy đọc Bia Đá Phế Tích (I Phong → II Độc → III Nguyệt).";
                return ev;
            }
        } else if (m.def.kind == MECH_SHORTCUT_LEVER) {
            if (m.def.id == "mech_110_shortcut_return") {
                bool firstOpen = (openedShortcuts.count(m.def.id) == 0);
                m.state = 1;
                openedShortcuts.insert(m.def.id);
                ev.shortcutOpened = firstOpen;
                ev.caveShortcutUsed = true;
                ev.brokenId = m.def.id;
                ev.message = firstOpen
                    ? "Đã kéo cần mở lối tắt về Cửa Hang Bí Mật (lưu vĩnh viễn)!"
                    : "Đi theo lối tắt trở về Cửa Hang Bí Mật.";
                return ev;
            }
            m.state = 2;
            openedShortcuts.insert(m.def.id);
            ev.shortcutOpened = true;
            ev.brokenId = m.def.id;
            ev.message = "Đã mở " + m.def.name + " (lưu vĩnh viễn)!";
            return ev;
        } else if (m.def.kind == MECH_MIST_BELL) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            ev.mistBellRung = true;
            ev.brokenId = m.def.id;
            ev.message = "Tiếng " + (m.def.name.empty() ? std::string("Chuông Tịnh Sương") : m.def.name) + " ngân vang! Sương mù xung quanh tan dần.";
            return ev;
        } else if (m.def.kind == MECH_CRYSTAL_PRISM) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            ev.crystalPrismActivated = true;
            ev.brokenId = m.def.id;
            ev.message = "Ánh sáng pha lê phản chiếu! Lối đi bí mật trong hang đã mở.";
            return ev;
        } else if (m.def.kind == MECH_ELEVATOR_LEVER) {
            m.state = 1;
            solvedMechs.insert(m.def.id);
            if (!m.def.requiresMech.empty()) solvedMechs.insert(m.def.requiresMech);
            ev.elevatorCalled = true;
            ev.targetElevatorId = m.def.requiresMech;
            ev.elevatorPreferEnd = (m.def.id.find("top") != std::string::npos) ? 1 : 0;
            ev.brokenId = m.def.id;
            ev.message = "Đã kích hoạt " + (m.def.name.empty() ? std::string("Cần Gạt Thang Máy") : m.def.name) + "!";
            return ev;
        } else if (m.def.kind == MECH_STATUE_ROTATE) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            ev.statueRotated = true;
            ev.brokenId = m.def.id;
            ev.expReward = 70;
            ev.message = "Pho tượng đá xoay chuyển! Lối vào Mật Thất Tượng Cổ đã hé mở.";
            return ev;
        } else if (m.def.kind == MECH_TEMPLE_LANTERN) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            ev.templeLanternLit = true;
            ev.brokenId = m.def.id;
            int lit = 0, total = 0;
            for (const auto& l : mechs_) {
                if (l.def.kind == MECH_TEMPLE_LANTERN) {
                    total++;
                    if (l.state == 2) lit++;
                }
            }
            if (total > 0 && lit >= total) {
                solvedMechs.insert("temple_lanterns_done");
                ev.expReward = 110;
                ev.message = "Thạch Đăng Linh Hồn hoàn tất (3/3)! Linh hỏa kết nối về Đại Điện Tam Ấn.";
            } else {
                ev.expReward = 35;
                ev.message = "Đã thắp " + m.def.name + " (" + std::to_string(lit) + "/" + std::to_string(total) + ").";
            }
            if (isTempleBossGateReady()) {
                solvedMechs.insert("temple_boss_gate_open");
                ev.templeBossGateOpened = true;
            }
            return ev;
        } else if (m.def.kind == MECH_TEMPLE_BELL) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            solvedMechs.insert("temple_bell_done");
            ev.templeBellRung = true;
            ev.brokenId = m.def.id;
            ev.expReward = 130;
            ev.message = "Chuông Trấn Hồn ngân vang khắp Đền Phong Ấn! Sóng linh lực mở khóa một phần cổ môn.";
            if (isTempleBossGateReady()) {
                solvedMechs.insert("temple_boss_gate_open");
                ev.templeBossGateOpened = true;
            }
            return ev;
        } else if (m.def.kind == MECH_TEMPLE_RUNE_DISC) {
            // Find next expected rune disc order (1 -> 2 -> 3); wrong order resets discs cleanly so never permanently locks!
            int expected = 1;
            for (const auto& r : mechs_) {
                if (r.def.kind == MECH_TEMPLE_RUNE_DISC && r.state == 2 && r.def.order >= expected) {
                    expected = r.def.order + 1;
                }
            }
            if (m.def.order == expected) {
                m.state = 2;
                solvedMechs.insert(m.def.id);
                ev.templeRuneActivated = true;
                ev.brokenId = m.def.id;
                if (expected >= 3) {
                    solvedMechs.insert("temple_crypt_array_done");
                    ev.expReward = 140;
                    ev.message = "Pháp Trận Địa Cung nối mạch hoàn chỉnh (3/3)! Mạch linh lực bừng sáng.";
                } else {
                    ev.expReward = 40;
                    ev.message = "Đã xoay " + m.def.name + " đúng mạch (" + std::to_string(expected) + "/3).";
                }
                if (isTempleBossGateReady()) {
                    solvedMechs.insert("temple_boss_gate_open");
                    ev.templeBossGateOpened = true;
                }
                return ev;
            } else {
                // Wrong order: reset all crypt rune discs cleanly (never locks!)
                for (auto& r : mechs_) {
                    if (r.def.kind == MECH_TEMPLE_RUNE_DISC) {
                        r.state = 0;
                        solvedMechs.erase(r.def.id);
                    }
                }
                ev.message = "Mạch phù văn chưa khớp! Các phiến đá đã tự xoay lại để bạn thử lại (I → II → III).";
                return ev;
            }
        } else if (m.def.kind == MECH_CAVE_HIDDEN_LANTERN) {
            m.state = 2;
            solvedMechs.insert(m.def.id);
            ev.caveLanternLit = true;
            ev.brokenId = m.def.id;
            ev.expReward = 60;
            ev.message = "Đèn đá ẩn bừng sáng! Cửa đá phù điêu sói từ từ trượt mở, lộ lối xuống Hang Bí Mật.";
            return ev;
        } else if (m.def.kind == MECH_MOUNTAIN_WINCH) {
            bool alreadyOpen = (solvedMechs.count("mountain_winch_unlocked") > 0 || openedShortcuts.count("mech_111_winch") > 0);
            if (!alreadyOpen && m.def.order == 2) {
                ev.message = "Tời cáp Chân Núi chưa thả dây — hãy lên Am Đá Tuyết Phong hạ Kiếm Sĩ Tuyết Phong để mở khóa!";
                return ev;
            }
            if (!alreadyOpen) {
                solvedMechs.insert("mountain_winch_unlocked");
                openedShortcuts.insert("mech_111_winch");
                for (auto& mm : mechs_) if (mm.def.kind == MECH_MOUNTAIN_WINCH) mm.state = 1;
                ev.mountainWinchUnlocked = true;
                ev.shortcutOpened = true;
                ev.expReward = 140;
                ev.message = "Đã mở khóa Tời Cáp đường tắt hai chiều Am Đá ↔ Chân Núi! Tương tác lại để di chuyển.";
                return ev;
            }
            ev.mountainWinchUsed = true;
            ev.mountainWinchOrder = m.def.order;
            ev.message = (m.def.order == 1)
                ? "Trượt tời cáp nhanh từ Am Đá Tuyết Phong về Chân Núi!"
                : "Kéo tời cáp nhanh từ Chân Núi lên Am Đá Tuyết Phong!";
            return ev;
        } else if (m.def.kind == MECH_CAVE_CLUE_TABLET) {
            m.state = 1;
            solvedMechs.insert(m.def.id);
            ev.caveClueRead = true;
            ev.brokenId = m.def.id;
            ev.message = m.def.hint.empty()
                ? "Bia đá cổ khắc: Đài I ↗ (2), Đài II → (1), Đài III ↘ (3)."
                : m.def.hint;
            return ev;
        } else if (m.def.kind == MECH_CAVE_MIRROR_DIAL) {
            if (solvedMechs.count("cave_mirrors_done") > 0) {
                ev.message = "Ba đài gương thạch anh đã hội tụ ánh sáng, cổng Kho Huyết Nguyệt đã mở!";
                return ev;
            }
            m.state = (m.state + 1) % 4;
            if (caveMirrorAngles && m.def.order >= 1 && m.def.order <= 3) {
                caveMirrorAngles[m.def.order - 1] = m.state;
            }
            ev.caveMirrorRotated = true;
            ev.brokenId = m.def.id;
            static const char* kDirSyms[4] = { "↑ (0)", "→ (1)", "↗ (2)", "↘ (3)" };
            int32_t matched = countCaveMirrorsMatched();
            if (isCaveMirrorsSolved()) {
                solvedMechs.insert("cave_mirrors_done");
                ev.caveMirrorsSolved = true;
                ev.expReward = 150;
                ev.moneyReward = 100;
                ev.message = "Ba tia sáng thạch anh hội tụ (3/3)! Cổng Kho Huyết Nguyệt đã mở!";
            } else {
                bool ok = (m.state == m.def.targetState);
                ev.message = m.def.name + " xoay sang " + std::string(kDirSyms[m.state])
                    + (ok ? " [Khớp mạch sáng!]" : " [Chưa khớp]")
                    + " (" + std::to_string(matched) + "/3)";
            }
            return ev;
        } else if (m.def.kind == MECH_SPIRIT_SEAL_PILLAR) {
            const bool alreadyClaimed = hasSpiritSeal || (solvedMechs.count("spirit_seal_altar_claimed") > 0);
            if (alreadyClaimed) {
                m.state = 2;
                ev.spiritPillarsLitCount = countSpiritPillarsLit();
                ev.message = "Trụ Linh đã sáng rực. Ấn Linh tại Hồ Tịnh Linh đã được thu nhận (Đã nhận).";
                return ev;
            }
            if (m.state >= 2 || solvedMechs.count(m.def.id) > 0) {
                m.state = 2;
                int32_t lit = countSpiritPillarsLit();
                ev.spiritPillarsLitCount = lit;
                if (lit >= 2) {
                    ev.message = m.def.name + " đã sáng (2/2). Hãy chạm Bệ Lễ Tịnh Linh ở giữa để nhận Ấn Linh!";
                } else {
                    ev.message = m.def.name + " đã được thắp sáng (" + std::to_string(lit) + "/2). Hãy thắp Trụ Linh còn lại!";
                }
                return ev;
            }
            m.state = 2;
            solvedMechs.insert(m.def.id);
            int32_t lit = countSpiritPillarsLit();
            for (auto& mm : mechs_) {
                if (mm.def.kind == MECH_SPIRIT_SEAL_ALTAR && mm.state < 2) {
                    mm.state = (lit >= 2) ? 1 : 0;
                }
            }
            ev.spiritPillarLit = true;
            ev.spiritPillarsLitCount = lit;
            ev.brokenId = m.def.id;
            ev.expReward = 60;
            if (lit >= 2) {
                ev.message = "Đã thắp " + m.def.name + " (2/2)! Bệ Lễ Tịnh Linh đã thức tỉnh — hãy chạm bệ giữa để nhận Ấn Linh.";
            } else {
                ev.message = "Đã thắp " + m.def.name + " (" + std::to_string(lit) + "/2). Hãy thắp Trụ Linh còn lại!";
            }
            return ev;
        } else if (m.def.kind == MECH_SPIRIT_SEAL_ALTAR) {
            const bool alreadyClaimed = hasSpiritSeal || m.state >= 2 || (solvedMechs.count("spirit_seal_altar_claimed") > 0);
            if (alreadyClaimed) {
                m.state = 2;
                ev.spiritPillarsLitCount = countSpiritPillarsLit();
                ev.message = "Ấn Linh tại Hồ Tịnh Linh đã được thu nhận (Đã nhận).";
                return ev;
            }
            int32_t lit = countSpiritPillarsLit();
            ev.spiritPillarsLitCount = lit;
            if (lit < 2) {
                ev.message = "Bệ Lễ Tịnh Linh chưa đủ linh khí (" + std::to_string(lit)
                    + "/2 trụ). Hãy thắp sáng cả hai Trụ Linh Tây và Đông trước!";
                return ev;
            }
            // Defer marking claimed until ExpansionEngine atomically grants qst_an_linh + hasSpiritSeal
            ev.spiritAltarClaimed = true;
            ev.brokenId = m.def.id;
            ev.message = "Linh khí hội tụ tại Bệ Lễ Tịnh Linh! Kết tinh Ấn Linh!";
            return ev;
        }
    }
    return ev;
}

bool MapMechanismSystem::hasNearbyInteractable(float px, float py, std::string& outLabel) const {
    int32_t spiritLit = countSpiritPillarsLit();
    bool spiritDone = false;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_SPIRIT_SEAL_ALTAR && m.state >= 2) { spiritDone = true; break; }
    }
    for (const auto& m : mechs_) {
        if (m.state == 2 && m.def.kind != MECH_CAVE_MIRROR_DIAL && m.def.kind != MECH_CAVE_CLUE_TABLET
            && m.def.kind != MECH_MOUNTAIN_WINCH
            && m.def.kind != MECH_SPIRIT_SEAL_PILLAR && m.def.kind != MECH_SPIRIT_SEAL_ALTAR) continue;
        if (m.def.kind != MECH_STONE_RUNE && m.def.kind != MECH_SHORTCUT_LEVER &&
            m.def.kind != MECH_MIST_BELL && m.def.kind != MECH_CRYSTAL_PRISM &&
            m.def.kind != MECH_ELEVATOR_LEVER && m.def.kind != MECH_STATUE_ROTATE &&
            m.def.kind != MECH_TEMPLE_LANTERN && m.def.kind != MECH_TEMPLE_BELL &&
            m.def.kind != MECH_TEMPLE_RUNE_DISC && m.def.kind != MECH_CAVE_HIDDEN_LANTERN &&
            m.def.kind != MECH_CAVE_CLUE_TABLET && m.def.kind != MECH_CAVE_MIRROR_DIAL &&
            m.def.kind != MECH_MOUNTAIN_WINCH &&
            m.def.kind != MECH_SPIRIT_SEAL_PILLAR && m.def.kind != MECH_SPIRIT_SEAL_ALTAR) continue;
        if (m.def.kind == MECH_SPIRIT_SEAL_PILLAR || m.def.kind == MECH_SPIRIT_SEAL_ALTAR) {
            if (std::fabs(px - m.def.x) > 56.0f || std::fabs(py - m.def.y) > 32.0f) continue;
            if (m.def.kind == MECH_SPIRIT_SEAL_PILLAR) {
                if (spiritDone) outLabel = m.def.name + " (Đã nhận)";
                else if (m.state >= 2) outLabel = m.def.name + " (Đã thắp " + std::to_string(spiritLit) + "/2)";
                else outLabel = "Thắp " + m.def.name + " (" + std::to_string(spiritLit) + "/2)";
            } else {
                if (spiritDone) outLabel = "Bệ Lễ Tịnh Linh (Đã nhận)";
                else if (spiritLit >= 2) outLabel = "Nhận Ấn Linh (2/2)";
                else outLabel = "Bệ Lễ Tịnh Linh (" + std::to_string(spiritLit) + "/2)";
            }
            return true;
        }
        if (std::hypot(px - m.def.x, py - m.def.y) <= 56.0f) {
            outLabel = m.def.name;
            return true;
        }
    }
    return false;
}

int32_t MapMechanismSystem::countSpiritPillarsLit() const {
    int32_t c = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_SPIRIT_SEAL_PILLAR && m.state >= 2) c++;
    }
    return c;
}

int32_t MapMechanismSystem::countBrokenCocoons() const {
    int32_t c = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_SEAL_COCOON && m.state == 2) c++;
    }
    return c;
}

int32_t MapMechanismSystem::totalCocoons() const {
    int32_t c = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_SEAL_COCOON) c++;
    }
    return c;
}

int32_t MapMechanismSystem::puzzleMask() const {
    int32_t mask = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_STONE_RUNE && m.state == 2 && m.def.order >= 1 && m.def.order <= 3) {
            mask |= (1 << (m.def.order - 1));
        }
    }
    if (puzzleSolved_) mask |= (1 << 3);
    return mask;
}

int32_t MapMechanismSystem::shortcutsMask() const {
    int32_t mask = 0;
    int bit = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_SHORTCUT_LEVER) {
            if (m.state == 2) mask |= (1 << bit);
            bit++;
        }
    }
    return mask;
}

int32_t MapMechanismSystem::countTempleMechanismsDone() const {
    int lanTotal = 0, lanDone = 0;
    int bellTotal = 0, bellDone = 0;
    int runeTotal = 0, runeDone = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_TEMPLE_LANTERN) { lanTotal++; if (m.state == 2) lanDone++; }
        else if (m.def.kind == MECH_TEMPLE_BELL) { bellTotal++; if (m.state == 2) bellDone++; }
        else if (m.def.kind == MECH_TEMPLE_RUNE_DISC) { runeTotal++; if (m.state == 2) runeDone++; }
    }
    int done = 0;
    if (lanTotal > 0 && lanDone >= lanTotal) done++;
    if (bellTotal > 0 && bellDone >= bellTotal) done++;
    if (runeTotal > 0 && runeDone >= runeTotal) done++;
    return done;
}

bool MapMechanismSystem::isTempleBossGateReady() const {
    return countTempleMechanismsDone() >= 3;
}

int32_t MapMechanismSystem::countCaveMirrorsMatched() const {
    int32_t matched = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_CAVE_MIRROR_DIAL && m.state == m.def.targetState) matched++;
    }
    return matched;
}

bool MapMechanismSystem::isCaveMirrorsSolved() const {
    int32_t total = 0, matched = 0;
    for (const auto& m : mechs_) {
        if (m.def.kind == MECH_CAVE_MIRROR_DIAL) {
            total++;
            if (m.state == m.def.targetState) matched++;
        }
    }
    return total >= 3 && matched >= total;
}

} // namespace ns3exp
