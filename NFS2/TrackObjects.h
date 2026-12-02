#pragma once
#include "TRK/ExtraObjectBlock.h"
#include "../Entities/TrackEntity.h"

namespace LibOpenNFS::NFS2 {
    inline bool ApplyTrackObjectCollision(TrackEntity &entity, StructureRefBlock const &placement,
                                          std::vector<TrackObject> const &objects) {
        if (!placement.trackObjectIndex || *placement.trackObjectIndex >= objects.size()) return false;
        auto const &object = objects[*placement.trackObjectIndex];
        entity.collidable = true;
        constexpr uint8_t KnockableObject = 2;
        entity.dynamic = object.type == KnockableObject;
        return true;
    }
}
