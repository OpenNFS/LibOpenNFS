#include "EaAudioHeader.h"
#include <limits>
#include <stdexcept>

namespace LibOpenNFS::Shared {
    std::int32_t EaAudioHeader::SignedProperty(std::uint8_t code, std::int32_t fallback) const {
        auto const field=encodedProperties.find(code);
        if (field==encodedProperties.end()) return fallback;
        auto const &bytes=field->second;
        if (bytes.size()>4) throw std::runtime_error("EA binary property is not a signed scalar");
        std::uint32_t value=0;
        for (auto const byte : bytes) value=(value<<8)|byte;
        if (!bytes.empty() && bytes.size()<4 && (bytes.front()&0x80))
            value|=std::numeric_limits<std::uint32_t>::max()<<(bytes.size()*8);
        return std::bit_cast<std::int32_t>(value);
    }
    std::vector<EaAudioHeader> ParseEaAudioHeaders(std::span<std::uint8_t const> bytes) {
        if (bytes.size()<4 || bytes[0]!='P' || bytes[1]!='T' || bytes[2] || bytes[3])
            throw std::runtime_error("Expected PC EA audio PT header");
        std::vector<EaAudioHeader> headers(1);
        bool terminated=false;
        for (std::size_t cursor=4; cursor<bytes.size();) {
            auto &result=headers.back();
            auto const code=bytes[cursor++];
            if (code==0xff) { terminated=true; break; }
            if (code==0xfe) { headers.emplace_back(); continue; }
            if (code==0xfd || code==0xfc) continue;
            if (cursor==bytes.size()) throw std::runtime_error("Truncated EA audio header value");
            std::uint32_t length=bytes[cursor++];
            if (length==0xff) {
                if (bytes.size()-cursor<4) throw std::runtime_error("Truncated EA extended field length");
                length=0;
                for (unsigned i=0; i<4; ++i) length=(length<<8)|bytes[cursor++];
            }
            if (length>bytes.size()-cursor) throw std::runtime_error("Truncated EA audio header field");
            result.propertyByteOffsets[code]=cursor;
            result.encodedProperties[code]=std::vector<std::uint8_t>(bytes.begin()+cursor,bytes.begin()+cursor+length);
            std::uint32_t value=0;
            if (length<=4) {
                for (unsigned i=0; i<length; ++i) value=(value<<8)|bytes[cursor+i];
                result.properties[code]=value;
                if (code<0x26) {
                    auto signedValue=value;
                    if (length && length<4 && (bytes[cursor]&0x80))
                        signedValue|=std::numeric_limits<std::uint32_t>::max()<<(length*8);
                    result.controlProperties.push_back({code,std::bit_cast<std::int32_t>(signedValue)});
                }
            } else if (code>=0x80 && code<=0x89) throw std::runtime_error("Oversized EA audio format field");
            cursor+=length;
            switch (code) {
            case 0x81: result.bitsPerSample=value; break;
            case 0x82:
                if (!value || value>2) throw std::runtime_error("Unsupported EA audio channel count");
                result.format.channels=static_cast<std::uint16_t>(value); break;
            case 0x83: result.codec=value; break;
            case 0x84: result.format.sampleRate=value; break;
            case 0x85: result.format.sampleFrames=value; break;
            case 0x86: result.loopStart=value; break;
            case 0x87:
                if (value==std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error("Invalid EA audio loop end");
                result.loopEnd=value+1; break; // Stored inclusive, exposed exclusive.
            case 0x88: result.dataOffset=value; break;
            }
        }
        if (!terminated) throw std::runtime_error("Unterminated EA audio header");
        for (auto &result : headers) {
            if (!result.format.sampleRate || !result.format.sampleFrames)
                throw std::runtime_error("Incomplete EA audio header");
            // Some shipped ambient banks store the frame count as the last
            // loop sample. Keep that raw property but bound the playable range.
            if (std::uint64_t(result.loopEnd)==std::uint64_t(result.format.sampleFrames)+1)
                result.loopEnd=result.format.sampleFrames;
            if (result.loopEnd && (result.loopEnd>result.format.sampleFrames || result.loopStart>=result.loopEnd))
                throw std::runtime_error("Invalid EA audio loop range");
        }
        return headers;
    }
    EaAudioHeader ParseEaAudioHeader(std::span<std::uint8_t const> bytes) {
        return ParseEaAudioHeaders(bytes).front();
    }
}
