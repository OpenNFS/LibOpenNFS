#pragma once

#include "TrackEntity.h"
#include "lib/glm/glm/vec3.hpp"
#include <optional>

namespace LibOpenNFS {
    class TrackSound : TrackEntity {
    public:
        TrackSound(uint32_t entityID, glm::vec3 position, uint32_t type,
                   std::optional<glm::ivec3> originalPositionQ16 = std::nullopt);

        glm::vec3 position;
        uint32_t type;
        // NFS3/4 FRD coordinates before axis conversion or float rounding.
        // Original spatial audio uses these fixed-point values directly.
        std::optional<glm::ivec3> originalPositionQ16;
    };
} // namespace LibOpenNFS
