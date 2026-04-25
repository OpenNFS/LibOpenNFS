#include "EaSoundBank.h"
#include "EaAdpcm.h"
#include "MicroTalk.h"
#include <fstream>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    namespace {
        std::uint32_t Little(std::span<std::uint8_t const> bytes,std::size_t position,unsigned count) {
            if (position>bytes.size() || count>bytes.size()-position) throw std::runtime_error("Truncated EA sound bank");
            std::uint32_t value=0;
            for (unsigned i=0; i<count; ++i) value|=std::uint32_t(bytes[position+i])<<(i*8);
            return value;
        }
    }

    EaSoundBank::EaSoundBank(std::filesystem::path const &path) {
        auto const size=std::filesystem::file_size(path);
        if (size<12 || size>128*1024*1024) throw std::runtime_error("Invalid EA sound bank size");
        m_bytes.resize(static_cast<std::size_t>(size));
        std::ifstream file(path,std::ios::binary);
        if (!file.read(reinterpret_cast<char *>(m_bytes.data()),m_bytes.size())) throw std::runtime_error("Cannot read EA sound bank");
        if (Little(m_bytes,0,4)!=0x6c4b4e42) throw std::runtime_error("Expected little-endian EA sound bank");
        unsigned const version=m_bytes[4];
        std::size_t const table=version==2 ? 12 : 20;
        if (version!=2 && version!=4 && version!=5) throw std::runtime_error("Unsupported EA sound bank version");
        auto const count=Little(m_bytes,6,2);
        auto const tableEnd=table+count*4;
        if (tableEnd>m_bytes.size()) throw std::runtime_error("Truncated EA sound bank table");
        m_sounds.resize(count);
        m_headerOffsets.resize(count);
        for (std::size_t slot=0; slot<count; ++slot) {
            auto const entry=table+slot*4;
            auto const relative=Little(m_bytes,entry,4);
            if (!relative) continue;
            std::uint64_t const header=entry+std::uint64_t(relative);
            if (header<tableEnd || header>=m_bytes.size()) throw std::runtime_error("Invalid EA sound bank header offset");
            auto variants=ParseEaAudioHeaders(std::span(m_bytes).subspan(static_cast<std::size_t>(header)));
            for (auto const &sound : variants) if (sound.dataOffset>=m_bytes.size()) throw std::runtime_error("Invalid EA sound bank sample offset");
            m_sounds[slot]=std::move(variants);
            m_headerOffsets[slot]=static_cast<std::size_t>(header);
        }
    }

    std::vector<std::uint8_t> EaSoundBank::ControlData(std::size_t slot,std::uint8_t property,std::size_t count,std::size_t variant) const {
        // Original 00563d2c relocates these fields, not arbitrary numeric properties.
        switch (property) {
        case 0x12: case 0x15: case 0x17: case 0x19: case 0x1d: case 0x20: break;
        default: throw std::runtime_error("EA property is not a control-data pointer");
        }
        if (slot>=m_sounds.size() || variant>=m_sounds[slot].size()) throw std::runtime_error("Empty EA sound bank slot");
        auto const &sound=m_sounds[slot][variant];
        auto const field=sound.propertyByteOffsets.find(property);
        if (field==sound.propertyByteOffsets.end()) return {};
        auto const relative=sound.SignedProperty(property);
        if (property==0x19 && relative==0) return {}; // Explicit null envelope.
        std::int64_t const start=std::int64_t(m_headerOffsets[slot])+std::int64_t(field->second)+relative;
        if (start<0 || std::uint64_t(start)>m_bytes.size() || count>m_bytes.size()-std::size_t(start))
            throw std::runtime_error("EA control data outside sound bank");
        auto const begin=m_bytes.begin()+static_cast<std::size_t>(start);
        return {begin,begin+count};
    }

    std::vector<std::int16_t> EaSoundBank::Decode(std::size_t slot,std::size_t variant) const {
        if (slot>=m_sounds.size() || variant>=m_sounds[slot].size()) throw std::runtime_error("Empty EA sound bank slot");
        auto const &sound=m_sounds[slot][variant];
        if (sound.codec==9) {
            if (sound.format.channels!=1) throw std::runtime_error("Unsupported stereo MicroTalk bank sample");
            std::size_t end=m_bytes.size();
            for (auto const &sounds : m_sounds) for (auto const &candidate : sounds)
                if (candidate.dataOffset>sound.dataOffset) end=std::min(end,std::size_t(candidate.dataOffset));
            constexpr std::uint32_t MicroTalkLoopByteOffsetProperty=0x1a;
            auto const loopOffset=sound.properties.find(MicroTalkLoopByteOffsetProperty);
            return DecodeMicroTalk(std::span(m_bytes).subspan(sound.dataOffset,end-sound.dataOffset),
                sound.format.sampleFrames,sound.loopStart,loopOffset==sound.properties.end() ? 0 : loopOffset->second);
        }
        if (sound.codec==7) {
            unsigned const channels=sound.format.channels;
            auto const frames=sound.format.sampleFrames;
            std::uint64_t const groups=(std::uint64_t(frames)+EaAdpcmGroupFrames-1)/EaAdpcmGroupFrames;
            unsigned const groupBytes=15*channels;
            if (groups*groupBytes>m_bytes.size()-sound.dataOffset) throw std::runtime_error("Truncated EA bank ADPCM samples");
            std::vector<std::int16_t> result(std::size_t(frames)*channels);
            EaAdpcmHistory histories[2]{};
            for (std::uint32_t frame=0; frame<frames; ++frame) {
                auto const group=sound.dataOffset+std::size_t(frame/EaAdpcmGroupFrames)*groupBytes;
                unsigned const within=frame%EaAdpcmGroupFrames;
                for (unsigned channel=0; channel<channels; ++channel) {
                    unsigned predictor,shift,nibble;
                    if (channels==1) {
                        predictor=m_bytes[group]>>4;
                        shift=m_bytes[group]&15;
                        nibble=(m_bytes[group+1+within/2]>>(within%2 ? 0 : 4))&15;
                    } else {
                        unsigned const nibbleShift=channel==0 ? 4 : 0;
                        predictor=(m_bytes[group]>>nibbleShift)&15;
                        shift=(m_bytes[group+1]>>nibbleShift)&15;
                        nibble=(m_bytes[group+2+within]>>nibbleShift)&15;
                    }
                    result[std::size_t(frame)*channels+channel]=ExpandEaAdpcm(nibble,predictor,shift,histories[channel]);
                }
            }
            return result;
        }
        if (sound.codec!=0 || (sound.bitsPerSample!=8 && sound.bitsPerSample!=16))
            throw std::runtime_error("Unsupported EA bank sample codec: "+std::to_string(sound.codec));
        std::uint64_t const samples=std::uint64_t(sound.format.sampleFrames)*sound.format.channels;
        unsigned const bytesPerSample=sound.bitsPerSample/8;
        if (samples*bytesPerSample>m_bytes.size()-sound.dataOffset) throw std::runtime_error("Truncated EA bank PCM samples");
        std::vector<std::int16_t> result(static_cast<std::size_t>(samples));
        for (std::size_t i=0; i<result.size(); ++i) {
            auto const value=Little(m_bytes,sound.dataOffset+i*bytesPerSample,bytesPerSample);
            int const signedValue=bytesPerSample==1 ? (value<128 ? int(value) : int(value)-256)*256
                                                   : (value<32768 ? int(value) : int(value)-65536);
            result[i]=static_cast<std::int16_t>(signedValue);
        }
        return result;
    }
}
