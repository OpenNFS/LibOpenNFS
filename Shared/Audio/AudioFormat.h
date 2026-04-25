#pragma once
#include <cstdint>

namespace LibOpenNFS::Shared {
    struct AudioFormat {
        std::uint32_t sampleRate{};
        std::uint16_t channels{};
        std::uint32_t sampleFrames{};
    };
}
