// nGZSceneDBAnim::cBlendFunction2: life, the cIGZUnknown, the piece list and persistence (lane 261119b, row AN-3e;
// real C++ inheritance since lane 261123c).
#include "sg/cBlendFunction2Detail.h"

#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/StaticGetters.h"

#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cBlendFunction2_Constructor=??0cBlendFunction2@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using namespace bf2;

namespace {

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kClassBlendFunction2 = 0x8b969d64; // the type word Write puts first
constexpr uint32_t kClassBlendInterval = 0x4b96aa16, kIidBlendInterval = 0x4b96aa0d;

} // namespace

// The framework is fetched before the (always empty) slot is cleared; the result of GetClassObject is not checked.
void bf2::NewPiece(cBlendFunction2::IntervalRef &ref)
{
    cIGZCOM *const com = GZCOM();
    ref.Reset();
    com->GetClassObject(kClassBlendInterval, kIidBlendInterval, reinterpret_cast<void **>(ref.Address()));
}

// 0xa1e270 (the compiler writes the vbptrs, the interfaces' tables and then the class's, the vtordisps, then the
// members).
cBlendFunction2::cBlendFunction2() : mRefCount(0), mPieces(), mWord(0), mStart(0.0f) {}

// 0xa1e320. The pieces are erased by our Clear, called directly (not through a slot), then the vector freed.
cBlendFunction2::~cBlendFunction2() noexcept(false)
{
    cBlendFunction2::Clear();
}

// 0xa1e850.
cIGZUnknown *__cdecl cBlendFunction2::Create()
{
    return new cBlendFunction2;
}

// 0xa1f250 (after its vtordisp thunk 0xa1f248, in one function). The image also answers null for an object at 0 (the
// cIGZUnknown at 0x24); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cBlendFunction2::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIBlendFunction2::kIid) *ppv = static_cast<cIBlendFunction2 *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9f57f0 (the image's, shared).
uint32_t cBlendFunction2::AddRef() { return ++mRefCount; }

// 0x9f61b0 (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cBlendFunction2::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0xa1f5c0 (after its vtordisp thunk 0xa1f5b4, in one function).
void cBlendFunction2::SetWord(uint32_t word) { mWord = word; }
void cBlendFunction2::SetStart(float start) { mStart = start; }                         // 0xa1f5e0 (shared)
uint32_t cBlendFunction2::GetWord() { return mWord; }                                   // 0x242060 (shared)
float cBlendFunction2::GetStart() { return mStart; }                                    // 0xa0be70 (shared)
cIBlendInterval *cBlendFunction2::GetPiece(uint32_t index) { return mPieces.data()[index].Get(); } // not checked
uint32_t cBlendFunction2::Count() { return uint32_t(mPieces.size()); }

// 0xa1e3a0. A counted copy of the piece is pushed (the vector's own reallocation when full), then dropped.
void cBlendFunction2::PushBack(cIBlendInterval *piece)
{
    const IntervalRef local(piece);
    mPieces.push_back(local);
}

// 0xa1ee50. As PushBack, at `index` (not checked).
void cBlendFunction2::Insert(cIBlendInterval *piece, uint32_t index)
{
    const IntervalRef local(piece);
    mPieces.emplace(mPieces.begin() + index, local);
}

// 0xa1f3c0. The pieces after `index` (not checked) are assigned down one, the last released.
void cBlendFunction2::Erase(uint32_t index)
{
    mPieces.erase(mPieces.begin() + index);
}

// 0xa1f370. Erases from the last piece to the first (the count read once, as a signed index), through slot 7.
void cBlendFunction2::Clear()
{
    const int32_t count = int32_t(Count());
    for (int32_t i = count - 1; i >= 0; --i) Erase(uint32_t(i));
}

// 0xa1f060. The type word and the version are read and not checked; the word, the start (straight into its field)
// and the count; then per piece its mode and A, B, D (one local each for the integers and the floats, so a read that
// stores nothing leaves the previous value), pushed through slot 5. Every read's result is ignored; true.
bool cBlendFunction2::Read(void *stream)
{
    ifaces::cIGZIStream *const in = static_cast<ifaces::cIGZIStream *>(stream);
    uint32_t type = 0, version = 0, count = 0;
    int32_t word = 0;
    float value = 0.0f;
    in->GetUint32(&type);
    in->GetUint32(&version);
    in->GetSint32(&word);
    mWord = uint32_t(word);
    in->GetFloat32(&mStart);
    in->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        IntervalRef ref;
        NewPiece(ref);
        cIBlendInterval *const piece = ref.Get();
        in->GetSint32(&word);
        piece->SetMode(uint32_t(word));
        in->GetFloat32(&value);
        piece->SetStart(value);
        in->GetFloat32(&value);
        piece->SetEnd(value);
        in->GetFloat32(&value);
        piece->SetDuration(value);
        PushBack(ref.Get());
    }
    return true;
}

// 0xa1f4a0 (after its vtordisp thunk 0xa1f48c, in one function). Version 1: the type word, the version, the word, the
// start, the count, then per piece (the count re-read after each) its mode and A, B, D. Results ignored; true.
bool cBlendFunction2::Write(void *stream)
{
    ifaces::cIGZOStream *const out = static_cast<ifaces::cIGZOStream *>(stream);
    out->SetUint32(kClassBlendFunction2);
    out->SetUint32(1);
    out->SetSint32(int32_t(mWord));
    out->SetFloat32(mStart);
    out->SetSint32(int32_t(Count()));
    if (Count() == 0) return true;
    uint32_t i = 0;
    do {
        cIBlendInterval *const piece = GetPiece(i);
        out->SetSint32(int32_t(piece->Mode()));
        out->SetFloat32(piece->Start());
        out->SetFloat32(piece->End());
        out->SetFloat32(piece->Duration());
        ++i;
    } while (i < Count());
    return true;
}

// ---- the hooks' adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cBlendFunction2 *FromPlace(void *at, int32_t offset) { return reinterpret_cast<cBlendFunction2 *>(Bytes(at) - offset); }
cBlendFunction2 *FromFace(void *face) { return FromPlace(face, cBlendFunction2::kFaceOffset); }
} // namespace

using A = cBlendFunction2Adapters;

void __fastcall A::Destruct(cBlendFunction2 *self, void *)
{
    [[msvc::forceinline_calls]] self->cBlendFunction2::~cBlendFunction2();
}
// 0xa1e370: the destructor, then flag 1 frees the block (sized delete, 0x34). The flag 4 is not read.
cBlendFunction2 *__fastcall A::DeletingDestructor(cBlendFunction2 *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cBlendFunction2::~cBlendFunction2();
    if (flags & 1) ::operator delete(self, cBlendFunction2::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace(unknown, cBlendFunction2::kUnknownOffset)
        ->cBlendFunction2::QueryInterface(riid, ppv);
}
bool __fastcall A::Read(void *face, void *, void *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Read(stream);
}
bool __fastcall A::Write(void *face, void *, void *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Write(stream);
}
bool __fastcall A::Build(void *face, void *, uint32_t word, int32_t kind, float a, float b, float c, float in, float out,
                         float total, uint32_t holdWord, float inLength, float outLength, float inValue, float outValue)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Build(word, kind, a, b, c, in, out, total,
                                                                              holdWord, inLength, outLength, inValue, outValue);
}
void __fastcall A::SetWord(void *face, void *, uint32_t word)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendFunction2::SetWord(word);
}
void __fastcall A::PushBack(void *face, void *, cIBlendInterval *piece)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendFunction2::PushBack(piece);
}
void __fastcall A::Insert(void *face, void *, cIBlendInterval *piece, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendFunction2::Insert(piece, index);
}
void __fastcall A::Erase(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendFunction2::Erase(index);
}
void __fastcall A::Clear(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendFunction2::Clear();
}
double __fastcall A::End(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::End();
}
double __fastcall A::FadeInEnd(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FadeInEnd();
}
float __fastcall A::FadeOutStart(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FadeOutStart();
}
float __fastcall A::Length(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Length();
}
float __fastcall A::FadeIn(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FadeIn();
}
float __fastcall A::FadeOut(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FadeOut();
}
double __fastcall A::Mode4Duration(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Mode4Duration();
}
double __fastcall A::Mode5Duration(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Mode5Duration();
}
float __fastcall A::Evaluate(void *face, void *, float t)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Evaluate(t);
}
float __fastcall A::FirstStart(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FirstStart();
}
float __fastcall A::Peak(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Peak();
}
float __fastcall A::LastEnd(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::LastEnd();
}
double __fastcall A::Mode5Start(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Mode5Start();
}
float __fastcall A::Integral(void *face, void *, float from, float to)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Integral(from, to);
}
bool __fastcall A::Solve(void *face, void *, float t, float amount, float *at)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::Solve(t, amount, at);
}
cIBlendInterval *__fastcall A::FindMode(void *face, void *, uint32_t mode)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::FindMode(mode);
}
int32_t __fastcall A::IndexAt(void *face, void *, float t, int32_t start)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::IndexAt(t, start);
}
int32_t __fastcall A::IndexOf(void *face, void *, cIBlendInterval *piece)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendFunction2::IndexOf(piece);
}

} // namespace nGZSceneDBAnim
