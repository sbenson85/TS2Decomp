#include "world/cSerializableMap.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

namespace nTSWorld {

template <class Key, class Less> bool cSerializableMap<Key, Less>::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != kSerializableIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZSerializable *>(this);
    AddRef();
    return true;
}

template <class Key, class Less> uint32_t cSerializableMap<Key, Less>::GetGZCLSID() { return kClassId; }

// GUID 0x81d0f0: always true; the stream's errors are not looked at. The count goes out signed, keys and values unsigned.
template <> bool cGuidMap::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    stream->SetUint32(mWord);
    stream->SetSint32(static_cast<int32_t>(mMap.size()));
    for (const auto &entry : mMap) {
        stream->SetUint32(entry.first);
        stream->SetUint32(entry.second);
    }
    return true;
}

// GUID 0x81bc20: class id and version checked (false otherwise), the word read straight into the object, then the count
// and its pairs; a key already in the map keeps its value. The stream's errors are not looked at.
template <> bool cGuidMap::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0; // locals start at 0 (uninitialised in the original): a silent stream fails the class id
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    int32_t version = 0;
    stream->GetSint32(&version);
    if (version != static_cast<int32_t>(kVersion)) return false;
    stream->GetUint32(&mWord);
    int32_t count = 0;
    stream->GetSint32(&count);
    // One key and one value for the whole loop, as in the original: a failed read leaves the previous pair's.
    uint32_t key = 0, value = 0;
    for (int32_t i = 0; i < count; ++i) {
        stream->GetUint32(&key);
        stream->GetUint32(&value);
        mMap.try_emplace(key, value); // the search first, the node only when the key is new
    }
    return true;
}

// ---- the string copy (lane VQ) ----

// String 0x81d190: as the GUID copy's Write, with each key and value written as a GZStr (the node's own string).
template <> bool cStringPairMap::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    stream->SetUint32(mWord);
    stream->SetSint32(static_cast<int32_t>(mMap.size()));
    for (auto &entry : mMap) {
        stream->SetGZStr(const_cast<cMapString *>(&entry.first));
        stream->SetGZStr(&entry.second);
    }
    return true;
}

// String 0x81bd90: as the GUID copy's Read, except that each entry gets two fresh empty strings, copied into a pair
// that std::map::insert (0x81a8a0 in the original) copies again into a node when the key is new (case-insensitively).
template <> bool cStringPairMap::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0; // locals start at 0 (uninitialised in the original): a silent stream fails the class id
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    int32_t version = 0;
    stream->GetSint32(&version);
    if (version != static_cast<int32_t>(kVersion)) return false;
    stream->GetUint32(&mWord);
    // ORIGINAL-BUG: 0x81bd90 reads the count into the stream argument's own stack slot, so a read that fails without
    // writing leaves the stream's address as the count. Not reproduced (a reused uninitialised slot): ours reads none.
    int32_t count = 0;
    stream->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        cMapString key, value;
        stream->GetGZStr(&key);
        stream->GetGZStr(&value);
        const Tree::value_type entry(key, value);
        mMap.insert(entry);
    }
    return true;
}

template class cSerializableMap<uint32_t, cGZGUIDLessThan>;
template class cSerializableMap<cMapString, cRZStringLessThanNoCase>;
} // namespace nTSWorld
