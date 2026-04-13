#pragma once

#include "../../Common/IRawData.h"
#include "HorizonSettings.h"

namespace LibOpenNFS::Shared {
    class HrzFile : IRawData {
      public:
        HrzFile() = default;
        static bool Load(std::string const &hrzPath, HrzFile &hrzFile);
        static void Save(std::string const &hrzPath, HrzFile &hrzFile);

        glm::vec3 skyTopColour;
        glm::vec3 skyBottomColour;
        HorizonSettings horizon;

      private:
        bool _SerializeIn(std::ifstream &ifstream) override;
        void _SerializeOut(std::ofstream &ofstream) override;
    };
} // namespace LibOpenNFS::Shared
