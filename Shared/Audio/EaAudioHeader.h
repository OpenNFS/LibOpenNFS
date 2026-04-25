#pragma once
#include "AudioFormat.h"
#include <bit>
#include <map>
#include <span>
#include <vector>

namespace LibOpenNFS::Shared {
    struct EaAudioHeader {
        AudioFormat format{22050,1,0};
        std::uint32_t codec{},bitsPerSample{16},dataOffset{},loopStart{},loopEnd{};
        // Original numeric properties, including bank envelope/pitch controls.
        std::map<std::uint8_t,std::uint32_t> properties;
        // Preserve field widths for signed controls and binary control tables.
        std::map<std::uint8_t,std::vector<std::uint8_t>> encodedProperties;
        // Value-byte positions relative to the beginning of the parsed PT header.
        std::map<std::uint8_t,std::size_t> propertyByteOffsets;
        std::int32_t SignedProperty(std::uint8_t code, std::int32_t fallback=0) const;
    };
    std::vector<EaAudioHeader> ParseEaAudioHeaders(std::span<std::uint8_t const> bytes);
    EaAudioHeader ParseEaAudioHeader(std::span<std::uint8_t const> bytes);
}
