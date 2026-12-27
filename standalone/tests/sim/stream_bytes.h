#pragma once
// A saved object as the bytes of its record, and back.
#include "game/vtable.h"
#include "gz/cIGZSerializable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZSerializableStream.h"
#include "rz/cRZVariant.h"

#include <cstdint>
#include <initializer_list>
#include <vector>

namespace golden {

using Bytes = std::vector<uint8_t>;

inline Bytes Saved(cIGZSerializable &object)
{
    cRZSerializableStream stream(1);
    object.Write(As<ifaces::cIGZOStream>(stream.GetOStream()));
    return {stream.GetData(), stream.GetData() + stream.GetDataSize()};
}

// Reads the object from its record; answers whether it did and used every byte. The game gives some streams the version
// of the save they come from.
inline bool Load(cIGZSerializable &object, const Bytes &bytes, uint32_t saveVersion = 0)
{
    cRZSerializableStream stream(1);
    stream.GetOStream()->SetVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
    if (saveVersion != 0) stream.GetIStream()->SetOwner(new cRZVariant(saveVersion));
    return object.Read(As<ifaces::cIGZIStream>(stream.GetIStream())) && stream.Remaining() == 0;
}

// The little-endian bytes of 32-bit numbers, to write records of old formats.
inline Bytes Words(std::initializer_list<uint32_t> words)
{
    Bytes bytes;
    for (const uint32_t word : words)
        for (int shift = 0; shift < 32; shift += 8) bytes.push_back(static_cast<uint8_t>(word >> shift));
    return bytes;
}

} // namespace golden
