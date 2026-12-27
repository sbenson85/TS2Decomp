#include "simantics/SimAnticsParams.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/RZFixedAllocator.h"

#include <cstring>
#include <new>

using namespace simantics::params;

// ----- memory ------------------------------------------------------------------------------------------

void *XPrimParam::AllocateBlock(uint32_t)
{
    // The original wrapper pushes the size, loads the pool into ecx and jumps to the pool's Allocate slot.
    rz::cRZFastFixedAllocator2Common *pool = &XPrimParamPool();
    void *block = pool->mCurrent->freeList;
    if (!block) block = pool->TakeFreePage();
    // The pool's current page is read again: TakeFreePage moved it.
    RZFixedPage *page = pool->mCurrent;
    page->freeList = *static_cast<void **>(block);
    ++page->used;
    return block;
}

void XPrimParam::FreeBlock(void *block) noexcept
{
    if (block) XPrimParamPool().cRZFastFixedAllocator2<0x18>::Free(block);
}

// ----- construction ------------------------------------------------------------------------------------

XPrimParam::XPrimParam()
{
    std::memset(mData, 0, sizeof(mData));
    mVersion = 0;
}

XPrimParam::XPrimParam(const XPrimParam &other)
{
    mVersion = other.mVersion;
    std::memcpy(mData, other.mData, sizeof(mData));
}

XPrimParam *XPrimParam::Construct()
{
    return ::new (this) XPrimParam();
}

XPrimParam *XPrimParam::CopyConstruct(const XPrimParam &other)
{
    return ::new (this) XPrimParam(other);
}

XPrimParam *__stdcall XPrimParam::BuildForOpcode(uint32_t opcode)
{
    void *block = AllocateBlock(kSize);
    if (!block) return nullptr;
    // Opcodes below 0x100 (signed, so negative 16-bit values too) build the matching primitive param or plain
    // XPrimParam; 0x100..0x7fff build RunPrivateTreeParam (the call-a-private-tree primitive).
    const int16_t op = static_cast<int16_t>(opcode);
    // Default-initialise (no `()`): value-initialising classes with defaulted constructors would zero mSpare[3].
    if (op >= 0x100) return ::new (block) RunPrivateTreeParam;
    switch (op) {
    case 0x00: return ::new (block) IdleParam;
    case 0x01: return ::new (block) GenericSimCallParam;
    case 0x02: return ::new (block) ExpressionParam;
    case 0x03: return ::new (block) FindBestActionParam;
    case 0x07: return ::new (block) UpdateParam;
    case 0x08: return ::new (block) RandomParam;
    case 0x0a: return ::new (block) TutorialParam;
    case 0x0b: return ::new (block) DistanceToParam;
    case 0x0c: return ::new (block) DirectionToParam;
    case 0x0d: return ::new (block) PushActionParam;
    case 0x0e: return ::new (block) FindFunctionalObjectParam;
    case 0x0f: return ::new (block) TreeBreakParam;
    case 0x10: return ::new (block) FindGoodLocationParam;
    case 0x11: return ::new (block) IdleForInputParam;
    case 0x12: return ::new (block) KillObjectParam;
    case 0x13: return ::new (block) MakeNewCharacterParam;
    case 0x14: return ::new (block) CallFunctionalTreeParam;
    case 0x16: return ::new (block) TurnTowardsParam;
    case 0x17: return ::new (block) PlaySoundParam;
    case 0x19: return ::new (block) BudgetParam;
    case 0x1a: return ::new (block) NewRelationshipParam;
    case 0x1b: return ::new (block) GotoRelativeParam;
    case 0x1c: return ::new (block) CallNamedTreeParam;
    case 0x1d: return ::new (block) SetMotiveDeltaParam;
    case 0x1e: return ::new (block) GosubActionParam;
    case 0x1f: return ::new (block) SetToNextParam;
    case 0x20: return ::new (block) TestObjectTypeParam;
    case 0x21: return ::new (block) Find5WorstMotivesParam;
    case 0x22: return ::new (block) UIEffectParam;
    case 0x23: return ::new (block) UserEventParam;
    case 0x24: return ::new (block) DialogParam;
    case 0x25: return ::new (block) TestInteractingWithParam;
    case 0x2a: return ::new (block) CreateObjectParam;
    case 0x2d: return ::new (block) GotoRoutingSlotParam;
    case 0x2e: return ::new (block) SnapParam;
    case 0x30: return ::new (block) KillSoundsParam;
    case 0x31: return ::new (block) NotifyStackObjectParam;
    case 0x32: return ::new (block) MakeActionStringParam;
    case 0x33: return ::new (block) ManageInventoryParam;
    case 0x69: return ::new (block) AnimateObjParam;
    case 0x6a: return ::new (block) AnimateSimParam;
    case 0x6b: return ::new (block) AnimateOverlayParam;
    case 0x6c: return ::new (block) AnimateStopParam;
    case 0x6d: return ::new (block) MaterialChangeParam;
    case 0x6e: return ::new (block) LookAtParam;
    case 0x6f: return ::new (block) ChangeLightParam;
    case 0x70: return ::new (block) EffectParam;
    case 0x71: return ::new (block) SnapIntoParam;
    case 0x72: return ::new (block) LocoParam;
    case 0x73: return ::new (block) DebugParam;
    case 0x74: return ::new (block) NewReachParam;
    case 0x75: return ::new (block) AgeParam;
    case 0x76: return ::new (block) ArrayOperationParam;
    case 0x77: return ::new (block) MessageParam;
    case 0x78: return ::new (block) RayTraceParam;
    case 0x79: return ::new (block) ChangeOutfitParam;
    case 0x7a: return ::new (block) OnTimerParam;
    case 0x7b: return ::new (block) CinematicParam;
    case 0x7c: return ::new (block) WantSatisfyParam;
    case 0x7d: return ::new (block) FollowSimParam;
    default: return ::new (block) XPrimParam;
    }
}

// ----- base slots & serialisation ----------------------------------------------------------------------

void XPrimParam::Convert()
{
}

uint8_t XPrimParam::GetVersion()
{
    return 0;
}

// Derived constructors (preset mVersion) and slot 1 / slot 3 overrides (defined out-of-line in this TU).
FindGoodLocationParam::FindGoodLocationParam() { mVersion = 1; }
TurnTowardsParam::TurnTowardsParam() { mVersion = 1; }
NewRelationshipParam::NewRelationshipParam() { mVersion = 1; }
SetToNextParam::SetToNextParam() { mVersion = 1; }
GotoRoutingSlotParam::GotoRoutingSlotParam() { mVersion = 1; }
SnapParam::SnapParam() { mVersion = 1; }
AnimateOverlayParam::AnimateOverlayParam() { mVersion = 1; }
MaterialChangeParam::MaterialChangeParam() { mVersion = 3; }
LookAtParam::LookAtParam() { mVersion = 1; }
SnapIntoParam::SnapIntoParam() { mVersion = 1; }

uint8_t RunPrivateTreeParam::GetVersion() { return 1; }
uint8_t BudgetParam::GetVersion() { return 1; }
uint8_t DialogParam::GetVersion() { return 1; }
uint8_t MakeActionStringParam::GetVersion() { return 4; }
uint8_t FindGoodLocationParam::GetVersion() { return 1; }
uint8_t TurnTowardsParam::GetVersion() { return 1; }
uint8_t NewRelationshipParam::GetVersion() { return 1; }
uint8_t SetToNextParam::GetVersion() { return 1; }
uint8_t GotoRoutingSlotParam::GetVersion() { return 1; }
uint8_t SnapParam::GetVersion() { return 1; }
uint8_t ManageInventoryParam::GetVersion() { return 2; }
uint8_t AnimateOverlayParam::GetVersion() { return 1; }
uint8_t MaterialChangeParam::GetVersion() { return 3; }
uint8_t LookAtParam::GetVersion() { return 1; }
uint8_t SnapIntoParam::GetVersion() { return 1; }

bool FindGoodLocationParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool TurnTowardsParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool NewRelationshipParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool SetToNextParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool GotoRoutingSlotParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool SnapParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool ManageInventoryParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool AnimateOverlayParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool MaterialChangeParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool LookAtParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }
bool SnapIntoParam::Read(ifaces::cIGZIStream *stream, int32_t version) { return ReadThenConvert(stream, version); }

bool XPrimParam::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint8(GetVersion());
    for (uint32_t off = 4; off <= 0x12; off += 2) stream->SetSint16(static_cast<int16_t>(Word(off)));
    return stream->GetError() == 0;
}

bool XPrimParam::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    if (version >= static_cast<int32_t>(0xffff8005))
        stream->GetUint8(&mVersion);
    else
        mVersion = 0;
    for (uint32_t off = 4; off <= 0xa; off += 2)
        stream->GetSint16(reinterpret_cast<int16_t *>(&Word(off)));
    if (version >= static_cast<int32_t>(0xffff8003)) {
        for (uint32_t off = 0xc; off <= 0x12; off += 2)
            stream->GetSint16(reinterpret_cast<int16_t *>(&Word(off)));
    } else {
        Dword(0xc) = 0;
        Dword(0x10) = 0;
    }
    return stream->GetError() == 0;
}

bool XPrimParam::ReadThenConvert(ifaces::cIGZIStream *stream, int32_t version)
{
    bool ok = XPrimParam::Read(stream, version);
    Convert();
    return ok;
}

bool RunPrivateTreeParam::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    bool ok = XPrimParam::Read(stream, version);
    if (mVersion < 1) {
        Byte(0x10) &= 1;
        mVersion = 1;
    }
    return ok;
}

bool BudgetParam::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    bool ok = XPrimParam::Read(stream, version);
    if (mVersion < 1) {
        Word(8) &= 0xfff7;
        mVersion = 1;
    }
    return ok;
}

bool MakeActionStringParam::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    bool ok = XPrimParam::Read(stream, version);
    // Four conversion steps, each run for every version below its own number and falling through to the
    // next; the version byte is only set from step 2 on.
    const uint8_t from = mVersion;
    if (from < 1) {
        Word(6) &= 0xfeff;
    }
    if (from < 2) {
        Word(0x12) = Byte(8);
        Byte(8) = 0;
        mVersion = 2;
    }
    if (from < 3) {
        Word(6) &= 0xefff;
        mVersion = 3;
    }
    if (from < 4) {
        Word(6) &= 0xdfff;
        mVersion = 4;
    }
    return ok;
}

bool DialogParam::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    bool ok = XPrimParam::Read(stream, version);
    if (mVersion < 1) {
        uint8_t c = Byte(6);
        Byte(6) = 0;
        Word(0x11) = c;
        mVersion = 1;
    }
    return ok;
}

// ----- conversions (slot 2) ----------------------------------------------------------------------------
// The classes with a "Version0" variant copy themselves into a temporary of the old layout, then rebuild
// their operand bytes from it. The temporary's vtable is never used, so a plain XPrimParam copy stands in.

void SetToNextParam::Convert()
{
    if (mVersion < 1) {
        Byte(0xc) &= 0xfc;
        Dword(0xd) = 0;
        mVersion = 1;
    }
}

void TurnTowardsParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        Byte(0xe) = old.Byte(0xc);
        Dword(0xa) = 0;
        mVersion = 1;
    }
}

void FindGoodLocationParam::Convert()
{
    if (mVersion < 1) {
        Dword(0x10) = 0;
        mVersion = 1;
    }
}

void GotoRoutingSlotParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        Word(0xd) = old.Word(0xb);
        Word(0xf) = old.Word(0xd);
        Byte(0x11) = old.Byte(0xf);
        Dword(9) = 0;
        mVersion = 1;
    }
}

void SnapParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        Word(0xe) = old.Word(0xc);
        Dword(0xa) = 0;
        mVersion = 1;
    }
}

void AnimateOverlayParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        Byte(0xe) = old.Byte(0xe);
        Byte(0xf) = old.Byte(0x10);
        Word(0x10) = 0;
        mVersion = 1;
    }
}

void SnapIntoParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        Byte(0xf) = old.Byte(0xd);
        Dword(0xb) = 0;
        mVersion = 1;
    }
}

void MaterialChangeParam::Convert()
{
    const uint8_t from = mVersion;
    if (from < 1) {
        Byte(0x11) &= 0xfb;
        mVersion = 1;
    }
    if (from < 2) {
        Byte(0x11) &= 0xf7;
        mVersion = 2;
    }
    if (from < 3) {
        Byte(0x11) &= 0xef;
        mVersion = 3;
    }
}

void LookAtParam::Convert()
{
    if (mVersion < 1) {
        const XPrimParam old(*this);
        const int32_t half = static_cast<int16_t>(old.Word(8)) / 2;
        Byte(8) = static_cast<uint8_t>(half);
        Byte(9) = static_cast<uint8_t>(half);
        if (Byte(4) & 8) Byte(0x13) |= 2;
        mVersion = 1;
    }
}

void ManageInventoryParam::Convert()
{
    const uint8_t from = mVersion;
    if (from < 1) {
        // Regroups the bits of byte +4: bits 0-1 stay; bit 2 moves to bit 3, bits 3-5 to bits 4-6 ... as the
        // original's byte arithmetic does (all steps are byte-wide).
        const uint8_t v = Byte(4);
        uint8_t low = v & 3;
        uint8_t d = static_cast<uint8_t>(((v >> 3) & 7) | static_cast<uint8_t>((v >> 7) << 3));
        d = static_cast<uint8_t>(d + d);
        d |= static_cast<uint8_t>((v >> 2) & 1);
        d = static_cast<uint8_t>(d << 3);
        d |= low;
        Byte(4) = d;
        mVersion = 1;
    } else if (from >= 2) {
        return;
    }
    if (!(Byte(4) & 8)) Byte(0xd) = 0xc;
    mVersion = 2;
}

void NewRelationshipParam::Convert()
{
    if (mVersion >= 1) return;
    const XPrimParam old(*this);
    // Flags: bit 2 of byte +5 copies old +6 bit 2, bit 1 copies old +6 bit 1.
    if (old.Byte(6) & 4) Byte(5) |= 4;
    else Byte(5) &= 0xfb;
    if (old.Byte(6) & 2) Byte(5) |= 2;
    else Byte(5) &= 0xfd;
    Byte(4) = old.Byte(4);
    switch (old.Byte(5)) {
    case 0:
        if (Byte(5) & 2) {
            Byte(6) = 0x12;
            Word(7) = 0x1f;
        } else {
            Byte(6) = 3;
            Word(7) = 0xb;
        }
        Byte(9) = 0xa;
        Word(0xa) = 0;
        break;
    case 1:
        Byte(6) = 0xa;
        Word(7) = 0;
        if (Byte(5) & 2) {
            Byte(9) = 0x12;
            Word(0xa) = 0x1f;
        } else {
            Byte(9) = 3;
            Word(0xa) = 0xb;
        }
        break;
    case 2:
        Byte(6) = 0xa;
        Word(7) = 0;
        Byte(9) = 0x19;
        Word(0xa) = old.Byte(7);
        break;
    case 3:
        Byte(6) = 0x19;
        Word(7) = old.Byte(7);
        Byte(9) = 0xa;
        Word(0xa) = 0;
        break;
    default:
        Byte(6) = 3;
        Word(7) = 0xb;
        Byte(9) = 0xa;
        Word(0xa) = 0;
        Byte(5) &= 0xfd;
        break;
    }
    if (old.Byte(6) & 1) Byte(5) |= 1;
    else Byte(5) &= 0xfe;
    Byte(0xc) = old.Byte(8);
    Word(0xd) = old.Word(0xa);
    mVersion = 1;
}

// ----- hook-table adapters (qualified calls; never virtual dispatch on the hooked slot) ----------------

bool __fastcall XPrimParamAdapters::Write(XPrimParam *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->XPrimParam::Write(stream);
}

bool __fastcall XPrimParamAdapters::Read(XPrimParam *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    [[msvc::forceinline_calls]] return self->XPrimParam::Read(stream, version);
}

bool __fastcall XPrimParamAdapters::ReadRunPrivateTree(RunPrivateTreeParam *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    [[msvc::forceinline_calls]] return self->RunPrivateTreeParam::Read(stream, version);
}

bool __fastcall XPrimParamAdapters::ReadBudget(BudgetParam *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    [[msvc::forceinline_calls]] return self->BudgetParam::Read(stream, version);
}

bool __fastcall XPrimParamAdapters::ReadMakeActionString(MakeActionStringParam *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    [[msvc::forceinline_calls]] return self->MakeActionStringParam::Read(stream, version);
}

bool __fastcall XPrimParamAdapters::ReadDialog(DialogParam *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    [[msvc::forceinline_calls]] return self->DialogParam::Read(stream, version);
}

void __fastcall XPrimParamAdapters::ConvertSetToNext(SetToNextParam *self, void *)
{
    [[msvc::forceinline_calls]] self->SetToNextParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertTurnTowards(TurnTowardsParam *self, void *)
{
    [[msvc::forceinline_calls]] self->TurnTowardsParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertNewRelationship(NewRelationshipParam *self, void *)
{
    [[msvc::forceinline_calls]] self->NewRelationshipParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertFindGoodLocation(FindGoodLocationParam *self, void *)
{
    [[msvc::forceinline_calls]] self->FindGoodLocationParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertGotoRoutingSlot(GotoRoutingSlotParam *self, void *)
{
    [[msvc::forceinline_calls]] self->GotoRoutingSlotParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertSnap(SnapParam *self, void *)
{
    [[msvc::forceinline_calls]] self->SnapParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertAnimateOverlay(AnimateOverlayParam *self, void *)
{
    [[msvc::forceinline_calls]] self->AnimateOverlayParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertMaterialChange(MaterialChangeParam *self, void *)
{
    [[msvc::forceinline_calls]] self->MaterialChangeParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertLookAt(LookAtParam *self, void *)
{
    [[msvc::forceinline_calls]] self->LookAtParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertManageInventory(ManageInventoryParam *self, void *)
{
    [[msvc::forceinline_calls]] self->ManageInventoryParam::Convert();
}

void __fastcall XPrimParamAdapters::ConvertSnapInto(SnapIntoParam *self, void *)
{
    [[msvc::forceinline_calls]] self->SnapIntoParam::Convert();
}
