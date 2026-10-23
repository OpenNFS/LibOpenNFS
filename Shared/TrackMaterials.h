#pragma once
#include "../Entities/TrackTextureAsset.h"
#include <map>

namespace LibOpenNFS::Shared {
    inline void CentreProp(TrackEntity &object) {
        if (object.geometry.m_vertices.empty())
            return;
        auto minimum = object.geometry.m_vertices.front(), maximum = minimum;
        for (auto const &vertex : object.geometry.m_vertices) {
            minimum = glm::min(minimum, vertex);
            maximum = glm::max(maximum, vertex);
        }
        auto const centre = (minimum + maximum) * .5f;
        for (auto &vertex : object.geometry.m_vertices)
            vertex -= centre;
        object.geometry.position += centre;
        object.geometry.initialPosition += centre;
    }
    inline void SplitTrackMaterials(std::vector<TrackEntity> &objects, std::map<uint32_t, TrackTextureAsset> const &textures) {
        // Material attachments belong to individual textures, not collision
        // flags. Split mixed meshes so only the emissive polygons blend.
        std::vector<TrackEntity> materialObjects;
        for (auto &object : objects) {
            bool opaque = false, additive = false;
            for (auto texture : object.geometry.m_textureIndices) {
                if (textures.at(texture).blend == TrackBlend::Additive)
                    additive = true;
                else
                    opaque = true;
            }
            if (!opaque || !additive) {
                object.blend = additive ? TrackBlend::Additive : TrackBlend::Opaque;
                if (additive)
                    object.collidable = object.dynamic = false;
                materialObjects.push_back(std::move(object));
                continue;
            }
            for (auto blend : {TrackBlend::Opaque, TrackBlend::Additive}) {
                auto part = object;
                auto &geometry = part.geometry;
                geometry.m_vertices.clear();
                geometry.m_normals.clear();
                geometry.m_uvs.clear();
                geometry.m_textureIndices.clear();
                geometry.m_shadingData.clear();
                geometry.m_vertexIndices.clear();
                geometry.m_debugData.clear();
                geometry.textureAnimations.clear();
                auto const &source = object.geometry;
                for (std::size_t vertex = 0; vertex < source.m_vertices.size(); ++vertex) {
                    if (textures.at(source.m_textureIndices[vertex]).blend != blend)
                        continue;
                    for (auto const &animation : source.textureAnimations)
                        if (animation.firstVertex == vertex) {
                            auto copy = animation;
                            copy.firstVertex = geometry.m_vertices.size();
                            geometry.textureAnimations.push_back(std::move(copy));
                        }
                    geometry.m_vertexIndices.push_back(static_cast<uint32_t>(geometry.m_vertices.size()));
                    geometry.m_vertices.push_back(source.m_vertices[vertex]);
                    geometry.m_normals.push_back(source.m_normals[vertex]);
                    geometry.m_uvs.push_back(source.m_uvs[vertex]);
                    geometry.m_textureIndices.push_back(source.m_textureIndices[vertex]);
                    geometry.m_shadingData.push_back(source.m_shadingData[vertex]);
                    geometry.m_debugData.push_back(source.m_debugData[vertex]);
                }
                if (geometry.m_vertices.empty())
                    continue;
                part.blend = blend;
                if (blend == TrackBlend::Additive)
                    part.collidable = part.dynamic = false;
                materialObjects.push_back(std::move(part));
            }
        }
        objects = std::move(materialObjects);
    }
} // namespace LibOpenNFS::Shared
