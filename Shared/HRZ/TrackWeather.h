#pragma once

#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace LibOpenNFS::Shared {
    struct TrackConditions {
        bool night{};
        bool weather{};
    };

    enum class TrackPrecipitation { None, Rain, Snow };
    struct TrackWeather {
        TrackPrecipitation type{};
        int startSlice{}, endSlice{}, fade{};
        // Preserve signed original values: several shipped HS files contain
        // negative transition times. Interpretation belongs to the controller.
        int stayTimeOn{}, fadeTimeOff{}, stayTimeOff{}, fadeTimeOn{};
    };

    inline std::string TrackConditionSuffix(bool night, bool weather) {
        return std::string(night ? "n" : "") + (weather ? "w" : "");
    }

    inline TrackWeather ReadTrackWeather(std::istream &input, bool ini) {
        constexpr std::array<std::string_view, 8> keys{
            "type", "startSlice", "endSlice", "fade", "stayTimeOn", "fadeTimeOff", "stayTimeOff", "fadeTimeOn"};
        std::array<int, 8> values{};
        bool section = false, foundType = false;
        std::string line;
        while (std::getline(input, line)) {
            auto const begin = line.find_first_not_of(" \t\r");
            if (begin == std::string::npos) continue;
            line.erase(0, begin);
            if (ini && line.front() == '[') {
                if (section) break;
                section = line.starts_with("[weather]");
                continue;
            }
            if (!ini && line.find("weather parameters for track") != std::string::npos) {
                section = true;
                continue;
            }
            if (!section) continue;
            for (std::size_t i = 0; i < keys.size(); ++i) {
                std::string value;
                if (ini) {
                    auto const equals = line.find('=');
                    if (equals == std::string::npos) continue;
                    auto key = line.substr(0, equals);
                    key.erase(key.find_last_not_of(" \t") + 1);
                    if (key != keys[i]) continue;
                    value = line.substr(equals + 1);
                } else {
                    std::istringstream comment(line);
                    std::string marker, key;
                    comment >> marker >> key;
                    if (marker != "/*" || key != keys[i]) continue;
                    if (!std::getline(input, value)) throw std::runtime_error("Truncated HRZ weather value");
                }
                if (!(std::istringstream(value) >> values[i])) throw std::runtime_error("Invalid track weather value");
                if (i == 0) foundType = true;
                break;
            }
        }
        if (section && !foundType) throw std::runtime_error("Missing track weather type");
        if (values[0] < 0 || values[0] > 2) throw std::runtime_error("Unknown track weather type");
        return {static_cast<TrackPrecipitation>(values[0]), values[1], values[2], values[3],
                values[4], values[5], values[6], values[7]};
    }

    inline TrackWeather LoadTrackWeather(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open track weather settings: " + path.string());
        return ReadTrackWeather(input, path.extension() == ".ini");
    }
}
