// Differential tests of nGZSceneGraph::cAlphaSortBuilder as a whole class (lane 261127p, scenegraph SG-ALPHA;
// src/sg/cAlphaSortBuilder.h), on our cGeometryBuilder base. The fixture is tests/sg_geometry_builder_fixture.h (the
// tape, the world, the containers, the builder's faces). Each side's builder comes from its own factory: the game's
// 0xa92550 and ours Create.
//
//   sg_alpha_sort_builder_slots     random calls through the builder's three faces: cIGeometryBuilder's behaviour slots,
//                                   QueryInterface through either face, the type info, Write and Read (tapes it or
//                                   the other builder wrote: versions, entry counts at the signed edge and past the
//                                   tape, names in another case, any words), GetName, SetValue (names differing only
//                                   in case, empty). Bodies: the factory 0xa92550, the constructor 0xa914f0, the
//                                   destructors 0xa91640 / 0xa91830, QueryInterface 0xa92630 (thunk 0xa92618), Read
//                                   0xa92680, GetTypeInfo 0xa93bb0, Write 0xa93c40, GetName 0xa918e8, SetValue 0xa91860
//                                   (thunk 0xa91850).
//   sg_alpha_sort_builder_classify  0xa93980 and 0xa925e0 called directly: random and planted triangles (a corner on the
//                                   other's plane, degenerate planes, NaN), shared vertex numbers (the point's taken
//                                   as 16 bits, the plane's whole), each answer.
//   sg_alpha_sort_builder_combine   0xa93b40 over every pair of answers 0-3 and values outside them.
//   sg_alpha_sort_builder_erase     0xa92a30 called directly on pair tables (empty lines, lines left empty, columns at
//                                   the signed edges, ends that wrap).
//   sg_alpha_sort_builder_depend    0xa91900 called directly on iterator fakes that log every call (the vector one can
//                                   answer each read of a corner differently), over pair tables already holding
//                                   entries or with narrowed accepted ranges.
//   sg_alpha_sort_builder_sort      0xa92b20 called directly over random pair tables (ties, entries naming triangles
//                                   past the count), its indices from a logging fake, into a container of ours.
//   sg_alpha_sort_builder_build     Build (0xa935d0 behind 0xa925fd) over synthetic containers: named triangle-list
//                                   groups and others, linkages with and without positions and alias lists, the
//                                   table's names in any case; the container dumped after.
//
// Left out, with the original's reasons (both sides would loop or read past a range): a group or index range whose
// count is not a multiple of 3 (Dependencies checks for the end once per three indices) and a triangle-list group with
// no indices whose linkage has positions (the pair loop's bound wraps: ORIGINAL-BUG in src); a position element place
// naming a container element without a vector per vertex (Build passes the place in the linkage's list as an element
// number: ORIGINAL-BUG in src); an erase whose end wraps from INT_MIN to near INT_MAX (some 2^32 lookups per line).
#include "difftest.h"
#include "sg_geometry_builder_fixture.h"
#include "sgfx.h"

#include "sg/cAlphaSortBuilder.h"
#include "sg/cGeometryDataContainerClass.h"
#include "word_ptr.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using namespace sgbfx;

using PairMatrix = cAlphaSortBuilder::PairMatrix;
using Triangle = cAlphaSortBuilder::Triangle;

cIGeometryBuilder *AlphaBase(void *own)
{
    return static_cast<cIGeometryBuilder *>(static_cast<cIAlphaSortBuilder *>(own));
}
const Kind kAlpha{"alpha", 0xa92550, &cAlphaSortBuilder::Create, 0x30, 0x20, cIAlphaSortBuilder::kIid, 0x2000,
                  &AlphaBase};

cIAlphaSortBuilder *Alpha(const Builder &b) { return static_cast<cIAlphaSortBuilder *>(b.own); }

// The table's entry count (+0x18; its head node at +0x14 is a heap pointer).
void TableWords(const Builder &b, std::vector<uint32_t> &words) { words.push_back(b.Word(0x18)); }
void NoteAllWords(const Builder &b) { sgbfx::NoteWords(b, &TableWords); }

void BuildWorld(uint32_t seed, drawfx::Cells &cells) { BuildBuilderWorld(seed, cells); }

const char *const kNames[] = {"body", "BODY", "Body", "hair_lod0", "", "tops", "x", "hair_LOD0"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);
const uint32_t kValues[] = {0, 1, 2, 0x7fffffff, 0x80000000u, 0xffffffffu, 0x12345678};

// ================================ the slots ================================
const uint32_t kIids[] = {0,          1,          cGeometryBuilder::kIidSerializable, cGeometryBuilder::kIidBehavior,
                          0xfb859324, 0xbbb79c90, cIAlphaSortBuilder::kIid,           cIAlphaSortBuilder::kIid + 1,
                          0xac689a41, 0x12345678};
constexpr unsigned kIidCount = sizeof(kIids) / sizeof(kIids[0]);

// A tape `from` writes, read back by `into`: the versions changed, the entry count (the SetUint32 before the entries)
// at the edges, a name in another case, a word changed, a short tape.
void WriteRead(const Builder &from, const Builder &into, std::mt19937 &rng)
{
    ClearTape();
    from.persist->Write(Writer());
    drawfx::Note("tape", uint32_t(gTape.size()));
    {
        difftest::NotCounted quiet;
        const uint32_t versions[] = {0, 1, 2, 3, 0xffffffffu};
        if (rng() % 3 == 0 && !gTape.empty()) gTape[0].words[1] = versions[rng() % 5];
        if (rng() % 4 == 0 && gTape.size() > 1) gTape[1].words[1] = versions[rng() % 5];
        // The count: the tape ends with it and two tokens an entry.
        uint32_t entries = 0;
        while (2 * entries + 1 < gTape.size() && gTape[gTape.size() - 2 * entries - 2].kind == 't') ++entries;
        const size_t countAt = gTape.size() - 2 * entries - 1;
        if (rng() % 3 == 0 && countAt < gTape.size() && !gTape[countAt].words.empty()) {
            const uint32_t counts[] = {0, entries + 1, entries + 2, entries ? entries - 1 : 0, 0xffffffffu, 0x80000000u};
            gTape[countAt].words[0] = counts[rng() % 6];
        }
        for (size_t i = countAt + 1; i < gTape.size(); ++i) {
            if (rng() % 4) continue;
            Token &t = gTape[i];
            if (t.kind == 't') t.text = kNames[rng() % kNameCount];
            else if (!t.words.empty()) t.words[0] = kValues[rng() % 7];
        }
        if (rng() % 6 == 0) gTape.resize(gTape.size() > 0 ? rng() % gTape.size() : 0); // a short tape
    }
    into.persist->Read(Reader());
    drawfx::Note("read to", uint32_t(gReader.next));
}

void Operate(const Builder &b, const Builder &other, unsigned op, std::mt19937 &rng)
{
    switch (op) {
    case 0: { // QueryInterface through either face, a null out in some
        const uint32_t iid = kIids[rng() % kIidCount];
        void *out = nullptr;
        void **const where = rng() % 8 ? &out : nullptr;
        const bool r = rng() % 2 ? b.base->QueryInterface(iid, where) : b.persist->QueryInterface(iid, where);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (!out || iid == 0xfb859324) break;
        if (iid == cIAlphaSortBuilder::kIid)
            drawfx::Note("query release", AlphaBase(out)->Release());
        else
            drawfx::Note("query release", static_cast<cIGZUnknown *>(out)->Release());
        break;
    }
    case 1:
        drawfx::Note("addref", b.persist->AddRef());
        drawfx::Note("release", b.base->Release());
        break;
    case 2: {
        cPersistTypeInfo info = b.persist->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 3:
        ClearTape();
        b.persist->Write(Writer());
        break;
    case 4: WriteRead(rng() % 2 ? other : b, b, rng); break;
    case 5: sgfx::NoteText("name", b.base->GetName()); break;
    case 6: {
        const unsigned k = rng() % 3;
        nGZEvent::cIAbstractBehaviorType *const listener =
            k < 2 ? reinterpret_cast<nGZEvent::cIAbstractBehaviorType *>(&w.extra[k]) : nullptr;
        drawfx::Note("set listener", drawfx::Norm(P(b.base->SetListener(listener))));
        break;
    }
    case 7: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            b.base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            b.base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 8:
        if (rng() % 2)
            b.base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(b.base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 9:
        b.base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {b.base->IsActive(), b.base->GetEventCount()});
        break;
    case 10: drawfx::Note("on query", uint8_t(b.base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 11: {
        const nGZEvent::cEventAttribute a = b.base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        break;
    }
    default: // 12-15: SetValue through the own face
        Alpha(b)->SetValue(kNames[rng() % kNameCount], kValues[rng() % 7]);
        break;
    }
}

void RunSlots(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "alpha slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        const Builder b = Make(kAlpha);
        const Builder other = Make(kAlpha);
        for (unsigned k = rng() % 4; k > 0; --k) Alpha(other)->SetValue(kNames[rng() % kNameCount], kValues[rng() % 7]);
        NoteAllWords(b);
        for (int k = 0; k < 48; ++k) {
            const unsigned op = rng() % 16;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(b, other, op, rng);
            if (k % 8 == 7) NoteAllWords(b);
        }
        NoteAllWords(b);
        ClearTape();
        b.persist->Write(Writer());
        b.base->SetListener(nullptr);
        Drop(other);
        Drop(b);
        side.End();
    });
    w.manager.Drop();
}

// ================================ Classify and IsSharedVertex ================================
using ClassifyFn = int32_t(__stdcall *)(const Triangle *, const Triangle *, const uint32_t *, const uint32_t *);
using SharedFn = bool(__cdecl *)(uint32_t, const uint32_t *);
using CombineFn = int32_t(__stdcall *)(int32_t, int32_t);

float Coordinate(std::mt19937 &rng)
{
    switch (rng() % 16) {
    case 0: return std::numeric_limits<float>::quiet_NaN();
    case 1: return 0.0f;
    case 2: return -0.0f;
    case 3: return 1e-20f * float(int32_t(rng() % 5) - 2);
    default: return SmallFloat(rng);
    }
}

void RandomTriangle(Triangle &t, std::mt19937 &rng)
{
    for (auto &corner : t.v)
        for (float &c : corner.v) c = rng() % 24 ? SmallFloat(rng) : Coordinate(rng);
}

uint32_t Id(std::mt19937 &rng)
{
    const uint32_t id = rng() % 6;
    switch (rng() % 8) {
    case 0: return id | 0x10000u;     // the same 16 bits, a high half
    case 1: return id | 0xffff0000u;
    default: return id;
    }
}

void RunClassify(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "alpha classify", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const ClassifyFn classify = original ? ctx.Original<ClassifyFn>(0xa93980)
                                             : reinterpret_cast<ClassifyFn>(&cAlphaSortBuilder::Classify);
        const SharedFn shared = original ? ctx.Original<SharedFn>(0xa925e0)
                                         : reinterpret_cast<SharedFn>(&cAlphaSortBuilder::IsSharedVertex);
        for (int k = 0; k < 64; ++k) {
            Triangle points, plane;
            RandomTriangle(points, rng);
            RandomTriangle(plane, rng);
            // Sometimes non-dyadic plane corners: the plane's offset then rounds, so a copy of its third corner sits
            // exactly on it only when the offset is summed in the same order as the distance.
            if (rng() % 3 == 0)
                for (auto &corner : plane.v)
                    for (float &c : corner.v) c += float(rng() % 1000) / 997.0f;
            // Planted: corners of the points on the plane (copies of its corners, the midpoint of two, or a point at
            // non-dyadic weights, whose distance is rounding noise: its sign depends on the order of the sums), a
            // degenerate plane (two corners alike).
            for (int c = 0; c < 3; ++c) {
                const unsigned pick = rng() % 6;
                if (pick == 0) points.v[c] = plane.v[rng() % 3];
                if (pick == 1)
                    for (int x = 0; x < 3; ++x) points.v[c].v[x] = (plane.v[0].v[x] + plane.v[1].v[x]) * 0.5f;
                if (pick == 2) {
                    const float s = float(rng() % 1000) / 997.0f, t = float(rng() % 1000) / 991.0f;
                    for (int x = 0; x < 3; ++x) {
                        const float base = plane.v[2].v[x];
                        points.v[c].v[x] = base + s * (plane.v[0].v[x] - base) + t * (plane.v[1].v[x] - base);
                    }
                }
            }
            if (rng() % 10 == 0) plane.v[2] = plane.v[rng() % 2];
            uint32_t pointIds[3], planeIds[3];
            for (int c = 0; c < 3; ++c) {
                pointIds[c] = Id(rng);
                planeIds[c] = rng() % 6 == 0 ? Id(rng) : uint32_t(rng() % 6);
            }
            const int32_t r = classify(&points, &plane, pointIds, planeIds);
            drawfx::Note("classify", uint32_t(r));
            const uint32_t probe = Id(rng) | (rng() % 3 == 0 ? 0x5a5a0000u : 0u);
            drawfx::Note("shared", {probe, uint8_t(shared(probe, planeIds))});
        }
    });
}

void RunCombine(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "alpha combine", 1, BuildWorld, [&](bool original, std::mt19937 &) {
        const CombineFn combine = original ? ctx.Original<CombineFn>(0xa93b40) : &cAlphaSortBuilder::Combine;
        const int32_t values[] = {0, 1, 2, 3, -1, 4, 5, 0x7fffffff, int32_t(0x80000000u)};
        for (int32_t a : values)
            for (int32_t b : values) drawfx::Note("combine", {uint32_t(a), uint32_t(b), uint32_t(combine(a, b))});
    });
}

// ================================ the pair tables ================================
void NoteMatrix(const char *label, const PairMatrix &m)
{
    drawfx::Call c;
    c.note = label;
    c.words = {m.mCount,           uint32_t(m.mLineMin), uint32_t(m.mLineMax), uint32_t(m.mEntryMin),
               uint32_t(m.mEntryMax), m.mFlag,           uint32_t(m.mLines.size())};
    for (const auto &line : m.mLines) {
        c.words.insert(c.words.end(), {uint32_t(line.first), uint32_t(line.second.mIndex),
                                       uint32_t(line.second.mEntries.size())});
        for (const auto &e : line.second.mEntries)
            c.words.insert(c.words.end(), {uint32_t(e.first), uint32_t(e.second.mIndex), uint32_t(e.second.mValue)});
    }
    drawfx::gLog.push_back(std::move(c));
}

// Lines and entries in [low, low + span), some lines left empty, the count as the entries' (or off by some).
void FillMatrix(PairMatrix &m, std::mt19937 &rng, int32_t low, uint32_t span, unsigned entries)
{
    for (unsigned k = 0; k < entries; ++k) {
        const int32_t line = low + int32_t(rng() % span), entry = low + int32_t(rng() % span);
        auto it = m.mLines.find(line);
        if (it == m.mLines.end()) it = m.mLines.emplace(line, legacygrid::MatrixLine<int32_t>(line)).first;
        if (rng() % 8 == 0) continue; // a line with no entries (or as it was)
        if (it->second.mEntries.emplace(entry, legacygrid::MatrixEntry<int32_t>(entry, int32_t(rng() % 4))).second)
            ++m.mCount;
    }
    if (rng() % 6 == 0) m.mCount += 3;
}

using EraseFn = bool(__fastcall *)(PairMatrix *, void *, int32_t, int32_t);

void RunErase(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "alpha erase columns", 48, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const EraseFn erase = original ? ctx.Original<EraseFn>(0xa92a30) : &cAlphaSortBuilder::EraseColumns;
        difftest::AllocationCounter counter;
        for (int k = 0; k < 16; ++k) {
            PairMatrix m;
            const bool edge = rng() % 4 == 0;
            const int32_t low = edge ? (rng() % 2 ? INT_MAX - 5 : INT_MIN) : int32_t(rng() % 5) - 2;
            FillMatrix(m, rng, low, 6, rng() % 20);
            int32_t first = int32_t(uint32_t(low) + rng() % 7 - 1), count = int32_t(rng() % 4);
            switch (rng() % 8) {
            case 0: // an end below the first (not from INT_MIN or INT_MIN + 1, whose end would wrap to near INT_MAX: both
                    // sides then look up some 2^32 columns per line, which the original takes minutes over)
                if (uint32_t(first) - 0x80000000u >= 2) count = -1 - int32_t(rng() % 2);
                break;
            case 1: first = INT_MAX - int32_t(rng() % 2); count = 1 + int32_t(rng() % 3); break; // the end wraps
            case 2: first = INT_MIN; count = int32_t(rng() % 3); break;
            default: break;
            }
            drawfx::Note("erase", {uint32_t(first), uint32_t(count)});
            NoteMatrix("before", m);
            drawfx::Note("answer", uint8_t(erase(&m, nullptr, first, count)));
            NoteMatrix("after", m);
        }
        drawfx::Note("blocks left", uint32_t(counter.Blocks()));
    });
}

// ================================ iterator fakes ================================
// An index list, alias list or position list as the original's range slots give it: every call logged with the
// iterator's number. A 16-bit answer carries garbage in eax's upper half; a value read past the list is made from its
// index. Vector reads can add 0.25 times a count of the reads to each component, so each read of a corner differs.
struct Source {
    const char *name;
    std::vector<uint16_t> halves;
    std::vector<std::array<float, 3>> vectors;
    bool jitter = false;
    uint32_t reads = 0;
};

constexpr unsigned kPool = 48;
// The two kinds as their own classes so slots 5 and 9 have the right shapes.
struct IndexIt {
    virtual bool QueryInterface(uint32_t iid, void **out);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
    virtual IndexIt *Clone();
    virtual bool IsEqual(const IndexIt *other);
    virtual uint32_t Get();
    virtual void Next();
    virtual void Previous();
    virtual void Advance(int32_t n);
    virtual uint32_t At(int32_t i);
    uint32_t id = 0, refs = 0;
    int32_t pos = 0;
    Source *src = nullptr;
};
struct VectorIt {
    virtual bool QueryInterface(uint32_t iid, void **out);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
    virtual VectorIt *Clone();
    virtual bool IsEqual(const VectorIt *other);
    virtual cGeometryVector<3> Get();
    virtual void Next();
    virtual void Previous();
    virtual void Advance(int32_t n);
    virtual cGeometryVector<3> At(int32_t i);
    uint32_t id = 0, refs = 0;
    int32_t pos = 0;
    Source *src = nullptr;
};

IndexIt gIndexPool[kPool];
VectorIt gVectorPool[kPool];
unsigned gIndexUsed, gVectorUsed;

uint32_t HalfAt(const Source *src, int32_t i)
{
    const uint32_t v = i >= 0 && uint32_t(i) < src->halves.size() ? src->halves[i] : uint32_t(0x100 + i) & 0xffff;
    return v | 0x5a5a0000u;
}
cGeometryVector<3> VectorAt(Source *src, int32_t i)
{
    cGeometryVector<3> out;
    const float bump = src->jitter ? 0.25f * float(src->reads++ % 5) : 0.0f;
    for (int x = 0; x < 3; ++x)
        out.v[x] = (i >= 0 && uint32_t(i) < src->vectors.size() ? src->vectors[i][x] : float(i + x)) + bump;
    return out;
}

IndexIt *NewIndex(Source *src, int32_t pos)
{
    IndexIt &it = gIndexPool[gIndexUsed % kPool];
    it.id = 0x100 + gIndexUsed++;
    it.refs = 0;
    it.pos = pos;
    it.src = src;
    return &it;
}
VectorIt *NewVector(Source *src, int32_t pos)
{
    VectorIt &it = gVectorPool[gVectorUsed % kPool];
    it.id = 0x200 + gVectorUsed++;
    it.refs = 0;
    it.pos = pos;
    it.src = src;
    return &it;
}

bool IndexIt::QueryInterface(uint32_t iid, void **) { drawfx::Note("it query", {id, iid}); return false; }
uint32_t IndexIt::AddRef() { return ++refs; }
uint32_t IndexIt::Release() { drawfx::Note("it release", id); return --refs; }
IndexIt *IndexIt::Clone() { drawfx::Note("it clone", id); return NewIndex(src, pos); }
bool IndexIt::IsEqual(const IndexIt *other) { drawfx::Note("it equal", {id, other->id}); return pos == other->pos; }
uint32_t IndexIt::Get() { drawfx::Note("it get", id); return HalfAt(src, pos); }
void IndexIt::Next() { drawfx::Note("it next", id); ++pos; }
void IndexIt::Previous() { drawfx::Note("it previous", id); --pos; }
void IndexIt::Advance(int32_t n) { drawfx::Note("it advance", {id, uint32_t(n)}); pos += n; }
uint32_t IndexIt::At(int32_t i) { drawfx::Note("it at", {id, uint32_t(i)}); return HalfAt(src, pos + i); }

bool VectorIt::QueryInterface(uint32_t iid, void **) { drawfx::Note("it query", {id, iid}); return false; }
uint32_t VectorIt::AddRef() { return ++refs; }
uint32_t VectorIt::Release() { drawfx::Note("it release", id); return --refs; }
VectorIt *VectorIt::Clone() { drawfx::Note("it clone", id); return NewVector(src, pos); }
bool VectorIt::IsEqual(const VectorIt *other) { drawfx::Note("it equal", {id, other->id}); return pos == other->pos; }
cGeometryVector<3> VectorIt::Get() { drawfx::Note("it get", id); return VectorAt(src, pos); }
void VectorIt::Next() { drawfx::Note("it next", id); ++pos; }
void VectorIt::Previous() { drawfx::Note("it previous", id); --pos; }
void VectorIt::Advance(int32_t n) { drawfx::Note("it advance", {id, uint32_t(n)}); pos += n; }
cGeometryVector<3> VectorIt::At(int32_t i) { drawfx::Note("it at", {id, uint32_t(i)}); return VectorAt(src, pos + i); }

void ResetIterators()
{
    gIndexUsed = 0;
    gVectorUsed = 0;
}

// A range over `src`: the cursor at `at` (counted), begin at 0 and end past the list (each counted).
template <class It> cGeometryRange<typename std::conditional<std::is_same<It, IndexIt>::value, uint16_t,
                                                             cGeometryVector<3>>::type>
MakeRange(Source *src, int32_t at, uint32_t size)
{
    using T = typename std::conditional<std::is_same<It, IndexIt>::value, uint16_t, cGeometryVector<3>>::type;
    It *const cursor = std::is_same<It, IndexIt>::value ? reinterpret_cast<It *>(NewIndex(src, at))
                                                        : reinterpret_cast<It *>(NewVector(src, at));
    It *const begin = std::is_same<It, IndexIt>::value ? reinterpret_cast<It *>(NewIndex(src, 0))
                                                       : reinterpret_cast<It *>(NewVector(src, 0));
    It *const end = std::is_same<It, IndexIt>::value ? reinterpret_cast<It *>(NewIndex(src, int32_t(size)))
                                                     : reinterpret_cast<It *>(NewVector(src, int32_t(size)));
    cursor->refs = begin->refs = end->refs = 1;
    cGeometryRange<T> r;
    r.mCurrent = reinterpret_cast<cIGeometryIterator<T> *>(cursor);
    r.mBegin = reinterpret_cast<cIGeometryIterator<T> *>(begin);
    r.mEnd = reinterpret_cast<cIGeometryIterator<T> *>(end);
    return r;
}

void NoteIterators()
{
    drawfx::Call c;
    c.note = "iterators";
    for (unsigned i = 0; i < gIndexUsed && i < kPool; ++i) c.words.insert(c.words.end(), {gIndexPool[i].id, gIndexPool[i].refs, uint32_t(gIndexPool[i].pos)});
    for (unsigned i = 0; i < gVectorUsed && i < kPool; ++i) c.words.insert(c.words.end(), {gVectorPool[i].id, gVectorPool[i].refs, uint32_t(gVectorPool[i].pos)});
    drawfx::gLog.push_back(std::move(c));
}

// ================================ Dependencies ================================
using DependFn = void(__fastcall *)(void *, void *, const cGeometryGroupInfo *, cGeometryRange<cGeometryVector<3>> *,
                                    cGeometryRange<uint16_t> *, cGeometryRange<uint16_t> *, PairMatrix *, PairMatrix *);

void RunDepend(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "alpha dependencies", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const DependFn depend = original ? ctx.Original<DependFn>(0xa91900) : &cAlphaSortBuilder::Dependencies;
        difftest::AllocationCounter counter;
        for (int k = 0; k < 6; ++k) {
            ResetIterators();
            const uint32_t triangles = 1 + rng() % 7, nv = 3 + rng() % 8;
            Source indices{"indices"}, aliases{"aliases"}, positions{"positions"};
            {
                difftest::NotCounted quiet;
                indices.halves.resize(3 * triangles);
                for (uint16_t &x : indices.halves) x = uint16_t(rng() % nv);
                for (uint32_t t = 0; t < triangles; ++t) // some triangles sharing corners with the one before
                    if (t && rng() % 3 == 0) indices.halves[3 * t + rng() % 3] = indices.halves[3 * (t - 1) + rng() % 3];
                aliases.halves.resize(nv);
                for (uint32_t i = 0; i < nv; ++i) aliases.halves[i] = uint16_t(rng() % 3 ? i : rng() % nv);
                positions.vectors.resize(nv);
                for (auto &p : positions.vectors)
                    for (float &x : p) x = SmallFloat(rng);
                positions.jitter = rng() % 3 == 0;
            }
            cGeometryGroupInfo info{};
            info.mIndexCount = rng() % 5 == 0 ? rng() % 30 : 3 * triangles;
            auto idx = MakeRange<IndexIt>(&indices, rng() % 3 == 0 ? int32_t(rng() % 4) : 0, 3 * triangles);
            auto alias = MakeRange<IndexIt>(&aliases, 0, nv);
            auto vec = MakeRange<VectorIt>(&positions, 0, nv);
            PairMatrix first, relation;
            if (rng() % 4 == 0) FillMatrix(first, rng, 0, triangles, rng() % 6);
            if (rng() % 4 == 0) FillMatrix(relation, rng, 0, triangles, rng() % 6);
            if (rng() % 4 == 0) { // narrowed accepted ranges
                first.mLineMin = int32_t(rng() % 3);
                first.mEntryMax = int32_t(rng() % 4);
                relation.mLineMax = int32_t(rng() % 4);
                relation.mEntryMin = int32_t(rng() % 3);
            }
            drawfx::Note("case", {triangles, nv, info.mIndexCount, uint8_t(positions.jitter)});
            depend(nullptr, nullptr, &info, &vec, &idx, &alias, &first, &relation);
            NoteMatrix("first", first);
            NoteMatrix("relation", relation);
            NoteIterators();
            drawfx::Note("cursor", drawfx::Norm(P(idx.mCurrent)));
        }
        drawfx::Note("blocks left", uint32_t(counter.Blocks()));
    });
}

// ================================ SortGroup ================================
using SortFn = void(__stdcall *)(cIGeometryDataContainer *, const cGeometryGroupInfo *, cGeometryRange<uint16_t> *,
                                 PairMatrix *, PairMatrix *, uint32_t);

void RunSort(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "alpha sort", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const SortFn sort = original ? ctx.Original<SortFn>(0xa92b20) : &cAlphaSortBuilder::SortGroup;
        SideScope side(ctx, original);
        cIGeometryDataContainer *const f = NewBox();
        f->AddLinkage();
        f->SetLinkageReferencedSize(0, 16);
        const uint32_t groups = 1 + rng() % 3;
        for (uint32_t g = 0; g < groups; ++g) f->AddGroup(2, kNames[rng() % kNameCount], 0, -1);
        for (int k = 0; k < 6; ++k) {
            ResetIterators();
            const uint32_t triangles = rng() % 9;
            Source indices{"indices"};
            {
                difftest::NotCounted quiet;
                indices.halves.resize(3 * triangles + rng() % 3);
                for (uint16_t &x : indices.halves) x = uint16_t(rng() % 16);
            }
            cGeometryGroupInfo info{};
            info.mIndex = rng() % groups;
            info.mIndexCount = rng() % 6 == 0 ? rng() % 30 : 3 * triangles + rng() % 3;
            auto idx = MakeRange<IndexIt>(&indices, rng() % 3 == 0 ? int32_t(rng() % 4) : 0,
                                          uint32_t(indices.halves.size()));
            PairMatrix first, relation;
            const uint32_t span = (info.mIndexCount / 3) + (rng() % 3 == 0 ? 2 : 0) + 1;
            const int32_t low = rng() % 5 == 0 ? -1 : 0;
            // Dense tables give ties on the fewest entries; sparse ones leave triangles with none.
            FillMatrix(first, rng, low, span, rng() % 2 ? rng() % (3 * span + 1) : rng() % 4);
            FillMatrix(relation, rng, low, span, rng() % (2 * span + 1));
            const uint32_t value = kValues[rng() % 7];
            drawfx::Note("case", {triangles, info.mIndex, info.mIndexCount, value});
            NoteMatrix("first before", first);
            sort(f, &info, &idx, &first, &relation, value);
            NoteMatrix("first", first);
            NoteMatrix("relation", relation);
            NoteIterators();
            Dump(f);
        }
        side.End();
    });
    w.manager.Drop();
}

// ================================ Build ================================
void MakeGeometry(cIGeometryDataContainer *f, std::mt19937 &rng)
{
    // Build reads the positions as the container element numbered by the position element's place in its linkage's
    // list (ORIGINAL-BUG in src), so elements 0 and 1 are positions (linkage 0's, the second a later repetition) and
    // every linkage has the same vertex count: whichever element a place names has a vector for each vertex.
    const uint32_t links = rng() % 10 == 0 ? 0 : 1 + rng() % 3;
    const uint32_t nv = 3 + rng() % 10;
    for (uint32_t l = 0; l < links; ++l) {
        f->AddLinkage();
        f->SetLinkageReferencedSize(l, nv);
        if (l == 0) {
            AddElement(f, l, kPosition, 0, 2, nv, rng);
            AddElement(f, l, kPosition, 1, 2, nv, rng);
        } else {
            // The position: block 2 (found), another block, a later repetition, or none.
            const unsigned kind = rng() % 8;
            if (kind < 6) AddElement(f, l, 0x3bd70105, 0, 4, nv, rng); // an element before it
            const uint32_t block = kind == 6 ? 3 : 2;
            if (kind != 7) AddElement(f, l, kPosition, rng() % 6 == 0 ? 1 : 0, block, nv, rng);
        }
        for (uint32_t which = 0; which < 3; ++which) {
            if (rng() % 2) continue;
            std::vector<uint16_t> list(nv);
            for (uint16_t &x : list) x = uint16_t(rng() % nv);
            f->SetLinkageAliases(l, which, list.data(), nv);
        }
    }
    if (!links) return;
    const uint32_t groups = rng() % 8 == 0 ? 0 : 1 + rng() % 6;
    for (uint32_t g = 0; g < groups; ++g) {
        const uint32_t prims[] = {2, 2, 2, 2, 0, 1, 3};
        const uint32_t prim = prims[rng() % 7];
        const uint32_t link = rng() % links;
        const int32_t word10 = rng() % 4 ? -1 : int32_t(rng() % 3);
        f->AddGroup(prim, kNames[rng() % kNameCount], link, word10);
        // A triangle list always has indices (see the file's head); the others may have none.
        if (prim != 2 && rng() % 4 == 0) continue;
        const uint32_t count = 3 * (1 + rng() % 7);
        std::vector<uint16_t> list(count);
        for (uint16_t &x : list) x = uint16_t(rng() % nv);
        f->SetGroupVertexIndices(g, list.data(), count);
    }
}

void RunBuild(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    sgfx::CheckSides(ctx, "alpha build", 160, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        cIGeometryDataContainer *f = NewBox();
        MakeGeometry(f, rng);
        Dump(f);
        const Builder b = Make(kAlpha);
        for (unsigned k = 1 + rng() % 4; k > 0; --k) Alpha(b)->SetValue(kNames[rng() % kNameCount], kValues[rng() % 7]);
        NoteAllWords(b);
        const unsigned builds = 1 + (rng() % 4 == 0);
        for (unsigned k = 0; k < builds; ++k) {
            sgfx::MarkStep(ctx, k ? "second build" : "build");
            b.base->Build(f);
            Dump(f);
        }
        if (rng() % 6 == 0) { // a container without groups, or with nothing at all
            cIGeometryDataContainer *empty = NewBox();
            if (rng() % 2) {
                empty->AddLinkage();
                empty->SetLinkageReferencedSize(0, 3);
            }
            sgfx::MarkStep(ctx, "empty build");
            b.base->Build(empty);
            Dump(empty);
        }
        NoteAllWords(b);
        Drop(b);
        if (rng() % 8 == 0) { // an empty table builds nothing, even on no container
            const Builder bare = Make(kAlpha);
            sgfx::MarkStep(ctx, "null build");
            bare.base->Build(nullptr);
            Drop(bare);
        }
        side.End();
    });
    w.manager.Drop();
}

} // namespace

DIFF_TEST(sg_alpha_sort_builder_slots, 0xa92550) { RunSlots(ctx); }

DIFF_TEST(sg_alpha_sort_builder_classify, 0xa93980) { RunClassify(ctx); }

DIFF_TEST(sg_alpha_sort_builder_combine, 0xa93b40) { RunCombine(ctx); }

DIFF_TEST(sg_alpha_sort_builder_erase, 0xa92a30) { RunErase(ctx); }

DIFF_TEST(sg_alpha_sort_builder_depend, 0xa91900) { RunDepend(ctx); }

DIFF_TEST(sg_alpha_sort_builder_sort, 0xa92b20) { RunSort(ctx); }

DIFF_TEST(sg_alpha_sort_builder_build, 0xa935d0) { RunBuild(ctx); }
