#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <utility>
#include <vector>

namespace LibOpenNFS::NFS4 {
    // Original 0x0041c360. Forward and reverse races use SPDFA.BIN and SPDRA.BIN.
    // Keep packed speed/lane data intact for the original AI's separate readers.
    struct SpeedFile {
        std::vector<std::uint8_t> packedSpeeds;
        std::vector<std::uint8_t> lanes;
        std::vector<float> recoveryOffsets;
    };

    inline bool LoadSpeedFile(std::filesystem::path const &path, std::size_t rowCount, SpeedFile &result) {
        if (rowCount == 0 || rowCount > (std::numeric_limits<std::size_t>::max() - 1) / 6) return false;
        auto const speedBytes = (rowCount + 1) / 2;
        auto const legacySize = speedBytes + rowCount;
        auto const fullSize = legacySize + rowCount * sizeof(float);
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        if (!input) return false;
        auto const size = input.tellg();
        if (size != static_cast<std::streamoff>(legacySize) && size != static_cast<std::streamoff>(fullSize)) return false;
        input.seekg(0);
        SpeedFile loaded;
        loaded.packedSpeeds.resize(speedBytes);
        loaded.lanes.resize(rowCount);
        if (!input.read(reinterpret_cast<char *>(loaded.packedSpeeds.data()), speedBytes) ||
            !input.read(reinterpret_cast<char *>(loaded.lanes.data()), rowCount)) return false;
        if (size == static_cast<std::streamoff>(fullSize)) {
            loaded.recoveryOffsets.reserve(rowCount);
            for (std::size_t row = 0; row < rowCount; ++row) {
                unsigned char bytes[4];
                if (!input.read(reinterpret_cast<char *>(bytes), 4)) return false;
                std::uint32_t const bits = std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) |
                    (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
                float const offset = std::bit_cast<float>(bits);
                if (!std::isfinite(offset)) return false;
                loaded.recoveryOffsets.push_back(offset);
            }
        }
        // Legacy files have no float array; the simulation derives offsets from
        // each lane byte's high nibble and the original virtual-road widths.
        result = std::move(loaded);
        return true;
    }
}
