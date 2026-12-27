// Differential tests of cTSCameraMayaController (lane 261127g; src/sg/cTSCameraMayaController.h), the Maya-style camera,
// against the image: the object built in place by each side's constructor (0xcc12b0, most-derived), then driven only
// through the tables it carries (the image's on the original side, ours on ours), so every slot of its five faces, own
// and inherited, is reached the way the game reaches it (fixture: sg_camera_fx.h, mayafx over mousefx). The hooks'
// adapters, which our tables never hold, are run by sg_camera_maya_adapters through the image's tables and thunks; the
// factory and the object's ends by sg_camera_maya_lifetime; the registry by sg_camera_maya_registry.cpp.
//
// Boundaries drawn: the zoom drag's `|dx| > |dy|` (equal pixel movements of either sign, and one pixel either side, either
// axis the larger, zero); the movement's wrapping int subtraction (the int32 extremes, mousefx's DragCoordinate); Reset's
// manager and viewer tests (no manager, a manager with no viewer, one with a viewer); Mouse's pitch clamp as Mouse's test
// draws it (199, 200, 201 pixels from a level start).
#include "sg_camera_fx.h"

namespace {

using namespace mayafx;
using camfx::Quarter;
using mousefx::kDragEvents;
using mousefx::mousew;

const char *const kNames[] = {"", "cam", "MayaCameraController", "a much longer controller name, past the inline buffer"};

uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }

uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }

// An event id: the base's connection event, the camera events, the drag events, Reset, a random one.
uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return kDragEvents[rng() % 6];
    case 4: return Maya::kReset;
    default: return rng() % 2 ? 0x777 : rng();
    }
}

bool IsDrag(uint32_t id)
{
    for (uint32_t d : kDragEvents)
        if (d == id) return true;
    return false;
}

// OnQuery (behaviour slot 4): a drag event with the pointer event (its coordinates around the held start), Reset or
// another query with the camera's data.
void Query(std::mt19937 &rng, void *self, uint32_t id)
{
    uint32_t data = P(camfx::gData);
    if (IsDrag(id)) {
        DrawPointer(rng, id);
        data = P(&mousew.args.pointer);
    }
    const uint32_t r = vtfaces::CallSlot(self, 4, 3, std::array<uint32_t, 3>{id, rng(), data}.data());
    drawfx::Note("answer", uint32_t(uint8_t(r)));
}

uint32_t QueryEvent(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return kOwnEvents[rng() % 3];
    case 1:
    case 2: return kDragEvents[rng() % 6];
    default: return Event(rng);
    }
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
            mousefx::DrawDirection(rng, v[0]);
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
        default: a[0] = mousefx::Node(rng), args = 1; break; // 9 FrameNode
        }
        break;
    case kBehavior:
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), a[3] = rng(), args = 4; break;
        case 4: return Query(rng, self, QueryEvent(rng));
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
            // The id list's count (iterator +8, the list's +0x10): the two iterators' references only (the body's own
            // dropped).
            drawfx::Note("id list count",
                         *reinterpret_cast<const uint32_t *>(*reinterpret_cast<uint8_t *const *>(
                                                                 reinterpret_cast<const uint8_t *>(range.mCurrent) + 8) +
                                                             0x10));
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
        case 4: a[0] = mousefx::Source(), args = 1; break; // CopyParams: the drawn parameter block
        case 5: a[0] = rng() % 2, a[1] = rng() % 2 ? P(camfx::gData) : 0, args = 2; break;
        case 6: a[0] = rng(), args = 1; break;
        case 8: a[0] = mousefx::Node(rng), args = 1; break; // PlaceOnScene
        case 9: a[0] = rng() % 4 ? rng() % 100 : rng() % 2000, a[1] = mousefx::Viewer(rng), args = 2; break; // Update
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

// The zoom's `|dx| > |dy|`: a zoom drag started at a drawn pointer, then continued by equal pixel movements (either sign
// on each axis), or one pixel more or less on either axis, or none.
void ZoomBoundary(std::mt19937 &rng)
{
    const int32_t x = int32_t(rng() % 801) - 400, y = int32_t(rng() % 601) - 300;
    mousew.args.pointer.mX = x, mousew.args.pointer.mY = y;
    const uint32_t start[3] = {Maya::kStartZoomMovement, rng(), P(&mousew.args.pointer)};
    drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kBehavior), 4, 3, start))));
    NoteObject();
    const int32_t m = rng() % 5 == 0 ? 0 : int32_t(rng() % 600);
    int32_t dx = rng() % 2 ? m : -m, dy = rng() % 2 ? m : -m;
    static constexpr int32_t kSteps[] = {0, 0, 1, -1};
    if (rng() % 2) dx += kSteps[rng() % 4];
    else dy += kSteps[rng() % 4];
    mousew.args.pointer.mX = x + dx, mousew.args.pointer.mY = y + dy;
    const uint32_t step[3] = {Maya::kContinueZoomMovement, rng(), P(&mousew.args.pointer)};
    drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kBehavior), 4, 3, step))));
    NoteObject();
}

// Reset with no manager, or a manager (whose viewer the world drew: a node or none).
void ResetCase(std::mt19937 &rng)
{
    CallOne(rng, kGeneric, 2);
    NoteObject();
    const uint32_t q[3] = {Maya::kReset, rng(), P(camfx::gData)};
    drawfx::Note("call", {uint32_t(kBehavior), 4u});
    drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kBehavior), 4, 3, q))));
    NoteObject();
    NoteWorld();
}

constexpr unsigned kProgramFaces[] = {kOwn, kBehavior, kGeneric, kMessage};

// The test's reference, every slot of the four program faces once, the zoom boundary, Reset, then a random program of
// 10-39 calls: the object's state (and in the program the world's counts) after each.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    ZoomBoundary(rng);
    ResetCase(rng);
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        // the queries, the aim, the framing and the update more often
        if (rng() % 3 == 0) {
            static const uint8_t picks[][2] = {{kBehavior, 4}, {kBehavior, 4}, {kBehavior, 4}, {kOwn, 5},
                                               {kOwn, 9},      {kGeneric, 9},  {kGeneric, 2},  {kBehavior, 14}};
            const auto &p = picks[rng() % 8];
            CallOne(rng, p[0], p[1]);
        } else if (rng() % 8 == 0) {
            ZoomBoundary(rng);
        } else {
            const unsigned face = kProgramFaces[rng() % 4];
            CallOne(rng, face, rng() % kFaceSlots[face]);
        }
        NoteObject();
        NoteWorld();
    }
}

using A = cTSCameraMayaControllerAdapters;
using M = cTSCameraMouseControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define MAYA_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables, thunks and bodies reach, each with our adapter: the generic controller's
// (src/hook/tables/cTSCameraGenericController.cpp), the mouse camera's (cTSCameraMouseController.cpp: the slots Maya
// inherits, and Mouse's OnQuery and FrameNode, which Maya's OnQuery calls) and this class's. Not the constructors and
// destructors (the test builds with the image's), the factory (the lifetime test's), the registries 0xcc0660 / 0xcc1e00
// (stood in) and their RegisterEvents (the registry tests').
const HookedEntry kHooked[] = {
    // cTSCameraGenericController
    MAYA_HOOKED(0xb4d480, G::Delete), MAYA_HOOKED(0xb4dad0, G::SetOrientation), MAYA_HOOKED(0xb4d570, G::AddMessageId),
    MAYA_HOOKED(0xb4d880, G::QueryInterface), MAYA_HOOKED(0xb4d5a0, G::GetEventAttribute),
    MAYA_HOOKED(0xb49f70, G::Release), MAYA_HOOKED(0xb480c0, G::OnEvent), MAYA_HOOKED(0xb4ab50, G::NotifyListeners),
    MAYA_HOOKED(0xb47ec0, G::AskListeners), MAYA_HOOKED(0xb46dd0, G::Connect), MAYA_HOOKED(0xb46f60, G::Disconnect),
    MAYA_HOOKED(0xb49a40, G::GetEventCount), MAYA_HOOKED(0xb46720, G::GetEventIds),
    MAYA_HOOKED(0xb46e10, G::GetEventManager), MAYA_HOOKED(0xb4db50, G::Shutdown), MAYA_HOOKED(0xb4da80, G::SetManager),
    MAYA_HOOKED(0xb4dac0, G::SetName), MAYA_HOOKED(0xb4d9d0, G::CopyParams), MAYA_HOOKED(0xb4d950, G::EnableMessages),
    MAYA_HOOKED(0xb4d910, G::Reset), MAYA_HOOKED(0xb4dbb0, G::Update), MAYA_HOOKED(0xb4d6b0, G::RegisterBindings),
    MAYA_HOOKED(0xb4db90, G::GetPosition), MAYA_HOOKED(0xb4d850, G::GetOrientation), MAYA_HOOKED(0xb4d7e0, G::HasParam),
    MAYA_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraMouseController
    MAYA_HOOKED(0xcbfb80, M::Delete), MAYA_HOOKED(0xcc0360, M::OnQuery), MAYA_HOOKED(0xcc0570, M::GetEventCount),
    MAYA_HOOKED(0xcbfbc0, M::GetEventIds), MAYA_HOOKED(0xcbfe40, M::GetEventAttribute),
    MAYA_HOOKED(0xcc0a20, M::SetTargetPoint), MAYA_HOOKED(0xcc0a90, M::SetCurrentPoint),
    MAYA_HOOKED(0xcc0ae0, M::AimFromDirection), MAYA_HOOKED(0xcc05c0, M::GetCurrentPoint),
    MAYA_HOOKED(0xcc09a0, M::SetLookPoint), MAYA_HOOKED(0xcc09c0, M::SetEyeOffset), MAYA_HOOKED(0xcc0770, M::FrameNode),
    MAYA_HOOKED(0xcc09e0, M::CopyParams), MAYA_HOOKED(0xcc0740, M::Reset), MAYA_HOOKED(0xcc05f0, M::PlaceOnScene),
    MAYA_HOOKED(0xcc0ce0, M::Update), MAYA_HOOKED(0xcbff70, M::RegisterBindings),
    // cTSCameraMayaController (OnQuery and GetEventCount are the vtordisp thunks' bodies: entries 0xcc1bdb and 0xcc1d68)
    MAYA_HOOKED(0xcc1480, A::Delete), MAYA_HOOKED(0xcc1bf0, A::OnQuery), MAYA_HOOKED(0xcc1d70, A::GetEventCount),
    MAYA_HOOKED(0xcc14c0, A::GetEventIds), MAYA_HOOKED(0xcc1740, A::GetEventAttribute),
    MAYA_HOOKED(0xcc1870, A::RegisterBindings),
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

// Every slot of the four program faces once (the image's tables on the original side, ours on ours), the zoom boundary,
// Reset, then a random program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_maya_slots, 0xcc12b0)
{
    mayafx::Scope scope;
    sgfx::CheckSides(ctx, "maya camera controller", 300, &mayafx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (its
// tables and thunks the image's); on our side each hooked body entry is patched to its adapter, so every slot call and
// every call the bodies make through the object's tables runs ours. Then the program, and the end: the in-place
// destruction or the deleting destructor 0xcc1480 with flag 1.
DIFF_TEST(sg_camera_maya_adapters, 0xcc1480)
{
    mayafx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gMaya; });
    sgfx::CheckSides(ctx, "maya camera controller adapters", 200, &mayafx::Build, [&](bool original, std::mt19937 &rng) {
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
        drawfx::Note("delete answer is the object", uint32_t(r == P(gMaya)));
        NoteDeletes(deletes, gMaya);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0xcc1480 with flag 1 (frees the 0x118 bytes; on our
// side through the hook's adapter, which no table holds; its destructor 0xcc13d0 inside), the last Release through the
// behaviour or the message face, or a factory-made object (Create 0xcc1b30, answered as the behaviour face) deleted through
// its template face; its name, parameters, message ids and manager first given values, so their own frees and releases
// run.
DIFF_TEST(sg_camera_maya_lifetime, 0xcc1b30)
{
    mayafx::Scope scope;
    shape::DeleteRecorder deletes; // the test's buffer kept (not the heap's); a factory-made object freed
    deletes.Keep([](void *block) { return block == gMaya; });
    sgfx::CheckSides(ctx, "maya camera controller lifetime", 300, &mayafx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const face =
                static_cast<uint8_t *>(original ? ctx.Original<CreateFn>(0xcc1b30)() : static_cast<void *>(Maya::Create()));
            drawfx::Note("created", uint32_t(face != nullptr));
            uint8_t *const object = face - Maya::kBehaviorOffset;
            drawfx::Note("created face table", drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(face))));
            for (unsigned off : {0x00u, 0x04u, 0xf4u, 0xfcu, 0x100u, 0x108u, 0x10cu, 0x110u})
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x114));
            deletes.Begin();
            const uint32_t r = vtfaces::CallSlot(object + Maya::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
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
            drawfx::Note("delete answer is the object", uint32_t(r == P(gMaya)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kMessage;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gMaya);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
