// Differential tests of nTSSG::cCameraCameraManController (lane 261125b; src/sg/cCameraCameraManController.h), the camera
// man (a cheat's free camera over the lot or the neighbourhood), against the image: the object built in place by each
// side's constructor (0x35c7e0), its tables copied, then driven only through them (the image's on the original side, ours
// on ours), so every own slot of its faces is reached the way the game reaches it, the mode, the lot view, the scene, the
// active camera and the UI redrawn between calls (fixture: sg_camera_fx.h, cmfx over fpfx). Its private members (called
// directly by its bodies) are also called directly, each side's, by sg_camera_cameraman_ctrl_members; the hooks' adapters,
// which our tables never hold, run by sg_camera_cameraman_ctrl_adapters through the image's tables and thunks; the factory
// and the object's ends by sg_camera_cameraman_ctrl_lifetime.
//
// The class is reached in the game only through a cheat (the camera man); it is verified all the same.
//
// Narrowings: the first-person controller's (tests/sg_camera_first_person.cpp: the field-of-view index inside the list
// where a body aims by it, EnableMessages(true) only with the canvas service, CopyParams' lists of one length, the window
// manager registered, QueryInterface's out never null for the first-person interface); the hand-back messages only once a
// manager is set (DoMessage calls it unchecked: the game's camera manager sets itself before any message); EnableMessages
// (true) with a manager set only while it has an active controller, whose name is never null (both read unchecked: the
// manager always has one active when it switches to the camera man); TakePoseFrom called directly only with a manager
// (the same); the scene graph service always answered and the world DB's cell always set (AdjustPoint and the scene
// lookups use them unchecked; both exist while a lot or the neighbourhood is shown); the message allocation never fails
// (the harness's allocator). In src (the outputs the original does not determine): the tile key's fourth word and the
// height local (both 0 in ours; never read).
#include "sg_camera_fx.h"

namespace {

using namespace cmfx;
using camfx::Quarter;
using fpfx::FovCount;
using fpfx::FovIndexInList;
using fpfx::fpw;
using fpfx::Restorable;
using fpfx::Source;
using FPC = cTSCameraSmoothFirstPersonController;

const char *const kNames[] = {"", "cam", "CameraManController", "a much longer controller name, past the inline buffer"};

uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }
float CallFloat(void *self, unsigned slot)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, slot))(self, nullptr);
}
constexpr float kNaN = std::bit_cast<float>(0x7fc00000u);

uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }

// An event id: the base's connection event, the camera events, the canvas events, a random one.
uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return fpfx::kFpEvents[rng() % 3]->mId;
    case 4: return fpcamevents::kMouseEvent.mId;
    default: return rng() % 2 ? 0x777 : rng();
    }
}

// The event's data: the canvas events their bodies, else the camera's data words.
uint32_t EventData(std::mt19937 &rng, uint32_t id)
{
    if (id == fpcamevents::kMouseEvent.mId) {
        const int32_t cx = int32_t(Word(0x28c)), cy = int32_t(Word(0x290));
        const int32_t x = rng() % 3 ? cx + int32_t(rng() % 21) - 10 : int32_t(rng() % 800);
        const int32_t y = rng() % 3 ? cy + int32_t(rng() % 21) - 10 : int32_t(rng() % 600);
        fpw.mouse.reset();
        fpw.mouse.emplace(rng() % 4 ? 0xdu : rng() % 16, x, y, rng() % 4, rng() % 2 != 0, int32_t(rng() % 5) - 2,
                          Quarter(rng));
        return P(&*fpw.mouse);
    }
    if (id == fpcamevents::kCanvasEvent.mId) {
        fpw.canvasEvent.reset();
        fpw.canvasEvent.emplace(rng() % 4);
        return P(&*fpw.canvasEvent);
    }
    return P(camfx::gData);
}

void QueryOrCount(std::mt19937 &rng, void *self, unsigned slot)
{
    if (slot == 2 && Count() < 2) slot = 1;
    if (slot == 0) {
        static const uint32_t iids[] = {1,
                                        camfx::Controller::kIidBehavior,
                                        camfx::Controller::kIidBehaviorUncounted,
                                        cITSCameraGenericController::kIid,
                                        cIGZMessageTarget::kIid,
                                        cITSCameraSmoothFirstPersonController::kIid,
                                        0x4ca29a1c,
                                        0x8d3779e0,
                                        0,
                                        0x12345678};
        uint32_t out = 0xc0c0c0c0u;
        const uint32_t iid = rng() % 8 ? iids[rng() % 10] : rng();
        const bool nullOut = rng() % 6 == 0 && iid != cITSCameraSmoothFirstPersonController::kIid;
        const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
        drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
        return;
    }
    drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, nullptr));
}

// The behaviour interface's slots 3-14 (the own face's and the behaviour face's).
void CallBehavior(std::mt19937 &rng, void *self, unsigned slot)
{
    uint32_t a[4] = {};
    unsigned args = 0;
    char ret = 'v';
    switch (slot) {
    case 3: {
        const uint32_t id = Event(rng);
        a[0] = id, a[1] = rng(), a[2] = EventData(rng, id), a[3] = rng(), args = 4;
        break;
    }
    case 4: {
        const unsigned k = rng() % 4;
        a[0] = k == 0 ? 0xbb661105u : k == 1 ? 0xccb772e6u : Event(rng);
        fpw.query[0] = rng();
        for (unsigned i = 1; i < 5; ++i) fpw.query[i] = Float(Quarter(rng));
        a[1] = rng(), a[2] = P(fpw.query), args = 3, ret = 'b';
        break;
    }
    case 5: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), args = 3; break;
    case 6: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), args = 3, ret = 'b'; break;
    case 7:
    case 10: a[0] = rng(), a[1] = rng(), a[2] = rng(), args = 3; break;
    case 8:
    case 9: a[0] = Event(rng), a[1] = Listener(rng), a[2] = 0x500 + rng() % 4, args = 3; break;
    case 11:
    case 12: ret = 'd'; break;
    case 13: {
        nGZEvent::cAttributeIDRange range;
        const uint32_t r = vtfaces::CallSlot(self, 13, 1, std::array<uint32_t, 1>{P(&range)}.data());
        drawfx::Note("answer", uint32_t(r == P(&range)));
        camfx::NoteIdRange(range);
        return;
    }
    default: {
        uint32_t out[8];
        for (uint32_t &x : out) x = 0xc0c0c0c0u;
        const uint32_t r = vtfaces::CallSlot(self, 14, 2, std::array<uint32_t, 2>{P(out + 1), Event(rng)}.data());
        drawfx::Note("attribute", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5], out[6],
                                   out[7]});
        return;
    }
    }
    const uint32_t r = vtfaces::CallSlot(self, slot, args, a);
    if (ret == 'b') drawfx::Note("answer", uint32_t(uint8_t(r)));
    if (ret == 'd') drawfx::Note("answer", r);
}

// A saved state for LoadState (as the first-person controller's test draws it).
bool LoadScript(std::mt19937 &rng)
{
    s1m::s1mw.inputCount = s1m::s1mw.inputAt = 0;
    s1m::Input(rng() % 3);
    const uint32_t count = rng() % 10;
    s1m::Input(count);
    bool fine = true;
    for (uint32_t i = 0; i < (count < 7u ? count : 7u); ++i) {
        const uint32_t valid = rng() % 3;
        s1m::Input(valid);
        if (!valid) continue;
        for (unsigned k = 0; k < 7; ++k) s1m::Input(Float(Quarter(rng)));
        const uint32_t n = FovCount();
        const float fov = n && rng() % 4 ? float(rng() % n) + (rng() % 2 ? 0.5f : 0.0f) : float(int(rng() % 5) - 1);
        s1m::Input(Float(fov));
        if (i == 0 && !(fov > -1.0f && fov < float(n))) fine = false;
        s1m::Input(rng());
        s1m::Input(rng() % 2 ? rng() % 9 : rng());
    }
    if (count == 0 && !Restorable(0)) fine = false;
    return fine;
}

// A coordinate for AdjustPoint and the ground: the lot's bounds and the terrain's extent, each exactly or with the
// constraint width in or out, the origin, NaN, or drawn.
float Boundary(std::mt19937 &rng, bool yAxis)
{
    const float w = FloatAt(0x2ec);
    const float lo = yAxis ? cw.minY : cw.minX, hi = yAxis ? cw.maxY : cw.maxX;
    const float extent = cw.cellSize * float(double(yAxis ? cw.countY : cw.countX));
    switch (rng() % 12) {
    case 0: return lo;
    case 1: return hi;
    case 2: return lo + w;
    case 3: return hi - w;
    case 4: return extent;
    case 5: return extent - w;
    case 6: return w;
    case 7: return rng() % 2 ? 0.0f : -0.0f; // (a negative zero meets a zero bound: an empty terrain, no width)
    case 8: return rng() % 4 ? -0.25f : kNaN;
    case 9: return extent + 0.5f;
    default: return Quarter(rng) * 6.0f + 4.0f;
    }
}

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    void *const self = Face(face);
    uint32_t a[8] = {};
    char ret = 'v';
    unsigned args = 0;
    float *const v = fpw.args;
    drawfx::Note("call", {face, slot});
    if (face != kGeneric && slot <= 2) return QueryOrCount(rng, self, slot);
    switch (face) {
    case kOwn:
        if (slot <= 14) return CallBehavior(rng, self, slot);
        switch (slot) {
        case 15: return; // the deleting destructor (the end's)
        case 17: {
            static const uint32_t kEdges[] = {0, 5, 6, 7, 8, 0xffffffffu};
            const uint32_t index = rng() % 4 ? rng() % 7 : kEdges[rng() % 6];
            if (!Restorable(index)) return;
            a[0] = index, args = 1;
            break;
        }
        case 16: {
            static const uint32_t kEdges[] = {0, 5, 6, 7, 8, 0xffffffffu};
            a[0] = rng() % 4 ? rng() % 7 : kEdges[rng() % 6], args = 1;
            break;
        }
        case 18:
        case 19:
        case 20: a[0] = rng() % 4 ? rng() % 100 : rng() % 2000, args = 1; break;
        case 21: a[0] = rng() % 4 ? P(&fpw.viewer) : 0u, args = 1; break;
        case 22:
        case 30: a[0] = rng() % 2, args = 1; break;
        case 23: a[0] = rng() % 2, a[1] = rng() % 2, args = 2; break;
        case 25:
            for (unsigned i = 0; i < 4; ++i) v[i] = Quarter(rng);
            a[0] = P(v), args = 1;
            break;
        case 26: {
            uint32_t out[6];
            for (uint32_t &x : out) x = 0xc0c0c0c0u;
            const uint32_t r = vtfaces::CallSlot(self, 26, 1, std::array<uint32_t, 1>{P(out + 1)}.data());
            drawfx::Note("look out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5]});
            return;
        }
        case 27:
        case 28: a[0] = Float(Quarter(rng) * 2.0f), args = 1; break;
        case 31: a[0] = Float(float(int(rng() % 9) - 2) * 0.25f), args = 1; break;
        case 32: { // AdjustPoint: the bounds' edges
            v[0] = Boundary(rng, false);
            v[1] = Boundary(rng, true);
            v[2] = Quarter(rng) * 4.0f;
            const uint32_t r = vtfaces::CallSlot(self, 32, 1, std::array<uint32_t, 1>{P(v)}.data());
            (void)r;
            drawfx::Note("adjusted", {Float(v[0]), Float(v[1]), Float(v[2])});
            return;
        }
        case 33: ret = 'b'; break;
        default: break;
        }
        break;
    case kTarget:
        fpw.message[0] = rng() % 3 ? (rng() % 2 ? FPC::kMessageOn : FPC::kMessageOff) : rng();
        fpw.message[1] = rng();
        fpw.message[2] = rng();
        fpw.message[3] = rng() % 2 ? 0 : rng();
        a[0] = P(fpw.message), args = 1, ret = 'b';
        break;
    case kMessage: { // DoMessage(void *): the picks, the stops, the hand-backs (with a manager set), the first-person
                     // controller's, another
        static const uint32_t kIds[] = {0x4ca2994f, 0x8ca29985, 0x4ca29940, 0x8ca29986, 0x2ca299bd, 0xaca299bb,
                                        0x2ca299be, 0xaca299bc, 0xccc365b5, 0xccc365c9, 0xccc365bf, 0xecc365d1,
                                        0x8d37738a, 0x8d377398, 0xaca2982a, 0xcca29895};
        uint32_t id;
        switch (rng() % 8) {
        case 0:
        case 1: id = Cam::kMessagePick[rng() % 4]; break;
        case 2: id = Cam::kMessageStopTracking[rng() % 6]; break;
        case 3: id = kIds[12 + rng() % 2]; break;
        case 4:
            if (Word(0x30) == 0) return;
            id = rng() % 2 ? Cam::kMessageHandBack : Cam::kMessageHandBack2;
            break;
        case 5: id = rng(); break;
        default: id = kIds[rng() % 16]; break;
        }
        static const uint32_t kBookmarkEdges[] = {0xffffffffu, 0, 4, 5, 6, 7};
        const uint32_t data1 = rng() % 3 ? (rng() % 2 ? rng() % 8 : kBookmarkEdges[rng() % 6]) : rng();
        if ((id == 0x8d37738a || id == 0x8d377398) && FovCount() != 0 && rng() % 2) {
            const uint32_t n = FovCount();
            const uint32_t edges[] = {0, 1, n - 2, n - 1};
            const uint32_t index = edges[rng() % 4];
            if (index < n) Word(0x278) = index;
        }
        if (id == 0xcca29895 && !Restorable(data1 + 1)) return;
        if (id == 0x8d377398 && int32_t(Word(0x278)) >= 1 && Word(0x278) > FovCount()) return;
        std::memset(fpw.message2, 0, sizeof fpw.message2);
        fpw.message2[0] = P(GameAddress<void>(0xda4064));
        fpw.message2[1] = 1;
        fpw.message2[3] = id;
        fpw.message2[4] = data1;
        a[0] = P(fpw.message2), args = 1, ret = 'b';
        break;
    }
    case kBehavior: return CallBehavior(rng, self, slot);
    case kGeneric:
        switch (slot) {
        case 0:
            s1m::s1mw.common.Returns(4, rng() % 3 ? static_cast<const void *>(&s1fx::s1w.held[1]) : nullptr);
            ret = 'b';
            break;
        case 1: ret = 'b'; break;
        case 2: {
            const unsigned k = rng() % 3;
            a[0] = k == 2 ? 0 : P(&camfx::w.managers[k]), args = 1;
            break;
        }
        case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
        case 4: a[0] = Source(), args = 1; break;
        case 5: {
            const uint32_t on = rng() % 2;
            if (on && (!fpw.canvasPresent || !FovIndexInList() || (Word(0x30) != 0 && !cw.hasActive))) return;
            a[0] = rng() % 3 ? on : (rng() & ~0xffu) | on, a[1] = s1c::Viewer(rng), args = 2;
            break;
        }
        case 6: a[0] = rng() % 2 ? rng() : P(camfx::gData), args = 1; break;
        case 8: a[0] = rng() % 2 ? s1m::Node() : 0, args = 1; break;
        case 9: {
            static const uint32_t kTicks[] = {0, 1, 16, 49, 50, 51, 0x7fffffff, 0x80000000u, 0xffffffffu};
            a[0] = rng() % 3 ? rng() % 100 : kTicks[rng() % 9];
            a[1] = rng() % 4 ? P(&fpw.viewer) : 0u, args = 2;
            break;
        }
        case 10: a[0] = s1m::OStream(), args = 1, ret = 'b'; break;
        case 11:
            if (!LoadScript(rng)) return;
            a[0] = s1m::IStream(), args = 1, ret = 'b';
            break;
        case 12: {
            const uint32_t r = vtfaces::CallSlot(self, 12, 0, a);
            sgfx::NoteText("get name", reinterpret_cast<const char *>(uintptr_t(r)));
            return;
        }
        case 13: a[0] = P(&camfx::w.bindings), args = 1; break;
        case 14:
        case 15: {
            uint32_t out[6];
            for (uint32_t &x : out) x = 0xc0c0c0c0u;
            const uint32_t r = vtfaces::CallSlot(self, slot, 1, std::array<uint32_t, 1>{P(out + 1)}.data());
            drawfx::Note("pose out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5]});
            return;
        }
        case 16: {
            static const char *const kCmNames[] = {"mincameraheight", "ticklimit", "MaxCameraHeight", "constraintwidth"};
            a[0] = rng() % 2 ? P(camfx::kParamNames[rng() % 6]) : P(kCmNames[rng() % 4]), args = 1, ret = 'b';
            break;
        }
        case 17: {
            uint32_t value = 0xc0c0c0c0u;
            const bool nullValue = rng() % 4 == 0;
            const uint32_t r = vtfaces::CallSlot(
                self, 17, 2, std::array<uint32_t, 2>{P(camfx::kParamNames[rng() % 6]), nullValue ? 0u : P(&value)}.data());
            drawfx::Note("param answer", {uint32_t(uint8_t(r)), value});
            return;
        }
        case 18: drawfx::Note("float", Float(CallFloat(self, 18))); return;
        default: break; // 7 Reset
        }
        break;
    default: return;
    }
    const uint32_t r = vtfaces::CallSlot(self, slot, args, a);
    if (ret == 'b') drawfx::Note("answer", uint32_t(uint8_t(r)));
}

void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

void PlantSmoothers(std::mt19937 &rng)
{
    if (rng() % 2)
        for (unsigned i = 0; i < 3; ++i) FloatAt(0x19c + 0x18 + 4 * i) = Quarter(rng) * 4.0f + 0.5f;
    if (rng() % 2) FloatAt(0x228 + 0x10) = 1.0f + Quarter(rng) * 0.25f;
    if (rng() % 2) {
        const float q[4] = {0.0f, 0.0f, rng() % 2 ? 0.6f : -0.6f, 0.8f};
        for (unsigned i = 0; i < 4; ++i) FloatAt(0x8 + 0x38 + 4 * i) = q[i];
    }
    for (unsigned off : {0x2acu, 0x2b4u, 0x2b8u})
        if (rng() % 2) FloatAt(off) = rng() % 3 ? 0.0f : 0.25f + Quarter(rng) * 0.5f;
}

// The camera man's own state planted: the tracking and its centre, the keys' input, the active flags, the corner
// samples, the heights (now and then a band of width 0 or inverted), the probe counter at its wraps.
void PlantCameraMan(std::mt19937 &rng)
{
    if (rng() % 3 == 0) gFp[0x2e0] = uint8_t(rng() % 2);
    if (rng() % 3 == 0)
        for (unsigned i = 0; i < 3; ++i) FloatAt(0x2d4 + 4 * i) = Quarter(rng) * 4.0f;
    if (rng() % 3 == 0)
        for (unsigned i = 0; i < 3; ++i) FloatAt(0x29c + 4 * i) = float(int(rng() % 3) - 1);
    if (rng() % 3 == 0) gFp[0x268] = uint8_t(rng() % 2), gFp[0x269] = uint8_t(rng() % 2);
    if (rng() % 4 == 0) {
        static constexpr float kSamples[] = {-200.0f, 0.0f, 3.5f, 400.0f, -1000.0f};
        for (unsigned i = 0; i < 8; ++i)
            FloatAt(0x2f4 + 4 * i) = rng() % 16 ? kSamples[rng() % 5] : std::bit_cast<float>(0x7fc00000u);
    }
    if (rng() % 5 == 0) {
        static constexpr float kHeights[][2] = {{1.0f, 100.0f}, {5.0f, 5.0f}, {10.0f, 2.0f}, {-3.0f, 0.5f}};
        const auto &h = kHeights[rng() % 4];
        FloatAt(0x2cc) = h[0], FloatAt(0x2d0) = h[1];
    }
    if (rng() % 4 == 0) {
        static constexpr uint32_t kCounters[] = {0, 1, 2, 3, 0xffffffffu, 0x7fffffffu};
        Word(0x2f0) = kCounters[rng() % 6];
    }
}

constexpr unsigned kProgramFaces[] = {kOwn, kTarget, kBehavior, kGeneric, kMessage};

// The test's reference, every slot of the five program faces once, then a random program of 10-39 calls (the class's own
// bodies more often), the player's moves drawn between calls: the object's state (and in the program the world's counts)
// after each.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantSmoothers(rng);
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
            Shuffle(rng);
        }
    PlantSmoothers(rng);
    if (rng() % 4) {
        CallOne(rng, kGeneric, 4);
        NoteObject();
    }
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned face = kProgramFaces[rng() % 5];
        if (rng() % 2 == 0) {
            static const uint8_t picks[][2] = {{kGeneric, 9}, {kGeneric, 9}, {kGeneric, 9}, {kGeneric, 5},
                                               {kGeneric, 7}, {kMessage, 3}, {kMessage, 3}, {kOwn, 32},
                                               {kOwn, 16},    {kOwn, 17},    {kGeneric, 2}, {kGeneric, 4}};
            const auto &p = picks[rng() % 12];
            CallOne(rng, p[0], p[1]);
        } else {
            CallOne(rng, face, rng() % kFaceSlots[face]);
        }
        if (rng() % 4 == 0) PlantCameraMan(rng);
        NoteObject();
        NoteWorld();
        Shuffle(rng);
    }
}

using A = cCameraCameraManControllerAdapters;
using F = cTSCameraSmoothFirstPersonControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define CM_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables, thunks and calls reach, each with our adapter: this class's
// (src/hook/tables/cCameraCameraManController.cpp), the first-person controller's and the generic controller's.
// Not the constructor (built with the image's), the factory (the lifetime test's) or the registry 0xb4f2a0 (stood in).
const HookedEntry kHooked[] = {
    // nTSSG::cCameraCameraManController
    CM_HOOKED(0x35c9c0, A::Delete), CM_HOOKED(0x35dad0, A::SaveBookmark), CM_HOOKED(0x35da70, A::RestoreBookmark),
    CM_HOOKED(0x35cae0, A::AdjustPoint), CM_HOOKED(0x35cf80, A::GroundHeightAt),
    CM_HOOKED(0x35d260, A::GroundHeightAround), CM_HOOKED(0x35d790, A::PickUnderEye),
    CM_HOOKED(0x35df00, A::TakePoseFrom), CM_HOOKED(0x35e330, A::Drive), CM_HOOKED(0x35cde0, A::DoMessage2),
    CM_HOOKED(0x35d710, A::Init), CM_HOOKED(0x35ddb0, A::CopyParams), CM_HOOKED(0x35db60, A::EnableMessages),
    CM_HOOKED(0x35d9e0, A::Reset), CM_HOOKED(0x35e140, A::Update),
    // cTSCameraGenericController
    CM_HOOKED(0xb4d480, G::Delete), CM_HOOKED(0xb4dad0, G::SetOrientation), CM_HOOKED(0xb4d570, G::AddMessageId),
    CM_HOOKED(0xb4d880, G::QueryInterface), CM_HOOKED(0xb4d5a0, G::GetEventAttribute), CM_HOOKED(0xb49f70, G::Release),
    CM_HOOKED(0xb480c0, G::OnEvent), CM_HOOKED(0xb4ab50, G::NotifyListeners), CM_HOOKED(0xb47ec0, G::AskListeners),
    CM_HOOKED(0xb46dd0, G::Connect), CM_HOOKED(0xb46f60, G::Disconnect), CM_HOOKED(0xb49a40, G::GetEventCount),
    CM_HOOKED(0xb46720, G::GetEventIds), CM_HOOKED(0xb46e10, G::GetEventManager), CM_HOOKED(0xb4db50, G::Shutdown),
    CM_HOOKED(0xb4da80, G::SetManager), CM_HOOKED(0xb4dac0, G::SetName), CM_HOOKED(0xb4d9d0, G::CopyParams),
    CM_HOOKED(0xb4d950, G::EnableMessages), CM_HOOKED(0xb4d910, G::Reset), CM_HOOKED(0xb4dbb0, G::Update),
    CM_HOOKED(0xb4d6b0, G::RegisterBindings), CM_HOOKED(0xb4db90, G::GetPosition), CM_HOOKED(0xb4d850, G::GetOrientation),
    CM_HOOKED(0xb4d7e0, G::HasParam), CM_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothFirstPersonController
    CM_HOOKED(0xb4e3d0, F::Delete), CM_HOOKED(0xb4f260, F::QueryInterface), CM_HOOKED(0xb4eca0, F::OnEvent),
    CM_HOOKED(0xb4ee40, F::OnQuery), CM_HOOKED(0xb4e440, F::GetEventIds), CM_HOOKED(0xb4f740, F::SaveBookmark),
    CM_HOOKED(0xb4f630, F::RestoreBookmark), CM_HOOKED(0xb504a0, F::StepTranslation),
    CM_HOOKED(0xb50930, F::StepOrientation), CM_HOOKED(0xb503e0, F::StepSmoothers), CM_HOOKED(0xb509c0, F::ApplyToViewer),
    CM_HOOKED(0xb50190, F::SetMouseLook), CM_HOOKED(0xb50220, F::SetMouseCapture),
    CM_HOOKED(0xb50880, F::UpdateMouseCapture), CM_HOOKED(0xb501a0, F::SetLookOrientation),
    CM_HOOKED(0xb4f1b0, F::GetLookOrientation), CM_HOOKED(0xb50130, F::SetHeading), CM_HOOKED(0xb50250, F::SetPitch),
    CM_HOOKED(0xb507f0, F::ApplyHeadingPitch), CM_HOOKED(0xb4fb40, F::SetPlaced),
    CM_HOOKED(0xb502b0, F::SetVelocitySensitivity), CM_HOOKED(0xb4e8a0, F::DoMessage), CM_HOOKED(0xb4e910, F::DoMessage2),
    CM_HOOKED(0xb4ef80, F::Init), CM_HOOKED(0xb502e0, F::Shutdown), CM_HOOKED(0xb4fb60, F::CopyParams),
    CM_HOOKED(0xb4f970, F::EnableMessages), CM_HOOKED(0xb4f410, F::Reset), CM_HOOKED(0xb50350, F::Update),
    CM_HOOKED(0xb4f7a0, F::SaveState), CM_HOOKED(0xb4f0c0, F::LoadState),
};

void NoteDeletes(shape::DeleteRecorder &deletes, const void *object)
{
    uint32_t own = 0;
    for (int i = 0; i < deletes.Count(); ++i)
        if (deletes.At(i).block == object) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
    drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
    deletes.Release();
}

// ---- the private members, called directly ----
using GroundAtFn = bool(__fastcall *)(Cam *, void *, const nGZCompGeom::Vec3 *, float *);
using GroundAroundFn = float(__fastcall *)(Cam *, void *, float, float, float *);
using PickFn = bool(__fastcall *)(Cam *, void *, nGZCompGeom::Vec3 *);
using VoidFn = void(__fastcall *)(Cam *, void *);
using DriveFn = void(__fastcall *)(Cam *, void *, uint32_t);

// One direct call of a private member (each side's), its arguments drawn (a point on the bounds' edges, a cache of
// corner samples, the height's start), its outputs noted.
void CallMember(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    Cam *const self = reinterpret_cast<Cam *>(gFp);
    float *const v = fpw.args;
    switch (rng() % 6) {
    case 0:
    case 1: {
        drawfx::Note("member", 0);
        v[0] = Boundary(rng, false), v[1] = Boundary(rng, true), v[2] = Quarter(rng);
        static constexpr float kStarts[] = {1000.0f, 0.0f, -300.0f, 7.25f};
        v[3] = rng() % 8 ? kStarts[rng() % 4] : kNaN; // the height's start (the lot view's minimum keeps it)
        const GroundAtFn fn = original ? ctx.Original<GroundAtFn>(0x35cf80) : &A::GroundHeightAt;
        const bool r = fn(self, nullptr, reinterpret_cast<const nGZCompGeom::Vec3 *>(v), v + 3);
        drawfx::Note("ground at", {uint32_t(r), Float(v[3])});
        return;
    }
    case 2: {
        drawfx::Note("member", 1);
        static constexpr float kSamples[] = {-200.0f, 0.0f, 3.5f, 400.0f, -1000.0f, 10000.0f};
        for (unsigned i = 0; i < 4; ++i) v[4 + i] = rng() % 12 ? kSamples[rng() % 6] : kNaN;
        static constexpr uint32_t kCounters[] = {0, 1, 2, 3, 0xffffffffu, 0x7fffffffu};
        if (rng() % 2) Word(0x2f0) = kCounters[rng() % 6];
        const float x = Boundary(rng, false), y = Boundary(rng, true);
        const GroundAroundFn fn = original ? ctx.Original<GroundAroundFn>(0x35d260) : &A::GroundHeightAround;
        const float r = fn(self, nullptr, x, y, v + 4);
        drawfx::Note("ground around", {Float(r), Float(v[4]), Float(v[5]), Float(v[6]), Float(v[7]), Word(0x2f0)});
        return;
    }
    case 3: {
        drawfx::Note("member", 2);
        for (unsigned i = 0; i < 3; ++i) v[i] = 1234.5f;
        const PickFn fn = original ? ctx.Original<PickFn>(0x35d790) : &A::PickUnderEye;
        const bool r = fn(self, nullptr, reinterpret_cast<nGZCompGeom::Vec3 *>(v));
        drawfx::Note("pick", {uint32_t(r), Float(v[0]), Float(v[1]), Float(v[2])});
        return;
    }
    case 4: {
        if (Word(0x30) == 0) return; // (the manager unchecked)
        drawfx::Note("member", 3);
        const VoidFn fn = original ? ctx.Original<VoidFn>(0x35df00) : &A::TakePoseFrom;
        fn(self, nullptr);
        return;
    }
    default: {
        drawfx::Note("member", 4);
        const DriveFn fn = original ? ctx.Original<DriveFn>(0x35e330) : &A::Drive;
        fn(self, nullptr, rng() % 100);
        return;
    }
    }
}

} // namespace

// Every own slot of the five program faces once (the image's tables on the original side, ours on ours), then a random
// program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_cameraman_ctrl_slots, 0x35c7e0)
{
    cmfx::Scope scope;
    sgfx::CheckSides(ctx, "camera man controller", 200, &cmfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The private members (each side's, called directly, as the bodies call them): the ground under a point and around it,
// the pick, the pose taken from the active camera and the tracking's step, mixed with the generic calls that set their
// inputs (the manager, the parameters, Reset, Update) and the camera man's planted state.
DIFF_TEST(sg_camera_cameraman_ctrl_members, 0x35d260)
{
    cmfx::Scope scope;
    sgfx::CheckSides(ctx, "camera man controller members", 200, &cmfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
        if (rng() % 4) CallOne(rng, kGeneric, 2);
        if (rng() % 2) CallOne(rng, kGeneric, 4);
        PlantSmoothers(rng);
        NoteObject();
        const unsigned steps = 8 + rng() % 24;
        for (unsigned k = 0; k < steps; ++k) {
            switch (rng() % 8) {
            case 0: {
                static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 4}, {kGeneric, 7}, {kGeneric, 9}};
                const auto &p = picks[rng() % 4];
                CallOne(rng, p[0], p[1]);
                break;
            }
            case 1: PlantCameraMan(rng); break;
            case 2: PlantSmoothers(rng); break;
            default: CallMember(ctx, original, rng); break;
            }
            NoteObject();
            NoteWorld();
            Shuffle(rng);
        }
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (the
// image's tables and thunks); on our side each hooked body entry is patched to its adapter (the private members too,
// called directly by the bodies). Then the program, and the end: in place or the deleting destructor with flag 1.
DIFF_TEST(sg_camera_cameraman_ctrl_adapters, 0x35cf80)
{
    cmfx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gFp; });
    sgfx::CheckSides(ctx, "camera man controller adapters", 150, &cmfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, true);
        std::vector<std::unique_ptr<shape::CodePatch>> hooks;
        if (!original)
            for (const HookedEntry &h : kHooked) hooks.push_back(std::make_unique<shape::CodePatch>(h.rva, h.adapter));
        InstallTables();
        NoteObject();
        Program(rng);
        if (rng() % 2) {
            Finish();
            return;
        }
        camfx::w.manager.Drop();
        NoteObject();
        deletes.Begin();
        const uint32_t r = vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data());
        deletes.End();
        drawfx::Note("delete answer is the object", uint32_t(r == P(gFp)));
        NoteDeletes(deletes, gFp);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0x35c9c0 with flag 1 (frees the 0x35c bytes), the
// last Release through the behaviour or the message target face, or a factory-made object (Create 0x35cf10, answered as
// the object's own face) deleted through its template face.
DIFF_TEST(sg_camera_cameraman_ctrl_lifetime, 0x35cf10)
{
    cmfx::Scope scope;
    shape::DeleteRecorder deletes;
    deletes.Keep([](void *block) { return block == gFp; });
    sgfx::CheckSides(ctx, "camera man controller lifetime", 200, &cmfx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const object = reinterpret_cast<uint8_t *>(
                original ? ctx.Original<CreateFn>(0x35cf10)() : static_cast<void *>(Cam::Create()));
            drawfx::Note("created", uint32_t(object != nullptr));
            const auto word = [object](unsigned off) { return *reinterpret_cast<uint32_t *>(object + off); };
            for (unsigned off : kTableOffsets) drawfx::Note("created table", {off, drawfx::Norm(VtWord(word(off)))});
            // Not 0x2cc (the minimum height): the constructor leaves it as the allocation had it (Reset sets it; the
            // slots test's 0xa5-filled construction shows both sides leave it untouched).
            drawfx::Note("created words", {word(0x2c8), word(0x2f0), word(0x2f4), word(0x2f8), word(0x2fc),
                                           word(0x300), word(0x304), word(0x308), word(0x30c), word(0x310)});
            drawfx::Note("created name", {word(0x328), word(0x32c), uint32_t(object[0x318])});
            drawfx::Note("created flags", {uint32_t(object[0x1c4]), uint32_t(object[0x224])});
            deletes.Begin();
            const uint32_t r =
                vtfaces::CallSlot(object + Cam::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
            deletes.End();
            drawfx::Note("delete answer is the object", uint32_t(r == P(object)));
            NoteDeletes(deletes, object);
            NoteWorld();
            return;
        }
        Construct(ctx, original);
        InstallTables();
        const unsigned setup = rng() % 8;
        for (unsigned k = 0; k < setup; ++k) {
            static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 3}, {kOwn, 1},     {kGeneric, 9},
                                               {kGeneric, 0}, {kGeneric, 5}, {kGeneric, 7}, {kMessage, 3}};
            const auto &p = picks[rng() % 8];
            CallOne(rng, p[0], p[1]);
            Shuffle(rng);
        }
        NoteObject();
        deletes.Begin();
        if (path == 0) {
            const uint32_t r = original ? vtfaces::CallSlot(Face(kOwn), 15, 1, std::array<uint32_t, 1>{1}.data())
                                        : P(A::Delete(reinterpret_cast<Cam *>(gFp), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gFp)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kTarget;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gFp);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
