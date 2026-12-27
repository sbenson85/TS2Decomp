// Differential tests for cTSMainToolbar's view slots (src/ui/cTSMainToolbarView.size.cpp): 0x61838f, 0x620c7e (slot 27),
// 0x621ba2 (slot 29), 0x6206fc, 0x61b1d5 (slot 37), 0x61b36c (slot 38), 0x61fc26 (slot 76), 0x61fed5 (slot 82).
//
// The toolbar is a raw 0x130-byte block whose cITSMainToolbar face (+0x1c) is a table of recorders, so the virtual calls
// the bodies make on the toolbar itself (slots 18, 19, 23, 26, 27, 28, 29) are logged and answered alike on both sides.
// Everything else they reach is a recording fake. The originals are called on the face (0x6206fc on the object), ours as
// qualified member calls. Stood in for on both sides: 0x6206fc (under slot 29 only), 0x20dd6f (the world database ref),
// 0x20df26 (the scene graph system), 0x1ae18d (the COM registry), 0x7ddd30 (the tile value), and on the image the dead
// trace calls (0x61ea5d, 0x61eb0d, 0x620b31, 0x620b85, 0x620ba1).
//
// Narrowings (what eax is not compared, and why):
// - SetLevel (0x620c7e) and SetView (0x621ba2) are void to their callers: the original leaves the follower's Release
//   count or 0 (0x620f47) and its last callee's return (0x621ce4).
// - GoToObject (0x61b1d5) and FollowPerson (0x61b36c): no caller reads eax; the original's early out leaves `this` (0x61b1e2 to
//   0x61b32e) and the other paths their last callee's return.
// - PickLotPoint (0x61fc26) returns a bool: compared as al (0x61fd68 is `xor al, al`).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "compgeom/Linear3.h"
#include "game/game.h"
#include "gz/cFloatEvents.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldTileMath.h"

#include <cstring>
#include <random>
#include <vector>

namespace toolbar2_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Sys = cTSMainToolbar;

constexpr uint32_t kTag = 0x7d000000;
constexpr uint32_t kMoreTag = 0x7b000000;
constexpr uint32_t kObjectTag = 0x7a000000;

// ---- the fakes ----

enum : unsigned {
    kState, kCameras, kFloors, kWalls, kQueries, kStrategy, kServer, kScene, kOutside, kRoofs, kPartitions, kApp, kTable,
    kWindow78, kController, kView, kViewWin, kRoot, kWinMgr, kD, kCom, kCursor, kBox, kDialogWin,
};
enum : unsigned { kScenes = 3, kChildren = 3 };
// Iterators: scene cursor / begin / end, child cursor / begin / end per scene; scene nodes and child nodes.
enum : unsigned {
    mSceneIt = 0, mChildIt = mSceneIt + 3, mSceneNode = mChildIt + 3 * kScenes, mChildNode = mSceneNode + kScenes,
    mSg = mChildNode + kScenes * kChildren, mBody, mTitle, mAnchor, mPersonTmp, kMore,
};
Obj gMore[kMore];
Obj &M(unsigned i) { return gMore[i]; }

// A virtual-base object: a table at +0, a vbtable pointer at +4 whose every entry after the first is the base at +8.
const int32_t kVbTable[8] = {-4, 4, 4, 4, 4, 4, 4, 4};
struct VObj {
    void *const *vt;
    const int32_t *vbtab;
    Obj base;
};
VObj gCamera, gSims, gModel, gOption[kScenes * kChildren];
// Plain objects with tables longer than a fake's: the world database, the object, the person, the dialog.
struct Plain {
    void *const *vt;
    uint32_t id;
};
Plain gWorldDb, gSimObject, gPerson, gDialog;
void *gSimsVt[32], *gModelVt[64], *gOptionVt[16], *gWorldVt[128], *gObjectVt[192], *gPersonVt[16], *gDialogVt[16],
    *gFaceVt[94], *gEmptyVt[4];

struct Case {
    std::mt19937 rng;
    int32_t level, panelMode, view, first, last, minLevel, maxLevel, category, width, height;
    bool world, sg, floors, sims, modelYes, available, person, object, comOk, boxOk, cursor, visible, d;
    int scenes, children[kScenes], option[kScenes * kChildren];
    int16_t room;
    uint32_t hitAfter, casts;
    bool farSpiral;
    uint32_t Draw(uint32_t n) { return uint32_t(rng() % n); }
};
Case gCase;
bool gNeedsWorld;

float Coordinate() { return float(int(gCase.Draw(2000)) - 1000) / 4.0f; }
void LogFloat(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    Ev(bits);
}
uint32_t Norm(const void *p) { return svcfx::Norm(P(p)); }
// Writes the pointer an out argument (passed as a word) receives.
void Out(uint32_t at, void *value) { std::memcpy(reinterpret_cast<void *>(uintptr_t(at)), &value, sizeof(value)); }

// ---- the toolbar face's slots ----

void __fastcall FaceVoid18(void *self, void *) { Ev(0xfa0018), Ev(Norm(self)); }
void __fastcall FaceVoid19(void *self, void *) { Ev(0xfa0019), Ev(Norm(self)); }
int32_t __fastcall FacePanelMode(void *self, void *) { Ev(0xfa0023), Ev(Norm(self)); return gCase.panelMode; }
int32_t __fastcall FaceLevel(void *self, void *) { Ev(0xfa0026), Ev(Norm(self)); return gCase.level; }
uint32_t __fastcall FaceSetLevel(void *self, void *, uint32_t a) { Ev(0xfa0027), Ev(Norm(self)), Ev(a); return gCase.Draw(9); }
int32_t __fastcall FaceView(void *self, void *) { Ev(0xfa0028), Ev(Norm(self)); return gCase.view; }
uint32_t __fastcall FaceSetView(void *self, void *, uint32_t a) { Ev(0xfa0029), Ev(Norm(self)), Ev(a); return gCase.Draw(9); }

// ---- the camera ----

uint32_t CameraQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (!gCase.sims) return 0;
    ++gSims.base.refs;
    Out(a[1], &gSims);
    return 1;
}
uint32_t OnQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    Ev(a[1]);
    auto *const event = reinterpret_cast<nGZEvent::cVector3fEvent *>(uintptr_t(a[2]));
    Ev(event->GetEventType());
    Ev(event->GetSize());
    for (float v : event->mValue) LogFloat(v);
    return gCase.Draw(2);
}
void __fastcall SimsFollowEnabled(VObj *self, void *, uint32_t on) { Ev(0x5100), Ev(Norm(self)), Ev(on & 0xff); }
void __fastcall SimsFollowTarget(VObj *self, void *, cIGZUnknown *target, const char *part, uint32_t id)
{
    Ev(0x5102);
    Ev(Norm(self));
    Ev(Norm(target));
    for (const char *p = part; *p; ++p) Ev(uint8_t(*p));
    Ev(id);
}

// ---- the object model, the object, the person ----

void *__fastcall ModelTransform(VObj *self, void *, float *out)
{
    Ev(0x5454);
    Ev(Norm(self));
    for (int i = 0; i < 7; ++i) out[i] = Coordinate();
    return out;
}
uint8_t __fastcall ObjectModel(Plain *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Ev(0x0b12);
    Ev(Norm(self));
    Ev(classId);
    Ev(iid);
    if (!gCase.modelYes) return 0;
    ++gModel.base.refs;
    *out = &gModel;
    return 1;
}
int16_t __fastcall ObjectCategory(Plain *self, void *) { Ev(0x0b36), Ev(Norm(self)); return int16_t(gCase.category); }
void *__fastcall ObjectPosition(Plain *self, void *, float *out)
{
    Ev(0x0b42);
    Ev(Norm(self));
    for (int i = 0; i < 3; ++i) out[i] = Coordinate();
    return out;
}
uint8_t __fastcall ObjectAvailable(Plain *self, void *) { Ev(0x0bbc), Ev(Norm(self)); return gCase.available ? 1 : 0; }
void *__fastcall PersonObject(Plain *self, void *) { Ev(0x0c08), Ev(Norm(self)); return &gSimObject; }

// ---- the world ----

void *__fastcall WorldRoofs(Plain *, void *) { Ev(0x1036); return &F(kRoofs); }
void *__fastcall WorldPartitions(Plain *, void *) { Ev(0x1039); return &F(kPartitions); }
int32_t __fastcall WorldMin(Plain *, void *) { Ev(0x1088); return gCase.minLevel; }
int32_t __fastcall WorldMax(Plain *, void *) { Ev(0x1089); return gCase.maxLevel; }
void *__fastcall WorldOutside(Plain *, void *) { Ev(0x1100); return &F(kOutside); }
int32_t gWorldRefs;
uint32_t __fastcall WorldRelease(Plain *, void *) { Ev(0x1002); return uint32_t(--gWorldRefs); }
uint32_t RoomAt(Obj *, uint32_t *a)
{
    const auto *position = reinterpret_cast<const float *>(uintptr_t(a[0]));
    for (int i = 0; i < 3; ++i) LogFloat(position[i]);
    Ev(a[1]);
    Ev(a[2] & 0xff);
    return uint16_t(gCase.room);
}

// ---- scene graph ----

struct Range {
    Obj *current, *begin, *end;
};
void MakeRange(Range *out, unsigned base, unsigned count)
{
    Obj &current = M(base), &begin = M(base + 1), &end = M(base + 2);
    current.value[0] = begin.value[0] = 0;
    end.value[0] = count;
    ++current.refs, ++begin.refs, ++end.refs;
    *out = {&current, &begin, &end};
}
uint32_t IteratorEqual(Obj *self, uint32_t *a) { return self->value[0] == reinterpret_cast<Obj *>(uintptr_t(a[0]))->value[0]; }
uint32_t IteratorNext(Obj *self, uint32_t *)
{
    ++self->value[0];
    return 0;
}
uint32_t SceneGet(Obj *self, uint32_t *) { return P(&M(mSceneNode + self->value[0])); }
uint32_t ChildGet(Obj *self, uint32_t *) { return P(&M(mChildNode + self->value[1] * kChildren + self->value[0])); }
uint32_t GetScenes(Obj *, uint32_t *a)
{
    MakeRange(reinterpret_cast<Range *>(uintptr_t(a[0])), mSceneIt, unsigned(gCase.scenes));
    return a[0];
}
uint32_t MakeChildren(Obj *self, uint32_t *a)
{
    const unsigned scene = unsigned(self - &M(mSceneNode));
    Ev(a[1]);
    Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[2]))[1]); // the filter's iid
    const unsigned base = mChildIt + scene * 3;
    for (unsigned i = 0; i < 3; ++i) M(base + i).value[1] = scene;
    MakeRange(reinterpret_cast<Range *>(uintptr_t(a[0])), base, unsigned(gCase.children[scene]));
    return a[0];
}
uint32_t NodeQuery(Obj *self, uint32_t *a)
{
    const unsigned child = unsigned(self - &M(mChildNode));
    Ev(a[0]);
    const int kind = gCase.option[child]; // 0 refused, 1 given, 2 given but answered false
    if (kind) {
        ++gOption[child].base.refs;
        Out(a[1], &gOption[child]);
    }
    return kind == 1 ? 0x101 : 0x100;
}
void __fastcall OptionView(VObj *self, void *, uint32_t on, uint32_t view2, uint32_t view1)
{
    Ev(0x0d14);
    Ev(Norm(self));
    Ev(on & 0xff);
    Ev(view2 & 0xff);
    Ev(view1 & 0xff);
}

// ---- picking ----

uint32_t ScreenRay(Obj *, uint32_t *a)
{
    auto *const ray = reinterpret_cast<float *>(uintptr_t(a[0]));
    Ev(a[1]);
    Ev(a[2]);
    for (int i = 0; i < 6; ++i) ray[i] = Coordinate();
    return a[0];
}
uint32_t RayCast(Obj *, uint32_t *a)
{
    auto *const t = reinterpret_cast<float *>(uintptr_t(a[0]));
    LogFloat(*t);
    const auto *const line = reinterpret_cast<const uint32_t *>(uintptr_t(a[2]));
    for (int i = 1; i < 7; ++i) Ev(line[i]); // the ray's origin and direction
    if (++gCase.casts != gCase.hitAfter) return 0;
    *t = float(int(gCase.Draw(200))) / 8.0f;
    return 1;
}
int32_t *__cdecl StandTileValue(int32_t *out, const int32_t *in)
{
    Ev(0x7ddd30);
    for (int i = 0; i < 3; ++i) Ev(uint32_t(in[i]));
    out[0] = in[0] ^ 1;
    out[1] = in[1] ^ 2;
    out[2] = int32_t(gCase.Draw(5));
    return out;
}

// A bool argument: only its low byte is defined (the original pushes whatever the rest of the register held).
uint32_t LowByte(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xff);
    return 0;
}

// ---- messages and the dialog ----

const uint8_t *gObject; // the toolbar under test
// The view and level that whoever is called finds in the toolbar.
void LogView()
{
    uint32_t words[2];
    std::memcpy(words, gObject + 0x50, sizeof(words));
    Ev(words[0]), Ev(words[1]);
}
uint32_t Message(Obj *, uint32_t *a)
{
    LogView();
    const auto *const words = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 1; i < 11; ++i) Ev(words[i]);
    return gCase.Draw(2);
}
uint32_t WindowMessage(Obj *, uint32_t *a)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(words[i]);
    return 1;
}
uint32_t PostMessageTo(Obj *, uint32_t *a)
{
    Ev(svcfx::Norm(a[0]));
    const auto *const words = reinterpret_cast<const uint32_t *>(uintptr_t(a[1]));
    for (int i = 0; i < 4; ++i) Ev(words[i]);
    return 0;
}
uint32_t ClassObject(Obj *, uint32_t *a)
{
    Ev(a[0]);
    Ev(a[1]);
    if (!gCase.comOk) return 0x100;
    gDialog.id = 1;
    Out(a[2], &gDialog);
    return 0x101;
}
uint8_t __fastcall DialogQuery(Plain *, void *, uint32_t iid, void **out)
{
    Ev(0x0e00);
    Ev(iid);
    if (!gCase.boxOk) return 0;
    ++F(kBox).refs;
    *out = &F(kBox);
    return 1;
}
uint32_t __fastcall DialogAddRef(Plain *, void *) { Ev(0x0e01); return 2; }
uint32_t __fastcall DialogRelease(Plain *, void *) { Ev(0x0e02); return 0; }
void *__fastcall DialogWindow(Plain *, void *) { Ev(0x0e03); return &F(kDialogWin); }
void __fastcall DialogAnchor(Plain *, void *, void *anchor) { Ev(0x0e13), Ev(Norm(anchor)); }

void *StandComPtr() { Ev(0x1ae18d); return &F(kCom); }
ScopedRef *__fastcall StandWorldRef(ScopedRef *holder)
{
    Ev(0x20dd6f);
    holder->mObject = gCase.world ? &gWorldDb : nullptr;
    if (gCase.world) ++gWorldRefs;
    return holder;
}
nGZSceneGraph::cISceneGraphSystem *__cdecl StandSceneGraph()
{
    Ev(0x20df26);
    return gCase.sg ? reinterpret_cast<nGZSceneGraph::cISceneGraphSystem *>(&M(mSg)) : nullptr;
}
void __fastcall StandOverride(void *self, void *, uint32_t on) { Ev(0x6206fc), Ev(Norm(self)), Ev(on & 0xff), LogView(); }
uint32_t __cdecl StandTrace() { return 0; }

// ---- the world of one case ----

void BuildFakes(uint32_t seed)
{
    svcfx::ResetAll();
    for (unsigned i = 0; i < kMore; ++i) M(i).Reset(300 + i);
    std::mt19937 &rng = gCase.rng;
    rng.seed(seed * 2654435761u + 11);
    auto draw = [&](uint32_t n) { return uint32_t(rng() % n); };
    gCase.level = int32_t(draw(9)) - 2;
    gCase.panelMode = draw(3) ? int32_t(draw(12)) : 8;
    gCase.view = int32_t(draw(5));
    gCase.first = int32_t(draw(5)) - 2;
    gCase.last = gCase.first + int32_t(draw(8)) - 3; // below first too: an empty range
    gCase.minLevel = int32_t(draw(5)) - 3;
    gCase.maxLevel = gCase.minLevel + int32_t(draw(7)) - 1;
    gCase.category = int32_t(draw(6)) - 1;
    gCase.width = draw(5) == 0 ? int32_t(draw(3)) : 1 + int32_t(draw(80));
    gCase.height = draw(5) == 0 ? int32_t(draw(3)) : 1 + int32_t(draw(80));
    gCase.world = draw(5) != 0;
    if (gNeedsWorld) gCase.world = true; // the body uses the world database unchecked
    gCase.sg = draw(6) != 0;
    gCase.floors = draw(5) != 0;
    gCase.sims = draw(4) != 0;
    gCase.modelYes = draw(4) != 0;
    gCase.available = draw(5) != 0;
    gCase.person = draw(6) != 0;
    gCase.object = draw(5) != 0;
    gCase.comOk = draw(3) != 0;
    gCase.boxOk = draw(3) != 0;
    gCase.cursor = draw(4) != 0;
    gCase.visible = draw(2) != 0;
    gCase.d = draw(4) != 0;
    gCase.scenes = int(draw(kScenes + 1));
    for (int &n : gCase.children) n = int(draw(kChildren + 1));
    for (int &o : gCase.option) o = draw(8) == 0 ? 2 : int(draw(2));
    gCase.room = int16_t(draw(3) == 0 ? 0 : 1 + draw(4));
    gCase.hitAfter = draw(6) == 0 ? 100000u : 1 + draw(12);
    gCase.casts = 0;
    // A window that holds the whole spiral, hit on the last tries or not at all.
    gCase.farSpiral = draw(40) == 0;
    if (gCase.farSpiral) gCase.width = gCase.height = 100000, gCase.hitAfter = 4000 + draw(3);
    gWorldRefs = 100;

    gCamera.base.Reset(400), gSims.base.Reset(401), gModel.base.Reset(402);
    for (unsigned i = 0; i < kScenes * kChildren; ++i) gOption[i].base.Reset(410 + i);
    gCamera.vbtab = gSims.vbtab = gModel.vbtab = kVbTable;
    gCamera.vt = gEmptyVt;
    gSims.vt = gSimsVt;
    gModel.vt = gModelVt;
    for (VObj &o : gOption) o.vt = gOptionVt, o.vbtab = kVbTable;
    gSimsVt[0] = reinterpret_cast<void *>(&SimsFollowEnabled);
    gSimsVt[2] = reinterpret_cast<void *>(&SimsFollowTarget);
    gModelVt[54] = reinterpret_cast<void *>(&ModelTransform);
    gOptionVt[14] = reinterpret_cast<void *>(&OptionView);
    gCamera.base.Set(0, "dp", 0, &CameraQuery);
    gSims.base.Set(4, "ddx", 0, &OnQuery);
    gCamera.base.Set(4, "ddx", 0, &OnQuery);

    gWorldDb = {gWorldVt, 500}, gSimObject = {gObjectVt, 501}, gPerson = {gPersonVt, 502}, gDialog = {gDialogVt, 503};
    gWorldVt[2] = reinterpret_cast<void *>(&WorldRelease);
    gWorldVt[36] = reinterpret_cast<void *>(&WorldRoofs);
    gWorldVt[39] = reinterpret_cast<void *>(&WorldPartitions);
    gWorldVt[88] = reinterpret_cast<void *>(&WorldMin);
    gWorldVt[89] = reinterpret_cast<void *>(&WorldMax);
    gWorldVt[100] = reinterpret_cast<void *>(&WorldOutside);
    gObjectVt[9] = reinterpret_cast<void *>(&ObjectModel);  // FindModelInterface (slot 37's)
    gObjectVt[12] = reinterpret_cast<void *>(&ObjectModel); // QueryModelInterface (slot 38's)
    gObjectVt[36] = reinterpret_cast<void *>(&ObjectCategory);
    gObjectVt[42] = reinterpret_cast<void *>(&ObjectPosition);
    gObjectVt[188] = reinterpret_cast<void *>(&ObjectAvailable);
    gPersonVt[8] = reinterpret_cast<void *>(&PersonObject);
    gDialogVt[0] = reinterpret_cast<void *>(&DialogQuery);
    gDialogVt[1] = reinterpret_cast<void *>(&DialogAddRef);
    gDialogVt[2] = reinterpret_cast<void *>(&DialogRelease);
    gDialogVt[3] = reinterpret_cast<void *>(&DialogWindow);
    gDialogVt[13] = reinterpret_cast<void *>(&DialogAnchor);
    gFaceVt[18] = reinterpret_cast<void *>(&FaceVoid18);
    gFaceVt[19] = reinterpret_cast<void *>(&FaceVoid19);
    gFaceVt[23] = reinterpret_cast<void *>(&FacePanelMode);
    gFaceVt[26] = reinterpret_cast<void *>(&FaceLevel);
    gFaceVt[27] = reinterpret_cast<void *>(&FaceSetLevel);
    gFaceVt[28] = reinterpret_cast<void *>(&FaceView);
    gFaceVt[29] = reinterpret_cast<void *>(&FaceSetView);

    F(kState).Set(34, 0, &F(kWalls));
    F(kState).Set(38, 0, gCase.floors ? &F(kFloors) : nullptr);
    F(kState).Set(46, 0, &F(kQueries));
    F(kState).Set(53, 0, &F(kCameras));
    F(kCameras).Set(37, 0, &gCamera);
    F(kFloors).Set(9, "d", 0u);
    F(kWalls).Set(22, "d", 0u);
    F(kQueries).Set(10, 0, &F(kStrategy));
    F(kServer).Set(3, "x", 0, &Message);
    F(kServer).Set(4, "xd", 0, &Message);
    F(kScene).Set(12, "dd", 0u);
    F(kScene).Set(19, 0, uint32_t(gCase.first));
    F(kScene).Set(20, 0, uint32_t(gCase.last));
    F(kOutside).Set(7, "d", 0u);
    F(kOutside).Set(8, "x", 0, &LowByte);
    F(kRoofs).Set(19, "x", 0, &LowByte);
    F(kPartitions).Set(80, "xdd", 0, &RoomAt);
    F(kApp).Set(26, 0, &F(kTable));
    F(kTable).Set(29, "d", gCase.object ? P(&gSimObject) : 0);
    F(kWindow78).Set(3, "x", 0, &WindowMessage);
    F(kView).Set(15, 0, &F(kViewWin));
    F(kView).Set(21, "xdd", 0, &ScreenRay);
    F(kView).Set(35, 0, &F(kRoot));
    F(kViewWin).Set(49, 0, uint32_t(gCase.width));
    F(kViewWin).Set(50, 0, uint32_t(gCase.height));
    F(kRoot).Set(92, "xpx", 0, &RayCast);
    F(kWinMgr).Set(33, 0, gCase.cursor ? &F(kCursor) : nullptr);
    F(kWinMgr).Set(42, "p", 0x42);
    F(kWinMgr).Set(13, "xx", 0, &PostMessageTo);
    F(kD).Set(45, "ppddd", 0x45);
    F(kD).Set(13, "xx", 0, &PostMessageTo);
    F(kCom).Set(3, "ddx", 0, &ClassObject);
    F(kCursor).Set(12, "d", 1);
    F(kCursor).Set(14, 0, 0u);
    F(kCursor).Set(16, 0, gCase.visible ? 1 : 0);
    F(kBox).Set(5, "ppd", 0x101);
    F(kDialogWin).Set(5, 0, 1);
    F(kDialogWin).Set(6, 0, &F(kWinMgr));
    F(kDialogWin).Set(79, "d", 0u);

    M(mSg).Set(3, "x", 0, &GetScenes);
    for (unsigned i = 0; i < 3; ++i) {
        Obj &it = M(mSceneIt + i);
        it.Set(4, "p", 0, &IteratorEqual);
        it.Set(5, 0, 0, &SceneGet);
        it.Set(6, 0, 0, &IteratorNext);
    }
    for (unsigned i = 0; i < 3 * kScenes; ++i) {
        Obj &it = M(mChildIt + i);
        it.Set(4, "p", 0, &IteratorEqual);
        it.Set(5, 0, 0, &ChildGet);
        it.Set(6, 0, 0, &IteratorNext);
    }
    for (unsigned i = 0; i < kScenes; ++i) M(mSceneNode + i).Set(44, "xdx", 0, &MakeChildren);
    for (unsigned i = 0; i < kScenes * kChildren; ++i) M(mChildNode + i).Set(0, "dx", 0, &NodeQuery);

    *GameAddress<void *>(0x10cc458) = &F(kState);
    *GameAddress<void *>(0x10cc460) = &F(kScene);
    *GameAddress<void *>(0x10cc45c) = gCase.world ? &gWorldDb : nullptr;
    *GameAddress<void *>(0x10f519c) = &F(kServer);
    *GameAddress<void *>(0x10f51ac) = gCase.d ? &F(kD) : nullptr;
    *GameAddress<void *>(0x10cc2e4) = &F(kWinMgr);
    *GameAddress<void *>(svcfx::kAppCell) = &F(kApp);
}

enum Function { fQuery, fSetLevel, fSetView, fOverride, fGoToObject, fFollowPerson, fPickLotPoint, fDialog };

void Run(difftest::Context &ctx, Function function, uint32_t rva, const char *name, uint32_t cases)
{
    char traceFlag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", traceFlag, sizeof(traceFlag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    for (uint32_t cell : {0x10cc458u, 0x10cc460u, 0x10cc45cu, 0x10f519cu, 0x10f51acu, 0x10cc2e4u, svcfx::kAppCell})
        globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    shape::StandIn worldRef(0x20dd6f, &AcquireWorldDBRef, &StandWorldRef);
    shape::StandIn sceneGraph(0x20df26, &GetCachedSceneGraphSystem, &StandSceneGraph);
    shape::StandIn com(0x1ae18d, &GZCOM, &StandComPtr);
    shape::StandIn tile(0x7ddd30, &worldmath::WithTileValue, &StandTileValue);
    shape::CodePatch trace1(0x61ea5d, shape::CodeOf(&StandTrace));
    shape::CodePatch trace2(0x61eb0d, shape::CodeOf(&StandTrace));
    shape::CodePatch trace3(0x620b31, shape::CodeOf(&StandTrace));
    shape::CodePatch trace4(0x620b85, shape::CodeOf(&StandTrace));
    shape::CodePatch trace5(0x620ba1, shape::CodeOf(&StandTrace));

    gNeedsWorld = function == fSetLevel || function == fOverride || function == fGoToObject || function == fFollowPerson;
    alignas(8) static uint8_t object[Sys::kSize];
    gObject = object;
    for (uint32_t seed = 1; seed <= cases; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            BuildFakes(seed);
            if (function == fFollowPerson && seed % 8 == 0) F(kCameras).Set(37, 0, nullptr); // no camera (0x61b3db)
            svcfx::AddRange(object, sizeof(object), kTag);
            svcfx::AddRange(gMore, sizeof(gMore), kMoreTag);
            VObj *const virtuals[] = {&gCamera, &gSims, &gModel};
            for (unsigned i = 0; i < 3; ++i) svcfx::AddRange(virtuals[i], sizeof(VObj), kObjectTag | i << 16);
            svcfx::AddRange(gOption, sizeof(gOption), kObjectTag | 3 << 16);
            Plain *const plains[] = {&gWorldDb, &gSimObject, &gPerson, &gDialog};
            for (unsigned i = 0; i < 4; ++i) svcfx::AddRange(plains[i], sizeof(Plain), kObjectTag | (8 + i) << 16);

            std::mt19937 rng(seed * 7919u + 3);
            auto draw = [&](uint32_t n) { return uint32_t(rng() % n); };
            std::memset(object, 0, sizeof(object));
            void *const *const faceTable = gFaceVt;
            std::memcpy(object + 0x1c, &faceTable, sizeof(faceTable));
            auto set = [&](uint32_t offset, uint32_t value) { *reinterpret_cast<uint32_t *>(object + offset) = value; };
            set(0x50, uint32_t(int32_t(draw(9)) - 3));
            set(0x54, draw(4));
            set(0x78, draw(4) ? P(&F(kWindow78)) : 0);
            // Slot 82 posts to the window through the service object D unchecked.
            const bool controller = function == fPickLotPoint || (draw(3) != 0 && (function != fDialog || gCase.d));
            set(0x8c, controller ? P(&F(kView)) : 0);
            object[0xa8] = uint8_t(draw(3) == 0);
            object[0xa9] = uint8_t(draw(5) != 0);
            object[0xaa] = 1;

            uint8_t before[Sys::kSize];
            std::memcpy(before, object, sizeof(before));
            uint8_t *const face = object + 0x1c;
            auto *const bar = reinterpret_cast<Sys *>(object);
            const uint32_t a = uint32_t(int32_t(draw(12)) - 4);
            uint32_t result = 0;
            uint32_t point[3] = {0x11111111, 0x22222222, 0x33333333};
            switch (function) {
            case fQuery: {
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                auto *const camera = reinterpret_cast<cITSCameraGenericController *>(&gCamera);
                const uint32_t iid = draw(2) ? 0xeaf75329u : draw(100);
                void **const r = ours ? Sys::QueryCameraInterface(&out, camera, iid)
                                      : ctx.Original<void **(__cdecl *)(void **, cITSCameraGenericController *, uint32_t)>(
                                            rva)(&out, camera, iid);
                result = r == &out;
                Ev(svcfx::NormOut(P(out)));
                break;
            }
            case fSetLevel:
                if (ours) bar->cTSMainToolbar::SetLevel(a);
                else ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(rva)(face, a);
                break;
            case fSetView: {
                const uint32_t view = draw(5);
                if (ours) bar->cTSMainToolbar::SetView(view);
                else ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(rva)(face, view);
                break;
            }
            case fOverride: {
                const uint32_t on = (draw(2) ? 0xab00u : 0u) | draw(2);
                if (ours) bar->SetLevelViewOverride((on & 0xff) != 0);
                else ctx.Original<void(__thiscall *)(void *, uint32_t)>(rva)(object, on);
                break;
            }
            case fGoToObject:
                if (ours) bar->cTSMainToolbar::GoToObject(a);
                else ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(rva)(face, a);
                break;
            case fFollowPerson: {
                const uint32_t person = gCase.person ? P(&gPerson) : 0;
                if (ours)
                    bar->cTSMainToolbar::FollowPerson(
                        reinterpret_cast<ifaces::cITSPerson *>(static_cast<uintptr_t>(person)));
                else ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(rva)(face, person);
                break;
            }
            case fPickLotPoint: {
                auto coordinate = [&](int32_t limit) {
                    return uint32_t(draw(4) == 0 ? int32_t(draw(400)) - 200 : int32_t(draw(uint32_t(limit) + 1)));
                };
                uint32_t x = coordinate(gCase.width), y = coordinate(gCase.height);
                if (gCase.farSpiral) x = y = 50000;
                const uint32_t out = draw(4) ? P(point) : 0;
                const uint32_t r = ours ? bar->cTSMainToolbar::PickLotPoint(
                                              static_cast<int32_t>(x), static_cast<int32_t>(y),
                                              reinterpret_cast<int32_t *>(static_cast<uintptr_t>(out)))
                                        : ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(rva)(
                                              face, x, y, out);
                result = r & 0xff;
                break;
            }
            case fDialog: {
                const auto *body = reinterpret_cast<const cIGZString *>(&M(mBody));
                const auto *title = reinterpret_cast<const cIGZString *>(&M(mTitle));
                const uint32_t flags = draw(100), id = draw(1000), anchor = draw(2) ? P(&M(mAnchor)) : 0;
                result = ours ? bar->cTSMainToolbar::ShowDialog(
                                    body, title, flags, id,
                                    reinterpret_cast<cIGZBuffer *>(static_cast<uintptr_t>(anchor)))
                              : ctx.Original<uint32_t(__thiscall *)(void *, const cIGZString *, const cIGZString *,
                                                                     uint32_t, uint32_t, uint32_t)>(rva)(face, body, title,
                                                                                                          flags, id, anchor);
                break;
            }
            }

            Blob &b = results[side];
            b.push_back(result);
            b.insert(b.end(), point, point + 3);
            // The whole object, both sides' fake pointers being the same addresses; the service base and face words and the
            // two borrowed pointers (+0x78, +0x8c) must also be what they were before the call.
            for (uint32_t off = 0; off < Sys::kSize; off += 4) b.push_back(*reinterpret_cast<uint32_t *>(object + off));
            if (std::memcmp(object, before, 0x20) != 0 || std::memcmp(object + 0x78, before + 0x78, 4) != 0 ||
                std::memcmp(object + 0x8c, before + 0x8c, 4) != 0) {
                ctx.Fail("%s seed %u: %s wrote the service base, the face, +0x78 or +0x8c", name, seed,
                         ours ? "ours" : "the original");
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::gEv.clear();
            svcfx::CaptureFakes(b, {});
            for (const Obj &o : gMore) b.push_back(uint32_t(o.refs));
            for (const Obj *o : {&gCamera.base, &gSims.base, &gModel.base}) b.push_back(uint32_t(o->refs));
            for (const VObj &o : gOption) b.push_back(uint32_t(o.base.refs));
            b.push_back(uint32_t(gWorldRefs));
            svcfx::gRanges.clear();
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, results[0], results[1], name, seed)) break;
    }
}

} // namespace toolbar2_test

using namespace toolbar2_test;

DIFF_TEST(MainToolbar_QueryCameraInterface, 0x61838f) { Run(ctx, fQuery, 0x61838f, "QueryCameraInterface", 200); }
DIFF_TEST(MainToolbar_SetLevel, 0x620c7e) { Run(ctx, fSetLevel, 0x620c7e, "SetLevel", 4000); }
DIFF_TEST(MainToolbar_SetView, 0x621ba2)
{
    shape::StandIn override_(0x6206fc, shape::MemberCode(&Sys::SetLevelViewOverride), &StandOverride);
    Run(ctx, fSetView, 0x621ba2, "SetView", 2000);
}
DIFF_TEST(MainToolbar_SetLevelViewOverride, 0x6206fc) { Run(ctx, fOverride, 0x6206fc, "SetLevelViewOverride", 3000); }
DIFF_TEST(MainToolbar_GoToObject, 0x61b1d5) { Run(ctx, fGoToObject, 0x61b1d5, "GoToObject", 3000); }
DIFF_TEST(MainToolbar_FollowPerson, 0x61b36c) { Run(ctx, fFollowPerson, 0x61b36c, "FollowPerson", 3000); }
DIFF_TEST(MainToolbar_PickLotPoint, 0x61fc26) { Run(ctx, fPickLotPoint, 0x61fc26, "PickLotPoint", 600); }
DIFF_TEST(MainToolbar_ShowDialog, 0x61fed5) { Run(ctx, fDialog, 0x61fed5, "ShowDialog", 2000); }
