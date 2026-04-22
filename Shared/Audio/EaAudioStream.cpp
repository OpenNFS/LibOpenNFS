#include "EaAudioStream.h"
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
        constexpr unsigned SamplesPerGroup=28;
        constexpr std::array<int,20> Predictor={0,240,460,392,0,0,-208,-220,0,1,3,4,7,8,10,11,0,-1,-3,-4};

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
            int current[2]={Signed16(bytes,4),Signed16(bytes,8)};
            int previous[2]={Signed16(bytes,6),Signed16(bytes,10)};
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
                        int nibble=(packed>>nibbleShift)&15;
                        if (nibble>=8) nibble-=16;
                        int const residual=nibble*(1<<(20-shift));
                        int const predicted=residual+current[channel]*Predictor[predictor]+previous[channel]*Predictor[predictor+4];
                        int const sample=std::clamp((predicted+128)>>8,-32768,32767);
                        previous[channel]=current[channel];
                        current[channel]=sample;
                        samples[(std::size_t(base)+frame)*2+channel]=static_cast<std::int16_t>(sample);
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
        std::uint32_t tag{};
        auto const header=ReadChunk(tag);
        if (tag!=HeaderTag || header.size()<4 || Little32(header,0)!=0x5450) throw std::runtime_error("Expected PC EA audio PT header");
        m_format={22050,1,0};
        unsigned compression=0;
        bool terminated=false;
        for (std::size_t cursor=4; cursor<header.size();) {
            unsigned const code=header[cursor++];
            if (code==0xff) { terminated=true; break; }
            if (code==0xfd || code==0xfe || code==0xfc) continue;
            if (cursor==header.size()) throw std::runtime_error("Truncated EA audio header value");
            unsigned const length=header[cursor++];
            if (length>header.size()-cursor) throw std::runtime_error("Truncated EA audio header field");
            std::uint32_t value=0;
            if (length<=4) for (unsigned i=0; i<length; ++i) value=(value<<8)|header[cursor+i];
            else if (code>=0x82 && code<=0x85) throw std::runtime_error("Oversized EA audio format field");
            cursor+=length;
            switch (code) {
            case 0x82: if (value!=2) throw std::runtime_error("Unsupported EA audio channel count"); m_format.channels=2; break;
            case 0x83: compression=value; break;
            case 0x84: m_format.sampleRate=value; break;
            case 0x85: m_format.sampleFrames=value; break;
            }
        }
        if (!terminated || compression!=7 || m_format.channels!=2 || !m_format.sampleRate || !m_format.sampleFrames)
            throw std::runtime_error("Unsupported or incomplete EA ADPCM stream");
        m_dataStart=static_cast<std::uint64_t>(m_file.tellg());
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
                Decode(bytes,samples);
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
