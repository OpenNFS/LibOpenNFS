#include "GfxFont.h"

#include <bit>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    GfxFont GfxFont::Load(std::filesystem::path const &path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("Cannot open geometric font: " + path.string());
        std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{file}, {});
        return Read(bytes);
    }

    GfxFont GfxFont::Read(std::span<std::uint8_t const> bytes) {
        constexpr std::size_t kTableEnd = 0x2010;
        constexpr std::size_t kGlyphRecordSize = 32;
        auto require = [&](std::size_t offset, std::size_t size) {
            if (offset > bytes.size() || size > bytes.size() - offset)
                throw std::runtime_error("Truncated geometric font");
        };
        auto real = [&](std::size_t offset) {
            require(offset, 4);
            std::uint32_t bits = 0;
            for (unsigned i = 0; i < 4; ++i) bits |= std::uint32_t(bytes[offset + i]) << (i * 8);
            float const value = std::bit_cast<float>(bits);
            if (!std::isfinite(value)) throw std::runtime_error("Non-finite geometric font coordinate");
            return value;
        };
        require(0, kTableEnd);
        GfxFont font;
        font.firstCharacter = bytes[0];
        font.characterCount = bytes[1];
        unsigned const end = unsigned(font.firstCharacter) + font.characterCount;
        if (!font.characterCount || end > font.glyphs.size()) throw std::runtime_error("Invalid geometric font character range");
        font.depth = real(4);
        font.top = real(8);
        font.bottom = real(12);
        std::size_t cursor = kTableEnd;
        auto vectors = [&](std::vector<GfxGlyph::Vector> &out, unsigned count) {
            require(cursor, count * 12);
            out.resize(count);
            for (auto &v : out)
                for (float &component : v) { component = real(cursor); cursor += 4; }
        };
        for (unsigned character = font.firstCharacter; character < end; ++character) {
            std::size_t const record = 16 + character * kGlyphRecordSize;
            auto &glyph = font.glyphs[character];
            glyph.frontTriangleCount = bytes[record];
            unsigned const triangles = bytes[record + 1];
            glyph.frontVertexCount = bytes[record + 2];
            unsigned const vertices = bytes[record + 3];
            if (glyph.frontTriangleCount > triangles || glyph.frontVertexCount > vertices)
                throw std::runtime_error("Invalid geometric font face counts");
            glyph.advance = real(record + 4);
            glyph.top = real(record + 8);
            glyph.bottom = real(record + 12);
            vectors(glyph.vertices, vertices);
            vectors(glyph.vertexNormals, vertices);
            require(cursor, triangles * 3);
            glyph.triangles.resize(triangles);
            for (auto &triangle : glyph.triangles) {
                for (auto &index : triangle) {
                    index = bytes[cursor++];
                    if (index >= vertices) throw std::runtime_error("Geometric font index outside vertex array");
                }
            }
            vectors(glyph.faceNormals, triangles);
        }
        if (cursor != bytes.size()) throw std::runtime_error("Unexpected geometric font trailing data");
        return font;
    }
}
