#pragma once

#include <cstdint>

namespace ns3exp {

class VerticalCamera {
public:
    VerticalCamera() = default;

    void reset(float x, float y, float viewW, float viewH, float worldW, float worldH);

    // Smooth 2D camera update with deadzone, facing look-ahead, fall look-down, and strict map bounds.
    void update(float dt, float targetX, float targetY, float targetVx, float targetVy,
                int32_t facing, float viewW, float viewH, float worldW, float worldH,
                bool multiLayer, bool bossArenaActive = false, float bossX = 0.0f, float bossY = 0.0f);

    // Briefly pan camera toward an objective (e.g., 3-Seal Stone Gate opening), skippable by player.
    void startFocusCutscene(float focusX, float focusY, float durationSec);
    void skipCutscene();
    bool isCutsceneActive() const { return cutsceneTimer_ > 0.0f; }
    float cutsceneRemaining() const { return cutsceneTimer_; }

    float x() const { return camX_; }
    float y() const { return camY_; }
    void setPosition(float x, float y, float viewW, float viewH, float worldW, float worldH);

private:
    float camX_ = 0.0f;
    float camY_ = 0.0f;
    float lookAheadX_ = 0.0f;
    float fallOffsetY_ = 0.0f;
    float cutsceneTimer_ = 0.0f;
    float cutsceneX_ = 0.0f;
    float cutsceneY_ = 0.0f;
};

} // namespace ns3exp
