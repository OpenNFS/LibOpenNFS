#pragma once
#include "Units.h"
#include "../Entities/TrackEntity.h"
#include <algorithm>

namespace LibOpenNFS::NFS2 {
    inline void DecodeAnimation(TrackEntity &entity) {
        constexpr float ticksPerSecond = 64.f;
        entity.animation.clear();
        for (auto const &frame : entity.animKeyframes) {
            auto const &q = frame.od;
            glm::quat rotation(float(q.w), float(q.x), -float(q.y), -float(q.z));
            rotation = glm::dot(rotation, rotation) > 0 ? glm::normalize(rotation) : glm::quat(1,0,0,0);
            entity.animation.push_back({glm::vec3(frame.pt) * TRACK_SCALE_FACTOR, rotation});
        }
        entity.animationFrameSeconds = std::max(1u, unsigned(entity.animDelay)) / ticksPerSecond;
    }
}
