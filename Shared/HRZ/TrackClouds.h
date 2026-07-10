#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    enum class CloudFormat { NFS3, HighStakes };
    struct TrackClouds {
        unsigned brightness{235}, variance{208};
        float nimbus{.8f}, offset{-100}, height{750}, uScale{1}, vScale{1};
        int type{};
        bool fog{true};
        float visualHeight{500}, windSpeed{10}, windDirection{100};
        CloudFormat format{CloudFormat::HighStakes};
    };

    inline TrackClouds LoadNFS3Clouds(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open cloud settings: " + path.string());
        TrackClouds result;
        result.format=CloudFormat::NFS3;
        std::string line;
        while (std::getline(input,line)) {
            enum class Field { None, Type, Fog, VisualHeight, Dome, Brightness, Wind };
            Field field=Field::None;
            if (line.find("Cloud Type")!=std::string::npos) field=Field::Type;
            else if (line.find("Fog Clouds?")!=std::string::npos) field=Field::Fog;
            else if (line.find("Visual Height")!=std::string::npos) field=Field::VisualHeight;
            else if (line.find("Cloud dome offset")!=std::string::npos) field=Field::Dome;
            else if (line.find("Cloud bright")!=std::string::npos) field=Field::Brightness;
            else if (line.find("WindSpeed")!=std::string::npos) field=Field::Wind;
            if (field==Field::None) continue;
            if (!std::getline(input,line)) throw std::runtime_error("Truncated HRZ cloud settings");
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream values(line);
            int first{},second{},third{};
            if (!(values>>first)) throw std::runtime_error("Invalid HRZ cloud settings");
            switch (field) {
            case Field::Type: result.type=first; break;
            case Field::Fog: result.fog=first!=0; break;
            case Field::VisualHeight: result.visualHeight=static_cast<float>(first); break;
            case Field::Dome:
                if (!(values>>second)) throw std::runtime_error("Invalid HRZ cloud dome");
                result.offset=static_cast<float>(first);
                result.height=static_cast<float>(second)*3.f;
                break;
            case Field::Brightness:
                if (!(values>>second>>third)) throw std::runtime_error("Invalid HRZ cloud brightness");
                result.brightness=static_cast<unsigned>(std::clamp(first,0,255));
                result.variance=static_cast<unsigned>(std::clamp(second,0,int(result.brightness)));
                // 00478340 uses FILD, multiply by 0.01, then truncation to an
                // integer. Preserve that original loss of fractional nimbus.
                result.nimbus=std::trunc(static_cast<float>(double(third)*.01));
                break;
            case Field::Wind:
                if (!(values>>second)) throw std::runtime_error("Invalid HRZ cloud wind");
                result.windSpeed=static_cast<float>(first); result.windDirection=static_cast<float>(second);
                break;
            default: break;
            }
        }
        return result;
    }

    inline TrackClouds LoadNFS4Clouds(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open cloud settings: " + path.string());
        TrackClouds result;
        bool section=false;
        std::string line;
        while (std::getline(input,line)) {
            auto const begin=line.find_first_not_of(" \t\r");
            if (begin==std::string::npos) continue;
            line.erase(0,begin);
            line.erase(line.find_last_not_of(" \t\r")+1);
            if (line.front()=='[') { section=line=="[clouds]"; continue; }
            auto const equal=line.find('=');
            if (!section || equal==std::string::npos) continue;
            auto key=line.substr(0,equal);
            key.erase(key.find_last_not_of(" \t")+1);
            float value;
            if (!(std::istringstream(line.substr(equal+1))>>value) || !std::isfinite(value))
                throw std::runtime_error("Invalid cloud setting: " + key);
            if (key=="cloudType") result.type=static_cast<int>(value);
            else if (key=="cloudBright") result.brightness=static_cast<unsigned>(std::clamp(value,0.f,255.f));
            else if (key=="cloudVariance") result.variance=static_cast<unsigned>(std::clamp(value,0.f,255.f));
            else if (key=="cloudNimbus") result.nimbus=value;
            else if (key=="cloudYOffset") result.offset=value;
            else if (key=="cloudHeight") result.height=value;
            else if (key=="cloudUscale") result.uScale=value==0 ? 1 : value;
            else if (key=="cloudVscale") result.vScale=value==0 ? 1 : value;
            else if (key=="cloudFog") result.fog=value!=0;
            else if (key=="cloudVisualHeight") result.visualHeight=value;
            else if (key=="windSpeed") result.windSpeed=value;
            else if (key=="windDir") result.windDirection=value;
        }
        result.variance=std::min(result.variance,result.brightness);
        return result;
    }
}
