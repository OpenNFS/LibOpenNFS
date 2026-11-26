#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "../Shared/CAN/CanFile.h"
#include "../Shared/HRZ/TrackWeather.h"
#include "TrackBlock.h"
#include "TrackEntity.h"
#include "TrackTextureAsset.h"
#include "TrackVRoad.h"
#include "TrackEnvironment.h"

namespace LibOpenNFS {
    namespace Shared { struct TrackSky; }
    namespace NFS3 { struct CollisionData; }
    namespace NFS4 { struct CollisionData; }
    class Track {
      public:
        Track(NFSVersion _nfsVersion, std::string const &_name, std::string const &_basePath, std::string const &_tag = "");
        Track() = default;

        // Metadata
        NFSVersion nfsVersion{};
        std::string name;
        std::string basePath;
        std::string texturePath;
        std::string tag;
        Shared::TrackConditions conditions;
        uint32_t nBlocks{0};
        std::vector<Shared::CameraAnimPoint> cameraAnimation;
        uint16_t cameraAnimationTicksPerFrame{6};
        std::vector<Shared::CameraAnimPoint> finishCameraAnimation;
        uint16_t finishCameraAnimationTicksPerFrame{6};
        std::map<uint32_t, TrackTextureAsset> trackTextureAssets;

        std::vector<std::array<std::int16_t, 300>> soundNeighbourhoods;
        std::vector<RoadEnvironment> environmentRoad;
        std::vector<CollisionAnimation> collisionAnimations;

        // Geometry
        std::vector<TrackVRoad> virtualRoad;
        std::shared_ptr<NFS3::CollisionData const> nfs3Collision;
        std::shared_ptr<NFS4::CollisionData const> nfs4Collision;
        std::shared_ptr<Shared::TrackSky const> sky;
        std::vector<TrackBlock> trackBlocks;
        std::vector<TrackEntity> globalObjects;
    };
} // namespace LibOpenNFS
