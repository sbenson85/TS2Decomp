// nGZSceneDBAnim::cBlendFunction2: the curve's queries (lane 261119b, row AN-3e). Every piece is reached through the
// face's own slots 30 (count) and 27 (piece i), virtual calls (the vbtable re-read on each, as the original's); a
// piece's floats come back either as an fstp to a float (its interface's float slots) or as st0 itself carried into x87
// arithmetic (bf2's *Kept), as the original uses each.
#include "sg/cBlendFunction2Detail.h"

namespace nGZSceneDBAnim {

using namespace bf2;

namespace {

constexpr uint32_t kSentinelBits = 0x4efffffe; // "no end": 2147483520.0f (0xdb1404)
constexpr float kAmountEpsilon = 1e-6f;         // 0xdb13d0
constexpr double kSolvedLow = -0.01, kSolvedHigh = 0.01; // 0xdd8220, 0xdb39b0

float Sentinel() { return std::bit_cast<float>(kSentinelBits); }

// A piece's D halved and added to (or taken from) a float, on the x87, stored back to a float.
float AddHalf(double d, float to)
{
    uber::X87Rounding rounding;
    return ToFloat(uber::X87Add(X87Half(d), double(to)));
}
float TakeHalf(double d, float from)
{
    uber::X87Rounding rounding;
    return ToFloat(X87SubR(X87Half(d), double(from)));
}
// fld a; fadd b: st0 as it is.
double X87Sum(float a, float b)
{
    uber::X87Rounding rounding;
    return uber::X87Add(double(a), double(b));
}

} // namespace

// 0xa1e450 (after its vtordisp thunk 0xa1e43d, in one function): the fade in's length, the first piece's D when it is
// a fade in, plus half the second's when that is an overlap; 0 without a leading fade in.
float cBlendFunction2::FadeIn()
{
    const uint32_t count = Count();
    if (count == 0) return 0.0f;
    cIBlendInterval *const first = GetPiece(0);
    if (first->Mode() != 0) return 0.0f;
    float length = first->Duration();
    if (count > 1) {
        cIBlendInterval *const next = GetPiece(1);
        if (next->Mode() == 3) length = AddHalf(DurationKept(next), length);
    }
    return length;
}

// 0xa1e4f0 (after its vtordisp thunk 0xa1e4e3, in one function): the start plus the fade in (slot 15), st0 as left.
double cBlendFunction2::FadeInEnd()
{
    const float fadeIn = FadeIn();
    return X87Sum(mStart, fadeIn);
}

// The first piece (unsigned index, through the slots) with `mode`, or null.
cIBlendInterval *cBlendFunction2::FirstWithMode(uint32_t mode)
{
    const uint32_t count = Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIBlendInterval *const piece = GetPiece(i);
        if (piece->Mode() == mode) return piece;
    }
    return nullptr;
}

// 0xa1e520: the first piece whose mode is `mode` (the vector's begin re-read for each test and for the result), or
// null; the count is signed.
cIBlendInterval *cBlendFunction2::FindMode(uint32_t mode)
{
    const int32_t count = int32_t(Count());
    IntervalVector &pieces = mPieces;
    for (int32_t i = 0; i < count; ++i) {
        if (pieces.data()[i]->Mode() == mode) return pieces.data()[i].Get();
    }
    return nullptr;
}

// 0xa1e580 (after its vtordisp thunk 0xa1e573, in one function): the first fade out's D, plus half the piece before it
// when that is an overlap; 0 without a fade out.
float cBlendFunction2::FadeOut()
{
    const uint32_t count = Count();
    uint32_t i = 0;
    cIBlendInterval *piece = nullptr;
    for (; i < count; ++i) {
        piece = GetPiece(i);
        if (piece->Mode() == 2) break;
    }
    if (i >= count) return 0.0f;
    float length = piece->Duration();
    if (i != 0) {
        cIBlendInterval *const before = GetPiece(i - 1);
        if (before->Mode() == 3) length = AddHalf(DurationKept(before), length);
    }
    return length;
}

// 0xa1e630: where the fade out starts: the start plus the pieces' D before the first fade out, less half an overlap
// just before it (each D read before its mode). Without a fade out, the start plus every D.
float cBlendFunction2::FadeOutStart()
{
    float at = mStart;
    const uint32_t count = Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIBlendInterval *const piece = GetPiece(i);
        const float d = piece->Duration();
        if (piece->Mode() == 2) {
            if (i == 0) return at;
            cIBlendInterval *const before = GetPiece(i - 1);
            if (before->Mode() == 3) at = TakeHalf(DurationKept(before), at);
            return at;
        }
        at = Add(d, at);
    }
    return at;
}

// 0xa1e710: the sum of the pieces' D; the sentinel as soon as one D is it (ucomiss: a NaN is not).
float cBlendFunction2::Length()
{
    float sum = 0.0f;
    const uint32_t count = Count();
    for (uint32_t i = 0; i < count; ++i) {
        const float d = GetPiece(i)->Duration();
        if (d == Sentinel()) return Sentinel();
        sum = Add(d, sum);
    }
    return sum;
}

// 0xa1e7a0 (after its vtordisp thunk 0xa1e791, in one function): the start plus the length (slot 14, called again
// for the sum), st0 as left; the sentinel when the length is it.
double cBlendFunction2::End()
{
    if (Length() == Sentinel()) return Sentinel();
    const float length = Length();
    return X87Sum(mStart, length);
}

// 0xa1e800 (after its vtordisp thunk 0xa1e7f4, in one function): the last piece's B, or 0.
float cBlendFunction2::LastEnd()
{
    const uint32_t count = Count();
    if (count == 0) return 0.0f;
    return Stored(EndKept(GetPiece(count - 1)));
}

// 0xa1e8b0: from piece `start`, the index of the piece time t (taken from each D in turn) falls in: the one before the
// first at which t is at or below 0 (comiss 0, t; a NaN goes on), else the last; the counts are signed.
int32_t cBlendFunction2::IndexAt(float t, int32_t start)
{
    const int32_t count = int32_t(Count());
    int32_t i = start;
    if (i >= count) return count - 1;
    do {
        if (0.0f >= t) return i - 1;
        const double d = DurationKept(GetPiece(i));
        {
            uber::X87Rounding rounding;
            t = ToFloat(X87SubR(d, double(t)));
        }
        ++i;
    } while (i < count);
    return count - 1;
}

// 0xa1e920: the index of `piece` in the vector (read once), or -1; the count is signed.
int32_t cBlendFunction2::IndexOf(cIBlendInterval *piece)
{
    const int32_t count = int32_t(Count());
    if (count <= 0) return -1;
    const IntervalRef *const pieces = mPieces.data();
    for (int32_t i = 0; i < count; ++i) {
        if (pieces[i].Get() == piece) return i;
    }
    return -1;
}

// 0xa1f1f0 (after its vtordisp thunk 0xa1f1df, in one function): the first mode 4 piece's D (its slot as a tail call,
// st0 as it leaves it), or 0.
double cBlendFunction2::Mode4Duration()
{
    cIBlendInterval *const piece = FirstWithMode(4);
    return piece ? DurationKept(piece) : 0.0;
}

// 0xa1f2b0 (after its vtordisp thunk 0xa1f2a7, in one function): the same for mode 5.
double cBlendFunction2::Mode5Duration()
{
    cIBlendInterval *const piece = FirstWithMode(5);
    return piece ? DurationKept(piece) : 0.0;
}

// 0xa1f310 (after its vtordisp thunk 0xa1f308, in one function): the first mode 5 piece's A, or 0.
double cBlendFunction2::Mode5Start()
{
    cIBlendInterval *const piece = FirstWithMode(5);
    return piece ? StartKept(piece) : 0.0;
}

// 0xa1f600 (after its vtordisp thunk 0xa1f5ee, in one function): the first piece's A, or 0 (the count signed).
float cBlendFunction2::FirstStart()
{
    if (int32_t(Count()) <= 0) return 0.0f;
    return Stored(StartKept(GetPiece(0)));
}

// 0xa1f650: the largest A of the hold and fade out pieces and B of the fade in and hold pieces, at least 0 (maxss
// with the new value first: a NaN one is dropped).
float cBlendFunction2::Peak()
{
    float peak = 0.0f;
    const uint32_t count = Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIBlendInterval *const piece = GetPiece(i);
        const uint32_t mode = piece->Mode();
        if (mode == 1 || mode == 2) peak = MaxS(piece->Start(), peak);
        if (mode == 1 || mode == 0) peak = MaxS(piece->End(), peak);
    }
    return peak;
}

// 0xa1f8f0: the curve's value at time t: t less the start, walked through the pieces' D (stopping at the first D
// past it; the last piece's D is not taken), then that piece's Evaluate. 0 without pieces.
float cBlendFunction2::Evaluate(float t)
{
    float local = Sub(t, mStart);
    const uint32_t count = Count();
    if (count == 0) return 0.0f;
    cIBlendInterval *piece = nullptr;
    for (uint32_t i = 0; i < count; ++i) {
        piece = GetPiece(i);
        const float d = piece->Duration();
        if (d > local) break;
        if (i < count - 1) local = Sub(local, d);
    }
    return Stored(EvaluateKept(piece, local));
}

// 0xa1eee0: the curve's integral from `from` to `to` (each made relative to the start (slot 10) and clamped to
// [0, length (slot 14)]), summed over the pieces while the upper end is past 0, each piece's integral (st0) added on
// the x87; the sum's sign flipped when negative (xorps). 0 when from is at or past to (comiss; a NaN goes on).
float cBlendFunction2::Integral(float from, float to)
{
    if (from >= to) return 0.0f;
    const float start = GetStart();
    const float length = Length();
    float lower = MinS(length, MaxS(0.0f, Sub(from, start)));
    float upper = MinS(length, MaxS(0.0f, Sub(to, start)));
    float sum = 0.0f;
    const uint32_t count = Count();
    for (uint32_t i = 0; i < count && upper > 0.0f; ++i) {
        cIBlendInterval *const piece = GetPiece(i);
        const double part = IntegralKept(piece, lower, upper);
        {
            uber::X87Rounding rounding;
            sum = ToFloat(uber::X87Add(part, double(sum)));
        }
        const float d = piece->Duration();
        lower = Sub(lower, d);
        upper = Sub(upper, d);
    }
    if (0.0f > sum) sum = FlipSign(sum);
    return sum;
}

// 0xa1f710: from time t, the time at which the curve's integral has grown by `amount`, into *at; true when the amount
// is used up (within 0.01 either side, in double).
//   - t past the end (relative to the start (slot 10), at least 0, against the length (slot 14)), no pieces, or an
//     amount at most 1e-6: *at = t, true when the amount is at most 1e-6 (a NaN too: comiss, setbe).
//   - else the piece t falls in (the last when past them all), the start moved past the D before it; then each piece's
//     Solve (slot 12) from the local time (0 after the first) while the amount left is above 1e-6, its time added on.
// The piece's Solve gets a local for its time (t's own argument word: holding t, then the last D read, until it
// writes it), not `at`; the time it leaves there is added to the start.
bool cBlendFunction2::Solve(float t, float amount, float *at)
{
    float where = GetStart();
    float local = MaxS(0.0f, Sub(t, where));
    const uint32_t count = Count();
    const float total = Length();
    if (local >= total || count == 0 || kAmountEpsilon >= amount) {
        *at = t;
        return !(amount > kAmountEpsilon);
    }
    float time = t;
    uint32_t i = 0;
    while (i < count) {
        const float d = GetPiece(i)->Duration();
        time = d;
        if (d >= local) break;
        local = Sub(local, d);
        where = Add(d, where);
        ++i;
    }
    if (amount > kAmountEpsilon) {
        uint32_t j = i == count ? i - 1 : i;
        while (j < count) {
            const float rest = SolveStored(GetPiece(j), local, amount, &time);
            where = Add(time, where);
            local = 0.0f;
            ++j;
            amount = rest;
            if (!(amount > kAmountEpsilon)) break;
        }
    }
    *at = where;
    return double(amount) > kSolvedLow && kSolvedHigh > double(amount);
}

} // namespace nGZSceneDBAnim
