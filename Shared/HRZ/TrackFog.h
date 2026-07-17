#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <cmath>
#include <cctype>
#include <limits>

namespace LibOpenNFS::Shared {
    struct FogSample {
        std::array<std::uint8_t,3> colour{}; // RGB
        int density{};
    };
    struct FogRegion {
        FogSample start,centre,end;
        int startSlice{},centreSlice{},endSlice{};
    };
    struct TrackFog {
        FogSample base;
        float horizonAmount{};
        std::vector<FogRegion> regions;
    };

    // 004c70a0 limits the region table to 31 entries and clamps each interval
    // into the track's road rows, preserving start <= centre <= end.
    inline TrackFog LoadNFS4Fog(std::filesystem::path const &path,
                               int roadSlices=std::numeric_limits<int>::max()) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open track fog: "+path.string());
        TrackFog result;
        std::array<FogRegion,31> regions{};
        int declared=0,region=-1;
        bool base=false;
        std::string line;
        auto trim=[](std::string value) {
            auto const begin=value.find_first_not_of(" \t\r");
            if (begin==std::string::npos) return std::string{};
            value.erase(0,begin); value.erase(value.find_last_not_of(" \t\r")+1);
            return value;
        };
        auto lowercase=[](std::string value) {
            for (auto &character:value) character=static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            return value;
        };
        while (std::getline(input,line)) {
            line=trim(line);
            if (line.empty() || line.front()==';') continue;
            if (line.front()=='[') {
                auto const section=lowercase(line);
                base=section=="[fog]"; region=-1;
                if (section.starts_with("[fog region ")) {
                    std::istringstream index(section.substr(12));
                    int number; char close;
                    if (index>>number>>close && close==']' && number>=0 && number<31) region=number;
                }
                continue;
            }
            auto const equal=line.find('=');
            if ((!base && region<0) || equal==std::string::npos) continue;
            auto const key=lowercase(trim(line.substr(0,equal)));
            auto value=trim(line.substr(equal+1));
            auto integer=[&] {
                int number;
                if (!(std::istringstream(value)>>number)) throw std::runtime_error("Invalid fog setting: "+key);
                return number;
            };
            auto colour=[&] {
                for (auto &character:value) if (character=='[' || character==']' || character==',') character=' ';
                std::istringstream components(value); int red,green,blue;
                if (!(components>>red>>green>>blue)) throw std::runtime_error("Invalid fog colour: "+key);
                return std::array<std::uint8_t,3>{static_cast<std::uint8_t>(red),static_cast<std::uint8_t>(green),static_cast<std::uint8_t>(blue)};
            };
            if (base) {
                if (key=="fogcolor") result.base.colour=colour();
                else if (key=="fogdensity") result.base.density=std::clamp(integer(),0,100);
                else if (key=="fognumregions") declared=std::clamp(integer(),0,31);
                else if (key=="foghorizon") {
                    float amount;
                    if (!(std::istringstream(value)>>amount) || !std::isfinite(amount)) throw std::runtime_error("Invalid fog horizon");
                    result.horizonAmount=std::clamp(amount,0.f,1.f);
                }
            } else {
                auto &entry=regions[region];
                if (key=="startslice") entry.startSlice=integer();
                else if (key=="centerslice") entry.centreSlice=integer();
                else if (key=="endslice") entry.endSlice=integer();
                else if (key=="s_color") entry.start.colour=colour();
                else if (key=="c_color") entry.centre.colour=colour();
                else if (key=="e_color") entry.end.colour=colour();
                else if (key=="s_density") entry.start.density=std::clamp(integer(),0,100);
                else if (key=="c_density") entry.centre.density=std::clamp(integer(),0,100);
                else if (key=="e_density") entry.end.density=std::clamp(integer(),0,100);
            }
        }
        int const lastSlice=roadSlices>0 ? roadSlices-1 : 0;
        for (int i=0;i<declared;++i) {
            auto entry=regions[i];
            entry.startSlice=std::clamp(entry.startSlice,0,lastSlice);
            entry.centreSlice=std::clamp(entry.centreSlice,entry.startSlice,lastSlice);
            entry.endSlice=std::clamp(entry.endSlice,entry.centreSlice,lastSlice);
            result.regions.push_back(entry);
        }
        return result;
    }

    inline TrackFog LoadNFS3Fog(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open track fog: "+path.string());
        TrackFog result;
        std::string line;
        auto numbers=[&](unsigned count) {
            std::vector<int> values;
            while (values.size()<count && std::getline(input,line)) {
                auto const comment=line.find("/*");
                if (comment!=std::string::npos) line.erase(comment);
                std::replace(line.begin(),line.end(),',',' ');
                std::istringstream tokens(line);
                int value;
                while (tokens>>value) values.push_back(value);
            }
            if (values.size()!=count) throw std::runtime_error("Invalid HRZ fog values");
            return values;
        };
        auto sample=[](std::vector<int> const &v,unsigned offset) {
            return FogSample{{static_cast<std::uint8_t>(v[offset]),static_cast<std::uint8_t>(v[offset+1]),
                static_cast<std::uint8_t>(v[offset+2])},v[offset+3]};
        };
        int declared=-1;
        while (std::getline(input,line)) {
            if (line.find("Fog Color")!=std::string::npos) {
                auto const values=numbers(5);
                result.base=sample(values,0);
                result.horizonAmount=std::clamp(values[4],1,100)*.01f;
            } else if (line.find("Number of Dynamic Fog Regions")!=std::string::npos) {
                declared=numbers(1)[0];
                if (declared<0 || declared>4096) throw std::runtime_error("Invalid HRZ fog region count");
            } else if (line.find("Fog Region ")!=std::string::npos) {
                // Aquatica's dry HRZ retains an empty region comment even
                // though the declared count is zero. The count is authoritative.
                if (declared>=0 && result.regions.size()>=static_cast<std::size_t>(declared)) continue;
                auto const values=numbers(15);
                result.regions.push_back({sample(values,0),sample(values,4),sample(values,8),values[12],values[13],values[14]});
            }
        }
        if (declared>=0 && result.regions.size()!=static_cast<std::size_t>(declared))
            throw std::runtime_error("HRZ fog region count does not match its records");
        return result;
    }
}
