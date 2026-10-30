#pragma once
#include "../Entities/Particle.h"
#include "../Common/NFSVersion.h"
#include <filesystem>

namespace LibOpenNFS::Shared {
    // Returns decoded, game-independent definitions and images. The caller
    // never needs original surface-table addresses or sprite names.
    ParticleAssets LoadVehicleParticles(std::filesystem::path const &gameData, NFSVersion version, bool night);
}
