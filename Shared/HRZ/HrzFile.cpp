#include "HrzFile.h"

#include "Common/Logging.h"
#include <sstream>
#include <cmath>
#include <numbers>

namespace LibOpenNFS::Shared {
    bool HrzFile::Load(std::string const &hrzPath, HrzFile &hrzFile) {
        LogInfo("Loading HRZ File located at %s", hrzPath.c_str());
        std::ifstream hrz(hrzPath, std::ios::in | std::ios::binary);

        bool const loadStatus{hrzFile._SerializeIn(hrz)};
        hrz.close();

        return loadStatus;
    }

    void HrzFile::Save(std::string const &hrzPath, HrzFile &hrzFile) {
        LogInfo("Saving HRZ File to %s", hrzPath.c_str());
        std::ofstream hrz(hrzPath, std::ios::out | std::ios::binary);
        hrzFile._SerializeOut(hrz);
    }

    bool HrzFile::_SerializeIn(std::ifstream &ifstream) {
        horizon = {};
        skyTopColour = skyBottomColour = glm::vec3(0);
        bool foundSkyTop = false;
        bool foundSkyBottom = false;

        std::string str, strSkyTopColour, strSkyBottomColour;
        auto colour = [](std::string line) {
            for (auto &c : line) if (c==',') c=' ';
            glm::vec3 value{};
            if (!(std::istringstream(line)>>value.r>>value.g>>value.b) ||
                !std::isfinite(value.r+value.g+value.b)) throw std::runtime_error("Invalid HRZ horizon colour");
            return value;
        };

        while (std::getline(ifstream, str)) {
            auto number = [&] {
                std::string line;
                float value{};
                if (!std::getline(ifstream,line) || !(std::istringstream(line) >> value) || !std::isfinite(value))
                    throw std::runtime_error("Invalid HRZ horizon number");
                return value;
            };
            if (str.find("/* Black Horizon") != std::string::npos) horizon.black = number()!=0;
            else if (str.find("/* Mirror Flag") != std::string::npos) horizon.mirror = number()!=0;
            else if (str.find("/* The radius of the horizon") != std::string::npos) horizon.radius = number();
            else if (str.find("/* The angle of rotation for the horizon") != std::string::npos)
                horizon.rotationRadians = number()*std::numbers::pi_v<float>/180;
            else if (str.find("/* Has a pixmap") != std::string::npos) horizon.hasImage = number()!=0;
            else if (str.find("/* How high in the air the base") != std::string::npos) horizon.baseHeight = number();
            else if (str.find("/* Height of the Gourad shaded area") != std::string::npos) horizon.gradientHeight = number();
            else if (str.find("/* Midpoint of Gourad shaded area") != std::string::npos) horizon.gradientMiddle = number();
            else if (str.find("/* Top of horizon pixmap") != std::string::npos) horizon.imageTop = number();
            else if (str.find("/* Bottom of horizon pixmap") != std::string::npos) horizon.imageBottom = number();
            else if (str.find("/* r,g,b value at top of Gourad shaded EARTH") != std::string::npos) {
                std::getline(ifstream,strSkyTopColour);
                horizon.earthTop = colour(strSkyTopColour);
            } else if (str.find("/* r,g,b value at base of Gourad shaded EARTH") != std::string::npos) {
                std::getline(ifstream,strSkyBottomColour);
                horizon.earthBottom = colour(strSkyBottomColour);
            }
            if (str.find("/* r,g,b value at top of Gourad shaded SKY area */") != std::string::npos) {
                std::getline(ifstream, strSkyTopColour);
                foundSkyTop = true;
                skyTopColour = colour(strSkyTopColour);
            }
            if (str.find("/* r,g,b values for base of Gourad shaded SKY area */") != std::string::npos) {
                std::getline(ifstream, strSkyBottomColour);
                foundSkyBottom = true;
                skyBottomColour = colour(strSkyBottomColour);
                std::getline(ifstream,strSkyBottomColour);
                horizon.oppositeSkyBottom = colour(strSkyBottomColour);
            }
        }

        horizon.skyTop = skyTopColour;
        horizon.skyBottom = skyBottomColour;
        return foundSkyTop && foundSkyBottom && horizon.radius>0 && horizon.gradientHeight>0 &&
               (!horizon.hasImage || horizon.imageTop>horizon.imageBottom);
    }

    void HrzFile::_SerializeOut(std::ofstream &ofstream) {
        ASSERT(false, "HRZ Output serialization is not implemented yet");
    }
} // namespace LibOpenNFS::Shared
