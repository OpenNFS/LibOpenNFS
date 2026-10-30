#pragma once
#include "../FSH/FshArchive.h"
#include <array>
#include <filesystem>

namespace LibOpenNFS::Shared {
    // Screen-space artwork from HS 004d09b0/004d0d20, authored at 640x480.
    // The renderer receives decoded images and rectangles, not FSH identifiers.
    struct StartLightsArtwork {
        FshTexture atlas, glow;
        float x{224}, y{144}, lampSize{48}, glowSize{72};
        float glowOffsetX{-12}, glowOffsetY{-8};
        // Each layer is a half-lamp, mirrored about the centre by the renderer.
        std::array<std::array<float, 4>, 2> layers{{
            {0.f, 180.f / 256, 30.f / 256, 243.f / 256},
            {33.f / 256, 180.f / 256, 63.f / 256, 243.f / 256}}};
    };

    inline StartLightsArtwork LoadHighStakesStartLights(std::filesystem::path const &gameArt) {
        FshArchive hud, effects;
        if (!hud.Load((gameArt / "hud98.qfs").string())) throw std::runtime_error(hud.LastError());
        if (!effects.Load((gameArt / "sfx.fsh").string())) throw std::runtime_error(effects.LastError());
        auto const *atlas = hud.GetTexture("4444");
        auto const *glow = effects.GetTexture("glw3"); // 00533a80 -> 008aa3c8.
        if (!atlas || !glow) throw std::runtime_error("Missing High Stakes start-light artwork");
        StartLightsArtwork result;
        result.atlas = *atlas;
        result.glow = *glow;
        return result;
    }
}
