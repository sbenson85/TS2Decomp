// Differential tests of cTSCameraAnimatedController (lane 261127g; src/sg/cTSCameraAnimatedController.h), the camera an
// animation drives, against the image: the object built in place by each side's constructor (0xcc1fa0, most-derived;
// the template base constructor 0xb458e0 inside it),
// then driven only through the tables it carries (the image's on the original side, ours on ours), so every slot of its
// five faces, own and inherited, is reached the way the game reaches it (fixture: sg_camera_fx.h, animfx over camfx).
// Through our tables the slots test runs the bodies verified without a hook: Shutdown 0x144910, Reset 0x140fe0 and
// RegisterBindings 0x300a0 (folded, reached through shared thunks; generic slots 1, 7, 13) and Update's thunk and jump
// 0xcc2372 (generic slot 9; the generic Update 0xb4dbb0). The hooks' adapters, which our tables never hold, are run by
// sg_camera_animated_adapters through the image's tables and thunks; the factory and the object's ends by
// sg_camera_animated_lifetime.
//
// Narrowing (beyond what the game reaches): EnableMessages 0xcc2280 calls the settings unchecked, so the framework always
// answers the settings service here (the game always registers the property manager); the null call is not exercised.
#include "sg_camera_fx.h"

#include <cstring>

namespace {

using namespace animfx;
using camfx::Quarter;
using camfx::w;

alignas(16) float gArg[4]; // SetPosition / SetOrientation's argument

const char *const kNames[] = {"", "cam", "AnimatedCameraController", "a much longer controller name, past the inline buffer"};

uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return camfx::kConnectionChanged;
    case 1: return w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    default: return rng() % 2 ? 0x777 : rng();
    }
}
uint32_t Listener(std::mt19937 &rng) { return P(&w.listeners[rng() % 3]); }
// A bool argument: 0 or 1 in the low byte, the rest of the word sometimes random (the bodies read the byte).
uint32_t Bool(std::mt19937 &rng) { return rng() % 2 | (rng() % 3 == 0 ? rng() & 0xffffff00u : 0u); }

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted. Release (on any face) only while the
// object keeps a count past the test's own reference.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    void *const self = Face(face);
    uint32_t a[8] = {};
    char ret = 'v';
    unsigned args = 0;
    auto note = [&](uint32_t r) {
        switch (ret) {
        case 'b': drawfx::Note("answer", uint32_t(uint8_t(r))); break;
        case 'd': drawfx::Note("answer", r); break;
        default: break;
        }
    };
    drawfx::Note("call", {face, slot});
    if (face == kTemplate) return; // the deleting destructor: the ends' (Finish, the lifetime test)
    if ((face == kBehavior || face == kMessage) && slot <= 2) {
        if (slot == 2 && camfx::Count() < 2) slot = 1;
        if (slot == 0) {
            static const uint32_t iids[] = {1,
                                            camfx::Controller::kIidBehavior,
                                            camfx::Controller::kIidBehaviorUncounted,
                                            cITSCameraGenericController::kIid,
                                            cITSCameraAnimatedController::kIid,
                                            cITSCameraAnimatedController::kIid,
                                            cITSCameraAnimatedController::kIid - 1,
                                            cITSCameraAnimatedController::kIid + 1,
                                            0,
                                            0x12345678};
            uint32_t out = 0xc0c0c0c0u;
            const uint32_t iid = iids[rng() % 10];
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
        a[0] = P(camfx::gData);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
        return;
    }
    if (face == kBehavior) {
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), a[3] = rng(), args = 4; break;
        case 4: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), args = 3, ret = 'b'; break;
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
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    }
    // The generic face.
    switch (slot) {
    case 0:
    case 1: ret = 'b'; break; // Init; Shutdown (Animated's: true, the message ids kept)
    case 2: {
        const unsigned k = rng() % 3;
        a[0] = k == 2 ? 0 : P(&w.managers[k]), args = 1;
        break;
    }
    case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
    case 4: a[0] = rng() % 5 ? P(w.source) : P(camfx::gObj + 0x48 - camfx::Controller::kSourceParamsOffset), args = 1; break;
    case 5: a[0] = Bool(rng), a[1] = rng() % 2 ? P(camfx::gData) : rng(), args = 2; break; // EnableMessages
    case 6:
    case 8: a[0] = rng(), args = 1; break;
    case 9: a[0] = rng(), a[1] = rng(), args = 2; break; // Update (the viewer unread)
    case 10:
    case 11: a[0] = rng(), args = 1, ret = 'b'; break;
    case 12: {
        const uint32_t r = vtfaces::CallSlot(self, 12, 0, a);
        sgfx::NoteText("get name", reinterpret_cast<const char *>(uintptr_t(r)));
        return;
    }
    case 13: a[0] = P(&w.bindings), args = 1; break; // RegisterBindings (Animated's: nothing)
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
        drawfx::Note("float", std::bit_cast<uint32_t>(r));
        return;
    }
    default: break; // 7 Reset (Animated's: nothing)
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

constexpr unsigned kProgramFaces[] = {kOwn, kBehavior, kGeneric, kMessage};

// The test's reference, every slot of the four program faces once, then a random program of 10-39 calls (the query,
// EnableMessages and the overridden generic slots more often): the object's state (and in the program the world's
// counts) after each call.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        if (rng() % 3 == 0) {
            static const uint8_t picks[][2] = {{kBehavior, 0}, {kMessage, 0}, {kGeneric, 5}, {kGeneric, 5},
                                               {kGeneric, 1},  {kGeneric, 7}, {kGeneric, 9}, {kGeneric, 13}};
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

using A = cTSCameraAnimatedControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define ANIM_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
// The hooked entries the image's tables, thunks and bodies reach, each with our adapter: the generic controller's
// (src/hook/tables/cTSCameraGenericController.cpp) and this class's. Not the constructors and destructors (the test
// builds with the image's), the factory (the lifetime test's), the registry 0xb49da0 (stood in) and its RegisterEvents.
const HookedEntry kHooked[] = {
    // cTSCameraGenericController
    ANIM_HOOKED(0xb4d480, G::Delete), ANIM_HOOKED(0xb4dad0, G::SetOrientation), ANIM_HOOKED(0xb4d570, G::AddMessageId),
    ANIM_HOOKED(0xb4d880, G::QueryInterface), ANIM_HOOKED(0xb4d5a0, G::GetEventAttribute),
    ANIM_HOOKED(0xb49f70, G::Release), ANIM_HOOKED(0xb480c0, G::OnEvent), ANIM_HOOKED(0xb4ab50, G::NotifyListeners),
    ANIM_HOOKED(0xb47ec0, G::AskListeners), ANIM_HOOKED(0xb46dd0, G::Connect), ANIM_HOOKED(0xb46f60, G::Disconnect),
    ANIM_HOOKED(0xb49a40, G::GetEventCount), ANIM_HOOKED(0xb46720, G::GetEventIds),
    ANIM_HOOKED(0xb46e10, G::GetEventManager), ANIM_HOOKED(0xb4db50, G::Shutdown), ANIM_HOOKED(0xb4da80, G::SetManager),
    ANIM_HOOKED(0xb4dac0, G::SetName), ANIM_HOOKED(0xb4d9d0, G::CopyParams), ANIM_HOOKED(0xb4d950, G::EnableMessages),
    ANIM_HOOKED(0xb4d910, G::Reset), ANIM_HOOKED(0xb4dbb0, G::Update), ANIM_HOOKED(0xb4d6b0, G::RegisterBindings),
    ANIM_HOOKED(0xb4db90, G::GetPosition), ANIM_HOOKED(0xb4d850, G::GetOrientation), ANIM_HOOKED(0xb4d7e0, G::HasParam),
    ANIM_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraAnimatedController
    ANIM_HOOKED(0xcc2150, A::Delete), ANIM_HOOKED(0xcc2220, A::QueryInterface), ANIM_HOOKED(0xcc2280, A::EnableMessages),
};

void NoteDeletes(shape::DeleteRecorder &deletes, const void *object)
{
    uint32_t own = 0;
    for (int i = 0; i < deletes.Count(); ++i)
        if (deletes.At(i).block == object) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
    drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
    deletes.Release();
}

// The allocator service's allocations and frees while one is alive: the parameter map's nodes come from the service
// (0x10c95d4), whose blocks the delete recorder never sees (the general allocator takes its cores from VirtualAlloc), so
// the generic part's destructor 0xb46130 freeing them is counted here. Both sides' maps call the same cell; the
// fixture's service table is swapped for a copy whose slots 3 and 4 count, then call the slots they replaced.
struct ServiceCalls {
    static inline void *gTable[6];
    static inline void *gPrevious[6];
    static inline uint32_t gAllocations = 0;
    static inline uint32_t gFrees = 0;
    void **service;
    void *saved;
    ServiceCalls() : service(*GameAddress<void **>(0x10c95d4)), saved(*service)
    {
        std::memcpy(gPrevious, saved, sizeof(gPrevious));
        std::memcpy(gTable, saved, sizeof(gTable));
        gTable[3] = reinterpret_cast<void *>(&Allocate);
        gTable[4] = reinterpret_cast<void *>(&Free);
        gAllocations = gFrees = 0;
        *service = gTable;
    }
    ~ServiceCalls() { *service = saved; }
    ServiceCalls(const ServiceCalls &) = delete;
    ServiceCalls &operator=(const ServiceCalls &) = delete;
    static void *__fastcall Allocate(void *self, void *, uint32_t bytes)
    {
        ++gAllocations;
        return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(gPrevious[3])(self, bytes);
    }
    static void __fastcall Free(void *self, void *, void *mem)
    {
        ++gFrees;
        reinterpret_cast<void(__thiscall *)(void *, void *)>(gPrevious[4])(self, mem);
    }
    void Note() const { drawfx::Note("service calls", {gAllocations, gFrees}); }
};

} // namespace

// Every slot of the four program faces once (the image's tables on the original side, ours on ours), then a random
// program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_animated_slots, 0xcc1fa0)
{
    camfx::Scope scope;
    sgfx::CheckSides(ctx, "animated camera controller", 300, &animfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (its
// tables and thunks the image's); on our side each hooked body entry is patched to its adapter, so every slot call and
// every call the bodies make through the object's tables runs ours. Then the program, and the end: the in-place
// destruction or the deleting destructor 0xcc2150 with flag 1.
DIFF_TEST(sg_camera_animated_adapters, 0xcc2220)
{
    camfx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == camfx::gObj; });
    sgfx::CheckSides(ctx, "animated camera controller adapters", 200, &animfx::Build, [&](bool original, std::mt19937 &rng) {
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
        const uint32_t r = vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data());
        deletes.End();
        drawfx::Note("delete answer is the object", uint32_t(r == P(camfx::gObj)));
        NoteDeletes(deletes, camfx::gObj);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0xcc2150 with flag 1 (frees the 0x84 bytes; on our
// side through the hook's adapter, which no table holds; its destructor 0xcc20e0 and the generic part 0xb46130 inside),
// the last Release through the behaviour or the message face, or a factory-made object (Create 0xcc2180, answered as the
// behaviour face) deleted through its template face; its name, parameters, message ids and manager first given values,
// so their own frees and releases run (the parameter nodes' through the allocator service, counted by ServiceCalls).
DIFF_TEST(sg_camera_animated_lifetime, 0xcc2180)
{
    camfx::Scope scope;
    shape::DeleteRecorder deletes; // the test's buffer kept (not the heap's); a factory-made object freed
    deletes.Keep([](void *block) { return block == camfx::gObj; });
    sgfx::CheckSides(ctx, "animated camera controller lifetime", 300, &animfx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const face = static_cast<uint8_t *>(original ? ctx.Original<CreateFn>(0xcc2180)()
                                                                  : static_cast<void *>(Animated::Create()));
            drawfx::Note("created", uint32_t(face != nullptr));
            uint8_t *const object = face - Animated::kBehaviorOffset;
            drawfx::Note("created face table", drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(face))));
            for (unsigned off : {0x00u, 0x04u, 0x5cu, 0x64u, 0x68u, 0x70u, 0x74u, 0x78u, 0x80u})
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x7c));
            deletes.Begin();
            const uint32_t r = vtfaces::CallSlot(object + Animated::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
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
        {
            const ServiceCalls calls;
            deletes.Begin();
            if (path == 0) {
                const uint32_t r = original ? vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data())
                                            : P(A::Delete(Face(kTemplate), nullptr, 1));
                drawfx::Note("delete answer is the object", uint32_t(r == P(camfx::gObj)));
            } else {
                const unsigned face = path == 1 ? kBehavior : kMessage;
                vtfaces::CallSlot(Face(face), 1, 0, nullptr);
                drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
            }
            deletes.End();
            calls.Note();
        }
        NoteDeletes(deletes, camfx::gObj);
        NoteWorld();
        w.manager.Drop();
    });
}
