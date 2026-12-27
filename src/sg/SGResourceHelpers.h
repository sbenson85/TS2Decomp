#pragma once
#include <cstdint>

// Small helpers from the nGZSceneGraph cluster near RVA 0xa3c000. The secondary-subobject slot bodies of cSGResource
// (0xa3c3c0 to 0xa3cdd0) belong to the cSGResource group (src/gz/cSGResource.cpp); the four submit slots (0xa3c790,
// 0xa3c890, 0xa3ca00, 0xa3cbf0) are cSGResource members (src/sg/cSGResourceClass.cpp). Two virtual-base bodies stay here,
// shared by every scene-graph resource class.
namespace SGResourceHelpers {

// 0xa3bdb0 (7 bytes, `mov eax,[ecx-8]; shr eax,31; ret`): a __thiscall helper with no stack arguments that
// returns bit 31 of the dword 8 bytes before `this`, as 0 or 1 in the full eax. Thirty callers use it.
class cSignBitBeforeThis {
public:
    uint32_t SignBit();
};

// The secondary subobject of nGZSceneGraph::cSGResource (vtable 0xe695dc, at object + 0x30): `this` is the
// subobject, as the thunks in that vtable pass it. Relative to this (see src/sg/cSGResource.h for the layout):
//   -0x30 object (primary vtable 0xe695a4)   -0x14 vbptr to the virtual base   -0x10 the name cell
// The class has no data members: `this` always points into an existing cSGResource.
class cSGSecondary {
public:
    // 0xa3c750 (no arguments, 20 bytes): the virtual base when the object (this - 0x30) is not null, else null.
    void *VirtualBaseIfObject();

    // 0xa3c4b0 (no arguments, 8 bytes: `sub ecx, 0x10`, then 0xaeb800): slot 17, the name's text, the ServiceCell at
    // this - 0x10 (object + 0x20).
    const char *GetName();

private:
    uint8_t *Bytes() { return reinterpret_cast<uint8_t *>(this); }
    // The virtual base subobject: the vbptr at -0x14 points at a table whose entry 1 is the displacement from the
    // vbptr to the base, so the base is at this + entry1 - 0x14.
    void *VirtualBase();
};

} // namespace SGResourceHelpers
