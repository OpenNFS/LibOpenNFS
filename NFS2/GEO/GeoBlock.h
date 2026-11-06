#pragma once

#include "../../Common/IRawData.h"
#include "../Common.h"

namespace LibOpenNFS::NFS2 {
    template <typename Platform> class GeoBlock {
      public:
        GeoBlock(std::istream &ifstream, uint32_t _partIdx);
        GeoBlock() = default;

        // Derived
        uint32_t partIdx{};

        // Raw File Data
        Platform::BLOCK_HEADER header;
        std::vector<glm::i16vec3> vertices;
        std::vector<typename Platform::POLY_3D> polygons;
        std::vector<glm::i16vec3> normals; // PS1 only

        std::vector<uint32_t> colours; // PS1 RGB material colours.

      private:
        bool _SerializeIn(std::istream &ifstream);
        void _SerializeOut(std::ofstream &ofstream);
    };
} // namespace LibOpenNFS::NFS2
