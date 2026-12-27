// Differential tests of cTSCameraGenericController (lane 261123h; src/sg/cTSCameraGenericController.h), the camera
// controllers' base, against the image: the object built in place by each side's constructor (0xb4d290, most-derived),
// then driven only through the vtables it carries (the image's on the original side, ours on ours), so every own slot of
// its five faces is reached the way the game reaches it (fixture: sg_camera_fx.h). The hooks' adapters, which our tables
// never hold, are run by sg_camera_generic_adapters through the image's tables. The folded bodies verified without a
// hook run through our tables in the slots test: SetPosition 0x411b70 (own slot 0), GetName 0x9e9520 (generic slot
// 12), AddRef 0x258280 (behaviour and message slot 1); GetEventCount's vtordisp thunk 0xb49a38 (behaviour slot 12)
// leads to the hooked body 0xb49a40.
#include "sg_camera_fx.h"

namespace {

using namespace camfx;

enum FaceIndex : uint8_t { kOwn, kBehavior, kGeneric, kMessage, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0, Controller::kBehaviorOffset, Controller::kGenericOffset,
                                          Controller::kMessageOffset};
constexpr unsigned kFaceSlots[kFaces] = {3, 15, 19, 4};

alignas(16) float gArg[4]; // SetPosition / SetOrientation's argument

const char *const kNames[] = {"", "cam", "Sims1CameraController", "a much longer controller name, past the inline buffer"};

uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return kConnectionChanged;
    case 1: return w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    default: return rng() % 2 ? 0x777 : rng();
    }
}
uint32_t Listener(std::mt19937 &rng) { return P(&w.listeners[rng() % 3]); }

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted. Release (on any face) only while the
// object keeps a count past the test's own reference.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    void *const self = Face(kFaceOffset[face]);
    uint32_t a[8] = {};
    char ret = 'v';
    unsigned args = 0;
    auto note = [&](uint32_t r) {
        switch (ret) {
        case 'b': drawfx::Note("answer", uint32_t(uint8_t(r))); break;
        case 'd': drawfx::Note("answer", r); break;
        case 'p': drawfx::Note("answer", uint32_t(r == a[0])); break;
        default: break;
        }
    };
    drawfx::Note("call", {face, slot});
    if ((face == kBehavior || face == kMessage) && slot <= 2) {
        if (slot == 2 && Count() < 2) slot = 1;
        if (slot == 0) {
            static const uint32_t iids[] = {1, Controller::kIidBehavior, Controller::kIidBehaviorUncounted,
                                            cITSCameraGenericController::kIid, 0, 0x12345678};
            uint32_t out = 0xc0c0c0c0u;
            const uint32_t iid = iids[rng() % 6];
            const bool nullOut = rng() % 6 == 0;
            const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
            drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
            return;
        }
        drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, a));
        return;
    }
    if (face == kOwn) {
        switch (slot) {
        case 0:
            for (unsigned i = 0; i < 3; ++i) gArg[i] = Quarter(rng);
            a[0] = P(gArg), args = 1;
            break;
        case 1:
            for (float &f : gArg) f = Quarter(rng);
            a[0] = P(gArg), args = 1;
            break;
        default: a[0] = rng() % 3 ? 0x100 + rng() % 4 : rng(), args = 1, ret = 'b'; break;
        }
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    }
    if (face == kMessage) { // DoMessage
        a[0] = P(gData);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
        return;
    }
    if (face == kBehavior) {
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(gData), a[3] = rng(), args = 4; break;
        case 4: a[0] = Event(rng), a[1] = rng(), a[2] = P(gData), args = 3, ret = 'b'; break;
        case 5: a[0] = Event(rng), a[1] = rng(), a[2] = P(gData), args = 3; break;
        case 6: a[0] = Event(rng), a[1] = rng(), a[2] = P(gData), args = 3, ret = 'b'; break;
        case 7:
        case 10: a[0] = rng(), a[1] = rng(), a[2] = rng(), args = 3; break;
        case 8:
        case 9: a[0] = Event(rng), a[1] = Listener(rng), a[2] = 0x500 + rng() % 4, args = 3; break;
        case 11: ret = 'd'; break;
        case 12: ret = 'd'; break;
        case 13: {
            nGZEvent::cAttributeIDRange range;
            const uint32_t r = vtfaces::CallSlot(self, 13, 1, std::array<uint32_t, 1>{P(&range)}.data());
            drawfx::Note("answer", uint32_t(r == P(&range)));
            NoteIdRange(range);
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
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    }
    // The generic face.
    switch (slot) {
    case 0:
    case 1: ret = 'b'; break;
    case 2: {
        const unsigned k = rng() % 3;
        a[0] = k == 2 ? 0 : P(&w.managers[k]), args = 1;
        break;
    }
    case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
    case 4: a[0] = rng() % 5 ? P(w.source) : P(gObj + 0x48 - Controller::kSourceParamsOffset), args = 1; break;
    case 5: a[0] = rng() % 2, a[1] = rng() % 2 ? P(gData) : 0, args = 2; break;
    case 6:
    case 8: a[0] = rng(), args = 1; break;
    case 9: a[0] = rng(), a[1] = rng(), args = 2; break;
    case 10:
    case 11: a[0] = rng(), args = 1, ret = 'b'; break;
    case 12: {
        const uint32_t r = vtfaces::CallSlot(self, 12, 0, a);
        sgfx::NoteText("get name", reinterpret_cast<const char *>(uintptr_t(r)));
        return;
    }
    case 13: a[0] = P(&w.bindings), args = 1; break;
    case 14:
    case 15: {
        uint32_t out[6];
        for (uint32_t &x : out) x = 0xc0c0c0c0u;
        const uint32_t r = vtfaces::CallSlot(self, slot, 1, std::array<uint32_t, 1>{P(out + 1)}.data());
        drawfx::Note("pose out", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4], out[5]});
        return;
    }
    case 16: a[0] = P(kParamNames[rng() % 6]), args = 1, ret = 'b'; break;
    case 17: {
        // A null value pointer too (the body checks it before storing).
        uint32_t value = 0xc0c0c0c0u;
        const bool nullValue = rng() % 4 == 0;
        const uint32_t r = vtfaces::CallSlot(
            self, 17, 2, std::array<uint32_t, 2>{P(kParamNames[rng() % 6]), nullValue ? 0u : P(&value)}.data());
        drawfx::Note("param answer", {uint32_t(uint8_t(r)), value});
        return;
    }
    case 18: {
        const float r = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, 18))(self, nullptr);
        drawfx::Note("float", std::bit_cast<uint32_t>(r));
        return;
    }
    default: break; // 7 Reset
    }
    note(vtfaces::CallSlot(self, slot, args, a));
}

// The object's end: the manager dropped (its connections released while the object lives), then the object destroyed
// in place (the template face's deleting destructor, flag 0).
void Finish()
{
    w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

// The test's reference, every own slot of the four faces once, then a random program of 10-39 calls: the object's state
// (and in the program the world's counts) after each call.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(Controller::kBehaviorOffset), 1, 0, nullptr); // the test's reference
    for (unsigned face = 0; face < kFaces; ++face)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned face = rng() % kFaces;
        CallOne(rng, face, rng() % kFaceSlots[face]);
        NoteObject();
        NoteWorld();
    }
}

using A = cTSCameraGenericControllerAdapters;

// The hooked entries (src/hook/tables/cTSCameraGenericController.cpp) whose bodies the image's tables and thunks reach,
// each with our adapter; not the constructor (the test builds with the image's), nor the registry 0xb49da0 (stood in on
// both sides by the fixture) and RegisterEvents 0xb45960 (the registry's, sg_camera_registry.cpp).
struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
const HookedEntry kHooked[] = {
    {0xb4d480, reinterpret_cast<const void *>(&A::Delete)},
    {0xb4dad0, reinterpret_cast<const void *>(&A::SetOrientation)},
    {0xb4d570, reinterpret_cast<const void *>(&A::AddMessageId)},
    {0xb4d880, reinterpret_cast<const void *>(&A::QueryInterface)},
    {0xb4d5a0, reinterpret_cast<const void *>(&A::GetEventAttribute)},
    {0xb49f70, reinterpret_cast<const void *>(&A::Release)},
    {0xb480c0, reinterpret_cast<const void *>(&A::OnEvent)},
    {0xb4ab50, reinterpret_cast<const void *>(&A::NotifyListeners)},
    {0xb47ec0, reinterpret_cast<const void *>(&A::AskListeners)},
    {0xb46dd0, reinterpret_cast<const void *>(&A::Connect)},
    {0xb46f60, reinterpret_cast<const void *>(&A::Disconnect)},
    {0xb49a40, reinterpret_cast<const void *>(&A::GetEventCount)},
    {0xb46720, reinterpret_cast<const void *>(&A::GetEventIds)},
    {0xb46e10, reinterpret_cast<const void *>(&A::GetEventManager)},
    {0xb4db50, reinterpret_cast<const void *>(&A::Shutdown)},
    {0xb4da80, reinterpret_cast<const void *>(&A::SetManager)},
    {0xb4dac0, reinterpret_cast<const void *>(&A::SetName)},
    {0xb4d9d0, reinterpret_cast<const void *>(&A::CopyParams)},
    {0xb4d950, reinterpret_cast<const void *>(&A::EnableMessages)},
    {0xb4d910, reinterpret_cast<const void *>(&A::Reset)},
    {0xb4dbb0, reinterpret_cast<const void *>(&A::Update)},
    {0xb4d6b0, reinterpret_cast<const void *>(&A::RegisterBindings)},
    {0xb4db90, reinterpret_cast<const void *>(&A::GetPosition)},
    {0xb4d850, reinterpret_cast<const void *>(&A::GetOrientation)},
    {0xb4d7e0, reinterpret_cast<const void *>(&A::HasParam)},
    {0xb4d760, reinterpret_cast<const void *>(&A::GetParam)},
};

} // namespace

// Every own slot of the four faces once (the image's table on the original side, ours on ours), then a random program
// of them: the object's state and the world's counts after each call.
DIFF_TEST(sg_camera_generic_slots, 0xb4d290)
{
    Scope scope;
    sgfx::CheckSides(ctx, "camera generic controller", 300, &Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor, so it
// carries the image's tables and thunks (as the derived controllers' objects do in game); on our side each hooked body
// entry is patched to its adapter (what the hook table installs), so every slot call, and every call the bodies make
// through the object's tables, runs ours. Then the slots test's program, and the end: the in-place destruction or the
// deleting destructor with flag 1 (frees and their sizes noted).
DIFF_TEST(sg_camera_generic_adapters, 0xb4dad0)
{
    Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gObj; });
    sgfx::CheckSides(ctx, "camera generic controller adapters", 200, &Build, [&](bool original, std::mt19937 &rng) {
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
        w.manager.Drop();
        NoteObject();
        deletes.Begin();
        const uint32_t r = vtfaces::CallSlot(Face(Controller::kTemplateOffset), 0, 1, std::array<uint32_t, 1>{1}.data());
        deletes.End();
        drawfx::Note("delete answer is the object", uint32_t(r == P(gObj)));
        uint32_t own = 0;
        for (int i = 0; i < deletes.Count(); ++i)
            if (deletes.At(i).block == gObj) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
        drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
        deletes.Release();
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0xb4d480 with flag 1 (frees the 0x80 bytes; on
// our side through the hook's adapter, which no table holds) or the last
// Release (disconnects everything when there is a manager, then the same delete); its name, parameters, message ids
// and manager first given values, so their own frees and releases run.
DIFF_TEST(sg_camera_generic_lifetime, 0xb4d480)
{
    Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gObj; });
    sgfx::CheckSides(ctx, "camera generic controller lifetime", 300, &Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        const unsigned setup = rng() % 8;
        for (unsigned k = 0; k < setup; ++k) {
            static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 3}, {kGeneric, 4}, {kOwn, 2}, {kGeneric, 5}};
            const auto &p = picks[rng() % 5];
            CallOne(rng, p[0], p[1]);
        }
        NoteObject();
        const unsigned path = rng() % 3;
        deletes.Begin();
        if (path == 0) {
            // The hooked entry itself: our table's slot holds the compiler's deleting destructor, so our side calls
            // the hook's adapter (what the game reaches at 0xb4d480) and the original side the image's body.
            const uint32_t r =
                original ? vtfaces::CallSlot(Face(Controller::kTemplateOffset), 0, 1, std::array<uint32_t, 1>{1}.data())
                         : P(cTSCameraGenericControllerAdapters::Delete(Face(Controller::kTemplateOffset), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gObj)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kMessage;
            vtfaces::CallSlot(Face(kFaceOffset[face]), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(kFaceOffset[face]), 2, 0, nullptr));
        }
        deletes.End();
        uint32_t own = 0;
        for (int i = 0; i < deletes.Count(); ++i)
            if (deletes.At(i).block == gObj) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
        drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
        deletes.Release();
        NoteWorld();
        w.manager.Drop();
    });
}
