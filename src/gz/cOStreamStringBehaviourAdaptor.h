#pragma once
#include "gz/cIGZOStream.h"
#include "rz/cRZOStream.h"

#include <cstddef>
#include <cstdint>

// cOStreamStringBehaviourAdaptor (the game's table 0xe6c5e4, 24 slots; 0x14 bytes): a cRZOStream over another
// cIGZOStream, the output twin of cIStreamStringBehaviourAdaptor. The scene-graph factory's Write (nGZSceneGraph::
// cSceneGraphFactory::Write, 0xa4da90) wraps a record's cIGZOStream in one before it hands it to the binary writer's
// WriteRoot, so that the typed setters and SetGZStr are cRZOStream's (a packed length, then the characters) and not the
// record's own.
//
// Its own slots: 3 (Flush, 0xa4d5f0), 17 (the raw write, folded 0xa4d650) and 18 (GetError, folded 0xa4d640) hand the
// call to the inner stream's same slot and return its whole eax; 21 (0xa4d510) is the deleting destructor. Everything
// else is cRZOStream's. The constructor is inlined into the factory's Write. RVAs are 1.18.0.187.
class cOStreamStringBehaviourAdaptor : public cRZOStream {
public:
    static constexpr uint32_t kVTable = 0xe6c5e4;

    // Inlined into the factory's Write: cRZOStream's (0x1b4f60: count 0, native order, no owner), then `inner` held
    // with a reference (its slot 1) when there is one.
    explicit cOStreamStringBehaviourAdaptor(cIGZOStream *inner);
    // In 0xa4d510: releases the inner stream (slot 2) when there is one, then cRZOStream's. The deleting destructor
    // frees 0x14.
    ~cOStreamStringBehaviourAdaptor() noexcept(false) override;

    uint32_t Flush() override;                                  // slot 3, 0xa4d5f0
    uint32_t SetVoid(const void *data, uint32_t size) override; // slot 17, 0xa4d650 (folded, not hooked)
    uint32_t GetError() override;                               // slot 18, 0xa4d640 (folded, not hooked)

    // The hook rows' entry points (__thiscall as __fastcall with the unused edx).
    static uint32_t __fastcall FlushEntry(cOStreamStringBehaviourAdaptor *self, void *);
    // 0xa4d510 (ret 4): the destructor, then (flags & 1) sized operator delete(this, 0x14). Returns this.
    static cOStreamStringBehaviourAdaptor *__fastcall DeletingDestructorEntry(cOStreamStringBehaviourAdaptor *self,
                                                                              void *, uint32_t flags);

private:
    cIGZOStream *mInner; // +0x10: written through; counted

    friend struct cOStreamStringBehaviourAdaptorLayoutCheck;
};

struct cOStreamStringBehaviourAdaptorLayoutCheck {
    static_assert(sizeof(cOStreamStringBehaviourAdaptor) == 0x14, "cOStreamStringBehaviourAdaptor is 0x14 bytes");
    static_assert(offsetof(cOStreamStringBehaviourAdaptor, mInner) == 0x10, "cOStreamStringBehaviourAdaptor: inner at +0x10");
};
