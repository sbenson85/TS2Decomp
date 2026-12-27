#pragma once
// nTSSG::cNHoodOccupantExtension: the extension the neighbourhood occupant manager attaches to an occupant's node
// (type name "nhoodOcc"), remembering the occupant the node was built for.
//
// Object layout (0x28 bytes):
//   +0x00 cExtensionBehavior vtable (0xdb3434)     +0x04 vbptr (0xdb34e4)
//   +0x08 mRefCount                                +0x0c cIGZPersistSerializableReferent vtable (0xdb343c)
//   +0x10 mOwner                                   +0x14 mNext
//   +0x18 cINHoodOccupantExtension vtable (0xdb345c)   +0x1c mOccupant (counted)
//   +0x20 vtordisp                                 +0x24 cIExtension virtual base vtable (0xdb3478)
//
// Only cNHoodOccupantManager::AttachOccupantNode constructs it, so once that is ours every instance carries our vtables.
#include "sg/cExtension.h"

#include <cstdint>

namespace nTSSG {

class cINHoodOccupantExtension : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xed4a00a8;

    virtual nGZSceneGraph::cIExtension *AsExtension() = 0;      // 3 (folded 0x2a56a0)
    virtual cIGZUnknown *GetOccupant() = 0;                     // 4 (folded 0x147a30)
    virtual void SetOccupant(cIGZUnknown *occupant) = 0;        // 5 (0x2a8fd0)
};

#pragma warning(push)
#pragma warning(disable : 4250) // cExtension's bodies override cIExtension's slots through the virtual base
class cNHoodOccupantExtension : public nGZSceneGraph::cExtension, public cINHoodOccupantExtension {
public:
    static constexpr size_t kSize = 0x28;

    cNHoodOccupantExtension() = default;
    cNHoodOccupantExtension(const cNHoodOccupantExtension &) = delete;
    cNHoodOccupantExtension &operator=(const cNHoodOccupantExtension &) = delete;
    ~cNHoodOccupantExtension() override; // deleting 0x2a5280: the held occupant released

    bool QueryInterface(uint32_t iid, void **out) override; // 0x2a8d50
    uint32_t AddRef() override;
    uint32_t Release() override;

    // ---- cINHoodOccupantExtension (+0x18) ----
    nGZSceneGraph::cIExtension *AsExtension() override; // 3
    cIGZUnknown *GetOccupant() override;                // 4
    void SetOccupant(cIGZUnknown *occupant) override;   // 5: 0x2a8fd0

    // ---- cIExtension (+0x24) ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: no copy
    bool IsKindOf(uint32_t iid) override;         // 23: 0x2a938a
    bool IsPersistent() override;                 // 24: not written with the node (folded 0x147480)
    const char *GetTypeName() override;           // 25: 0x2a7b40

    cIGZUnknown *mOccupant = nullptr; // +0x1c (counted)
};
#pragma warning(pop)

} // namespace nTSSG
