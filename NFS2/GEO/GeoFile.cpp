#include "GeoFile.h"

#include "Common/Logging.h"

namespace LibOpenNFS::NFS2 {
    template <typename Platform> bool GeoFile<Platform>::Load(std::string const &geoPath, GeoFile &geoFile) {
        LogInfo("Loading GEO File located at %s", geoPath.c_str());
        std::ifstream geo(geoPath, std::ios::in | std::ios::binary);

        return Load(geo, geoFile);
    }

    template <typename Platform> bool GeoFile<Platform>::Load(std::istream &stream, GeoFile &geoFile) {
        geoFile.blocks.clear();
        try {
            if (geoFile.Read(stream))
                return true;
        } catch (std::runtime_error const &) {
        }
        geoFile.blocks.clear();
        return false;
    }

    template <typename Platform> void GeoFile<Platform>::Save(std::string const &geoPath, GeoFile &geoFile) {
        LogInfo("Saving FCE File to %s", geoPath.c_str());
        std::ofstream geo(geoPath, std::ios::out | std::ios::binary);
        geoFile._SerializeOut(geo);
    }

    template <typename Platform> bool GeoFile<Platform>::_SerializeIn(std::ifstream &ifstream) {
        return Read(ifstream);
    }

    template <typename Platform> bool GeoFile<Platform>::Read(std::istream &ifstream) {
        onfs_check(safe_read(ifstream, header, sizeof(typename Platform::HEADER)));
        for (uint32_t partIdx{0}; partIdx < Platform::PART_NAMES.size(); ++partIdx) {
            blocks.emplace_back(ifstream, partIdx);
        }

        return true;
    }

    template <typename Platform> void GeoFile<Platform>::_SerializeOut(std::ofstream &ofstream) {
        ASSERT(false, "GEO output serialization is not currently implemented");
    }

    template class GeoFile<PS1>;
    template class GeoFile<PC>;
} // namespace LibOpenNFS::NFS2