// Differential tests of cTSCommonPoolWater and cHeightField (lane 261127t; src/sg/cTSCommonPoolWater.h,
// docs/subsystems/scenegraph/pool-water.md). Mode 0 is the game's (its factory 0xcbd760, its constructor 0xcbb810, its
// destructor 0xcbb8f0, its helpers by address), mode 1 ours; everything after the factory runs through the object's own
// tables, so each side reaches only its own bodies.
//
//   PoolWater_Construct  the constructor on a block of random bytes: every word but the set's head (a heap pointer) and
//                        the tables compared, the vertex counts and padding left as they were; then the destructor
//                        (0xcbb8f0 / ours) or the deleting slot 12 with flags 0 (0xcbba60), the words after compared.
//   PoolWater_Slots      random calls through both faces' tables: QueryInterface (either face, iids around the three
//                        answered, a null out), AddRef / Release through either face, Init, Shutdown (with and without
//                        a node), SetSize, SetMode (0..9 and -1), SetParams, Build (every mode, a second Build that
//                        empties the node), Update (dt planted at the step, half of it, 0, negative, NaN), Disturb
//                        (centres around and outside the field, radius -1..8), GetNode, DoMessage (other types, no
//                        standard face, positions planted on the extent's edge, whole radii); after each call the result,
//                        the fakes' log and every field (both fields' heights). The end: the last Release, the deletes in
//                        order by size, every fake's count back to where it started.
//   PoolWater_Step       the step 0xcbddb0 and Advance 0xcbdd60 called directly (by address / our members) over random
//                        heights, params with the rest threshold planted at the energy (0 on still water) and dt at the
//                        step; the fields compared after each.
//
// Bodies: 0xcbd760 Create, 0xcbb810 constructor, 0xcbb8f0 destructor, 0xcbba60 deleting destructor, 0xcbd8d0 QI (thunk
// 0xcbd91d), 0xcbd930 Release (thunk 0xcbd945), 0xcbd7d0 Init (cHeightField's constructor 0xcbb7c0 inline), 0xcbdcd0
// Shutdown, 0xcbd9e0 SetSize, 0xcbd950 SetParams, 0xcbbc60 Build, 0xcbdd40 Update, 0xcbba80 Disturb, 0xcbd560 DoMessage,
// 0xcbdd60 Advance, 0xcbddb0 Step, 0xcbdbb0 ResetFields, 0xcbd970 cHeightField::Resize, 0xcbb980 cHeightField's deleting
// destructor (each field's last Release). SetMode, GetNode and AddRef are shared bodies (not counted), called anyway.
//
// Fakes (each logs its calls by id into the side's log; derived from the real producers and consumers named at each):
// the framework (0x1ae18d and our GZCOM stood in), the shape ref node and shapes it hands out, the
// geometry the three makers (0xcbc4d0, 0xcbc800, 0xcbc120: cPoolWaterGeometryNode's, ours since lane 261127x and verified
// in tests/sg_pool_water_node.cpp, stood in on both sides) and MakePoolWaterRectMesh (0xaf09e0, ours, stood in on both
// sides) make, cRZString::Sprintf (0x1ad6f7, ours, stood in on
// both sides), the message server walks 0x1c0458 / 0x1c081e (ours stood in on both sides) and the splash message.
//
// Left out (both sides would crash or run for ever, the original never guards them): a framework that fails to make the
// node or a shape (Build calls through the null); Build, Disturb, a step or a splash without the height fields (Init not
// called, or Shutdown after a Build released them); a splash whose type matches without the standard face (the original
// calls through the null face: the narrowing in src); splash radii above 12 (each ring walks the field; a radius in the
// millions only takes time).
#include "difftest.h"

#include "code_patch.h"
#include "game/game.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cPoolWaterGeometryNode.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCommonPoolWater.h"

#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <set>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
Blob gEv;
void Ev(std::initializer_list<uint32_t> words) { gEv.insert(gEv.end(), words); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

void PushText(Blob &b, const char *text)
{
    const size_t n = std::strlen(text);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        for (size_t k = 0; k < 4 && i + k < n; ++k) w |= uint32_t(uint8_t(text[i + k])) << (8 * k);
        b.push_back(w);
    }
}

void Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    size_t m = i;
    while (m > 0 && (a[m - 1] & 0xffffff00u) != 0x0b000000u) --m;
    ctx.Fail("%s seed %u: differ at word %u (sizes %u/%u): %08x vs %08x (marker %08x, +%u)", what, seed, unsigned(i),
             unsigned(a.size()), unsigned(b.size()), i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0,
             m > 0 ? a[m - 1] : 0, unsigned(i - m));
    if (std::getenv("FX_DUMP"))
        for (size_t k = i > m + 24 ? i - 24 : m; k < i + 4 && k < a.size() && k < b.size(); ++k)
            std::printf("  [%u] %08x %08x\n", unsigned(k - m), a[k], b[k]);
}

template <class R, class... A> R CallSlot(const void *face, int slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

enum : uint32_t {
    evAddRef = 0xa1000000,  // | id
    evRelease = 0xa2000000, // | id
    evOther = 0xa3000000,   // | slot << 8 | id: a slot nobody expected (pops nothing: a call with arguments crashes)
    evFramework = 0xa4000000,
    evClassObject = 0xa5000000,
    evTransform = 0xa6000000,
    evShapes = 0xa7000000,
    evAddShape = 0xa8000000,
    evRemoveShape = 0xa9000000,
    evShapeCount = 0xaa000000,
    evBind = 0xab000000,
    evAddPart = 0xac000000,
    evMaker = 0xad000000, // | the maker's rva's low half
    evRect = 0xae000000,
    evSprintf = 0xaf000000,
    evWalk5 = 0xb0000000,
    evWalk6 = 0xb1000000,
    evQuery = 0xb2000000,
    evType = 0xb3000000,
    evData = 0xb4000000, // | slot
};

// ---- the fakes: counted objects with a log ----
struct Fake {
    void *const *vt;
    uint32_t id;
    int32_t refs;
};
uint32_t IdOf(const void *p) { return p ? static_cast<const Fake *>(p)->id : 0; }

uint32_t __fastcall FakeAddRef(Fake *f, void *)
{
    Ev({evAddRef | f->id});
    return uint32_t(++f->refs);
}
uint32_t __fastcall FakeRelease(Fake *f, void *)
{
    Ev({evRelease | f->id});
    return uint32_t(--f->refs);
}
template <unsigned Slot> uint32_t __fastcall FakeOther(Fake *f, void *)
{
    Ev({evOther | Slot << 8 | f->id});
    return 0;
}
constexpr unsigned kSlots = 100;
template <size_t... I> void FillOthers(void **vt, std::index_sequence<I...>)
{
    ((vt[I] = reinterpret_cast<void *>(&FakeOther<unsigned(I)>)), ...);
}
void FillTable(void **vt)
{
    FillOthers(vt, std::make_index_sequence<kSlots>());
    vt[1] = reinterpret_cast<void *>(&FakeAddRef);
    vt[2] = reinterpret_cast<void *>(&FakeRelease);
}

// The shape ref node (class 0x65245517, nGZSceneGraph::cShapeRefNode, src/sg/cShapeRefNode.h): 53 GetLocalTransform
// (cICompositionTreeNode's, the hidden out), 93 GetShapes ({first, first, end}, all null when empty: 0xa588e0), 94
// AddShape (counted: 0xa548f0), 95 RemoveShape (released: 0xa58710), 98 ShapeCount (0xa58000).
struct Node : Fake {
    Fake *shapes[16];
    uint32_t count;
    float transform[7];
};
// The shapes (class 0xfc6eb1f7, nGZSceneGraph::cShape, src/sg/cShape.h): 34 BindMaterial (0xa5f5b0, ret 8), 41 AddPart
// (0xa5c520, ret 8; counts the part).
// The parts: what the makers and MakePoolWaterRectMesh hand out (counted geometry nodes).
// The message (cRZMessage2Standard, src/rz/cRZMessage2Standard.h: the standard face is the object itself): 0 QI, 4
// GetType, 9 / 14 / 19 / 24 GetData1..4.
struct Message : Fake {
    uint32_t type;
    bool standard;
    uint32_t data[4];
};
struct FakeCom {
    void *const *vt;
};

void *gNodeVT[kSlots], *gShapeVT[kSlots], *gPartVT[kSlots], *gMessageVT[kSlots], *gComVT[8];

struct World {
    FakeCom com;
    Node node;
    Fake shapes[16];
    Fake parts[24];
    Message message;
    uint32_t nextShape, nextPart;
    const cTSCommonPoolWater *object; // the side's water (the walkers' and makers' log compares with it)
    void Reset()
    {
        std::memset(static_cast<void *>(this), 0, sizeof(*this));
        com.vt = gComVT;
        node.vt = gNodeVT;
        node.id = 0x10;
        for (uint32_t i = 0; i < 16; ++i) shapes[i] = Fake{gShapeVT, 0x20 + i, 0};
        for (uint32_t i = 0; i < 24; ++i) parts[i] = Fake{gPartVT, 0x40 + i, 0};
        message.vt = gMessageVT;
        message.id = 0x70;
    }
};
World gW;

Fake *NextPart()
{
    Fake *p = &gW.parts[gW.nextPart++ % 24];
    ++p->refs;
    return p;
}

// ---- node ----
nGZSceneGraph::cRigidTransform *__fastcall NodeTransform(Node *n, void *, nGZSceneGraph::cRigidTransform *out)
{
    Ev({evTransform | n->id});
    std::memcpy(out->mValues, n->transform, sizeof n->transform);
    return out;
}
nGZSceneGraph::cShapeRange *__fastcall NodeShapes(Node *n, void *, nGZSceneGraph::cShapeRange *out)
{
    Ev({evShapes | n->id, n->count});
    auto **const first = n->count ? reinterpret_cast<nGZSceneGraph::cIShape **>(n->shapes) : nullptr;
    out->mFirst = first;
    out->mCurrent = first;
    out->mEnd = first ? first + n->count : nullptr;
    return out;
}
void __fastcall NodeAddShape(Node *n, void *, Fake *shape)
{
    Ev({evAddShape | n->id, IdOf(shape)});
    if (n->count < 16) n->shapes[n->count++] = shape;
    ++shape->refs;
}
void __fastcall NodeRemoveShape(Node *n, void *, Fake *shape)
{
    Ev({evRemoveShape | n->id, IdOf(shape)});
    for (uint32_t i = 0; i < n->count; ++i) {
        if (n->shapes[i] != shape) continue;
        std::memmove(&n->shapes[i], &n->shapes[i + 1], (n->count - i - 1) * sizeof(Fake *));
        --n->count;
        --shape->refs;
        break;
    }
}
uint32_t __fastcall NodeShapeCount(Node *n, void *)
{
    Ev({evShapeCount | n->id, n->count});
    return n->count;
}

// ---- shapes ----
uint32_t __fastcall ShapeBind(Fake *s, void *, const char *material, const char *subset)
{
    Ev({evBind | s->id});
    PushText(gEv, material);
    PushText(gEv, subset);
    return 1;
}
uint32_t __fastcall ShapeAddPart(Fake *s, void *, Fake *part, int32_t lod)
{
    Ev({evAddPart | s->id, IdOf(part), uint32_t(lod)});
    ++part->refs;
    return 1;
}

// ---- the message ----
uint32_t __fastcall MessageQuery(Message *m, void *, uint32_t iid, void **out)
{
    Ev({evQuery | m->id, iid, uint32_t(out != nullptr), out ? Word(*out) : 0xffffffffu});
    if (iid != 0x65297976 || !m->standard) return 0;
    *out = m;
    ++m->refs;
    return 1;
}
uint32_t __fastcall MessageType(Message *m, void *)
{
    Ev({evType | m->id});
    return m->type;
}
template <unsigned Slot, unsigned K> uint32_t __fastcall MessageData(Message *m, void *)
{
    Ev({evData | Slot << 8 | m->id});
    return m->data[K];
}

// ---- the framework (cIGZCOM slot 3, GetClassObject) ----
void *__cdecl StandFramework()
{
    Ev({evFramework});
    return &gW.com;
}
uint32_t __fastcall ComClassObject(FakeCom *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Ev({evClassObject, classId, iid});
    Fake *made = nullptr;
    if (classId == 0x65245517) made = &gW.node;
    else if (classId == 0xfc6eb1f7) made = &gW.shapes[gW.nextShape++ % 16];
    if (!made) return 0;
    ++made->refs;
    *out = made;
    return 1;
}
template <unsigned Slot> uint32_t __fastcall ComOther(FakeCom *, void *)
{
    Ev({evOther | Slot << 8});
    return 0;
}

// ---- the makers (game code, cdecl: the grid nodes' constructors inline; each hands out a counted node) ----
uint32_t FieldCode(const cHeightField *field)
{
    if (!field) return 0;
    if (field == gW.object->mCur.Get()) return 1;
    if (field == gW.object->mPrev.Get()) return 2;
    return 3;
}
template <uint32_t Rva>
void __cdecl StandGrid(int32_t width, int32_t height, float cell, cHeightField *field, cIGZUnknown **out)
{
    Ev({evMaker | (Rva & 0xffff), uint32_t(width), uint32_t(height), Bits(cell), FieldCode(field), Word(*out)});
    *out = reinterpret_cast<cIGZUnknown *>(NextPart());
}
void __cdecl StandQuad(int32_t width, int32_t height, float cell, int32_t morphs, cIGZUnknown **out)
{
    Ev({evMaker | 0xc120, uint32_t(width), uint32_t(height), Bits(cell), uint32_t(morphs), Word(*out)});
    *out = reinterpret_cast<cIGZUnknown *>(NextPart());
}
// MakePoolWaterRectMesh (src/sg/SGUtilities.h): *out a new counted geometry node; returns out. The flags are bytes.
nGZSceneGraph::cIGeometryNode **__cdecl StandRect(nGZSceneGraph::cIGeometryNode **out, int32_t columns, int32_t rows,
                                                  int32_t morphs, uint8_t morphNormals, uint8_t normalised,
                                                  uint8_t centred, int32_t mode)
{
    Ev({evRect, uint32_t(columns), uint32_t(rows), uint32_t(morphs), morphNormals, normalised, centred, uint32_t(mode),
        Word(*out)});
    *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(NextPart());
    return out;
}
// cRZString::Sprintf (ours, verified): the format and the text logged; the string gets the text.
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    Ev({evSprintf});
    PushText(gEv, fmt);
    PushText(gEv, text);
    self->mString = text;
    return self;
}
// The message server walks (ours, verified): the set (as the water's own), the target as an offset from the water.
void PushWalk(uint32_t tag, void *self, uint32_t arg, void *obj)
{
    Ev({tag, uint32_t(self == &gW.object->mMessageIds), arg - Word(gW.object), Word(obj)});
    for (uint32_t id : *static_cast<std::set<uint32_t> *>(self)) Ev({id});
}
uint32_t __fastcall StandWalk5(void *self, void *, uint32_t arg, void *obj)
{
    PushWalk(evWalk5, self, arg, obj);
    return 0;
}
void __fastcall StandWalk6(void *self, void *, uint32_t arg, void *obj) { PushWalk(evWalk6, self, arg, obj); }

const bool gTablesFilled = [] {
    FillTable(gNodeVT);
    FillTable(gShapeVT);
    FillTable(gPartVT);
    FillTable(gMessageVT);
    gNodeVT[53] = reinterpret_cast<void *>(&NodeTransform);
    gNodeVT[93] = reinterpret_cast<void *>(&NodeShapes);
    gNodeVT[94] = reinterpret_cast<void *>(&NodeAddShape);
    gNodeVT[95] = reinterpret_cast<void *>(&NodeRemoveShape);
    gNodeVT[98] = reinterpret_cast<void *>(&NodeShapeCount);
    gShapeVT[34] = reinterpret_cast<void *>(&ShapeBind);
    gShapeVT[41] = reinterpret_cast<void *>(&ShapeAddPart);
    gMessageVT[0] = reinterpret_cast<void *>(&MessageQuery);
    gMessageVT[4] = reinterpret_cast<void *>(&MessageType);
    gMessageVT[9] = reinterpret_cast<void *>(&MessageData<9, 0>);
    gMessageVT[14] = reinterpret_cast<void *>(&MessageData<14, 1>);
    gMessageVT[19] = reinterpret_cast<void *>(&MessageData<19, 2>);
    gMessageVT[24] = reinterpret_cast<void *>(&MessageData<24, 3>);
    gComVT[0] = reinterpret_cast<void *>(&ComOther<0>);
    gComVT[1] = reinterpret_cast<void *>(&ComOther<1>);
    gComVT[2] = reinterpret_cast<void *>(&ComOther<2>);
    gComVT[3] = reinterpret_cast<void *>(&ComClassObject);
    for (unsigned i = 4; i < 8; ++i) gComVT[i] = reinterpret_cast<void *>(&ComOther<7>);
    return true;
}();

// Every stand-in, for a whole test.
struct Stands {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn sprintf{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn rect{0xaf09e0u, &nGZSceneGraph::MakePoolWaterRectMesh, &StandRect};
    shape::StandIn walk5{0x1c0458, &MessageIdSet::AddNotifications, &StandWalk5};
    shape::StandIn walk6{0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6};
    shape::StandIn grid{0xcbc4d0u, &nTSSG::cPoolWaterGeometryNode::MakeGrid, &StandGrid<0xcbc4d0>};
    shape::StandIn lattice{0xcbc800u, &nTSSG::cPoolWaterGeometryNode::MakeLattice, &StandGrid<0xcbc800>};
    shape::StandIn quad{0xcbc120u, &nTSSG::MakePoolWaterLayers, &StandQuad};
};

// ---- the water's state ----
using CreateFn = void *(__cdecl *)();
using ConstructFn = void *(__thiscall *)(void *);
using DestructFn = void(__thiscall *)(void *);
using FloatFn = void(__thiscall *)(void *, float);

// Our tables, from an object of ours.
struct OurTables {
    uint32_t primary, message;
};
const OurTables &Ours()
{
    static const OurTables t = [] {
        alignas(8) static uint8_t block[sizeof(cTSCommonPoolWater)];
        auto *o = cTSCommonPoolWaterAdapters::Construct(block, nullptr);
        const OurTables v{reinterpret_cast<const uint32_t *>(block)[0], reinterpret_cast<const uint32_t *>(block)[1]};
        o->~cTSCommonPoolWater();
        return v;
    }();
    return t;
}
uint32_t TableCode(uint32_t word, bool original, unsigned face)
{
    // The game's tables (0xeb7e9c primary, 0xeb7ed4 the message face); our code holds neither.
    const uint32_t live = original ? Word(GameAddress<void>(face ? 0xeb7ed4u : 0xeb7e9cu))
                                   : (face ? Ours().message : Ours().primary);
    return word == live ? 0x7ab1e000u | face : word;
}

void PushField(Blob &b, const cHeightField *f)
{
    if (!f) {
        b.push_back(0);
        return;
    }
    b.push_back(1);
    b.push_back(FieldCode(f));
    b.push_back(f->mRefCount);
    b.push_back(uint32_t(f->mWidth));
    b.push_back(uint32_t(f->mHeight));
    b.push_back(Bits(f->mCell));
    b.push_back(Bits(f->mInverseCell));
    b.push_back(uint32_t(f->mHeights.size()));
    for (float h : f->mHeights) b.push_back(Bits(h));
}

// Every field: bytes alone where the rest of the word is padding; the vertex counts once Build has set them.
void PushWater(Blob &b, const cTSCommonPoolWater *o, bool original, bool built)
{
    const auto *w = reinterpret_cast<const uint32_t *>(o);
    b.push_back(TableCode(w[0], original, 0));
    b.push_back(TableCode(w[1], original, 1));
    b.push_back(w[2] & 0xff);
    b.push_back(o->mRefCount);
    b.push_back(uint32_t(o->mMessageIds.size()));
    for (uint32_t id : o->mMessageIds) b.push_back(id);
    b.push_back(uint32_t(o->mCols));
    b.push_back(uint32_t(o->mRows));
    b.push_back(uint32_t(o->mCellsPerUnit));
    b.push_back(Bits(o->mCell));
    if (built) {
        b.push_back(uint32_t(o->mVertexCols));
        b.push_back(uint32_t(o->mVertexRows));
    }
    b.push_back(IdOf(o->mNode.Get()));
    b.push_back(w[0x34 / 4] & 0xffff);
    b.push_back(uint32_t(o->mUnused38));
    b.push_back(uint32_t(o->mMode));
    PushField(b, o->mCur.Get());
    PushField(b, o->mPrev.Get());
    b.push_back(Bits(o->mAccumulator));
    for (float p : o->mParams) b.push_back(Bits(p));
}

void Drain(Blob &b)
{
    b.insert(b.end(), gEv.begin(), gEv.end());
    gEv.clear();
}

// ---- inputs ----
constexpr float kStep = 1.0f / 30.0f;

float Value(std::mt19937 &r)
{
    switch (r() % 10) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return 1.0f;
    case 3: return -0.5f;
    case 4: return std::numeric_limits<float>::quiet_NaN();
    case 5: return 0.25f * float(int32_t(r() % 17) - 8);
    default: return std::uniform_real_distribution<float>(-2.0f, 2.0f)(r);
    }
}

void RandomParams(float *p, std::mt19937 &r)
{
    static const float kSpeeds[] = {30.0f, 10.0f, 0.0f, 60.0f, 5.5f};
    p[0] = r() % 5 ? kSpeeds[r() % 5] : Value(r);
    p[1] = r() % 4 ? std::uniform_real_distribution<float>(0.0f, 0.2f)(r) : Value(r);
    p[2] = r() % 4 ? 100.0f : Value(r);
    // The rest threshold: 0 plants it at still water's energy (0 > 0 is false: the water stays moving).
    static const float kRests[] = {0.01f, 0.0f, -0.0f, 1e-6f, 1e30f, 0.5f};
    p[3] = kRests[r() % 6];
    p[4] = r() % 4 ? 0.25f : Value(r);
}

float DeltaTime(std::mt19937 &r)
{
    switch (r() % 9) {
    case 0: return 0.0f;
    case 1: return kStep; // the step itself: accumulator >= step at equality
    case 2: return kStep / 2.0f;
    case 3: return -0.1f;
    case 4: return std::numeric_limits<float>::quiet_NaN();
    case 5: return 0.25f;
    default: return std::uniform_real_distribution<float>(0.0f, 0.2f)(r);
    }
}

int32_t Coordinate(std::mt19937 &r)
{
    return r() % 8 ? int32_t(r() % 26) - 3 : (r() % 2 ? INT32_MIN / 2 : 0x10000);
}

// The splash message: x, y in hundredths (the effect's position), strength and radius in hundredths (signed).
void RandomSplash(Message &m, const cTSCommonPoolWater *o, bool fields, std::mt19937 &r)
{
    static const float kTranslations[] = {0.0f, 0.5f, 1.25f, 2.0f, -1.0f, 3.75f};
    for (unsigned i = 0; i < 7; ++i) gW.node.transform[i] = i < 3 ? kTranslations[r() % 6] : float(i);
    m.refs = 0;
    m.standard = r() % 6 != 0;
    m.type = r() % 5 ? cTSCommonPoolWater::kSplashMessage : uint32_t(r() % 3 ? 0x12345678 : 0);
    // The original calls through the null face on a matching type without one, or without fields: send another type.
    if (!m.standard || (!fields && o->mNode.Get())) m.type = cTSCommonPoolWater::kSplashMessage + 1;
    const auto edge = [&](unsigned axis, int32_t extent) -> uint32_t {
        const float t = gW.node.transform[axis];
        switch (r() % 6) {
        case 0: return uint32_t(int32_t(std::lround((float(extent) + t) * 100.0f))); // on the edge: extent > dx fails
        case 1: return uint32_t(int32_t(std::lround((float(extent) + t) * 100.0f)) - 1);
        case 2: return r(); // anywhere (unsigned)
        default: return uint32_t(r() % uint32_t(100 * (extent + 4) + 1));
        }
    };
    m.data[0] = edge(0, o->mCols);
    m.data[1] = edge(1, o->mRows);
    m.data[2] = r() % 3 ? uint32_t(int32_t(r() % 2001) - 1000) : r();
    // Whole radii (ceil at equality), just over whole (ceil one up), halves, small, negative; at most 12.
    switch (r() % 6) {
    case 0: m.data[3] = 100u * (r() % 6); break;
    case 1: m.data[3] = 50u + 100u * (r() % 4); break;
    case 2: m.data[3] = uint32_t(-int32_t(r() % 300)); break;
    case 3: m.data[3] = 1u + 100u * (r() % 6); break;
    default: m.data[3] = r() % 1201; break;
    }
}

struct Model {
    bool fields = false; // the height fields exist (Init made them; a Shutdown with a node released them)
    bool built = false;
};

// One random call; false when skipped.
void Operate(Blob &b, void *e, Model &model, std::mt19937 &r, bool original, difftest::Context &ctx)
{
    cTSCommonPoolWater *const o = static_cast<cTSCommonPoolWater *>(static_cast<cITSCommonPoolWater *>(e));
    void *const target = static_cast<uint8_t *>(e) + 4;
    const unsigned op = r() % 20;
    b.push_back(0xc0000000u | op);
    switch (op) {
    case 0: { // QueryInterface through either face
        static const uint32_t kIids[] = {1, 0, 2, cITSCommonPoolWater::kIid, cITSCommonPoolWater::kIid + 1,
                                         cTSCommonPoolWater::kMessageTargetIid, 0x65297976, 0xffffffffu};
        const uint32_t iid = kIids[r() % 8];
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
        const bool face = r() % 2;
        void **const where = r() % 10 ? &out : nullptr;
        const bool ok = CallSlot<bool>(face ? target : e, 0, iid, where);
        b.push_back(uint32_t(ok));
        b.push_back(out == e ? 1 : out == target ? 2 : Word(out));
        if (ok) b.push_back(CallSlot<uint32_t>(out, 2));
        break;
    }
    case 1: // AddRef through either face, Release through the other
        b.push_back(CallSlot<uint32_t>(r() % 2 ? target : e, 1));
        b.push_back(CallSlot<uint32_t>(r() % 2 ? target : e, 2));
        break;
    case 2:
    case 3:
        if (CallSlot<bool>(e, 3)) model.fields = true;
        b.push_back(uint32_t(model.fields));
        break;
    case 4: {
        const bool hadNode = o->mNode.Get() != nullptr;
        const bool ok = CallSlot<bool>(e, 4);
        b.push_back(uint32_t(ok));
        if (ok && hadNode) model.fields = false;
        break;
    }
    case 5: CallSlot<void>(e, 5, int32_t(r() % 6), int32_t(r() % 6)); break;
    case 6: {
        static const int32_t kModes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1};
        CallSlot<void>(e, 6, kModes[r() % 11]);
        break;
    }
    case 7: {
        float p[5];
        RandomParams(p, r);
        CallSlot<void>(e, 7, static_cast<const float *>(p));
        break;
    }
    case 8:
    case 9:
        if (!model.fields && o->mMode != 0) break;
        CallSlot<void>(e, 8);
        model.built = true;
        break;
    case 10:
    case 11:
        if (!model.fields && o->mMoving) break;
        CallSlot<void>(e, 9, DeltaTime(r));
        break;
    case 12:
    case 13: {
        if (!model.fields) break;
        static const int32_t kRadii[] = {-1, 0, 1, 2, 3, 4, 8};
        CallSlot<void>(e, 10, Coordinate(r), Coordinate(r), Value(r) * 4.0f, kRadii[r() % 7]);
        break;
    }
    case 14: b.push_back(IdOf(CallSlot<void *>(e, 11))); break;
    case 15:
    case 16: { // DoMessage through the +4 face
        Message &m = gW.message;
        RandomSplash(m, o, model.fields, r);
        b.push_back(uint32_t(CallSlot<bool>(target, 3, static_cast<void *>(r() % 16 ? &m : nullptr))));
        b.push_back(uint32_t(m.refs));
        break;
    }
    case 17: { // Step directly
        if (!model.fields) break;
        const float dt = r() % 2 ? kStep : DeltaTime(r);
        if (original) ctx.Original<FloatFn>(0xcbddb0)(e, dt);
        else o->Step(dt);
        break;
    }
    case 18: { // Advance directly
        if (!model.fields && o->mMoving) break;
        const float dt = DeltaTime(r);
        if (!model.fields) break;
        if (original) ctx.Original<FloatFn>(0xcbdd60)(e, dt);
        else o->Advance(dt);
        break;
    }
    default: // the moving flag (Disturb's) cleared or set by hand is not the game's: just read the node
        b.push_back(IdOf(o->mNode.Get()));
        break;
    }
}

} // namespace

DIFF_TEST(PoolWater_Construct, 0xcbb810)
{
    Stands stands;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            const bool original = mode == 0;
            Blob &b = blobs[mode];
            std::mt19937 r(seed + 1);
            alignas(8) uint8_t block[sizeof(cTSCommonPoolWater)];
            for (uint8_t &x : block) x = uint8_t(r());
            void *const e = original ? ctx.Original<ConstructFn>(0xcbb810)(block)
                                     : static_cast<void *>(cTSCommonPoolWaterAdapters::Construct(block, nullptr));
            b.push_back(uint32_t(e == block));
            const auto *w = reinterpret_cast<const uint32_t *>(block);
            b.push_back(TableCode(w[0], original, 0));
            b.push_back(TableCode(w[1], original, 1));
            // Every word but the tables and the set's head node (+0x10, a heap pointer).
            for (unsigned i = 2; i < sizeof(block) / 4; ++i)
                if (i != 4) b.push_back(w[i]);
            const auto *o = reinterpret_cast<const cTSCommonPoolWater *>(block);
            b.push_back(uint32_t(o->mMessageIds.size()));
            for (uint32_t id : o->mMessageIds) b.push_back(id);
            // The end: the destructor, or the deleting slot with flags 0 (the block stays).
            if (seed % 2) {
                if (original) ctx.Original<DestructFn>(0xcbb8f0)(block);
                else reinterpret_cast<cTSCommonPoolWater *>(block)->~cTSCommonPoolWater();
            } else {
                b.push_back(uint32_t(CallSlot<void *>(block, 12, uint32_t(0)) == block));
            }
            // After: the words the destructor leaves (the tables are the compiler's to restore or not).
            for (unsigned i = 2; i < sizeof(block) / 4; ++i)
                if (i != 4 && i != 5) b.push_back(w[i]);
        }
        Same(ctx, blobs[0], blobs[1], "PoolWater_Construct", seed);
    }
}

DIFF_TEST(PoolWater_Slots, 0xcbd760)
{
    Stands stands;
    const CreateFn create = ctx.Original<CreateFn>(0xcbd760);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            const bool original = mode == 0;
            gW.Reset();
            gEv.clear();
            Blob &b = blobs[mode];
            std::mt19937 r(seed * 7919u + 5);
            void *const e = original ? create() : static_cast<void *>(cTSCommonPoolWater::Create());
            auto *const o = static_cast<cTSCommonPoolWater *>(static_cast<cITSCommonPoolWater *>(e));
            gW.object = o;
            Model model;
            b.push_back(CallSlot<uint32_t>(e, 1)); // the caller's reference
            PushWater(b, o, original, false);
            // Most seeds start the way cTSWaterEffect does: Init, SetParams, SetMode, SetSize, Build.
            if (seed % 4) {
                model.fields = CallSlot<bool>(e, 3);
                float p[5];
                RandomParams(p, r);
                CallSlot<void>(e, 7, static_cast<const float *>(p));
                CallSlot<void>(e, 6, int32_t(r() % 5));
                CallSlot<void>(e, 5, int32_t(1 + r() % 4), int32_t(1 + r() % 4));
                CallSlot<void>(e, 8);
                model.built = true;
                Drain(b);
                PushWater(b, o, original, true);
            }
            for (uint32_t step = 0; step < 48; ++step) {
                b.push_back(0x0b000000u | step);
                Operate(b, e, model, r, original, ctx);
                Drain(b);
                PushWater(b, o, original, model.built);
            }
            b.push_back(0x0b0000ffu);
            // The end: the last Release (the deletes in order, by size; every fake's count back).
            shape::DeleteRecorder deletes;
            deletes.Begin();
            b.push_back(CallSlot<uint32_t>(r() % 2 ? static_cast<uint8_t *>(e) + 4 : e, 2));
            deletes.End();
            Drain(b);
            b.push_back(uint32_t(deletes.Count()));
            b.push_back(uint32_t(deletes.Deleted(e)));
            for (int i = 0; i < deletes.Count(); ++i) b.push_back(deletes.At(i).size);
            deletes.Release();
            b.push_back(uint32_t(gW.node.refs));
            for (const Fake &s : gW.shapes) b.push_back(uint32_t(s.refs));
            for (const Fake &p : gW.parts) b.push_back(uint32_t(p.refs));
            b.push_back(uint32_t(gW.message.refs));
        }
        Same(ctx, blobs[0], blobs[1], "PoolWater_Slots", seed);
    }
}

DIFF_TEST(PoolWater_Step, 0xcbddb0)
{
    Stands stands;
    const CreateFn create = ctx.Original<CreateFn>(0xcbd760);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            const bool original = mode == 0;
            gW.Reset();
            gEv.clear();
            Blob &b = blobs[mode];
            std::mt19937 r(seed * 104729u + 17);
            void *const e = original ? create() : static_cast<void *>(cTSCommonPoolWater::Create());
            auto *const o = static_cast<cTSCommonPoolWater *>(static_cast<cITSCommonPoolWater *>(e));
            gW.object = o;
            CallSlot<uint32_t>(e, 1);
            CallSlot<bool>(e, 3);
            float p[5];
            RandomParams(p, r);
            CallSlot<void>(e, 7, static_cast<const float *>(p));
            CallSlot<void>(e, 6, int32_t(1 + r() % 3));
            CallSlot<void>(e, 5, int32_t(r() % 4), int32_t(r() % 4));
            CallSlot<void>(e, 8);
            // Random heights in both fields (sometimes all still: the energy is then 0, at a threshold of 0).
            const bool still = r() % 5 == 0;
            for (cHeightField *f : {o->mCur.Get(), o->mPrev.Get()})
                for (float &h : f->mHeights) h = still ? 0.0f : (r() % 3 ? Value(r) * 0.1f : 0.0f);
            o->mMoving = true;
            Drain(b);
            PushWater(b, o, original, true);
            for (uint32_t step = 0; step < 12; ++step) {
                b.push_back(0x0b000000u | step);
                const float dt = r() % 2 ? kStep : DeltaTime(r);
                if (r() % 2) {
                    if (original) ctx.Original<FloatFn>(0xcbddb0)(e, dt);
                    else o->Step(dt);
                } else {
                    if (original) ctx.Original<FloatFn>(0xcbdd60)(e, dt);
                    else o->Advance(dt);
                }
                b.push_back(uint32_t(o->mMoving));
                Drain(b);
                PushWater(b, o, original, true);
            }
            CallSlot<uint32_t>(e, 2);
            Drain(b);
        }
        Same(ctx, blobs[0], blobs[1], "PoolWater_Step", seed);
    }
}
