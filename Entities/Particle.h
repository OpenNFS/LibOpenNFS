#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace LibOpenNFS {
    struct ParticleDefinition {
        unsigned count{}, lifetime{}, interval{}; // Lifetime and interval at 32 Hz.
        float speedScale{}, lift{}, sideSpeed{}, outwardSpeed{}, velocityVariation{};
        float turbulenceTurns{}, turbulenceSpeed{}, turbulenceGrowth{}, gravity{};
        float spin{}, velocityInheritance{}, damping{1};
        bool oscillate{};
        float size{}, growth{}, sizeVariation{};
        std::uint32_t colour{}, colourFade{}, colourVariation{}; // ARGB channel deltas.
        bool additive{};
        bool wheelspinBoost{true};
    };
    struct SurfaceParticleRule {
        float slipThreshold{}, minimumSpeed{}, speedRange{};
        unsigned particle{};
        bool rubber{};
    };
    struct ParticleImage {
        unsigned width{}, height{};
        std::vector<std::uint8_t> rgba;
    };
    struct ParticleAssets {
        static constexpr unsigned TypeCount = 16;
        std::array<ParticleDefinition, TypeCount> definitions;
        std::array<std::array<SurfaceParticleRule, 16>, 3> surfaces;
        std::array<ParticleImage, TypeCount> images;
        float slipScale{1}; // Converts the common 0..1 wheel effect to the source table's units.
        float smokeThreshold{.5f};
        unsigned rubberParticle{};
        bool halveFrontEmission{};
    };
}
