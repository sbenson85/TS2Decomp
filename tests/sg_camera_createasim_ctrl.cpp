// Differential tests of nTSSG::cCameraCreateASimController (lane 261125b; src/sg/cCameraCreateASimController.h),
// Create-a-Sim's camera, against the image: the object built in place by each side's constructor (0x35e670), its tables
// copied, then driven only through them (the image's on the original side, ours on ours), so every own slot of its faces
// is reached the way the game reaches it, the camera active before it (none, another kind, itself, a second Create-a-Sim
// camera built by the same side), the window service and the window's shape redrawn between calls (fixture:
// sg_camera_fx.h, casfx over cmfx and fpfx). Its private blend members (called directly by its bodies) are also called
// directly, each side's, by sg_camera_createasim_ctrl_members; the hooks' adapters, which our tables never hold, run by
// sg_camera_createasim_ctrl_adapters through the image's tables and thunks; the factory and the object's ends by
// sg_camera_createasim_ctrl_lifetime.
//
// Narrowings: the first-person controller's (tests/sg_camera_first_person.cpp: EnableMessages(true) only with the canvas
// service, CopyParams' lists of one length, the window manager registered, QueryInterface's out never null for the
// first-person interface); EnableMessages only with the field-of-view index inside the list and a manager set (both read
// unchecked, whether enabling or not: the game's camera manager sets itself and the list is loaded before it enables a
// camera); the message allocation never fails (the harness's allocator); GetPosition's result (here and as the viewer's
// SetTranslation receives it) compares NaN as one NaN, whatever its sign and payload (decision 2026-11-21: the original
// scales the forward axis as forward * inverse, MSVC commutes ours to inverse * forward, so with two NaNs the other
// survives; its callers only do arithmetic on it or store it, so none can tell); the lifetime test leaves out the padding
// after the zoom smoother's started flag (the original stores the byte only; nothing reads the padding), and holds a
// reference through its setup calls (the game's manager holds its cameras; at a count of 0 EnableMessages' reference to
// the active camera, this one, would end it mid-setup). In src (an output the original does not
// determine): CopyParams' heading and elevation locals start at 0 in ours (the original's are unset; read only when
// GetParam fails, which it never does for a parameter HasParam found).
#include "sg_camera_fx.h"

namespace {

using namespace casfx;
using camfx::Quarter;
using fpfx::FovCount;
using fpfx::FovIndexInList;
using fpfx::fpw;
using fpfx::Restorable;
using fpfx::Source;
using FPC = cTSCameraSmoothFirstPersonController;

const char *const kNames[] = {"", "cam", "CreateASimController", "a much longer controller name, past the inline buffer"};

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
                                        Cas::kIid,
                                        Cas::kIid,
                                        0,
                                        0x12345678};
        uint32_t out = 0xc0c0c0c0u;
        const uint32_t iid = rng() % 8 ? iids[rng() % 10] : rng();
        const bool nullOut = rng() % 6 == 0 && iid != cITSCameraSmoothFirstPersonController::kIid && iid != Cas::kIid;
        const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
        drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
        if (iid == Cas::kIid && uint8_t(r)) vtfaces::CallSlot(Face(kBehavior), 2, 0, nullptr); // (its reference back)
        return;
    }
    drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, nullptr));
}

// OnQuery's data (fpw.query): the wheel's position at +8 (its wraps), the Sim's position at +4 (y about the 8 above
// the floor, z about exactly 1, NaN among them), its orientation at +4 (unit, or zero), or another query's words.
void DrawQuery(std::mt19937 &rng, uint32_t type)
{
    fpw.query[0] = rng();
    for (unsigned i = 1; i < 6; ++i) fpw.query[i] = Float(Quarter(rng));
    if (type == Cas::kQueryWheelStart || type == Cas::kQueryWheelMove) {
        static constexpr uint32_t kWheels[] = {0, 1, 0xffffffffu, 0x7fffffffu, 0x80000000u, 120, 0xffffff88u};
        fpw.query[2] = rng() % 2 ? kWheels[rng() % 7] : uint32_t(int32_t(rng() % 9) - 4);
    } else if (type == Cas::kQueryPosition) {
        static constexpr float kYs[] = {8.0f, 8.25f, 7.5f, kNaN, 12.0f};
        static constexpr float kZs[] = {1.0f, 0.5f, kNaN, 1.25f};
        fpw.query[1] = Float(Quarter(rng) * 4.0f);
        if (rng() % 4) fpw.query[2] = Float(kYs[rng() % 5]);
        if (rng() % 4) fpw.query[3] = Float(kZs[rng() % 4]);
    } else if (type == Cas::kQueryOrientation) {
        const float *q = fpcfx::kUnitQuaternions[rng() % std::size(fpcfx::kUnitQuaternions)];
        const bool zero = rng() % 12 == 0;
        for (unsigned i = 0; i < 4; ++i) fpw.query[1 + i] = Float(zero ? 0.0f : q[i]);
    }
}

uint32_t QueryType(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return Cas::kQueryWheelStart;
    case 1:
    case 2: return Cas::kQueryWheelMove;
    case 3:
    case 4: return Cas::kQueryPosition;
    case 5: return Cas::kQueryOrientation;
    default: return Event(rng);
    }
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
        const uint32_t type = QueryType(rng);
        DrawQuery(rng, type);
        a[0] = type, a[1] = rng(), a[2] = P(fpw.query), args = 3, ret = 'b';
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
        case 32: { // AdjustPoint (the first-person controller's: nothing)
            for (unsigned i = 0; i < 3; ++i) v[i] = Quarter(rng) * 4.0f;
            vtfaces::CallSlot(self, 32, 1, std::array<uint32_t, 1>{P(v)}.data());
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
    case kMessage: { // DoMessage(void *): the keyboard's zoom, the first-person controller's, another
        static const uint32_t kIds[] = {Cas::kMessageZoomInStep, Cas::kMessageZoomOutStep, Cas::kMessageZoomIn,
                                        Cas::kMessageZoomOut,    Cas::kMessageZoomStop,    Cas::kMessageZoomStop2,
                                        0x8d37738a,              0x8d377398,               0xaca2982a,
                                        0xcca29895,              0xed40965b,               0xcca298c5};
        const uint32_t id = rng() % 8 ? kIds[rng() % 12] : rng();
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
        // (The next field of view with the index still the fill (negative; Reset, which Init runs, sets it to 0) and a
        // list given by CopyParams without Init: both sides read before the list. The game runs Init first.)
        if (id == 0x8d37738a && int32_t(Word(0x278)) < 0 && FovCount() != 0) return;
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
            if ((on && !fpw.canvasPresent) || !FovIndexInList() || Word(0x30) == 0) return;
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
            // GetPosition's NaNs folded as the viewer's SetTranslation folds them (casfx::FoldTranslationNaNs): which
            // of two NaNs survives is not required (the narrowing in the header).
            if (slot == 14)
                for (uint32_t &x : out)
                    if ((x & 0x7f800000u) == 0x7f800000u && (x & 0x007fffffu) != 0) x = 0x7fc00000u;
            drawfx::Note("pose out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5]});
            return;
        }
        case 16: {
            static const char *const kCasNames[] = {"minzoom", "interpolatespeedto", "MaxZoom", "zoomheading"};
            a[0] = rng() % 2 ? P(camfx::kParamNames[rng() % 6]) : P(kCasNames[rng() % 4]), args = 1, ret = 'b';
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
    DestroyOther();
    drawfx::Note("cas refs at the end", {uint32_t(aw.service.refs), uint32_t(aw.window.refs)});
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

// The second camera (the same side's constructor), its blend state planted; then and now the camera active before
// this one is it.
void BuildOther(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    ConstructOther(ctx, original);
    PlantBlend(gOther, rng);
    if (rng() % 2) SetActive(kSecond);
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
                                               {kGeneric, 7}, {kMessage, 3}, {kMessage, 3}, {kOwn, 4},
                                               {kOwn, 4},     {kBehavior, 4}, {kGeneric, 14}, {kGeneric, 18}};
            const auto &p = picks[rng() % 12];
            CallOne(rng, p[0], p[1]);
        } else {
            CallOne(rng, face, rng() % kFaceSlots[face]);
        }
        if (rng() % 4 == 0) PlantBlend(gFp, rng);
        NoteObject();
        NoteWorld();
        Shuffle(rng);
    }
}

using A = cCameraCreateASimControllerAdapters;
using F = cTSCameraSmoothFirstPersonControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define CAS_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables, thunks and calls reach, each with our adapter: this class's
// (src/hook/tables/cCameraCreateASimController.cpp), the first-person controller's and the generic controller's.
// Not the constructor (built with the image's) or the factory (the lifetime test's).
const HookedEntry kHooked[] = {
    // nTSSG::cCameraCreateASimController
    CAS_HOOKED(0x35e900, A::Delete), CAS_HOOKED(0x35f580, A::QueryInterface), CAS_HOOKED(0x35ec70, A::OnQuery),
    CAS_HOOKED(0x360240, A::StepTranslation), CAS_HOOKED(0x360270, A::StepOrientation),
    CAS_HOOKED(0x35f1e0, A::BlendFov), CAS_HOOKED(0x35f410, A::BlendZoom), CAS_HOOKED(0x35f470, A::BlendElevation),
    CAS_HOOKED(0x35f4c0, A::BlendHeading), CAS_HOOKED(0x35f350, A::BlendPosition),
    CAS_HOOKED(0x35f230, A::BlendOrientation), CAS_HOOKED(0x35e9b0, A::DoMessage2), CAS_HOOKED(0x35f170, A::Init),
    CAS_HOOKED(0x35fa60, A::CopyParams), CAS_HOOKED(0x35f750, A::EnableMessages), CAS_HOOKED(0x35f610, A::Reset),
    CAS_HOOKED(0x35ff70, A::Update), CAS_HOOKED(0x35eb00, A::RegisterBindings), CAS_HOOKED(0x35fd10, A::GetPosition),
    CAS_HOOKED(0x35f550, A::GetOrientation),
    // cTSCameraGenericController
    CAS_HOOKED(0xb4d480, G::Delete), CAS_HOOKED(0xb4dad0, G::SetOrientation), CAS_HOOKED(0xb4d570, G::AddMessageId),
    CAS_HOOKED(0xb4d880, G::QueryInterface), CAS_HOOKED(0xb4d5a0, G::GetEventAttribute),
    CAS_HOOKED(0xb49f70, G::Release), CAS_HOOKED(0xb480c0, G::OnEvent), CAS_HOOKED(0xb4ab50, G::NotifyListeners),
    CAS_HOOKED(0xb47ec0, G::AskListeners), CAS_HOOKED(0xb46dd0, G::Connect), CAS_HOOKED(0xb46f60, G::Disconnect),
    CAS_HOOKED(0xb49a40, G::GetEventCount), CAS_HOOKED(0xb46720, G::GetEventIds),
    CAS_HOOKED(0xb46e10, G::GetEventManager), CAS_HOOKED(0xb4db50, G::Shutdown), CAS_HOOKED(0xb4da80, G::SetManager),
    CAS_HOOKED(0xb4dac0, G::SetName), CAS_HOOKED(0xb4d9d0, G::CopyParams), CAS_HOOKED(0xb4d950, G::EnableMessages),
    CAS_HOOKED(0xb4d910, G::Reset), CAS_HOOKED(0xb4dbb0, G::Update), CAS_HOOKED(0xb4d6b0, G::RegisterBindings),
    CAS_HOOKED(0xb4db90, G::GetPosition), CAS_HOOKED(0xb4d850, G::GetOrientation), CAS_HOOKED(0xb4d7e0, G::HasParam),
    CAS_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothFirstPersonController
    CAS_HOOKED(0xb4e3d0, F::Delete), CAS_HOOKED(0xb4f260, F::QueryInterface), CAS_HOOKED(0xb4eca0, F::OnEvent),
    CAS_HOOKED(0xb4ee40, F::OnQuery), CAS_HOOKED(0xb4e440, F::GetEventIds), CAS_HOOKED(0xb4f740, F::SaveBookmark),
    CAS_HOOKED(0xb4f630, F::RestoreBookmark), CAS_HOOKED(0xb504a0, F::StepTranslation),
    CAS_HOOKED(0xb50930, F::StepOrientation), CAS_HOOKED(0xb503e0, F::StepSmoothers),
    CAS_HOOKED(0xb509c0, F::ApplyToViewer), CAS_HOOKED(0xb50190, F::SetMouseLook),
    CAS_HOOKED(0xb50220, F::SetMouseCapture), CAS_HOOKED(0xb50880, F::UpdateMouseCapture),
    CAS_HOOKED(0xb501a0, F::SetLookOrientation), CAS_HOOKED(0xb4f1b0, F::GetLookOrientation),
    CAS_HOOKED(0xb50130, F::SetHeading), CAS_HOOKED(0xb50250, F::SetPitch), CAS_HOOKED(0xb507f0, F::ApplyHeadingPitch),
    CAS_HOOKED(0xb4fb40, F::SetPlaced), CAS_HOOKED(0xb502b0, F::SetVelocitySensitivity),
    CAS_HOOKED(0xb4e8a0, F::DoMessage), CAS_HOOKED(0xb4e910, F::DoMessage2), CAS_HOOKED(0xb4ef80, F::Init),
    CAS_HOOKED(0xb502e0, F::Shutdown), CAS_HOOKED(0xb4fb60, F::CopyParams), CAS_HOOKED(0xb4f970, F::EnableMessages),
    CAS_HOOKED(0xb4f410, F::Reset), CAS_HOOKED(0xb50350, F::Update), CAS_HOOKED(0xb4f7a0, F::SaveState),
    CAS_HOOKED(0xb4f0c0, F::LoadState),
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
using BlendFloatFn = float(__fastcall *)(Cas *, void *);
using BlendPositionFn = nGZCompGeom::Vec3 *(__fastcall *)(Cas *, void *, nGZCompGeom::Vec3 *);
using BlendOrientationFn = math::Quaternion *(__fastcall *)(Cas *, void *, math::Quaternion *);

// One direct call of a blend member (each side's) on this camera or the second, its result noted.
void CallMember(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    Cas *const self = reinterpret_cast<Cas *>(rng() % 4 || !gOtherBuilt ? gFp : gOther);
    const unsigned which = rng() % 6;
    drawfx::Note("member", which);
    if (which < 4) {
        static constexpr uint32_t kRvas[] = {0x35f1e0, 0x35f410, 0x35f470, 0x35f4c0};
        static constexpr BlendFloatFn kOurs[] = {&A::BlendFov, &A::BlendZoom, &A::BlendElevation, &A::BlendHeading};
        const BlendFloatFn fn = original ? ctx.Original<BlendFloatFn>(kRvas[which]) : kOurs[which];
        drawfx::Note("blended", Float(fn(self, nullptr)));
        return;
    }
    uint32_t out[6];
    for (uint32_t &x : out) x = 0xc0c0c0c0u;
    uint32_t r;
    if (which == 4) {
        const BlendPositionFn fn = original ? ctx.Original<BlendPositionFn>(0x35f350) : &A::BlendPosition;
        r = P(fn(self, nullptr, reinterpret_cast<nGZCompGeom::Vec3 *>(out + 1)));
    } else {
        // Sometimes the ends nearly a right angle apart, the dot just below 0, -0 or just above (the turn's boundary;
        // the planted unit quaternions have no such pair).
        if (rng() % 3 == 0) {
            static constexpr float kW[] = {-1e-6f, -0.0f, 1e-6f};
            float *const q = reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(self) + 0x310);
            const float from[8] = {1.0f, 0.0f, 0.0f, kW[rng() % 3], 0.0f, 0.0f, 0.0f, 1.0f};
            for (unsigned i = 0; i < 8; ++i) q[i] = from[i];
        }
        const BlendOrientationFn fn = original ? ctx.Original<BlendOrientationFn>(0x35f230) : &A::BlendOrientation;
        r = P(fn(self, nullptr, reinterpret_cast<math::Quaternion *>(out + 1)));
    }
    drawfx::Note("blended out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5]});
}

} // namespace

// Every own slot of the five program faces once (the image's tables on the original side, ours on ours), then a random
// program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_createasim_ctrl_slots, 0x35e670)
{
    cmfx::Scope scope;
    sgfx::CheckSides(ctx, "create-a-sim controller", 200, &casfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        NoteObject();
        BuildOther(ctx, original, rng);
        Program(rng);
        Finish();
    });
}

// The private blend members (each side's, called directly, as the bodies call them) on planted blend states, mixed with
// the calls that set their inputs (the manager, the parameters, Reset, Update, EnableMessages, the queries, the
// keyboard's zoom).
DIFF_TEST(sg_camera_createasim_ctrl_members, 0x35f230)
{
    cmfx::Scope scope;
    sgfx::CheckSides(ctx, "create-a-sim controller members", 200, &casfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        BuildOther(ctx, original, rng);
        vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
        if (rng() % 4) CallOne(rng, kGeneric, 2);
        if (rng() % 2) CallOne(rng, kGeneric, 4);
        PlantBlend(gFp, rng);
        NoteObject();
        const unsigned steps = 8 + rng() % 24;
        for (unsigned k = 0; k < steps; ++k) {
            switch (rng() % 9) {
            case 0: {
                static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 4}, {kGeneric, 7}, {kGeneric, 9},
                                                   {kGeneric, 5}, {kOwn, 4},     {kMessage, 3}, {kGeneric, 14}};
                const auto &p = picks[rng() % 8];
                CallOne(rng, p[0], p[1]);
                break;
            }
            case 1:
                PlantBlend(gFp, rng);
                if (rng() % 3 == 0) {
                    // A keyboard zoom step asking for exactly +0 (a +0 target, a keyboard speed of 0) against a -0
                    // minimum: ZoomTo's maxss keeps the +0, the boundary its operand order decides.
                    float *const z = reinterpret_cast<float *>(gFp);
                    z[0x2cc / 4] = -0.0f, z[0x2d0 / 4] = 10.0f, z[0x364 / 4] = 0.0f, z[0x2d8 / 4] = 0.0f;
                    std::memset(fpw.message2, 0, sizeof fpw.message2);
                    fpw.message2[0] = P(GameAddress<void>(0xda4064));
                    fpw.message2[1] = 1;
                    fpw.message2[3] = rng() % 2 ? Cas::kMessageZoomInStep : Cas::kMessageZoomOutStep;
                    const uint32_t r =
                        vtfaces::CallSlot(Face(kMessage), 3, 1, std::array<uint32_t, 1>{P(fpw.message2)}.data());
                    drawfx::Note("answer", uint32_t(uint8_t(r)));
                }
                break;
            case 2:
                if (gOtherBuilt) PlantBlend(gOther, rng);
                break;
            default: CallMember(ctx, original, rng); break;
            }
            NoteObject();
            NoteWorld();
            Shuffle(rng);
        }
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the objects are built by the image's constructor (the
// image's tables and thunks); on our side each hooked body entry is patched to its adapter (the private members too,
// called directly by the bodies). Then the program, and the end: in place or the deleting destructor with flag 1.
DIFF_TEST(sg_camera_createasim_ctrl_adapters, 0x35fd10)
{
    cmfx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gFp || block == gOther; });
    sgfx::CheckSides(ctx, "create-a-sim controller adapters", 150, &casfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, true);
        std::vector<std::unique_ptr<shape::CodePatch>> hooks;
        if (!original)
            for (const HookedEntry &h : kHooked) hooks.push_back(std::make_unique<shape::CodePatch>(h.rva, h.adapter));
        InstallTables();
        NoteObject();
        BuildOther(ctx, true, rng);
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
        DestroyOther();
    });
}

// The object's end through the game's paths: the deleting destructor 0x35e900 with flag 1 (frees the 0x394 bytes), the
// last Release through the behaviour or the message target face, or a factory-made object (Create 0x35ebc0, answered as
// the object's own face) deleted through its template face.
DIFF_TEST(sg_camera_createasim_ctrl_lifetime, 0x35ebc0)
{
    cmfx::Scope scope;
    shape::DeleteRecorder deletes;
    deletes.Keep([](void *block) { return block == gFp; });
    sgfx::CheckSides(ctx, "create-a-sim controller lifetime", 200, &casfx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const object = reinterpret_cast<uint8_t *>(
                original ? ctx.Original<CreateFn>(0x35ebc0)() : static_cast<void *>(Cas::Create()));
            drawfx::Note("created", uint32_t(object != nullptr));
            const auto word = [object](unsigned off) { return *reinterpret_cast<uint32_t *>(object + off); };
            for (unsigned off : kTableOffsets) drawfx::Note("created table", {off, drawfx::Norm(VtWord(word(off)))});
            // Not 0x2cc-0x2e0 (the zoom limits, rate, keyboard speed, wheel, sensitivity) or the flags' padding: the
            // constructor leaves them as the allocation had it (Reset sets them; the slots test's 0xa5-filled
            // construction shows both sides leave them untouched). Nor 0x350, the zoom smoother's first word (no member
            // of the original's writes it; the same 0xa5-filled construction shows both sides leave it). Nor the padding
            // after the smoother's started flag (0x369-0x36b): the original stores the flag's byte only, leaving the
            // padding as the allocation had it, where our constructor stores the whole word; no member reads it.
            drawfx::Note("created flags", {uint32_t(object[0x2c8]), uint32_t(object[0x2c9])});
            for (unsigned off = 0x2e4; off < 0x36c; off += 32) {
                uint32_t w[8];
                for (unsigned i = 0; i < 8; ++i) {
                    const unsigned at = off + 4 * i;
                    w[i] = at < 0x36c && at != 0x350 ? word(at) : 0u;
                    if (at == 0x368) w[i] &= 0xffu;
                }
                drawfx::Note("created words", {off, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]});
            }
            drawfx::Note("created counts", {word(0x390), word(0x04)});
            deletes.Begin();
            const uint32_t r =
                vtfaces::CallSlot(object + Cas::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
            deletes.End();
            drawfx::Note("delete answer is the object", uint32_t(r == P(object)));
            NoteDeletes(deletes, object);
            NoteWorld();
            return;
        }
        Construct(ctx, original);
        InstallTables();
        // Held through the setup calls, as the game's camera manager holds its cameras: EnableMessages takes and drops a
        // reference to the active camera, which may be this one, and at a count of 0 that would end it mid-setup (a state
        // the game never reaches). Paths 1 and 2 drop this reference as their last Release.
        vtfaces::CallSlot(Face(kOwn), 1, 0, nullptr);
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
                                        : P(A::Delete(reinterpret_cast<Cas *>(gFp), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gFp)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kTarget;
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gFp);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
