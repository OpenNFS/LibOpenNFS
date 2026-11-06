#pragma once
#include "../Common/NFSVersion.h"
#include <filesystem>
#include <map>
#include <string>

namespace LibOpenNFS::Shared {
    // Lightweight metadata lookup; does not load track geometry or textures.
    std::map<std::string, std::string> LoadTrackNames(NFSVersion version, std::filesystem::path const &gameDirectory);
}
