#include "FedataFile.h"


#include <Common/Logging.h>
#include <Common/TextEncoding.h>

namespace LibOpenNFS::NFS4 {
    bool FedataFile::Load(std::string const &fedataPath, FedataFile &fedataFile) {
        std::ifstream fedata(fedataPath, std::ios::in | std::ios::binary);

        bool const loadStatus{fedataFile._SerializeIn(fedata)};
        fedata.close();

        return loadStatus;
    }

    void FedataFile::Save(std::string const &fedataPath, FedataFile &fedataFile) {
        std::ofstream fedata(fedataPath, std::ios::out | std::ios::binary);
        fedataFile._SerializeOut(fedata);
    }

    bool FedataFile::_SerializeIn(std::ifstream &ifstream) {
        // Runtime FEData starts two bytes after the file header. Original
        // accessors 0x472920, 0x4729a0..0x472ec3 and 0x473030 use these fields.
        ifstream.seekg(SERIAL_OFFSET, std::ios::beg);
        onfs_check(safe_read(ifstream, serial));
        ifstream.seekg(VEHICLE_FLAGS_OFFSET, std::ios::beg);
        onfs_check(safe_read(ifstream, vehicleFlags));
        ifstream.seekg(VEHICLE_CLASS_OFFSET, std::ios::beg);
        onfs_check(safe_read(ifstream, vehicleClass));
        // 0x00473d20 copies the FEData payload after its two-byte header;
        // 0x00472fd0 reads runtime offset 0x3b9, hence file offset 0x3bb.
        ifstream.seekg(ENGINE_LOCATION_OFFSET, std::ios::beg);
        onfs_check(safe_read(ifstream, engineLocation));
        // TODO: Hugely incomplete. Old style parser shoehorned into new format, need all structs. No seekg. /AS
        // Go get the offset of car name
        uint32_t menuNameOffset = 0;
        ifstream.seekg(MENU_NAME_FILEPOS_OFFSET, std::ios::beg);
        onfs_check(safe_read(ifstream, menuNameOffset));
        ifstream.seekg(menuNameOffset, std::ios::beg);
        onfs_check(std::getline(ifstream, menuName, '\0'));
        menuName = Windows1252ToUtf8(menuName);

        // Jump to location of FILEPOS table for car colour names
        ifstream.seekg(COLOUR_TABLE_OFFSET, std::ios::beg);
        // Read that table in
        uint32_t colourNameOffset;
        onfs_check(safe_read(ifstream, colourNameOffset));

        std::string colourName;
        ifstream.seekg(colourNameOffset, std::ios::beg);
        while (std::getline(ifstream, colourName, '\0')) {
            primaryColourNames.push_back(Windows1252ToUtf8(colourName));
        }

        return true;
    }

    void FedataFile::_SerializeOut(std::ofstream &ofstream) {
        ASSERT(false, "Fedata output serialization is not currently implemented");
    }
}
