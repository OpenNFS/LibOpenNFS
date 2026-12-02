#include "StructureRefBlock.h"

#include "Common/Logging.h"

using namespace LibOpenNFS::NFS2;

StructureRefBlock::StructureRefBlock(std::ifstream &trk) {
    ASSERT(this->StructureRefBlock::_SerializeIn(trk), "Failed to serialize StructureRefBlock from file stream");
}

bool StructureRefBlock::_SerializeIn(std::ifstream &ifstream) {
    std::streamoff padCheck = ifstream.tellg();

    onfs_check(safe_read(ifstream, recSize));
    onfs_check(safe_read(ifstream, recType));
    onfs_check(safe_read(ifstream, structureRef));

    if (recType == 1) {
        // Fixed type
        onfs_check(safe_read(ifstream, refCoordinates));
    } else if (recType == 3) {
        // Animated type
        onfs_check(safe_read(ifstream, animLength));
        onfs_check(safe_read(ifstream, animDelay));
        animKeyframes.resize(animLength);
        onfs_check(safe_read(ifstream, animKeyframes));
    } else if (recType == 4) {
        // Static mesh placement linked to the block's XBID 11 collision record.
        onfs_check(recSize >= 20);
        onfs_check(safe_read(ifstream, refCoordinates));
        uint32_t index;
        onfs_check(safe_read(ifstream, index));
        trackObjectIndex = index;
    } else {
        LogDebug("Unknown Structure Reference type: %d Size: %d StructRef: %d", (int)recType, (int)recSize, (int)structureRef);
        return true;
    }

    ifstream.seekg(recSize - (ifstream.tellg() - padCheck), std::ios_base::cur); // Eat possible padding

    return true;
}

void StructureRefBlock::_SerializeOut(std::ofstream &ofstream) {
    ASSERT(false, "StructureRefBlock output serialization is not currently implemented");
}
