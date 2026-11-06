#pragma once
#include <glm/vec3.hpp>

namespace LibOpenNFS::NFS2 {
    // GEO local vertices are 8.8; TRK/COL origins and GEO part origins are
    // 16.16. Convert both to metres before handing assets to the engine.
    inline constexpr float VertexMetres = 1.f / 256.f;
    inline constexpr float PositionMetres = 1.f / 65536.f;
    inline constexpr glm::vec3 TRACK_SCALE_FACTOR(-PositionMetres, PositionMetres, PositionMetres);
    inline constexpr glm::vec3 CAR_SCALE_FACTOR(VertexMetres);
} // namespace LibOpenNFS::NFS2
