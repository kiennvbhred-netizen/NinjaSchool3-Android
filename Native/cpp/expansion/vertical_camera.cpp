#include "vertical_camera.hpp"
#include <algorithm>
#include <cmath>

namespace ns3exp {

static float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

void VerticalCamera::reset(float x, float y, float viewW, float viewH, float worldW, float worldH) {
    float maxX = std::max(0.0f, worldW - viewW);
    float maxY = std::max(0.0f, worldH - viewH);
    camX_ = clampf(x - viewW * 0.42f, 0.0f, maxX);
    camY_ = (worldH <= viewH + 1.0f) ? 0.0f : clampf(y - viewH * 0.64f, 0.0f, maxY);
    lookAheadX_ = 0.0f;
    fallOffsetY_ = 0.0f;
    cutsceneTimer_ = 0.0f;
}

void VerticalCamera::setPosition(float x, float y, float viewW, float viewH, float worldW, float worldH) {
    float maxX = std::max(0.0f, worldW - viewW);
    float maxY = std::max(0.0f, worldH - viewH);
    camX_ = clampf(x, 0.0f, maxX);
    camY_ = (worldH <= viewH + 1.0f) ? 0.0f : clampf(y, 0.0f, maxY);
}

void VerticalCamera::startFocusCutscene(float focusX, float focusY, float durationSec) {
    cutsceneX_ = focusX;
    cutsceneY_ = focusY;
    cutsceneTimer_ = std::max(0.2f, durationSec);
}

void VerticalCamera::skipCutscene() {
    cutsceneTimer_ = 0.0f;
}

void VerticalCamera::update(float dt, float targetX, float targetY, float targetVx, float targetVy,
                            int32_t facing, float viewW, float viewH, float worldW, float worldH,
                            bool multiLayer, bool bossArenaActive, float bossX, float bossY) {
    float maxX = std::max(0.0f, worldW - viewW);
    float maxY = std::max(0.0f, worldH - viewH);

    // Cutscene pan (e.g., 3-Seal Stone Door opening)
    if (cutsceneTimer_ > 0.0f) {
        cutsceneTimer_ = std::max(0.0f, cutsceneTimer_ - dt);
        float wantX = clampf(cutsceneX_ - viewW * 0.5f, 0.0f, maxX);
        float wantY = (worldH <= viewH + 1.0f) ? 0.0f : clampf(cutsceneY_ - viewH * 0.55f, 0.0f, maxY);
        float alpha = clampf(dt * 5.5f, 0.0f, 1.0f);
        camX_ = clampf(camX_ + (wantX - camX_) * alpha, 0.0f, maxX);
        camY_ = (worldH <= viewH + 1.0f) ? 0.0f : clampf(camY_ + (wantY - camY_) * alpha, 0.0f, maxY);
        return;
    }

    // Horizontal look-ahead based on facing & velocity
    float desiredLookX = (std::fabs(targetVx) > 20.0f)
        ? (targetVx > 0.0f ? 34.0f : -34.0f)
        : (facing >= 0 ? 18.0f : -18.0f);
    lookAheadX_ += (desiredLookX - lookAheadX_) * clampf(dt * 4.5f, 0.0f, 1.0f);

    float anchorX = targetX + lookAheadX_;
    float anchorY = targetY;

    // Boss Arena framing: keep both Hero and Boss in view smoothly when possible
    if (bossArenaActive && bossX > 1.0f) {
        anchorX = targetX * 0.65f + bossX * 0.35f;
        anchorY = targetY * 0.72f + bossY * 0.28f;
    }

    float wantX = clampf(anchorX - viewW * 0.45f, 0.0f, maxX);
    float alphaX = clampf(dt * 8.0f, 0.0f, 1.0f);
    camX_ = clampf(camX_ + (wantX - camX_) * alphaX, 0.0f, maxX);

    // Legacy single-layer maps: lock camY = 0
    if (!multiLayer || worldH <= viewH + 1.0f) {
        camY_ = 0.0f;
        fallOffsetY_ = 0.0f;
        return;
    }

    // Vertical fall look-down so landing surface is clearly visible
    float desiredFallY = (targetVy > 130.0f) ? 44.0f : (targetVy > 60.0f ? 20.0f : 0.0f);
    fallOffsetY_ += (desiredFallY - fallOffsetY_) * clampf(dt * 6.5f, 0.0f, 1.0f);

    // Vertical deadzone (+/- 22 logical units) prevents jitter during normal jumps
    float idealCamY = anchorY - viewH * 0.62f + fallOffsetY_;
    float diffY = idealCamY - camY_;
    float deadzone = (targetVy > 130.0f || bossArenaActive) ? 8.0f : 22.0f;
    float wantY = camY_;
    if (diffY > deadzone) {
        wantY = idealCamY - deadzone;
    } else if (diffY < -deadzone) {
        wantY = idealCamY + deadzone;
    }
    wantY = clampf(wantY, 0.0f, maxY);

    float alphaY = clampf(dt * (targetVy > 130.0f ? 9.0f : 6.5f), 0.0f, 1.0f);
    camY_ = clampf(camY_ + (wantY - camY_) * alphaY, 0.0f, maxY);
}

} // namespace ns3exp
