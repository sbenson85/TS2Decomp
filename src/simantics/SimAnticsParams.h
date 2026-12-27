#pragma once
#include "game/owned.h"
#include "rz/RZFastFixedAllocators.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// XPrimParam and its 61 concrete derived *Param classes (1.18.0.187): the operand block of one SimAntics (BHAV)
// node. Every class has the same 0x18-byte layout and four virtual slots (no virtual destructor); the subclasses
// differ only in their vtable (version reported, read upgrades, and legacy conversions) and constructor-preset
// version byte, because the operand bytes are plain bytes interpreted by the primitive that reads them.
//
//   +0x00 compiler vptr
//   +0x04 operand bytes (0x10): read from / written to a stream as eight 16-bit values (+4, +6 ... +0x12)
//         in the newest format; older formats stored fewer operands, the rest read as zero
//   +0x14 version byte: how many conversion steps the operand bytes have been through (0 = none yet; the
//         10 classes with constructor-preset versions initialise it in their constructor)
//   +0x15 three bytes the constructors never write (the pool block is 0x18 bytes)
// Blocks come from the pool cRZFastAllocator<XPrimParam> (global allocator 0x10fd4c4, vtable 0xe91974).
//
// The four virtual slots, in exact vtable order for every class:
//   0 Write(stream) -> bool          0xc0b0b7, one body for all classes: writes GetVersion() then the
//                                    eight 16-bit operands, and reports whether stream slot 18 is 0
//   1 Read(stream, version) -> bool  0xc0ac22 (plain), a class-specific upgrade override, or ReadThenConvert
//                                    (0xc0ab08, plain read followed by virtual Convert())
//   2 Convert()                      0x140fe0 (no-op) or a class-specific conversion from the Version0 layout
//   3 GetVersion() -> uint8_t        0x6c6b0 (0), 0x15e510 (1), 0x15e570 (2), 0x18c4d0 (3), 0x155a00 (4)
// The stream is any object with the cIGZIStream/cIGZOStream slot numbering: slot 5 transfers one byte, slot 6
// one 16-bit value (reads get a pointer, writes a value), slot 18 is an error flag.
class XPrimParam {
public:
    static constexpr uint32_t kBaseVTable = 0xe9199c;
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kPoolAllocator = 0x10fd4c4;

    XPrimParam();
    XPrimParam(const XPrimParam &other);
    XPrimParam &operator=(const XPrimParam &) = default;

    // Memory management.
    static void *AllocateBlock(uint32_t size);   // 0xc0aa89, __cdecl: one block from the pool (size is ignored)
    static void FreeBlock(void *block) noexcept; // 0xc0aa93, __cdecl: null-safe release into the pool
    // 0xc0aacf is the pool's Free (a byte-for-byte twin of cRZFastFixedAllocator2<0x18>::Free): the hook
    // table points it at RZFastFixed0x18::Free.

    // Placement-new wrappers for constructor RVA hooks (0xc0aa6a, 0xc0a9f5) and existing callers (cTSBehaviorNode).
    XPrimParam *Construct();                        // 0xc0aa6a: base vtable, bytes +4..+0x14 zero
    XPrimParam *CopyConstruct(const XPrimParam &o); // 0xc0a9f5 (__thiscall, ret 4): base vtable, +4..+0x14 copied

    // The node's operand builder (cTSBehaviorNode slots 5 and 21 call it): allocates and constructs the *Param
    // object for a primitive opcode. __stdcall; only the low 16 bits of the argument are used.
    static XPrimParam *__stdcall BuildForOpcode(uint32_t opcode); // 0x46a860

    // Virtual slots (exact 4-slot layout; do NOT add a virtual destructor).
    virtual bool Write(ifaces::cIGZOStream *stream);                 // slot 0, 0xc0b0b7
    virtual bool Read(ifaces::cIGZIStream *stream, int32_t version); // slot 1, 0xc0ac22
    virtual void Convert();                                          // slot 2, 0x140fe0 (no-op)
    virtual uint8_t GetVersion();                                    // slot 3, 0x6c6b0 (returns 0)

    // Shared Read body (0xc0ab08, folded as shared_vf_c0ab08) used by the 11 converting subclasses:
    // runs XPrimParam::Read, then calls this->Convert() virtually.
    bool ReadThenConvert(ifaces::cIGZIStream *stream, int32_t version);

    uint8_t mData[0x10]; // +0x04: operand bytes
    uint8_t mVersion;    // +0x14
    uint8_t mSpare[3];   // +0x15: 3-byte tail padding to match the 0x18-byte pool block (never written by constructors)

    uint8_t &Byte(uint32_t off) { return reinterpret_cast<uint8_t *>(this)[off]; }
    uint8_t Byte(uint32_t off) const { return reinterpret_cast<const uint8_t *>(this)[off]; }
    uint16_t &Word(uint32_t off) { return *reinterpret_cast<uint16_t *>(reinterpret_cast<uint8_t *>(this) + off); }
    uint16_t Word(uint32_t off) const
    {
        uint16_t v;
        std::memcpy(&v, reinterpret_cast<const uint8_t *>(this) + off, sizeof(v));
        return v;
    }
    uint32_t &Dword(uint32_t off) { return *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(this) + off); }
    uint32_t Dword(uint32_t off) const
    {
        uint32_t v;
        std::memcpy(&v, reinterpret_cast<const uint8_t *>(this) + off, sizeof(v));
        return v;
    }
};

// The pool's global allocator object.
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::XPrimParam>, 10fd4c4);

inline rz::cRZFastAllocator<rz::pooled::XPrimParam> &XPrimParamPool()
{
    return ts2_rva_10fd4c4;
}

static_assert(sizeof(XPrimParam) == 0x18, "XPrimParam layout");
static_assert(offsetof(XPrimParam, mData) == 4, "XPrimParam layout");
static_assert(offsetof(XPrimParam, mVersion) == 0x14, "XPrimParam layout");

// Derived *Param classes live in namespace simantics::params to avoid colliding with per-primitive
// operand-view structs in global scope (e.g., ExpressionParam in PrimExpression.h).
namespace simantics::params {

// ----- Derived *Param classes with custom Read overrides (no Convert override, mVersion starts at 0) -----

// Opcodes 0x100..0x7fff (vtable 0xdc923c).
class RunPrivateTreeParam : public XPrimParam {
public:
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0abf3
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x19 (vtable 0xdc9304).
class BudgetParam : public XPrimParam {
public:
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab29
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x24 (vtable 0xdc937c).
class DialogParam : public XPrimParam {
public:
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab4c
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x32 (vtable 0xdc9340).
class MakeActionStringParam : public XPrimParam {
public:
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab83
    uint8_t GetVersion() override;                                    // 0x155a00 (returns 4)
};

// ----- Derived *Param classes with ReadThenConvert + Convert overrides -----

// Opcode 0x10 (vtable 0xdc94f8).
class FindGoodLocationParam : public XPrimParam {
public:
    FindGoodLocationParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0ad18
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x16 (vtable 0xdc9390).
class TurnTowardsParam : public XPrimParam {
public:
    TurnTowardsParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0b072
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x1a (vtable 0xdc94d0).
class NewRelationshipParam : public XPrimParam {
public:
    NewRelationshipParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0ae6e
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x1f (vtable 0xdc9354).
class SetToNextParam : public XPrimParam {
public:
    SetToNextParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0afd2
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x2d (vtable 0xdc9520).
class GotoRoutingSlotParam : public XPrimParam {
public:
    GotoRoutingSlotParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0ad32
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x2e (vtable 0xdc9534).
class SnapParam : public XPrimParam {
public:
    SnapParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0b02b
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x33 (vtable 0xdc9624). Note: original constructor leaves mVersion at 0 even though GetVersion() is 2.
class ManageInventoryParam : public XPrimParam {
public:
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0addb
    uint8_t GetVersion() override;                                    // 0x15e570 (returns 2)
};

// Opcode 0x6b (vtable 0xdc9584).
class AnimateOverlayParam : public XPrimParam {
public:
    AnimateOverlayParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0accb
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x6d (vtable 0xdc95ac).
class MaterialChangeParam : public XPrimParam {
public:
    MaterialChangeParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0ae3f
    uint8_t GetVersion() override;                                    // 0x18c4d0 (returns 3)
};

// Opcode 0x6e (vtable 0xdc95c0).
class LookAtParam : public XPrimParam {
public:
    LookAtParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0ad87
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// Opcode 0x71 (vtable 0xdc95e8).
class SnapIntoParam : public XPrimParam {
public:
    SnapIntoParam();
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override; // 0xc0ab08
    void Convert() override;                                          // 0xc0afe6
    uint8_t GetVersion() override;                                    // 0x15e510 (returns 1)
};

// ----- Plain derived *Param classes (inherit all four XPrimParam slots; distinct RTTI/vtable per class) -----

class IdleParam : public XPrimParam {};                 // 0x00, 0xdc93f4
class GenericSimCallParam : public XPrimParam {};       // 0x01, 0xdc9368
class ExpressionParam : public XPrimParam {};           // 0x02, 0xdc941c
class FindBestActionParam : public XPrimParam {};       // 0x03, 0xdc92dc
class UpdateParam : public XPrimParam {};               // 0x07, 0xdc94a8
class RandomParam : public XPrimParam {};               // 0x08, 0xdc94bc
class TutorialParam : public XPrimParam {};             // 0x0a, 0xdc92b4
class DistanceToParam : public XPrimParam {};           // 0x0b, 0xdc946c
class DirectionToParam : public XPrimParam {};          // 0x0c, 0xdc9494
class PushActionParam : public XPrimParam {};           // 0x0d, 0xdc93e0
class FindFunctionalObjectParam : public XPrimParam {}; // 0x0e, 0xdc94e4
class TreeBreakParam : public XPrimParam {};            // 0x0f, 0xdc9444
class IdleForInputParam : public XPrimParam {};         // 0x11, 0xdc9408
class KillObjectParam : public XPrimParam {};           // 0x12, 0xdc9318
class MakeNewCharacterParam : public XPrimParam {};     // 0x13, 0xdc9548
class CallFunctionalTreeParam : public XPrimParam {};   // 0x14, 0xdc950c
class PlaySoundParam : public XPrimParam {};            // 0x17, 0xdc93b8
class GotoRelativeParam : public XPrimParam {};         // 0x1b, 0xdc9480
class CallNamedTreeParam : public XPrimParam {};        // 0x1c, 0xdc932c
class SetMotiveDeltaParam : public XPrimParam {};       // 0x1d, 0xdc92a0
class GosubActionParam : public XPrimParam {};          // 0x1e, 0xdc92c8
class TestObjectTypeParam : public XPrimParam {};       // 0x20, 0xdc928c
class Find5WorstMotivesParam : public XPrimParam {};    // 0x21, 0xdc93cc
class UIEffectParam : public XPrimParam {};             // 0x22, 0xdc9278
class UserEventParam : public XPrimParam {};            // 0x23, 0xdc9264
class TestInteractingWithParam : public XPrimParam {};  // 0x25, 0xdc9250
class CreateObjectParam : public XPrimParam {};         // 0x2a, 0xdc9458
class KillSoundsParam : public XPrimParam {};           // 0x30, 0xdc93a4
class NotifyStackObjectParam : public XPrimParam {};    // 0x31, 0xdc92f0
class AnimateObjParam : public XPrimParam {};           // 0x69, 0xdc955c
class AnimateSimParam : public XPrimParam {};           // 0x6a, 0xdc9570
class AnimateStopParam : public XPrimParam {};          // 0x6c, 0xdc9598
class ChangeLightParam : public XPrimParam {};          // 0x6f, 0xdc95d4
class EffectParam : public XPrimParam {};               // 0x70, 0xdc95fc
class LocoParam : public XPrimParam {};                 // 0x72, 0xdc9610
class DebugParam : public XPrimParam {};                // 0x73, 0xdc9638
class NewReachParam : public XPrimParam {};             // 0x74, 0xdc964c
class AgeParam : public XPrimParam {};                  // 0x75, 0xdc9660
class ArrayOperationParam : public XPrimParam {};       // 0x76, 0xdc9430
class MessageParam : public XPrimParam {};              // 0x77, 0xdc9674
class RayTraceParam : public XPrimParam {};             // 0x78, 0xdc9688
class ChangeOutfitParam : public XPrimParam {};         // 0x79, 0xdc969c
class OnTimerParam : public XPrimParam {};              // 0x7a, 0xdc96b0
class CinematicParam : public XPrimParam {};            // 0x7b, 0xdc96c4
class WantSatisfyParam : public XPrimParam {};          // 0x7c, 0xdc96d8
class FollowSimParam : public XPrimParam {};            // 0x7d, 0xdc96ec

} // namespace simantics::params

// Hook-table adapters for the virtual slot RVAs (qualified calls, never virtual dispatch on the hooked slot).
struct XPrimParamAdapters {
    static bool __fastcall Write(XPrimParam *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(XPrimParam *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static bool __fastcall ReadRunPrivateTree(simantics::params::RunPrivateTreeParam *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static bool __fastcall ReadBudget(simantics::params::BudgetParam *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static bool __fastcall ReadMakeActionString(simantics::params::MakeActionStringParam *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static bool __fastcall ReadDialog(simantics::params::DialogParam *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static void __fastcall ConvertSetToNext(simantics::params::SetToNextParam *self, void *);
    static void __fastcall ConvertTurnTowards(simantics::params::TurnTowardsParam *self, void *);
    static void __fastcall ConvertNewRelationship(simantics::params::NewRelationshipParam *self, void *);
    static void __fastcall ConvertFindGoodLocation(simantics::params::FindGoodLocationParam *self, void *);
    static void __fastcall ConvertGotoRoutingSlot(simantics::params::GotoRoutingSlotParam *self, void *);
    static void __fastcall ConvertSnap(simantics::params::SnapParam *self, void *);
    static void __fastcall ConvertAnimateOverlay(simantics::params::AnimateOverlayParam *self, void *);
    static void __fastcall ConvertMaterialChange(simantics::params::MaterialChangeParam *self, void *);
    static void __fastcall ConvertLookAt(simantics::params::LookAtParam *self, void *);
    static void __fastcall ConvertManageInventory(simantics::params::ManageInventoryParam *self, void *);
    static void __fastcall ConvertSnapInto(simantics::params::SnapIntoParam *self, void *);
};
