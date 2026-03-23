#pragma once
#include "FRD/TrkBlock.h"
#include "FRD/VRoadBlock.h"
#include "FRD/FrdFile.h"
#include "FRD/AnimBlock.h"
#include "SpeedFile.h"

namespace LibOpenNFS::NFS4 {
    struct AnimatedObject {
        unsigned entityIndex{}; // Index in the flattened global render-object list.
        bool collisionCandidate{}; // Only the first global chunk is in the collision table.
        std::vector<glm::vec3> vertices;
        std::vector<AnimKeyframe> keyframes;
        std::uint16_t delay{};
    };

    inline std::vector<AnimatedObject> CollectAnimatedObjects(FrdFile const &frd) {
        std::vector<AnimatedObject> objects;
        unsigned entityIndex = 0;
        for (unsigned chunk = 0; chunk < frd.globalObjects.size(); ++chunk) {
            auto const &source = frd.globalObjects[chunk];
            for (unsigned index = 0; index < source.objectHeaders.size(); ++index, ++entityIndex) {
                auto const &header = source.objectHeaders[index];
                if (header.type != XObjHeader::Type::ANIMATED || header.nVertices == 0) continue;
                auto const &animation = static_cast<AnimBlock const &>(*source.objectBlocks.at(index));
                objects.push_back({entityIndex, chunk == 0, animation.vertices, animation.keyframes, animation.delay});
            }
        }
        return objects;
    }
    // Preserve original FRD coordinates, polygon indices and byte-grid bounds.
    // Render meshes cannot reconstruct these after scaling and triangulation.
    struct CollisionBlock {
        TrkBlockHeader header;
        std::vector<glm::vec3> vertices;
        std::vector<POLYVROADDATA> polygonRoad;
        std::array<std::vector<Polygon>,11> polygons;
        std::vector<RefExtraObject> objectReferences;
        std::vector<RefExtraObject2> polygonObjectReferences;
    };
    struct CollisionData {
        std::vector<VRoadBlock> virtualRoad;
        std::vector<float> ceilingHeights; // HEIGHTS.SIM, original unscaled coordinates.
        std::vector<CollisionBlock> blocks;
        std::vector<AnimatedObject> animatedObjects;
        SpeedFile forwardSpeed, reverseSpeed;
    };
}
