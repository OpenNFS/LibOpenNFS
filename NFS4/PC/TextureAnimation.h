#pragma once
#include "TextureMapping.h"
#include <map>
#include <span>

namespace LibOpenNFS::NFS4 {
    inline void DecodeTextureAnimations(TrackGeometry &geometry, std::span<Polygon const> polygons,
                                        std::map<uint32_t,TrackTextureAsset> const &textures, uint32_t textureBase = 0) {
        constexpr unsigned scrollingTexture = 0x2000;
        constexpr float ticksPerSecond = 64.f;
        for (size_t polygonIndex = 0; polygonIndex < polygons.size(); ++polygonIndex) {
            auto const &polygon = polygons[polygonIndex];
            unsigned const count = polygon.animFlags & 7;
            if (count < 2 || (polygon.texflags & scrollingTexture)) continue;
            TrackTextureAnimation animation;
            animation.firstVertex = polygonIndex * 6;
            animation.frameSeconds = std::max(1u, unsigned(polygon.animFlags >> 3)) / ticksPerSecond;
            for (unsigned frame = 0; frame < count; ++frame) {
                auto const id = polygon.texture_id() + textureBase + frame;
                animation.frames.push_back({id, TextureCoordinates(polygon, textures.at(id))});
            }
            geometry.textureAnimations.push_back(std::move(animation));
        }
    }
}
