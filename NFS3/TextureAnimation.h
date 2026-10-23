#pragma once
#include "FRD/FrdFile.h"
#include "../Entities/TrackTextureAsset.h"
#include <map>
#include <span>

namespace LibOpenNFS::NFS3 {
    inline void DecodeTextureAnimations(TrackGeometry &geometry, std::span<PolygonData const> polygons,
                                        FrdFile const &frd, std::map<uint32_t,TrackTextureAsset> const &textures, bool invertU = false) {
        constexpr unsigned animatedTexture = 0x04;
        constexpr float ticksPerSecond = 64.f;
        for (size_t polygonIndex = 0; polygonIndex < polygons.size(); ++polygonIndex) {
            auto const &polygon = polygons[polygonIndex];
            if (!(polygon.flags & animatedTexture)) continue;
            unsigned const count = polygon.unknown2 & 7;
            if (count < 2 || size_t(polygon.textureId) + count > frd.textureBlocks.size()) continue;
            TrackTextureAnimation animation;
            animation.firstVertex = polygonIndex * 6;
            animation.frameSeconds = std::max(1u, unsigned(polygon.unknown2 >> 3)) / ticksPerSecond;
            for (unsigned frame = 0; frame < count; ++frame) {
                auto block = frd.textureBlocks[polygon.textureId + frame];
                auto const &texture = textures.at(block.qfsIndex);
                animation.frames.push_back({block.qfsIndex, texture.ScaleUVs(block.GetUVs(), invertU, false)});
            }
            geometry.textureAnimations.push_back(std::move(animation));
        }
    }
}
