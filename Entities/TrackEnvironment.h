#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <glm/glm.hpp>

namespace LibOpenNFS {
    // Decoded environment data in collision coordinates. Rendering reflects X
    // when crossing into OpenNFS world space. No FRD/COL flag interpretation is
    // required by consumers. Quantized frames retain exact legacy arithmetic.
    struct RoadEnvironment {
        glm::vec3 position{}, right{}, forward{};
        std::array<std::int32_t, 3> fixedPosition{};
        std::array<std::int8_t, 3> quantizedRight{}, quantizedForward{};
        bool leftCovered{}, rightCovered{};
    };
    struct CollisionAnimation {
        struct Frame {
            std::array<std::int32_t, 3> position{};
            std::array<std::int16_t, 4> rotation{};
        };
        unsigned entityID{}, delay{};
        glm::vec3 halfExtent{};
        bool collidable{};
        std::vector<Frame> frames;
    };
}
