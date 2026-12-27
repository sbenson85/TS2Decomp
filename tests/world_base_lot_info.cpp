// cTSBaseLotInfo against the original. Side 0 is an object built by the original constructor, so a virtual call on it runs
// the game's slot; side 1 is our class through its own vtable; side 2 calls the hook adapter on an original-built object.
// Narrowing: Read normalises the override byte (+0xa0) to 0/1 on every side. The original stores the stream's byte as it
// is, ours is a bool; Write puts out only 0 or 1 and every reader asks only whether it is zero.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game_allocator.h"
#include "gz/cIGZIStream.h"
#include "heap_poison.h"
#include "ifaces/cIGZOStream.h"
#include "rz/GeneralAllocator.h"
#include "ts/cTSBaseLotInfo.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Self = cTSBaseLotInfo;
using A = cTSBaseLotInfoAdapters;
using Info = cITSBaseLotInfo;

constexpr uint32_t kDefaultConstruct = 0x4c86c0;
constexpr uint32_t kFromConstruct = 0x4c83d0;
constexpr uint32_t kCopy = 0x4c8120;
constexpr unsigned kFaceOffset[5] = {0, 8, 0xc, 0x10, 0x14};

// The game's allocator and its allocator service, which the height vectors handed in and out allocate through.
struct Service {
    GeneralAllocator *allocator;
    bool built = false;
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    alignas(8) uint8_t object[16] = {};
    explicit Service(difftest::Context &ctx)
        : allocator(GameAddress<GeneralAllocator>(0x10cb098)), cache(ctx.image.At<void *>(0x10c95d4)),
          guard(ctx.image.At<int>(0x10c95d8))
    {
        const uint8_t *bytes = reinterpret_cast<const uint8_t *>(allocator);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && bytes[i] == 0;
        if (zero) {
            allocator->Construct(nullptr, 0, 0, 0, nullptr, nullptr);
            built = true;
        }
        savedCache = *cache;
        savedGuard = *guard;
        const void *vtable = ctx.image.At<void>(0xda3cd4);
        std::memcpy(object, &vtable, sizeof(vtable));
        *cache = object;
        *guard = INT32_MIN;
    }
    Service(const Service &) = delete;
    ~Service()
    {
        *cache = savedCache;
        *guard = savedGuard;
        if (built) difftest_alloc::ShutdownAndRelease(allocator);
    }
};

// The option mask cache (0x10faf94) GetLotType asks (bit 0x400).
struct OptionMask {
    uint32_t *slot;
    uint32_t saved;
    explicit OptionMask(uint32_t value) : slot(GameAddress<uint32_t>(0x10faf94)), saved(*slot)
    {
        // 0x1000 is the bit GetOptionMask sets once the cache is filled; non-zero keeps it from asking the game again.
        *slot = value | 0x1000;
    }
    ~OptionMask() { *slot = saved; }
};

uint32_t WordAt(const void *p, unsigned offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + offset, 4);
    return w;
}

// A face's vtable word as the face's index, whether it is the game's table or ours.
uint32_t VtCode(const void *object, unsigned face)
{
    static const std::vector<uint32_t> ours = [] {
        Self probe;
        std::vector<uint32_t> words;
        for (unsigned offset : kFaceOffset) words.push_back(WordAt(&probe, offset));
        return words;
    }();
    const uint32_t game[5] = {Self::kOriginalVTable, Self::kOriginalInfoVTable, Self::kOriginalSerializableVTable,
                              Self::kOriginalPersistVTable, Self::kOriginalDescribeVTable};
    const uint32_t w = WordAt(object, kFaceOffset[face]);
    if (w == ours[face] || w == uint32_t(reinterpret_cast<uintptr_t>(GameAddress<void>(game[face])))) return 0x100 + face;
    return w;
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

void CaptureText(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (char c : s) b.push_back(uint8_t(c));
}

void Capture(Blob &b, const Self *o)
{
    for (unsigned face = 0; face < 5; ++face) b.push_back(VtCode(o, face));
    b.insert(b.end(), {o->mRefCount, uint32_t(o->mWidth), uint32_t(o->mDepth), o->mLotType, o->mRoadSides, o->mRotation});
    b.insert(b.end(), {o->mFlags, o->mExtraFlags, o->mKey.type, o->mKey.group, o->mKey.instance, o->mKey.resource});
    b.insert(b.end(), {Bits(o->mRoadHeight), o->mApartmentCount, o->mRentLow, o->mRentHigh, o->mLotClass,
                       reinterpret_cast<const uint8_t *>(o)[0xa0]});
    for (const cRZString *s : {&o->mName, &o->mDescription}) {
        b.push_back(s->mRefCount);
        // Capacity too: both sides use the same STL, and a different growth would mean a different assignment path.
        b.push_back(uint32_t(s->mString.capacity()));
        CaptureText(b, s->mString);
    }
    b.push_back(uint32_t(o->mHeights.size()));
    b.push_back(uint32_t(o->mHeights.capacity()));
    for (float f : o->mHeights) b.push_back(Bits(f));
}

std::string RandomText(std::mt19937 &r)
{
    const unsigned n = r() % 3 == 0 ? 16 + r() % 24 : r() % 8;
    std::string s(n, ' ');
    for (char &c : s) c = char('a' + r() % 26);
    return s;
}

float RandomFloat(std::mt19937 &r) { return float(int32_t(r() % 4001) - 2000) / 16.0f; }

void Randomise(Self *o, std::mt19937 &r)
{
    o->mRefCount = 1 + r() % 5;
    o->mWidth = int32_t(r() % 7) - 1;
    o->mDepth = int32_t(r() % 7) - 1;
    o->mLotType = r() % 3 == 0 ? (r() % 2 ? 5u : 8u) : r() % 11;
    o->mRoadSides = uint8_t(r());
    o->mRotation = uint8_t(r());
    o->mName.mString = RandomText(r).c_str();
    o->mDescription.mString = RandomText(r).c_str();
    o->mFlags = r() % 3 == 0 ? r() % 64 : r();
    o->mExtraFlags = r() % 3 == 0 ? r() % 64 : r();
    o->mKey = {r(), r(), r(), r()};
    const size_t fitting = size_t((o->mWidth + 1) * (o->mDepth + 1));
    const size_t count = r() % 4 == 0 ? r() % 9 : r() % 5 == 0 ? 0 : fitting;
    o->mHeights.resize(count);
    for (float &f : o->mHeights) f = RandomFloat(r);
    o->mRoadHeight = RandomFloat(r);
    o->mApartmentCount = uint8_t(r());
    o->mRentLow = r();
    o->mRentHigh = r();
    o->mLotClass = r();
    o->mLotClassOverridden = r() % 2 != 0;
}

void *Poisoned(uint32_t seed)
{
    auto *mem = static_cast<uint8_t *>(::operator new(sizeof(Self)));
    std::mt19937 r(seed * 13 + 5);
    for (size_t i = 0; i < sizeof(Self); ++i) mem[i] = uint8_t(r());
    return mem;
}

Self *Build(difftest::Context &ctx, bool ours, uint32_t seed)
{
    void *mem = Poisoned(seed);
    Self *o = static_cast<Self *>(mem);
    if (ours)
        o = ::new (mem) Self;
    else
        ctx.Original<void *(__thiscall *)(void *)>(kDefaultConstruct)(mem);
    std::mt19937 r(seed * 7919 + 3);
    Randomise(o, r);
    return o;
}

// Releases an object of either side (the same members; our destructor frees what the original's would).
void Destroy(Self *o) { A::DeletingDestructor(o, nullptr, 1); }

bool Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (vtpair::SameWords(a, b)) return true;
    const size_t i = vtpair::FirstDiff(a, b);
    ctx.Fail("%s seed %u: word %u of %u/%u (orig %08x ours %08x)", what, seed, unsigned(i), unsigned(a.size()), unsigned(b.size()),
             i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
    return false;
}

// `op(object, adapter, blob)` runs once per side; a hooked slot also runs side 2.
template <typename Op> void Sides(difftest::Context &ctx, const char *what, uint32_t seeds, bool hooked, Op op)
{
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        Blob blobs[3];
        const int sides = hooked ? 3 : 2;
        for (int side = 0; side < sides; ++side) {
            OptionMask options(seed % 2 ? 0x400u : 0u);
            Self *o = Build(ctx, side == 1, seed);
            std::mt19937 r(seed * 31 + 17);
            op(o, side == 2, r, blobs[side]);
            Capture(blobs[side], o);
            Destroy(o);
        }
        Same(ctx, blobs[0], blobs[1], what, seed);
        if (hooked) Same(ctx, blobs[0], blobs[2], what, seed + 0x80000000u);
    }
}

Info *Face(Self *o) { return o; }

#define SLOT(virtualCall, adapterCall)          \
    do {                                        \
        if (adapter)                            \
            adapterCall;                        \
        else                                    \
            virtualCall;                        \
    } while (0)

// A fake stream: the slots the record uses, logging writes and answering reads.
struct Stream {
    void **vtable;
    Blob *log;
    const Self *object;
    std::mt19937 r;
    uint16_t version;
    unsigned wordsRead;
    unsigned floatsRead;
    void *table[24];
};

template <unsigned Slot, uint32_t Mask> uint8_t __fastcall Put(Stream *s, void *, uint32_t value)
{
    s->log->insert(s->log->end(), {Slot, value & Mask});
    return uint8_t(s->r());
}

uint8_t __fastcall PutText(Stream *s, void *, const cIGZString *text)
{
    s->log->insert(s->log->end(), {15u, uint32_t(reinterpret_cast<const uint8_t *>(text) - reinterpret_cast<const uint8_t *>(s->object))});
    CaptureText(*s->log, std::string(text->Data(), text->Strlen()));
    return uint8_t(s->r());
}

template <unsigned Slot, typename T> bool __fastcall Take(Stream *s, void *, T *out)
{
    s->log->push_back(0x100 + Slot);
    uint32_t value = s->r();
    bool fails = s->r() % 5 == 0;
    if (Slot == 7) { // the version
        value = s->version;
        fails = false;
    } else if (Slot == 5 && sizeof(T) == 1 && s->log->size() < 8) {
        // Only version, width and depth are read before the type byte, so a short log means this is that read.
        fails = false; // the type byte goes through a local
    } else if (Slot == 9) {
        // The third or fourth word read is the height count: small, and never failing.
        if (++s->wordsRead == (s->version >= 5 ? 4u : 3u)) {
            value %= 6;
            fails = false;
        } else if (s->wordsRead <= 2) {
            value %= 9;
        }
    } else if (Slot == 12) {
        const float f = float(int32_t(value % 4001) - 2000) / 16.0f;
        if (++s->floatsRead == 1) fails = false;
        value = Bits(f);
    }
    if (fails) return false;
    std::memcpy(out, &value, sizeof(T));
    return true;
}

bool __fastcall TakeText(Stream *s, void *, cIGZString *text)
{
    s->log->push_back(0x100 + 15);
    const std::string value = RandomText(s->r);
    if (s->r() % 5 == 0) return false;
    text->FromChar(value.data(), uint32_t(value.size()));
    return true;
}

void Reading(Stream &s, Blob &log, uint16_t version, uint32_t seed)
{
    s = {};
    s.vtable = s.table;
    s.log = &log;
    s.r.seed(seed);
    s.version = version;
    s.table[4] = reinterpret_cast<void *>(&Take<4, int8_t>);
    s.table[5] = reinterpret_cast<void *>(&Take<5, uint8_t>);
    s.table[7] = reinterpret_cast<void *>(&Take<7, uint16_t>);
    s.table[8] = reinterpret_cast<void *>(&Take<8, int32_t>);
    s.table[9] = reinterpret_cast<void *>(&Take<9, uint32_t>);
    s.table[12] = reinterpret_cast<void *>(&Take<12, uint32_t>);
    s.table[15] = reinterpret_cast<void *>(&TakeText);
}

void Writing(Stream &s, Blob &log, const Self *object, uint32_t seed)
{
    s = {};
    s.vtable = s.table;
    s.log = &log;
    s.object = object;
    s.r.seed(seed);
    s.table[4] = reinterpret_cast<void *>(&Put<4, 0xff>);
    s.table[5] = reinterpret_cast<void *>(&Put<5, 0xff>);
    s.table[7] = reinterpret_cast<void *>(&Put<7, 0xffff>);
    s.table[8] = reinterpret_cast<void *>(&Put<8, 0xffffffff>);
    s.table[9] = reinterpret_cast<void *>(&Put<9, 0xffffffff>);
    s.table[12] = reinterpret_cast<void *>(&Put<12, 0xffffffff>);
    s.table[15] = reinterpret_cast<void *>(&PutText);
}

// A source for the from-interface constructor that logs what it is asked.
struct Source : cTSBaseLotInfo {
    Blob *log = nullptr;
    void Note(uint32_t slot) { log->push_back(0x200 + slot); }
    void GetSize(int32_t *w, int32_t *d) override { Note(5); Self::GetSize(w, d); }
    uint32_t GetLotType() override { Note(8); return Self::GetLotType(); }
    uint32_t GetRotation() override { Note(10); return Self::GetRotation(); }
    float GetRoadHeight() override { Note(12); return Self::GetRoadHeight(); }
    bool HasRoadOnSide(uint32_t side) override { Note(14); log->push_back(side); return Self::HasRoadOnSide(side); }
    bool GetHeights(LotHeightVector *h) override { Note(16); return Self::GetHeights(h); }
    cIGZString *GetName() override { Note(19); return Self::GetName(); }
    cIGZString *GetDescription() override { Note(21); return Self::GetDescription(); }
    uint32_t GetFlags() override { Note(25); return Self::GetFlags(); }
    uint32_t GetExtraFlags() override { Note(29); return Self::GetExtraFlags(); }
    uint8_t GetApartmentCount() override { Note(31); return Self::GetApartmentCount(); }
    uint32_t GetRentHigh() override { Note(33); return Self::GetRentHigh(); }
    uint32_t GetRentLow() override { Note(35); return Self::GetRentLow(); }
};

} // namespace

DIFF_TEST(BaseLotInfo_Construct, 0x4c86c0)
{
    for (uint32_t seed = 0; seed < 20; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            void *mem = Poisoned(seed);
            void *result = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(kDefaultConstruct)(mem)
                                     : A::Construct(static_cast<Self *>(mem), nullptr);
            blobs[side].push_back(result == mem);
            Capture(blobs[side], static_cast<Self *>(mem));
            Destroy(static_cast<Self *>(mem));
        }
        Same(ctx, blobs[0], blobs[1], "Construct", seed);
    }
}

DIFF_TEST(BaseLotInfo_Create, 0x4c9120)
{
    for (uint32_t seed = 0; seed < 10; ++seed) {
        heappoison::Scope poison(ctx, seed % 2 ? 0x5a : 0xcd);
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Info *face = side == 0 ? ctx.Original<Info *(__cdecl *)()>(0x4c9120)() : Self::Create();
            Self *o = static_cast<Self *>(face);
            blobs[side].push_back(uint32_t(reinterpret_cast<uint8_t *>(face) - reinterpret_cast<uint8_t *>(o)));
            Capture(blobs[side], o);
            Destroy(o);
        }
        Same(ctx, blobs[0], blobs[1], "Create", seed);
    }
}

// Also runs, through the original-built object's vtable: vf8_16 0x4c9400.
DIFF_TEST(BaseLotInfo_ConstructFrom, 0x4c83d0)
{
    Service service(ctx);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            OptionMask options(seed % 2 ? 0x400u : 0u);
            Blob log;
            Source source;
            std::mt19937 r(seed * 7919 + 3);
            Randomise(&source, r);
            source.log = &log;
            void *mem = Poisoned(seed);
            // +0x9c / +0xa0 and the road byte's upper bits, which the original leaves as it found them (ORIGINAL-BUG at the
            // constructor).
            std::memset(static_cast<uint8_t *>(mem) + 0x9c, 0, 8);
            static_cast<uint8_t *>(mem)[0x24] = 0;
            Info *from = &source;
            void *result = side == 0 ? ctx.Original<void *(__thiscall *)(void *, Info *)>(kFromConstruct)(mem, from)
                                     : A::ConstructFrom(static_cast<Self *>(mem), nullptr, from);
            Blob &b = blobs[side];
            b.push_back(result == mem);
            b.insert(b.end(), log.begin(), log.end());
            Capture(b, static_cast<Self *>(mem));
            Capture(b, &source);
            Destroy(static_cast<Self *>(mem));
        }
        Same(ctx, blobs[0], blobs[1], "ConstructFrom", seed);
    }
}

DIFF_TEST(BaseLotInfo_CopyConstruct, 0x4c8120)
{
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Self *source = Build(ctx, side == 1, seed);
            void *mem = Poisoned(seed + 1000);
            void *result = side == 0 ? ctx.Original<void *(__thiscall *)(void *, const Self *)>(kCopy)(mem, source)
                                     : A::CopyConstruct(static_cast<Self *>(mem), nullptr, source);
            blobs[side].push_back(result == mem);
            Capture(blobs[side], static_cast<Self *>(mem));
            Capture(blobs[side], source);
            Destroy(static_cast<Self *>(mem));
            Destroy(source);
        }
        Same(ctx, blobs[0], blobs[1], "CopyConstruct", seed);
    }
}

DIFF_TEST(BaseLotInfo_Clone, 0x4c9050)
{
    Sides(ctx, "Clone", 100, true, [](Self *o, bool adapter, std::mt19937 &, Blob &b) {
        Info *face = adapter ? A::Clone(Face(o), nullptr) : Face(o)->Clone();
        Self *copy = static_cast<Self *>(face);
        b.push_back(uint32_t(reinterpret_cast<uint8_t *>(face) - reinterpret_cast<uint8_t *>(copy)));
        Capture(b, copy);
        Destroy(copy);
    });
}

DIFF_TEST(BaseLotInfo_Destroy, 0x4c8dc0)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const uint32_t flags = seed % 2;
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            Self *o = Build(ctx, side == 1, seed);
            o->mRefCount = 1;
            difftest::FreeRecorder frees;
            if (side == 0)
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4c8dc0)(o, flags);
            else if (side == 1) {
                if (flags)
                    delete o;
                else
                    o->~Self();
            } else
                A::DeletingDestructor(o, nullptr, flags);
            frees.Stop();
            size_t sizes[16];
            const size_t n = frees.SortedSizes(sizes, 16);
            Blob &b = blobs[side];
            b.push_back(uint32_t(n));
            for (size_t i = 0; i < n && i < 16; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Freed(o));
            if (!flags) {
                // The storage is still ours after the destructor alone ran: only the raw face words are read.
                for (unsigned face = 0; face < 5; ++face) b.push_back(WordAt(o, kFaceOffset[face]) != 0);
                ::operator delete(o);
            }
        }
        Same(ctx, blobs[0], blobs[1], "Destroy", seed);
        Same(ctx, blobs[0], blobs[2], "Destroy adapter", seed);
    }
}

// Every face: the secondary ones go through the adjustor thunks 0x4ca06d (cITSBaseLotInfo), 0x4ca085 (cIGZSerializable),
// 0x4ca075 (cIGZPersistResource) and 0x4ca07d (cIGZSelfDescribing).
DIFF_TEST(BaseLotInfo_QueryInterface, 0x4ca000)
{
    const uint32_t ids[] = {Self::kInterfaceId, 0x456b8f1d, 0x51f85085, 0xe4fda3d4, 1, 0, 0x6c589723, 0x12345678};
    Sides(ctx, "QueryInterface", 40, true, [&](Self *o, bool adapter, std::mt19937 &, Blob &b) {
        for (uint32_t id : ids) {
            void *out = nullptr;
            const bool ok = adapter ? A::QueryInterface(o, nullptr, id, &out)
                                    : static_cast<rz::cRZUnknown *>(o)->QueryInterface(id, &out);
            b.insert(b.end(), {uint32_t(ok), out ? uint32_t(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(o)) : 0xffffu,
                               o->mRefCount});
            cIGZUnknown *faces[] = {Face(o), static_cast<cIGZSerializable *>(o), static_cast<cIGZPersistResource *>(o),
                                    static_cast<cIGZSelfDescribing *>(o)};
            for (cIGZUnknown *face : faces) {
                void *seen = nullptr;
                const bool found = face->QueryInterface(id, &seen);
                b.insert(b.end(), {uint32_t(found),
                                   seen ? uint32_t(static_cast<uint8_t *>(seen) - reinterpret_cast<uint8_t *>(o)) : 0xffffu,
                                   o->mRefCount});
            }
        }
    });
}

// Also runs, through each side's vtable, the shared GetSize 0x4c9530; and through the original-built object's: vf8_10 0x4c9390, vf8_12 0x4c93a0, vf8_6 0x4c97e0, vf8_8
// 0x4c9c20, vf8_9 0x4cb200, vf8_11 0x4cb210, vf8_7 0x4cb7d0.
DIFF_TEST(BaseLotInfo_SizeAndType, 0x4cb7a0)
{
    Sides(ctx, "SetSize", 100, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const int32_t w = int32_t(r()), d = int32_t(r());
        SLOT(Face(o)->SetSize(w, d), A::SetSize(Face(o), nullptr, w, d));
    });
    Sides(ctx, "GetSize", 60, false, [](Self *o, bool, std::mt19937 &, Blob &b) {
        int32_t w = -7, d = -7;
        Face(o)->GetSize(&w, &d);
        b.insert(b.end(), {uint32_t(w), uint32_t(d)});
    });
    Sides(ctx, "GetInnerSize", 300, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        if (r() % 4 == 0) o->mWidth = INT32_MIN;
        int32_t w = -7, d = -7;
        SLOT(Face(o)->GetInnerSize(&w, &d), A::GetInnerSize(Face(o), nullptr, &w, &d));
        b.insert(b.end(), {uint32_t(w), uint32_t(d)});
    });
    Sides(ctx, "SetLotType", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t type = r();
        SLOT(Face(o)->SetLotType(type), A::SetLotType(Face(o), nullptr, type));
    });
    Sides(ctx, "GetLotType", 300, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        if (r() % 2) o->mLotType = r() % 2 ? 5 : 0x105;
        b.push_back(adapter ? A::GetLotType(Face(o), nullptr) : Face(o)->GetLotType());
    });
    Sides(ctx, "Rotation", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        const uint8_t rotation = uint8_t(r());
        SLOT(Face(o)->SetRotation(rotation), A::SetRotation(Face(o), nullptr, rotation));
        b.push_back(adapter ? A::GetRotation(Face(o), nullptr) : Face(o)->GetRotation());
    });
    Sides(ctx, "RoadHeight", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        b.push_back(Bits(adapter ? A::GetRoadHeight(Face(o), nullptr) : Face(o)->GetRoadHeight()));
        const float value = RandomFloat(r);
        SLOT(Face(o)->SetRoadHeight(value), A::SetRoadHeight(Face(o), nullptr, value));
    });
}

// Also runs, through the original-built object's vtable: vf8_14 0x4c9c60.
DIFF_TEST(BaseLotInfo_Roads, 0x4cb5f0)
{
    Sides(ctx, "SetRoadOnSide", 400, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t side = r() % 3 == 0 ? r() % 40 : r() % 4;
        const bool road = r() % 2 != 0;
        SLOT(Face(o)->SetRoadOnSide(side, road), A::SetRoadOnSide(Face(o), nullptr, side, road));
    });
    Sides(ctx, "HasRoadOnSide", 400, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        const uint32_t side = r() % 3 == 0 ? r() % 40 : r() % 4;
        b.push_back(adapter ? A::HasRoadOnSide(Face(o), nullptr, side) : Face(o)->HasRoadOnSide(side));
    });
}

DIFF_TEST(BaseLotInfo_Heights, 0x4cb270)
{
    Service service(ctx);
    Sides(ctx, "SetHeights", 300, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        const size_t fitting = size_t((o->mWidth + 1) * (o->mDepth + 1));
        LotHeightVector heights(r() % 3 == 0 ? r() % 50 : fitting);
        for (float &f : heights) f = RandomFloat(r);
        b.push_back(adapter ? A::SetHeights(Face(o), nullptr, heights) : Face(o)->SetHeights(heights));
    });
    Sides(ctx, "GetHeights", 300, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        LotHeightVector heights(r() % 10, 1.5f);
        b.push_back(adapter ? A::GetHeights(Face(o), nullptr, &heights) : Face(o)->GetHeights(&heights));
        b.push_back(uint32_t(heights.size()));
        for (float f : heights) b.push_back(Bits(f));
    });
}

// Also runs, through the original-built object's vtable: vf20_3 0x4c9670, vf8_20 0x4cb3f0, vf8_18 0x4cb4c0.
DIFF_TEST(BaseLotInfo_Texts, 0x4cb4a0)
{
    Sides(ctx, "SetName", 100, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        cRZString text;
        text.mString = RandomText(r).c_str();
        SLOT(Face(o)->SetName(text), A::SetName(Face(o), nullptr, text));
    });
    Sides(ctx, "SetNameText", 100, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const std::string text = RandomText(r);
        SLOT(Face(o)->SetNameText(text.c_str()), A::SetNameText(Face(o), nullptr, text.c_str()));
    });
    Sides(ctx, "SetDescription", 100, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        cRZString text;
        text.mString = RandomText(r).c_str();
        SLOT(Face(o)->SetDescription(text), A::SetDescription(Face(o), nullptr, text));
    });
    Sides(ctx, "GetTexts", 40, false, [](Self *o, bool, std::mt19937 &, Blob &b) {
        for (cIGZString *s : {Face(o)->GetName(), Face(o)->GetDescription()})
            b.push_back(uint32_t(reinterpret_cast<uint8_t *>(s) - reinterpret_cast<uint8_t *>(o)));
    });
    Sides(ctx, "Describe", 100, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        cRZString target;
        target.mString = RandomText(r).c_str();
        cIGZSelfDescribing *face = o;
        b.push_back(adapter ? A::Describe(face, nullptr, static_cast<cIGZString *>(&target))
                            : face->Describe(static_cast<cIGZString *>(&target)));
        CaptureText(b, std::string(target.mString.c_str()));
        b.push_back(face->DescribeMore(&target));
    });
}

// Also runs, through the original-built object's vtable: vf8_30 0x4c8fe0, vf8_23 0x4c8ff0, vf8_27 0x4c9010, vf8_24
// 0x4c9c80, vf8_28 0x4c9ca0, vf8_26 0x4cb350.
DIFF_TEST(BaseLotInfo_Flags, 0x4cb250)
{
    // Masks that are the dirty bit alone come up often: clearing it alone does not set it again.
    const auto mask = [](std::mt19937 &r) { return r() % 4 == 0 ? Self::kChanged : r() % 3 == 0 ? r() % 64 : r(); };
    Sides(ctx, "MarkChanged", 100, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t bits = mask(r);
        SLOT(Face(o)->MarkChanged(bits), A::MarkChanged(Face(o), nullptr, bits));
    });
    Sides(ctx, "ClearFlags", 300, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t bits = mask(r);
        SLOT(Face(o)->ClearFlags(bits), A::ClearFlags(Face(o), nullptr, bits));
    });
    Sides(ctx, "HasFlags", 300, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        const uint32_t bits = r() % 2 ? o->mFlags & mask(r) : mask(r);
        b.push_back(adapter ? A::HasFlags(Face(o), nullptr, bits) : Face(o)->HasFlags(bits));
        b.push_back(Face(o)->GetFlags());
    });
    Sides(ctx, "SetExtraFlags", 100, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t bits = mask(r);
        SLOT(Face(o)->SetExtraFlags(bits), A::SetExtraFlags(Face(o), nullptr, bits));
    });
    Sides(ctx, "ClearExtraFlags", 300, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &) {
        const uint32_t bits = mask(r);
        SLOT(Face(o)->ClearExtraFlags(bits), A::ClearExtraFlags(Face(o), nullptr, bits));
    });
    Sides(ctx, "HasExtraFlags", 300, true, [&](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        const uint32_t bits = r() % 2 ? o->mExtraFlags & mask(r) : mask(r);
        b.push_back(adapter ? A::HasExtraFlags(Face(o), nullptr, bits) : Face(o)->HasExtraFlags(bits));
        b.push_back(Face(o)->GetExtraFlags());
    });
    Sides(ctx, "ResetExtraFlags", 40, true, [](Self *o, bool adapter, std::mt19937 &, Blob &) {
        SLOT(Face(o)->ResetExtraFlags(), A::ResetExtraFlags(Face(o), nullptr));
    });
}

// Also runs, through each side's vtable, the shared GetApartmentCount 0x4c9600 and GetRentHigh 0x24bda0; and through the
// original-built object's: vf8_41 0x4c9030, vf8_32 0x4cb520, vf8_34 0x4cb550, vf8_36
// 0x4cb580.
DIFF_TEST(BaseLotInfo_Words, 0x4cb3b0)
{
    Sides(ctx, "ApartmentCount", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        b.push_back(Face(o)->GetApartmentCount());
        const uint8_t value = uint8_t(r());
        SLOT(Face(o)->SetApartmentCount(value), A::SetApartmentCount(Face(o), nullptr, value));
    });
    Sides(ctx, "RentHigh", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        b.push_back(Face(o)->GetRentHigh());
        const uint32_t value = r();
        SLOT(Face(o)->SetRentHigh(value), A::SetRentHigh(Face(o), nullptr, value));
    });
    Sides(ctx, "RentLow", 60, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        b.push_back(Face(o)->GetRentLow());
        const uint32_t value = r();
        SLOT(Face(o)->SetRentLow(value), A::SetRentLow(Face(o), nullptr, value));
    });
    Sides(ctx, "SetLotClass", 400, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        b.push_back(Face(o)->GetLotClass());
        const uint32_t value = r();
        const bool lock = r() % 2 != 0;
        SLOT(Face(o)->SetLotClass(value, lock), A::SetLotClass(Face(o), nullptr, value, lock));
    });
    Sides(ctx, "ResetLotClass", 40, true, [](Self *o, bool adapter, std::mt19937 &, Blob &) {
        SLOT(Face(o)->ResetLotClass(), A::ResetLotClass(Face(o), nullptr));
    });
}

// Also runs GetGZCLSID 0x4c91e0 and, through each side's vtable, the bodies shared with other classes: AsSerializable
// 0x1f9910, AsPersistResource 0x4735d0, GetKey 0x4c9520, SetKey 0x4cb380, SetType 0x4cb7c0, SetGroup 0x4cb260,
// SetInstance 0x4cb370.
DIFF_TEST(BaseLotInfo_PersistResource, 0x4c91e0)
{
    Sides(ctx, "persist slots", 60, false, [](Self *o, bool, std::mt19937 &r, Blob &b) {
        cIGZPersistResource *p = Face(o)->AsPersistResource();
        cIGZSerializable *s = Face(o)->AsSerializable();
        b.push_back(uint32_t(reinterpret_cast<uint8_t *>(p) - reinterpret_cast<uint8_t *>(o)));
        b.push_back(uint32_t(reinterpret_cast<uint8_t *>(s) - reinterpret_cast<uint8_t *>(o)));
        const cGZPersistResourceKey key = p->GetKey();
        b.insert(b.end(), {key.type, key.group, key.instance, key.resource, p->GetType(), p->GetGroup(), p->GetInstance(),
                           p->GetRefCount()});
        const cGZPersistResourceKey next = {r(), r(), r(), r()};
        b.push_back(p->SetKey(next));
        Capture(b, o);
        b.push_back(p->SetType(r()));
        Capture(b, o);
        b.push_back(p->SetGroup(r()));
        Capture(b, o);
        b.push_back(p->SetInstance(r()));
        b.push_back(s->GetGZCLSID());
        b.push_back(p->AddRef());
        b.push_back(p->Release());
    });
    Sides(ctx, "GetGZCLSID", 5, true, [](Self *o, bool adapter, std::mt19937 &, Blob &b) {
        b.push_back(adapter ? A::GetGZCLSID(o, nullptr) : static_cast<cIGZSerializable *>(o)->GetGZCLSID());
    });
}

DIFF_TEST(BaseLotInfo_Write, 0x4cb7e0)
{
    Sides(ctx, "Write", 200, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        Stream s;
        Writing(s, b, o, r());
        auto *stream = reinterpret_cast<ifaces::cIGZOStream *>(&s);
        b.push_back(adapter ? A::Write(o, nullptr, stream) : static_cast<cIGZSerializable *>(o)->Write(stream));
    });
}

DIFF_TEST(BaseLotInfo_Read, 0x4ca120)
{
    Sides(ctx, "Read", 600, true, [](Self *o, bool adapter, std::mt19937 &r, Blob &b) {
        Stream s;
        const uint16_t version = uint16_t(r() % 8 == 0 ? 0x100 + r() % 3 : r() % 14);
        Reading(s, b, version, r());
        auto *stream = reinterpret_cast<ifaces::cIGZIStream *>(&s);
        b.push_back(adapter ? A::Read(o, nullptr, stream) : static_cast<cIGZSerializable *>(o)->Read(stream));
        uint8_t &overridden = reinterpret_cast<uint8_t *>(o)[0xa0]; // see the header: the narrowing
        overridden = overridden != 0;
    });
}
