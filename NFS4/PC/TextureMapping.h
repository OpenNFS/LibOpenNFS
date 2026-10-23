#pragma once

#include "Common.h"
#include "../../Entities/TrackTextureAsset.h"
#include <array>

namespace LibOpenNFS::NFS4 {
    inline std::vector<glm::vec2> TextureCoordinates(Polygon const &polygon, TrackTextureAsset const &texture) {
        // FRD bits 2..3 are a quarter-turn count, not independent rotate/invert
        // switches. The original renderer feeds its UV table to polygon corners
        // 1,0,3,2. Pixels are stored top-down, so V increases down the image.
        constexpr std::array<glm::vec2, 4> corners{{{0,0}, {1,0}, {1,1}, {0,1}}};
        constexpr std::array<unsigned, 6> triangles{0,1,2,0,2,3};
        std::vector<glm::vec2> result;
        result.reserve(triangles.size());
        for (auto vertex : triangles) {
            auto uv = corners[((vertex ^ 1u) + polygon.rotate()) % 4];
            if (polygon.mirror_x()) uv.x = 1 - uv.x;
            if (polygon.mirror_y()) uv.y = 1 - uv.y;
            result.push_back(uv * glm::vec2(texture.maxU, texture.maxV));
        }
        return result;
    }
}
