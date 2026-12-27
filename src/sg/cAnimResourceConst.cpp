// nGZSceneDBAnim::cAnimResourceConst's face getters over the flag word and the image's header (lane 261120a, row
// AN-5a; members since lane 261122m), and the hooks' adapters. Layout and RVAs: src/sg/cAnimResourceConst.h.
#include "sg/cAnimResourceConst.h"

#include "game/vtable.h" // As
#include "gz/cSGResource.h"
#include "sg/SGResourceHelpers.h"

#include <cstdint>

namespace nGZSceneDBAnim {

// 0x57e910 (6 bytes): mov al,[ecx+8]; and al,1; ret. Only al is defined; the caller reads al alone.
uint8_t cAnimResourceConst::FlagBit0() { return static_cast<uint8_t>(mFlags & 1); }

// 0xa16370: bit 1 of the flag word (al only).
uint8_t cAnimResourceConst::FlagBit1() { return static_cast<uint8_t>((mFlags >> 1) & 1); }

// 0xa111b0 (7 bytes): mov eax,[ecx+0x18]; add eax,0xc; ret: the header's embedded event channel.
void *cAnimResourceConst::EventChannel() { return &mHeader->eventChannel; }
void *cAnimResourceConst::EventChannelConst() { return &mHeader->eventChannel; }

// 0xa10da0 (22 bytes): ret 4. records + 28 * index, computed in 32 bits (lea edx,[eax*8]; sub edx,eax;
// lea eax,[eax+edx*4]), so a large index wraps like the original.
ifaces::cIAnimTarget *cAnimResourceConst::GetTarget(uint32_t index)
{
    return As<ifaces::cIAnimTarget>(mRecords + index);
}
ifaces::cIAnimTarget *cAnimResourceConst::GetTargetConst(uint32_t index)
{
    return As<ifaces::cIAnimTarget>(mRecords + index);
}

// 0xa15e90 (8 bytes): test byte [ecx+8],3; setne al; ret. Only al is defined.
bool cAnimResourceConst::HasFlagBits0To1() { return (mFlags & 3) != 0; }

// 0xa15eb0 (9 bytes): mov eax,[ecx+0x18]; mov al,[eax+8]; and al,1; ret. Only al is defined.
uint8_t cAnimResourceConst::HeaderFlagBit0() { return mHeader->flags & 1; }

// 0xa16380 (11 bytes): mov eax,[ecx+0x18]; mov eax,[eax+8]; shr eax,1; and al,1; ret. Only al is defined.
uint8_t cAnimResourceConst::HeaderFlagBit1() { return static_cast<uint8_t>((mHeader->flags >> 1) & 1); }

// 0xa16490 (15 bytes): mov eax,[ecx+0x18]; mov eax,[eax+8]; shr eax,0xc; and eax,0xfff; ret
uint32_t cAnimResourceConst::Kind() { return (mHeader->flags >> 12) & 0xfff; }

// 0xa16530 (8 bytes): mov eax,[ecx+0x18]; movzx eax,word [eax+2]; ret. Zero-extended into the whole eax.
uint32_t cAnimResourceConst::TargetCount() { return mHeader->channelCount; }

// 0xa16590 (13 bytes): mov eax,[ecx+0x18]; mov eax,[eax+8]; shr eax,8; and eax,0xf; ret
uint32_t cAnimResourceConst::RecordField8Bits8To11() { return (mHeader->flags >> 8) & 0xf; }

// 0xa17770 (7 bytes): mov eax,[ecx+0x18]; mov eax,[eax+0x14]; ret
const char *cAnimResourceConst::NameText() { return mHeader->name; }

// 0xa17780 (7 bytes): mov eax,[ecx+0x18]; mov eax,[eax+0x18]; ret
const char *cAnimResourceConst::PropertyText() { return mHeader->name2; }

// 0xa175c0 (41 bytes): ret 8. The flag word loses bits 0-1 first. Then, if the first argument's low byte is
// non-zero, bit 1 is set when the second's low byte is non-zero and bit 0 otherwise. The word is stored
// whether or not the first argument is set (the original stores the cleared word, then possibly sets bits).
void cAnimResourceConst::SetFlagBits(uint8_t on, uint8_t second)
{
    uint32_t word = mFlags & ~3u;
    if (on != 0) word |= (second != 0) ? 2u : 1u;
    mFlags = word;
}

// 0x1eeb80 (folded): [ecx+0x10] = the argument; ret 4.
void cAnimResourceConst::SetPreviousLink(cIAnimResource *value) { mPreviousLink = value; }

// 0x149d00, 0x145770, 0x149cf0 (folded): the fields.
uint32_t cAnimResourceConst::SizeKB() { return mSizeKB; }
void *cAnimResourceConst::Held() { return mHeld; }
cIAnimResource *cAnimResourceConst::PreviousLink() { return mPreviousLink; }

// 0xa125f0 (7 bytes): mov eax,[ecx+0x18]; fld dword [eax+0x1c]; ret. The result is in st(0).
float cAnimResourceConst::RecordFloat1C() { return mHeader->headingOffset; }
// 0xa163a0 (7 bytes): fld dword [header+0x20]
float cAnimResourceConst::Rate() { return mHeader->rate; }
// 0xa16390 (7 bytes): fld dword [header+0x24]
float cAnimResourceConst::PhaseFraction() { return mHeader->phaseFraction; }
// 0xa16470 (7 bytes): fld dword [header+0x28]
float cAnimResourceConst::Length() { return mHeader->duration; }
// 0xa16480 (7 bytes): fld dword [header+0x2c]
float cAnimResourceConst::RecordFloat2C() { return mHeader->mUnidentified2C; }
// 0xa17870 (7 bytes): fld dword [header+0x30]
float cAnimResourceConst::Time() { return mHeader->time; }
// 0xa17790 (7 bytes): fld dword [header+0x34]
float cAnimResourceConst::TurnAngle() { return mHeader->turnAngle; }
// 0xa16580 (7 bytes): fld dword [header+0x38]
float cAnimResourceConst::RecordFloat38() { return mHeader->authoredScale; }
// 0xa17100 (7 bytes): fld dword [header+0x3c]
float cAnimResourceConst::RecordFloat3C() { return mHeader->growthSide; }

// 0xa164d0 / 0xa164c0 (the virtual base's slots 18 / 19, behind the image's thunks 0xa164c6 / 0xa164aa).
const void *cAnimResourceConst::GetRecord18() { return kRecord18; }
const void *cAnimResourceConst::GetRecord19() { return kRecord19; }

// ---- the adapters ----

namespace {

using Self = cAnimResourceConst;

Self *FromFace(void *face) { return static_cast<Self *>(static_cast<cIAnimResourceConst *>(face)); }
Self *FromSecondary(void *at) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(at) - Self::kSecondaryOffset); }

// The image's thunks into the whole object: this - vtordisp (the dword at this - 4) - 0x58.
Self *ObjectOf(void *secondary)
{
    uint8_t *const at = static_cast<uint8_t *>(secondary);
    const int32_t vtordisp = *reinterpret_cast<const int32_t *>(at - 4);
    return reinterpret_cast<Self *>(at - vtordisp - Self::kSecondaryOffset);
}

// The `sub ecx,[ecx-4]; sub ecx,0x28` thunks' adjustment: this - vtordisp - 0x28, cSGResource's secondary S
// (object + 0x30), which its bodies take.
uint8_t *SecondaryOf(void *secondary)
{
    uint8_t *const at = static_cast<uint8_t *>(secondary);
    const int32_t vtordisp = *reinterpret_cast<const int32_t *>(at - 4);
    return at - vtordisp - 0x28;
}

nGZSceneGraph::cSGResourceSubobject *Secondary(void *secondary)
{
    return reinterpret_cast<nGZSceneGraph::cSGResourceSubobject *>(SecondaryOf(secondary));
}

} // namespace

void __fastcall cAnimResourceConstAdapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~cAnimResourceConst();
}
Self *__fastcall cAnimResourceConstAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~cAnimResourceConst();
    if (flags & 1) ::operator delete(self, Self::kSize);
    return self;
}
bool __fastcall cAnimResourceConstAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(iid, out);
}
bool __fastcall cAnimResourceConstAdapters::IsDetailChannel(Self *self, void *, void *channel)
{
    [[msvc::forceinline_calls]] return self->Self::IsDetailChannel(static_cast<ifaces::cISharedChannel *>(channel));
}

void __fastcall cAnimResourceConstAdapters::Read(void *secondary, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] FromSecondary(secondary)->Self::Read(reader);
}
cPersistTypeInfo *__fastcall cAnimResourceConstAdapters::GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromSecondary(secondary)->Self::GetTypeInfo();
    return out;
}
uint32_t __fastcall cAnimResourceConstAdapters::Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromSecondary(secondary)->Self::WriteImage(writer);
}

// Thunk 0xa1659d: the object's QueryInterface.
bool __fastcall cAnimResourceConstAdapters::QueryInterfaceThunk(void *secondary, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return ObjectOf(secondary)->Self::QueryInterface(iid, out);
}
// Thunk 0xa10d50: cGZPersistResource's AddRef (folded 0x99ba50).
uint32_t __fastcall cAnimResourceConstAdapters::AddRefThunk(void *secondary, void *)
{
    return ObjectOf(secondary)->cGZPersistResource::AddRef();
}
// Thunk 0xa170ba: cGZPersistResource's Release (0x9b6260: at zero the object deletes itself through its primary slot 12).
uint32_t __fastcall cAnimResourceConstAdapters::ReleaseThunk(void *secondary, void *)
{
    return cGZPersistResourceAdapters::Release(static_cast<cGZPersistResource *>(ObjectOf(secondary)), nullptr);
}
// Thunks 0xa164c6 / 0xa164aa (into 0xa164d0 "_anim" and 0xa164c0 "6an"). The texts are ours (the game's are in its
// image), as cStandardLight's slot 19 records are.
const void *__fastcall cAnimResourceConstAdapters::Record18(void *secondary, void *)
{
    return ObjectOf(secondary)->Self::GetRecord18();
}
const void *__fastcall cAnimResourceConstAdapters::Record19(void *secondary, void *)
{
    return ObjectOf(secondary)->Self::GetRecord19();
}

// Thunk 0xa170e0 (11 bytes): sub ecx,[ecx-4]; sub ecx,0x28; jmp 0xa3c750. Body: no arguments, ret 0.
void *__fastcall cAnimResourceConstAdapters::VirtualBaseIfObject(void *secondary, void *)
{
    return reinterpret_cast<SGResourceHelpers::cSGSecondary *>(SecondaryOf(secondary))->VirtualBaseIfObject();
}
// Thunk 0xa10e60: jmp 0xa3c3c0. Body: the object, S - 0x30.
void *__fastcall cAnimResourceConstAdapters::GetOwner(void *secondary, void *)
{
    return Secondary(secondary)->GetOwner();
}
// Thunk 0xa170d5: jmp 0xa3c720. Body: ret 4.
void *__fastcall cAnimResourceConstAdapters::GetVirtualBase(void *secondary, void *, void *arg)
{
    return Secondary(secondary)->GetVirtualBase(arg);
}
// Thunk 0xa15e76: jmp 0xa3c3d0. Body: ret 4.
int32_t __fastcall cAnimResourceConstAdapters::CompareIdentity(void *secondary, void *, void *other)
{
    return Secondary(secondary)->CompareIdentity(other);
}
// Thunk 0xa175ff: jmp 0xa3cdd0. Body: ret 4, returns the body's al.
bool __fastcall cAnimResourceConstAdapters::SetResource(void *secondary, void *, void *resource)
{
    return Secondary(secondary)->SetResource(resource);
}
// Thunk 0xa1759c: jmp 0xa3c870. Body: ret 4, stores the low byte of the argument.
void __fastcall cAnimResourceConstAdapters::SetFlag(void *secondary, void *, uint32_t value)
{
    Secondary(secondary)->SetFlag(static_cast<uint8_t>(value));
}
// Thunk 0xa170eb: jmp 0xa3c770. Body: ret 4, returns out.
void *__fastcall cAnimResourceConstAdapters::CopyKeyTo(void *secondary, void *, void *out)
{
    return Secondary(secondary)->CopyKeyTo(out);
}
// Thunk 0xa15e98: jmp 0xa3c4a0. Body: mov al,[ecx-7]; the caller reads al only.
uint8_t __fastcall cAnimResourceConstAdapters::GetFlag(void *secondary, void *)
{
    return Secondary(secondary)->GetFlag();
}
// Thunk 0xa170af: jmp 0xa3c6d0. Body: the resource's slot 21 result, or -1.
uint32_t __fastcall cAnimResourceConstAdapters::ForwardKey(void *secondary, void *)
{
    return Secondary(secondary)->ForwardKey();
}

// The face's bodies.
#define AN_FACE_ADAPTER(Ret, Name, Params, Args)                                                                       \
    Ret __fastcall cAnimResourceConstAdapters::Name(void *face, void * Params)                                         \
    {                                                                                                                  \
        __assume(face != nullptr); /* a slot's this is never null: no null test in the round trip */                   \
        [[msvc::forceinline_calls]] return FromFace(face)->Self::Name Args;                                            \
    }
#define AN_COMMA ,
AN_FACE_ADAPTER(void *, EventChannel, , ())
AN_FACE_ADAPTER(ifaces::cIAnimTarget *, GetTarget, AN_COMMA uint32_t index, (index))
AN_FACE_ADAPTER(ifaces::cIAnimTarget *, FindTargetByKind, AN_COMMA uint32_t kind AN_COMMA int32_t start, (kind, start))
AN_FACE_ADAPTER(ifaces::cIAnimTarget *, FindTargetByKindConst, AN_COMMA uint32_t kind AN_COMMA int32_t start,
                (kind, start))
AN_FACE_ADAPTER(ifaces::cIAnimTarget *, FindValidTarget, AN_COMMA int32_t start, (start))
AN_FACE_ADAPTER(ifaces::cIAnimTarget *, FindValidTargetConst, AN_COMMA int32_t start, (start))
AN_FACE_ADAPTER(void, SetFlagBits, AN_COMMA uint8_t on AN_COMMA uint8_t second, (on, second))
AN_FACE_ADAPTER(uint32_t *, InstanceAndResource, AN_COMMA uint32_t *out, (out))
AN_FACE_ADAPTER(const char *, NameText, , ())
AN_FACE_ADAPTER(const char *, PropertyText, , ())
AN_FACE_ADAPTER(void, GetProperty, AN_COMMA const char *key AN_COMMA cIGZString *out, (key, out))
AN_FACE_ADAPTER(float, Word0AsFloat, , ())
AN_FACE_ADAPTER(float, RecordFloat1C, , ())
AN_FACE_ADAPTER(uint32_t, Kind, , ())
AN_FACE_ADAPTER(float, Rate, , ())
AN_FACE_ADAPTER(float, PhaseFraction, , ())
AN_FACE_ADAPTER(float, Length, , ())
AN_FACE_ADAPTER(float, RecordFloat2C, , ())
AN_FACE_ADAPTER(float, Phase, AN_COMMA uint8_t flag, (flag))
AN_FACE_ADAPTER(float, Time, , ())
AN_FACE_ADAPTER(float, TurnAngle, , ())
AN_FACE_ADAPTER(float, RecordFloat38, , ())
AN_FACE_ADAPTER(float, RecordFloat3C, , ())
AN_FACE_ADAPTER(uint32_t, RecordField8Bits8To11, , ())
AN_FACE_ADAPTER(int32_t, TargetIndex, AN_COMMA const void *target, (target))
AN_FACE_ADAPTER(int32_t, CountTargetsOfKind, AN_COMMA uint32_t kind, (kind))
AN_FACE_ADAPTER(uint32_t, TargetCount, , ())
AN_FACE_ADAPTER(int32_t, CountValidTargets, , ())
AN_FACE_ADAPTER(uint8_t, HeaderFlagBit0, , ())
AN_FACE_ADAPTER(uint8_t, HeaderFlagBit1, , ())
AN_FACE_ADAPTER(bool, AnyTargetChainMatches, AN_COMMA uint32_t value, (value))
AN_FACE_ADAPTER(bool, HasFlagBits0To1, , ())
AN_FACE_ADAPTER(uint8_t, FlagBit0, , ())
AN_FACE_ADAPTER(uint8_t, FlagBit1, , ())
AN_FACE_ADAPTER(bool, BuildFromSource, AN_COMMA cIAnimResource *source AN_COMMA uint8_t flag AN_COMMA cIGZString *sink,
                (source, flag, sink))
AN_FACE_ADAPTER(void, Unload, , ())
AN_FACE_ADAPTER(uint32_t, ImageSize, , ())
#undef AN_COMMA
#undef AN_FACE_ADAPTER

void __fastcall cAnimResourceConstAdapters::SectionSizes(
    void *face, void *, uint32_t *header, uint32_t *records, uint32_t *recordNames, uint32_t *elements,
    uint32_t *elementNames, uint32_t *components, uint32_t *keys, uint32_t *reserved8, uint32_t *reserved9,
    uint32_t *chains, uint32_t *chainLinks, uint32_t *eventKeys, uint32_t *eventTexts, uint32_t *detailElements,
    uint32_t *detailNames, uint32_t *detailComponents, uint32_t *detailKeys, uint32_t *reserved18, uint32_t *reserved19)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] FromFace(face)->Self::SectionSizes(
        header, records, recordNames, elements, elementNames, components, keys, reserved8, reserved9, chains, chainLinks,
        eventKeys, eventTexts, detailElements, detailNames, detailComponents, detailKeys, reserved18, reserved19);
}

} // namespace nGZSceneDBAnim
