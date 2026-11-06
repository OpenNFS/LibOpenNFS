#pragma once
#include "../Shared/VIV/VivArchive.h"
#include "GEO/GeoFile.h"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace LibOpenNFS::NFS2 {
    inline std::vector<uint8_t> ReadCarArchiveEntry(std::filesystem::path const &base, std::string name) {
        auto const path = base.parent_path().parent_path().parent_path() / "sim/cardata/cardata.viv";
        if (!std::filesystem::is_regular_file(path))
            return {};
        struct Cache {
            std::filesystem::path path;
            std::filesystem::file_time_type modified;
            Shared::VivArchive archive;
        };
        thread_local Cache cached;
        auto const modified = std::filesystem::last_write_time(path);
        if (cached.path != path || cached.modified != modified) {
            Shared::VivArchive archive;
            if (!Shared::VivArchive::Load(path.string(), archive))
                return {};
            cached = {path, modified, std::move(archive)};
        }
        auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            return text;
        };
        name = lower(name);
        for (auto const &entry : cached.archive.files)
            if (lower(entry.filename) == name)
                return entry.data;
        return {};
    }

    template <class Platform> bool LoadCarGeometry(std::string const &base, GeoFile<Platform> &geometry) {
        if (std::filesystem::is_regular_file(base + ".geo"))
            return GeoFile<Platform>::Load(base + ".geo", geometry);
        // Special Edition keeps its GEO models in CARDATA.VIV alongside the
        // performance records. Read them directly without modifying the install.
        auto bytes = ReadCarArchiveEntry(base, std::filesystem::path(base).filename().string() + ".geo");
        if (bytes.empty())
            return false;
        std::istringstream stream(std::string(bytes.begin(), bytes.end()), std::ios::binary);
        return GeoFile<Platform>::Load(stream, geometry);
    }
} // namespace LibOpenNFS::NFS2
