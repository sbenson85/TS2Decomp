#include "sg/cActiveAnimEvent.h"

#include "compgeom/ConvexMath.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIPath.h"
#include "misc/X87.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cEventHandler.h"
#include "sg/cEventKey.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <new>
#include <xmmintrin.h>
#include "ifaces/cIActiveAnim.h"

#pragma fenv_access(on) // the SSE steps follow MXCSR's rounding, and FmulStore's MXCSR changes stay where they are

// The constructor's code for the hook on 0xa09030 (cActiveAnimEvent.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimEvent_Constructor=??0cActiveAnimEvent@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kClassEventChannel = 0xbb426c5d, kIidEventChannel = 0xfb426c63;
constexpr uint32_t kClassEventKey = 0x3b427765, kIidEventKey = 0x5b42776d;
constexpr uint32_t kIidActiveAnimEvent = 0xc8ebff47;
// What Advance asks the owner's unknown for: the locomotion request's own face (class 0x9c1d008c; not declared yet,
// row CH-4), its slots 18 (the clip), 22 (the kind) and 33 (the event-key list) called raw; its vbtable row 2 is the
// request's cIChoreoRequest.
constexpr uint32_t kIidChoreoRequestLoco = 0xdc1d0085;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// The faces the class keeps as void * (its owner, cIActiveAnim slot 12; its keys and its channel), as the interfaces they
// are.
cIChoreoRequest *AsRequest(void *face) { return static_cast<cIChoreoRequest *>(face); }
cIEventChannel *AsChannel(void *face) { return static_cast<cIEventChannel *>(face); }
cIEventKey *AsKey(void *face) { return static_cast<cIEventKey *>(face); }

// An object of another class with virtual bases (the owner, the request, the handlers): its virtual base through the
// vbptr at +4, the row's offset relative to it.
void *VirtualBaseAt(void *target, int row)
{
    uint8_t *const vbptr = Bytes(target) + 4;
    return vbptr + (*reinterpret_cast<const int32_t *const *>(vbptr))[row];
}

// Counted through the object's own cIGZUnknown (vbtable row 1), as the image counts the owner, its request and the
// handlers.
cIGZUnknown *UnknownBase(void *target) { return static_cast<cIGZUnknown *>(VirtualBaseAt(target, 1)); }

// The static distances from a virtual base's place to the object (C++ has no cast from a virtual base to the class).
cActiveAnimEvent *FromFace(void *face) { return reinterpret_cast<cActiveAnimEvent *>(Bytes(face) - cActiveAnimEvent::kFace); }
cActiveAnimEvent *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimEvent *>(Bytes(unknown) - cActiveAnimEvent::kUnknown);
}

// A counted member (a void * the class releases through its own vtable) as the RZAutoRef it is.
RZAutoRef *Counted(void *&member) { return reinterpret_cast<RZAutoRef *>(&member); }

// GetClassObject into a counted member: the framework, the member cleared (null in every use here), then the call (its
// result is not checked).
void NewInstance(void **member, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const framework = GZCOM();
    Counted(*member)->Reset();
    framework->GetClassObject(classId, iid, member);
}

// ORIGINAL-BUG: 0xa09030 calls SetTime/SetValue on NewInstance()'s out-pointer without a null check.
void NewKey(void **member, uint32_t timeBits, int32_t value)
{
    NewInstance(member, kClassEventKey, kIidEventKey);
    AsKey(*member)->SetTime(std::bit_cast<float>(timeBits));
    AsKey(*member)->SetValue(value);
}

// MXCSR for one x87 step done on SSE: the flags cleared, the rounding `rc` (the x87's encoding is MXCSR's), FTZ and DAZ
// off (the x87 knows neither), the masks kept.
unsigned X87Csr(unsigned saved, unsigned rc) { return (saved & ~0xe07fu) | (rc << 13); }

// `fmul dword [m]; fstp dword`: st0 (a callee's x87 result, a double) times a float, rounded to the precision control,
// then stored as a float, both in the x87's rounding direction. At 24 bits the product is rounded once to 24 bits, its
// exponent kept: the double product is taken toward zero and made odd when inexact (round to odd, exact for the
// rounding that follows, 53 >= 24 + 2), then its significand rounded through a float. At 53 bits it is the double
// product (as the x87 rounds there). 64-bit precision is not modelled (taken as 53). Two NaNs: X87Pick.
__declspec(noinline) float FmulStore(double st, float m)
{
    const unsigned saved = _mm_getcsr();
    const unsigned rc = (x87::ControlWord() >> 10) & 3u;
    _mm_setcsr(X87Csr(saved, rc));
    const double factor = m;
    double product;
    if (std::isnan(st) && std::isnan(factor)) {
        product = nGZCompGeom::convex::X87Pick(st, factor);
    } else if (x87::SinglePrecision()) {
        // toward zero; in asm so the flags are read after the multiply (the compiler moves _mm_getcsr across it)
        unsigned towardZero = X87Csr(saved, 3), flags;
        double value = st;
        float mem = m;
        __asm {
            ldmxcsr towardZero
            movsd xmm0, value
            cvtss2sd xmm1, mem
            mulsd xmm0, xmm1
            movsd product, xmm0
            stmxcsr flags
        }
        const bool inexact = (flags & 0x20) != 0;
        _mm_setcsr(X87Csr(saved, rc));
        // (odd even when the product fell to zero: the x87's wider exponent keeps it a non-zero, for the store to round)
        if (inexact) product = std::bit_cast<double>(std::bit_cast<uint64_t>(product) | 1);
        if (product != 0.0 && std::isfinite(product)) {
            int exponent = 0;
            const double significand = std::frexp(product, &exponent);
            product = std::ldexp(double(float(significand)), exponent);
        }
    } else {
        product = st * factor;
    }
    const float stored = float(product);
    _mm_setcsr(saved);
    return stored;
}

// `fld1; fsubrp st(1)`: 1 - st0 on the x87, at its precision (x87::Rounded); MXCSR left as it was (the x87 step raises
// no SSE flag). A NaN st0 comes back, as the x87 leaves it.
__declspec(noinline) double OneMinus(double value)
{
    // in asm so MXCSR is saved and restored around the subtraction (the compiler moves _mm_getcsr across it)
    const double one = 1.0;
    double difference;
    unsigned saved;
    __asm {
        stmxcsr saved
        movsd xmm0, one
        subsd xmm0, value
        movsd difference, xmm0
        ldmxcsr saved
    }
    return x87::Rounded(difference);
}

// `subss`: a - b, its NaNs and its MXCSR flags the instruction's own (no comparison first: one would raise the
// denormal flag that subss leaves clear when the other operand is a signalling NaN).
float Subss(float a, float b) { return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b))); }
// `addss`: a + b with a the destination, so of two NaNs a's (a plain + lets the compiler swap the operands).
float Addss(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }

} // namespace

// 0xa0a560. The cIGZUnknown is reached through the cIActiveAnimEvent, as the image's factory does.
void *cActiveAnimEvent::Create()
{
    cActiveAnimEvent *const object = new cActiveAnimEvent;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimEvent *>(object));
}

// 0xa09030. The members are set in the initialisers; the unwind of a throw from the framework or a key releases the
// keys and the channel, then destroys the base.
cActiveAnimEvent::cActiveAnimEvent()
{
    try {
        NewInstance(&mChannel, kClassEventChannel, kIidEventChannel);
        NewKey(&mKeys[0], 0, 3);
        NewKey(&mKeys[1], 0, 6);
        NewKey(&mKeys[2], 0x4efffffe, 7); // 2147483392.0f
        NewKey(&mKeys[3], 0, -1);
    } catch (...) {
        for (int i = 3; i >= 0; --i) Counted(mKeys[i])->ReleaseUnguarded();
        Counted(mChannel)->ReleaseUnguarded();
        throw;
    }
}

// 0xa092b0.
cActiveAnimEvent::~cActiveAnimEvent() noexcept(false)
{
    Counted(mChannel)->Reset();
    for (void *&key : mKeys) Counted(key)->Reset();
    for (int i = 3; i >= 0; --i)
        if (mKeys[i]) AsKey(mKeys[i])->Release(); // cleared above unless its Release set it
    if (mChannel) AsChannel(mChannel)->Release();
}

// 0xa09540. The owner (face slot 12, counted, not checked for null) answers its animation (slot 34); without one only
// the start time and +0x58 are set. Otherwise: the animation's duration (slot 36) and event-key list (slot 16, else the
// class's own channel), the previous and the current time (owner slot 62), the owner's handler (slot 55, counted) and
// handler list (slot 28: its slot 56 the count). With a handler or a non-empty list, the keys crossed between the
// previous and the current time, played forwards or (owner rate, slot 49, below zero) backwards, are pushed onto the
// event key list, with the class's marker keys: +0x4c once when the owner first asks for it (slot 31), +0x48 when the
// play passes the owner's mark (slot 57, slot 59 the time), +0x44 at either end of the animation and +0x40 at the
// owner's end (slots 60, 63) when an end is pending. A key past the owner's limit (slot 41, a fraction of the duration,
// from the end when backwards) is skipped while that end is pending. The keys pushed are handed to the handler or to
// each listed handler as in UpdateFromRequest, then the list is cut back. Then the start time and +0x58 are set.
void cActiveAnimEvent::UpdateWithoutRequest(int32_t time)
{
    // The marks' "none" values: the forward play's and the backward play's.
    constexpr float kNoMarkForward = 2147483392.0f, kNoMarkBackward = -2147483392.0f;
    cIChoreoRequest *const owner = AsRequest(Owner());
    if (owner) UnknownBase(owner)->AddRef();
    try {
        cIAnimResource *const animation = static_cast<cIAnimResource *>(owner->Animation());
        if (!animation) {
            mStart = time;
            mOwnerValue = owner->LoopCount();
        } else {
            const float duration = animation->Word0AsFloat(); // st0, stored as a float
            cIEventChannel *list = AsChannel(animation->EventChannel());
            const float previous = mTime;
            mTime = owner->AnimTime(); // st0, stored as a float
            if (!list) list = AsChannel(mChannel);
            void *const handler = owner->EventHandler();
            if (handler) UnknownBase(handler)->AddRef();
            try {
                // The owner's node is the queue it was added to (cChoreoQueue::AddRequest): its attached handlers.
                cIChoreoQueue *const handlers = static_cast<cIChoreoQueue *>(owner->Node());
                const int32_t handlerCount = handlers->AttachedCount();
                if (handler || handlerCount > 0) {
                    const uint32_t firstKey = EventKeysCount();
                    const bool reverse = 0.0f > owner->Rate(); // st0
                    bool searched = false;
                    const bool started = owner->HasStarted();
                    int32_t index;
                    if (mSearched != uint8_t(started)) { // the flag read after the owner's slot 56
                        index = reverse ? int32_t(list->FirstAfter(previous, 0)) - 1
                                        : int32_t(list->FirstAtOrAfter(previous, 0));
                        searched = true;
                        mSearched = 1;
                    } else {
                        index = reverse ? int32_t(list->FirstAtOrAfter(previous, 0)) - 1
                                        : int32_t(list->FirstAfter(previous, 0));
                    }
                    float delta = Subss(mTime, previous);
                    // An end pending: none stored yet and the owner has one (slot 63 asked only when slot 60 answers).
                    const bool bounded = mEnd == kNoEnd && owner->IsDone() && owner->EndTick() != kNoEnd;
                    // fld1; fsubr (backwards); fmul: the owner's slot 41 (st0) times the duration, stored as a float.
                    const double fraction = owner->ProgressEnd();
                    const float limit = FmulStore(reverse ? OneMinus(fraction) : fraction, duration);
                    if (owner->StateWasSet() && !mStateKeyPushed) {
                        mStateKeyPushed = 1;
                        AsKey(mKeys[3])->SetTime(mTime);
                        EventKeysPushBack(static_cast<cIGZUnknown *>(mKeys[3]));
                    }
                    // The list's key i: its time (slot 11) and its push.
                    const auto keyTime = [&](int32_t i) {
                        return static_cast<cIEventKey *>(list->KeyAt(uint32_t(i)))->GetTime(); // st0, as a float
                    };
                    const auto pushKey = [&](int32_t i) {
                        EventKeysPushBack(static_cast<cIGZUnknown *>(list->KeyAt(uint32_t(i))));
                    };
                    const auto pushMember = [&](void *key) { EventKeysPushBack(static_cast<cIGZUnknown *>(key)); };
                    const auto pastLimit = [&] { return uint32_t(mOwnerValue) > 1; };
                    [&] {
                        if (!mSearched) return;
                        float mark = kNoMarkForward;
                        if (!mSyncMarkSet && owner->IsSynced()) {
                            mSyncMarkSet = 1;
                            mark = owner->SyncedStartTime(); // st0, stored as a float
                            AsKey(mKeys[2])->SetTime(mark);
                        }
                        if (reverse) {
                            delta = -delta;
                            if (!(previous > limit) && !pastLimit() && !searched) return;
                            if (mark == kNoMarkForward) mark = kNoMarkBackward;
                            const float now = mTime;
                            if (!(previous >= now)) {
                                // Wrapped: from the previous time down to the start, then from the end down to now.
                                delta = Addss(delta, duration);
                                const int32_t end = int32_t(list->FirstAtOrAfter(now, 0));
                                const bool markAhead = mTime > mark;
                                for (int32_t i = index; i >= 0; --i) {
                                    const float t = keyTime(i);
                                    if (markAhead && mark >= t) {
                                        pushMember(mKeys[2]);
                                        mark = kNoMarkBackward;
                                    }
                                    if (!bounded || pastLimit() || t >= limit) pushKey(i);
                                }
                                if (!(mark == kNoMarkBackward) && markAhead) {
                                    pushMember(mKeys[2]);
                                    mark = kNoMarkBackward;
                                }
                                if (!bounded || pastLimit() || 0.0f >= limit) {
                                    AsKey(mKeys[1])->SetTime(0.0f);
                                    pushMember(mKeys[1]);
                                }
                                const int32_t count = int32_t(list->Count());
                                for (int32_t i = count - 1; i >= end; --i) {
                                    const float t = keyTime(i);
                                    if (mark >= t) {
                                        pushMember(mKeys[2]);
                                        mark = kNoMarkBackward;
                                    }
                                    // Unlike the first pass's test, with an end pending a key is pushed only when
                                    // +0x58 is above 1 and the key is inside the limit (`&&`, not `||`): the image's
                                    // test, kept (whether intended is not known).
                                    if (!bounded || (pastLimit() && t >= limit)) pushKey(i);
                                }
                                if (!(mark == kNoMarkBackward)) pushMember(mKeys[2]);
                                return;
                            }
                            if (previous > now || searched) {
                                const int32_t end = int32_t(list->FirstAtOrAfter(now, 0));
                                for (int32_t i = index; i >= end; --i) {
                                    const float t = keyTime(i);
                                    if (mark >= t) {
                                        pushMember(mKeys[2]);
                                        mark = kNoMarkBackward;
                                    }
                                    if (!bounded || t >= limit) pushKey(i);
                                }
                            }
                            if (!(mark == kNoMarkBackward)) pushMember(mKeys[2]);
                            const float reached = mTime;
                            if (!(0.0f >= reached) || (bounded && !(0.0f >= limit)) || !(previous > reached)) return;
                            AsKey(mKeys[1])->SetTime(0.0f);
                            pushMember(mKeys[1]);
                            return;
                        }
                        if (!(limit > previous) && !pastLimit() && !searched) return;
                        const float now = mTime;
                        if (!(now >= previous)) {
                            // Wrapped: from the previous time up to the end, then from the start up to now.
                            delta = Addss(delta, duration);
                            const int32_t start = int32_t(list->FirstAfter(now, 0));
                            const bool markAhead = mark > mTime;
                            const int32_t count = int32_t(list->Count());
                            for (int32_t i = index; i < count; ++i) {
                                const float t = keyTime(i);
                                if (markAhead && t >= mark) {
                                    pushMember(mKeys[2]);
                                    mark = kNoMarkForward;
                                }
                                if (!bounded || pastLimit() || limit >= t) pushKey(i);
                            }
                            if (!(mark == kNoMarkForward) && markAhead) {
                                pushMember(mKeys[2]);
                                mark = kNoMarkForward;
                            }
                            if (!bounded || pastLimit() || limit >= duration) {
                                AsKey(mKeys[1])->SetTime(duration);
                                pushMember(mKeys[1]);
                            }
                            for (int32_t i = 0; i < start; ++i) {
                                const float t = keyTime(i);
                                if (t >= mark) {
                                    pushMember(mKeys[2]);
                                    mark = kNoMarkForward;
                                }
                                // As backwards: `&&` where the first pass has `||` (the image's test).
                                if (!bounded || (pastLimit() && limit >= t)) pushKey(i);
                            }
                            if (!(mark == kNoMarkForward)) pushMember(mKeys[2]);
                            return;
                        }
                        if (now > previous || searched) {
                            const int32_t end = int32_t(list->FirstAfter(now, uint32_t(index)));
                            for (int32_t i = index; i < end; ++i) {
                                const float t = keyTime(i);
                                if (t >= mark) {
                                    pushMember(mKeys[2]);
                                    mark = kNoMarkForward;
                                }
                                if (!bounded || limit >= t) pushKey(i);
                            }
                        }
                        if (!(mark == kNoMarkForward)) pushMember(mKeys[2]);
                        const float reached = mTime;
                        if (!(reached >= duration) || (bounded && !(limit >= duration)) || !(reached > previous)) return;
                        AsKey(mKeys[1])->SetTime(duration);
                        pushMember(mKeys[1]);
                    }();
                    if (bounded) {
                        mEnd = owner->EndTick();
                        const float at = owner->StateWasSet() ? mTime : limit;
                        AsKey(mKeys[0])->SetTime(at);
                        pushMember(mKeys[0]);
                    }
                    if (int32_t(EventKeysCount()) > int32_t(firstKey)) {
                        const int32_t elapsed = time - (mStart == kNoStart ? owner->StartTick() : mStart);
                        if (handler) {
                            auto *const keys = static_cast<cIEventKeyList *>(EventKeyList());
                            static_cast<cIEventHandler *>(handler)->HandleEvents(
                                time, elapsed, mTime, delta, duration, reverse, keys, static_cast<int32_t>(firstKey), owner);
                        } else {
                            void *current = nullptr;
                            try {
                                for (int32_t i = 0; i < handlerCount; ++i) {
                                    void *const next = handlers->AttachedAtConst(i);
                                    if (next != current) {
                                        void *const old = current;
                                        if (next) UnknownBase(next)->AddRef();
                                        current = next;
                                        if (old) UnknownBase(old)->Release();
                                    }
                                    if (current) {
                                        auto *const keys = static_cast<cIEventKeyList *>(EventKeyList());
                                        static_cast<cIEventHandler *>(current)->HandleEvents(
                                            time, elapsed, mTime, delta, duration, reverse, keys,
                                            static_cast<int32_t>(firstKey), owner);
                                    }
                                }
                            } catch (...) {
                                RZAutoRef{current}.ReleaseVirtualBase();
                                throw;
                            }
                            if (current) UnknownBase(current)->Release();
                        }
                        EventKeysEraseFrom(firstKey);
                    }
                }
                mStart = time;
                mOwnerValue = owner->LoopCount();
            } catch (...) {
                RZAutoRef{handler}.ReleaseVirtualBase();
                throw;
            }
            if (handler) UnknownBase(handler)->Release();
        }
    } catch (...) {
        RZAutoRef{owner}.ReleaseVirtualBase();
        throw;
    }
    if (owner) UnknownBase(owner)->Release();
}

// 0xa0a150. The request answers its kind (slot 22), its clip (slot 18) and its event-key list (slot 33); the owner is
// the request's virtual base (row 2). Without a clip, with kind 1, without a list or with an empty one (its slot 13),
// only the start time and +0x58 are set. Otherwise: the clip's speed (slot 22) and the previous time, the current time
// from the owner (slot 62), the owner's handler (slot 55, counted) and handler list (slot 28: its slot 56 the count).
// With a handler or a non-empty list, the event keys crossed between the previous and the current time are pushed onto
// the event key list and handed, from the count it had (k0), to the handler or to each listed handler in turn; the
// list is then cut back to k0. Then the start time and +0x58 are set and the handler released.
void cActiveAnimEvent::UpdateFromRequest(int32_t time, void *request)
{
    // The request's cIChoreoRequest (its vbtable row 2), found again for each use as the image does.
    const auto requestOwner = [request] { return AsRequest(VirtualBaseAt(request, 2)); };
    auto *const loco = static_cast<cIChoreoRequestLoco *>(request);
    const int32_t kind = static_cast<int32_t>(loco->LocoState());
    void *const clip = loco->Path();
    cIEventChannel *const list = AsChannel(loco->ObjectCC());
    if (!clip || kind == 1 || !list || !list->Count()) {
        mStart = time;
        mOwnerValue = requestOwner()->LoopCount();
        return;
    }
    const float speed = static_cast<float>(static_cast<ifaces::cIPath *>(clip)->Length()); // st0, stored as a float
    const float previous = mTime;                 // read after the clip's slot 22
    mTime = requestOwner()->AnimTime(); // st0, stored as a float
    void *const handler = requestOwner()->EventHandler();
    if (handler) UnknownBase(handler)->AddRef();
    try {
        // The owner's node is the queue it was added to (cChoreoQueue::AddRequest): its attached handlers.
        cIChoreoQueue *const handlers =
            static_cast<cIChoreoQueue *>(requestOwner()->Node());
        const int32_t handlerCount = handlers->AttachedCount();
        if (handler || handlerCount > 0) {
            const uint32_t firstKey = EventKeysCount();
            bool searched = false;
            const bool started = requestOwner()->HasStarted();
            int32_t index;
            if (mSearched != uint8_t(started)) { // the flag read after the owner's slot 56
                index = int32_t(list->FirstAtOrAfter(previous, 0));
                mSearched = 1;
                searched = true;
            } else {
                index = int32_t(list->FirstAfter(previous, 0));
            }
            const float delta = Subss(mTime, previous); // the current time read again
            // fmul: the owner's ProgressEnd() times the clip's speed, stored as a float.
            const float limit = FmulStore(requestOwner()->ProgressEnd(), speed);
            if (mSearched && (delta > 0.0f || searched)) {
                const int32_t end = int32_t(list->FirstAfter(mTime, uint32_t(index)));
                for (; index < end; ++index) {
                    cIEventKey *const key = static_cast<cIEventKey *>(list->KeyAt(uint32_t(index)));
                    const float keyTime = key->GetTime(); // st0, as a float
                    if (limit >= keyTime) {
                        EventKeysPushBack(static_cast<cIGZUnknown *>(list->KeyAt(uint32_t(index))));
                    }
                }
            }
            if (int32_t(EventKeysCount()) > int32_t(firstKey)) {
                const int32_t elapsed =
                    time - (mStart == kNoStart ? requestOwner()->StartTick() : mStart); // the owner
                if (handler) {
                    cIChoreoRequest *const owner = requestOwner();
                    auto *const keys = static_cast<cIEventKeyList *>(EventKeyList());
                    static_cast<cIEventHandler *>(handler)->HandleEvents(
                        time, elapsed, mTime, delta, speed, false, keys, static_cast<int32_t>(firstKey), owner);
                } else {
                    void *current = nullptr;
                    try {
                        for (int32_t i = 0; i < handlerCount; ++i) {
                            void *const next = handlers->AttachedAtConst(i);
                            if (next != current) {
                                void *const old = current;
                                if (next) UnknownBase(next)->AddRef();
                                current = next;
                                if (old) UnknownBase(old)->Release();
                            }
                            if (current) {
                                cIChoreoRequest *const owner = requestOwner();
                                auto *const keys = static_cast<cIEventKeyList *>(EventKeyList());
                                static_cast<cIEventHandler *>(current)->HandleEvents(
                                    time, elapsed, mTime, delta, speed, false, keys, static_cast<int32_t>(firstKey),
                                    owner);
                            }
                        }
                    } catch (...) {
                        RZAutoRef{current}.ReleaseVirtualBase();
                        throw;
                    }
                    if (current) UnknownBase(current)->Release();
                }
                EventKeysEraseFrom(firstKey);
            }
        }
        mStart = time;
        mOwnerValue = requestOwner()->LoopCount();
    } catch (...) {
        RZAutoRef{handler}.ReleaseVirtualBase();
        throw;
    }
    if (handler) UnknownBase(handler)->Release();
}

// 0xa09440.
uint32_t cActiveAnimEvent::Advance(int32_t time)
{
    cIChoreoRequest *const owner = AsRequest(Owner());
    if (owner) UnknownBase(owner)->AddRef();
    try {
        if (owner && !owner->IsCancelled()) {
            owner->Update(time);
            void *request = nullptr;
            try {
                const bool found = static_cast<cIGZUnknown *>(owner)->QueryInterface(kIidChoreoRequestLoco, &request);
                if (found)
                    UpdateFromRequest(time, request);
                else
                    UpdateWithoutRequest(time);
            } catch (...) {
                RZAutoRef{request}.ReleaseVirtualBase();
                throw;
            }
            if (request) UnknownBase(request)->Release();
        } else {
            mStart = time;
        }
    } catch (...) {
        RZAutoRef{owner}.ReleaseVirtualBase();
        throw;
    }
    if (owner) UnknownBase(owner)->Release();
    return 0;
}

// 0xa0a6f0.
void cActiveAnimEvent::AddTime(int32_t delta)
{
    if (mStart != kNoStart) mStart += delta;
    if (mEnd != kNoEnd) mEnd += delta;
    cActiveAnim::AddTime(delta); // the image jumps to the base face's slot 1 (shared 0x300a0, `ret 4`): nothing
}

// 0xa0a5f0.
void cActiveAnimEvent::Update()
{
    cIChoreoRequest *const owner = AsRequest(Owner());
    mTime = owner->AnimTime(); // st0, stored as a float
    mOwnerValue = owner->LoopCount();
}

// 0xa0a650.
bool cActiveAnimEvent::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidActiveAnimEvent) return cActiveAnim::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimEvent *>(this);
    AddRef();
    return true;
}

// ---- the adapters ----
void __fastcall cActiveAnimEventAdapters::Destruct(cActiveAnimEvent *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimEvent::~cActiveAnimEvent();
}

// 0xa093e0. Destruct, then the flag 1 frees the object (sized delete, 0x78).
cActiveAnimEvent *__fastcall cActiveAnimEventAdapters::DeletingDestructor(cActiveAnimEvent *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimEvent::~cActiveAnimEvent();
    if (flags & 1) ::operator delete(self, cActiveAnimEvent::kSize);
    return self;
}
void __fastcall cActiveAnimEventAdapters::UpdateFromRequest(cActiveAnimEvent *self, void *, int32_t time, void *request)
{
    [[msvc::forceinline_calls]] self->cActiveAnimEvent::UpdateFromRequest(time, request);
}
void __fastcall cActiveAnimEventAdapters::UpdateWithoutRequest(cActiveAnimEvent *self, void *, int32_t time)
{
    [[msvc::forceinline_calls]] self->cActiveAnimEvent::UpdateWithoutRequest(time);
}
uint32_t __fastcall cActiveAnimEventAdapters::Advance(void *face, void *, int32_t time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimEvent::Advance(time);
}
void __fastcall cActiveAnimEventAdapters::AddTime(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimEvent::AddTime(delta);
}
void __fastcall cActiveAnimEventAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimEvent::Update();
}
bool __fastcall cActiveAnimEventAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimEvent::QueryInterface(riid, ppv);
}

} // namespace nGZSceneDBAnim
