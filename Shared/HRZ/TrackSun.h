#pragma once
#include "../FSH/FshTexture.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cmath>

namespace LibOpenNFS::Shared {
    struct TrackSun {
        bool enabled{}, rotates{}, additive{true}, inFront{};
        float theta{}, rho{}, radius{}; // Angles in turns, radius in original world units.
    };

    // NFS3 0047a970 and HS 004c9050 read A/B/R integer tags from the
    // selected texture. Missing required tags leave the sun disabled.
    inline TrackSun ReadSunMetadata(FshTexture const *texture) {
        TrackSun result;
        if (!texture || texture->TextAttachments().empty()) return result;
        auto const &text=texture->TextAttachments().front();
        auto integer=[&](char tag,int &value) {
            auto const position=text.find(tag);
            return position!=std::string::npos && bool(std::istringstream(text.substr(position+1))>>value);
        };
        int theta{},rho{},radius{};
        if (!integer('A',theta) || !integer('B',rho) || !integer('R',radius)) return result;
        constexpr float DegreesToTurns=1.f/360.f;
        constexpr float RadiusScale=10;
        result.theta=theta*DegreesToTurns;
        result.rho=rho*DegreesToTurns;
        result.radius=radius*RadiusScale;
        result.rotates=text.find("ROTATE")!=std::string::npos;
        result.additive=text.find("NOADD")==std::string::npos;
        result.inFront=text.find("INFRONT")!=std::string::npos;
        result.enabled=true;
        return result;
    }

    inline TrackSun LoadNFS4Sun(std::filesystem::path const &path,FshTexture const *texture) {
        TrackSun result;
        if (!texture) return result;
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open sun settings: "+path.string());
        std::string line;
        bool section=false;
        while (std::getline(input,line)) {
            auto const begin=line.find_first_not_of(" \t\r");
            if (begin==std::string::npos) continue;
            line.erase(0,begin); line.erase(line.find_last_not_of(" \t\r")+1);
            if (line.front()=='[') { section=line=="[sun]"; continue; }
            auto const equal=line.find('=');
            if (!section || equal==std::string::npos) continue;
            auto key=line.substr(0,equal); key.erase(key.find_last_not_of(" \t")+1);
            float value;
            if (!(std::istringstream(line.substr(equal+1))>>value) || !std::isfinite(value))
                throw std::runtime_error("Invalid sun setting: "+key);
            if (key=="hasSun") result.enabled=value!=0;
            else if (key=="angleTheta") result.theta=value;
            else if (key=="angleRho") result.rho=value;
            else if (key=="radius") result.radius=value;
            else if (key=="rotates") result.rotates=value!=0;
            else if (key=="additive") result.additive=value!=0;
            else if (key=="inFront") result.inFront=value!=0;
        }
        // HS falls back to texture metadata when hasSun is zero; a missing
        // texture disables even an explicitly configured INI sun.
        return result.enabled ? result : ReadSunMetadata(texture);
    }
}
