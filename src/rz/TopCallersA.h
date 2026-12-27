#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// Reimplementations for the TopCallersA group (RVAs are 1.18.0.187).

namespace nTSWorld {

// Reference-counted world message data: the base of the world database's message classes (world/WorldMessageData.h).
// The game builds them inline where it posts the messages, with its own vtables (the base's is 0xdd36c4).
class cWorldDBMessageData : public cIGZUnknown {
public:
    // cIGZUnknown only; the original's body is 0x178b20, folded across many classes, so it is not hooked. The base
    // table 0xdd36c4 is stored only by Release (0x5449e0) and by an unreferenced 7-byte constructor (0x6bcd03), and
    // every message class (world/WorldMessageData.h) overrides slot 0, so no live object reaches it.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override; // slot 2, 0x5449e0: returns the new count, or 0 when it deleted the object

    uint32_t mRefCount = 0; // +4

protected:
    static constexpr uint32_t kIGZUnknownIid = 1;

    // The message classes' shared QueryInterface body for their own interface id `classIid`. Inlined into each
    // class's override so each compiles to the original's own copy.
    __forceinline bool QueryInterfaceAs(uint32_t classIid, uint32_t riid, void **ppv)
    {
        if (riid == classIid) {
            *ppv = this;
            AddRef();
            return true;
        }
        if (ppv == nullptr) return false;
        switch (riid) {
        case kIGZUnknownIid:
            *ppv = this;
            AddRef();
            return true;
        }
        return false;
    }
};

} // namespace nTSWorld

// Finds the window's child for `id` (slot 39); if there is one, sets its flag 2 to `enabled` when
// that flag differs (compared as a byte). Returns 1 when a child was found, else 0 (al).
// TS2-Extender also hooks this address (db/community-hooks.jsonl); ours is installed (src/hook/tables/TopCallersA.cpp).
uint8_t __cdecl SetWindowEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled); // 0x93526f

// cGZPersistResource::Release (0x9b6260) moved to the class's own group in the standalone shape (lane EL):
// src/gz/cGZPersistResource.h.
// 0xa70130, the unsigned 16-bit cRZMemPtrIterator's clone, is nGZSceneGraph::cGeometryMemPtrIterator<uint16_t>::Clone
// (sg/cGeometryIterators.h).

static_assert(sizeof(nTSWorld::cWorldDBMessageData) == 8, "layout");
