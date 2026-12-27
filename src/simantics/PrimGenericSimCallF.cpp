#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMath.h"
#include "simantics/PrimGenericSimCallOriginals.h"
#include "simantics/PrimXCommon.h"
#include "world/ObjectPlacement.h"

#include <cstring>
#include <emmintrin.h>

using gscmath::RoundViaMagic;

// GenericSimCall (opcode 0x01) cases, group F: the cases with single-precision arithmetic (62, 66) and the two that move an
// object through the original's placement function 0x7e8c60 (49, 68).

namespace {
constexpr uint32_t kDefaultResult = 1;

// cTSObject slots 222 (0x5456c0) and 224 (0x5455d0): case 49 tries the placement with another graphic state and the
// footprint rebuilt.
struct ObjectGraphicStateViewThrough222 : padslots::PadAfter<cIGZUnknown, 219> {
    virtual void SetBaseFootprintBuilt(uint32_t value) = 0; // slot 222
};
struct ObjectGraphicStateView : padslots::PadAfter<ObjectGraphicStateViewThrough222, 1> {
    virtual void SetGraphicState(uint32_t value) = 0; // slot 224
};

// cITSFamily slots 53 (0x49e110) and 54 (0x4a0c80), scaled by a percentage in case 62.
struct FamilyFundsView : padslots::PadAfter<cIGZUnknown, 50> {
    virtual int32_t GetFunds() = 0;               // slot 53
    virtual void SetFunds(uint32_t value) = 0;    // slot 54
};

} // namespace

// Case 68: places the stack object (none throws 0xa) where it is: its slot 42 fills a 0x60-byte block, its slot 43 gives the
// position; result 1 when the placement function accepts, else 0.
uint32_t GenericSimCall::Case68()
{
    ifaces::cTSObject *const obj = StackObject();
    alignas(16) uint8_t block[0x60] = {};
    obj->GetDefinitionKey(block);
    uint32_t position = static_cast<uint32_t>(obj->GetFacingNotch());
    return ObjectPlacement::Validate(obj, reinterpret_cast<const float *>(block), reinterpret_cast<const int32_t *>(&position),
                                     0.0f, 0.0f, 0u, nullptr)
               ? 1
               : 0;
}

// Case 49: when the stack object's slot 13 (with 9) already equals argument 0, result 1. Otherwise its slot 224 is set to the
// argument (unsigned word) and slot 222 to 0, the placement of case 68 is tried, and slots 224 / 222 restore the old value (low
// word) and 0. The result is that of the placement (1 / 0). A list-shaped local (0x57c6d0 builds it, 0x1d20f0 frees it) is
// built and dropped without being used.
uint32_t GenericSimCall::Case49()
{
    ifaces::cTSObject *const obj = StackObject();
    const int32_t current = static_cast<int16_t>(obj->GetAttribute(9u));
    const int16_t wanted = Arg(0);
    if (current == static_cast<int32_t>(wanted)) return 1;

    // The original constructs and immediately destroys a 0x20-byte list local (0x57c6d0 / 0x1d20f0); keep the
    // allocator/constructor side effects in case a caller or FreeRecorder observes them.
    struct UnusedListScope {
        alignas(4) uint8_t mBytes[0x20];
        UnusedListScope() { gscorig::ConstructList(mBytes); }
        ~UnusedListScope() noexcept { gscorig::DestructList(mBytes); }
    } unusedList;
    alignas(16) uint8_t block[0x60] = {};
    obj->GetDefinitionKey(block);
    uint32_t position = static_cast<uint32_t>(obj->GetFacingNotch());
    As<ObjectGraphicStateView>(obj)->SetGraphicState(uint32_t(uint16_t(wanted)));
    As<ObjectGraphicStateView>(obj)->SetBaseFootprintBuilt(0u);
    const uint32_t result = ObjectPlacement::Validate(obj, reinterpret_cast<const float *>(block),
                                                      reinterpret_cast<const int32_t *>(&position), 0.0f, 0.0f, 0u, nullptr)
                                ? 1
                                : 0;
    As<ObjectGraphicStateView>(obj)->SetGraphicState(uint32_t(uint16_t(current)));
    As<ObjectGraphicStateView>(obj)->SetBaseFootprintBuilt(0u);
    return result;
}

// Case 62: the funds of the family in argument 0 (none throws 0x9a), scaled by argument 4 / 100. With argument 1 equal to 0
// the family's funds are scaled, rounded and split into arguments 2 (quotient) and 3 (remainder) by 10000; otherwise
// arguments 2 * 10000 + 3, scaled and rounded, become the funds.
uint32_t GenericSimCall::Case62()
{
    void *const list = ContextSlot(9);
    const int32_t id = Arg(0);
    const bool toArguments = Arg(1) == 0;
    void *const entry = As<ifaces::GscEntryTable>(list)->FindEntry(id);
    if (!entry) Throw(0x9a);
    const float scale = _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), static_cast<int32_t>(Arg(4))));
    const float k = 0.01f; // the float at 0xda74e8
    if (toArguments) {
        const int32_t n = As<FamilyFundsView>(entry)->GetFunds();
        float f = _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), n));
        f = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(f), _mm_set_ss(scale)));
        f = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(f), _mm_set_ss(k)));
        const int32_t r = RoundViaMagic(f);
        SetArg(2, static_cast<uint32_t>(r / 10000));
        SetArg(3, static_cast<uint32_t>(r % 10000));
    } else {
        const int32_t x = Arg(2);
        const int32_t y = Arg(3);
        const int32_t combined = x * 10000 + y;
        float f = _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), combined));
        f = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(f), _mm_set_ss(scale)));
        f = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(f), _mm_set_ss(k)));
        As<FamilyFundsView>(entry)->SetFunds(static_cast<uint32_t>(RoundViaMagic(f)));
    }
    return kDefaultResult;
}

// Case 66: the frame's slot 26 (low byte) must be at least 4 (else throws 0x7c); its slot 30 gives four words w0..w3 (indices
// 0..3). w0 must not be negative (else throws 0x1a). When w1 >= -1001, w2 <= 0x3e9 and the object answers the interface query
// 0x5a69d3d5: the held object's slot 10 (w3, 1) gives a scale; the point w1 + (w2 - w1) * scale / 1000 is rounded and passed to
// slot 11 with (w0, 1).
uint32_t GenericSimCall::Case66()
{
    auto *const frame = As<ifaces::cTSTreeStackElem>(mFrame);
    if (frame->GetArgCount() < 4) Throw(0x7c);
    const int16_t w0 = static_cast<int16_t>(frame->GetArg(0));
    const int16_t w1 = static_cast<int16_t>(frame->GetArg(1));
    const int16_t w2 = static_cast<int16_t>(frame->GetArg(2));
    const int16_t w3 = static_cast<int16_t>(frame->GetArg(3));
    if (w0 < 0) Throw(0x1a);
    primX::HeldRef held;
    if (w1 >= -1001 && w2 <= 0x3e9) {
        if (As<ifaces::cTSObject>(mSelf)->QueryInterface(0x5a69d3d5u, &held.mObject)) {
            auto *const person = As<ifaces::cITSPerson>(held.mObject);
            const int32_t span = static_cast<int32_t>(w2) - static_cast<int32_t>(w1);
            const int32_t scaleInt = static_cast<int16_t>(person->GetPersonData(static_cast<int32_t>(w3), 1u));
            __m128 v = _mm_cvtsi32_ss(_mm_setzero_ps(), span);
            v = _mm_mul_ss(v, _mm_cvtsi32_ss(_mm_setzero_ps(), scaleInt));
            v = _mm_mul_ss(v, _mm_set_ss(0.001f)); // the float at 0xda20dc
            v = _mm_add_ss(v, _mm_cvtsi32_ss(_mm_setzero_ps(), static_cast<int32_t>(w1)));
            const int32_t r = RoundViaMagic(_mm_cvtss_f32(v));
            person->SetPersonData(static_cast<int32_t>(w0), static_cast<uint32_t>(r), 1u);
        }
    }
    return kDefaultResult;
}
