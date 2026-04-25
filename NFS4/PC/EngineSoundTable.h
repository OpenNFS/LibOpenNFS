#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <vector>

namespace LibOpenNFS::NFS4 {
    // CRDl files (ENGINE.CTB/ENGINE.LTB and car-specific equivalents).
    // Original 0042fa90 relocates the two pointer arrays; 0042f350 samples them.
    struct EngineSoundLayer {
        static constexpr std::size_t CurveSize = 512;
        std::int8_t bankSlot = -1;
        std::array<std::int8_t, CurveSize> volume{};
        // Middleware pitch code, not a frequency in Hz.
        std::array<std::uint8_t, CurveSize> pitch{};
    };

    struct EngineSoundTable {
        static constexpr std::size_t LayerCount = 8;
        std::array<EngineSoundLayer, LayerCount> layers{};
        // Keep the six header controls until their consumers establish names/units.
        std::array<std::uint32_t, 6> headerControls{};
        std::array<std::uint8_t, 2> headerFlags{};
    };

    inline EngineSoundTable ParseEngineSoundTable(std::span<std::uint8_t const> bytes) {
        constexpr std::size_t HeaderSize = 0x168;
        constexpr std::size_t SlotOffset = 0x20;
        constexpr std::size_t VolumePointers = 0x128;
        constexpr std::size_t PitchPointers = 0x148;
        if (bytes.size() < HeaderSize)
            throw std::runtime_error("Truncated engine sound table header");
        auto little32 = [&](std::size_t offset) {
            return std::uint32_t(bytes[offset]) | (std::uint32_t(bytes[offset + 1]) << 8) | (std::uint32_t(bytes[offset + 2]) << 16) |
                   (std::uint32_t(bytes[offset + 3]) << 24);
        };
        if (little32(0) != 0x6c445243 || bytes[4] != 2 || bytes[5] != 0)
            throw std::runtime_error("Unsupported engine sound table format or relocated pointers");
        EngineSoundTable table;
        table.headerFlags = {bytes[6], bytes[7]};
        for (std::size_t i = 0; i < table.headerControls.size(); ++i)
            table.headerControls[i] = little32(8 + i * 4);
        auto curve = [&](std::size_t pointer) {
            // Offsets are relative to each pointer field, not the file start.
            std::uint64_t const offset = pointer + std::uint64_t(little32(pointer));
            if (offset < HeaderSize || offset > bytes.size() || EngineSoundLayer::CurveSize > bytes.size() - offset)
                throw std::runtime_error("Invalid engine sound curve offset");
            return bytes.subspan(static_cast<std::size_t>(offset), EngineSoundLayer::CurveSize);
        };
        for (std::size_t i = 0; i < table.layers.size(); ++i) {
            auto &layer = table.layers[i];
            layer.bankSlot = std::bit_cast<std::int8_t>(bytes[SlotOffset + i]);
            if (layer.bankSlot < 0)
                continue; // Disabled layers need no curve storage.
            auto const volume = curve(VolumePointers + i * 4);
            auto const pitch = curve(PitchPointers + i * 4);
            for (std::size_t sample = 0; sample < layer.CurveSize; ++sample) {
                layer.volume[sample] = std::bit_cast<std::int8_t>(volume[sample]);
                layer.pitch[sample] = pitch[sample];
            }
        }
        return table;
    }

    inline EngineSoundTable LoadEngineSoundTable(std::filesystem::path const &path) {
        constexpr std::uintmax_t MaxTableBytes = 1024 * 1024;
        auto const size = std::filesystem::file_size(path);
        if (size > MaxTableBytes)
            throw std::runtime_error("Engine sound table exceeds size limit");
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        std::ifstream file(path, std::ios::binary);
        if (!file.read(reinterpret_cast<char *>(bytes.data()), bytes.size()))
            throw std::runtime_error("Cannot read engine sound table");
        return ParseEngineSoundTable(bytes);
    }
} // namespace LibOpenNFS::NFS4
