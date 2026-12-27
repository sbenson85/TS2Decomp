#pragma once
#include "gz/cIGZIStream.h"
#include "rz/cRZIStream.h"

#include <cstddef>
#include <cstdint>

// cIStreamStringBehaviourAdaptor (the game's table 0xe6c648, 24 slots; 0x14 bytes): a cRZIStream over another
// cIGZIStream, the input twin of cOStreamStringBehaviourAdaptor. The scene-graph factory's Read
// (nGZSceneGraph::cSceneGraphFactory::Read, 0xa4d750) wraps a record's cIGZIStream in one before it hands it to the
// binary reader's ReadRoot, so that every typed getter and, above all, GetGZStr are cRZIStream's (a packed length,
// then the characters; no byte swap) and not the inner stream's own. A database record's own GetGZStr
// (cGZPersistDBSerialRecord's GetFieldString) takes a 32-bit header and reads text when its low two bytes look
// printable, which misreads a resource name of 32 or more characters; through the adaptor the stream reads what the
// resource writer wrote.
//
// Its own slots: 0 (QueryInterface: the id 0xc56b8f08 goes to the inner stream, every other one to cRZIStream's), 3
// (Skip), 17 (the raw read) and 18 (GetError) hand the call to the inner stream's same slot with the same arguments,
// and 21 (the deleting destructor) releases the inner stream. Slots 17 and 18 (0xa4d650, 0xa4d640) are folded with
// cOStreamStringBehaviourAdaptor's slots 17 and 18 (shared_vf_*, not hooked); everything else is cRZIStream's. RVAs
// are 1.18.0.187.
class cIStreamStringBehaviourAdaptor : public cRZIStream {
public:
    static constexpr uint32_t kVTable = 0xe6c648;
    static constexpr uint32_t kInnerId = 0xc56b8f08; // QueryInterface hands this id to the inner stream

    // Inlined into the factory's Read: cRZIStream's (0x1b4d6d: no references, the machine's order, no owner), then
    // `inner` held with a reference (its slot 1).
    explicit cIStreamStringBehaviourAdaptor(cIGZIStream *inner);
    // In 0xa4d4b0: releases the inner stream (slot 2) when there is one, then cRZIStream's. The deleting destructor
    // frees 0x14.
    ~cIStreamStringBehaviourAdaptor() noexcept(false) override;

    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0, 0xa4d6d0
    uint32_t Skip(uint32_t count) override;                     // slot 3, 0xa4da80
    uint32_t GetVoid(void *data, uint32_t size) override;       // slot 17, 0xa4d650 (folded, not hooked)
    uint32_t GetError() override;                               // slot 18, 0xa4d640 (folded, not hooked)

    // The hook rows' entry points (__thiscall as __fastcall with the unused edx).
    static bool __fastcall QueryInterfaceEntry(cIStreamStringBehaviourAdaptor *self, void *, uint32_t riid,
                                               void **ppvObj);
    static uint32_t __fastcall SkipEntry(cIStreamStringBehaviourAdaptor *self, void *, uint32_t count);
    // 0xa4d4b0 (ret 4): the destructor, then (flags & 1) sized operator delete(this, 0x14). Returns this.
    static cIStreamStringBehaviourAdaptor *__fastcall DeletingDestructorEntry(cIStreamStringBehaviourAdaptor *self,
                                                                              void *, uint32_t flags);

private:
    cIGZIStream *mInner; // +0x10: read through; counted

    friend struct cIStreamStringBehaviourAdaptorLayoutCheck;
};

struct cIStreamStringBehaviourAdaptorLayoutCheck {
    static_assert(sizeof(cIStreamStringBehaviourAdaptor) == 0x14, "cIStreamStringBehaviourAdaptor is 0x14 bytes");
    static_assert(offsetof(cIStreamStringBehaviourAdaptor, mInner) == 0x10, "cIStreamStringBehaviourAdaptor: inner at +0x10");
};
