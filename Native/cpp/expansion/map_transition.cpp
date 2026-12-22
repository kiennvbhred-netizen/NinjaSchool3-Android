#include "map_transition.hpp"
#include <algorithm>

namespace ns3exp {

void MapTransition::reset() {
    phase_ = TRANS_IDLE;
    timer_ = 0.0f;
    fadeAlpha_ = 0.0f;
    bannerTimer_ = 0.0f;
    lastError_.clear();
}

bool MapTransition::begin(int32_t fromMapId, int32_t targetMapId, const std::string& targetPortalId,
                          const std::string& destName) {
    if (phase_ == TRANS_FADE_OUT || phase_ == TRANS_COMMIT) return false;
    fromMapId_ = fromMapId;
    targetMapId_ = targetMapId;
    targetPortalId_ = targetPortalId;
    bannerTitle_ = destName;
    lastError_.clear();
    phase_ = TRANS_FADE_OUT;
    timer_ = 0.0f;
    fadeAlpha_ = 0.0f;
    return true;
}

bool MapTransition::step(float dt) {
    if (bannerTimer_ > 0.0f) {
        bannerTimer_ = std::max(0.0f, bannerTimer_ - dt);
    }
    if (phase_ == TRANS_FADE_OUT) {
        timer_ += dt;
        fadeAlpha_ = std::min(1.0f, timer_ / FADE_OUT_SEC);
        if (timer_ >= FADE_OUT_SEC) {
            phase_ = TRANS_COMMIT;
            fadeAlpha_ = 1.0f;
            return true;
        }
    } else if (phase_ == TRANS_FADE_IN) {
        timer_ += dt;
        fadeAlpha_ = std::max(0.0f, 1.0f - (timer_ / FADE_IN_SEC));
        if (timer_ >= FADE_IN_SEC) {
            phase_ = TRANS_IDLE;
            fadeAlpha_ = 0.0f;
        }
    }
    return false;
}

void MapTransition::notifyLoadCommitted(const std::string& loadedMapName, const std::string& loadedSubtitle) {
    bannerTitle_ = loadedMapName;
    bannerSubtitle_ = loadedSubtitle;
    bannerTimer_ = BANNER_SEC;
    phase_ = TRANS_FADE_IN;
    timer_ = 0.0f;
    fadeAlpha_ = 1.0f;
}

void MapTransition::rollback(const std::string& reason) {
    lastError_ = reason;
    targetMapId_ = fromMapId_;
    phase_ = TRANS_FADE_IN;
    timer_ = 0.0f;
    fadeAlpha_ = 1.0f;
}

} // namespace ns3exp
