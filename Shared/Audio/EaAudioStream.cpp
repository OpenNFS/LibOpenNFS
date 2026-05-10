#include "EaAudioStream.h"
#include "EaAudioHeader.h"
#include "EaAdpcm.h"
// EA ADPCM predictor/packing description from OpenNFS MusicLoader, credited
// there to Valery V. Anisimovsky and Dmitry Kirnocenskij, with format research
// by Toni Wilen and Jesper Juul-Mortensen. This reader replaces its unbounded
// FILE parsing with owned, bounded chunks and interleaved streaming output.
#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    namespace {
        constexpr std::uint32_t HeaderTag=0x6c484353; // SCHl
        constexpr std::uint32_t CountTag=0x6c434353;  // SCCl
        constexpr std::uint32_t DataTag=0x6c444353;   // SCDl
        constexpr std::uint32_t EndTag=0x6c454353;    // SCEl
        constexpr unsigned SamplesPerGroup=EaAdpcmGroupFrames;

        std::uint32_t Little32(std::span<std::uint8_t const> bytes, std::size_t offset) {
            if (offset>bytes.size() || bytes.size()-offset<4) throw std::runtime_error("Truncated EA audio integer");
            return bytes[offset] | (std::uint32_t(bytes[offset+1])<<8) |
                   (std::uint32_t(bytes[offset+2])<<16) | (std::uint32_t(bytes[offset+3])<<24);
        }

        std::int16_t Signed16(std::span<std::uint8_t const> bytes, unsigned offset) {
            unsigned const value=bytes[offset] | (unsigned(bytes[offset+1])<<8);
            return static_cast<std::int16_t>(value<32768 ? int(value) : int(value)-65536);
        }

        void Decode(std::span<std::uint8_t const> bytes, std::vector<std::int16_t> &samples) {
            if (bytes.size()<12) throw std::runtime_error("Truncated EA ADPCM block");
            auto const frames=Little32(bytes,0);
            auto const groups=(std::uint64_t(frames)+SamplesPerGroup-1)/SamplesPerGroup;
            if (12+groups*2+frames>bytes.size()) throw std::runtime_error("Truncated EA ADPCM samples");
            EaAdpcmHistory histories[2]={{Signed16(bytes,4),Signed16(bytes,6)},
                                         {Signed16(bytes,8),Signed16(bytes,10)}};
            samples.resize(std::size_t(frames)*2);
            std::size_t cursor=12;
            for (std::uint32_t base=0; base<frames; base+=SamplesPerGroup) {
                unsigned const predictors=bytes[cursor++], shifts=bytes[cursor++];
                unsigned const count=std::min(SamplesPerGroup,frames-base);
                for (unsigned frame=0; frame<count; ++frame) {
                    unsigned const packed=bytes[cursor++];
                    for (unsigned channel=0; channel<2; ++channel) {
                        unsigned const nibbleShift=channel==0 ? 4 : 0;
                        unsigned const predictor=(predictors>>nibbleShift)&15;
                        unsigned const shift=(shifts>>nibbleShift)&15;
                        samples[(std::size_t(base)+frame)*2+channel]=
                            ExpandEaAdpcm((packed>>nibbleShift)&15,predictor,shift,histories[channel]);
                    }
                }
            }
        }
    }

    std::vector<std::uint8_t> EaAudioStream::ReadChunk(std::uint32_t &tag) {
        std::array<std::uint8_t,8> header{};
        if (!m_file.read(reinterpret_cast<char *>(header.data()),header.size())) throw std::runtime_error("Missing EA audio end chunk");
        tag=Little32(header,0);
        auto const size=Little32(header,4);
        auto const position=static_cast<std::uint64_t>(m_file.tellg());
        // Music chunks are small. Bound individual allocations independently of
        // total song length; a corrupt length must not allocate gigabytes.
        if (size<8 || size>16*1024*1024 || size-8>m_fileSize-position) throw std::runtime_error("Invalid EA audio chunk size");
        std::vector<std::uint8_t> bytes(size-8);
        if (!m_file.read(reinterpret_cast<char *>(bytes.data()),bytes.size())) throw std::runtime_error("Truncated EA audio chunk");
        return bytes;
    }

    EaAudioStream::EaAudioStream(std::filesystem::path const &path, std::uint64_t offset)
        : m_file(path,std::ios::binary), m_fileSize(std::filesystem::file_size(path)) {
        if (!m_file || offset>=m_fileSize) throw std::runtime_error("Cannot open EA audio stream");
        m_file.seekg(static_cast<std::streamoff>(offset));
        ReadHeader();
    }

    void EaAudioStream::ReadHeader() {
        std::uint32_t tag{};
        auto const header=ReadChunk(tag);
        if (tag!=HeaderTag) throw std::runtime_error("Expected EA audio stream header");
        auto const settings=ParseEaAudioHeader(header);
        m_format=settings.format;
        m_codec=settings.codec;
        m_bitsPerSample=settings.bitsPerSample;
        if ((m_codec!=7 && !(m_codec==0 && m_bitsPerSample==16)) || m_format.channels!=2)
            throw std::runtime_error("Unsupported EA ADPCM stream codec or channels");
        m_dataStart=static_cast<std::uint64_t>(m_file.tellg());
    }

    bool EaAudioStream::NextSection() {
        if (!m_finished) throw std::runtime_error("Music section has not finished");
        if (static_cast<std::uint64_t>(m_file.tellg())==m_fileSize) return false;
        ReadHeader();
        Rewind();
        return true;
    }

    void EaAudioStream::Rewind() {
        m_file.clear();
        m_file.seekg(static_cast<std::streamoff>(m_dataStart));
        m_framesRead=m_blocksRead=m_expectedBlocks=0;
        m_finished=false;
    }

    bool EaAudioStream::ReadBlock(std::vector<std::int16_t> &samples) {
        samples.clear();
        if (m_finished) return false;
        for (;;) {
            std::uint32_t tag{};
            auto const bytes=ReadChunk(tag);
            if (tag==CountTag) {
                if (m_blocksRead || m_expectedBlocks) throw std::runtime_error("Unexpected EA audio count chunk");
                m_expectedBlocks=Little32(bytes,0);
            } else if (tag==DataTag) {
                auto const frames=Little32(bytes,0);
                if (frames>m_format.sampleFrames-m_framesRead) throw std::runtime_error("EA audio exceeds declared sample count");
                if (m_codec==7) Decode(bytes,samples);
                else {
                    if (std::uint64_t(frames)*4+4!=bytes.size()) throw std::runtime_error("Invalid stereo PCM music block");
                    samples.resize(std::size_t(frames)*2);
                    for (std::size_t i=0;i<samples.size();++i) samples[i]=Signed16(bytes,4+i*2);
                }
                m_framesRead+=frames;
                ++m_blocksRead;
                return true;
            } else if (tag==EndTag) {
                if (m_framesRead!=m_format.sampleFrames || (m_expectedBlocks && m_expectedBlocks!=m_blocksRead))
                    throw std::runtime_error("EA audio count mismatch");
                m_finished=true;
                return false;
            } else throw std::runtime_error("Unsupported EA audio chunk");
        }
    }
}
