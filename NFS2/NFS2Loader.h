#pragma once

#include "COL/ColFile.h"
#include "Entities/Car.h"
#include "Entities/Track.h"
#include "Entities/TrackBlock.h"
#include "Entities/TrackVRoad.h"
#include "GEO/GeoFile.h"
#include "TRK/TrkFile.h"

namespace LibOpenNFS::NFS2 {
    constexpr glm::vec3 TRACK_SCALE_FACTOR(-0.00001, 0.00001, 0.00001f);
    constexpr glm::vec3 CAR_SCALE_FACTOR(0.004, 0.004, 0.004);

    template <typename Platform> class Loader {
      public:
        static Car LoadCar(std::string const &carBasePath, std::string const &carOutPath, NFSVersion nfsVersion);
        static Track LoadTrack(NFSVersion nfsVersion, std::string const &trackBasePath);

      private:
        static Car::MetaData _ParseGEOModels(GeoFile<Platform> const &geoFile, std::map<std::string, uint32_t> const &textureIds,
                                             std::map<uint32_t, TrackTextureAsset> const &textures);
        static std::map<uint32_t, TrackTextureAsset> _ParseTextures(Track const &track);
        static std::vector<LibOpenNFS::TrackBlock> _ParseTRKModels(TrkFile<Platform> const &trkFile, ColFile<Platform> &colFile,
                                                                   Track const &track);
        static std::vector<TrackVRoad> _ParseVirtualRoad(ColFile<Platform> &colFile);
        static std::vector<TrackEntity> _ParseCOLModels(ColFile<Platform> &colFile, Track const &track);
    };
} // namespace LibOpenNFS::NFS2
