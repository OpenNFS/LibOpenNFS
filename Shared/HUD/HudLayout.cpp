#include "HudLayout.h"
#include <cmath>
#include <fstream>
#include <regex>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    HudLayout HudLayout::Load(std::filesystem::path const &path, NFSVersion version) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open HUD layout: " + path.string());
        return Read(input, version);
    }

    HudLayout HudLayout::Read(std::istream &input, NFSVersion version) {
        if (version != NFSVersion::NFS_3 && version != NFSVersion::NFS_4)
            throw std::invalid_argument("Unsupported HUD layout version");
        static std::regex const row(R"(^\s*([A-Za-z0-9_]+):\s*\(([^,]+),([^\)]+)\)\s*-\s*\(([^,]+),([^\)]+)\)\s*$)");
        HudLayout result;
        unsigned lineNumber = 0;
        for (std::string line; std::getline(input, line);) {
            ++lineNumber;
            if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
            std::smatch match;
            if (line.size() > 4096 || !std::regex_match(line, match, row))
                throw std::runtime_error("Invalid HUD layout row " + std::to_string(lineNumber));
            auto number = [&](unsigned index) {
                std::string const text = match[index].str();
                std::size_t end = 0;
                float const value = std::stof(text, &end);
                if (!std::isfinite(value) || text.find_first_not_of(" \t\r", end) != std::string::npos)
                    throw std::runtime_error("Invalid HUD coordinate");
                return value;
            };
            HudRectangle rect{number(2),number(3),number(4),number(5)};
            if (version == NFSVersion::NFS_3) { rect.width -= rect.x; rect.height -= rect.y; }
            if (rect.width < 0 || rect.height < 0) throw std::runtime_error("Negative HUD rectangle size");
            if (!result.m_rectangles.emplace(match[1].str(), rect).second) throw std::runtime_error("Duplicate HUD layout entry");
        }
        if (input.bad() || result.m_rectangles.empty()) throw std::runtime_error("Empty or unreadable HUD layout");
        return result;
    }

    HudRectangle const *HudLayout::Find(std::string const &name) const {
        auto const found = m_rectangles.find(name);
        return found == m_rectangles.end() ? nullptr : &found->second;
    }
}
