#pragma once

#include "../../Common/IRawData.h"

namespace LibOpenNFS::NFS4 {
    static constexpr uint32_t COLOUR_TABLE_OFFSET = 0x043C;
    static constexpr uint32_t MENU_NAME_FILEPOS_OFFSET = 0x03C8;
    static constexpr uint32_t ENGINE_LOCATION_OFFSET = 0x03BB;
    static constexpr uint32_t SERIAL_OFFSET = 0x031E;
    static constexpr uint32_t VEHICLE_FLAGS_OFFSET = 0x037A;
    static constexpr uint32_t VEHICLE_CLASS_OFFSET = 0x0382;

    class FedataFile : IRawData {
      public:
        FedataFile() = default;

        static bool Load(std::string const &fedataPath, FedataFile &fedataFile);
        static void Save(std::string const &fedataPath, FedataFile &fedataFile);

        std::string menuName;
        std::vector<std::string> primaryColourNames;
        uint8_t engineLocation{}; // 0 front, 1 mid, 2 rear; physics treats nonzero as rear impact damage.
        int32_t serial{};
        uint32_t vehicleFlags{}, vehicleClass{};

      private:
        bool _SerializeIn(std::ifstream &ifstream) override;
        void _SerializeOut(std::ofstream &ofstream) override;

        uint8_t m_nPriColours;
    };
} // namespace LibOpenNFS::NFS4
