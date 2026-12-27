// Differential tests for row LT2b2d of the lot imposter manager (lane 261112a, scenegraph; src/sg/cLotImposterManager.h):
// saving a generated imposter by instance (0x369cc0) and by name (0x36a6f0), the save entry (0x369ae0) and the image
// writer's caller that writes every image as a .png (0x366980).
//
// The manager is a junk-filled block (0xc5) with the members the bodies read set by hand: the world (+0x18, slot 36 the
// roofs object whose slot 21 answers a scripted word, tested whole), m01c, m03c[0..7] (the geometry node whose slot 0 QI
// writes the face or not, the shape and resource nodes whose slots 33 / 62 give resources, the four images), m05c / m068
// (vectors over static cells, the walls and the materials), m080 (a string with a test vtable whose every slot aborts)
// and the slice creator's image vector (+0xe4 / +0xe8 over static cells; 0xb52950, the creator's image getter, stood in on
// both sides: it logs the creator's offset and the index and answers the cell). Every element is one of six image fakes
// (slot 24 answers a word whose low byte decides, slot 13 logs the name text and the live heap blocks, slot 5 / 9 give a
// resource, slot 19 a material text); five resource fakes (and the face and the two node resources) log slots 13, 15,
// 16, 12 (the name text and the live blocks), answer slot 18 with a suffix text, and slot 22 with a key written into the
// caller's buffer or a pointer to their own words (then the buffer is left alone); slot 10 (save) logs the key list's
// size. The framework's slot 3 makes the key list (its *out logged first); the list's slot 7 logs and answers the test's
// key vector (0-3 keys at a chosen spare capacity, so a push grows it or not), slot 5 the writer whose slot 4 logs the
// list's own key, slot 4 the flush. The face and the list log the live blocks when released (locals destroyed before or
// after). Every custom ticks a counter; at two scripted ticks a mutation changes what the function may re-read: an image
// member swapped for another fake (or null in WriteImages), m080's text rewritten in place, a vector's or the slice
// vector's end moved (0-6 cells), m03c[1] and m03c[3] swapped, a wall or material cell swapped for another element. Compared per seed: the ordered log, the key vector (size,
// capacity, words), the manager's bytes (but the string), m080's text, the fakes' counts and words, the heap blocks left.
// LotImposterExport_ByName also stands in AddImposterDesc (0x36b2b0 and ours: logs its arguments and the key vector's
// size, pushes a key or not). LotImposterExport_Save stands in OpenLotResource (0x368e20 and ours: logs both strings, the
// out cells and the live blocks; writes the group and the opened fake or not; answers a word whose low byte decides) and
// the two savers (0x369cc0 / 0x36a6f0 and ours); the current lot's name comes from the slot-23 service. LotImposterExport_
// Images stands in the writer's Construct and WriteTop (0xb401c0 / 0xb40540 and ours) and GetAppOptionText (0x1d0c00 and
// ours: logs the option and the folder string, assigns a scripted folder).
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "hook/hooks.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "sg/cImposterImageWriter.h"
#include "sg/cLotImposterManager.h"
#include "ts/PersistKey.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace lotimpexp_test {

using namespace svcfx;
using nTSSG::cImposterImageWriter;
using nTSSG::cLotImposterManager;
using Mgr = cLotImposterManager;
using KeyVector = std::vector<PersistKey, GZServiceAllocator<PersistKey>>;

enum : unsigned {
    fFramework = 0, fList, fWriter, fWorld, fRoofs, fNode, fFace, fShape, fCres, fShapeR, fCresR,
    fE0 = 11, // ..16: images / materials
    fR0 = 17, // ..21: resources
    fOpened = 22, fSpare = 23,
};
constexpr unsigned kElements = 6, kResources = 5;
// The Save test's own: the slot-23 service, its current lot, the lot's name.
enum : unsigned { fSlot23 = 1, fCurrent = 2, fCurName = 3 };
// The Images test's: the writer's file and codec.
enum : unsigned { fFile = 22, fCodec = 23 };

const char *const kNames[] = {"", "Lot!", "N001_Lot7_", "0123456789abcdef_"};
const char *const kMaterials[] = {"", "wood", "material_with_a_long_name"};
const char *const kSuffixes[] = {"", "_txtr", "_suffix_long_enough"};
const char *const kFolders[] = {"", "C:/Imp/", "D:/a_folder_name_that_allocates/"};
const uint32_t kNeed[] = {0, 1, 0x100, 0xff00, 0x5a01, 1};
const uint32_t kRoofs[] = {0, 1, 0x100, 0x80000000};
const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01};

uint32_t W(const void *o, uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, static_cast<const uint8_t *>(o) + off, 4);
    return v;
}
void PutW(void *o, uint32_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(o) + off, &v, 4); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- the script ----

struct Mutation {
    unsigned kind; // 0 none, 1 an image member swapped, 2 m080 rewritten, 3 walls end, 4 materials end, 5 slices end,
                   // 6 m03c[1] / m03c[3] swapped, 7 a wall cell, 8 a material cell swapped for another element
    uint32_t at;   // the tick
    uint32_t a, b;
};
struct Script {
    unsigned name;               // kNames
    uint32_t images[4];          // m03c[4..7]: 0 null, else 1 + element
    uint32_t walls[8], mats[8], slices[8]; // cells: 0 null, else 1 + element
    unsigned wallCount, matCount, sliceCount;
    uint32_t elemRes[kElements], elemNeed[kElements], elemText[kElements];
    uint32_t resSuffix[kResources + 3], resMode[kResources + 3];
    uint32_t roofs;
    bool faceMade;
    unsigned startKeys, spare;
    Mutation mut[2];
    bool nullSwaps;              // a swap may set an image member null (WriteImages)
    bool swapAsked;              // a wall asked slot 24 swaps its cell for the next element (the re-read)
    // ByName
    uint32_t descResult;
    bool descPushes;
    // Images
    bool fileMade, codecMade;
    unsigned folder;
    uint32_t writeResult;
    bool suffixSwap; // the first resource-suffix call swaps a long m080 for another heap buffer (the old one kept)
};
Script gS;
std::optional<std::string> gKeep; // the swap's other string: m080's old buffer after it
bool gSwapped;
uint8_t *gMgr;
uint32_t gTick;
KeyVector *gKeys;
difftest::AllocationCounter *gCounter;
uint32_t gWallCells[8], gMatCells[8], gSliceCells[8];
const void *gStringVT;
int gSide;
struct Coverage {
    int mutated, grown, face, roofs, slices, walls, mats, pushes, swapped;
} gCov;

uint32_t Cell(uint32_t pick) { return pick ? P(&F(fE0 + pick - 1)) : 0; }

void Blocks()
{
    if (gCounter) Ev(0xb10c), Ev(uint32_t(gCounter->Blocks()));
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
void LogString(const void *p)
{
    const auto *s = static_cast<const cRZString *>(p);
    Ev(0x57a1), Ev(vtpair::IsTable(s->mVTable, 0xd9b470)), Ev(s->mRefCount);
    LogText(s->mString.c_str());
    Ev(uint32_t(s->mString.size()));
}

void Mutate(const Mutation &m)
{
    if (gSide) ++gCov.mutated;
    Ev(0x3070), Ev(m.kind);
    switch (m.kind) {
    case 1: {
        const uint32_t member = 4 + m.a % 4;
        const uint32_t pick = gS.nullSwaps && m.b % 7 == 6 ? 0 : 1 + m.b % kElements;
        PutW(gMgr, 0x3c + 4 * member, Cell(pick));
        break;
    }
    case 2: {
        std::string &text = reinterpret_cast<cRZString *>(gMgr + 0x80)->mString;
        for (size_t i = 0; i < text.size(); ++i) text[i] = char('A' + (i + m.a) % 26);
        break;
    }
    case 3: PutW(gMgr, 0x60, P(gWallCells + m.a % 7)); break;
    case 4: PutW(gMgr, 0x6c, P(gMatCells + m.a % 7)); break;
    case 5: PutW(gMgr, 0xe8, P(gSliceCells + m.a % 7)); break;
    case 7: gWallCells[m.a % 8] = Cell(1 + m.b % kElements); break; // never null: m05c[i] is re-read unchecked
    case 8: gMatCells[m.a % 8] = Cell(1 + m.b % kElements); break;
    case 6: {
        const uint32_t one = W(gMgr, 0x40), three = W(gMgr, 0x48);
        PutW(gMgr, 0x40, three), PutW(gMgr, 0x48, one);
        break;
    }
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.mut)
        if (m.kind && m.at == gTick) Mutate(m);
}

// ---- the fakes' slots ----

uint32_t Create(Obj *, uint32_t *args)
{
    Tick();
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[2]));
    Ev(Norm(args[2])), Ev(Norm(*out));
    *out = P(&F(fList));
    return 1;
}
uint32_t ListKeys(Obj *, uint32_t *)
{
    Tick();
    Ev(0x7e75), Ev(uint32_t(gKeys->size()));
    return P(gKeys);
}
uint32_t ListWriter(Obj *, uint32_t *)
{
    Tick();
    return P(&F(fWriter));
}
uint32_t TickOnly(Obj *, uint32_t *)
{
    Tick();
    return 0x7a7a;
}
uint32_t WriterAdd(Obj *, uint32_t *args)
{
    Tick();
    const auto *k = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    Ev(Norm(args[0]));
    for (int i = 0; i < 4; ++i) Ev(k[i]);
    return 0xadd;
}
uint32_t ReleaseLogged(Obj *self, uint32_t *)
{
    const uint32_t left = uint32_t(--self->refs);
    Blocks();
    return left;
}
uint32_t Roofs(Obj *, uint32_t *)
{
    Tick();
    return P(&F(fRoofs));
}
uint32_t RoofsShown(Obj *, uint32_t *)
{
    Tick();
    if (gSide && (gS.roofs)) ++gCov.roofs;
    return gS.roofs;
}
uint32_t Query(Obj *, uint32_t *args)
{
    Tick();
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[1]));
    Ev(Norm(*out));
    if (!gS.faceMade) return 0;
    if (gSide) ++gCov.face;
    *out = P(&F(fFace));
    return 1;
}
// the nodes' resources: slot 33 value[0], slot 62 value[1]
uint32_t NodeShape(Obj *self, uint32_t *)
{
    Tick();
    return self->value[0];
}
uint32_t NodeRes(Obj *self, uint32_t *)
{
    Tick();
    return self->value[1];
}
// images and materials
uint32_t ImageNeeds(Obj *self, uint32_t *)
{
    Tick();
    const uint32_t need = self->value[1];
    if (gS.swapAsked)
        for (uint32_t i = 0; i < 8; ++i)
            if (gWallCells[i] == P(self)) {
                for (uint32_t e = 0; e < kElements; ++e)
                    if (&F(fE0 + e) == self) gWallCells[i] = Cell(1 + (e + 1) % kElements);
                Ev(0x5a9), Ev(i);
                if (gSide) ++gCov.walls;
                break;
            }
    return need;
}
uint32_t ImageName(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    Blocks();
    return 0x13;
}
uint32_t ElementRes(Obj *self, uint32_t *)
{
    Tick();
    return self->value[0];
}
uint32_t MaterialName(Obj *self, uint32_t *)
{
    Tick();
    return P(kMaterials[self->value[2]]);
}
// resources
uint32_t ResName(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    Blocks();
    return 0x12;
}
// Notes the live blocks (a name copied before the call has grown its buffer) and may move m080 to a new heap buffer,
// keeping the old one alive: a prefix pointer taken before the call still reads the old text.
uint32_t ResSuffix(Obj *self, uint32_t *)
{
    Tick();
    Blocks();
    std::string &name = reinterpret_cast<cRZString *>(gMgr + 0x80)->mString;
    if (gS.suffixSwap && !gSwapped && gKeep && name.capacity() > 15) {
        name.swap(*gKeep);
        gSwapped = true;
        Ev(0x5a5a);
        if (gSide) ++gCov.swapped;
    }
    return P(kSuffixes[self->value[2]]);
}
uint32_t ResKey(Obj *self, uint32_t *args)
{
    Tick();
    Ev(Norm(args[0]));
    if (self->value[3]) return P(&self->value[4]);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &self->value[4], 16);
    return args[0];
}
uint32_t ResSave(Obj *, uint32_t *)
{
    Tick();
    if (gSide) ++gCov.pushes;
    Ev(0x5a7e), Ev(uint32_t(gKeys->size()));
    Blocks();
    return 0x10;
}

void SetResource(unsigned f, unsigned script)
{
    Obj &o = F(f);
    o.Set(13, "dd", 0, &TickOnly);
    o.Set(15, "p", 0, &TickOnly);
    o.Set(16, "d", 0, &TickOnly);
    o.Set(12, "xp", 0, &ResName);
    o.Set(18, "", 0, &ResSuffix);
    o.Set(22, "x", 0, &ResKey);
    o.Set(10, "", 0, &ResSave);
    o.value[2] = gS.resSuffix[script];
    o.value[3] = gS.resMode[script];
    for (uint32_t k = 0; k < 4; ++k) o.value[4 + k] = 0x6b000000u | f << 8 | k;
    o.Values("dddddddd");
}

// The slice creator's image getter (0xb52950, thiscall ret 4), stood in on both sides.
void *__fastcall StandImage(void *self, void *, int32_t index)
{
    Tick();
    Ev(0xb529), Ev(P(self) - P(gMgr)), Ev(uint32_t(index));
    Blocks(); // a name formatted before the call has grown its buffer
    if (gSide) ++gCov.slices;
    return index >= 0 && index < 8 ? reinterpret_cast<void *>(uintptr_t(gSliceCells[index])) : nullptr;
}

void BeginSide()
{
    ResetAll();
    gTick = 0;
    F(fFramework).Set(3, "ddx", 0, &Create);
    F(fList).Set(7, "", 0, &ListKeys);
    F(fList).Set(5, "", 0, &ListWriter);
    F(fList).Set(4, "d", 0, &TickOnly);
    F(fList).Set(2, 0, 0, &ReleaseLogged);
    F(fWriter).Set(4, "x", 0, &WriterAdd);
    F(fWorld).Set(36, "", 0, &Roofs);
    F(fRoofs).Set(21, "", 0, &RoofsShown);
    F(fNode).Set(0, "dx", 0, &Query);
    F(fFace).Set(2, 0, 0, &ReleaseLogged);
    for (unsigned f : {fShape, fCres}) {
        F(f).Set(33, "", 0, &NodeShape);
        F(f).Set(62, "", 0, &NodeRes);
    }
    F(fShape).value[0] = P(&F(fShapeR)), F(fShape).value[1] = P(&F(fCresR));
    F(fCres).value[0] = P(&F(fCresR)), F(fCres).value[1] = P(&F(fShapeR));
    F(fShape).Values("pp"), F(fCres).Values("pp");
    for (unsigned r = 0; r < kResources; ++r) SetResource(fR0 + r, r);
    SetResource(fFace, kResources), SetResource(fShapeR, kResources + 1), SetResource(fCresR, kResources + 2);
    for (unsigned e = 0; e < kElements; ++e) {
        Obj &o = F(fE0 + e);
        o.Set(24, "", 0, &ImageNeeds);
        o.Set(13, "x", 0, &ImageName);
        o.Set(5, "", 0, &ElementRes);
        o.Set(9, "", 0, &ElementRes);
        o.Set(19, "", 0, &MaterialName);
        o.value[0] = P(&F(fR0 + gS.elemRes[e]));
        o.value[1] = gS.elemNeed[e];
        o.value[2] = gS.elemText[e];
        o.Values("pdd");
    }
    for (unsigned i = 0; i < 8; ++i)
        gWallCells[i] = Cell(gS.walls[i]), gMatCells[i] = Cell(gS.mats[i]), gSliceCells[i] = Cell(gS.slices[i]);
}

// m080's test vtable: no slot is expected.
void *gNameVT[34];
void __fastcall NameBadSlot(void *, void *)
{
    std::fprintf(stderr, "export test: an unexpected string slot\n");
    std::abort();
}

uint8_t *BuildManager()
{
    auto *o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    std::memset(o, 0xc5, Mgr::kSize);
    auto *name = reinterpret_cast<cRZString *>(o + 0x80);
    name->mVTable = gNameVT;
    std::construct_at(&name->mString, kNames[gS.name]);
    name->mRefCount = 3;
    PutW(o, 0x18, P(&F(fWorld)));
    PutW(o, 0x3c, P(&F(fNode)));
    PutW(o, 0x40, P(&F(fShape)));
    PutW(o, 0x44, 0x5151);
    PutW(o, 0x48, P(&F(fCres)));
    for (uint32_t k = 0; k < 4; ++k) PutW(o, 0x4c + 4 * k, Cell(gS.images[k]));
    PutW(o, 0x5c, P(gWallCells)), PutW(o, 0x60, P(gWallCells + gS.wallCount)), PutW(o, 0x64, P(gWallCells + 8));
    PutW(o, 0x68, P(gMatCells)), PutW(o, 0x6c, P(gMatCells + gS.matCount)), PutW(o, 0x70, P(gMatCells + 8));
    PutW(o, 0xe4, P(gSliceCells)), PutW(o, 0xe8, P(gSliceCells + gS.sliceCount));
    return o;
}
void FreeManager(uint8_t *o)
{
    std::destroy_at(&reinterpret_cast<cRZString *>(o + 0x80)->mString);
    ::operator delete(o);
}

// The manager's bytes but the string (its words are the same addresses on both sides: fakes and static cells), then
// the string's text.
void CaptureManager(Blob &b, const uint8_t *o)
{
    for (uint32_t off = 0; off < Mgr::kSize; off += 4)
        if (off < 0x80 || off >= 0xa0) b.push_back(W(o, off));
    const auto *name = reinterpret_cast<const cRZString *>(o + 0x80);
    b.push_back(name->mVTable == gNameVT), b.push_back(name->mRefCount);
    b.push_back(uint32_t(name->mString.size()));
    for (char c : name->mString) b.push_back(uint8_t(c));
}
void CaptureKeys(Blob &b)
{
    b.push_back(0x4e75), b.push_back(uint32_t(gKeys->size())), b.push_back(uint32_t(gKeys->capacity()));
    for (const PersistKey &k : *gKeys)
        for (uint32_t w : k.mWords) b.push_back(w);
}

Script Draw(uint32_t seed, uint32_t salt, bool terrainSet, bool nullSwaps, uint32_t ticks = 60)
{
    std::mt19937 gen(seed * 2246822519u + salt);
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    Script s{};
    s.name = draw(4);
    for (uint32_t k = 0; k < 4; ++k) s.images[k] = draw(4) ? 1 + draw(kElements) : 0;
    if (terrainSet && !s.images[0]) s.images[0] = 1 + draw(kElements);
    for (uint32_t i = 0; i < 8; ++i) {
        s.walls[i] = draw(4) ? 1 + draw(kElements) : 0;
        s.slices[i] = draw(4) ? 1 + draw(kElements) : 0;
        s.mats[i] = 1 + draw(kElements);
    }
    s.wallCount = draw(5), s.matCount = draw(4), s.sliceCount = draw(5);
    for (unsigned e = 0; e < kElements; ++e)
        s.elemRes[e] = draw(kResources), s.elemNeed[e] = kNeed[draw(6)], s.elemText[e] = draw(3);
    for (unsigned r = 0; r < kResources + 3; ++r) s.resSuffix[r] = draw(3), s.resMode[r] = draw(3) == 0;
    s.roofs = kRoofs[draw(4)];
    s.faceMade = draw(3) != 0;
    s.startKeys = draw(4), s.spare = draw(3);
    s.nullSwaps = nullSwaps;
    for (Mutation &m : s.mut) {
        m.kind = draw(3) ? 1 + draw(8) : 0;
        m.at = 1 + draw(ticks);
        m.a = gen(), m.b = gen();
    }
    s.descResult = kAnswers[draw(4)];
    s.descPushes = draw(2) != 0;
    s.fileMade = draw(4) != 0, s.codecMade = draw(4) != 0;
    s.folder = draw(3);
    s.writeResult = kAnswers[draw(4)];
    s.swapAsked = draw(3) == 0;
    s.suffixSwap = draw(2) == 0;
    return s;
}

// One side of a saver: the manager built, the key vector, the call, then the captures.
template <class Call> void RunSide(Blob &b, long long &blocks, Call &&call)
{
    BeginSide();
    std::optional<KeyVector> keys;
    uint8_t *o;
    {
        difftest::NotCounted bookkeeping;
        keys.emplace();
        keys->reserve(gS.startKeys + gS.spare);
        for (unsigned i = 0; i < gS.startKeys; ++i) keys->push_back(PersistKey{{0x11u * i, 0x22u * i, 0x33u * i, 0x44u * i}});
        gKeys = &*keys;
        AddRange(gKeys, sizeof(KeyVector), 0x4b000000);
        o = BuildManager();
        gMgr = o;
        gKeep.emplace("Swapped_In_Lot_Name_");
        gSwapped = false;
    }
    const size_t before = keys->capacity();
    {
        difftest::AllocationCounter counter;
        gCounter = &counter;
        call(o);
        gCounter = nullptr;
        difftest::NotCounted bookkeeping;
        b = gEv;
        b.push_back(0xeeee), b.push_back(gTick);
        CaptureKeys(b);
        CaptureManager(b, o);
        CaptureFakes(b);
        if (gSide && keys->capacity() != before) ++gCov.grown;
        blocks = counter.Blocks();
    }
    difftest::NotCounted bookkeeping;
    FreeManager(o);
    gKeep.reset();
    gKeys = nullptr;
    keys.reset();
}

struct Common {
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn image{0xb52950, &::cTSSliceImposterCreator::Image, &StandImage};
    Common(difftest::Context &ctx)
    {
        gStringVT = ctx.image.At(0xd9b470);
        for (void *&s : gNameVT) s = reinterpret_cast<void *>(&NameBadSlot);
        gFrameworkIndex = fFramework;
        gCov = {};
    }
};

// ---- ByName's AddImposterDesc ----

uint8_t __cdecl StandDesc(void *opened, void *group, KeyVector *keys)
{
    Tick();
    Ev(0xde5c), Ev(Norm(P(opened))), Ev(P(group)), Ev(Norm(P(keys))), Ev(uint32_t(keys->size()));
    Blocks();
    if (gS.descPushes) keys->push_back(PersistKey{{0xde5c0000u, P(group), 0x486d, 0}});
    return uint8_t(gS.descResult);
}

// ---- the save entry ----

struct SaveScript {
    unsigned lotText, argText;
    uint32_t lenCut;
    uint8_t choice;
    uint32_t openResult, group;
    bool writesOut;
};
SaveScript gV;
const char *const kLots[] = {"", "lot", "Lot_0123456789abcdefg", "N001_Lot7"};
uint32_t gLength()
{
    const uint32_t n = uint32_t(std::strlen(kLots[gV.lotText]));
    return gV.lenCut <= n ? n - gV.lenCut : n;
}
uint32_t CurLength(Obj *, uint32_t *) { return gLength(); }
uint32_t CurText(Obj *, uint32_t *) { return P(kLots[gV.lotText]); }
bool __stdcall StandOpen(void *name, void *lot, uint32_t *group, void **out)
{
    Ev(0x0e9e);
    LogString(name), LogString(lot);
    Ev(Norm(P(group))), Ev(Norm(P(out))), Ev(Norm(P(*out))); // the group word starts unset (stack junk): not logged
    Blocks();
    *group = gV.group;
    if ((gV.openResult & 0xff) || gV.writesOut) *out = &F(fOpened);
    return reinterpret_cast<const bool &>(gV.openResult); // the low byte, as the callee's al
}
void __fastcall StandByInstance(void *self, void *, void *opened, uint32_t group)
{
    Ev(0xb71e), Ev(P(self) - P(gMgr)), Ev(Norm(P(opened))), Ev(group);
    Blocks();
}
void __fastcall StandByName(void *self, void *, void *opened, uint32_t group)
{
    Ev(0xb7a3), Ev(P(self) - P(gMgr)), Ev(Norm(P(opened))), Ev(group);
    Blocks();
}

// ---- WriteImages ----

cImposterImageWriter *__fastcall StandConstruct(cImposterImageWriter *self, void *)
{
    Tick();
    Ev(0xb401), Ev(Norm(P(self)));
    Blocks();
    self->mFile = gS.fileMade ? reinterpret_cast<cIGZFile *>(&F(fFile)) : nullptr;
    self->mCodec = gS.codecMade ? reinterpret_cast<cIGZGimexWriter *>(&F(fCodec)) : nullptr;
    self->mReady = gS.fileMade && gS.codecMade;
    return self;
}
bool __fastcall StandWriteTop(cImposterImageWriter *self, void *, void *image, const char *path, uint32_t format)
{
    Tick();
    Ev(0xb405), Ev(Norm(P(self))), Ev(Norm(P(image))), Ev(format);
    LogText(path);
    Blocks();
    return reinterpret_cast<const bool &>(gS.writeResult);
}
uint32_t __cdecl StandOption(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Tick();
    Ev(0x1d0c), Ev(a), Ev(Norm(b)), Ev(c), Ev(d), Ev(e);
    LogString(reinterpret_cast<const void *>(uintptr_t(b)));
    Blocks();
    reinterpret_cast<cRZString *>(uintptr_t(b))->mString.assign(kFolders[gS.folder]);
    return gS.writeResult;
}

} // namespace lotimpexp_test

using namespace lotimpexp_test;

namespace {
using SaverFn = void(__thiscall *)(void *, void *, uint32_t);

void RunSaver(difftest::Context &ctx, SaverFn orig, SaverFn ours, uint32_t salt, bool terrainSet, const char *what,
              uint32_t seeds)
{
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const Script script = Draw(seed, salt, terrainSet, false);
        const uint32_t group = 0x60000000u | seed;
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            RunSide(outcome[side], blocks[side], [&](uint8_t *o) { (side ? ours : orig)(o, &F(fOpened), group); });
        }
        Same(ctx, outcome[0], outcome[1], what, seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
}
} // namespace

DIFF_TEST(LotImposterExport_ByInstance, 0x369cc0)
{
    Common common(ctx);
    RunSaver(ctx, ctx.Original<SaverFn>(0x369cc0), reinterpret_cast<SaverFn>(MemberAddress<&Mgr::SaveByInstance>()),
             0x369cc0, true, "by instance", 3000);
    if (gCov.mutated < 1500 || gCov.grown < 300 || gCov.face < 1000 || gCov.roofs < 1000 || gCov.slices < 2000 ||
        gCov.pushes < 10000)
        ctx.Fail("coverage: mutated %d, grown %d, face %d, roofs %d, slices %d, saves %d", gCov.mutated, gCov.grown,
                 gCov.face, gCov.roofs, gCov.slices, gCov.pushes);
}

DIFF_TEST(LotImposterExport_ByName, 0x36a6f0)
{
    Common common(ctx);
    shape::StandIn desc{0x36b2b0, &nTSSG::AddImposterDesc, &StandDesc};
    RunSaver(ctx, ctx.Original<SaverFn>(0x36a6f0), reinterpret_cast<SaverFn>(MemberAddress<&Mgr::SaveByName>()),
             0x36a6f0, false, "by name", 3000);
    if (gCov.mutated < 1500 || gCov.grown < 300 || gCov.face < 1000 || gCov.roofs < 1000 || gCov.slices < 2000 ||
        gCov.pushes < 10000 || gCov.swapped < 100)
        ctx.Fail("coverage: mutated %d, grown %d, face %d, roofs %d, slices %d, saves %d, swapped %d", gCov.mutated,
                 gCov.grown, gCov.face, gCov.roofs, gCov.slices, gCov.pushes, gCov.swapped);
}

DIFF_TEST(LotImposterExport_Save, 0x369ae0)
{
    Common common(ctx);
    common.globals.Set(kSlot23Cache, &F(fSlot23));
    shape::StandIn open{0x368e20, &Mgr::OpenLotResource, &StandOpen};
    shape::StandIn byInstance{0x369cc0, &Mgr::SaveByInstance, &StandByInstance};
    shape::StandIn byName{0x36a6f0, &Mgr::SaveByName, &StandByName};
    using Fn = void(__thiscall *)(void *, const char *);
    const Fn orig = ctx.Original<Fn>(0x369ae0), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::SaveImposter>());
    int saved = 0, named = 0, released = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x369ae0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        SaveScript v{};
        v.lotText = draw(4), v.argText = draw(4), v.lenCut = draw(3) ? 0 : draw(4);
        const uint8_t choices[] = {0, 1, 0x80};
        v.choice = choices[draw(3)];
        v.openResult = kAnswers[draw(4)], v.group = gen(), v.writesOut = draw(2) != 0;
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gV = v, gSide = side, gS = Script{};
            ResetAll();
            F(fSlot23).Set(6, "", &F(fCurrent));
            F(fCurrent).Set(8, "", &F(fCurName));
            F(fCurName).Set(7, "", 0, &CurLength);
            F(fCurName).Set(6, "", 0, &CurText);
            uint8_t *o;
            {
                difftest::NotCounted bookkeeping;
                o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
                std::memset(o, 0xc5, Mgr::kSize);
                o[0x1c] = v.choice;
                gMgr = o;
            }
            {
                difftest::AllocationCounter counter;
                gCounter = &counter;
                (side ? ours : orig)(o, kNames[v.argText]);
                gCounter = nullptr;
                difftest::NotCounted bookkeeping;
                Blob &b = outcome[side];
                b = gEv;
                b.push_back(0xeeee);
                for (uint32_t off = 0; off < Mgr::kSize; off += 4) b.push_back(W(o, off));
                CaptureFakes(b);
                blocks[side] = counter.Blocks();
                if (side) {
                    for (size_t k = 0; k < b.size(); ++k) saved += b[k] == 0xb71e || b[k] == 0xb7a3, named += b[k] == 0xb7a3;
                    released += F(fOpened).refs != 1000;
                }
            }
            difftest::NotCounted bookkeeping;
            ::operator delete(o);
        }
        Same(ctx, outcome[0], outcome[1], "save", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (saved < 500 || named < 200 || released < 500)
        ctx.Fail("coverage: saved %d, by name %d, released %d", saved, named, released);
}

DIFF_TEST(LotImposterExport_Images, 0x366980)
{
    Common common(ctx);
    shape::StandIn construct{0xb401c0, &cImposterImageWriter::Construct, &StandConstruct};
    shape::StandIn writeTop{0xb40540, &cImposterImageWriter::WriteTop, &StandWriteTop};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    using Fn = void(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x366980), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::WriteImages>());
    int writes = 0, codecReleased = 0, fileReleased = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Script script = Draw(seed, 0x366980, false, true, 14);
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            RunSide(outcome[side], blocks[side], [&](uint8_t *o) {
                // the releases note the live blocks: the local strings (long with the long folder) are gone first
                F(fCodec).Set(2, 0, 0, &ReleaseLogged);
                F(fFile).Set(2, 0, 0, &ReleaseLogged);
                (side ? ours : orig)(o);
            });
            if (side) {
                for (uint32_t w : outcome[side]) writes += w == 0xb405;
                codecReleased += F(fCodec).refs != 1000, fileReleased += F(fFile).refs != 1000;
            }
        }
        Same(ctx, outcome[0], outcome[1], "images", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (writes < 10000 || codecReleased < 1500 || fileReleased < 1500 || gCov.mutated < 1500)
        ctx.Fail("coverage: writes %d, codec released %d, file released %d, mutated %d", writes, codecReleased,
                 fileReleased, gCov.mutated);
}
