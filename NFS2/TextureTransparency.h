#pragma once
#include "../Common/NFSVersion.h"
#include <cstdint>
#include <vector>

namespace LibOpenNFS::NFS2 {
    inline void ApplyTrackColourKey(std::vector<uint8_t> &rgba, NFSVersion version) {
        if (version != NFSVersion::NFS_2 && version != NFSVersion::NFS_2_SE) return;
        // SE archives contain both quantized and full-precision green keys.
        // Monolithic Studios uses (0,248,0) and (0,251,0) in the same archive.
        constexpr uint8_t MinimumGreenKey = 248;
        for (size_t pixel = 0; pixel + 3 < rgba.size(); pixel += 4) {
            bool const keyed = version == NFSVersion::NFS_2_SE ? rgba[pixel + 1] >= MinimumGreenKey : rgba[pixel + 1] == 0;
            if (rgba[pixel] == 0 && rgba[pixel + 2] == 0 && keyed) {
                rgba[pixel] = rgba[pixel + 1] = rgba[pixel + 2] = rgba[pixel + 3] = 0;
            }
        }
    }
}
