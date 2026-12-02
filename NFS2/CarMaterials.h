#pragma once
#include "../Entities/TrackTextureAsset.h"
#include "../Shared/FSH/FshTexture.h"

namespace LibOpenNFS::NFS2 {
    inline constexpr uint8_t PrimaryPaintAlpha = 128;
    inline constexpr uint8_t SecondaryPaintAlpha = 192;

    inline unsigned PaintSelector(uint32_t rgb) {
        unsigned const r = rgb & 255, g = (rgb >> 8) & 255, b = (rgb >> 16) & 255;
        if (g > 2 * r && g > 2 * b)
            return PrimaryPaintAlpha;
        if (b > 2 * r && b > 2 * g)
            return SecondaryPaintAlpha;
        return 0;
    }

    inline TrackTextureAsset DecodeCarTexture(Shared::FshTexture const &texture, uint32_t id) {
        auto pixels = texture.ToRGBA();
        unsigned width = texture.Width(), height = texture.Height();
        if (texture.StorageRotated()) {
            auto const stored = pixels;
            for (unsigned y = 0; y < width; ++y)
                for (unsigned x = 0; x < height; ++x)
                    std::copy_n(stored.data() + ((height - 1 - x) * width + y) * 4, 4, pixels.data() + (y * height + x) * 4);
            std::swap(width, height);
        }
        for (size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            // Use the same green material classification as GEO faces. Mixed
            // paint/detail edges in PS1 palettes need not have equal red/blue.
            uint32_t const rgb = pixels[pixel] | (uint32_t(pixels[pixel + 1]) << 8) | (uint32_t(pixels[pixel + 2]) << 16);
            if (PaintSelector(rgb) == PrimaryPaintAlpha) {
                pixels[pixel] = pixels[pixel + 2] = pixels[pixel + 1];
                if (pixels[pixel + 3])
                    pixels[pixel + 3] = PrimaryPaintAlpha;
            }
        }
        return TrackTextureAsset(id, width, height, std::move(pixels));
    }
} // namespace LibOpenNFS::NFS2
