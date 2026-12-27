// Differential tests of cTSCameraMouseController (lane 261127d; src/sg/cTSCameraMouseController.h), the mouse orbit
// camera, against the image: the object built in place by each side's constructor (0xcbf920, most-derived), then driven
// only through the tables it carries (the image's on the original side, ours on ours), so every own slot of its five
// faces is reached the way the game reaches it (fixture: sg_camera_fx.h, mousefx). The hooks' adapters, which our tables
// never hold, are run by sg_camera_mouse_adapters through the image's tables and thunks; the factory and the object's
// ends by sg_camera_mouse_lifetime; the registry and RegisterEvents by sg_camera_mouse_registry.cpp.
//
// Boundaries drawn: the drag's pitch clamp (`-0.5 > p`, `p > 0.5`) from a level start (AimFromDirection (0,-1,0) gives
// pitch -0) by 199, 200 (exactly the limit) and 201 pixels either way; the movement's wrapping int subtraction (the int32
// extremes); AimFromDirection's `> 1e-8` length (zero, 1e-8, just under and over); FrameNode's box test (a flat axis,
// min == max, the `>`; NaN bounds; an empty box); Update's signed entry count `>= 1` (0, 1, 2, all ones).
#include "sg_camera_fx.h"

namespace {

using namespace mousefx;
using camfx::Quarter;

const char *const kNames[] = {"", "cam", "MouseCameraController", "a much longer controller name, past the inline buffer"};

uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }

uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }

// An event id: the base's connection event, the camera events, the drag events, a random one.
uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return kDragEvents[rng() % 6];
    default: return rng() % 2 ? 0x777 : rng();
    }
}

bool IsDrag(uint32_t id)
{
    for (uint32_t d : kDragEvents)
        if (d == id) return true;
    return false;
}

// OnQuery (behaviour slot 4): a drag event with the pointer event (its coordinates around the held start), or another
// query (the generic's folded OnQuery) with the camera's data.
void Query(std::mt19937 &rng, void *self, uint32_t id)
{
    uint32_t data = P(camfx::gData);
    if (IsDrag(id)) {
        DrawPointer(rng);
        data = P(&mousew.args.pointer);
    }
    const uint32_t r = vtfaces::CallSlot(self, 4, 3, std::array<uint32_t, 3>{id, rng(), data}.data());
    drawfx::Note("answer", uint32_t(uint8_t(r)));
}

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted. Release (on any face) only while the
// object keeps a count past the test's own reference.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    void *const self = Face(face);
    uint32_t a[8] = {};
    char ret = 'v';
    unsigned args = 0;
    float(*const v)[4] = mousew.args.vec;
    drawfx::Note("call", {face, slot});
    if ((face == kBehavior || face == kMessage) && slot <= 2) {
        if (slot == 2 && Count() < 2) slot = 1;
        if (slot == 0) {
            static const uint32_t iids[] = {1,
                                            camfx::Controller::kIidBehavior,
                                            camfx::Controller::kIidBehaviorUncounted,
                                            cITSCameraGenericController::kIid,
                                            cIGZMessageTarget::kIid,
                                            0,
                                            0x12345678};
            uint32_t out = 0xc0c0c0c0u;
            const uint32_t iid = iids[rng() % 7];
            const bool nullOut = rng() % 6 == 0;
            const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
            drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
            return;
        }
        drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, a));
        return;
    }
    switch (face) {
    case kOwn:
        switch (slot) {
        case 0: // SetPosition
        case 3: // SetTargetPoint
        case 4: // SetCurrentPoint
        case 7: // SetLookPoint
        case 8: // SetEyeOffset
            for (unsigned i = 0; i < 3; ++i) v[0][i] = Quarter(rng) * 4.0f;
            a[0] = P(v[0]), args = 1;
            break;
        case 1: // SetOrientation
            for (unsigned i = 0; i < 4; ++i) v[0][i] = Quarter(rng);
            a[0] = P(v[0]), args = 1;
            break;
        case 2: a[0] = rng() % 3 ? 0x100 + rng() % 4 : rng(), args = 1, ret = 'b'; break; // AddMessageId
        case 5: // AimFromDirection (direction, offset)
            DrawDirection(rng, v[0]);
            for (unsigned i = 0; i < 3; ++i) v[1][i] = Quarter(rng) * 2.0f;
            a[0] = P(v[0]), a[1] = P(v[1]), args = 2;
            break;
        case 6: { // GetCurrentPoint (the hidden out)
            uint32_t out[5];
            for (uint32_t &x : out) x = 0xc0c0c0c0u;
            const uint32_t r = vtfaces::CallSlot(self, 6, 1, std::array<uint32_t, 1>{P(out + 1)}.data());
            drawfx::Note("point out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4]});
            return;
        }
        default: a[0] = Node(rng), args = 1; break; // 9 FrameNode
        }
        break;
    case kBehavior:
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), a[3] = rng(), args = 4; break;
        case 4: return Query(rng, self, rng() % 3 ? kDragEvents[rng() % 6] : Event(rng));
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
        break;
    case kMessage: a[0] = P(camfx::gData), args = 1, ret = 'b'; break; // DoMessage
    case kGeneric:
        switch (slot) {
        case 0:
        case 1: ret = 'b'; break;
        case 2: {
            const unsigned k = rng() % 3;
            a[0] = k == 2 ? 0 : P(&camfx::w.managers[k]), args = 1;
            break;
        }
        case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
        case 4: a[0] = Source(), args = 1; break; // CopyParams: the drawn parameter block
        case 5: a[0] = rng() % 2, a[1] = rng() % 2 ? P(camfx::gData) : 0, args = 2; break;
        case 6: a[0] = rng(), args = 1; break;
        case 8: a[0] = Node(rng), args = 1; break; // PlaceOnScene
        case 9: a[0] = rng() % 4 ? rng() % 100 : rng() % 2000, a[1] = Viewer(rng), args = 2; break; // Update
        case 10:
        case 11: a[0] = rng(), args = 1, ret = 'b'; break;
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
        case 18: {
            const float r = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, 18))(self, nullptr);
            drawfx::Note("float", Float(r));
            return;
        }
        default: break; // 7 Reset
        }
        break;
    default: return; // the template face: the end's
    }
    const uint32_t r = vtfaces::CallSlot(self, slot, args, a);
    if (ret == 'b') drawfx::Note("answer", uint32_t(uint8_t(r)));
    if (ret == 'd') drawfx::Note("answer", r);
}

void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

// The point smoother mid-move: its target planted apart from its current value (+0x80: the target at +0x1c).
void PlantSmoother(std::mt19937 &rng)
{
    if (rng() % 2)
        for (unsigned i = 0; i < 3; ++i) FloatAt(0x80 + 0x1c + 4 * i) = Quarter(rng) * 4.0f + 0.5f;
}

// The pitch clamp's boundary: aimed level (straight down -y: pitch -0), a rotation drag started, then continued by
// 199, 200 (the limit exactly), 201 pixels either way (and the heading by a random step).
void PitchBoundary(std::mt19937 &rng)
{
    float(*const v)[4] = mousew.args.vec;
    v[0][0] = 0.0f, v[0][1] = -1.0f, v[0][2] = 0.0f;
    for (unsigned i = 0; i < 3; ++i) v[1][i] = Quarter(rng);
    drawfx::Note("call", {uint32_t(kOwn), 5u});
    vtfaces::CallSlot(Face(kOwn), 5, 2, std::array<uint32_t, 2>{P(v[0]), P(v[1])}.data());
    NoteObject();
    const int32_t x = int32_t(rng() % 801) - 400, y = int32_t(rng() % 601) - 300;
    mousew.args.pointer.mX = x, mousew.args.pointer.mY = y;
    const uint32_t start[3] = {Mouse::kStartRotMovement, rng(), P(&mousew.args.pointer)};
    drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kBehavior), 4, 3, start))));
    NoteObject();
    static constexpr int32_t kSteps[] = {199, 200, 201, -199, -200, -201};
    mousew.args.pointer.mX = x + int32_t(rng() % 41) - 20;
    mousew.args.pointer.mY = y + kSteps[rng() % 6];
    const uint32_t step[3] = {Mouse::kContinueRotMovement, rng(), P(&mousew.args.pointer)};
    drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kBehavior), 4, 3, step))));
    NoteObject();
}

constexpr unsigned kProgramFaces[] = {kOwn, kBehavior, kGeneric, kMessage};

// The test's reference, every slot of the four program faces once, the pitch boundary, then a random program of 10-39
// calls: the object's state (and in the program the world's counts) after each.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantSmoother(rng);
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    PitchBoundary(rng);
    PlantSmoother(rng);
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        // the drags, the aim, the framing and the update more often
        if (rng() % 3 == 0) {
            static const uint8_t picks[][2] = {{kBehavior, 4}, {kBehavior, 4}, {kBehavior, 4}, {kOwn, 5},
                                               {kOwn, 9},      {kGeneric, 9},  {kGeneric, 8},  {kOwn, 3}};
            const auto &p = picks[rng() % 8];
            CallOne(rng, p[0], p[1]);
        } else {
            const unsigned face = kProgramFaces[rng() % 4];
            CallOne(rng, face, rng() % kFaceSlots[face]);
        }
        NoteObject();
        NoteWorld();
    }
}

using A = cTSCameraMouseControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define MOUSE_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables and thunks reach, each with our adapter: the generic controller's
// (src/hook/tables/cTSCameraGenericController.cpp) and this class's (src/hook/tables/cTSCameraMouseController.cpp). Not
// the constructor and destructor (the test builds with the image's), the factory (the lifetime test's), the registry
// 0xcc0660 (stood in) and RegisterEvents 0xcbf730 (the registry test's).
const HookedEntry kHooked[] = {
    // cTSCameraGenericController
    MOUSE_HOOKED(0xb4d480, G::Delete), MOUSE_HOOKED(0xb4dad0, G::SetOrientation), MOUSE_HOOKED(0xb4d570, G::AddMessageId),
    MOUSE_HOOKED(0xb4d880, G::QueryInterface), MOUSE_HOOKED(0xb4d5a0, G::GetEventAttribute),
    MOUSE_HOOKED(0xb49f70, G::Release), MOUSE_HOOKED(0xb480c0, G::OnEvent), MOUSE_HOOKED(0xb4ab50, G::NotifyListeners),
    MOUSE_HOOKED(0xb47ec0, G::AskListeners), MOUSE_HOOKED(0xb46dd0, G::Connect), MOUSE_HOOKED(0xb46f60, G::Disconnect),
    MOUSE_HOOKED(0xb49a40, G::GetEventCount), MOUSE_HOOKED(0xb46720, G::GetEventIds),
    MOUSE_HOOKED(0xb46e10, G::GetEventManager), MOUSE_HOOKED(0xb4db50, G::Shutdown), MOUSE_HOOKED(0xb4da80, G::SetManager),
    MOUSE_HOOKED(0xb4dac0, G::SetName), MOUSE_HOOKED(0xb4d9d0, G::CopyParams), MOUSE_HOOKED(0xb4d950, G::EnableMessages),
    MOUSE_HOOKED(0xb4d910, G::Reset), MOUSE_HOOKED(0xb4dbb0, G::Update), MOUSE_HOOKED(0xb4d6b0, G::RegisterBindings),
    MOUSE_HOOKED(0xb4db90, G::GetPosition), MOUSE_HOOKED(0xb4d850, G::GetOrientation), MOUSE_HOOKED(0xb4d7e0, G::HasParam),
    MOUSE_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraMouseController
    MOUSE_HOOKED(0xcbfb80, A::Delete), MOUSE_HOOKED(0xcc0360, A::OnQuery), MOUSE_HOOKED(0xcc0570, A::GetEventCount),
    MOUSE_HOOKED(0xcbfbc0, A::GetEventIds), MOUSE_HOOKED(0xcbfe40, A::GetEventAttribute),
    MOUSE_HOOKED(0xcc0a20, A::SetTargetPoint), MOUSE_HOOKED(0xcc0a90, A::SetCurrentPoint),
    MOUSE_HOOKED(0xcc0ae0, A::AimFromDirection), MOUSE_HOOKED(0xcc05c0, A::GetCurrentPoint),
    MOUSE_HOOKED(0xcc09a0, A::SetLookPoint), MOUSE_HOOKED(0xcc09c0, A::SetEyeOffset), MOUSE_HOOKED(0xcc0770, A::FrameNode),
    MOUSE_HOOKED(0xcc09e0, A::CopyParams), MOUSE_HOOKED(0xcc0740, A::Reset), MOUSE_HOOKED(0xcc05f0, A::PlaceOnScene),
    MOUSE_HOOKED(0xcc0ce0, A::Update), MOUSE_HOOKED(0xcbff70, A::RegisterBindings),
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

// Every own slot of the four program faces once (the image's tables on the original side, ours on ours), the pitch
// boundary, then a random program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_mouse_slots, 0xcbf920)
{
    mousefx::Scope scope;
    sgfx::CheckSides(ctx, "mouse camera controller", 300, &mousefx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (its
// tables and thunks the image's); on our side each hooked body entry is patched to its adapter, so every slot call and
// every call the bodies make through the object's tables runs ours. Then the program, and the end: the in-place
// destruction or the deleting destructor 0xcbfb80 with flag 1.
DIFF_TEST(sg_camera_mouse_adapters, 0xcbfb80)
{
    mousefx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gMouse; });
    sgfx::CheckSides(ctx, "mouse camera controller adapters", 200, &mousefx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, true);
        std::vector<std::unique_ptr<shape::CodePatch>> hooks;
        if (!original)
            for (const HookedEntry &h : kHooked) hooks.push_back(std::make_unique<shape::CodePatch>(h.rva, h.adapter));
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
        drawfx::Note("delete answer is the object", uint32_t(r == P(gMouse)));
        NoteDeletes(deletes, gMouse);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0xcbfb80 with flag 1 (frees the 0x104 bytes; on our
// side through the hook's adapter, which no table holds; its destructor 0xcbfad0 inside), the last Release through the
// behaviour or the message face, or a factory-made object (Create 0xcc02a0, answered as the behaviour face) deleted through
// its template face; its name, parameters, message ids and manager first given values, so their own frees and releases
// run.
DIFF_TEST(sg_camera_mouse_lifetime, 0xcc02a0)
{
    mousefx::Scope scope;
    shape::DeleteRecorder deletes; // the test's buffer kept (not the heap's); a factory-made object freed
    deletes.Keep([](void *block) { return block == gMouse; });
    sgfx::CheckSides(ctx, "mouse camera controller lifetime", 300, &mousefx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const face =
                static_cast<uint8_t *>(original ? ctx.Original<CreateFn>(0xcc02a0)() : static_cast<void *>(Mouse::Create()));
            drawfx::Note("created", uint32_t(face != nullptr));
            uint8_t *const object = face - Mouse::kBehaviorOffset; // (the generic's cIAbstractBehavior: the behaviour face)
            drawfx::Note("created face table", drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(face))));
            for (unsigned off : {0x00u, 0x04u, 0xe0u, 0xe8u, 0xecu, 0xf4u, 0xf8u, 0xfcu})
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x100));
            deletes.Begin();
            const uint32_t r = vtfaces::CallSlot(object + Mouse::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
            deletes.End();
            drawfx::Note("delete answer is the object", uint32_t(r == P(object)));
            NoteDeletes(deletes, object);
            NoteWorld();
            return;
        }
        Construct(ctx, original);
        const unsigned setup = rng() % 8;
        for (unsigned k = 0; k < setup; ++k) {
            static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 3}, {kGeneric, 4}, {kOwn, 2}, {kGeneric, 5}};
            const auto &p = picks[rng() % 5];
            CallOne(rng, p[0], p[1]);
        }
        NoteObject();
        deletes.Begin();
        if (path == 0) {
            const uint32_t r = original ? vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data())
                                        : P(A::Delete(Face(kTemplate), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gMouse)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kMessage;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gMouse);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
