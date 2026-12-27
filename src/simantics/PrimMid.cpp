#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/PersonServices.h"
#include "ifaces/PrimitiveOverride.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimMid.h"

#include <cmath>
#include <cstring>

namespace {

#pragma pack(push, 1)
struct InventoryEntryHeader {
    uint8_t mPadding[10];
    int32_t mWanted;
};
static_assert(offsetof(InventoryEntryHeader, mWanted) == 0x0a, "InventoryEntryHeader layout");
struct PrimDistanceToParams {
    const void *mHeader;
    uint16_t mDestArg;
    uint8_t mFlags;
    uint8_t mScope;
    uint16_t mId;
    uint8_t mScaleFlags;
};
struct PrimDirectionToParams {
    const void *mHeader;
    uint16_t mDestId;
    uint16_t mDestScope;
    uint8_t mFlags;
    uint8_t mScope;
    uint16_t mId;
    uint8_t mModeFlags;
};
struct PrimBudgetParams {
    const void *mHeader;
    uint8_t mScopeKind;
    uint8_t mCustomScope;
    uint16_t mId;
    int16_t mFlags;
    uint8_t mAccount;
    uint16_t mMultiplier;
};
struct Prim20Params {
    const void *mHeader;
    int32_t mWanted;
    uint16_t mId;
    uint8_t mScope;
    uint8_t mMode;
};
#pragma pack(pop)
static_assert(offsetof(PrimDistanceToParams, mScaleFlags) == 0x0a, "PrimDistanceToParams layout");
static_assert(offsetof(PrimDirectionToParams, mModeFlags) == 0x0c, "PrimDirectionToParams layout");
static_assert(offsetof(PrimBudgetParams, mMultiplier) == 0x0b, "PrimBudgetParams layout");
static_assert(offsetof(Prim20Params, mMode) == 0x0b, "Prim20Params layout");

[[noreturn]] void Raise(int16_t code)
{
    throw code;
}

} // namespace

int16_t PrimMidObject::ReadOperand(uint32_t scope, uint32_t id, SimDataRef *dest, float **floatDest)
{
    void *sub = &mSecondary;
    return static_cast<int16_t>(As<ifaces::cTSTreeSim>(sub)->ReadOperand(scope, id, dest, floatDest, static_cast<uint32_t *>(nullptr), 0u, 0u));
}

// ---------------------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------------------

float SimFixed::ToFloat() const
{
    // cvtdq2ps, then mulss by 2^-16 (0x37800000).
    return static_cast<float>(mRaw) * 1.52587890625e-05f;
}

float Atan2Float(float y, float x)
{
    return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)));
}

int32_t SimFixedPoint::Octant(const SimFixedPoint *to) const
{
    const float scale = 1.52587890625e-05f; // 2^-16
    const float dy = static_cast<float>(to->mY) * scale - static_cast<float>(mY) * scale;
    const float dx = static_cast<float>(to->mX) * scale - static_cast<float>(mX) * scale;
    // The sign flip is a sign-bit xor taken only when the value is strictly below zero.
    const float ady = (0.0f > dy) ? -dy : dy;
    const float adx = (0.0f > dx) ? -dx : dx;
    const float tan22 = 0.41421357f; // 0x3ed413cd

    int32_t octant;
    if (ady * tan22 > adx) {
        octant = 2;
    } else {
        octant = 3 + (adx * tan22 > ady ? 1 : 0);
    }
    if (0.0f > dy) {
        if (octant == 2) octant = 6;
        else if (octant == 3) octant = 5;
    }
    if (0.0f > dx) {
        if (octant == 3) octant = 1;
        else if (octant == 4) octant = 0;
        else if (octant == 5) octant = 7;
    }
    return octant;
}

int __cdecl RankCompare(const int32_t *a, const int32_t *b)
{
    const float *table = RankCompareTable();
    const double diff = static_cast<double>(table[*a] - table[*b]);
    if (-0.01 > diff) return -1;
    return diff > 0.01 ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x7e
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Prim7E(void *frame, const PrimParamView *param)
{
    void *handler = As<ifaces::PersonServices>(mOwner)->GetPrimitiveOverride();
    if (!handler) return 0;
    return As<ifaces::PrimitiveOverride>(handler)->RunPrimitive(static_cast<void *>(this), frame, const_cast<PrimParamView *>(param));
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x00, Idle
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Idle(void *frame, const PrimParamView *param)
{
    const int index = static_cast<int16_t>(param->mOperands[0]);
    if (index < 0) Raise(8);
    // The frame's slot 26 gives how many counters it has (a byte).
    if (index >= As<ifaces::cTSTreeStackElem>(frame)->GetArgCount()) Raise(8);
    int16_t *counter = reinterpret_cast<int16_t *>(As<ifaces::cITSTreeStackElem>(frame)->GetArgAddress(static_cast<int32_t>(index)));

    void *context = mContext;
    auto *ticker = As<ifaces::cTSSimulator>(As<ifaces::cITSGlobals>(context)->GetSimulator());
    const uint8_t mode = ticker->GetTickFlags();
    if ((mode & 6) == 0) {
        if (*counter == 0) return 1;
        As<ifaces::cTSObject>(this)->IsIdle(); // asked, and both answers return 2
        return 2;
    }

    auto *table = As<ifaces::cITSGlobals>(context)->GetObjectTable();
    int32_t id = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
    if (table->UnidentifiedSlot73(id) == 0) { // cEdithObjectModule::GetObjectStateValue
        *counter = 0;
        id = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
        table->NotifyObjectReset(id, static_cast<int32_t>(-1));
    }
    if (*counter < 0) *counter = 0;
    if (*counter == 0) return 1;
    if (!As<ifaces::cTSObject>(this)->IsIdle()) {
        *counter = static_cast<int16_t>(*counter - 1);
        return 2;
    }
    id = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
    table->NotifyObjectReset(id, static_cast<int32_t>(*counter) - 1);
    return 2;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x0b, DistanceTo
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::DistanceTo(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const PrimDistanceToParams *>(param);
    const int index = static_cast<int16_t>(p->mDestArg);
    if (index < 0 || index >= 8) Raise(2);

    const uint16_t scope = (p->mFlags & 1) ? p->mScope : 3;
    const uint16_t opId = (p->mFlags & 1) ? p->mId : 0xb;
    const int16_t first = ReadOperand(scope, opId);

    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    void *a = table->FindObject(static_cast<int32_t>(first));
    if (!a) Raise(0x17);
    const int16_t second = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *b = table->FindObject(static_cast<int32_t>(second));
    if (!b) Raise(0x17);

    const float arg = autonomy_tuning::DefaultDistance();
    const bool scaled = ((p->mScaleFlags >> 1) & 1) != 0;
    uint16_t value;
    if (scaled) {
        const float distance = As<ifaces::cTSObject>(a)->GetDistanceScale(As<ifaces::cTSObject>(b), arg);
        value = static_cast<uint16_t>(static_cast<int32_t>(distance * 100.0f));
    } else {
        const float distance = As<ifaces::cTSObject>(a)->GetDistanceScale(As<ifaces::cTSObject>(b), arg);
        value = static_cast<uint16_t>(static_cast<int32_t>(distance));
    }
    As<ifaces::cTSObject>(this)->SetArgument(static_cast<uint32_t>(p->mDestArg), static_cast<uint32_t>(value));
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x0c, DirectionTo
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::DirectionTo(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const PrimDirectionToParams *>(param);
    SimDataRef dest;
    dest.Reset();
    ReadOperand(p->mDestScope, p->mDestId, &dest);

    const uint16_t scope = (p->mFlags & 1) ? p->mScope : 3;
    const uint16_t opId = (p->mFlags & 1) ? p->mId : 0xb;
    const int16_t firstId = ReadOperand(scope, opId);

    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    void *a = table->FindObject(static_cast<int32_t>(firstId));
    if (!a) Raise(0x17);
    const int16_t secondId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *b = table->FindObject(static_cast<int32_t>(secondId));
    if (!b) Raise(0x15);

    if ((p->mModeFlags >> 1) & 1) {
        // A bearing: position 33 is the object's fixed-point position (x, y).
        const auto *pb = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(b)->GetFixedPosition());
        const float by = SimFixed{pb->mY}.ToFloat();
        const auto *pa = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(a)->GetFixedPosition());
        const float ay = SimFixed{pa->mY}.ToFloat();
        const float dy = by - ay;
        const auto *pb2 = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(b)->GetFixedPosition());
        const float bx = SimFixed{pb2->mX}.ToFloat();
        const auto *pa2 = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(a)->GetFixedPosition());
        const float ax = SimFixed{pa2->mX}.ToFloat();
        const float dx = bx - ax;
        const float angle = Atan2Float(dx, dy);
        const float degrees = angle * 57.295776f + 90.0f;
        const int32_t whole = static_cast<int32_t>(degrees);
        if (!dest.Set((static_cast<int32_t>(static_cast<int16_t>(whole)) + 360) % 360)) Raise(0x14);
    } else {
        const auto *to = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(b)->GetFixedPosition());
        const auto *from = reinterpret_cast<const SimFixedPoint *>(As<ifaces::cTSObject>(a)->GetFixedPosition());
        const int16_t octant = static_cast<int16_t>(from->Octant(to));
        if (!dest.Set(octant)) Raise(0x14);
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x14
// ---------------------------------------------------------------------------------------------------------

namespace {

// Param word +4 -> the index asked of the object (0x18 and anything outside 0..0x1b: none).
int32_t Prim14Index(int16_t selector)
{
    static const int8_t kIndex[0x1c] = {0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x0e, 0x1c, 0x10, 0x11,
                                        0x1d, 0x1f, 0x20, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, -1,   0x2c, 0x2e, 0x35};
    const uint32_t s = static_cast<uint32_t>(static_cast<int32_t>(selector));
    if (s > 0x1b) return -1;
    return kIndex[s];
}

} // namespace

uint32_t PrimMidObject::Prim14(void *frame, const PrimParamView *param)
{
    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *person = table->FindObject(static_cast<int32_t>(id));
    if (!person) Raise(0x15);
    As<ifaces::cTSObject>(person)->GetAttributeTable();

    const int32_t index = Prim14Index(static_cast<int16_t>(param->mOperands[0]));
    if (index < 0) return 0;

    const uint16_t flags = param->mOperands[1];
    uint32_t value = static_cast<uint16_t>(As<ifaces::cTSObject>(person)->GetEntryTreeId(index));
    if ((flags >> 2) & 1) value = static_cast<uint16_t>(As<ifaces::cTSObject>(person)->GetEntryFalseTreeId(index));

    void *extra = nullptr;
    if ((flags >> 1) & 1) extra = As<ifaces::cITSTreeStackElem>(frame)->GetArgAddress(0);

    if (static_cast<uint16_t>(value) != 0) {
        // The fourth argument is the frame pointer with its low byte replaced by bit 0 of the flags: the
        // compiler reused the frame's argument slot for the flag byte.
        const uint32_t flag = (reinterpret_cast<uintptr_t>(frame) & ~0xffu) | (flags & 1u);
        if (As<ifaces::cTSObject>(this)->QueueTreeCall(As<ifaces::cTSObject>(person), extra, value, flag, 4u)) return 3;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x19, Budget
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Budget(void * /*frame*/, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const PrimBudgetParams *>(param);
    uint8_t scope;
    switch (p->mScopeKind) {
    case 0: scope = 7; break;
    case 1: scope = 9; break;
    case 2: scope = 0x19; break;
    default: scope = p->mCustomScope; break;
    }
    const uint32_t id = p->mId;
    const uint32_t account = p->mAccount;
    if (account > 10) Raise(0x38);

    const int32_t flags = p->mFlags;
    int32_t amount;
    if ((flags >> 3) & 1) {
        const int32_t high = As<ifaces::cTSObject>(this)->GetArgument(2);
        const int32_t low = As<ifaces::cTSObject>(this)->GetArgument(3);
        amount = low + high * 10000;
    } else {
        const int32_t read = ReadOperand(static_cast<uint32_t>(scope), id);
        uint32_t multiplier = p->mMultiplier;
        if ((flags >> 2) & 1) multiplier = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(2));
        if (static_cast<uint16_t>(multiplier) == 0) multiplier = 1;
        amount = static_cast<int32_t>(static_cast<int16_t>(multiplier)) * read;
    }

    auto *funds = As<ifaces::cTSSimulator>(As<ifaces::cITSGlobals>(mContext)->GetSimulator());
    const int32_t balance = funds->GetActiveFamilyFunds();
    const int32_t change = (((flags >> 1) & 1) == 0) ? amount : -amount;
    if (change >= 0 && balance < change) return 0;

    if ((flags & 1) == 0) {
        auto *target = As<ifaces::cTSSimulator>(As<ifaces::cITSGlobals>(mContext)->GetSimulator());
        target->AdjustActiveFamilyFunds(account, change);
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x20
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimMidObject::Prim20(void * /*frame*/, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim20Params *>(param);
    int32_t wanted = p->mWanted;
    const uint8_t mode = p->mMode;

    const int16_t read = ReadOperand(static_cast<uint32_t>(p->mScope), static_cast<uint32_t>(p->mId));

    if (static_cast<uint32_t>(wanted) == 0x4c7cab2bu) {
        const auto *found = reinterpret_cast<const InventoryEntryHeader *>(As<ifaces::cTSObject>(this)->GetInventoryEntry());
        wanted = found->mWanted;
    }

    if (mode & 4) {
        auto *list = As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable();
        if (list->FindRecord(static_cast<uint32_t>(wanted)) == nullptr) return 0;
        As<ifaces::cTSObject>(this)->SetArgument(1u, static_cast<uint32_t>(wanted >> 16));
        As<ifaces::cTSObject>(this)->SetArgument(0u, static_cast<uint32_t>(wanted));
        As<ifaces::cTSObject>(this)->SetInventoryGuid(static_cast<uint32_t>(wanted));
        return 1;
    }

    ifaces::cITSObjectSelector *entry = nullptr;
    if (mode & 2) {
        auto *owner = As<ifaces::cITSGlobals>(mContext)->GetNeighborManager();
        auto *slot = owner->GetNeighbor(static_cast<int32_t>(read), 0u);
        if (!slot) return 0;
        entry = As<ifaces::cITSObjectSelector>(slot->GetPersonData());
    } else {
        auto *table = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
        void *found = table->FindObject(static_cast<int32_t>(read));
        if (!found) return 0;
        entry = As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(found)->GetObjectInfo());
    }
    if (!entry) return 0;

    void *probe = entry;
    if (mode & 1) {
        void *alt = entry->FindDefinitionRecord();
        if (!alt) probe = nullptr;
        else probe = alt;
    }
    if (probe && static_cast<int32_t>(As<ifaces::cITSObjectSelector>(probe)->GetGUID()) == wanted) return 1;
    void *inner = entry->GetMaster();
    return static_cast<int32_t>(As<ifaces::cITSObjectSelector>(inner)->GetGUID()) == wanted ? 1 : 0;
}
