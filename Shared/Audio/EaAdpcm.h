#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace LibOpenNFS::Shared {
    constexpr unsigned EaAdpcmGroupFrames=28;
    struct EaAdpcmHistory { int current{},previous{}; };

    // Shared arithmetic for SCHl stereo blocks and BNK mono/stereo groups.
    // Predictor table/packing were documented in the original MusicLoader
    // (Anisimovsky/Kirnocenskij); container framing is handled by each reader.
    inline std::int16_t ExpandEaAdpcm(unsigned nibble,unsigned predictor,unsigned shift,EaAdpcmHistory &history) {
        constexpr std::array<int,20> coefficients={0,240,460,392,0,0,-208,-220,0,1,3,4,7,8,10,11,0,-1,-3,-4};
        int const signedNibble=nibble<8 ? int(nibble) : int(nibble)-16;
        int const residual=signedNibble*(1<<(20-shift));
        int const predicted=residual+history.current*coefficients[predictor]+history.previous*coefficients[predictor+4];
        int const sample=std::clamp((predicted+128)>>8,-32768,32767);
        history.previous=history.current;
        history.current=sample;
        return static_cast<std::int16_t>(sample);
    }
}
