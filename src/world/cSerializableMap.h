#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>

#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

namespace nTSWorld {
// nTSWorld::cSerializableMap<Key, Value, Less, cProxyManager> (campaign world-lot WL-0b): a reference-counted map that
// writes and reads itself, 0x18 bytes: cRZUnknown +0, cIGZSerializable +8, std::map +0xc, +0x14 a word the record
// carries. cProxyManager::Init builds both copies.
// Record: u32 class id, u32 version 1, u32 the word, s32 count, then per entry key and value in key order. Read checks
// class id and version (false otherwise), stores the word, then inserts each pair whose key is not in the map yet: the
// map is not cleared, and an existing key keeps its value.
// Copies: GUID (u32 keys and values, unsigned order; game vtables 0xe051a8 / 0xe051cc) and string (cRZString keys and
// values, case-insensitive order; 0xe05168 / 0xe0518c).
template <class Key, class Less> class cSerializableMap : public cRZUnknown, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0xace46235;
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;

    using Tree = std::map<Key, Key, Less>;

    // 0x81bb90 (shared by both copies, and by the +8 face through 0x81bbcf): a null out fails; cIGZSerializable gives the
    // +8 face and AddRefs; anything else goes to cRZUnknown's QueryInterface 0x1b945c.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }
    virtual void SetWord(uint32_t word) { mWord = word; } // slot 6, shared 0x20daf0
    virtual uint32_t Word() { return mWord; }             // slot 7, shared 0x149d00

    bool Write(ifaces::cIGZOStream *stream) override; // GUID 0x81d0f0, string 0x81d190
    bool Read(ifaces::cIGZIStream *stream) override;  // GUID 0x81bc20, string 0x81bd90
    uint32_t GetGZCLSID() override;                   // 0x81adb0 (shared)

    Tree mMap;          // +0x0c
    uint32_t mWord = 0; // +0x14 (not initialised by 0x81adc0; Read stores it before any use)
};

// cProxyManager::cGZGUIDLessThan: GUIDs as unsigned numbers.
struct cGZGUIDLessThan {
    bool operator()(uint32_t a, uint32_t b) const { return a < b; }
};
using cGuidMap = cSerializableMap<uint32_t, cGZGUIDLessThan>;
inline constexpr uint32_t kGuidMapVTable = 0xe051a8, kGuidMapFaceVTable = 0xe051cc;
static_assert(sizeof(cGuidMap) == 0x18, "delete 0x18 in 0x81ac60");
// The game's tables reach these: the primary slots take the object, the face slots its cIGZSerializable subobject.
template <class Map> struct cSerializableMapAdapters {
    static Map *Of(cIGZSerializable *face) { return static_cast<Map *>(face); }
    static void *__fastcall Destroy(Map *self, void *, uint32_t flags)
    {
        self->Map::~Map();
        if (flags & 1) ::operator delete(self, sizeof(Map));
        return self;
    }
    static bool __fastcall QueryInterface(Map *self, void *, uint32_t riid, void **out) { return self->Map::QueryInterface(riid, out); }
    static bool __fastcall FaceQueryInterface(cIGZSerializable *face, void *, uint32_t riid, void **out) { return Of(face)->Map::QueryInterface(riid, out); }
    static bool __fastcall Write(cIGZSerializable *face, void *, ifaces::cIGZOStream *stream) { return Of(face)->Map::Write(stream); }
    static bool __fastcall Read(cIGZSerializable *face, void *, ifaces::cIGZIStream *stream) { return Of(face)->Map::Read(stream); }
    static uint32_t __fastcall GetGZCLSID(cIGZSerializable *face, void *) { return Of(face)->Map::GetGZCLSID(); }
};
static_assert(offsetof(cGuidMap, mMap) == 0x0c && offsetof(cGuidMap, mWord) == 0x14, "the game's layout");
template <> bool cGuidMap::Write(ifaces::cIGZOStream *stream);
template <> bool cGuidMap::Read(ifaces::cIGZIStream *stream);

// The string copy's keys and values (node +0x10 / +0x30) and its Read's locals: cRZString by value.
using cMapString = cRZString;

// cProxyManager::cRZStringLessThanNoCase: _stricmp of the two strings' text (each through its own slot 5) below 0.
struct cRZStringLessThanNoCase {
    bool operator()(const cMapString &a, const cMapString &b) const { return _stricmp(a.ToChar(), b.ToChar()) < 0; }
};
using cStringPairMap = cSerializableMap<cMapString, cRZStringLessThanNoCase>;
inline constexpr uint32_t kStringPairMapVTable = 0xe05168, kStringPairMapFaceVTable = 0xe0518c;
static_assert(sizeof(cStringPairMap) == 0x18, "delete 0x18 in 0x81aca0");
static_assert(offsetof(cStringPairMap, mMap) == 0x0c && offsetof(cStringPairMap, mWord) == 0x14, "the game's layout");
static_assert(sizeof(std::_Tree_node<cStringPairMap::Tree::value_type, void *>) == 0x50, "the node size the string copy's insert allocates");
template <> bool cStringPairMap::Write(ifaces::cIGZOStream *stream);
template <> bool cStringPairMap::Read(ifaces::cIGZIStream *stream);
} // namespace nTSWorld
