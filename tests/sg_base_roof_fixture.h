#pragma once
// The shared fakes for nTSSG::cBaseSGRoof's tests (scenegraph rows LT3c2, tests/sg_base_roof.cpp, and LT3d, the mesh
// builders vf12 / vf13): the roof object block (a cBaseSGRoof of 0x14 bytes on a copy of the image's vtable 0xdbff14 whose
// slots 17 (the heights record) and 18 (the roof object) are logging fakes), the roof object (a tRoofObject of 0x38 bytes
// on a vtable whose slots 0 / 1 give the vertex counts), the diagonal roof type (0x60 bytes: the roof object at +8, the
// origin at +0x58 / +0x5c), the mesh builder faces (a cIIndexedMeshBuilder face {vtable, vbptr} whose virtual base,
// cIGeometryBuilder, is an svcfx fake: its Release counts) and the COM fakes (tests/ts_services_fixture.h): the director
// framework (slot 3 GetClassObject: logs the class and interface ids and the out pointer, then hands out a planned
// object counted, writes null or writes nothing, and answers a drawn word), the shape, the geometry node (slot 32
// AddPart, slot 33 ClearParts), the scene graph system (the cell 0x10cc458; slot 58 its roof manager), the roof manager
// (slot 9 the level's node or null), the level node (slot 95 takes the shape), the framework service (the cell
// 0x10c9378; slot 5 hands out the world database for 0x4a037ee3, else the system, counted) and the world database
// (slot 36 GetRoofs).
//
// fakes: cIIndexedMeshBuilder, cIGeometryBuilder, cIGeometryNode, cIShape, cIGZCOM, tRoofObject, cBaseSGRoof, cRoofManager, cTSSGSystem, cIWorldDB
//
// The face's slots 9 (AddPosition) and 11 (AddTexCoord) log the face and the floats' bits; they write nothing the caller
// reads. Per call they may rewrite the inputs the code under test must read again for every vertex (the heights record's
// data pointer, the roof type's origin) or only once (the pitches): `gPerturb` turns it on,
// both sides alike (the n-th call's change is drawn from the case and n).
#include "difftest.h"
#include "ts_services_fixture.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace sgroof {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Norm;
using svcfx::Obj;
using svcfx::P;

// The fakes' indices (svcfx::gObjs).
enum : unsigned {
    kFw = 0,     // the director framework (svcfx::gFrameworkIndex 0): slot 3 GetClassObject
    kShape,      // the roof's shape (mShape)
    kNode,       // the roof's geometry node (mGeometryNode): slots 32, 33
    kOldMesh,    // the virtual base of the mesh builder already held (face 0)
    kNewShape,   // handed out by GetClassObject
    kNewNode,
    kNewMesh,    // the virtual base of face 1
    kCompactor,  // ... of face 2
    kBounds,     // ... of face 3
    kSys,        // the scene graph system (cell 0x10cc458): slot 58
    kMgr,        // its roof manager: slot 9
    kLevel,      // the manager's node for a level: slot 95
    kService,    // the framework service (cell 0x10c9378): slot 5
    kWorld,      // the world database the service hands out for 0x4a037ee3: slot 36 GetRoofs
    kRoofs,      // GetRoofs' answer
    kFakeCount
};

constexpr uint32_t kSgCell = 0x10cc458, kServiceCell = 0x10c9378, kDiagonalMatrix = 0x100fde0;
constexpr uint32_t evDirector = 0xd1, evSlot17 = 0x1017, evSlot18 = 0x1018, evCount = 0x1100, evPosition = 0x1209,
                   evTexCoord = 0x120b, evMembersSet = 0x1300;

// ---- the blocks (registered per side: ResetAll clears the ranges) ----
alignas(16) inline uint8_t gRoof[0x14];     // the cBaseSGRoof the static tests run on
inline void *gRoofVT[24];                   // the image's vtable, slots 17 / 18 ours
alignas(16) inline uint8_t gRoofObject[0x38]; // the tRoofObject slot 18 gives
inline void *gRoofObjectVT[2];
alignas(16) inline uint8_t gRoofType[0x60]; // the diagonal roof type (the roof object at +8)
constexpr unsigned kMaxHeights = 16 * 16;
inline float gHeights[2][kMaxHeights];      // two arrays: the record's data pointer may move between vertices
inline const float *gHeightsRecord[1];      // slot 17's record: its first word the data
inline uint32_t gCounts[2];                 // the roof object's slot 0 (x) and 1 (y) answers

struct Face {
    void **vt;
    const int32_t *vbptr;
};
inline Face gFaces[4];
inline int32_t gVbTables[4][2];
inline void *gFaceVT[48];
constexpr unsigned kFaceBase[4] = {kOldMesh, kNewMesh, kCompactor, kBounds};

// ---- GetClassObject's plan (per call in order) ----
struct Answer {
    unsigned mode;   // 0 hand out `object` (its counted fake gets a reference), 1 write null, 2 write nothing
    uint32_t result; // the word returned
    void *object;
    unsigned counted; // the fake whose refs the hand-out bumps
};
inline Answer gAnswers[4];
inline unsigned gAnswerCount = 0, gAnswered = 0;

// ---- the perturbation of inputs between AddPosition calls ----
inline bool gPerturb = false;
inline uint32_t gPerturbSeed = 0, gPositions = 0;

inline uint32_t Mix(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2));
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12;
    return h;
}
inline uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
inline void PutFloat(uint8_t *at, uint32_t offset, float f) { std::memcpy(at + offset, &f, 4); }

// ---- the slot fakes ----
inline uint32_t GetClassObject(Obj *, uint32_t *args) // director framework slot 3 (class id, interface id, &out)
{
    if (gAnswered >= gAnswerCount) std::abort(); // a test bug: more calls than planned
    const Answer &a = gAnswers[gAnswered++];
    void **out = reinterpret_cast<void **>(uintptr_t(args[2]));
    if (a.mode == 0) *out = a.object, ++F(a.counted).refs;
    else if (a.mode == 1) *out = nullptr;
    return a.result;
}
// Framework service slot 5 (first id, second id, &out): the world database for 0x4a037ee3, else the scene graph system;
// counted either way.
inline uint32_t ServiceQuery(Obj *, uint32_t *args)
{
    const unsigned fake = args[0] == 0x4a037ee3u ? kWorld : kSys;
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &F(fake);
    ++F(fake).refs;
    return 0xa5a5a501u;
}

inline const float *const *__fastcall RoofSlot17(void *self, void *)
{
    Ev(evSlot17), Ev(Norm(P(self)));
    return gHeightsRecord;
}
inline void *__fastcall RoofSlot18(void *self, void *)
{
    Ev(evSlot18), Ev(Norm(P(self)));
    return gRoofObject;
}
inline uint32_t __fastcall CountX(void *self, void *)
{
    Ev(evCount), Ev(Norm(P(self))), Ev(0);
    return gCounts[0];
}
inline uint32_t __fastcall CountY(void *self, void *)
{
    Ev(evCount), Ev(Norm(P(self))), Ev(1);
    return gCounts[1];
}

// The inputs a later vertex reads again (or must not), changed after the n-th position.
inline void PerturbAfter(uint32_t n)
{
    const uint32_t h = Mix(gPerturbSeed, n);
    if (h % 3 == 0) gHeightsRecord[0] = gHeightsRecord[0] == gHeights[0] ? gHeights[1] : gHeights[0];
    if (h % 7 == 0) PutFloat(gRoofType, 0x58 + (h >> 10 & 4), float(int32_t(h >> 16 & 0xff) - 128) * 0.125f);
    if (h % 11 == 0) PutFloat(gRoofObject, 0x28, float(h >> 20 & 0xff) * 0.03125f); // read once (vf9)
    if (h % 13 == 0) PutFloat(gRoofType, 0x30, float(h >> 22 & 0xff) * 0.03125f);   // read once (vf10)
}
inline void __fastcall AddPosition(Face *self, void *, const float *p)
{
    Ev(evPosition), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(Bits(p[2]));
    if (gPerturb) PerturbAfter(gPositions);
    ++gPositions;
}
inline void __fastcall AddTexCoord(Face *self, void *, const float *p, uint32_t set)
{
    Ev(evTexCoord), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(set);
}

// The face slots the builders emit faces with (LT3d): 28 MarkUnknown, 29 CommitGroup, 35 AddPositionIndex, 36
// AddNormalIndex, 37 AddTexCoordIndex; each logs its slot, the face and its words.
constexpr uint32_t evFaceSlot = 0x1400;
inline void __fastcall FaceMark(Face *self, void *) { Ev(evFaceSlot + 28), Ev(Norm(P(self))); }
inline void __fastcall FaceCommit(Face *self, void *) { Ev(evFaceSlot + 29), Ev(Norm(P(self))); }
inline void __fastcall FacePositionIndex(Face *self, void *, uint32_t v) { Ev(evFaceSlot + 35), Ev(Norm(P(self))), Ev(v); }
inline void __fastcall FaceNormalIndex(Face *self, void *, uint32_t v) { Ev(evFaceSlot + 36), Ev(Norm(P(self))), Ev(v); }
inline void __fastcall FaceTexCoordIndex(Face *self, void *, uint32_t v, uint32_t set)
{
    Ev(evFaceSlot + 37), Ev(Norm(P(self))), Ev(v), Ev(set);
}

// The face slots the gable roofs' mesh slot (vf24, LT3e) calls: 0 Reset, 1 Finish, 10 AddNormal (the three floats' bits),
// 27 SetGroupName (the name logged as its characters).
inline void __fastcall FaceReset(Face *self, void *, uint32_t v) { Ev(evFaceSlot + 0), Ev(Norm(P(self))), Ev(v); }
inline void __fastcall FaceFinish(Face *self, void *) { Ev(evFaceSlot + 1), Ev(Norm(P(self))); }
inline void __fastcall FaceNormal(Face *self, void *, const float *n)
{
    Ev(evFaceSlot + 10), Ev(Norm(P(self))), Ev(Bits(n[0])), Ev(Bits(n[1])), Ev(Bits(n[2]));
}
inline void __fastcall FaceGroupName(Face *self, void *, const char *name)
{
    Ev(evFaceSlot + 27), Ev(Norm(P(self)));
    for (const char *c = name;; ++c) { // the name's characters: ours is a constant in the source, the original's a string in the image
        Ev(uint8_t(*c));
        if (!*c) break;
    }
}

// The shape's slot 34 (BindMaterial: material and subset names). The sources pass their own constants where the original
// passed its image's name cells, so the call is logged with the names' characters, not their addresses.
inline uint32_t LogBindNames(Obj *self, uint32_t *args)
{
    Ev(self->id), Ev(34);
    for (int i = 0; i < 2; ++i)
        for (const char *c = reinterpret_cast<const char *>(args[i]);; ++c) {
            Ev(uint8_t(*c));
            if (!*c) break;
        }
    return 0;
}

// ---- a subclass-sized roof block (LT3e on: the gable roofs, 0x64 or 0x98 bytes) ----
// The block on a copy of a subclass's image vtable (kBigSlots slots), slots 17 / 18 the fakes above as for gRoof; a test
// fakes the other slots it calls. Registered by BeginBigRoof (after BeginSide), with the heights record.
constexpr unsigned kBigSlots = 32;
alignas(16) inline uint8_t gBigRoof[0x98];
inline void *gBigRoofVT[kBigSlots];
inline void BeginBigRoof(uint32_t vtableRva)
{
    for (unsigned i = 0; i < kBigSlots; ++i) gBigRoofVT[i] = GameAddress<void *>(vtableRva)[i];
    gBigRoofVT[17] = reinterpret_cast<void *>(&RoofSlot17);
    gBigRoofVT[18] = reinterpret_cast<void *>(&RoofSlot18);
    svcfx::AddRange(gBigRoof, sizeof gBigRoof, 0x750000);
    svcfx::AddRange(gBigRoofVT, sizeof gBigRoofVT, 0x760000);
    svcfx::AddRange(gHeightsRecord, sizeof gHeightsRecord, 0x770000);
}

inline void OnDirector() { Ev(evDirector); }

// The roof under test (gRoof, or the destructor test's heap block): the parts' Release logs which of its three members
// are set at that moment (vf6 / vf7 clear a member before releasing the object it held), then counts as svcfx's does.
inline const uint8_t *gWatchedRoof = gRoof;
inline uint32_t ReleaseSeeingRoof(svcfx::Obj *self, uint32_t *)
{
    uint32_t w[3];
    std::memcpy(w, gWatchedRoof + 8, sizeof w);
    Ev(evMembersSet), Ev(uint32_t(w[0] != 0) | uint32_t(w[1] != 0) << 1 | uint32_t(w[2] != 0) << 2);
    return uint32_t(--self->refs);
}

// ---- the world ----

// Resets the fakes and the blocks' registrations for one side: the static roof block's vtable, the faces (each over its
// fake), the roof object's vtable, GetClassObject's plan cleared. The blocks' contents are the test's.
inline void BeginSide()
{
    svcfx::ResetAll();
    svcfx::gOnDirectorFramework = &OnDirector;
    for (unsigned i = 0; i < 24; ++i) gRoofVT[i] = GameAddress<void *>(0xdbff14u)[i];
    gRoofVT[17] = reinterpret_cast<void *>(&RoofSlot17);
    gRoofVT[18] = reinterpret_cast<void *>(&RoofSlot18);
    gRoofObjectVT[0] = reinterpret_cast<void *>(&CountX);
    gRoofObjectVT[1] = reinterpret_cast<void *>(&CountY);
    gFaceVT[9] = reinterpret_cast<void *>(&AddPosition);
    gFaceVT[11] = reinterpret_cast<void *>(&AddTexCoord);
    gFaceVT[28] = reinterpret_cast<void *>(&FaceMark);
    gFaceVT[29] = reinterpret_cast<void *>(&FaceCommit);
    gFaceVT[35] = reinterpret_cast<void *>(&FacePositionIndex);
    gFaceVT[36] = reinterpret_cast<void *>(&FaceNormalIndex);
    gFaceVT[37] = reinterpret_cast<void *>(&FaceTexCoordIndex);
    gFaceVT[0] = reinterpret_cast<void *>(&FaceReset);
    gFaceVT[1] = reinterpret_cast<void *>(&FaceFinish);
    gFaceVT[10] = reinterpret_cast<void *>(&FaceNormal);
    gFaceVT[27] = reinterpret_cast<void *>(&FaceGroupName);
    for (unsigned i = 0; i < 4; ++i) {
        gFaces[i].vt = gFaceVT;
        gFaces[i].vbptr = gVbTables[i];
        gVbTables[i][0] = -4;
        gVbTables[i][1] = int32_t(P(&F(kFaceBase[i])) - (P(&gFaces[i]) + 4));
    }
    F(kFw).Set(3, "ddp", 0u, &GetClassObject);
    gWatchedRoof = gRoof;
    for (unsigned part : {kShape, kNode, kOldMesh}) F(part).Set(2, "", 0u, &ReleaseSeeingRoof);
    F(kNode).Set(32, "p");
    F(kNode).Set(33, "");
    F(kSys).Set(58, "", &F(kMgr));
    F(kMgr).Set(9, "d");
    F(kLevel).Set(95, "p");
    F(kService).Set(5, "ddp", 0u, &ServiceQuery);
    F(kWorld).Set(36, "", &F(kRoofs));
    svcfx::AddRange(gRoof, sizeof gRoof, 0x710000);
    svcfx::AddRange(gRoofVT, sizeof gRoofVT, 0x720000);
    svcfx::AddRange(gRoofObject, sizeof gRoofObject, 0x730000);
    svcfx::AddRange(gRoofType, sizeof gRoofType, 0x740000);
    for (unsigned i = 0; i < 4; ++i) svcfx::AddRange(&gFaces[i], sizeof(Face), 0x810000 + (i << 16));
    gAnswerCount = gAnswered = 0;
    gPositions = 0;
}

// The roof block's words (+0 the vtable, +4 the count, the three members) by their kinds.
inline void RoofWords(Blob &b, const uint8_t *roof)
{
    uint32_t w[5];
    std::memcpy(w, roof, sizeof w);
    b.push_back(Norm(w[0])), b.push_back(w[1]);
    for (int i = 2; i < 5; ++i) b.push_back(Norm(w[i]));
}

// Plugs the cells in for a test's scope: the director (svcfx::Globals), the scene graph cell (set per case) and the
// framework service.
struct Cells {
    svcfx::Globals globals;
    Cells()
    {
        globals.Set(kSgCell, nullptr);
        globals.Set(kServiceCell, &F(kService));
        svcfx::gFrameworkIndex = kFw;
        // The log never grows inside a call (a delete window, the heap counts): room for the largest grid's positions.
        svcfx::gEv.reserve(1 << 16);
    }
    ~Cells()
    {
        svcfx::gOnDirectorFramework = nullptr;
    }
    Cells(const Cells &) = delete;
    Cells &operator=(const Cells &) = delete;
};

} // namespace sgroof
