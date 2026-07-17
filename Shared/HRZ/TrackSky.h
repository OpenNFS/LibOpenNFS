#pragma once

#include "HrzFile.h"
#include "TrackWeather.h"
#include "TrackLighting.h"
#include "TrackClouds.h"
#include "TrackSun.h"
#include "TrackFog.h"
#include "../FSH/FshArchive.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <sstream>

namespace LibOpenNFS::Shared {
    struct SkyImage {
        unsigned width{}, height{};
        std::vector<std::uint8_t> rgba;
    };
    struct TrackSky {
        HorizonSettings horizon;
        TrackWeather weather;
        TrackLighting lighting;
        TrackClouds cloudSettings;
        TrackSun sunSettings;
        TrackFog fog;
        SkyImage panorama, clouds, sun, reflection;
    };

    inline SkyImage SkyTexture(FshTexture const *texture) {
        return texture ? SkyImage{texture->Width(),texture->Height(),texture->ToRGBA()} : SkyImage{};
    }

    // Join eight original horizon sectors without resampling. Keep alpha for
    // blending the irregular skyline over the track's sky gradient.
    inline SkyImage JoinHorizon(std::array<FshTexture const *,8> const &sectors) {
        if (!sectors[0]) throw std::runtime_error("Missing track horizon sector");
        auto const width = sectors[0]->Width(), height = sectors[0]->Height();
        if (width==0 || height==0) throw std::runtime_error("Empty track horizon sector");
        SkyImage result{unsigned(width)*8,unsigned(height),{}};
        result.rgba.resize(std::size_t(result.width)*height*4);
        for (unsigned sector=0; sector<8; ++sector) {
            auto const *texture = sectors[sector];
            if (!texture || texture->Width()!=width || texture->Height()!=height)
                throw std::runtime_error("Missing or inconsistent track horizon sector");
            auto const pixels = texture->ToRGBA();
            for (unsigned row=0; row<height; ++row)
                std::copy_n(pixels.begin()+std::size_t(row)*width*4,width*4,
                    result.rgba.begin()+(std::size_t(row)*result.width+sector*width)*4);
        }
        return result;
    }

    inline TrackSky LoadNFS3Sky(std::filesystem::path const &trackTextures,
                                std::filesystem::path const &skyTextures, std::filesystem::path const &hrz,
                                TrackConditions conditions = {}) {
        FshArchive track, sky;
        HrzFile settings;
        if (!track.Load(trackTextures.string()) || !sky.Load(skyTextures.string()) || !HrzFile::Load(hrz.string(),settings))
            throw std::runtime_error("Cannot load NFS3 track sky: " + hrz.string());
        TrackSky result;
        result.horizon = settings.horizon;
        result.cloudSettings = LoadNFS3Clouds(hrz);
        result.fog = LoadNFS3Fog(hrz);
        result.weather = LoadTrackWeather(hrz);
        result.lighting = LoadTrackLighting(hrz);
        if (result.horizon.hasImage) {
            std::array<FshTexture const *,8> sectors;
            if (track.TextureCount()<8) throw std::runtime_error("Missing NFS3 horizon sectors");
            // Archive order is authoritative: names may differ or repeat.
            for (unsigned i=0; i<8; ++i) sectors[i]=&track.GetTexture(i);
            result.panorama = JoinHorizon(sectors);
        }
        result.clouds = SkyTexture(sky.GetTexture(conditions.weather ? (conditions.night ? "CLWN" : "CLWD") :
                                                           (conditions.night ? "CLDN" : "CLDD")));
        result.reflection = SkyTexture(sky.GetTexture(conditions.weather ? (conditions.night ? "CHNW" : "CHRW") :
                                                               (conditions.night ? "CHRN" : "CHRD")));
        // NFS3 0047ac30 requests SNNW for wet nights. Many shipped archives
        // omit it; 0047a970 then leaves the sun disabled instead of using SUNW.
        auto const *sun=sky.GetTexture(conditions.weather ? (conditions.night ? "SNNW" : "SUNW") :
                                                         (conditions.night ? "SUNN" : "SUND"));
        result.sun = SkyTexture(sun);
        result.sunSettings = ReadSunMetadata(sun);
        return result;
    }

    inline HorizonSettings LoadNFS4Horizon(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open NFS4 horizon settings: "+path.string());
        HorizonSettings result;
        result.cameraFacingStrip=true;
        std::string line;
        bool strip = false, foundRadius = false, foundSky = false;
        while (std::getline(input,line)) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (!line.empty() && line.front()=='[') { strip = line=="[strip]"; continue; }
            if (!strip) continue;
            auto const equal = line.find('=');
            if (equal==std::string::npos) continue;
            auto const key = line.substr(0,equal);
            auto value = line.substr(equal+1);
            for (auto &c : value) if (c=='[' || c==']' || c==',') c=' ';
            auto scalar = [&] {
                float v{};
                if (!(std::istringstream(value)>>v) || !std::isfinite(v)) throw std::runtime_error("Invalid horizon setting: "+key);
                return v;
            };
            auto colour = [&] {
                glm::vec3 v{};
                if (!(std::istringstream(value)>>v.x>>v.y>>v.z) || !std::isfinite(v.x+v.y+v.z))
                    throw std::runtime_error("Invalid horizon colour: "+key);
                return v;
            };
            if (key=="hrzfRadius") { result.radius=scalar(); foundRadius=true; }
            // NFS4 normalizes this value to [0,1] turns (004c9c30).
            else if (key=="hrzAngle") result.rotationRadians=scalar()*6.28318530718f;
            else if (key=="hrzBottomYOff") result.baseHeight=scalar();
            else if (key=="hrzGouraudHeight") result.gradientHeight=scalar();
            else if (key=="hrzGouraudMiddle") result.gradientMiddle=scalar();
            else if (key=="hrzPmxTop") result.imageTop=scalar();
            else if (key=="hrzPmxBottom") result.imageBottom=scalar();
            else if (key=="hrzSkyTopColor") { result.skyTop=colour(); foundSky=true; }
            else if (key=="hrzSunColor") result.skyBottom=colour();
            else if (key=="hrzOppositeSunColor") result.oppositeSkyBottom=colour();
            else if (key=="hrzEarthTopColor") result.earthTop=colour();
            else if (key=="hrzEarthBotColor") result.earthBottom=colour();
            else if (key=="hrzShouldDrawBlack") result.black=scalar()!=0;
            else if (key=="hrzMirror") result.mirror=scalar()!=0;
            else if (key=="hrzHasPMX") result.hasImage=scalar()!=0;
        }
        if (!foundRadius || !foundSky || result.radius<=0 || result.gradientHeight<=0 ||
            (result.hasImage && result.imageTop<=result.imageBottom)) throw std::runtime_error("Incomplete NFS4 horizon settings");
        return result;
    }

    // NFS4 draws sixteen panels from eight textures. The second half either
    // repeats the first or reverses both texture order and horizontal UVs
    // (004c9c30 texture table, 004cb810 quad assignment).
    inline SkyImage ExpandNFS4Horizon(SkyImage const &strip, bool mirror) {
        if (!strip.width || !strip.height || strip.rgba.size()!=std::size_t(strip.width)*strip.height*4)
            throw std::runtime_error("Invalid NFS4 horizon strip");
        SkyImage result;
        result.width=strip.width*2;
        result.height=strip.height;
        result.rgba.resize(std::size_t(result.width)*result.height*4);
        for (unsigned y=0; y<strip.height; ++y) {
            for (unsigned x=0; x<result.width; ++x) {
                unsigned const sourceX=x<strip.width ? x : (mirror ? result.width-1-x : x-strip.width);
                auto const source=(std::size_t(y)*strip.width+sourceX)*4;
                auto const destination=(std::size_t(y)*result.width+x)*4;
                std::copy_n(strip.rgba.begin()+source,4,result.rgba.begin()+destination);
            }
        }
        return result;
    }

    inline TrackSky LoadNFS4Sky(std::filesystem::path const &archivePath, std::filesystem::path const &ini,
                                TrackConditions conditions = {}, int roadSlices=std::numeric_limits<int>::max()) {
        FshArchive archive;
        if (!archive.Load(archivePath.string())) throw std::runtime_error("Cannot load NFS4 sky: "+archive.LastError());
        TrackSky result;
        result.horizon = LoadNFS4Horizon(ini);
        result.fog = LoadNFS4Fog(ini,roadSlices);
        result.cloudSettings = LoadNFS4Clouds(ini);
        result.weather = LoadTrackWeather(ini,roadSlices);
        result.lighting = LoadTrackLighting(ini);
        if (result.horizon.hasImage) {
            std::array<FshTexture const *,8> sectors;
            for (unsigned i=0; i<8; ++i) sectors[i]=archive.GetTexture(std::string(conditions.night ? "HN" : "HD") +
                (conditions.weather ? "W" : "C") + std::to_string(i));
            result.panorama = ExpandNFS4Horizon(JoinHorizon(sectors),result.horizon.mirror);
        }
        result.clouds = SkyTexture(archive.GetTexture(conditions.weather ? (conditions.night ? "CLWN" : "CLWD") :
                                                               (conditions.night ? "CLDN" : "CLDD")));
        // Original 004c93b0 selects all three images from the same condition
        // branch, including the distinct wet-night reflection and sun.
        result.reflection = SkyTexture(archive.GetTexture(conditions.weather ? (conditions.night ? "CHNW" : "CHRW") :
                                                                   (conditions.night ? "CHRN" : "CHRD")));
        auto const *sun=archive.GetTexture(conditions.weather ? (conditions.night ? "SNNW" : "SUNW") :
                                                             (conditions.night ? "SUNN" : "SUND"));
        result.sun = SkyTexture(sun);
        result.sunSettings = LoadNFS4Sun(ini,sun);
        return result;
    }
}
