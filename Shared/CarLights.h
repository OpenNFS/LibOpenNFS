#pragma once
#include <Entities/Car.h>
#include <cmath>
#include <string_view>

namespace LibOpenNFS::Shared {
    // FCE dummy naming is an asset-format detail. Consumers receive semantic
    // lamp positions and can provide a geometric fallback for missing markers.
    inline void ReadFceLamp(Car::MetaData::LampPositions &lamps, std::string_view name, glm::vec3 position) {
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) return;
        if (name.find("HFLO") != std::string_view::npos) lamps.frontLeft = position;
        if (name.find("HFRE") != std::string_view::npos) lamps.frontRight = position;
        if (name.find("TRLN") != std::string_view::npos) lamps.rearLeft = position;
        if (name.find("TRRN") != std::string_view::npos) lamps.rearRight = position;
    }

    inline void ReadHighStakesLamp(Car::MetaData::LampPositions &lamps, std::string_view name, glm::vec3 position) {
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) return;
        // HS encodes type/colour in the name; left and right share that name.
        // Coordinates have already been converted to the common car basis.
        if (name.starts_with("HW")) {
            (position.x >= 0 ? lamps.frontLeft : lamps.frontRight) = position;
        } else if (name.starts_with("TR")) {
            (position.x >= 0 ? lamps.rearLeft : lamps.rearRight) = position;
        }
    }
}
