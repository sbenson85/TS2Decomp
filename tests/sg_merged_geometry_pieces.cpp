// Differential tests for row LT3a3 (lane 261113g): the world lot's geometry buffers filler 0x3bbf30 and
// cMergedGeometryNode's piece builders (0x34e880 BuildPieces, 0x34ef50 AddSource), and (lane 261113h) its subset name
// list 0x3500b0. Each original at its RVA against ours on
// recording fakes (tests/ts_services_fixture.h).
//
// The allocation log (AllocLog): while a side runs, the image's operator new / deletes (0x824632, 0x824624, 0x82540f)
// and ours jump to the recorder, which logs every allocation's size and every delete's block (by the number of its
// allocation inside the window, 0xffff a block from before) in the event log, in order with the calls.
//
// SG_LotGeometryBuffers_Fill (0x3bbf30, __cdecl (container, matrix, vector)): the container's slot 39 (CountLinkages,
// logged) answers 0-3 first, then on each later ask the same or (a quarter of the time) less, so the loop stops early.
// Stood in on both sides: FindLinkedElementPosition 0xaedfa0 (logs its arguments; answers a drawn position or -1 per
// call), LinkedVectors3 / LinkedVectors2 / LinkedWords (0xaee9f0 / 0xaee820 / 0xaee0f0: log, write {cursor, begin, end}
// of counted fakes, a cursor per kind; the cursor's Clone (slot 3, uncounted) answers a clone fake, the cursor itself or
// null), AppendTransformedRange 0x2f55f0 (logs the by-value range, which record member it fills, the usage and both
// matrices' words; appends 0-4 drawn elements; releases the range), AppendVector2Range 0x298730 and AppendWordRange
// 0x3bb550 (log the range and the member; append 0-4 drawn elements). Run for real: the matrices (InverseMatrix3,
// TransposeMatrix) over drawn words (NaN payloads, infinities, -0, singular rows among them), the vector's clear and
// resize (it starts with 0-3 records holding values, some spare capacity), the records' construction (LotGeometryBuffers'
// Clear) and the range releases. Compared: the event log (with the allocation log), the vector's size and capacity, every
// record's eight vectors (size, capacity, words) and flag word, every fake's count and words.
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/GeometryRangeCopy.h"
#include "sg/SGUtilities.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cIndexedIterator.h"
#include "sg/cLotSkirt.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cMergedGeometryNode.h"
#include "compgeom/Matrix4.h"
#include "compgeom/Rigid.h"

#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

#include <windows.h>

namespace mergedpieces_test {

using namespace svcfx;
using lotimpdisp_test::Take;
using nTSSG::LotGeometryVectors;
using nTSSG::cMergedPieceNames;
using cMergedGeometryPiece_t = nTSSG::cMergedGeometryPiece;

enum : uint32_t {
    evNew = 0x7a00, evDelete, evFind, evLinked, evAppend3, evAppend2, evAppendWords, evClone,
};

// ---- the allocation log ----
struct AllocLog {
    static constexpr int kMax = 128;
    static inline void *sBlocks[kMax];
    static inline int sCount = 0;
    static inline bool sRecording = false, sBusy = false;
    static inline DWORD sThread = 0;

    static bool Logging() { return sRecording && !sBusy && GetCurrentThreadId() == sThread; }
    static void *__cdecl New(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (Logging()) {
            sBusy = true;
            if (sCount < kMax) sBlocks[sCount] = block;
            ++sCount;
            Ev(evNew), Ev(uint32_t(size));
            sBusy = false;
        }
        return block;
    }
    static void Free(void *block)
    {
        if (!block) return;
        if (Logging()) {
            sBusy = true;
            uint32_t which = 0xffff;
            for (int i = 0; i < sCount && i < kMax; ++i)
                if (sBlocks[i] == block) which = uint32_t(i);
            Ev(evDelete), Ev(which);
            sBusy = false;
        }
        std::free(block);
    }
    static void __cdecl Sized(void *block, size_t) { Free(block); }
    static void __cdecl Unsized(void *block) { Free(block); }

    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&New)};
    shape::CodePatch imageSized{0x824624u, reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch imageUnsized{0x82540fu, reinterpret_cast<const void *>(&Unsized)};
    shape::CodePatch oursNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&New)};
    shape::CodePatch oursSized{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                               reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch oursUnsized{reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)),
                                 reinterpret_cast<const void *>(&Unsized)};

    AllocLog() { sThread = GetCurrentThreadId(); }
    ~AllocLog() { sRecording = false, sThread = 0; }
    AllocLog(const AllocLog &) = delete;
    AllocLog &operator=(const AllocLog &) = delete;
    // The window: the event log reserved first, so the log's own growth never allocates inside it.
    static void Begin()
    {
        gEv.reserve(1 << 14);
        sCount = 0;
        sRecording = true;
    }
    static void End() { sRecording = false; }
};

// ---- the filler's world ----
enum : unsigned { fContainer = 0, fCursor3 = 1, fCursorNormal, fCursor2, fCursorWords, fBegin, fEnd, fClone };
constexpr unsigned kFinds = 3 * 8, kAppends = 3 * 8;

struct FillWorld {
    uint32_t links = 0;
    uint32_t linkAnswers[4] = {};      // slot 39's answers after the first
    uint32_t find[kFinds] = {};        // per call: a position or 0xffffffff
    uint32_t count[kAppends] = {};     // per append call: 0-4 elements
    uint32_t words[kAppends][4][3] = {};
    uint32_t clone[4] = {};            // per cursor kind: what Clone answers (a fake index, or 99 null)
    uint32_t matrix[16] = {};
    uint32_t initialRecords = 0, spare = 0;
    uint32_t initialWords[3][3] = {};
};
FillWorld gFw;
unsigned gLinkAsks, gFindCalls, gAppendCalls;
const std::vector<LotGeometryVectors> *gOut;

// Where an out vector is: its byte offset in the output vector's records.
uint32_t Member(const void *out) { return P(out) - P(gOut->data()); }

uint32_t CountLinkages(Obj *, uint32_t *) // the container's slot 39
{
    const unsigned k = gLinkAsks++;
    return k == 0 ? gFw.links : gFw.linkAnswers[(k - 1) % 4];
}
uint32_t CloneOf(Obj *self, uint32_t *) // a cursor's slot 3: uncounted
{
    Ev(evClone), Ev(self->id);
    return self->value[0] == 99 ? 0u : P(&F(self->value[0]));
}

uint32_t __cdecl StandFind(void *container, uint32_t link, uint32_t identity, uint32_t repetition, uint32_t format)
{
    Ev(evFind), Ev(Norm(P(container))), Ev(link), Ev(identity), Ev(repetition), Ev(format);
    return gFw.find[gFindCalls++ % kFinds];
}
void Linked(uint32_t kind, uint32_t *out, void *container, uint32_t link, uint32_t position, unsigned cursor)
{
    Ev(evLinked), Ev(kind), Ev(Norm(P(out))), Ev(Norm(P(container))), Ev(link), Ev(position);
    out[0] = P(&F(cursor)), ++F(cursor).refs;
    out[1] = P(&F(fBegin)), ++F(fBegin).refs;
    out[2] = P(&F(fEnd)), ++F(fEnd).refs;
}
void *__cdecl StandLinked3(uint32_t *out, void *container, uint32_t link, uint32_t position) // 0xaee9f0
{
    // The positions' and the normals' ranges by call order within a record (positions first when both are there).
    Linked(3, out, container, link, position, gFindCalls % 8 == 1 ? fCursor3 : fCursorNormal);
    return out;
}
void *__cdecl StandLinked2(uint32_t *out, void *container, uint32_t link, uint32_t position) // 0xaee820
{
    Linked(2, out, container, link, position, fCursor2);
    return out;
}
void *__cdecl StandLinkedWords(uint32_t *out, void *container, uint32_t link, uint32_t position) // 0xaee0f0
{
    Linked(1, out, container, link, position, fCursorWords);
    return out;
}
// The path counters (ours' side only): per stream kind (0 positions, 1 normals, 2 texture coordinates, 3 colours), how
// often a found stream came out empty and how often not.
bool gCounting;
unsigned gEmpty[4], gFull[4];
template <unsigned N, class V> void Append(V *out)
{
    const unsigned k = gAppendCalls++ % kAppends;
    if (gCounting) {
        const unsigned kind = N == 2 ? 2 : N == 1 ? 3 : gFindCalls % 8 == 1 ? 0 : 1;
        ++(out->empty() && gFw.count[k] == 0 ? gEmpty : gFull)[kind];
    }
    for (uint32_t i = 0; i < gFw.count[k]; ++i) {
        typename V::value_type e;
        std::memcpy(&e, gFw.words[k][i], N * 4);
        out->push_back(e);
    }
}
// 0x2f55f0 (range by value, out, usage, positions matrix, normals matrix).
void __cdecl StandAppend3(uint32_t cursor, uint32_t begin, uint32_t end, std::vector<nTSSG::SkirtVector3> *out,
                          uint32_t usage, const uint32_t *m4, const uint32_t *m3)
{
    Ev(evAppend3), Ev(Norm(cursor)), Ev(Norm(begin)), Ev(Norm(end)), Ev(Member(out)), Ev(uint32_t(out->size()));
    Ev(usage), Ev(Norm(P(m4))), Ev(Norm(P(m3)));
    for (unsigned i = 0; i < 16; ++i) Ev(m4[i]);
    for (unsigned i = 0; i < 9; ++i) Ev(m3[i]);
    Append<3>(out);
    for (uint32_t w : {end, begin, cursor})
        if (w) --reinterpret_cast<Obj *>(uintptr_t(w))->refs;
}
void __cdecl StandAppend2(const uint32_t *range, std::vector<nGZSceneGraph::cGeometryVector<2>> *out) // 0x298730
{
    Ev(evAppend2), Ev(Norm(P(range))), Ev(Norm(range[0])), Ev(Norm(range[1])), Ev(Norm(range[2])), Ev(Member(out));
    Append<2>(out);
}
void __cdecl StandAppendWords(const uint32_t *range, std::vector<uint32_t> *out) // 0x3bb550
{
    Ev(evAppendWords), Ev(Norm(P(range))), Ev(Norm(range[0])), Ev(Norm(range[1])), Ev(Norm(range[2])), Ev(Member(out));
    Append<1>(out);
}

uint32_t DrawFloat(std::mt19937 &gen)
{
    static const uint32_t kSpecial[] = {0x7fc00000u, 0x7fa00001u, 0xffc00123u, 0x7f800000u, 0xff800000u,
                                        0x80000000u, 0x00000000u, 0x3f800000u, 0x00000001u};
    if (gen() % 6 == 0) return kSpecial[gen() % 9];
    const float f = float(int32_t(gen() % 2001) - 1000) / 250.0f;
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

FillWorld DrawFill(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    FillWorld w;
    w.links = draw(8) == 0 ? 0 : 1 + draw(3);
    for (uint32_t &a : w.linkAnswers) a = draw(4) ? w.links : draw(w.links + 1);
    for (uint32_t &f : w.find) f = draw(3) ? draw(6) : 0xffffffffu;
    for (uint32_t &c : w.count) c = draw(4) == 0 ? 0 : draw(5);
    for (auto &e : w.words)
        for (auto &v : e)
            for (uint32_t &x : v) x = DrawFloat(gen);
    static const uint32_t kClones[] = {fClone, 99, 0};
    for (unsigned k = 0; k < 4; ++k) {
        const uint32_t c = kClones[draw(8) == 0 ? 1 : draw(5) == 0 ? 2 : 0];
        w.clone[k] = c == 0 ? fCursor3 + k : c;
    }
    for (uint32_t &x : w.matrix) x = DrawFloat(gen);
    if (draw(6) == 0) { // a singular rotation part: two equal rows
        for (unsigned k = 0; k < 3; ++k) w.matrix[4 + k] = w.matrix[k];
    }
    w.initialRecords = draw(4);
    w.spare = draw(3) ? 0 : draw(4);
    for (auto &r : w.initialWords)
        for (uint32_t &x : r) x = DrawFloat(gen);
    return w;
}

void BeginFill(const FillWorld &w)
{
    ResetAll();
    gFw = w;
    gLinkAsks = gFindCalls = gAppendCalls = 0;
    F(fContainer).Set(39, 0, 0u, &CountLinkages);
    for (unsigned k = 0; k < 4; ++k) {
        Obj &c = F(fCursor3 + k);
        c.Set(3, 0, 0u, &CloneOf);
        c.value[0] = w.clone[k];
        c.Values("d");
    }
    for (unsigned f : {fCursor3, fCursorNormal, fCursor2, fCursorWords, fBegin, fEnd}) F(f).refs = 1;
}

void Vectors(Blob &b, const void *vector, size_t itemWords)
{
    const auto *v = static_cast<const uint32_t *const *>(vector);
    const uint32_t bytes = P(v[1]) - P(v[0]);
    b.push_back(bytes / 4 / uint32_t(itemWords)), b.push_back((P(v[2]) - P(v[0])) / 4 / uint32_t(itemWords));
    for (const uint32_t *p = v[0]; p != v[1]; ++p) b.push_back(*p);
}

Blob EndFill(const std::vector<LotGeometryVectors> &out)
{
    Blob b = Take(0);
    b.push_back(uint32_t(out.size())), b.push_back(uint32_t(out.capacity()));
    for (const LotGeometryVectors &r : out) {
        Vectors(b, &r.mPositions, 3);
        Vectors(b, &r.mNormals, 3);
        for (const auto &t : r.mTexCoords) Vectors(b, &t, 2);
        for (const auto &c : r.mColours) Vectors(b, &c, 1);
        uint32_t flags;
        std::memcpy(&flags, &r.mFlags, 4);
        b.push_back(flags);
    }
    CaptureFakes(b);
    return b;
}

// ---- BuildPieces' world ----
enum : uint32_t { evFill = 0x7a20, evSet, evSprintf, evAppendIndex, evAddPiece, evBounds, evMaterial, evBuild, evFirstShape,
                  evSlot50 };
enum : unsigned { fNode = 0, fBContainer = 1, fShape, fSource, fRangeCursor, fRangeBegin, fRangeEnd };
constexpr unsigned kGroups = 4;

const char *const kGroupNames[] = {"body", "", "a_group_name_long_enough_for_the_heap", "Body"};
const char *const kMaterials[] = {"mat", "a_material_name_long_enough_for_the_heap", ""};

struct PieceGroup {
    uint32_t info[7] = {};       // the group info's words (the link and the name set apart)
    uint32_t link = 0, name = 0;
    uint32_t material = 0;       // an index of kMaterials, or 99: none (no piece filed)
    uint32_t setLong = 0, sprintfLen = 0;
    uint32_t indices = 0, indexWords[4] = {};
    uint32_t box[6] = {};
    bool altBox = false, keep = false;
};
struct PieceWorld {
    uint32_t groups = 0, countAnswers[4] = {};
    uint32_t records = 0;
    uint32_t recCount[3][8] = {};
    uint32_t recWords[3][8][4][3] = {};
    uint32_t recFlags[3] = {};
    PieceGroup group[kGroups];
    uint32_t altBox[6] = {};
    bool nullSource = false;
    uint32_t matrix[16] = {};
};
PieceWorld gPw;
unsigned gCountAsks, gCurrent, gInfoCalls;
float gMatrix[16];
float gAltBox[6];
std::vector<cMergedGeometryPiece_t *> gKept;
// The path counters (ours' side only): 0 no group, 1 no material, 2 an early stop, 3 a null source, 4 a piece kept, 5 a
// bounds name on the heap, 6 slot 55 answering another box than its out.
bool gPieceCounting;
unsigned gPiecePaths[7];

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (const char *p = s; p && *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    return s ? h : 0;
}

uint32_t CountGroups(Obj *, uint32_t *) // the container's slot 44, re-asked at every turn
{
    const unsigned k = gCountAsks++;
    return k == 0 ? gPw.groups : gPw.countAnswers[(k - 1) % 4];
}
uint32_t GroupInfo(Obj *, uint32_t *args) // slot 45 (out, index)
{
    gCurrent = args[1] % kGroups;
    ++gInfoCalls;
    const PieceGroup &g = gPw.group[gCurrent];
    auto *const info = reinterpret_cast<nGZSceneGraph::cGeometryGroupInfo *>(uintptr_t(args[0]));
    info->mIndex = g.info[0], info->mPrimType = g.info[1], info->mIndexCount = g.info[2];
    info->mLinkIndex = g.link, info->mDrawOrder = int32_t(g.info[3]), info->mName = kGroupNames[g.name];
    info->mBoneCount = g.info[4];
    return args[0];
}
uint32_t GroupIndices(Obj *, uint32_t *args) // slot 46 (out, index): a counted range
{
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = P(&F(fRangeCursor)), ++F(fRangeCursor).refs;
    out[1] = P(&F(fRangeBegin)), ++F(fRangeBegin).refs;
    out[2] = P(&F(fRangeEnd)), ++F(fRangeEnd).refs;
    return args[0];
}
uint32_t MaterialOf(Obj *, uint32_t *args) // the shape's slot 53 (subset name)
{
    Ev(evMaterial), Ev(TextHash(reinterpret_cast<const char *>(uintptr_t(args[0]))));
    const uint32_t m = gPw.group[gCurrent].material;
    gPiecePaths[1] += gPieceCounting && m == 99;
    return m == 99 ? 0u : P(kMaterials[m]);
}
uint32_t GroupBoundsOf(Obj *, uint32_t *args) // this node's slot 55 (out box, name, container, matrix, link, index)
{
    Ev(evBounds), Ev(TextHash(reinterpret_cast<const char *>(uintptr_t(args[1]))));
    const PieceGroup &g = gPw.group[args[5] % kGroups];
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), g.box, sizeof g.box);
    gPiecePaths[6] += gPieceCounting && g.altBox;
    return g.altBox ? P(gAltBox) : args[0];
}

template <class V, unsigned N> void FillVector(std::remove_reference_t<V> &v, uint32_t count, const uint32_t (*words)[3])
{
    for (uint32_t k = 0; k < count; ++k) {
        typename std::remove_reference_t<V>::value_type e;
        std::memcpy(&e, words[k], N * 4);
        v.push_back(e);
    }
}
void __cdecl StandFill(nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                       std::vector<LotGeometryVectors> *out) // 0x3bbf30
{
    Ev(evFill), Ev(Norm(P(container))), Ev(Norm(P(matrix))), Ev(Norm(P(out))), Ev(uint32_t(out->size()));
    out->resize(gPw.records);
    for (uint32_t r = 0; r < gPw.records; ++r) {
        LotGeometryVectors &v = (*out)[r];
        FillVector<decltype(v.mPositions), 3>(v.mPositions, gPw.recCount[r][0], gPw.recWords[r][0]);
        FillVector<decltype(v.mNormals), 3>(v.mNormals, gPw.recCount[r][1], gPw.recWords[r][1]);
        for (unsigned t = 0; t < 4; ++t)
            FillVector<decltype(v.mTexCoords[t]), 2>(v.mTexCoords[t], gPw.recCount[r][2 + t], gPw.recWords[r][2 + t]);
        for (unsigned c = 0; c < 2; ++c)
            FillVector<decltype(v.mColours[c]), 1>(v.mColours[c], gPw.recCount[r][6 + c], gPw.recWords[r][6 + c]);
        std::memcpy(&v.mFlags, &gPw.recFlags[r], 4);
    }
}
void __stdcall StandSet(void *unused, const char *shape, const char *group, cMergedPieceNames *names) // 0x34fc00
{
    Ev(evSet), Ev(Norm(P(unused))), Ev(TextHash(shape)), Ev(TextHash(group)), Ev(Norm(P(names)));
    const bool longer = gPw.group[gCurrent].setLong != 0;
    names->mGroup.mString = group;
    names->mShape.mString = shape;
    names->mName.mString = std::string(shape) + (longer ? "_sub_and_then_some_more_" : "_sub_") + group;
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...) // 0x1ad6f7: (group, source, link)
{
    va_list args;
    va_start(args, fmt);
    const char *const name = va_arg(args, const char *);
    const uint32_t source = va_arg(args, uint32_t);
    const uint32_t link = va_arg(args, uint32_t);
    va_end(args);
    Ev(evSprintf), Ev(TextHash(fmt)), Ev(fmt != nullptr && std::strcmp(fmt, "%s_%x_%d") == 0), Ev(TextHash(name)),
        Ev(Norm(source)), Ev(link);
    Ev(uint32_t(self->mString.size())), Ev(self->mRefCount), Ev(vtpair::IsTable(self->mVTable, cRZString::kVTable));
    self->mString.assign(gPw.group[gCurrent].sprintfLen, char('a' + gCurrent));
    gPiecePaths[5] += gPieceCounting && self->mString.size() > 15;
    return self;
}
void __cdecl StandAppendIndex(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out) // 0x314290
{
    const uint32_t *const w = reinterpret_cast<const uint32_t *>(range);
    Ev(evAppendIndex), Ev(Norm(P(range))), Ev(Norm(w[0])), Ev(Norm(w[1])), Ev(Norm(w[2])), Ev(Norm(P(out)));
    Ev(uint32_t(out->size()));
    const PieceGroup &g = gPw.group[gCurrent];
    for (uint32_t k = 0; k < g.indices; ++k) out->push_back(uint16_t(g.indexWords[k]));
}
void PieceDump(Blob &b, const cMergedGeometryPiece_t *piece)
{
    uint32_t vt = 0;
    std::memcpy(&vt, piece, sizeof vt);
    b.push_back(piece->mRefCount), b.push_back(vtpair::IsTable(vt, cMergedGeometryPiece_t::kVTable));
    const auto &v = piece->mBuffers;
    Vectors(b, &v.mPositions, 3);
    Vectors(b, &v.mNormals, 3);
    for (const auto &t : v.mTexCoords) Vectors(b, &t, 2);
    for (const auto &c : v.mColours) Vectors(b, &c, 1);
    uint32_t flags;
    std::memcpy(&flags, &v.mFlags, 4);
    b.push_back(flags);
    b.push_back(uint32_t(piece->mIndices.size())), b.push_back(uint32_t(piece->mIndices.capacity()));
    for (uint16_t x : piece->mIndices) b.push_back(x);
    uint32_t box[6];
    std::memcpy(box, &piece->mBox, sizeof box);
    for (uint32_t x : box) b.push_back(x);
    b.push_back(Norm(P(piece->mSource.mPtr)));
}
void __fastcall StandAddPiece(void *self, void *, const void *key, cMergedGeometryPiece_t *piece, const char *name) // 0x34f0d0
{
    Ev(evAddPiece), Ev(Norm(P(self))), Ev(Norm(P(key))), Ev(Norm(P(piece))), Ev(TextHash(name));
    {
        difftest::NotCounted bookkeeping;
        PieceDump(gEv, piece);
    }
    const bool keep = gPw.group[gCurrent].keep;
    gPiecePaths[4] += gPieceCounting && keep;
    if (keep) piece->AddRef(), gKept.push_back(piece);
}

uint32_t DrawWord(std::mt19937 &gen) { return gen() % 3 ? gen() % 7 : uint32_t(gen()); }

PieceWorld DrawPieces(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    PieceWorld w;
    w.groups = draw(8) == 0 ? 0 : 1 + draw(kGroups);
    for (uint32_t &a : w.countAnswers) a = draw(4) ? w.groups : draw(w.groups + 1);
    w.records = w.groups ? 1 + draw(3) : draw(4);
    for (uint32_t r = 0; r < 3; ++r) {
        for (uint32_t &c : w.recCount[r]) c = draw(3) == 0 ? 0 : 1 + draw(4);
        for (auto &e : w.recWords[r])
            for (auto &x : e)
                for (uint32_t &y : x) y = DrawFloat(gen);
        w.recFlags[r] = draw(0x80);
    }
    for (PieceGroup &g : w.group) {
        for (uint32_t &x : g.info) x = DrawWord(gen);
        g.link = draw(w.records ? w.records : 1);
        g.name = draw(4);
        g.material = draw(6) == 0 ? 99 : draw(3);
        g.setLong = draw(2);
        static const uint32_t kLens[] = {0, 3, 15, 16, 40};
        g.sprintfLen = kLens[draw(5)];
        g.indices = draw(5);
        for (uint32_t &x : g.indexWords) x = draw(3) ? draw(64) : uint32_t(gen());
        for (uint32_t &x : g.box) x = DrawFloat(gen);
        g.altBox = draw(5) == 0;
        g.keep = draw(4) == 0;
    }
    for (uint32_t &x : w.altBox) x = DrawFloat(gen);
    w.nullSource = draw(8) == 0;
    for (uint32_t &x : w.matrix) x = DrawFloat(gen);
    return w;
}

void BeginPieces(const PieceWorld &w)
{
    ResetAll();
    gPw = w;
    gCountAsks = gCurrent = gInfoCalls = 0;
    std::memcpy(gMatrix, w.matrix, sizeof gMatrix);
    std::memcpy(gAltBox, w.altBox, sizeof gAltBox);
    AddRange(gMatrix, sizeof gMatrix, 0x6d000000);
    AddRange(gAltBox, sizeof gAltBox, 0x6e000000);
    F(fNode).Set(55, "pxppdd", 0u, &GroupBoundsOf);
    F(fBContainer).Set(44, "", 0u, &CountGroups);
    F(fBContainer).Set(45, "xd", 0u, &GroupInfo);
    F(fBContainer).Set(46, "xd", 0u, &GroupIndices);
    F(fShape).Set(53, "x", 0u, &MaterialOf);
    for (unsigned f : {fSource, fRangeCursor, fRangeBegin, fRangeEnd}) F(f).refs = 1;
}

// ---- AddSource's world ----
struct SourceWorld {
    bool nullSource = false, noShape = false, noContainer = false;
    uint32_t shapeAnswer = 0, slot50Answer = 0;
    uint32_t transform[7] = {};
};
SourceWorld gSw;

uint32_t WorldTransform(Obj *, uint32_t *args) // the source's slot 54 (hidden out)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gSw.transform, sizeof gSw.transform);
    return args[0];
}
bool __cdecl StandFirstShape(cIGZUnknown *node, cIGZUnknown **out) // 0x3bc690
{
    Ev(evFirstShape), Ev(Norm(P(node))), Ev(Norm(P(out))), Ev(Norm(P(*out)));
    *out = gSw.noShape ? nullptr : reinterpret_cast<cIGZUnknown *>(&F(fShape));
    if (*out) ++F(fShape).refs;
    return gSw.shapeAnswer != 0;
}
bool __cdecl StandSlot50(nGZSceneGraph::cICompositionTreeNode *node, void *argument) // 0xaebc70
{
    auto *const out = static_cast<uint32_t *>(argument);
    Ev(evSlot50), Ev(Norm(P(node))), Ev(Norm(P(argument))), Ev(Norm(*out));
    *out = gSw.noContainer ? 0u : P(&F(fBContainer));
    if (*out) ++F(fBContainer).refs;
    return gSw.slot50Answer != 0;
}
void __fastcall StandBuild(void *self, void *, cIGZUnknown *source, void *shape, void *container,
                           const float *matrix) // 0x34e880
{
    Ev(evBuild), Ev(Norm(P(self))), Ev(Norm(P(source))), Ev(Norm(P(shape))), Ev(Norm(P(container))), Ev(Norm(P(matrix)));
    uint32_t words[16];
    std::memcpy(words, matrix, sizeof words);
    for (uint32_t x : words) Ev(x);
}

SourceWorld DrawSource(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    SourceWorld w;
    w.nullSource = draw(8) == 0;
    w.noShape = draw(6) == 0;
    w.noContainer = draw(6) == 0;
    w.shapeAnswer = draw(2), w.slot50Answer = draw(2);
    for (uint32_t &x : w.transform) x = DrawFloat(gen);
    if (draw(3) == 0) { // a unit quaternion
        static const float kUnit[][4] = {{0, 0, 0, 1}, {0.6f, 0, 0, 0.8f}, {0.5f, 0.5f, 0.5f, 0.5f}, {0, -0.0f, 1, 0}};
        std::memcpy(w.transform + 3, kUnit[draw(4)], 16);
    }
    return w;
}

void BeginSource(const SourceWorld &w)
{
    ResetAll();
    gSw = w;
    F(fSource).Set(54, "p", 0u, &WorldTransform);
    for (unsigned f : {fSource, fShape, fBContainer}) F(f).refs = 1;
}

} // namespace mergedpieces_test

using namespace mergedpieces_test;

DIFF_TEST(SG_LotGeometryBuffers_Fill, 0x3bbf30)
{
    using Fn = void(__cdecl *)(nGZSceneGraph::cIGeometryDataContainer *, const float *, std::vector<LotGeometryVectors> *);
    const auto original = ctx.Original<Fn>(0x3bbf30);
    AllocLog allocations;
    shape::StandIn find(0xaedfa0, &nGZSceneGraph::FindLinkedElementPosition, &StandFind);
    shape::StandIn linked3(0xaee9f0, &nGZSceneGraph::LinkedVectors3, &StandLinked3);
    shape::StandIn linked2(0xaee820, &nGZSceneGraph::LinkedVectors2, &StandLinked2);
    shape::StandIn linkedWords(0xaee0f0, &nGZSceneGraph::LinkedWords, &StandLinkedWords);
    shape::StandIn append3(0x2f55f0, &nTSSG::AppendTransformedRange, &StandAppend3);
    shape::StandIn append2(0x298730, &nGZSceneGraph::AppendVector2Range, &StandAppend2);
    shape::StandIn appendWords(0x3bb550, &nTSSG::AppendWordRange, &StandAppendWords);
    // Paths: no linkage, an early stop, a null clone, a records' resize that reallocates, one that fits; and (gEmpty /
    // gFull) each stream kind found and coming out empty or not.
    unsigned paths[5] = {};
    std::memset(gEmpty, 0, sizeof gEmpty);
    std::memset(gFull, 0, sizeof gFull);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3bbf30);
        const FillWorld w = DrawFill(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginFill(w);
            std::vector<LotGeometryVectors> out;
            out.reserve(w.initialRecords + w.spare);
            for (uint32_t i = 0; i < w.initialRecords; ++i) {
                LotGeometryVectors &r = out.emplace_back();
                r.mPositions.push_back(nGZSceneGraph::cGeometryVector<3>{});
                std::memcpy(&r.mPositions.back(), w.initialWords[i], 12);
                r.mColours[i % 2].push_back(w.initialWords[i][0]);
                const uint32_t flags = 0x7f ^ i;
                std::memcpy(&r.mFlags, &flags, 4);
            }
            const size_t capacity = out.capacity();
            float matrix[16];
            std::memcpy(matrix, w.matrix, sizeof matrix);
            gOut = &out;
            ctx.Mark(side ? "ours" : "original");
            gCounting = side == 1;
            AllocLog::Begin();
            if (side == 0) original(reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(&F(fContainer)), matrix, &out);
            else
                nTSSG::FillLotGeometryBuffers(reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(&F(fContainer)),
                                              matrix, &out);
            AllocLog::End();
            gCounting = false;
            gOut = nullptr;
            outcome[side] = EndFill(out);
            if (side == 1) {
                if (w.links == 0) ++paths[0];
                if (w.links > 0 && gLinkAsks <= w.links) ++paths[1];
                for (unsigned k = 0; k < 4; ++k)
                    if (w.clone[k] == 99) ++paths[2];
                if (w.links > 0) ++paths[out.capacity() != capacity ? 3 : 4];
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "lot geometry buffers", seed)) return;
    }
    for (unsigned k = 0; k < 5; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    for (unsigned k = 0; k < 4; ++k)
        if (gEmpty[k] < 40 || gFull[k] < 40) ctx.Fail("stream %u: empty %u, not %u", k, gEmpty[k], gFull[k]);
}

// SG_MergedGeometryNode_BuildPieces (0x34e880, thiscall (source, shape, container, matrix), ret 0x10): `this` is a fake
// whose slot 55 (GroupBounds) logs the bounds name's text, writes a drawn box into its out and answers it or (a fifth of
// the time) a test-owned box. The container's slot 44 is re-asked at every turn (the first answer 0-4, later ones the
// same or less: early stops); slot 45 writes a group's info (the link inside the records, names short, empty or on the
// heap); slot 46 a counted {cursor, begin, end}. The shape's slot 53 logs the group's name and answers a material (short,
// on the heap, empty) or null (no piece filed). The source is a counted fake or (an eighth) null. Stood in on both sides:
// FillLotGeometryBuffers 0x3bbf30 (0-3 records of drawn vectors and flags), cMergedPieceNames::Set 0x34fc00 (logs, writes
// the three names, some on the heap), cRZString::Sprintf 0x1ad6f7 (logs the format's identity, the group, the source and
// the link and the string's state; writes a text of 0-40 characters), AppendIndexRange 0x314290 (logs the range and its
// out; appends 0-4 indices) and AddPiece 0x34f0d0 (logs the node, the key, the piece, the name's text, and dumps the
// piece: count, vtable, every vector's size, capacity and words, the flags, the indices, the box and the source; a
// quarter of the time keeps a reference, released after the side). Run for real: the pieces' construction, counts and
// release (the image's cRZUnknown Release and the piece's destructor), the vectors' copies, the strings' destruction.
// Compared: the event log with the ordered allocation log, every fake's count and words.
DIFF_TEST(SG_MergedGeometryNode_BuildPieces, 0x34e880)
{
    using Fn = void(__thiscall *)(void *, void *, void *, void *, const float *);
    const auto original = ctx.Original<Fn>(0x34e880);
    AllocLog allocations;
    shape::StandIn fill(0x3bbf30, &nTSSG::FillLotGeometryBuffers, &StandFill);
    shape::StandIn set(0x34fc00, &cMergedPieceNames::Set, &StandSet);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn appendIndex(0x314290, &nTSSG::AppendIndexRange, &StandAppendIndex);
    shape::StandIn addPiece(0x34f0d0, &nTSSG::cMergedGeometryNode::AddPiece, &StandAddPiece);
    gKept.reserve(64);
    std::memset(gPiecePaths, 0, sizeof gPiecePaths);
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x34e880);
        const PieceWorld w = DrawPieces(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginPieces(w);
            gKept.clear();
            void *const node = &F(fNode);
            void *const source = w.nullSource ? nullptr : &F(fSource);
            ctx.Mark(side ? "ours" : "original");
            gPieceCounting = side == 1;
            AllocLog::Begin();
            if (side == 0) original(node, source, &F(fShape), &F(fBContainer), gMatrix);
            else
                static_cast<nTSSG::cMergedGeometryNode *>(node)->BuildPieces(
                    static_cast<cIGZUnknown *>(source), reinterpret_cast<nGZSceneGraph::cIShape *>(&F(fShape)),
                    reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(&F(fBContainer)), gMatrix);
            AllocLog::End();
            gPieceCounting = false;
            outcome[side] = Take(0);
            CaptureFakes(outcome[side]);
            for (cMergedGeometryPiece_t *piece : gKept) piece->Release();
            if (side == 1) {
                gPiecePaths[0] += w.groups == 0;
                gPiecePaths[2] += w.groups > 0 && gInfoCalls < w.groups;
                gPiecePaths[3] += w.groups > 0 && w.nullSource;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "merged pieces", seed)) return;
    }
    for (unsigned k = 0; k < 7; ++k)
        if (gPiecePaths[k] < 40) ctx.Fail("path %u hit %u times", k, gPiecePaths[k]);
}

// SG_MergedGeometryNode_AddSource (0x34ef50, thiscall on the +0x148 face (source), ret 4, al): the face is inside a fake
// standing for the node. Stood in on both sides: FirstShapeOfNode 0x3bc690 (logs the node and the cell; writes a
// counted shape fake or null; answers a drawn bool), FillGeometryContainer 0xaebc70 (logs the shape and the cell; writes a
// counted container fake or null; answers a drawn bool) and BuildPieces 0x34e880 (logs the node, the source, the shape,
// the container and the matrix's 16 words). The source's slot 54 writes a drawn transform (NaN payloads, infinities,
// -0, unit quaternions among them); the quaternion's matrix and the 4x4 matrix run for real. Compared: the returned
// byte, the event log, every fake's count and words.
DIFF_TEST(SG_MergedGeometryNode_AddSource, 0x34ef50)
{
    using Fn = uint8_t(__thiscall *)(void *, void *);
    const auto original = ctx.Original<Fn>(0x34ef50);
    shape::StandIn firstShape(0x3bc690, &nTSSG::FirstShapeOfNode, &StandFirstShape);
    shape::StandIn slot50(0xaebc70, &nGZSceneGraph::FillGeometryContainer, &StandSlot50);
    shape::StandIn build(0x34e880, &nTSSG::cMergedGeometryNode::BuildPieces, &StandBuild);
    unsigned paths[4] = {}; // a null source, no shape, no container, built
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x34ef50);
        const SourceWorld w = DrawSource(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSource(w);
            void *const face = reinterpret_cast<uint8_t *>(&F(fNode)) + nTSSG::cMergedGeometryNodeAdapters::kMergedFaceOffset;
            void *const source = w.nullSource ? nullptr : &F(fSource);
            ctx.Mark(side ? "ours" : "original");
            const uint8_t result =
                side == 0 ? original(face, source) : uint8_t(nTSSG::cMergedGeometryNodeAdapters::AddSource(face, nullptr, source));
            outcome[side] = Take(0);
            outcome[side].push_back(result);
            CaptureFakes(outcome[side]);
        }
        paths[w.nullSource ? 0 : w.noShape ? 1 : w.noContainer ? 2 : 3] += 1;
        if (!Same(ctx, outcome[0], outcome[1], "add source", seed)) return;
    }
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

namespace mergedpieces_test {

enum : uint32_t { evSvcNew = 0x7a40, evSvcFree };

// The allocator service (cell 0x10c95d4, guard 0x10c95d8) for the subset names test: slot 3 mallocs, slot 4 frees, both
// logged in the allocation log's numbering while it records (so the service strings and the vector's storage show up in
// order with the std::string temporaries' operator new / delete).
struct ServiceLog {
    static void *__fastcall Allocate(void *, void *, uint32_t bytes)
    {
        void *const block = std::malloc(bytes ? bytes : 1);
        if (AllocLog::Logging()) {
            AllocLog::sBusy = true;
            if (AllocLog::sCount < AllocLog::kMax) AllocLog::sBlocks[AllocLog::sCount] = block;
            ++AllocLog::sCount;
            Ev(evSvcNew), Ev(bytes);
            AllocLog::sBusy = false;
        }
        return block;
    }
    static void __fastcall Free(void *, void *, void *block)
    {
        if (AllocLog::Logging()) {
            AllocLog::sBusy = true;
            Ev(evSvcFree), Ev(Which(block));
            AllocLog::sBusy = false;
        }
        std::free(block);
    }
    static uint32_t Which(const void *block)
    {
        uint32_t which = block ? 0xffff : 0xfffe;
        for (int i = 0; i < AllocLog::sCount && i < AllocLog::kMax; ++i)
            if (AllocLog::sBlocks[i] == block) which = uint32_t(i);
        return which;
    }
    static inline void *sVtable[6] = {};
    alignas(8) void *object_[2] = {};
    uint32_t savedService_, savedGuard_;

    ServiceLog() : savedService_(*GameAddress<uint32_t>(0x10c95d4)), savedGuard_(*GameAddress<uint32_t>(0x10c95d8))
    {
        sVtable[3] = reinterpret_cast<void *>(&Allocate);
        sVtable[4] = reinterpret_cast<void *>(&Free);
        object_[0] = sVtable;
        *GameAddress<void *>(0x10c95d4) = object_;
        *GameAddress<int32_t>(0x10c95d8) = INT32_MIN;
    }
    ~ServiceLog()
    {
        *GameAddress<uint32_t>(0x10c95d4) = savedService_;
        *GameAddress<uint32_t>(0x10c95d8) = savedGuard_;
    }
    ServiceLog(const ServiceLog &) = delete;
    ServiceLog &operator=(const ServiceLog &) = delete;
};

// A drawn name: tokens over a small alphabet (so the drawn separators match now and then), sometimes exactly 15 or 16
// characters (the strings' inline limit), sometimes with an embedded NUL.
std::string DrawSubsetText(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const char *const kTokens[] = {"a", "b", "_", "s", "u", "[", "]", "_sub[", "aab", "mat", "x", "_sub[_sub["};
    std::string s;
    const uint32_t kind = draw(8);
    if (kind == 0) return s;
    const uint32_t tokens = kind == 7 ? 6 + draw(10) : draw(7);
    for (uint32_t i = 0; i < tokens; ++i) s += kTokens[draw(12)];
    if (draw(5) == 0) s.resize(15 + draw(2), 'z');
    if (!s.empty() && draw(8) == 0) s[draw(uint32_t(s.size()))] = '\0';
    return s;
}

struct SubsetWorld {
    std::vector<std::pair<uint32_t, std::string>> names; // the map's entries, in insertion order
    uint32_t separator = 0;
    std::vector<std::pair<std::string, std::string>> initial; // the out vector's entries before the call
    std::vector<uint32_t> initialValues;
    uint32_t spare = 0;
};

const char *const kSeparators[] = {"_sub[", "", "a", "aab", "b]", "_sub[_sub[_sub[_sub[_sub[_sub[_sub[_sub[_sub[x"};

SubsetWorld DrawSubsets(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    SubsetWorld w;
    const uint32_t count = draw(5) == 0 ? 0 : 1 + draw(6);
    for (uint32_t i = 0; i < count; ++i) w.names.push_back({draw(4) * 0x1000u, DrawSubsetText(gen)});
    w.separator = draw(2) == 0 ? 0 : draw(6);
    const uint32_t initial = draw(4);
    for (uint32_t i = 0; i < initial; ++i) {
        w.initial.push_back({DrawSubsetText(gen), DrawSubsetText(gen)});
        w.initialValues.push_back(uint32_t(gen()));
    }
    w.spare = draw(3);
    return w;
}

void DumpSubsetString(Blob &o, const nTSSG::SubsetString &s)
{
    o.push_back(uint32_t(s.size())), o.push_back(uint32_t(s.capacity()));
    for (size_t i = 0; i <= s.size(); ++i) o.push_back(uint8_t(s.c_str()[i]));
}

} // namespace mergedpieces_test

// SG_MergedGeometryNode_ListSubsetNames (0x3500b0, thiscall on the +0x148 face (out), ret 4, al): the face is inside a
// raw node buffer holding a real std::multimap<const void *, std::string> at +0x13c (0-6 entries, equal keys among them,
// so the in-order walk keeps insertion order for them; names empty, 15 or 16 characters, long, with the separator "_sub["
// at the start, middle, end, twice, or with an embedded NUL before or after it). Narrowing (docs/verification.md): the
// separator cell 0x1004888 is a constant in the game image (never written anywhere per xrefs.py), so both sides use the
// real "_sub[" separator instead of mutating 0x1004888. The out vector (std::vector of 0x34-byte entries over the
// allocator service) starts with 0-3 entries (drawn names and words) and 0-2 spare slots, so the push runs in place and
// through the reallocation. Run for real on both sides: the vector's growth, the service strings, the std::string prefix.
// Compared: the returned byte, the ordered allocation log (the service's blocks by size and number, the image's / our
// operator new / delete), the vector's size, capacity and storage block, and every entry's two strings (size, capacity,
// bytes) and word.
DIFF_TEST(SG_MergedGeometryNode_ListSubsetNames, 0x3500b0)
{
    using Fn = uint8_t(__thiscall *)(void *, nTSSG::GeometrySubsetNames *);
    using NameMap = std::multimap<const void *, std::string>;
    const auto original = ctx.Original<Fn>(0x3500b0);
    AllocLog allocations;
    ServiceLog service;
    const char *imageSeparator = nullptr;
    std::memcpy(&imageSeparator, GameAddress(0x1004888), sizeof imageSeparator);
    if (std::strcmp(imageSeparator, "_sub[") != 0) ctx.Fail("separator cell holds '%s'", imageSeparator);
    const char *const separator = nTSSG::cMergedGeometryNode::kSubsetSeparator;
    alignas(8) static uint8_t node[0x160];
    auto *const map = new (node + 0x13c) NameMap();
    if (static_cast<void *>(&reinterpret_cast<nTSSG::cMergedGeometryNode *>(node)->mNames) != map)
        ctx.Fail("mNames is not at +0x13c");
    void *const face = node + nTSSG::cMergedGeometryNodeAdapters::kMergedFaceOffset;
    // Paths: no names, a separator found, one not found, a reallocation, a long name, a NUL.
    unsigned paths[6] = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3500b0);
        const SubsetWorld w = DrawSubsets(gen);
        map->clear();
        for (const auto &e : w.names) map->emplace(reinterpret_cast<const void *>(uintptr_t(e.first)), e.second);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            nTSSG::GeometrySubsetNames out;
            out.reserve(w.initial.size() + w.spare);
            for (size_t i = 0; i < w.initial.size(); ++i) {
                nTSSG::GeometrySubsetName &e = out.emplace_back();
                e.mName = w.initial[i].first.c_str();
                e.mMaterial = w.initial[i].second.c_str();
                e.mValue = w.initialValues[i];
            }
            const size_t capacity = out.capacity();
            ctx.Mark(side ? "ours" : "original");
            AllocLog::Begin();
            const uint8_t result = side == 0 ? original(face, &out)
                                             : uint8_t(nTSSG::cMergedGeometryNodeAdapters::ListSubsetNames(face, nullptr, &out));
            AllocLog::End();
            Blob &o = outcome[side];
            o = Take(result);
            o.push_back(uint32_t(out.size())), o.push_back(uint32_t(out.capacity()));
            o.push_back(ServiceLog::Which(out.data()));
            for (const nTSSG::GeometrySubsetName &e : out) {
                DumpSubsetString(o, e.mName);
                DumpSubsetString(o, e.mMaterial);
                o.push_back(e.mValue);
            }
            if (side == 1) {
                paths[0] += w.names.empty();
                bool found = false, missed = false, longName = false, nul = false;
                for (const auto &e : w.names) {
                    (e.second.find(separator) != std::string::npos ? found : missed) = true;
                    longName = longName || e.second.size() > 15;
                    nul = nul || std::strlen(e.second.c_str()) != e.second.size();
                }
                paths[1] += found, paths[2] += missed;
                paths[3] += out.capacity() != capacity;
                paths[4] += longName, paths[5] += nul;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "subset names", seed)) break;
    }
    map->~NameMap();
    for (unsigned k = 0; k < 6; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// SG_MergedGeometryPiece_Slots (0x34b6f0 folded deleting destructor, vtable 0xdb9e18): exercises all 6 vtable slots of
// cMergedGeometryPiece (QueryInterface, AddRef, Release, deleting destructor, RemoveRef, RefCount) on both sides. On the
// original side the piece carries vtable 0xdb9e18 (so final Release runs 0x34b6f0); on ours it is constructed with `new
// cMergedGeometryPiece` (so final Release runs ~cMergedGeometryPiece). Compared: every slot's return value, the ordered
// allocation/free log (vector tidies, mSource->Release, 0x94 delete), and the source fake's refcount.
DIFF_TEST(SG_MergedGeometryPiece_Slots, 0x34b6f0)
{
    AllocLog allocations;
    unsigned paths[3] = {}; // null source, counted source, QI hit
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x34b6f0);
        const bool hasSource = gen() % 3 != 0;
        const uint32_t nPos = gen() % 5;
        const uint32_t nNorm = gen() % 5;
        uint32_t nTex[4], nCol[2];
        for (uint32_t &n : nTex) n = gen() % 4;
        for (uint32_t &n : nCol) n = gen() % 4;
        const uint32_t nIdx = gen() % 8;
        const uint32_t extraRefs = gen() % 3;
        const uint32_t qiIid = gen() % 2 ? 1u : 0x8fd79c0bu;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            F(fSource).refs = 1;
            ctx.Mark(side ? "ours" : "original");
            AllocLog::Begin();
            cMergedGeometryPiece_t *piece = nullptr;
            if (side == 0) {
                void *const raw = ::operator new(cMergedGeometryPiece_t::kSize);
                std::memset(raw, 0, cMergedGeometryPiece_t::kSize);
                piece = static_cast<cMergedGeometryPiece_t *>(raw);
                const void *const vt = GameAddress<void>(cMergedGeometryPiece_t::kVTable);
                std::memcpy(raw, &vt, sizeof vt);
                ::new (static_cast<void *>(&piece->mBuffers)) LotGeometryVectors;
                ::new (static_cast<void *>(&piece->mIndices)) std::vector<uint16_t>;
                piece->mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
                piece->mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
                piece->mSource.mPtr = nullptr;
            } else {
                piece = new cMergedGeometryPiece_t;
            }
            piece->mBuffers.mPositions.resize(nPos);
            piece->mBuffers.mNormals.resize(nNorm);
            for (unsigned t = 0; t < 4; ++t) piece->mBuffers.mTexCoords[t].resize(nTex[t]);
            for (unsigned c = 0; c < 2; ++c) piece->mBuffers.mColours[c].resize(nCol[c]);
            piece->mIndices.resize(nIdx, uint16_t(seed));
            if (hasSource) {
                piece->mSource.mPtr = reinterpret_cast<cIGZUnknown *>(&F(fSource));
                ++F(fSource).refs;
            }

            Blob &o = outcome[side];
            o.clear();
            // Slot 5: RefCount (0)
            o.push_back(piece->RefCount());
            // Slot 4: RemoveRef at 0 stays 0 without deleting
            o.push_back(piece->RemoveRef());
            // Slot 1: AddRef
            o.push_back(piece->AddRef());
            for (uint32_t r = 0; r < extraRefs; ++r) o.push_back(piece->AddRef());
            // Slot 0: QueryInterface
            void *outFace = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            const bool qiOk = piece->QueryInterface(qiIid, &outFace);
            o.push_back(qiOk);
            o.push_back(qiOk ? (outFace == piece) : (outFace == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a))));
            o.push_back(piece->RefCount());
            // Slot 4: RemoveRef when > 0
            if (qiOk) o.push_back(piece->RemoveRef());
            // Slot 2: Release down to 0 (final Release triggers slot 3 deleting destructor)
            uint32_t rem = 1;
            while (rem != 0) {
                rem = piece->Release();
                o.push_back(rem);
            }
            AllocLog::End();
            Blob ev = Take(0);
            o.insert(o.end(), ev.begin(), ev.end());
            CaptureFakes(o);
            if (side == 1) {
                paths[0] += !hasSource;
                paths[1] += hasSource;
                paths[2] += qiOk;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "merged piece slots", seed)) return;
    }
    for (unsigned k = 0; k < 3; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}
