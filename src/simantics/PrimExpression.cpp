#include "simantics/PrimExpression.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/RZFrameworkHelpers.h"

// ---------------------------------------------------------------------------------------------------------
// SimDataRef
// ---------------------------------------------------------------------------------------------------------

SimDataRef *SimDataRef::Reset()
{
    mLength = 0;
    mIndex = 0;
    mPtr = nullptr;
    mMin = INT16_MIN;
    mMax = INT16_MAX;
    return this;
}

bool SimDataRef::HasData() const
{
    return mPtr != nullptr;
}

int32_t SimDataRef::Get() const
{
    int32_t value = mPtr ? static_cast<int32_t>(*mPtr) : 0;
    if (value < mMin) value = mMin;
    if (value > mMax) value = mMax;
    return value;
}

bool SimDataRef::Set(int32_t value)
{
    if (!mPtr) return false;
    const int16_t v = static_cast<int16_t>(value);
    if (v < mMin || v > mMax) return false;
    *mPtr = v;
    return true;
}

bool SimDataRef::HasNext() const
{
    return mPtr && mIndex + 1 < mLength;
}

SimDataRef *SimDataRef::Advance()
{
    if (HasNext()) {
        mMin = INT16_MIN;
        mMax = INT16_MAX;
        mIndex = static_cast<int16_t>(mIndex + 1);
        mPtr += 1;
    }
    return this;
}

uint8_t *ExpressionParam::OperatorPtr()
{
    return &mOperator;
}

uint8_t *ExpressionParam::RhsOwnerPtr()
{
    return &mRhsOwner;
}

void *ParamIdentity(void *p)
{
    return p;
}

// ---------------------------------------------------------------------------------------------------------
// The handler
// ---------------------------------------------------------------------------------------------------------

namespace {

// Matches x86 cvttss2si: NaN, infinity, and out-of-range floats produce INT32_MIN (0x80000000) without C++ UB.
inline int32_t TruncateFloatToInt32(float f)
{
    return (f >= -2147483648.0f && f < 2147483648.0f) ? static_cast<int32_t>(f) : INT32_MIN;
}

// Special lhs values observed in Prim02 (0x5890c0); their exact SimAntics field names are not yet identified.
constexpr int16_t kPollTriggerValue = 0x89;   // kExprLess triggers GscObjectDefTable::GetMessageCount when lhs == 0x89
constexpr int16_t kNotifyLhsDataIndex = 0x56; // owners 3 and 4 notify the object after storing to data index 0x56

// First and last owner ids covered by kPostStoreActions (inclusive: owners 3..17).
constexpr uint32_t kFirstPostStoreOwner = 3;
constexpr uint32_t kPostStoreActionCount = 15;

// Operators that store into the left operand (true) or only compare/test (false).
constexpr bool kOpStoresResult[kExprCount] = {
    false, // kExprGreater
    false, // kExprLess
    false, // kExprEqual
    true,  // kExprAdd
    true,  // kExprSubtract
    true,  // kExprAssign
    true,  // kExprMultiply
    true,  // kExprDivide
    false, // kExprTestBit
    true,  // kExprSetBit
    true,  // kExprClearBit
    true,  // kExprIncrementLess
    true,  // kExprModulo
    true,  // kExprAnd
    false, // kExprGreaterEqual
    false, // kExprLessEqual
    false, // kExprNotEqual
    true,  // kExprDecrementGreater
    true,  // kExprOr
    true,  // kExprXor
    true,  // kExprAssignAbs
    true,  // kExprCopyTwo
};

// Post-store side effect by left operand owner (indexed by mLhsOwner - kFirstPostStoreOwner).
enum class PostStoreAction : uint8_t {
    NotifyObject = 0, // owners 3 and 4 with mLhsData == kNotifyLhsDataIndex
    ClampFloat = 1,   // owners 14, 15 and 17 clamp their float to [-100, 100]
    None = 2,
};

constexpr PostStoreAction kPostStoreActions[kPostStoreActionCount] = {
    PostStoreAction::NotifyObject, // 3 (self)
    PostStoreAction::NotifyObject, // 4 (stack object)
    PostStoreAction::None,         // 5
    PostStoreAction::None,         // 6
    PostStoreAction::None,         // 7
    PostStoreAction::None,         // 8
    PostStoreAction::None,         // 9
    PostStoreAction::None,         // 10
    PostStoreAction::None,         // 11
    PostStoreAction::None,         // 12
    PostStoreAction::None,         // 13
    PostStoreAction::ClampFloat,   // 14
    PostStoreAction::ClampFloat,   // 15
    PostStoreAction::None,         // 16
    PostStoreAction::ClampFloat,   // 17
};

// The original's error throw: a C++ exception of type `short` (RTTI name ".F").
[[noreturn]] void Raise(int16_t code)
{
    throw code;
}

// The smart pointer the original keeps while it notifies an object: it is released when the scope ends, also
// when the call in between throws (the original's one unwind region).
struct HeldObject {
    RZUnknownSlot slot{nullptr};
    ~HeldObject()
    {
        if (slot.mObject) static_cast<cIGZUnknown *>(slot.mObject)->Release();
    }
};

// 1 << (bit - 1) with the x86 shift's count masking (a bit number of 0 shifts by 31). Kept out of line: the
// optimiser otherwise narrows `x | mask` to a 16-bit bts when only the low 16 bits are stored, which makes
// bit 31 wrap to bit 15.
__declspec(noinline) uint32_t BitMask(int16_t bit)
{
    return 1u << ((bit - 1) & 31);
}

int32_t Abs32(int32_t v)
{
    const int32_t sign = v >> 31;
    return (v ^ sign) - sign;
}

} // namespace

int32_t ExpressionPrimitive::Execute(void *frame, ExpressionParam *param)
{
    SimDataRef lhsRef;
    SimDataRef rhsRef;
    lhsRef.Reset();
    rhsRef.Reset();

    const uint8_t frameByte = As<ifaces::cTSTreeStackElem>(frame)->GetFlag16();
    bool shouldPollAfterCompare = false; // set only by kExprLess (checked at the end when lhs == kPollTriggerValue)
    const uint32_t op = param->mOperator;
    const bool stores = op < kExprCount && kOpStoresResult[op];

    auto *const treeSim = As<ifaces::cTSTreeSim>(mTreeSim);
    // Right operand first, then the left (its call also gets the float slot and the frame byte).
    int16_t rhs = static_cast<int16_t>(treeSim->ReadOperand(param->mRhsOwner, param->mRhsData, &rhsRef, nullptr, nullptr, 0, 1));
    // The float pointer and the scratch word are written by the callee (it zeroes both when it has no float).
    float *fp = nullptr;
    uint32_t scratch = 0;
    int16_t lhs = static_cast<int16_t>(treeSim->ReadOperand(param->mLhsOwner, param->mLhsData, &lhsRef, &fp, &scratch, frameByte, stores ? 0 : 1));

    int32_t result = -1;
    switch (op) {
    case kExprGreater: result = lhs > rhs; break;
    case kExprLess:
        shouldPollAfterCompare = true;
        result = lhs < rhs;
        break;
    case kExprEqual: result = lhs == rhs; break;
    case kExprGreaterEqual: result = lhs >= rhs; break;
    case kExprLessEqual: result = lhs <= rhs; break;
    case kExprNotEqual: result = lhs != rhs; break;
    case kExprIncrementLess:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() + 1)) Raise(0x14);
            lhs = static_cast<int16_t>(lhsRef.Get());
        } else if (fp) {
            *fp = *fp + 1.0f;
            lhs = static_cast<int16_t>(TruncateFloatToInt32(*fp));
        } else {
            Raise(0x13);
        }
        result = lhs < rhs;
        break;
    case kExprDecrementGreater:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() - 1)) Raise(0x14);
            lhs = static_cast<int16_t>(lhsRef.Get());
        } else if (fp) {
            *fp = *fp - 1.0f;
            lhs = static_cast<int16_t>(TruncateFloatToInt32(*fp));
        } else {
            Raise(0x13);
        }
        result = lhs > rhs;
        break;
    case kExprAdd:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() + rhs)) Raise(0x14);
        } else if (fp) {
            *fp = static_cast<float>(rhs) + *fp;
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprSubtract:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() - rhs)) Raise(0x14);
        } else if (fp) {
            *fp = *fp - static_cast<float>(rhs);
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprAssign:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(static_cast<uint16_t>(rhs))) Raise(0x14);
        } else if (fp) {
            *fp = static_cast<float>(rhs);
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprMultiply:
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() * rhs)) Raise(0x14);
        } else if (fp) {
            *fp = static_cast<float>(rhs) * *fp;
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprDivide:
        if (rhs == 0) Raise(0x26);
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() / rhs)) Raise(0x14);
        } else if (fp) {
            *fp = *fp / static_cast<float>(rhs);
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprTestBit:
        if (static_cast<uint32_t>(static_cast<int32_t>(rhs)) > 0x10) Raise(0xd);
        // A bit number of 0 shifts by 31 (the x86 shift masks its count).
        result = (static_cast<int32_t>(lhs) & BitMask(rhs)) != 0;
        break;
    case kExprSetBit:
        if (static_cast<uint32_t>(static_cast<int32_t>(rhs)) > 0x10) Raise(0xd);
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() | static_cast<int32_t>(BitMask(rhs)))) Raise(0x14);
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprClearBit:
        if (static_cast<uint32_t>(static_cast<int32_t>(rhs)) > 0x10) Raise(0xd);
        if (lhsRef.HasData()) {
            if (!lhsRef.Set(lhsRef.Get() & ~static_cast<int32_t>(BitMask(rhs)))) Raise(0x14);
        } else {
            Raise(0x13);
        }
        result = 1;
        break;
    case kExprAnd:
        if (!lhsRef.HasData()) Raise(0x13);
        if (!lhsRef.Set(lhsRef.Get() & rhs)) Raise(0x14);
        result = 1;
        break;
    case kExprOr:
        if (!lhsRef.HasData()) Raise(0x13);
        if (!lhsRef.Set(lhsRef.Get() | rhs)) Raise(0x14);
        result = 1;
        break;
    case kExprXor:
        if (!lhsRef.HasData()) Raise(0x13);
        if (!lhsRef.Set(lhsRef.Get() ^ rhs)) Raise(0x14);
        result = 1;
        break;
    case kExprModulo: {
        if (!lhsRef.HasData()) Raise(0x13);
        // The magnitude is kept in 16 bits (|-32768| becomes -32768 again), as is the negated divisor.
        const int16_t magnitude = static_cast<int16_t>(Abs32(lhsRef.Get()));
        if (rhs == 0) Raise(0x26);
        if (rhs < 0) rhs = static_cast<int16_t>(-rhs);
        if (!lhsRef.Set(static_cast<int32_t>(magnitude) % static_cast<int32_t>(rhs))) Raise(0x14);
        result = 1;
        break;
    }
    case kExprAssignAbs:
        if (!lhsRef.HasData()) Raise(0x13);
        if (!lhsRef.Set(Abs32(rhs))) Raise(0x14);
        result = 1;
        break;
    case kExprCopyTwo:
        if (!lhsRef.HasData()) Raise(0x13);
        if (!lhsRef.HasNext()) Raise(0x13);
        if (!rhsRef.HasData()) Raise(0x78);
        if (!rhsRef.HasNext()) Raise(0x78);
        lhsRef.Set(static_cast<uint16_t>(rhsRef.Get())); // the stores' results are not checked
        lhsRef.Advance();
        rhsRef.Advance();
        lhsRef.Set(static_cast<uint16_t>(rhsRef.Get()));
        result = 1;
        break;
    default:
        Raise(1);
    }

    if (shouldPollAfterCompare && lhs != kPollTriggerValue) shouldPollAfterCompare = false;

    if (stores) {
        const uint32_t ownerIndex = static_cast<uint32_t>(param->mLhsOwner) - kFirstPostStoreOwner;
        const PostStoreAction action =
            (ownerIndex < kPostStoreActionCount) ? kPostStoreActions[ownerIndex] : PostStoreAction::None;
        if (action == PostStoreAction::NotifyObject) {
            if (static_cast<int16_t>(param->mLhsData) == kNotifyLhsDataIndex) {
                ifaces::GscObjectTable *const table = As<ifaces::cITSGlobals>(mGlobals)->GetObjectTable();
                HeldObject held;
                if (param->mLhsOwner == kFirstPostStoreOwner) {
                    held.slot.Assign(this);
                } else {
                    void *const newest = reinterpret_cast<void *>(treeSim->GetTopFrame());
                    const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(newest)->GetStackObjectId());
                    void *const target = table->FindObject(id);
                    held.slot.Assign(target);
                    if (!held.slot.mObject) Raise(8);
                }
                if (held.slot.mObject) As<ifaces::cTSObject>(held.slot.mObject)->NotifyStateChanged();
            }
        } else if (action == PostStoreAction::ClampFloat) {
            if (fp) {
                if (-100.0f > *fp)
                    *fp = -100.0f;
                else if (*fp > 100.0f)
                    *fp = 100.0f;
            }
        }
    }

    if (shouldPollAfterCompare) {
        ifaces::GscObjectDefTable *const defs = As<ifaces::cITSGlobals>(mGlobals)->GetObjectDefTable();
        if (defs->GetMessageCount()) result = 0;
    }
    return result;
}
