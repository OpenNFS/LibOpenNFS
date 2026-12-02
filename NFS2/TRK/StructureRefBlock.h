#pragma once

#include "../../Common/IRawData.h"
#include "../../Shared/AnimKeyframe.h"
#include "../Common.h"
#include <optional>

namespace LibOpenNFS {
    namespace NFS2 {
        class StructureRefBlock : private IRawData {
          public:
            StructureRefBlock() = default;
            explicit StructureRefBlock(std::ifstream &trk);
            void _SerializeOut(std::ofstream &ofstream) override;

            // XBID = 7, 18
            uint16_t recSize{}; // If Anim (recType == 3) , recSize == 8 + 20*animation length
            uint8_t recType{};
            uint8_t structureRef{};
            // Fixed Type (recType == 1)
            glm::ivec3 refCoordinates{};
            std::optional<uint32_t> trackObjectIndex;
            // Animated Type (recType == 3)
            uint16_t animLength{};                     // num of position records
            uint16_t animDelay{};                      // Potentially time between animation steps?
            std::vector<AnimKeyframe> animKeyframes; // Sequence of positions which animation follows

          private:
            bool _SerializeIn(std::ifstream &ifstream) override;
        };
    } // namespace NFS2
} // namespace LibOpenNFS
