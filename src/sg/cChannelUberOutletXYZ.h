#pragma once

#include "sg/cChannelUberOutlet.h"

namespace nGZSceneDBAnim {

// cIChannelUberOutletXYZ (iid 0x4bb92fef): the translation outlet's own face, one slot on the outlet face (a virtual
// base, with its own vbptr).
class cIChannelUberOutletXYZ : public virtual cIChannelUberOutlet {
public:
    virtual bool SampleTranslation(uint32_t time, float *out) = 0; // 0: out the blended position
};

// nGZSceneDBAnim::cChannelUberOutletXYZ (real C++ inheritance since lane 261122s): blends the channel records'
// translation words into one position (weighted mean, the additive records added on top) and hands it to the target
// transform node. The RTTI's bases: virtual cIChannelUberOutletXYZ, then cChannelUberOutlet. Objects come from the
// class's own pool (0x9ed0e0 / 0x9ed160: the free list at 0x1064610).
//
// Layout (0x114 bytes; the compiler's, checked below and by the slots test):
//   +0x00..+0xdf the base's part (its primary vtable the image's 0xe63f28, one slot: the deleting destructor 0x9ed180;
//         the vbptr the image's vbtable 0xe64050; the referent face the image's 0xe63f30)
//   +0xe0..+0xeb the position below
//   +0xec vtordisp, +0xf0 cIGZUnknown (the image's 0xe63f50)
//   +0xf4 vtordisp, +0xf8 the cIChannelUberOutlet face (0xe63f60), +0xfc its vbptr (0xe64064)
//   +0x100 vtordisp, +0x104 the cIChannelUberOutletXYZ face (0xe63fdc), +0x108 its vbptr (0xe6406c)
//   +0x10c vtordisp, +0x110 cIExtension (0xe63fe4)
#pragma warning(push)
#pragma warning(disable : 4250)
class cChannelUberOutletXYZ : public virtual cIChannelUberOutletXYZ, public cChannelUberOutlet {
public:
    static constexpr uint32_t kIid = 0x4bb92fef;
    static constexpr uint32_t kClassId = 0x4bb92ff3;
    static constexpr size_t kSize = 0x114;
    static constexpr uint32_t kPoolHead = 0x1064610;
    static constexpr int32_t kOutletFaceOffset = 0xf8, kXyzFaceOffset = 0x104, kExtensionFaceOffset = 0x110;

    // 0x9ecf10 (ret 4: the most-derived flag): the base's part, the class's vtables, then the position zeroed.
    cChannelUberOutletXYZ();
    // 0x9ed050: the class's vtables back, then the base's destructor (no members of its own to release).
    ~cChannelUberOutletXYZ() override;

    // The class's pool (the deleting destructor 0x9ed180 frees through it; Create 0x9ed4e0 allocates from it).
    static void *__cdecl PoolAllocate(uint32_t bytes); // 0x9ed0e0
    static void __cdecl PoolFree(void *block);         // 0x9ed160
    static void *operator new(size_t bytes) { return PoolAllocate(uint32_t(bytes)); }
    static void operator delete(void *block) { PoolFree(block); }
    static cIGZUnknown *__cdecl Create(); // 0x9ed4e0: a new object's cIGZUnknown (uncounted)
    static uint32_t __cdecl ClassId();    // 0x9ed560

    // ---- cIGZUnknown, the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x9ed630: kIid the translation face, else the base's
    cPersistTypeInfo GetTypeInfo() override;                // 0x9ed780: {"cChannelUberOutletXYZ", kClassId, 1}

    // ---- cIExtension (this = object + 0x110) ----
    nGZSceneGraph::cIExtension *Clone() override; // 15, folded return-zero
    bool IsKindOf(uint32_t iid) override;         // 23, 0x9ed750
    const char *GetTypeName() override;           // 25, 0x9ed4c0

    // ---- cIChannelUberOutlet (this = object + 0xf8) ----
    void Apply(uint32_t time) override; // 2, 0x9ed200

    // ---- cIChannelUberOutletXYZ (this = object + 0x104) ----
    bool SampleTranslation(uint32_t time, float *out) override; // 0, 0x9ed2d0

    float position[3]; // +0xe0, the last blend
};
#pragma warning(pop)

static_assert(sizeof(cChannelUberOutletXYZ) == cChannelUberOutletXYZ::kSize);
static_assert(offsetof(cChannelUberOutletXYZ, position) == 0xe0);

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): each the class's member called qualified, `this` from
// the static place of the face the image's body takes (+0xc the referent face, +0xf8 the outlet face, +0x104 the
// translation face, +0x110 cIExtension).
struct cChannelUberOutletXYZAdapters {
    using Self = cChannelUberOutletXYZ;
    static void __fastcall Destruct(Self *self, void *);                                            // 0x9ed050
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                 // 0x9ed180
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);        // 0x9ed630
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *referent, void *, cPersistTypeInfo *out); // 0x9ed780
    static bool __fastcall IsKindOf(void *extension, void *, uint32_t iid);                         // 0x9ed750
    static const char *__fastcall GetTypeName(void *extension, void *);                             // 0x9ed4c0
    static void __fastcall Apply(void *outlet, void *, uint32_t time);                              // 0x9ed200
    static bool __fastcall SampleTranslation(void *face, void *, uint32_t time, float *out);        // 0x9ed2d0
};

using cChannelUberOutletXYZPool = cOutletPool<0x114, 0x8a00>;

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4).
extern "C" const uint8_t AN_cChannelUberOutletXYZ_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberOutletXYZPool, 1064604);
