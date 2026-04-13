#pragma once
#include <glm/vec3.hpp>

namespace LibOpenNFS::Shared {
    // Shared interpretation of NFS3 HRZ and NFS4 INI [strip] parameters.
    // Heights are original horizon-space units, before track world scaling.
    struct HorizonSettings {
        float radius{1500}, rotationRadians{};
        float baseHeight{-1200}, gradientHeight{1800}, gradientMiddle{1200};
        float imageTop{1350}, imageBottom{1150}; // Relative to baseHeight.
        glm::vec3 skyTop{}, skyBottom{}, oppositeSkyBottom{}, earthTop{}, earthBottom{};
        bool black{}, mirror{}, hasImage{true};
        bool cameraFacingStrip{}; // NFS4 projects panels onto a flat strip.
    };
}
