#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace LibOpenNFS::Shared {
    // QFS3 format reference: AndyGura/tailslab resources/eac/compressions/qfs3.py.
    // This reader walks canonical codes one bit at a time, avoiding speculative
    // reads beyond the stream. Callers bound the decoded allocation explicitly.
    inline std::vector<uint8_t> DecompressQfs3(std::span<uint8_t const> source, size_t outputLimit) {
        auto invalid = [] { throw std::runtime_error("Invalid or truncated QFS3 stream"); };
        if (source.size() < 6 || source[1] != 0xfb || source[0] < 0x30 || source[0] > 0x35) invalid();
        size_t bitPosition = (source[0] & 1 ? 5 : 2) * 8;
        auto read = [&](unsigned count) {
            if (count > 26 || bitPosition + count > source.size() * 8) invalid();
            uint32_t value{};
            while (count--) {
                value = value * 2 + ((source[bitPosition / 8] >> (7 - bitPosition % 8)) & 1);
                ++bitPosition;
            }
            return value;
        };
        auto number = [&] {
            unsigned zeros{};
            while (!read(1)) if (++zeros > 24) invalid();
            unsigned const bits = zeros + 2;
            return (uint32_t(1) << bits) + read(bits) - 4;
        };
        size_t const size = read(24);
        if (size > outputLimit) invalid();
        uint8_t const escape = static_cast<uint8_t>(read(8));
        std::array<unsigned, 17> counts{}, firstCode{}, firstSymbol{};
        unsigned total{}, code{}, maxLength{};
        for (unsigned length = 1; length <= 16; ++length) {
            counts[length] = number();
            firstCode[length] = code * 2;
            firstSymbol[length] = total;
            total += counts[length];
            code = firstCode[length] + counts[length];
            if (total > 256 || code > (1u << length)) invalid();
            if (code == (1u << length)) { maxLength = length; break; }
        }
        if (!maxLength) invalid();
        std::array<uint8_t, 256> symbols{};
        std::array<bool, 256> used{};
        unsigned previous = 255;
        for (unsigned index = 0; index < total; ++index) {
            uint32_t distance = number();
            // Distances wrap through the remaining alphabet.
            distance = distance % (256 - index) + 1;
            while (distance) {
                previous = (previous + 1) & 255;
                if (!used[previous]) --distance;
            }
            used[previous] = true;
            symbols[index] = static_cast<uint8_t>(previous);
        }
        std::vector<uint8_t> output;
        output.reserve(size);
        for (;;) {
            unsigned value{}, length = 1;
            for (; length <= maxLength; ++length) {
                value = value * 2 + read(1);
                if (value >= firstCode[length] && value - firstCode[length] < counts[length]) break;
            }
            if (length > maxLength) invalid();
            uint8_t const symbol = symbols[firstSymbol[length] + value - firstCode[length]];
            if (symbol != escape) {
                if (output.size() == size) invalid();
                output.push_back(symbol);
            } else {
                size_t const repeat = number();
                if (repeat) {
                    if (output.empty() || repeat > size - output.size()) invalid();
                    output.insert(output.end(), repeat, output.back());
                } else if (read(1)) {
                    if (output.size() != size) invalid();
                    break;
                } else {
                    if (output.size() == size) invalid();
                    output.push_back(static_cast<uint8_t>(read(8)));
                }
            }
        }
        for (unsigned pass = 0; pass < ((source[0] & 6) / 2); ++pass)
            for (size_t i = 1; i < output.size(); ++i) output[i] = static_cast<uint8_t>(output[i] + output[i-1]);
        return output;
    }
}
