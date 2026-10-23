#pragma once
#include "../Entities/TrackEntity.h"
#include <algorithm>

namespace LibOpenNFS::NFS2 {
    inline void DecodeAnimation(TrackEntity &entity) {
        // NFS2 path positions use the same integer units as structure origins,
        // not the 16.16 positions consumed by the old common animation path.
        constexpr glm::vec3 positionScale(-.00001f, .00001f, .00001f);
        constexpr float ticksPerSecond = 64.f;
        entity.animation.clear();
        for (auto const &frame : entity.animKeyframes) {
            auto const &q = frame.od;
            glm::quat rotation(float(q.w), float(q.x), -float(q.y), -float(q.z));
            rotation = glm::dot(rotation, rotation) > 0 ? glm::normalize(rotation) : glm::quat(1,0,0,0);
            entity.animation.push_back({glm::vec3(frame.pt) * positionScale, rotation});
        }
        entity.animationFrameSeconds = std::max(1u, unsigned(entity.animDelay)) / ticksPerSecond;
    }
}
