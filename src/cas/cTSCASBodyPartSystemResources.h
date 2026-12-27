#pragma once
// How the body part system's sources look things up: the skin catalog and the resources its entries name, by key.
#include "cas/cTSSkinCatalog.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>

namespace nTSCASCore::parts {

inline cITSSkinCatalog *SkinCatalog()
{
    return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

inline cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// 0xce0220 is the original's `!=` on resource keys.
inline bool IsSameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}
inline bool IsZero(const cGZPersistResourceKey &key) { return IsSameKey(key, cGZPersistResourceKey{}); }

// The GUID a text spells: the names of archetypes, modifiers and overlays are their families'.
inline cGZPersistResourceKey GuidOf(const char *text)
{
    cGZPersistResourceKey guid;
    hexparse::ParseGuidText(&guid, text);
    return guid;
}

// The resource with this key as its interface T, or null.
template <class T> cRZAutoRefCount<T> LoadResource(cITSPersistSystem *persist, const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<T> resource;
    persist->GetResource(&key.type, T::kIid, resource.AsPPVoid(), 0, 0);
    return resource;
}

} // namespace nTSCASCore::parts
