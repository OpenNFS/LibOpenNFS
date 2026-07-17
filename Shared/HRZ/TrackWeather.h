#pragma once

#include <array>
#include <algorithm>
#include <cctype>
#include <limits>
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
        int densityPercent{100}; // HS spells this INI key "denstiy".
    };

    inline std::string TrackConditionSuffix(bool night, bool weather) {
        return std::string(night ? "n" : "") + (weather ? "w" : "");
    }

    inline TrackWeather ReadTrackWeather(std::istream &input, bool ini, int roadSlices = std::numeric_limits<int>::max()) {
        constexpr std::array<std::string_view, 9> keys{
            "type", "startSlice", "endSlice", "fade", "stayTimeOn", "fadeTimeOff", "stayTimeOff", "fadeTimeOn", "denstiy"};
        std::array<int, 9> values{};
        values[8]=100;
        auto lowercase=[](std::string value) {
            for (auto &ch:value) ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return value;
        };
        bool section = false, foundType = false;
        std::string line;
        while (std::getline(input, line)) {
            auto const begin = line.find_first_not_of(" \t\r");
            if (begin == std::string::npos) continue;
            line.erase(0, begin);
            if (ini && line.front() == '[') {
                if (section) break;
                section = lowercase(line).starts_with("[weather]");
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
                    if (lowercase(key) != lowercase(std::string(keys[i]))) continue;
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
        if (ini) {
            // 004c70a0 clamps endpoints independently, allowing a lap seam.
            values[0]=std::clamp(values[0],0,2);
            int const lastSlice=roadSlices>0 ? roadSlices-1 : 0;
            values[1]=std::clamp(values[1],0,lastSlice);
            values[2]=std::clamp(values[2],0,lastSlice);
            values[8]=std::clamp(values[8],0,100);
        } else if (values[0] < 0 || values[0] > 2) throw std::runtime_error("Unknown track weather type");
        return {static_cast<TrackPrecipitation>(values[0]), values[1], values[2], values[3],
                values[4], values[5], values[6], values[7], values[8]};
    }

    inline TrackWeather LoadTrackWeather(std::filesystem::path const &path, int roadSlices = std::numeric_limits<int>::max()) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open track weather settings: " + path.string());
        return ReadTrackWeather(input, path.extension() == ".ini", roadSlices);
    }
}
