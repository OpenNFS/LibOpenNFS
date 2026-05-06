#include "TrackSound.h"

namespace LibOpenNFS {
    TrackSound::TrackSound(uint32_t const entityID, glm::vec3 const position, uint32_t const type,
                           std::optional<glm::ivec3> const originalPositionQ16)
        : TrackEntity(entityID, EntityType::SOUND, 0u), originalPositionQ16(originalPositionQ16) {
        this->position = position;
        this->type = type;
    }
} // namespace LibOpenNFS
