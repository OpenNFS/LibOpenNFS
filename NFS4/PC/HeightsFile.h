#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

namespace LibOpenNFS::NFS4 {
    // Original 0x00439c10: HEIGHTS.SIM is one little-endian float per road row.
    // Tracks without this optional file use ten original world units throughout.
    inline bool LoadCeilingHeights(std::filesystem::path const &path, std::size_t rowCount,
                                  std::vector<float> &heights) {
        if (!std::filesystem::exists(path)) {
            heights.assign(rowCount,10.0f);
            return true;
        }
        std::ifstream input(path,std::ios::binary);
        if (!input || std::filesystem::file_size(path) != rowCount * sizeof(float)) return false;
        std::vector<float> loaded;
        loaded.reserve(rowCount);
        for (std::size_t row = 0; row < rowCount; ++row) {
            unsigned char bytes[4];
            if (!input.read(reinterpret_cast<char *>(bytes),4)) return false;
            std::uint32_t const bits = std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) |
                                       (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
            float const height = std::bit_cast<float>(bits);
            if (!std::isfinite(height)) return false;
            loaded.push_back(height);
        }
        heights = std::move(loaded);
        return true;
    }
}
