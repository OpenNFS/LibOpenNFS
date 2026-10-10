#pragma once

#include <string>
#include <string_view>

namespace LibOpenNFS {
    // Western PC menu files store single-byte Windows text, not UTF-8.
    inline std::string Windows1252ToUtf8(std::string_view text) {
        constexpr unsigned extended[] = {
            0x20ac, 0xfffd, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021,
            0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0xfffd, 0x17d, 0xfffd,
            0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
            0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0xfffd, 0x17e, 0x178};
        std::string result;
        for (unsigned char byte : text) {
            unsigned const code = byte >= 0x80 && byte < 0xa0 ? extended[byte - 0x80] : byte;
            if (code < 0x80) result += static_cast<char>(code);
            else {
                if (code >= 0x800) {
                    result += static_cast<char>(0xe0 | (code >> 12));
                    result += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
                } else result += static_cast<char>(0xc0 | (code >> 6));
                result += static_cast<char>(0x80 | (code & 0x3f));
            }
        }
        return result;
    }
}
