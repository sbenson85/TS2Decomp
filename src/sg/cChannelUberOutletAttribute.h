#pragma once

#include "game/owned.h"
#include "sg/cChannelUberOutlet.h"

#include <string>
#include <vector>

TS2_OWNED_STATIC(uint32_t, 10648f4); // cChannelUberOutletAttribute pool stride (352 = 0x160)
TS2_OWNED_STATIC(uint32_t, 10648f8); // cChannelUberOutletAttribute pool block bytes (45056 = 128 * 352)
TS2_OWNED_STATIC(void *, 10648fc);   // cChannelUberOutletAttribute pool block list head
TS2_OWNED_STATIC(void *, 1064900);   // cChannelUberOutletAttribute pool free-list head

namespace nGZSceneGraph {
class cICompositionTreeNode;
} // namespace nGZSceneGraph

namespace nGZSceneDBAnim {

// cIChannelUberOutletAttribute (iid 0x6ce2f848): the attribute outlet's own face, 8 slots on the outlet face (a virtual
// base, with its own vbptr).
class cIChannelUberOutletAttribute : public virtual cIChannelUberOutlet {
public:
    virtual void SetNames(const char *attributeName, const char *scopeName) = 0; // 0
    virtual void SetAttributeId(uint32_t attributeId) = 0;                        // 1
    virtual void SetComponentCount(uint32_t componentCount) = 0;                  // 2
    virtual bool SampleAttribute(uint32_t time, float *out) = 0;                  // 3: out[0 .. componentCount)
    virtual const char *GetAttributeName() = 0;                                   // 4
    virtual const char *GetScopeName() = 0;                                       // 5
    virtual uint32_t AttributeId() = 0;                                           // 6
    virtual uint32_t ComponentCount() = 0;                                        // 7
};

// nGZSceneDBAnim::cChannelUberOutletAttribute (real C++ inheritance since lane 261122s): blends the channel records'
// attribute words (up to four floats) and hands them to the attributes its receiver lists under the outlet's attribute
// name (and scope name, "*" matching any). The RTTI's bases: virtual cIChannelUberOutletAttribute, then
// cChannelUberOutlet. Objects come from the class's own pool (0x9edbf0 / 0x9edc70: the free list at 0x1064900).
//
// Layout (0x160 bytes; the compiler's, checked below and by the slots test):
//   +0x00..+0xdf the base's part (its primary vtable the image's 0xe64168, one slot: the deleting destructor 0x9edc90;
//         the vbptr the image's vbtable 0xe642ac; the referent face the image's 0xe64170)
//   +0xe0..+0x137 the fields below
//   +0x138 vtordisp, +0x13c cIGZUnknown (the image's 0xe64190)
//   +0x140 vtordisp, +0x144 the cIChannelUberOutlet face (0xe641a0), +0x148 its vbptr (0xe642c0)
//   +0x14c vtordisp, +0x150 the cIChannelUberOutletAttribute face (0xe6421c), +0x154 its vbptr (0xe642c8)
//   +0x158 vtordisp, +0x15c cIExtension (0xe64240)
#pragma warning(push)
#pragma warning(disable : 4250)
class cChannelUberOutletAttribute : public virtual cIChannelUberOutletAttribute, public cChannelUberOutlet {
public:
    static constexpr uint32_t kIid = 0x6ce2f848;
    static constexpr uint32_t kClassId = 0x6ce2f84c;
    static constexpr size_t kSize = 0x160;
    static constexpr uint32_t kPoolHead = 0x1064900;
    static constexpr int32_t kOutletFaceOffset = 0x144, kAttributeFaceOffset = 0x150, kExtensionFaceOffset = 0x15c;

    // 0x9ed870 (ret 4: the most-derived flag): the base's part, the class's vtables, then the fields: no id, empty names,
    // no components, receiver or targets, the value zeroed.
    cChannelUberOutletAttribute();
    // 0x9eda40: the targets cleared and the receiver dropped, the members destroyed, then the base's destructor.
    ~cChannelUberOutletAttribute() override;

    // The class's pool (the deleting destructor 0x9edc90 frees through it; Create 0x9ee700 allocates from it).
    static void *__cdecl PoolAllocate(uint32_t bytes); // 0x9edbf0
    static void __cdecl PoolFree(void *block);         // 0x9edc70
    static void *operator new(size_t bytes) { return PoolAllocate(uint32_t(bytes)); }
    static void operator delete(void *block) { PoolFree(block); }
    static cIGZUnknown *__cdecl Create(); // 0x9ee700: a new object's cIGZUnknown (uncounted)
    static uint32_t __cdecl ClassId();    // 0x9ee780

    // ---- cIGZUnknown, the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x9ee8b0: kIid the attribute face, else the base's
    cPersistTypeInfo GetTypeInfo() override;                // 0x9eec10: {"cChannelUberOutletAttribute", kClassId, 1}

    // ---- cIExtension (this = object + 0x15c) ----
    void OnEvent(uint32_t type, uint32_t argument, void *data, cIGZUnknown *extra) override; // 3, 0x9ee7b0
    nGZSceneGraph::cIExtension *Clone() override;                                        // 15, folded return-zero
    // 21, 0x9ee9a0 (behind the vtordisp thunk 0x9ee996): the old owner's attribute-change subscription dropped, the
    // base's SetOwner (0xa27be0), the new owner subscribed, then Bind.
    nGZSceneGraph::cIObjectGraphNode *SetOwner(nGZSceneGraph::cIObjectGraphNode *owner) override;
    bool IsKindOf(uint32_t iid) override;                                                // 23, 0x9eebe0
    const char *GetTypeName() override;                                                  // 25, 0x9ee4e0

    // ---- cIChannelUberOutlet (this = object + 0x144) ----
    void Apply(uint32_t time) override; // 2, 0x9edd00

    // ---- cIChannelUberOutletAttribute (this = object + 0x150) ----
    void SetNames(const char *attributeName, const char *scopeName) override; // 0, 0x9eeb60
    void SetAttributeId(uint32_t attributeId) override;                        // 1 (folded 0x9ee960)
    void SetComponentCount(uint32_t componentCount) override;                  // 2 (folded 0x9eeba0)
    bool SampleAttribute(uint32_t time, float *out) override;                  // 3, 0x9edf90
    const char *GetAttributeName() override;                                   // 4, 0x9ee830
    const char *GetScopeName() override;                                       // 5, 0x9ee790
    uint32_t AttributeId() override;                                           // 6 (folded 0x9edf30)
    uint32_t ComponentCount() override;                                        // 7 (folded 0x9d3f10)

    // 0x9ee500: the receiver (the owner's cICompositionTreeNode face) and the indices of its entries that match the
    // names (OnEvent on an attribute change and SetOwner bind again).
    void Bind();

    uint32_t attributeId;             // +0xe0
    std::string attributeName;        // +0xe4, matched against a receiver entry's second name
    std::string scopeName;            // +0xfc, "*" or matched against the entry's first name
    uint32_t componentCount;          // +0x114, 1..4 floats
    float value[4];                   // +0x118, the last blend
    nGZSceneGraph::cICompositionTreeNode *receiver; // +0x128, the owner's 0x4512dd13 interface (Bind 0x9ee500)
    std::vector<uint32_t> targets;    // +0x12c, the receiver's matching entry indices
};
#pragma warning(pop)

static_assert(sizeof(cChannelUberOutletAttribute) == cChannelUberOutletAttribute::kSize);
static_assert(offsetof(cChannelUberOutletAttribute, attributeId) == 0xe0);
static_assert(offsetof(cChannelUberOutletAttribute, attributeName) == 0xe4);
static_assert(offsetof(cChannelUberOutletAttribute, scopeName) == 0xfc);
static_assert(offsetof(cChannelUberOutletAttribute, componentCount) == 0x114);
static_assert(offsetof(cChannelUberOutletAttribute, value) == 0x118);
static_assert(offsetof(cChannelUberOutletAttribute, receiver) == 0x128);
static_assert(offsetof(cChannelUberOutletAttribute, targets) == 0x12c);
// SetOwner's forward (0x9ee9a0) hands 0xa27be0 face - 0x64 as the base's extension face, and finds the vbptr at face - 0x158
// (the vbtable's entries themselves are checked against the image's 0xe642ac by the slots test).
static_assert(cChannelUberOutletAttribute::kExtensionFaceOffset - cChannelUberOutlet::kExtensionFaceOffset == 0x64);
static_assert(cChannelUberOutletAttribute::kExtensionFaceOffset - 4 == 0x158);

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): each the class's member called qualified, `this` from
// the static place of the face the image's body takes (+0xc the referent face, +0x144 the outlet face, +0x150 the
// attribute face, +0x15c cIExtension).
struct cChannelUberOutletAttributeAdapters {
    using Self = cChannelUberOutletAttribute;
    static void __fastcall Destruct(Self *self, void *);                                             // 0x9eda40
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                  // 0x9edc90
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);         // 0x9ee8b0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *referent, void *, cPersistTypeInfo *out);  // 0x9eec10
    static void __fastcall OnEvent(void *extension, void *, uint32_t type, uint32_t argument, void *data,
                                   cIGZUnknown *extra);                                                  // 0x9ee7b0
    static bool __fastcall IsKindOf(void *extension, void *, uint32_t iid);                          // 0x9eebe0
    static const char *__fastcall GetTypeName(void *extension, void *);                              // 0x9ee4e0
    static void __fastcall Apply(void *outlet, void *, uint32_t time);                               // 0x9edd00
    static void __fastcall SetNames(void *face, void *, const char *attributeName, const char *scopeName); // 0x9eeb60
    static bool __fastcall SampleAttribute(void *face, void *, uint32_t time, float *out);          // 0x9edf90
    static const char *__fastcall GetAttributeName(void *face, void *);                              // 0x9ee830
    static const char *__fastcall GetScopeName(void *face, void *);                                  // 0x9ee790
    static void __fastcall Bind(Self *self, void *);                                                 // 0x9ee500
    static nGZSceneGraph::cIObjectGraphNode *__fastcall SetOwner(void *extension, void *,
                                                                 nGZSceneGraph::cIObjectGraphNode *owner); // 0x9ee9a0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4).
extern "C" const uint8_t AN_cChannelUberOutletAttribute_Constructor;

} // namespace nGZSceneDBAnim
