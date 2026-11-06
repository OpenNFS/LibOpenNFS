#pragma once
#include "../Entities/TrackTextureAsset.h"
#include <algorithm>
#include <array>

namespace LibOpenNFS::NFS2 {
    inline std::vector<glm::vec2> TextureCoordinates(uint16_t alignmentData, TrackTextureAsset const &texture) {
        constexpr unsigned mirrorU = 0x10, mirrorV = 0x40;
        constexpr unsigned turn90 = 0x02, turn180 = 0x04, turn270 = 0x08;
        unsigned const flags = alignmentData >> 8;
        // COL byte +3: mirror first, then turn. These flags have priority:
        // U wins over V, and 90 wins over 180 over 270 if several are set.
        // NFS3 PS1 uses the same permutation: PAL 80067b18/800c49bc.
        std::array<unsigned,4> order{0,1,2,3};
        if (flags & mirrorU) order = {1,0,3,2};
        else if (flags & mirrorV) order = {3,2,1,0};
        unsigned turn = 0;
        if (flags & turn90) turn = order[1] >= order[0] ? 1 : 3;
        else if (flags & turn180) turn = 2;
        else if (flags & turn270) turn = order[0] <= order[1] ? 3 : 1;
        std::rotate(order.begin(), order.begin() + turn, order.end());
        constexpr std::array<glm::vec2,4> corners{{{0,0},{1,0},{1,1},{0,1}}};
        constexpr unsigned vertices[]{0,1,2,0,2,3};
        std::vector<glm::vec2> result;
        for (auto vertex : vertices) {
            auto const corner = std::find(order.begin(), order.end(), vertex ^ 1u) - order.begin();
            result.push_back(corners[corner] * glm::vec2(texture.maxU, texture.maxV));
        }
        return result;
    }
}
