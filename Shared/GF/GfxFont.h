#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace LibOpenNFS::Shared {
    struct GfxGlyph {
        using Vector = std::array<float, 3>;
        using Triangle = std::array<std::uint8_t, 3>;
        std::uint8_t frontVertexCount{}, frontTriangleCount{};
        float advance{}, top{}, bottom{};
        std::vector<Vector> vertices;
        std::vector<Vector> vertexNormals;
        std::vector<Triangle> triangles;
        std::vector<Vector> faceNormals;
    };

    // Compiled geometric font loaded by NFS3's 0x00475240. File pointers are
    // stale process addresses; blocks are packed sequentially after the table.
    // Vertices include the original back faces and boundary extrusion.
    struct GfxFont {
        std::uint8_t firstCharacter{}, characterCount{};
        float depth{}, top{}, bottom{};
        std::array<GfxGlyph, 256> glyphs;

        [[nodiscard]] static GfxFont Load(std::filesystem::path const &path);
        [[nodiscard]] static GfxFont Read(std::span<std::uint8_t const> bytes);
    };
}
