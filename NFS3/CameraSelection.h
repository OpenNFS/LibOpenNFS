#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace LibOpenNFS::NFS3 {
    // Original PC camera-mode 16 initializer, 00423439..0042349d.
    // Keep original mode values at the asset boundary. OpenNFS currently runs
    // forward single races, represented by the default context.
    struct RaceIntroContext {
        std::uint32_t raceMode{};       // 006fd3b8; zero is single race.
        std::uint32_t sessionMode{};    // 006fd3b0; mode 4 forces an attached camera.
        bool reversed{};               // 006fd4c0.
        std::uint8_t playerFlags{};     // 0055eb2e; bit 0x20 takes precedence.
    };
    inline constexpr unsigned TrackIntroSlot = 0;
    inline constexpr unsigned ForwardAttachedIntroSlot = 4;
    inline constexpr unsigned ReverseAttachedIntroSlot = 5;
    inline constexpr std::uint8_t ForceForwardIntroFlag = 0x20;

    [[nodiscard]] constexpr unsigned SelectRaceIntro(RaceIntroContext context = {}) {
        if (context.playerFlags & ForceForwardIntroFlag)
            return ForwardAttachedIntroSlot;
        if (context.raceMode == 0 && context.sessionMode != 4 && !context.reversed)
            return TrackIntroSlot;
        return context.reversed ? ReverseAttachedIntroSlot : ForwardAttachedIntroSlot;
    }
    // 0040f280 loads 00a, then 01..06. 00.can is not loaded by this build.
    inline constexpr std::array<std::string_view, 7> CameraSlotSuffixes{
        "00a.can", "01.can", "02.can", "03.can", "04.can", "05.can", "06.can"};
}
