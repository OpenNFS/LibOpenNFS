#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace LibOpenNFS::Shared {
    struct TrackLighting {
        std::array<int, 3> ambientPercent{100, 100, 100};
    };

    inline TrackLighting ReadTrackLighting(std::istream &input, bool ini) {
        TrackLighting result;
        bool lightSection = false;
        std::string line;
        while (std::getline(input, line)) {
            auto const begin = line.find_first_not_of(" \t\r");
            if (begin == std::string::npos) continue;
            line.erase(0, begin);
            if (!ini) {
                if (line.find("Ambient Light Percentages") == std::string::npos) continue;
                if (!std::getline(input, line)) throw std::runtime_error("Truncated HRZ ambient light");
                std::replace(line.begin(), line.end(), ',', ' ');
                auto &v = result.ambientPercent;
                if (!(std::istringstream(line) >> v[0] >> v[1] >> v[2]))
                    throw std::runtime_error("Invalid HRZ ambient light");
                break;
            }
            if (line.front() == '[') { lightSection = line.starts_with("[light]"); continue; }
            if (!lightSection) continue;
            auto const equals = line.find('=');
            if (equals == std::string::npos) continue;
            auto key = line.substr(0, equals);
            key.erase(key.find_last_not_of(" \t") + 1);
            constexpr std::array<char const *, 3> keys{"AmbientRed", "AmbientGreen", "AmbientBlue"};
            for (unsigned channel = 0; channel < keys.size(); ++channel)
                if (key == keys[channel] && !(std::istringstream(line.substr(equals + 1)) >> result.ambientPercent[channel]))
                    throw std::runtime_error("Invalid INI ambient light");
        }
        return result;
    }

    inline TrackLighting LoadTrackLighting(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open track lighting: " + path.string());
        return ReadTrackLighting(input, path.extension() == ".ini");
    }

    // NFS3 00419660: direct percentage scaling, with neither clamping nor
    // interpolation toward white. Retain the original 32-bit arithmetic.
    inline std::uint32_t ApplyNFS3Ambient(std::uint32_t colour, TrackLighting const &lighting) {
        std::uint32_t result = colour & 0xff000000u;
        for (unsigned channel = 0; channel < 3; ++channel) {
            unsigned const shift = 16 - channel * 8;
            auto const value = (colour >> shift) & 255u;
            auto const product = std::bit_cast<std::int32_t>(value * static_cast<std::uint32_t>(lighting.ambientPercent[channel]));
            result |= static_cast<std::uint32_t>(product / 100) << shift;
        }
        return result;
    }

    // High Stakes 00432230; 004c70a0 clamps the INI percentages to [0,200].
    // Preserve integer truncation and alpha before conversion to render floats.
    inline std::uint32_t ApplyNFS4Ambient(std::uint32_t colour, TrackLighting const &lighting) {
        std::uint32_t result = colour & 0xff000000u;
        for (unsigned channel = 0; channel < 3; ++channel) {
            unsigned const shift = 16 - channel * 8;
            int const value = (colour >> shift) & 255;
            int const percent = std::clamp(lighting.ambientPercent[channel], 0, 200);
            int const adjusted = percent <= 100 ? value * percent / 100 :
                value + (percent - 100) * (255 - value) / 100;
            result |= static_cast<std::uint32_t>(adjusted) << shift;
        }
        return result;
    }
}
