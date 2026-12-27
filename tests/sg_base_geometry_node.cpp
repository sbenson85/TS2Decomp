// nTSSG::cBaseGeometryNode (lane 261113e, src/sg/cBaseGeometryNode.cpp) against the original: slots 51-55 called
// directly on a cMergedGeometryNode from each side's factory (the class's slots are the base's bodies; slot 53 calls
// slot 51 through the node's own vtable, the image's on the original side), the lot format maker 0x3bba30 and the
// strided copies 0x3f4300 / 0x3f4330 / 0x3f4360.
//
//   SG_BaseGeometryNode_Slots  1-3 operations a seed on one node: AddElement 0x3f48a0 (1-3 elements), ComputeBounds
//                              0x3f4550 (over prefilled boxes with the float specials), AddGroup 0x3f4620 (running totals
//                              of both signs), CopyElement 0x3f47d0 (every element type, the index word's high bits),
//                              GroupBounds 0x3f4ba0 (a real container of ours; the cache hit, missed, case-folded and
//                              preseeded; projective matrices), the format maker (every flag bit, an out already set) and
//                              the three copies (strides 0 up). Compared: the node's elements (every word but the two
//                              bytes at +0x36 the original leaves as stack garbage), records, subsets and cache, the fakes'
//                              calls and counts, the pool's counts, the copied bytes, the boxes.
//   SG_BaseGeometryNode_DeletingDestruct  the base's deleting destructor 0x315a10 on a filled node's base part, every
//                              flag pattern: the frees (sizes; the block for bit 0 only), the fakes' counts, the pool's.
//
// The world is the merged node's (tests/sg_merged_geometry_fakes.h) without its stand-ins for these slots: here they are
// the code under test. The vertex formats manager (cell 0x10caa24) and its formats are this file's fakes.
#include "sg_merged_geometry_fakes.h"

#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg_geometry_words.h"

#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdlib>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using nGZCompGeom::BoundBox;
using nGZGraphic4::cIVertexFormat;
using nTSSG::cBaseGeometryNode;
using nTSSG::LotGeometryBuffers;
using B = nTSSG::cBaseGeometryNodeAdapters;

constexpr uint32_t kPosition = 0x5b830781, kNormal = 0x3b83078b, kTexCoord = 0xbb8307ab, kColour = 0xdb830795;
constexpr uint32_t kLockTag = 0x78000000, kOutTag = 0x77000000;

// ---- the formats and their manager ----
constexpr std::array<Slot, 18> MakeFormatSlots()
{
    auto s = mgfx::FaceSlots<18>();
    s[4] = {0, Ret::Int, true, "GetStreamCount", ""};
    s[9] = {3, Ret::Int, true, "FindElementAny", "auu"}; // the index word whole: both sides hand it on as it came
    s[11] = {1, Ret::Int, true, "GetStreamSize", "u"};
    s[13] = {2, Ret::Int, true, "GetElementOffset", "uu"};
    return s;
}
constexpr auto kFormatSlots = MakeFormatSlots();
constexpr drawfx::Iface kFormat{"VertexFormat", 18, kFormatSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 10> MakeManagerSlots()
{
    auto s = mgfx::FaceSlots<10>();
    s[3] = {0, Ret::Int, true, "BeginFormat", ""};
    s[4] = {4, Ret::Int, true, "AddElement", "uuub"};
    s[5] = {1, Ret::Int, true, "EndFormat", "a"};
    return s;
}
constexpr auto kManagerSlots = MakeManagerSlots();
constexpr drawfx::Iface kManager{"VertexFormatsManager", 10, kManagerSlots.data(), false, drawfx::kTestTable};

constexpr unsigned kFormats = 4;
struct BaseWorld {
    Fake manager;
    Fake formats[kFormats]; // value[0] stream count, [1] stream size, [2] the element's type, [3] its position,
                            // [4] the offset's base, [5] the element's usage (0: the one asked), [6] its stream byte
    uint8_t lock[0x800];
    struct Out {
        cIVertexFormat *format;
        uint32_t pad[3];
    } out;
};
BaseWorld bw;

uint32_t FormatStreamCount(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t FormatStreamSize(Fake &self, const uint32_t *) { return self.value[1]; }
// FindElementAny(out, usage, index): all 16 bytes written.
uint32_t FormatFind(Fake &self, const uint32_t *a)
{
    auto *e = reinterpret_cast<nGZGraphic4::cVertexElement *>(uintptr_t(a[0]));
    e->usage = self.value[5] ? self.value[5] : a[1];
    e->index = uint8_t(a[2]);
    e->pad0[0] = 0x11;
    e->pad0[1] = 0x22;
    e->pad0[2] = 0x33;
    e->type = self.value[2];
    e->stream = uint8_t(self.value[6]);
    e->position = uint8_t(self.value[3]);
    e->pad1[0] = 0x44;
    e->pad1[1] = 0x55;
    return a[0];
}
uint32_t FormatOffset(Fake &self, const uint32_t *a) { return a[1] * 4 + self.value[4]; }
uint32_t ManagerEnd(Fake &self, const uint32_t *a)
{
    Fake &f = bw.formats[self.value[0]++ % kFormats];
    ++f.refs;
    *reinterpret_cast<void **>(uintptr_t(a[0])) = &f;
    return 0;
}

struct Scope {
    svcfx::AllocatorScope allocator;
    sgfx::RegistryScope registry{mgfx::kRegistry};
    mgfx::MissingRecordScope missing;
    shape::StandIn reset{0xa419e0, &cGeometryNode::ResetDeviceState, &mgfx::StandDeviceReset};
    shape::StandIn registryStand{0xa42f30, &cGeometryNodeBehaviorTraits::RegistryFor,
                                 &pdfx::StandRegistry<mgfx::kRegistry.map>};
};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    bw.manager.Reset<kManager>(730);
    bw.manager.On(5, &ManagerEnd);
    bw.manager.value[0] = seed;
    for (unsigned i = 0; i < kFormats; ++i) {
        Fake &f = bw.formats[i];
        f.Reset<kFormat>(740 + i);
        f.On(4, &FormatStreamCount);
        f.On(9, &FormatFind);
        f.On(11, &FormatStreamSize);
        f.On(13, &FormatOffset);
    }
    cells.Set(0x10caa24, &bw.manager);
    std::memset(bw.lock, 0xcd, sizeof bw.lock);
    drawfx::AddRange(bw.lock, sizeof bw.lock, kLockTag);
    std::memset(&bw.out, 0, sizeof bw.out);
    drawfx::AddRange(&bw.out, sizeof bw.out, kOutTag);
}

// ---- draws ----
uint32_t FloatBits(std::mt19937 &rng)
{
    static constexpr uint32_t kSpecial[] = {0x00000000, 0x80000000, 0x7fc12345, 0xffc00001, 0x7f812345, 0x7f800000,
                                            0xff800000, 0x7f7fffff, 0xff7fffff, 0x00000001, 0x3f800000, 0xbf800000};
    if (rng() % 4 == 0) return kSpecial[rng() % 12];
    return std::bit_cast<uint32_t>(float(int(rng() % 2001) - 1000) / 8.0f);
}
// A box: random bits, or an ordered one (min <= max), or an inverted one on one axis.
void RandomBox(std::mt19937 &rng, void *box)
{
    uint32_t bits[6];
    const unsigned shape = rng() % 3;
    for (uint32_t &b : bits) b = FloatBits(rng);
    if (shape != 0) {
        float f[6];
        for (unsigned k = 0; k < 3; ++k) {
            const float a = float(int(rng() % 401) - 200) / 4.0f, b = float(int(rng() % 401) - 200) / 4.0f;
            f[k] = a < b ? a : b;
            f[k + 3] = a < b ? b : a;
        }
        if (shape == 2) std::swap(f[rng() % 3], f[3 + rng() % 3]);
        std::memcpy(bits, f, sizeof f);
    }
    std::memcpy(box, bits, sizeof bits);
}

const char *PickName(std::mt19937 &rng)
{
    static const char *const kNames[] = {"wall", "Wall", "WALL", "floor", "", "a group name longer than sixteen",
                                         "A GROUP NAME LONGER THAN SIXTEEN", "trim"};
    return kNames[rng() % 8];
}

cIVertexFormat *FormatOf(Fake &f) { return reinterpret_cast<cIVertexFormat *>(&f); }

// A format's answers: stream counts (none, negative ones some of the time unless `strided`), sizes (0 too unless).
Fake &PickFormat(std::mt19937 &rng, bool strided)
{
    Fake &f = bw.formats[rng() % kFormats];
    static constexpr uint32_t kStreams[] = {1, 2, 0x7fffffff, 0, 0xffffffff, 0x80000000};
    static constexpr uint32_t kSizes[] = {12, 20, 24, 28, 32, 36, 44, 0};
    f.value[0] = kStreams[rng() % (strided ? 3 : 6)];
    f.value[1] = kSizes[rng() % (strided ? 7 : 8)];
    return f;
}

// ---- the node ----
uint8_t *Make(difftest::Context &ctx, bool original)
{
    nTSSG::cIMergedGeometryNode *face = mgfx::Maker(ctx, original)();
    uint8_t *const base = mgfx::BaseOf(face);
    drawfx::AddRange(base, mgfx::kSize, sgfx::kNodeTag);
    face->AddRef();
    return base;
}
cBaseGeometryNode *BaseNode(uint8_t *base) { return static_cast<cBaseGeometryNode *>(mgfx::NodeOf(base)); }

void NoteRefs(const char *label)
{
    drawfx::Call r;
    r.note = label;
    r.words.push_back(uint32_t(bw.manager.refs));
    for (const Fake &f : bw.formats) r.words.push_back(uint32_t(f.refs));
    drawfx::gLog.push_back(std::move(r));
}

void Drop(uint8_t *base)
{
    const uint32_t r = reinterpret_cast<cIGZUnknown *>(base + mgfx::kFaceOffset)->Release();
    drawfx::Note("released", r);
    NoteRefs("refs after");
    sgfx::gPool.NoteCounts();
}

// An element's words: 'u' raw, 'a' a pointer, 'h' the low half (mPrepared; the original's +0x36 is stack garbage), 'v'
// set or not (the index list's heap words).
constexpr char kElementKinds[] = "uuuauuuuuuuuu" // +0x00 .. +0x30 (+0x0c the format, uncounted)
                                 "huu"           // +0x34 prepared, +0x38 the name's handle, +0x3c the subset index
                                 "vvvuu"         // +0x40 indices, +0x4c, +0x50
                                 "aaaaaa"        // +0x54 references
                                 "uuuu";         // +0x6c tail
static_assert(sizeof(kElementKinds) - 1 == sizeof(cGeometryNodeElement) / 4, "a kind per element word");

void NoteNode(const char *label, uint8_t *base)
{
    cBaseGeometryNode *n = BaseNode(base);
    std::vector<uint32_t> words;
    words.push_back(uint32_t(n->mElements.size()));
    for (const cGeometryNodeElement &e : n->mElements) {
        const uint32_t *w = reinterpret_cast<const uint32_t *>(&e);
        for (unsigned k = 0; k < sizeof(cGeometryNodeElement) / 4; ++k) {
            switch (kElementKinds[k]) {
            case 'a': words.push_back(Ptr(w[k])); break;
            case 'h': words.push_back(w[k] & 0xffff); break;
            case 'v': words.push_back(w[k] != 0); break;
            default: words.push_back(w[k]); break;
            }
        }
    }
    words.push_back(uint32_t(n->mRecords.size()));
    for (const cGeometryNodeRefRecord &r : n->mRecords) {
        words.push_back(Ptr(r.mRef.mPtr));
        words.insert(words.end(), {r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    }
    words.push_back(uint32_t(n->mSubsets.size()));
    for (const auto &s : n->mSubsets) words.insert(words.end(), {s.first.mCell.mValue, uint32_t(s.second)});
    words.push_back(uint32_t(n->mBoundsByName.size()));
    for (const auto &entry : n->mBoundsByName) {
        sgfx::NoteText("cached", entry.first.c_str());
        mgfx::Bits(words, &entry.second, sizeof entry.second);
    }
    mgfx::EmitChunks(label, words);
    NoteRefs(label);
    sgfx::gPool.NoteCounts();
}

void NoteBox(const char *label, const BoundBox &box)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, &box, sizeof box);
    drawfx::Note(label, {words[0], words[1], words[2], words[3], words[4], words[5]});
}

// ---- the iterators slot 46 hands out, released through a logging copy of their vtable: the release of each is noted by
// its role in the range (10 cursor, 11 begin, 12 end), so the order of the three releases shows. The copy keeps the
// word before the vtable (the RTTI locator) and the 11 slots of cIGeometryIterator (0-9 and the deleting destructor).
struct IterSpy {
    void *object;
    void **vtable; // the object's own vtable while it is swapped, null once released
    uint32_t role;
};
IterSpy gSpies[16];
unsigned gSpyCount;
void *gSpyTables[4][12];
void **gSpyOriginals[4];
unsigned gSpyTableCount;

uint32_t __fastcall SpyRelease(void *self, void *)
{
    for (unsigned k = 0; k < gSpyCount; ++k) {
        IterSpy &s = gSpies[k];
        if (s.object == self && s.vtable) {
            void **const own = s.vtable;
            s.vtable = nullptr;
            *static_cast<void ***>(self) = own;
            drawfx::Note("iterator release", s.role);
            return reinterpret_cast<uint32_t(__thiscall *)(void *)>(own[2])(self);
        }
    }
    std::abort(); // every swapped object is in the table
}

void **SpyTable(void **own)
{
    for (unsigned k = 0; k < gSpyTableCount; ++k)
        if (gSpyOriginals[k] == own) return &gSpyTables[k][1];
    if (gSpyTableCount == 4) std::abort();
    void **const t = gSpyTables[gSpyTableCount];
    gSpyOriginals[gSpyTableCount++] = own;
    for (unsigned k = 0; k < 12; ++k) t[k] = own[int(k) - 1];
    t[3] = reinterpret_cast<void *>(&SpyRelease); // slot 2
    return &t[1];
}

template <class T> void SpyOn(cGeometryRange<T> *r, uint32_t role)
{
    cIGeometryIterator<T> *const its[3] = {r->mCurrent, r->mBegin, r->mEnd};
    for (unsigned k = 0; k < 3; ++k) {
        if (!its[k]) continue;
        if (gSpyCount == 16) std::abort();
        void ***const vp = reinterpret_cast<void ***>(its[k]);
        gSpies[gSpyCount++] = {its[k], *vp, role + k};
        *vp = SpyTable(*vp);
    }
}

// Before each GroupBounds call: any iterator still swapped gets its own vtable back (and is noted: none should be).
void SpyReset()
{
    for (unsigned k = 0; k < gSpyCount; ++k)
        if (gSpies[k].vtable) {
            *static_cast<void ***>(gSpies[k].object) = gSpies[k].vtable;
            drawfx::Note("iterator kept", gSpies[k].role);
        }
    gSpyCount = 0;
}

// Our container with the slots GroupBounds reaches first noted: 40 (the linkage header, FindLinkedElementPosition's first
// call) and 46 (the group's vertex indices, whose iterators are spied on). The order of the two shows.
class SpyContainer final : public cGeometryDataContainer {
public:
    cGeometryLinkageHeader *GetLinkageHeader(cGeometryLinkageHeader *out, uint32_t index) override
    {
        drawfx::Note("container slot 40", index);
        return cGeometryDataContainer::GetLinkageHeader(out, index);
    }
    cGeometryRange<uint16_t> *GetGroupVertexIndices(cGeometryRange<uint16_t> *out, uint32_t index) override
    {
        drawfx::Note("container slot 46", index);
        cGeometryRange<uint16_t> *const r = cGeometryDataContainer::GetGroupVertexIndices(out, index);
        SpyOn(out, 10);
        return r;
    }
};

// ---- the container (ours on both sides, the spy): 1-3 linkages of 1-9 vertices (the same count in each, so that every
// group's indices are in range in every linkage: the original reads the vectors unchecked), positions (some -0 and NaN
// coordinates) in all but some, 1-4 groups.
cIGeometryDataContainer *MakeContainer(std::mt19937 &rng, unsigned &linkages, unsigned &groups)
{
    auto *c = new SpyContainer;
    c->AddRef();
    linkages = 1 + rng() % 3;
    const uint32_t count = 1 + rng() % 9;
    std::vector<uint32_t> vertices(linkages, count);
    for (unsigned l = 0; l < linkages; ++l) {
        c->AddLinkage();
        c->SetLinkageReferencedSize(l, vertices[l]);
        auto add = [&](uint32_t identity) {
            const uint32_t index = c->AddElement(identity, 0, 2, 0);
            std::vector<uint32_t> words(vertices[l] * 3);
            for (uint32_t &x : words) {
                const unsigned pick = rng() % 10;
                x = pick == 0 ? 0x80000000u
                    : pick == 1 ? 0x7fc00000u
                                : std::bit_cast<uint32_t>(float(int(rng() % 801) - 400) / 16.0f);
            }
            c->SetElementData(index, vertices[l], words.data(), uint32_t(words.size() * 4), nullptr, 0);
            c->AddLinkageElement(l, uint16_t(index));
        };
        if (rng() % 3 == 0) add(kNormal);
        if (rng() % 6 != 0) add(kPosition); // (none some of the time: the box stays empty)
        if (rng() % 3 == 0) add(kNormal);
    }
    groups = 1 + rng() % 4;
    for (unsigned g = 0; g < groups; ++g) {
        const uint32_t link = rng() % linkages;
        c->AddGroup(2, "g", link, 0);
        std::vector<uint16_t> indices(rng() % 7);
        for (uint16_t &x : indices) x = uint16_t(rng() % vertices[link]);
        c->SetGroupVertexIndices(g, indices.data(), uint32_t(indices.size()));
    }
    return c;
}

void RandomMatrix(std::mt19937 &rng, float *m)
{
    const unsigned shape = rng() % 5;
    for (unsigned k = 0; k < 16; ++k) m[k] = (k % 5 == 0) ? 1.0f : 0.0f; // identity
    if (shape == 0) return;
    for (unsigned k = 0; k < 12; ++k) m[k] = float(int(rng() % 17) - 8) / 4.0f;
    if (shape == 2) {
        for (unsigned k = 12; k < 16; ++k) m[k] = float(int(rng() % 9) - 4) / 8.0f; // projective (w may be 0)
    } else if (shape == 3) {
        m[rng() % 16] = std::bit_cast<float>(FloatBits(rng));
    } else if (shape == 4) {
        // Magnitudes 2^-20..2^20 of both signs in every entry: the terms of a row differ widely, so the order of its
        // additions shows in the rounding.
        for (unsigned k = 0; k < 16; ++k)
            m[k] = std::ldexp(float(256 + int(rng() % 256)) / 256.0f, int(rng() % 41) - 20) * (rng() % 2 ? -1.0f : 1.0f);
    }
}

void FillBuffers(std::mt19937 &rng, LotGeometryBuffers &buffers, std::vector<uint32_t> &pool)
{
    static constexpr uint32_t kItemWords[8] = {3, 3, 2, 2, 2, 2, 1, 1};
    pool.assign(8 * 6 * 3, 0);
    for (uint32_t &x : pool) x = rng();
    for (unsigned v = 0; v < 8; ++v) {
        uint32_t *const at = pool.data() + v * 6 * 3;
        const unsigned items = rng() % 6;
        buffers.mVectors[v].mBegin = at;
        buffers.mVectors[v].mEnd = at + items * kItemWords[v];
        buffers.mVectors[v].mCapacity = at + 6 * 3;
    }
    buffers.mCount = rng();
}

void NoteLock(const char *label)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, bw.lock, 0x200);
    mgfx::EmitChunks(label, words);
}

enum Op : unsigned { kAddElement, kComputeBounds, kAddGroup, kCopyElement, kGroupBounds, kLotFormat, kCopyWords, kOps };

} // namespace

DIFF_TEST(SG_BaseGeometryNode_Slots, 0x3f48a0)
{
    Scope scope;
    using Self = cBaseGeometryNode;
    using AddElementFn = void(__fastcall *)(Self *, void *, const char *, uint32_t, cIVertexFormat *, uint32_t, uint32_t,
                                            uint32_t, uint32_t, const BoundBox *);
    using BoundsFn = BoundBox *(__fastcall *)(Self *, void *, BoundBox *);
    using AddGroupFn = void(__fastcall *)(Self *, void *, const char *, uint32_t *, uint32_t *, uint32_t *, uint32_t,
                                          uint32_t, cIVertexFormat *, const BoundBox *);
    using CopyElementFn = void(__fastcall *)(Self *, void *, uint8_t *, cIVertexFormat *, uint32_t, uint32_t,
                                             LotGeometryBuffers *);
    using GroupBoundsFn = BoundBox *(__fastcall *)(Self *, void *, BoundBox *, const char *, cIGeometryDataContainer *,
                                                   const float *, uint32_t, uint32_t);
    using FormatFn = void(__cdecl *)(const uint32_t *, cIVertexFormat **);
    using CopyFn = void(__cdecl *)(uint32_t, const nTSSG::SkirtVectorSpan *, uint8_t *);
    unsigned hits[kOps] = {}, cacheHits = 0, inverted = 0, types[8] = {};
    sgfx::CheckSides(ctx, "slots", 480, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        Self *const self = BaseNode(base);
        // Prefilled: 0-3 elements with boxes (ComputeBounds' input), 0-2 cached boxes under names of both cases.
        for (unsigned k = rng() % 4; k > 0; --k) {
            cGeometryNodeElement &e = self->mElements.emplace_back();
            ElementWords(e)[0] = rng() % 16;
            RandomBox(rng, &ElementWords(e)[7]);
        }
        for (unsigned k = rng() % 3; k > 0; --k) RandomBox(rng, &self->mBoundsByName[PickName(rng)]);
        NoteNode("before", base);
        const unsigned steps = 1 + rng() % 3;
        for (unsigned step = 0; step < steps; ++step) {
            const unsigned op = rng() % kOps;
            if (!original) ++hits[op];
            drawfx::Note("op", op);
            sgfx::MarkStep(ctx, "op");
            switch (op) {
            case kAddElement: {
                Fake &f = PickFormat(rng, false);
                BoundBox box;
                RandomBox(rng, &box);
                const char *name = PickName(rng);
                const uint32_t args[5] = {rng() % 4 ? rng() % 8 : rng(), rng() % 64, rng() % 64, rng() % 32,
                                          rng() % 4 ? rng() % 40 : rng()};
                (original ? ctx.Original<AddElementFn>(0x3f48a0) : &B::AddElement)(
                    self, nullptr, name, args[0], FormatOf(f), args[1], args[2], args[3], args[4], &box);
                break;
            }
            case kComputeBounds: {
                BoundBox out;
                RandomBox(rng, &out);
                BoundBox *r = (original ? ctx.Original<BoundsFn>(0x3f4550) : &B::ComputeBounds)(self, nullptr, &out);
                drawfx::Note("returned out", r == &out);
                NoteBox("bounds", out);
                if (!original && out.min.x == 0.0f && out.max.x == 0.0f && out.min.y == 0.0f) ++inverted;
                break;
            }
            case kAddGroup: {
                Fake &f = PickFormat(rng, true);
                static constexpr uint32_t kTotals[] = {0, 1, 12, 13, 100, 0xfffffff0, 0x80000000, 0x7fffffff};
                uint32_t count = rng() % 4 ? rng() % 4 : rng();
                uint32_t vertexTotal = rng() % 2 ? kTotals[rng() % 8] : rng() % 200;
                uint32_t indexTotal = rng() % 100;
                BoundBox box;
                RandomBox(rng, &box);
                const char *name = PickName(rng);
                const uint32_t vertices = rng() % 20, indices = rng() % 4 ? rng() % 40 : rng();
                // Aliased totals some of the time (one word behind two of the pointers), so the order of the three
                // updates and of the reads before AddElement shows.
                uint32_t *pCount = &count, *pVertex = &vertexTotal, *pIndex = &indexTotal;
                const unsigned alias = rng() % 8;
                if (alias == 1) pIndex = &count;
                if (alias == 2) pIndex = &vertexTotal;
                if (alias == 3) pCount = &vertexTotal;
                drawfx::Note("alias", alias);
                (original ? ctx.Original<AddGroupFn>(0x3f4620) : &B::AddGroup)(self, nullptr, name, pCount, pVertex, pIndex,
                                                                               vertices, indices, FormatOf(f), &box);
                drawfx::Note("totals", {count, vertexTotal, indexTotal});
                break;
            }
            case kCopyElement: {
                Fake &f = PickFormat(rng, true);
                static constexpr uint32_t kTypes[] = {1, 2, 4, 0, 3, 5, 6, 2};
                const uint32_t type = kTypes[rng() % 8];
                if (!original) ++types[type];
                f.value[2] = type;
                f.value[3] = rng() % 4;
                f.value[4] = rng() % 3 * 4;
                f.value[5] = rng() % 2 ? 0 : rng() % 2 ? kPosition : kNormal;
                f.value[6] = rng();
                const uint32_t usage = rng() % 2 ? kPosition : rng() % 2 ? kNormal : rng() % 2 ? kTexCoord : kColour;
                // The index's low byte picks the vector for types 1 and 4 (texture coordinates 0-3, colours 0-1: the
                // vectors of their item size); its high bits ride along.
                uint32_t index = type == 1 ? rng() % 4 : type == 4 ? rng() % 2 : rng() % 256;
                if (rng() % 3 == 0) index |= (rng() % 0x1000000) << 8;
                LotGeometryBuffers buffers;
                std::vector<uint32_t> pool;
                FillBuffers(rng, buffers, pool);
                uint8_t *const dest = bw.lock + rng() % 16;
                (original ? ctx.Original<CopyElementFn>(0x3f47d0) : &B::CopyElement)(self, nullptr, dest, FormatOf(f),
                                                                                    usage, index, &buffers);
                NoteLock("lock");
                break;
            }
            case kGroupBounds: {
                unsigned linkages = 0, groups = 0;
                cIGeometryDataContainer *c = MakeContainer(rng, linkages, groups);
                const unsigned calls = 1 + rng() % 3;
                for (unsigned k = 0; k < calls; ++k) {
                    float m[16];
                    RandomMatrix(rng, m);
                    const char *name = PickName(rng);
                    if (!original) {
                        std::string key(name);
                        if (self->mBoundsByName.count(key)) ++cacheHits;
                    }
                    BoundBox out;
                    RandomBox(rng, &out);
                    SpyReset();
                    BoundBox *r = (original ? ctx.Original<GroupBoundsFn>(0x3f4ba0) : &B::GroupBounds)(
                        self, nullptr, &out, name, c, m, rng() % linkages, rng() % groups);
                    drawfx::Note("returned out", r == &out);
                    NoteBox("group bounds", out);
                    SpyReset();
                }
                c->Release();
                break;
            }
            case kLotFormat: {
                static constexpr uint32_t kHigh[] = {0, 0x80, 0xffffff00, 0x12345600};
                const uint32_t flags = (rng() % 128) | kHigh[rng() % 4];
                bw.out.format = rng() % 5 == 0 ? FormatOf(bw.formats[rng() % kFormats]) : nullptr;
                (original ? ctx.Original<FormatFn>(0x3bba30) : &nTSSG::LotGeometryVertexFormat)(&flags, &bw.out.format);
                drawfx::Note("format", Ptr(bw.out.format));
                break;
            }
            case kCopyWords: {
                static constexpr uint32_t kRvas[3] = {0x3f4300, 0x3f4330, 0x3f4360};
                static constexpr CopyFn kOurs[3] = {&nTSSG::CopyWords4, &nTSSG::CopyWords8, &nTSSG::CopyWords12};
                const unsigned which = rng() % 3;
                const uint32_t item = 4 * (which + 1);
                std::vector<uint32_t> pool(6 * 3);
                for (uint32_t &x : pool) x = rng();
                nTSSG::SkirtVectorSpan span{pool.data(), pool.data() + (rng() % 6) * (which + 1), nullptr};
                static constexpr uint32_t kStrides[] = {0, 4, 12, 16, 24, 36, 48};
                const uint32_t stride = rng() % 2 ? item : kStrides[rng() % 7];
                drawfx::Note("copy", {which, stride});
                (original ? ctx.Original<CopyFn>(kRvas[which]) : kOurs[which])(stride, &span, bw.lock + rng() % 16);
                NoteLock("copied");
                break;
            }
            default: break;
            }
            sgfx::MarkStep(ctx, "after op");
            NoteNode("after", base);
        }
        Drop(base);
    });
    mgfx::w.manager.Drop();
    static const char *const kOpNames[kOps] = {"AddElement", "ComputeBounds", "AddGroup", "CopyElement", "GroupBounds",
                                               "LotFormat", "CopyWords"};
    for (unsigned k = 0; k < kOps; ++k)
        if (hits[k] < 40) ctx.Fail("%s hit %u times", kOpNames[k], hits[k]);
    if (cacheHits < 40) ctx.Fail("cache hits %u", cacheHits);
    if (inverted < 5) ctx.Fail("zeroed boxes %u", inverted);
    for (uint32_t t : {1u, 2u, 4u})
        if (types[t] < 15) ctx.Fail("element type %u hit %u times", t, types[t]);
}

// The base's deleting destructor 0x315a10 (slot 50 of its own vtable) run on a merged node's base part, as a derived
// destructor's tail would: the cached boxes and the cGeometryNode part (elements, records, subsets) gone, the block
// freed for flag bit 0 only (other bits ignored), self returned. The merged node's own members are never destroyed
// (both sides leak the same few blocks), and with no free the block stays (leaked too).
DIFF_TEST(SG_BaseGeometryNode_DeletingDestruct, 0x315a10)
{
    Scope scope;
    using Self = cBaseGeometryNode;
    using AddElementFn = void(__fastcall *)(Self *, void *, const char *, uint32_t, cIVertexFormat *, uint32_t, uint32_t,
                                            uint32_t, uint32_t, const BoundBox *);
    using DeleteFn = Self *(__fastcall *)(Self *, void *, uint32_t);
    unsigned freedBlocks = 0, kept = 0, filled = 0;
    sgfx::CheckSides(ctx, "deleting destructor", 160, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        Self *const self = BaseNode(base);
        // 0-3 elements with their records (formats counted), 0-3 cached boxes.
        const unsigned elements = rng() % 4;
        for (unsigned k = 0; k < elements; ++k) {
            Fake &f = PickFormat(rng, true);
            BoundBox box;
            RandomBox(rng, &box);
            (original ? ctx.Original<AddElementFn>(0x3f48a0) : &B::AddElement)(
                self, nullptr, PickName(rng), rng() % 8, FormatOf(f), rng() % 64, rng() % 64, rng() % 32, rng() % 40, &box);
        }
        for (unsigned k = rng() % 4; k > 0; --k) RandomBox(rng, &self->mBoundsByName[PickName(rng)]);
        if (!original && (elements || !self->mBoundsByName.empty())) ++filled;
        NoteNode("before", base);
        static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0xfffffffe, 0xffffffff};
        const uint32_t flags = kFlags[rng() % 6];
        if (!original) ++((flags & 1) ? freedBlocks : kept);
        drawfx::Note("flags", flags);
        sgfx::MarkStep(ctx, "delete");
        difftest::FreeRecorder freed;
        Self *const r = (original ? ctx.Original<DeleteFn>(0x315a10) : &B::DeletingDestruct)(self, nullptr, flags);
        freed.Stop();
        drawfx::Note("returned self", uint32_t(r == self));
        drawfx::Note("block freed", uint32_t(freed.Freed(base)));
        size_t sizes[64];
        const size_t n = freed.SortedSizes(sizes, 64);
        drawfx::Call c;
        c.note = "freed";
        for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
        drawfx::gLog.push_back(std::move(c));
        NoteRefs("refs after");
        sgfx::gPool.NoteCounts();
    });
    mgfx::w.manager.Drop();
    if (freedBlocks < 30 || kept < 30) ctx.Fail("flag cases: freed %u, kept %u", freedBlocks, kept);
    if (filled < 60) ctx.Fail("filled nodes %u", filled);
}
