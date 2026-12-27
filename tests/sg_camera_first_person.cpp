// Differential tests of cTSCameraSmoothFirstPersonController (lane 261124i; src/sg/cTSCameraSmoothFirstPersonController.h),
// the first-person camera, against the image: the object built in place by each side's constructor (0xb4df80), its
// tables copied, then driven only through them (the image's on the original side, ours on ours), so every own slot of
// its faces is reached the way the game reaches it (fixture: sg_camera_fx.h, fpfx). The hooks' adapters, which our
// tables never hold, are run by sg_camera_first_person_adapters through the image's tables and thunks.
//
// Narrowings (the game's state never reaches these; each body reads past a list unchecked there): the field-of-view
// index is inside the list whenever a body aims the field of view by it (EnableMessages(true), RestoreBookmark of a
// valid bookmark, kPreviousFov, LoadState's restore of bookmark 0); EnableMessages(true) only with the canvas service
// present (the client rectangle is asked of it unchecked); CopyParams' far list as long as its near list; the window
// manager always registered (UpdateMouseCapture reads it unchecked); QueryInterface's out never null for the first-person
// interface (written unchecked).
#include "sg_camera_fx.h"

namespace {

using namespace fpfx;
using camfx::Quarter;

const char *const kNames[] = {"", "cam", "FirstPersonCameraController", "a much longer controller name, past the inline buffer"};

uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }
float CallFloat(void *self, unsigned slot)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, slot))(self, nullptr);
}

uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }

// An event id: the base's connection event, the camera events, the canvas events, a random one.
uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return kFpEvents[rng() % 3]->mId;
    case 4: return fpcamevents::kMouseEvent.mId;
    default: return rng() % 2 ? 0x777 : rng();
    }
}

// The event's data: the canvas events their bodies (a mouse move near the canvas centre, a canvas code), else the
// camera's data words.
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
        // A null out only for the generic's interfaces (0xb4f260 writes its own interface's out unchecked).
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
    case 4: { // OnQuery: a point, an orientation (either sign), or another query (the generic's)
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
    default: { // 14 GetEventAttribute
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

// A saved state for LoadState: the version, a count (past seven sometimes), each bookmark's valid byte and values (the
// field-of-view index one of the list's). False when the restore of bookmark 0 would aim outside the list.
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

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted. Release (on any face) only while the
// object keeps a count past the test's own reference.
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
        case 17: { // RestoreBookmark (a valid bookmark aims the field of view by its index)
            const uint32_t index = rng() % 4 ? rng() % 7 : rng() % 9;
            if (!Restorable(index)) return;
            a[0] = index, args = 1;
            break;
        }
        case 16: a[0] = rng() % 4 ? rng() % 7 : rng() % 9, args = 1; break;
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
        case 32:
            for (unsigned i = 0; i < 3; ++i) v[i] = Quarter(rng) * 4.0f;
            a[0] = P(v), args = 1;
            break;
        case 33: ret = 'b'; break;
        default: break; // 24 UpdateMouseCapture, 29 ApplyHeadingPitch
        }
        break;
    case kTarget: // DoMessage(cGZMessage *): block / unblock, another id; the fourth word 0 or not
        fpw.message[0] = rng() % 3 ? (rng() % 2 ? FP::kMessageOn : FP::kMessageOff) : rng();
        fpw.message[1] = rng();
        fpw.message[2] = rng();
        fpw.message[3] = rng() % 2 ? 0 : rng();
        a[0] = P(fpw.message), args = 1, ret = 'b';
        break;
    case kMessage: { // DoMessage(void *): a cRZMessage2Standard with the game's table, a handled id or another
        static const uint32_t kIds[] = {0x4ca2994f, 0x8ca29985, 0x4ca29940, 0x8ca29986, 0x2ca299bd, 0xaca299bb,
                                        0x2ca299be, 0xaca299bc, 0xccc365b5, 0xccc365c9, 0xccc365bf, 0xecc365d1,
                                        0x8d37738a, 0x8d377398, 0xaca2982a, 0xcca29895};
        const uint32_t id = rng() % 4 == 0 ? kIds[12 + rng() % 2] : rng() % 5 ? kIds[rng() % 16] : rng();
        // the bookmark messages' bounds (the first word + 1: -1 wraps to 0, 5 and 6 the last valid, 7 past)
        static const uint32_t kBookmarkEdges[] = {0xffffffffu, 0, 4, 5, 6, 7};
        const uint32_t data1 = rng() % 3 ? (rng() % 2 ? rng() % 8 : kBookmarkEdges[rng() % 6]) : rng();
        // next / previous field of view: the index planted at the list's edges (0, 1, one before the last, the last)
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
        case 0: // Init: the common system's effects manager a fake, or none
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
        case 4: a[0] = Source(), args = 1; break; // CopyParams: the drawn parameter block
        case 5: { // EnableMessages: on (with the canvas, the index inside the list) or off; the context unread
            const uint32_t on = rng() % 2;
            if (on && (!fpw.canvasPresent || !FovIndexInList())) return;
            a[0] = rng() % 3 ? on : (rng() & ~0xffu) | on, a[1] = s1c::Viewer(rng), args = 2;
            break;
        }
        case 6: a[0] = rng() % 2 ? rng() : P(camfx::gData), args = 1; break;
        case 8: a[0] = rng() % 2 ? s1m::Node() : 0, args = 1; break;
        case 9: a[0] = rng() % 4 ? rng() % 100 : rng() % 2000, a[1] = rng() % 4 ? P(&fpw.viewer) : 0u, args = 2; break;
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
        case 16: a[0] = P(camfx::kParamNames[rng() % 6]), args = 1, ret = 'b'; break;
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

// The smoothers mid-move: the float smoother's and the point's targets planted apart from their current values.
void PlantSmoothers(std::mt19937 &rng)
{
    if (rng() % 2)
        for (unsigned i = 0; i < 3; ++i) FloatAt(0x19c + 0x18 + 4 * i) = Quarter(rng) * 4.0f + 0.5f;
    if (rng() % 2) FloatAt(0x228 + 0x10) = 1.0f + Quarter(rng) * 0.25f;
    // the generic's reported orientation (the generic at +0x008, its orientation +0x38) apart from the rotation's
    if (rng() % 2) {
        const float q[4] = {0.0f, 0.0f, rng() % 2 ? 0.6f : -0.6f, 0.8f};
        for (unsigned i = 0; i < 4; ++i) FloatAt(0x8 + 0x38 + 4 * i) = q[i];
    }
    // the heading and pitch limits (+0x2ac, +0x2b4, +0x2b8), any of them sometimes none (0)
    for (unsigned off : {0x2acu, 0x2b4u, 0x2b8u})
        if (rng() % 2) FloatAt(off) = rng() % 3 ? 0.0f : 0.25f + Quarter(rng) * 0.5f;
}

constexpr unsigned kProgramFaces[] = {kOwn, kTarget, kBehavior, kGeneric, kMessage};

// The test's reference, a set-up (EnableMessages / SaveBookmark sometimes first), every slot of the five program faces
// once, then a random program of 10-39 calls: the object's state (and in the program the world's counts) after each.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantSmoothers(rng);
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    PlantSmoothers(rng);
    // the slot pass's Reset leaves one field of view: CopyParams again (its lists 1-4 long) for the program
    if (rng() % 4) {
        CallOne(rng, kGeneric, 4);
        NoteObject();
    }
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned face = kProgramFaces[rng() % 5];
        // the own face's bookmarks and mouse look and the generic face's motion more often
        if (rng() % 3 == 0) {
            static const uint8_t picks[][2] = {{kOwn, 16}, {kOwn, 17}, {kOwn, 22}, {kOwn, 23}, {kOwn, 27},
                                               {kOwn, 28}, {kOwn, 3},  {kGeneric, 9}, {kGeneric, 5}, {kMessage, 3}};
            const auto &p = picks[rng() % 10];
            CallOne(rng, p[0], p[1]);
        } else {
            CallOne(rng, face, rng() % kFaceSlots[face]);
        }
        NoteObject();
        NoteWorld();
    }
}

using A = cTSCameraSmoothFirstPersonControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define FP_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables and thunks reach, each with our adapter: the generic controller's
// (src/hook/tables/cTSCameraGenericController.cpp) and this class's (src/hook/tables/cTSCameraSmoothFirstPersonController.cpp).
// Not the constructor (the test builds with the image's), the registry 0xb4f2a0 (stood in by the fixture; its own test).
const HookedEntry kHooked[] = {
    // cTSCameraGenericController
    FP_HOOKED(0xb4d480, G::Delete), FP_HOOKED(0xb4dad0, G::SetOrientation), FP_HOOKED(0xb4d570, G::AddMessageId),
    FP_HOOKED(0xb4d880, G::QueryInterface), FP_HOOKED(0xb4d5a0, G::GetEventAttribute), FP_HOOKED(0xb49f70, G::Release),
    FP_HOOKED(0xb480c0, G::OnEvent), FP_HOOKED(0xb4ab50, G::NotifyListeners), FP_HOOKED(0xb47ec0, G::AskListeners),
    FP_HOOKED(0xb46dd0, G::Connect), FP_HOOKED(0xb46f60, G::Disconnect), FP_HOOKED(0xb49a40, G::GetEventCount),
    FP_HOOKED(0xb46720, G::GetEventIds), FP_HOOKED(0xb46e10, G::GetEventManager), FP_HOOKED(0xb4db50, G::Shutdown),
    FP_HOOKED(0xb4da80, G::SetManager), FP_HOOKED(0xb4dac0, G::SetName), FP_HOOKED(0xb4d9d0, G::CopyParams),
    FP_HOOKED(0xb4d950, G::EnableMessages), FP_HOOKED(0xb4d910, G::Reset), FP_HOOKED(0xb4dbb0, G::Update),
    FP_HOOKED(0xb4d6b0, G::RegisterBindings), FP_HOOKED(0xb4db90, G::GetPosition), FP_HOOKED(0xb4d850, G::GetOrientation),
    FP_HOOKED(0xb4d7e0, G::HasParam), FP_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothFirstPersonController
    FP_HOOKED(0xb4e3d0, A::Delete), FP_HOOKED(0xb4f260, A::QueryInterface), FP_HOOKED(0xb4eca0, A::OnEvent),
    FP_HOOKED(0xb4ee40, A::OnQuery), FP_HOOKED(0xb4e440, A::GetEventIds), FP_HOOKED(0xb4f740, A::SaveBookmark),
    FP_HOOKED(0xb4f630, A::RestoreBookmark), FP_HOOKED(0xb504a0, A::StepTranslation),
    FP_HOOKED(0xb50930, A::StepOrientation), FP_HOOKED(0xb503e0, A::StepSmoothers), FP_HOOKED(0xb509c0, A::ApplyToViewer),
    FP_HOOKED(0xb50190, A::SetMouseLook), FP_HOOKED(0xb50220, A::SetMouseCapture),
    FP_HOOKED(0xb50880, A::UpdateMouseCapture), FP_HOOKED(0xb501a0, A::SetLookOrientation),
    FP_HOOKED(0xb4f1b0, A::GetLookOrientation), FP_HOOKED(0xb50130, A::SetHeading), FP_HOOKED(0xb50250, A::SetPitch),
    FP_HOOKED(0xb507f0, A::ApplyHeadingPitch), FP_HOOKED(0xb4fb40, A::SetPlaced),
    FP_HOOKED(0xb502b0, A::SetVelocitySensitivity), FP_HOOKED(0xb4e8a0, A::DoMessage), FP_HOOKED(0xb4e910, A::DoMessage2),
    FP_HOOKED(0xb4ef80, A::Init), FP_HOOKED(0xb502e0, A::Shutdown), FP_HOOKED(0xb4fb60, A::CopyParams),
    FP_HOOKED(0xb4f970, A::EnableMessages), FP_HOOKED(0xb4f410, A::Reset), FP_HOOKED(0xb50350, A::Update),
    FP_HOOKED(0xb4f7a0, A::SaveState), FP_HOOKED(0xb4f0c0, A::LoadState),
};

void NoteDeletes(shape::DeleteRecorder &deletes, const void *object)
{
    uint32_t own = 0;
    for (int i = 0; i < deletes.Count(); ++i)
        if (deletes.At(i).block == object) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
    drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
    deletes.Release();
}

} // namespace

// Every own slot of the five program faces once (the image's tables on the original side, ours on ours), then a random
// program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_first_person_slots, 0xb4df80)
{
    fpfx::Scope scope;
    sgfx::CheckSides(ctx, "first person camera controller", 200, &fpfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (its
// tables and thunks the image's); on our side each hooked body entry is patched to its adapter, so every slot call and
// every call the bodies make through the object's tables runs ours. Then the program, and the end: the in-place
// destruction or the deleting destructor 0xb4e3d0 with flag 1.
DIFF_TEST(sg_camera_first_person_adapters, 0xb4e3d0)
{
    fpfx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gFp; });
    sgfx::CheckSides(ctx, "first person camera controller adapters", 150, &fpfx::Build, [&](bool original, std::mt19937 &rng) {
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
