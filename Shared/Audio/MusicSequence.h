#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace LibOpenNFS::Shared {
    struct MusicBranch { std::uint8_t minimum{}, maximum{}, next{}; };
    struct MusicSection { std::uint32_t offset{}; std::vector<MusicBranch> branches; };

    // EA PFDx MAP/LIN data, presented as an asset-independent section graph.
    // Format reference: GameAudioPlayer/Specs/EA-MUS.txt (Valery Anisimovsky).
    struct MusicSequence {
        unsigned first{};
        std::vector<MusicSection> sections;

        static MusicSequence Parse(std::span<std::uint8_t const> bytes) {
            constexpr std::size_t HeaderSize = 12, SectionSize = 28, EventSize = 16;
            if (bytes.size() < HeaderSize || bytes[0] != 'P' || bytes[1] != 'F' || bytes[2] != 'D' || bytes[3] != 'x')
                throw std::runtime_error("Invalid music sequence signature");
            unsigned const count = bytes[6];
            std::size_t const offsets = HeaderSize + count * SectionSize + bytes[11] * EventSize;
            if (!count || bytes[5] >= count || bytes[7] != EventSize || offsets + count * 4 != bytes.size())
                throw std::runtime_error("Invalid music sequence tables");
            MusicSequence result;
            result.first = bytes[5];
            for (unsigned index = 0; index < count; ++index) {
                MusicSection section;
                auto const at = offsets + index * 4;
                section.offset = (std::uint32_t(bytes[at]) << 24) | (std::uint32_t(bytes[at + 1]) << 16) |
                                 (std::uint32_t(bytes[at + 2]) << 8) | bytes[at + 3];
                auto const record = HeaderSize + index * SectionSize;
                if (bytes[record + 1] > 8) throw std::runtime_error("Too many music branches");
                for (unsigned branch = 0; branch < bytes[record + 1]; ++branch) {
                    auto const item = record + 4 + branch * 3;
                    MusicBranch value{bytes[item], bytes[item + 1], bytes[item + 2]};
                    if (value.minimum > value.maximum || value.next >= count)
                        throw std::runtime_error("Invalid music branch");
                    section.branches.push_back(value);
                }
                result.sections.push_back(std::move(section));
            }
            return result;
        }
        static MusicSequence Load(std::filesystem::path const &path) {
            std::ifstream file(path, std::ios::binary);
            if (!file || std::filesystem::file_size(path) > 65536) throw std::runtime_error("Cannot read music sequence");
            std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
            return Parse(bytes);
        }
        [[nodiscard]] std::optional<unsigned> Next(unsigned section, unsigned intensity) const {
            for (auto const &branch : sections.at(section).branches)
                if (intensity >= branch.minimum && intensity <= branch.maximum) return branch.next;
            return std::nullopt;
        }
    };
}
