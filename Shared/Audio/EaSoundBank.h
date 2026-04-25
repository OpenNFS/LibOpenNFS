#pragma once
#include "EaAudioHeader.h"
#include <filesystem>

namespace LibOpenNFS::Shared {
    class EaSoundBank {
      public:
        explicit EaSoundBank(std::filesystem::path const &path);
        // Slots are original game IDs; an empty vector means an absent slot.
        // Each populated slot retains every variant in original header order.
        std::vector<std::vector<EaAudioHeader>> const &Sounds() const { return m_sounds; }
        std::vector<std::int16_t> Decode(std::size_t slot,std::size_t variant=0) const;
        // Copy a bank-defined control curve/envelope, resolving the original
        // field-relative pointer. Empty means the property is absent; defaults
        // belong to the playback controller. Invalid pointers throw.
        std::vector<std::uint8_t> ControlData(std::size_t slot,std::uint8_t property,std::size_t count,std::size_t variant=0) const;
      private:
        std::vector<std::uint8_t> m_bytes;
        std::vector<std::vector<EaAudioHeader>> m_sounds;
        std::vector<std::size_t> m_headerOffsets;
    };
}
