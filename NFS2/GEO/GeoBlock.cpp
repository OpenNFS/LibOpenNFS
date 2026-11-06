#include "GeoBlock.h"
#include <stdexcept>

#include "Common/Logging.h"

namespace LibOpenNFS::NFS2 {
    template <typename Platform> GeoBlock<Platform>::GeoBlock(std::istream &ifstream, uint32_t const _partIdx) : partIdx(_partIdx) {
        if (!this->GeoBlock::_SerializeIn(ifstream))
            throw std::runtime_error("Invalid GEO part");
    }

    template <> bool GeoBlock<PC>::_SerializeIn(std::istream &ifstream) {
        onfs_check(safe_read(ifstream, header));
        onfs_check(header.padding[0] == 0 && header.padding[1] == 1 && header.padding[2] == 1);
        onfs_check(header.nVerts <= 256 && header.nPolygons <= 65536);
        // Vertices are padded by one complete six-byte record when odd.
        vertices.resize(header.nVerts + header.nVerts % 2);
        onfs_check(safe_read(ifstream, vertices));
        vertices.resize(header.nVerts);
        polygons.resize(header.nPolygons);
        onfs_check(safe_read(ifstream, polygons));
        for (auto const &polygon : polygons)
            for (auto index : polygon.vertex)
                onfs_check(index < vertices.size());

        return true;
    }

    template <> bool GeoBlock<PS1>::_SerializeIn(std::istream &ifstream) {
        onfs_check(safe_read(ifstream, header));
        onfs_check(header.padding[0] == 0 && header.padding[1] == 1 && header.padding[2] == 1);
        onfs_check(header.nVerts <= 65536 && header.nNormals <= 65536 && header.nColours <= 65536 && header.nPolygons <= 65536);
        // Every table contains an even number of records on disk, including
        // six-byte vertices/normals. The colour table precedes the normals.
        auto readTable = [&](auto &table, uint32_t count) {
            table.resize(count + count % 2);
            bool const ok = safe_read(ifstream, table);
            table.resize(count);
            return ok;
        };
        onfs_check(readTable(vertices, header.nVerts));
        onfs_check(readTable(colours, header.nColours));
        onfs_check(readTable(normals, header.nNormals));
        polygons.resize(header.nPolygons);
        onfs_check(safe_read(ifstream, polygons));
        for (auto const &polygon : polygons)
            for (auto index : polygon.vertex_idx)
                onfs_check(index < vertices.size());

        return true;
    }

    template <typename Platform> void GeoBlock<Platform>::_SerializeOut(std::ofstream &ofstream) {
        ASSERT(false, "GEO output serialization is not currently implemented");
    }

    template class GeoBlock<PS1>;
    template class GeoBlock<PC>;
} // namespace LibOpenNFS::NFS2