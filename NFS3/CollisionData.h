#pragma once

#include "COL/ColFile.h"
#include "FRD/FrdFile.h"

namespace LibOpenNFS::NFS3 {
    // Original coordinates and quantized collision metadata. Render geometry is
    // reflected/scaled and cannot reconstruct these values without information
    // loss. Keep the FRD polygon order: position records index that order.
    struct CollisionBlock {
        std::vector<glm::vec3> vertices;
        std::vector<PositionData> positions;
        std::vector<PolyVRoadData> polygonRoad;
        std::vector<VRoadData> roadFrames;
        std::vector<RefExtraObject> objectReferences;
        std::array<std::vector<PolygonData>, NUM_POLYGON_BLOCKS> polygons;
        std::array<NeighbourData, 0x12c> neighbours{};
        std::uint32_t firstPosition{};
    };

    struct CollisionData {
        std::vector<CollisionBlock> blocks;
        std::vector<ColVRoad> virtualRoad;
        std::vector<float> ceilingHeights; // simhts.dat: one binary32 height per virtual-road row.
        std::vector<ColStruct3D> objectMeshes;
        std::vector<ColObject> objects;
        std::vector<ColObject> extraObjects;
        std::vector<ExtraObjectBlock> blockObjects;
        std::vector<std::array<ObjectPolyBlock, NUM_POLYOBJ_CHUNKS>> polygonObjects;
    };
}
