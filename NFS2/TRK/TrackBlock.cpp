#include "TrackBlock.h"

#include "Common/Logging.h"

using namespace LibOpenNFS::NFS2;

template <typename Platform> TrackBlock<Platform>::TrackBlock(std::ifstream &trk, NFSVersion version) {
    this->version = version;
    ASSERT(this->TrackBlock::_SerializeIn(trk), "Failed to serialize TrackBlock from file stream");
}

template <typename Platform> bool TrackBlock<Platform>::_SerializeIn(std::ifstream &ifstream) {
    std::streampos const trackBlockOffset{ifstream.tellg()};
    // Read Header
    onfs_check(safe_read(ifstream, blockSize));
    onfs_check(safe_read(ifstream, blockSizeDup));
    onfs_check(safe_read(ifstream, nExtraBlocks));
    onfs_check(safe_read(ifstream, unknown));
    onfs_check(safe_read(ifstream, serialNum));
    onfs_check(safe_read(ifstream, clippingRect));
    onfs_check(safe_read(ifstream, extraBlockTblOffset));
    onfs_check(safe_read(ifstream, nStickToNextVerts));
    onfs_check(safe_read(ifstream, nLowResVert));
    onfs_check(safe_read(ifstream, nMedResVert));
    onfs_check(safe_read(ifstream, nHighResVert));
    {
        // TRK stores two polygon groups per LOD, interleaved in
        // low/medium/high order. These last three words are not padding.
        // Keep normalized LOD totals for the shared geometry loader.
        onfs_check(safe_read(ifstream, polygonGroups));
        nLowResPoly = polygonGroups[0] + polygonGroups[1];
        nMedResPoly = polygonGroups[2] + polygonGroups[3];
        nHighResPoly = polygonGroups[4] + polygonGroups[5];
    }

    // Sanity Checks
    if (blockSize != blockSizeDup) {
        LogDebug("   --- Bad Block");
        return false;
    }

    // Read 3D Data
    vertexTable.resize(nStickToNextVerts + nHighResVert);
    onfs_check(safe_read(ifstream, vertexTable));

    polygonTable.resize(nLowResPoly + nMedResPoly + nHighResPoly);
    onfs_check(safe_read(ifstream, polygonTable));

    // Read Extrablock data
    ifstream.seekg((uint32_t)trackBlockOffset + 64u + extraBlockTblOffset, std::ios_base::beg);
    // Get extrablock offsets (relative to beginning of TrackBlock)
    extraBlockOffsets.resize(nExtraBlocks);
    onfs_check(safe_read(ifstream, extraBlockOffsets));

    for (uint32_t extraBlockIdx = 0; extraBlockIdx < nExtraBlocks; ++extraBlockIdx) {
        ifstream.seekg((uint32_t)trackBlockOffset + extraBlockOffsets[extraBlockIdx], std::ios_base::beg);
        extraObjectBlocks.push_back(ExtraObjectBlock<Platform>(ifstream, this->version));
        // Map the the block type to the vector index, original ordering is then maintained for output serialisation
        extraObjectBlockMap[(ExtraBlockID)extraObjectBlocks.back().id] = extraBlockIdx;
    }

    return true;
}

template <typename Platform> void TrackBlock<Platform>::_SerializeOut(std::ofstream &ofstream) {
    ASSERT(false, "TrackBlock output serialization is not currently implemented");
}

template <typename Platform>
ExtraObjectBlock<Platform> TrackBlock<Platform>::GetExtraObjectBlock(ExtraBlockID const eBlockType) {
    return extraObjectBlocks[extraObjectBlockMap[eBlockType]];
}

template <typename Platform> bool TrackBlock<Platform>::IsBlockPresent(ExtraBlockID const eBlockType) const {
    return extraObjectBlockMap.contains(eBlockType);
}

template class LibOpenNFS::NFS2::TrackBlock<PS1>;
template class LibOpenNFS::NFS2::TrackBlock<PC>;
