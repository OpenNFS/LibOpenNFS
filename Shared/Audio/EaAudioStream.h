#pragma once
#include "AudioFormat.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace LibOpenNFS::Shared {
    // One independently seekable SCHl stream, either an ASF file or a section
    // in an interactive MUS file. Output is interleaved signed 16-bit PCM.
    // Owns its file; no playback device or race/music policy belongs here.
    class EaAudioStream {
      public:
        explicit EaAudioStream(std::filesystem::path const &path, std::uint64_t offset=0);
        AudioFormat const &Format() const { return m_format; }
        bool ReadBlock(std::vector<std::int16_t> &samples);
        void Rewind();
        // Advance through independently encoded sections in a linear MUS song.
        bool NextSection();
      private:
        std::ifstream m_file;
        AudioFormat m_format;
        std::uint64_t m_fileSize{}, m_dataStart{};
        std::uint32_t m_framesRead{}, m_blocksRead{}, m_expectedBlocks{};
        bool m_finished{};
        std::uint32_t m_codec{}, m_bitsPerSample{};
        void ReadHeader();
        std::vector<std::uint8_t> ReadChunk(std::uint32_t &tag);
    };
}
