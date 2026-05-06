#pragma once
#include "AudioFormat.h"
#include <bit>
#include <map>
#include <span>
#include <vector>

namespace LibOpenNFS::Shared {
    struct EaAudioControlProperty {
        std::uint8_t code{};
        std::int32_t value{};
    };
    struct EaAudioHeader {
        AudioFormat format{22050,1,0};
        std::uint32_t codec{},bitsPerSample{16},dataOffset{},loopStart{},loopEnd{};
        // Original numeric properties, including bank envelope/pitch controls.
        std::map<std::uint8_t,std::uint32_t> properties;
        // Preserve field widths for signed controls and binary control tables.
        std::map<std::uint8_t,std::vector<std::uint8_t>> encodedProperties;
        // Value-byte positions relative to the beginning of the parsed PT header.
        std::map<std::uint8_t,std::size_t> propertyByteOffsets;
        // Scalar playback controls in encoded order, including repeated keys.
        // Maps above retain the final value; this sequence preserves effects
        // such as a random draw on every occurrence of a detune property.
        std::vector<EaAudioControlProperty> controlProperties;
        std::int32_t SignedProperty(std::uint8_t code, std::int32_t fallback=0) const;
    };
    std::vector<EaAudioHeader> ParseEaAudioHeaders(std::span<std::uint8_t const> bytes);
    EaAudioHeader ParseEaAudioHeader(std::span<std::uint8_t const> bytes);
}
