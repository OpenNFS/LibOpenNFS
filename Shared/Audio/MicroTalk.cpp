#include "MicroTalk.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
extern "C" {
#include "../../lib/utk/utkdec.h"
}

namespace LibOpenNFS::Shared {
    std::vector<std::int16_t> DecodeMicroTalk(std::span<std::uint8_t const> encoded, std::uint32_t frames, std::uint32_t loopStart,
                                              std::uint32_t loopByteOffset) {
        constexpr std::uint32_t MaxDecodedFrames = 64 * 1024 * 1024;
        if (encoded.empty() || frames > MaxDecodedFrames || loopStart > frames || loopByteOffset >= encoded.size())
            throw std::runtime_error("Invalid MicroTalk sample range");
        std::vector<std::int16_t> output;
        output.reserve(frames);
        auto decodeSegment = [&](std::span<std::uint8_t const> bytes, std::uint32_t count) {
            std::unique_ptr<utk_context_t, decltype(&utk_free)> decoder(utk_init(UTK_EA), utk_free);
            if (!decoder)
                throw std::runtime_error("Cannot allocate MicroTalk decoder");
            utk_set_buffer(decoder.get(), bytes.data(), bytes.size());
            while (count) {
                int const decoded = utk_decode_frame(decoder.get());
                // The codec prefetches one byte beyond the last consumed bits.
                if (decoded <= 0 || utk_get_bytes_overread(decoder.get()) > 1)
                    throw std::runtime_error("Truncated MicroTalk frame");
                auto const take = std::min(count, static_cast<std::uint32_t>(decoded));
                auto const samples = utk_get_samples(decoder.get());
                for (std::uint32_t i = 0; i < take; ++i) {
                    float const sample = samples[i];
                    if (!std::isfinite(sample))
                        throw std::runtime_error("Invalid MicroTalk decoded sample");
                    float const rounded = sample >= 0 ? sample + 0.5f : sample - 0.5f;
                    output.push_back(static_cast<std::int16_t>(std::clamp(rounded, -32768.f, 32767.f)));
                }
                count -= take;
            }
        };
        if (loopStart && loopStart < frames) {
            // EA stores the intro and looping body as separate codec streams.
            // Reset even for one-shot decoding at their sample boundary.
            decodeSegment(loopByteOffset ? encoded.first(loopByteOffset) : encoded, loopStart);
            decodeSegment(encoded.subspan(loopByteOffset), frames - loopStart);
        } else
            decodeSegment(encoded, frames);
        return output;
    }
} // namespace LibOpenNFS::Shared
