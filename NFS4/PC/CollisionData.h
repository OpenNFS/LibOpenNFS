#pragma once
#include "FRD/TrkBlock.h"
#include "FRD/VRoadBlock.h"

namespace LibOpenNFS::NFS4 {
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
    };
}
