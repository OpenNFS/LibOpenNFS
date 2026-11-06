#pragma once
#include "../Entities/Track.h"
#include "../Shared/HRZ/TrackSky.h"
#include <numbers>

namespace LibOpenNFS::NFS2 {
    inline std::vector<float> HorizonNumbers(std::filesystem::path const &path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot read NFS2 horizon: " + path.string());
        std::string text((std::istreambuf_iterator<char>(input)), {}), clean;
        bool comment = false;
        for (size_t i = 0; i < text.size(); ++i) {
            if (!comment && text[i] == '/' && i + 1 < text.size() && text[i+1] == '*') { comment = true; ++i; }
            else if (comment && text[i] == '*' && i + 1 < text.size() && text[i+1] == '/') { comment = false; ++i; clean += ' '; }
            else if (!comment) clean += text[i] == ',' ? ' ' : text[i];
        }
        std::vector<float> values;
        std::istringstream numbers(clean);
        for (float value; numbers >> value;) {
            if (!std::isfinite(value)) throw std::runtime_error("Nonfinite NFS2 horizon setting");
            values.push_back(value);
        }
        return values;
    }

    inline Shared::TrackSky LoadSky(Track const &track) {
        auto const base = std::filesystem::path(track.basePath);
        auto const accelerated = base.parent_path().parent_path() / "se" / ("3" + track.name + ".hrz");
        bool const useAccelerated = track.nfsVersion == NFSVersion::NFS_2_SE && std::filesystem::exists(accelerated);
        auto const values = HorizonNumbers(useAccelerated ? accelerated : std::filesystem::path(track.basePath + ".hrz"));
        bool const playStation = track.nfsVersion == NFSVersion::NFS_2_PS1;
        if (values.size() < (playStation ? 24u : useAccelerated ? 27u : 26u)) throw std::runtime_error("Truncated NFS2 horizon settings");
        Shared::TrackSky result;
        auto &h = result.horizon;
        auto colour = [&](unsigned offset) { return glm::vec3(values[offset], values[offset+1], values[offset+2]); };
        unsigned const offset = useAccelerated ? 2 : 0;
        h.black = values[offset] != 0; h.mirror = values[offset+1] != 0;
        h.radius = values[offset+2]; h.rotationRadians = values[offset+3] * std::numbers::pi_v<float> / 180.f;
        h.baseHeight = values[offset+5]; h.gradientHeight = values[offset+6];
        if (playStation) {
            // PS1's HRZ has no PC black flag and explicitly describes both
            // gradient colours and the image's top/bottom world heights.
            h.black = false; h.mirror = values[0] != 0;
            h.radius = values[1]; h.rotationRadians = values[2] * std::numbers::pi_v<float> / 180.f;
            h.baseHeight = values[4]; h.gradientHeight = values[5]; h.gradientMiddle = values[6];
            h.imageTop = values[7]; h.imageBottom = values[8];
            h.earthTop = colour(9); h.earthBottom = colour(12);
            h.skyTop = colour(15); h.skyBottom = colour(18); h.oppositeSkyBottom = colour(21);
        } else if (useAccelerated) {
            h.gradientMiddle = values[9]; h.imageTop = values[10]; h.imageBottom = values[11];
            h.earthTop = colour(12); h.earthBottom = colour(15);
            h.skyTop = colour(18); h.skyBottom = colour(21); h.oppositeSkyBottom = colour(24);
        } else {
            h.imageTop = h.gradientHeight; h.imageBottom = h.gradientHeight * values[7] / 100.f;
            h.gradientMiddle = h.imageBottom;
            h.skyTop = h.skyBottom = h.oppositeSkyBottom = colour(8);
            h.earthTop = h.earthBottom = colour(11);
        }
        if (h.radius <= 0 || h.gradientHeight <= 0 || h.imageTop <= h.imageBottom)
            throw std::runtime_error("Invalid NFS2 horizon dimensions");
        // The first eight texture slots are horizon panels. Use the already
        // decoded colour-key alpha, and bake the mirrored half into the panorama.
        auto const &first = track.trackTextureAssets.at(0);
        unsigned height = 0, panelWidth = first.width;
        for (unsigned i = 0; i < 8; ++i) {
            height = std::max(height, track.trackTextureAssets.at(i).height);
            panelWidth = std::max(panelWidth, track.trackTextureAssets.at(i).width);
        }
        auto &image = result.panorama;
        image.width = panelWidth * (h.mirror ? 16 : 8); image.height = height;
        image.rgba.resize(size_t(image.width) * height * 4);
        for (unsigned panel = 0; panel < (h.mirror ? 16u : 8u); ++panel) {
            auto const &source = track.trackTextureAssets.at(panel < 8 ? panel : 15-panel);
            if (!playStation && source.width != first.width) throw std::runtime_error("Inconsistent NFS2 horizon panel widths");
            for (unsigned y = 0; y < source.height; ++y)
                for (unsigned x = 0; x < panelWidth; ++x) {
                    // Each panel spans the same angle, even when stored at
                    // a different resolution (Proving Grounds' first pair).
                    auto const sampleX = x*source.width/panelWidth;
                    auto const sourceX = panel < 8 ? sampleX : source.width-1-sampleX;
                    std::copy_n(source.data.data() + (size_t(y)*source.width+sourceX)*4, 4,
                                image.rgba.data() + (size_t(y+(playStation ? height-source.height : 0))*image.width+panel*panelWidth+x)*4);
                }
        }
        return result;
    }
}
