#pragma once
// The fakes nTSSG::cCameraEffectsSupport's tests plug into the game (lane 261123g; tests/sg_camera_effects_support.cpp).
// svcfx fakes (tests/ts_services_fixture.h), each standing in for the real producer or consumer named next to it. The
// answers a fake gives come from gDraw, which the driver redraws before every operation from its own generator (never
// from inside a fake), so both sides see the same answers in the same order.
//
//   F(0)  the framework (cell 0x10c9378, RZFramework; cRZCOMDllDirector's framework, cGZFramework::GetSystemService
//         slot 5): answers each service id below with its fake, counted, when gDraw says the service is there
//   F(1)  the view service (0xfb6372ee / 0x5b637209, cGZView's behaviour face): Connect / Disconnect (8 / 9)
//   F(2)  the render service (0x85522803 / 0xa55227bb, the graphic system's behaviour face): Connect / Disconnect
//   F(3)  the settings (0x0ac1887e / 0x6bb22f38, cGZPropertyManager string face): GetPropertySet (3) gives F(4),
//         AddNotification (4: target, message, key, 0), RemoveAllNotifications (6)
//   F(4)  the settings' property set (cGZPropertySetString): SetProperty (3), GetPropertyValue (9, writes the
//         cAnyBoolean's byte at +4 when the set has the key), HasProperty (10); keys logged by their text
//   F(5)  cTSCommonSystem (0x8af76dc8 / 0x4af76d8c): GetCameraControllerManager (3) F(9) or null, GetEffectsManager (4) F(6)
//   F(6)  cTSEffectsManager (also cell 0x10faf84, 0xb39000's): HasEffect (12), CreateVisualEffect (14: "nhoodcam" makes
//         F(7), any other name F(8)), UpdateMs (20)
//   F(7)  the drift camera's cTSVisualEffect; F(8) the flythrough's: slots 3, 4, 5 (running), 7 (suspended), 9 / 10 (the
//         placement, logged by content), 11 (parameters)
//   F(9)  the camera controller manager (cTSCameraControllerManager): slot 37 the current camera (gCamera or null)
//   F(10) the camera's first virtual base (gCamera's vbtable reaches it): QueryInterface 0xeaf75329 answers gPositioned
//         (counted here), whose slot 21 gives the camera's position; also an object a lot's resource can be (QueryInterface of the level)
//   F(11) a mouse or key event body (cMouseEvent / cKeyEvent): CloneInto (6) writes the event's kind at the copy's +4
//   F(12) the game state controller (cell 0x10cc2a8, GetGameStateController): its view kind (5), the neighbourhood (6) and the
//         lot's (9) name holders, both F(13)
//   F(13) the name holder (cTSNeighborhood / the lot's info): slots 4 and 19 give gName (a cRZString)
//   F(14) the app singleton (cell 0x10cc288, cTSGlobals): slot 3 F(15) (or null), 6 F(16), 11 F(17)
//   F(15) the singleton's slot 3 object (the camera's view options): 16 (an option, a bool), 21 (the view option)
//   F(16) the neighbourhood terrain: tiles (52, 53), the tile size (50, a float)
//   F(17) the world heights (cTSWorld): the height at (x, y) (11), the water level (16), floats
//   F(18) the camera options (cell 0x10cc28c, GetCachedSingletonB): 16 (option, 0, 0), 26-29
//   F(19) the message server (cell 0x10f519c, and the framework's 0x04fa845b / 0x652294c7 for the id walks):
//         MessageSend (3) and MessagePost (4) logged by content, AddNotification (5), RemoveNotification (6)
//   F(20) the connection manager (cell 0x10d9c7c, nGZEvent::cConnectionManager): 3-6
//   F(21) the message DoMessage gets (cRZMessage2Standard; its lot view face 0x65297976 is itself): 4, 13, 14, 15, 32
//   F(22) the lot object the lot view message names (cTSLotInfo's effect face 0x4c7af090 is itself): 17 (resource), 19
//   F(23) the lot's level (0x9b25d761): slot 36 (the level, a short)
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>

namespace camfx {

using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

// The services the framework knows (F(0) slot 5), by bit in gDraw.services.
enum Service : unsigned { kView, kRender, kSettings, kCommon, kMessages, kServiceCount };
struct ServiceId {
    uint32_t id, iid;
    unsigned fake;
};
inline constexpr ServiceId kServices[kServiceCount] = {
    {0xfb6372ee, 0x5b637209, 1}, {0x85522803, 0xa55227bb, 2}, {0x0ac1887e, 0x6bb22f38, 3},
    {0x8af76dc8, 0x4af76d8c, 5}, {0x04fa845b, 0x652294c7, 19},
};

// The interfaces the code asks of fakes (QueryInterface, slot 0): which fake answers which iid with which, and whether
// it does this time (gDraw.qi).
struct QIAnswer {
    unsigned fake;
    uint32_t iid;
    unsigned answer;
};
inline constexpr QIAnswer kQI[] = {
    {21, 0x65297976, 21}, // the message's lot view face
    {22, 0x4c7af090, 22}, // the lot's effect face
    {22, 0x9b25d761, 23}, // the lot's level
    {10, 0x9b25d761, 23}, // a resource's level
    {10, 0xeaf75329, 99}, // the camera's positioned interface (kPositioned)
};
constexpr unsigned kQICount = sizeof(kQI) / sizeof(kQI[0]);

// The answers, redrawn before every operation.
struct Draw {
    uint32_t services = ~0u;   // bit per Service
    uint32_t qi = ~0u;         // bit per kQI entry
    uint32_t settingPresent = 1, settingValue = 1, hasSetting = 1;
    uint32_t hasEffect = 1, created = 1, running = 0;
    uint32_t mouseKind = 0xd;
    float tileSize = 10.f, height = 0.f, water = 0.f;
    float cameraAt[3] = {};
};
inline Draw gDraw;

// A camera with a virtual base: its vbtable (at +4) puts the first virtual base at F(10).
struct VirtualBaseCamera {
    const void *vtable;
    const int32_t *vbtable;
};
inline int32_t gCameraVbtable[2];
inline VirtualBaseCamera gCamera;
inline float gCameraAt[3];
// The camera's positioned interface (0xeaf75329, what the camera's virtual base answers): slot 21 at +0 gives the camera's
// position, and its own virtual base (at +4, F(10) again) is what releases it, as StartDriftCam's release goes.
inline int32_t gPositionedVbtable[2];
inline VirtualBaseCamera gPositioned;
inline const void *gPositionedTable[22];
constexpr unsigned kPositioned = 99; // a kQI answer: gPositioned, counted on F(10)
// The neighbourhood's (or lot's) name: a game cRZString built per side (NameBuild) and destroyed after it (NameFree).
alignas(4) inline uint8_t gNameMemory[sizeof(cRZString)];
inline cRZString *Name() { return reinterpret_cast<cRZString *>(gNameMemory); }
inline void NameBuild(const char *text) { Name()->Construct(text); }
inline void NameFree() { Name()->Destruct(); }
alignas(4) inline uint8_t gSettingValue[8]; // a cAnyBoolean the message's GetVoid2 gives (the byte at +4)

inline uint32_t Hash(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
    return h;
}
// A GZServiceString key (an MSVC basic_string: the buffer or its pointer at +0, the size at +0x10, the capacity at +0x14),
// logged as its size and its text's hash.
inline void LogKey(uint32_t key)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(key));
    const char *text = w[5] >= 16 ? reinterpret_cast<const char *>(uintptr_t(w[0])) : reinterpret_cast<const char *>(w);
    Ev(w[4]);
    Ev(Hash(text, w[4]));
}
inline void LogText(uint32_t text)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(text));
    const size_t n = std::strlen(s);
    Ev(uint32_t(n));
    Ev(Hash(s, n));
}
// An EffectsTransform the code built (fx::EffectsTransform: the flags byte, the version at +2 (the byte at +1 is left as
// the stack had it), the rotation, the scale and the translation).
inline void LogTransform(uint32_t at)
{
    const auto *b = reinterpret_cast<const uint8_t *>(uintptr_t(at));
    Ev(b[0]);
    uint16_t version;
    std::memcpy(&version, b + 2, 2);
    Ev(version);
    for (int i = 0; i < 13; ++i) {
        uint32_t w;
        std::memcpy(&w, b + 4 + 4 * i, 4);
        Ev(w);
    }
}
inline uint32_t FloatBits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// ---- customs (the logged call is already in the log; they add what 'x' arguments stand for and answer) -------------
inline uint32_t GetService(Obj *, uint32_t *a)
{
    for (unsigned s = 0; s < kServiceCount; ++s) {
        if (a[0] != kServices[s].id || a[1] != kServices[s].iid) continue;
        if (!(gDraw.services >> s & 1)) return 0;
        Obj &o = F(kServices[s].fake);
        ++o.refs;
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &o;
        return 1;
    }
    return 0;
}
inline uint32_t QueryInterface(Obj *self, uint32_t *a)
{
    for (unsigned i = 0; i < kQICount; ++i) {
        if (kQI[i].fake + 200 != self->id || kQI[i].iid != a[0] || !(gDraw.qi >> i & 1)) continue;
        Obj &o = F(kQI[i].answer == kPositioned ? 10 : kQI[i].answer);
        ++o.refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = kQI[i].answer == kPositioned ? static_cast<void *>(&gPositioned) : &o;
        return 1;
    }
    return 0;
}
inline uint32_t AddNotificationKey(Obj *, uint32_t *a) { return LogKey(a[2]), 1; }
inline uint32_t SetPropertyKey(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    const auto *value = reinterpret_cast<const uint32_t *>(uintptr_t(a[1]));
    Ev(value[0]);        // its vtable (the image's cAnyBoolean table on both sides)
    Ev(value[1] & 0xff); // the bool
    return 1;
}
inline uint32_t GetPropertyKey(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (!gDraw.settingPresent) return 0;
    reinterpret_cast<uint8_t *>(uintptr_t(a[1]))[4] = uint8_t(gDraw.settingValue);
    return 1;
}
inline uint32_t HasPropertyKey(Obj *, uint32_t *a) { return LogKey(a[0]), gDraw.hasSetting; }
inline uint32_t HasEffectName(Obj *, uint32_t *a) { return LogText(a[0]), gDraw.hasEffect; }
inline uint32_t CreateEffectNamed(Obj *, uint32_t *a)
{
    LogText(a[0]);
    if (!gDraw.created) return 0;
    Obj &o = std::strcmp(reinterpret_cast<const char *>(uintptr_t(a[0])), "nhoodcam") == 0 ? F(7) : F(8);
    ++o.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &o;
    return 1;
}
inline uint32_t Running(Obj *, uint32_t *) { return gDraw.running; }
inline uint32_t LowByte0(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
inline uint32_t LowByte1(Obj *, uint32_t *a) { return Ev(a[1] & 0xff), 0; }
inline uint32_t Placement(Obj *, uint32_t *a) { return LogTransform(a[0]), 0; }
// gPositioned's slot 21 (the position, by a scratch out pointer the caller passes; the answer is the camera's own): logged
// as a call on F(10), the object it stands for.
inline const float *__fastcall CameraPosition(VirtualBaseCamera *, void *, float *out)
{
    Ev(svcfx::evCall), Ev(F(10).id), Ev(21), Ev(0);
    std::memcpy(gCameraAt, gDraw.cameraAt, sizeof(gCameraAt));
    // Real callee 0xb46f30 (cTSCameraSmoothSims1Controller::GetTargetPoint) writes the sret out-buffer and returns it.
    if (out) std::memcpy(out, gDraw.cameraAt, sizeof(gCameraAt));
    return gCameraAt;
}
inline uint32_t CloneBody(Obj *, uint32_t *a)
{
    reinterpret_cast<uint32_t *>(uintptr_t(a[0]))[1] = gDraw.mouseKind;
    return a[0];
}

// Float answers (the generic slots return in eax; these in st0).
inline float __fastcall TileSize(Obj *self, void *)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(50), Ev(0);
    return gDraw.tileSize;
}
inline float __fastcall HeightAt(Obj *self, void *, uint32_t x, uint32_t y)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(11), Ev(2), Ev(x), Ev(y);
    return gDraw.height;
}
inline float __fastcall WaterLevel(Obj *self, void *)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(16), Ev(0);
    return gDraw.water;
}
// MessagePost(message, urgent): logged by the message's content.
inline uint32_t __fastcall PostShim(Obj *self, void *, uint32_t message, uint32_t urgent)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(4), Ev(2);
    svcfx::LogMessage(message);
    Ev(urgent & 0xff);
    return 1;
}

// Sets every fake's slots (after svcfx::ResetAll). The per-operation answers are gDraw's and the slots' ret words the
// driver sets (SetAnswers).
inline void BuildFakes()
{
    F(0).Set(5, "ddp", 0, &GetService);
    for (unsigned i : {1u, 2u}) F(i).Set(8, "dpd"), F(i).Set(9, "dpd");
    F(3).Set(3, "", &F(4));
    F(3).Set(4, "pdx-", 0, &AddNotificationKey);
    F(3).Set(6, "p");
    F(4).Set(3, "xx", 0, &SetPropertyKey);
    F(4).Set(9, "xx", 0, &GetPropertyKey);
    F(4).Set(10, "x", 0, &HasPropertyKey);
    F(5).Set(3, "");
    F(5).Set(4, "", &F(6));
    F(6).Set(12, "x", 0, &HasEffectName);
    F(6).Set(14, "xp", 0, &CreateEffectNamed);
    F(6).Set(20, "dd");
    for (unsigned i : {7u, 8u}) {
        F(i).Set(3, "d");
        F(i).Set(4, "d");
        F(i).Set(5, "", 0, &Running);
        F(i).Set(7, "x", 0, &LowByte0);
        F(i).Set(9, "x", 0, &Placement);
        F(i).Set(10, "x", 0, &Placement);
        F(i).Set(11, "dd");
    }
    F(9).Set(37, "");
    F(10).Set(0, "dp", 0, &QueryInterface);
    F(11).Set(6, "p", 0, &CloneBody);
    F(12).Set(5, "");
    F(12).Set(6, "", &F(13));
    F(12).Set(9, "", &F(13));
    F(13).Set(4, "", Name());
    F(13).Set(19, "", Name());
    F(14).Set(3, "");
    F(14).Set(6, "", &F(16));
    F(14).Set(11, "", &F(17));
    F(15).Set(16, "dx", 0, &LowByte1);
    F(15).Set(21, "");
    F(16).Set(52, "");
    F(16).Set(53, "");
    F(16).Set(50, 0);
    F(16).table[50] = reinterpret_cast<void *>(&TileSize);
    F(17).Set(11, 2);
    F(17).table[11] = reinterpret_cast<void *>(&HeightAt);
    F(17).Set(16, 0);
    F(17).table[16] = reinterpret_cast<void *>(&WaterLevel);
    F(18).Set(16, "ddd");
    F(18).Set(26, "");
    F(18).Set(27, "d");
    F(18).Set(28, "");
    F(18).Set(29, "d");
    svcfx::UseAsMessageServer(F(19), 1);
    F(19).Set(4, 2, 1);
    F(19).table[4] = reinterpret_cast<void *>(&PostShim);
    F(19).Set(5, "pd", 1);
    F(19).Set(6, "pd", 1);
    F(20).Set(3, "pdpd");
    F(20).Set(4, "pdpd");
    F(20).Set(5, "p");
    F(20).Set(6, "p");
    F(21).Set(0, "dp", 0, &QueryInterface);
    F(21).Set(4, "");
    F(21).Set(13, "");
    F(21).Set(14, "");
    F(21).Set(15, "");
    F(21).Set(32, "", &F(22));
    F(22).Set(0, "dp", 0, &QueryInterface);
    F(22).Set(17, "d");
    F(22).Set(19, "p");
    F(23).Set(36, "");

    gCameraVbtable[0] = 0;
    gCameraVbtable[1] = int32_t(P(&F(10)) - (P(&gCamera) + 4));
    gCamera.vtable = nullptr;
    gCamera.vbtable = gCameraVbtable;
    gPositionedVbtable[0] = 0;
    gPositionedVbtable[1] = int32_t(P(&F(10)) - (P(&gPositioned) + 4));
    gPositionedTable[21] = reinterpret_cast<const void *>(&CameraPosition);
    gPositioned.vtable = gPositionedTable;
    gPositioned.vbtable = gPositionedVbtable;
    svcfx::DeclareMessage(0x2d2fa4e5, "d---"); // the flythrough done: stopped (1) or none ran (0)
    svcfx::DeclareMessage(0x4d35d7e9, "----"); // a flythrough is looked for
}

// The cells the fakes are reached through, for the scope.
inline void PlugCells(svcfx::Globals &g)
{
    g.Set(0x10c9378, &F(0));
    g.Set(0x10cc288, &F(14));
    g.Set(0x10cc2a8, &F(12));
    g.Set(0x10f519c, &F(19));
    g.Set(0x10d9c7c, &F(20));
    g.Set(0x10faf84, &F(6));
    g.Set(0x10cc28c, &F(18));
}

} // namespace camfx
