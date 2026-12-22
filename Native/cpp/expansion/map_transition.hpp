#pragma once

#include <cstdint>
#include <string>

namespace ns3exp {

enum TransitionPhase : int32_t {
    TRANS_IDLE     = 0,
    TRANS_FADE_OUT = 1,
    TRANS_COMMIT   = 2,
    TRANS_FADE_IN  = 3
};

class MapTransition {
public:
    static constexpr float FADE_OUT_SEC = 0.25f;
    static constexpr float FADE_IN_SEC  = 0.25f;
    static constexpr float BANNER_SEC   = 2.40f;

    void reset();
    bool begin(int32_t fromMapId, int32_t targetMapId, const std::string& targetPortalId,
               const std::string& destName);

    // Returns true exactly once when fade-out completes and engine should commit map load
    bool step(float dt);
    void notifyLoadCommitted(const std::string& loadedMapName, const std::string& loadedSubtitle);
    void rollback(const std::string& reason);

    bool isActive() const { return phase_ != TRANS_IDLE; }
    bool isBlockingInput() const { return phase_ == TRANS_FADE_OUT || phase_ == TRANS_COMMIT; }
    int32_t phase() const { return phase_; }
    float fadeAlpha() const { return fadeAlpha_; }
    float bannerTimer() const { return bannerTimer_; }
    const std::string& bannerTitle() const { return bannerTitle_; }
    const std::string& bannerSubtitle() const { return bannerSubtitle_; }
    int32_t fromMapId() const { return fromMapId_; }
    int32_t targetMapId() const { return targetMapId_; }
    const std::string& targetPortalId() const { return targetPortalId_; }
    const std::string& lastError() const { return lastError_; }

private:
    int32_t phase_ = TRANS_IDLE;
    int32_t fromMapId_ = 101;
    int32_t targetMapId_ = 101;
    std::string targetPortalId_;
    std::string bannerTitle_;
    std::string bannerSubtitle_;
    std::string lastError_;
    float timer_ = 0.0f;
    float fadeAlpha_ = 0.0f;
    float bannerTimer_ = 0.0f;
};

} // namespace ns3exp
