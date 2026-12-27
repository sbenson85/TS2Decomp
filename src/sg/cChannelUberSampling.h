#pragma once
// What the Uber channels' samplers share (sg/cChannelUberSamplers.cpp, sg/cChannelUberSamplerQ.cpp; lanes 261117s and
// 261118c): the slot types, the x87 operations they model in double, the "V" reference release and the keyed check.
#include "compgeom/CompGeom.h"
#include "compgeom/ConvexMath.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "misc/X87.h"

#include <cmath>
#include <cstdint>
#include <xmmintrin.h>
#include "ifaces/cIGZPersistSerializable2.h"
#include "ifaces/cIChannelData.h"
#include "ifaces/cIChoreoRequest.h"

// The x87 operations' doubles are computed under a rounding mode set here: keep the compiler from moving or folding
// floating-point work across the MXCSR writes (in every file that includes this one).
#pragma fenv_access(on)

namespace nGZSceneDBAnim::uber {

using PtrFn = void *(__thiscall *)(void *);
using FloatFn = float(__thiscall *)(void *);
using DoubleFn = double(__thiscall *)(void *);
using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);

constexpr uint32_t kSecondSourceIid = 0x7b007916u; // asked of the object ref20_'s slot 6 returns

// minss a, b: b when either is a NaN.
inline float MinS(float a, float b) { return a < b ? a : b; }

// SSE rounds the way the x87 does while one lives: the x87 control word's rounding control (bits 10-11) has MXCSR's
// encoding (bits 13-14).
class X87Rounding {
public:
    X87Rounding() : saved_(_mm_getcsr())
    {
        const unsigned rc = (x87::ControlWord() >> 10) & 3u;
        _mm_setcsr((saved_ & ~0x6000u) | (rc << 13));
    }
    ~X87Rounding() { _mm_setcsr(saved_); }
    X87Rounding(const X87Rounding &) = delete;
    X87Rounding &operator=(const X87Rounding &) = delete;

private:
    unsigned saved_;
};

// One x87 result (computed in double under X87Rounding) at the thread's precision: at 24-bit the significand rounded
// to 24 bits in the same direction, the exponent kept (no float overflow or denormal yet, as on the x87).
inline double X87Result(double v)
{
    if (!x87::SinglePrecision() || v == 0.0 || !std::isfinite(v)) return v;
    int exponent = 0;
    const double significand = std::frexp(v, &exponent);
    return std::ldexp(static_cast<double>(static_cast<float>(significand)), exponent);
}

// Two NaN operands: the x87 keeps the one with the larger significand, the positive one on a tie (X87Pick; lane
// 261117s's test confirms the tie rule with both operand orders); SSE would keep the first.
inline bool BothNaN(double a, double b) { return std::isnan(a) && std::isnan(b); }
inline double X87Add(double st, double m)
{
    return BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : X87Result(st + m);
}
inline double X87Div(double st, double m)
{
    return BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : X87Result(st / m);
}

// Typed caller views for the unidentified Uber channel receivers (exact Win32 vtable slot order).
class cIKeyedSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual cIGZUnknown *SecondSource() = 0;                                                       // slot 6
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual bool SampleQuat(float key, const void *keyField, float *angles, float *quat) = 0;      // slot 17
    virtual bool Accepts(float key, const void *keyField, void *data) = 0;                         // slot 18
    virtual const char *GetName() = 0;                                                             // slot 19
};

class cISecondSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0;
    virtual double ExtraAngle() = 0;                                                               // slot 37
};

class cITimeSourceView {
public:
    virtual bool SampleAt(uint32_t time) = 0;                                                      // slot 0
    virtual bool SampleAtAlt(uint32_t time) = 0;                                                   // slot 1
};

class cIRigidProviderView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0; virtual void UnidentifiedSlot45() = 0; virtual void UnidentifiedSlot46() = 0; virtual void UnidentifiedSlot47() = 0;
    virtual void UnidentifiedSlot48() = 0; virtual void UnidentifiedSlot49() = 0; virtual void UnidentifiedSlot50() = 0; virtual void UnidentifiedSlot51() = 0;
    virtual void UnidentifiedSlot52() = 0; virtual void UnidentifiedSlot53() = 0;
    virtual nGZCompGeom::RigidTransform3 *GetRigidTransform(nGZCompGeom::RigidTransform3 *out) = 0; // slot 54
};

class cIScaleSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0; virtual void UnidentifiedSlot45() = 0; virtual void UnidentifiedSlot46() = 0; virtual void UnidentifiedSlot47() = 0;
    virtual void UnidentifiedSlot48() = 0; virtual void UnidentifiedSlot49() = 0; virtual void UnidentifiedSlot50() = 0; virtual void UnidentifiedSlot51() = 0;
    virtual void UnidentifiedSlot52() = 0; virtual void UnidentifiedSlot53() = 0; virtual void UnidentifiedSlot54() = 0; virtual void UnidentifiedSlot55() = 0;
    virtual void UnidentifiedSlot56() = 0; virtual void UnidentifiedSlot57() = 0; virtual void UnidentifiedSlot58() = 0; virtual void UnidentifiedSlot59() = 0;
    virtual void UnidentifiedSlot60() = 0; virtual void UnidentifiedSlot61() = 0; virtual void UnidentifiedSlot62() = 0; virtual void UnidentifiedSlot63() = 0;
    virtual void UnidentifiedSlot64() = 0; virtual void UnidentifiedSlot65() = 0; virtual void UnidentifiedSlot66() = 0;
    virtual double ScaleBase() = 0;                                                                // slot 67
};

class cISecondRotationView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0;
    virtual float Angle1() = 0;                                                                    // slot 19
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0;
    virtual int32_t Kind() = 0;                                                                    // slot 22
    virtual void UnidentifiedSlot23() = 0; virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0; virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0;
    virtual void UnidentifiedSlot31() = 0; virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0;
    virtual const float *Offset() = 0;                                                             // slot 35
    virtual float Angle2() = 0;                                                                    // slot 36
};

class cIBlendHolderSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void *Owner() = 0;                                                                     // slot 1
};

class cIBlendHolderOwnerView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0;
    virtual cIGZUnknown *Holder() = 0;                                                             // slot 18
};

class cIBlendPoseHolderView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0;
    virtual void *Pose() = 0;                                                                      // slot 34
};

// The context's slot 62 key, then the keyed object's slot 18 with it, the key field and the data object; the keyed
// object's vtable is read before the context is asked.
inline bool Accepts(void *keyed, ifaces::cIChoreoRequest *context, const void *keyField, void *data)
{
    auto *const source = static_cast<cIKeyedSourceView *>(keyed);
    const float key = context->AnimTime();
    return source->Accepts(key, keyField, data);
}

// Release (slot 2) of a "V" reference: the interface at (object + 4) + vbtable[1]. Also when a slot call throws.
struct HeldV {
    void *object = nullptr;
    HeldV() = default;
    HeldV(const HeldV &) = delete;
    HeldV &operator=(const HeldV &) = delete;
    ~HeldV()
    {
        if (object == nullptr) return;
        uint8_t *const base = static_cast<uint8_t *>(object) + 4;
        const int32_t *vbtable = *reinterpret_cast<int32_t *const *>(base);
        As<ifaces::cIGZPersistSerializable2>(base + vbtable[1])->Release();
    }
};

} // namespace nGZSceneDBAnim::uber
