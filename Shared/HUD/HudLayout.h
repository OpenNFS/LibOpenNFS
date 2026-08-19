#pragma once
#include <filesystem>
#include <Common/NFSVersion.h>
#include <istream>
#include <map>
#include <string>

namespace LibOpenNFS::Shared {
    struct HudRectangle {
        float x{}, y{}, width{}, height{}; // Normalized, origin at top left.
    };

    class HudLayout {
      public:
        static HudLayout Load(std::filesystem::path const &path, NFSVersion version);
        static HudLayout Read(std::istream &input, NFSVersion version);
        HudRectangle const *Find(std::string const &name) const;
        std::map<std::string, HudRectangle> const &Rectangles() const { return m_rectangles; }
      private:
        std::map<std::string, HudRectangle> m_rectangles;
    };
}
