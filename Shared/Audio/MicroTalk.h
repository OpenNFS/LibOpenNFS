#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace LibOpenNFS::Shared {
    std::vector<std::int16_t> DecodeMicroTalk(std::span<std::uint8_t const> encoded, std::uint32_t frames, std::uint32_t loopStart,
                                              std::uint32_t loopByteOffset);
}
