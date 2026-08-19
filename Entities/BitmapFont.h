#pragma once
#include <cstdint>
#include <vector>

namespace LibOpenNFS {
    // Renderer-independent glyph metrics and an 8-bit coverage atlas.
    struct BitmapFont {
        struct Glyph {
            uint16_t code, x, y;
            uint8_t width, height, advance;
            int8_t left, top;
        };
        uint16_t width{}, height{};
        float baseline{0};
        std::vector<Glyph> glyphs;
        std::vector<uint8_t> coverage;

    };
}
