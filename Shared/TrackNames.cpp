#include "TrackNames.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <vector>

namespace LibOpenNFS::Shared {
    std::map<std::string, std::string> LoadTrackNames(NFSVersion version, std::filesystem::path const &gameDirectory) {
        bool const pc = version == NFSVersion::NFS_2 || version == NFSVersion::NFS_2_SE;
        if (!pc && version != NFSVersion::NFS_3_PS1 && version != NFSVersion::NFS_2_PS1) return {};
        std::ifstream input(gameDirectory / (pc ? "fedata/pc/text/text.eng" : "ztext.eng"), std::ios::binary);
        if (!input) return {};
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)), {});
        bool const nfs2 = pc || version == NFSVersion::NFS_2_PS1;
        bool const specialEdition = version == NFSVersion::NFS_2_SE;
        unsigned const firstTrackEntry = pc ? (specialEdition ? 61 : 55) : (nfs2 ? 28 : 45);
        constexpr unsigned TextEntryBytes = 12, StringOffset = 8;
        // NFS2 PC uses the same 12-byte text entries as PS1; SE inserts Last Resort (tr04).
        // NFS3 PAL front.bin at 0x33f08: menu order -> physical track/variant.
        // The low nibble selects trXX; bit 4 selects b instead of a.
        std::vector<unsigned> const trackIds = specialEdition ? std::vector<unsigned>{0,2,4,3,5,6,7,8} : nfs2 ? std::vector<unsigned>{0,2,3,5,6,7,8} :
            std::vector<unsigned>{0,1,3,4,16,17,19,20,2,5,6,7,8,21};
        std::map<std::string, std::string> names;
        for (unsigned i = 0; i < trackIds.size(); ++i) {
            auto const entry = (firstTrackEntry + i) * TextEntryBytes + StringOffset;
            if (entry + 4 > bytes.size()) return {};
            unsigned const offset = unsigned(bytes[entry]) | unsigned(bytes[entry+1]) << 8 |
                                    unsigned(bytes[entry+2]) << 16 | unsigned(bytes[entry+3]) << 24;
            if (offset >= bytes.size()) return {};
            auto const end = std::find(bytes.begin() + offset, bytes.end(), 0);
            if (end == bytes.end() || end == bytes.begin() + offset || end - (bytes.begin()+offset) > 128) return {};
            char id[16];
            if (nfs2) std::snprintf(id, sizeof(id), pc ? "tr%02u" : "ztr%02u", trackIds[i]);
            else {
                std::snprintf(id, sizeof(id), "zzztr%02ua", trackIds[i] & 15);
                id[7] = trackIds[i] & 16 ? 'b' : 'a';
            }
            names.emplace(id, std::string(bytes.begin() + offset, end));
        }
        // Shipped geometry, but absent from the original selectable-track table.
        if (!nfs2) names.emplace("zzztr02b", names.at("zzztr02a") + " (alternate)");
        return names;
    }
}
