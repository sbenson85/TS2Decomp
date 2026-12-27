// Differential tests of cTSCameraSmoothSims1Controller (lane 261123q; src/sg/cTSCameraSmoothSims1Controller.h), the Sims
// 1 style camera, against the image: the object built in place by each side's constructor (0xb45b70, most-derived), its
// tables copied with only OnQuery (behaviour slot 4) replaced by a logger (fixture: sg_camera_fx.h, s1fx), then driven
// only through them (the image's on the original side, ours on ours), so every own slot of its seven faces is reached
// the way the game reaches it (Update and OnQuery by their own tests in sg_camera_sims1_motion.cpp). The hooks' adapters, which our tables never hold, are run by sg_camera_sims1_adapters through the image's
// tables. Own slots 11 / 12 are the folded empty body shared_vf_140fe0 (called, never hooked).
#include "sg_camera_fx.h"

#include <limits>

namespace {

using namespace s1fx;
using camfx::Quarter;

const char *const kNames[] = {"", "cam", "Sims1CameraController", "a much longer controller name, past the inline buffer"};
const char *const kParts[] = {"", "head", "Bip01 Spine2", "a part name long enough to leave the string's inline buffer",
                              nullptr};

uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return kS1Events[rng() % 5]->mId;
    default: return rng() % 2 ? 0x777 : rng();
    }
}
uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }
uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }
float CallFloat(void *self, unsigned slot)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, slot))(self, nullptr);
}
// Quarter steps times ten: zoom-sized values around the lists' range.
float Zoom(std::mt19937 &rng) { return 40.0f + Quarter(rng) * 20.0f; }

bool HasZoomLevels() { return Word(0x70) != Word(0x74); }
// The heading index inside the heading list (generic slot 8 reads the list there unchecked).
bool HeadingInList() { return Word(0x1a4) < (Word(0x19c) - Word(0x198)) / 4; }
// ComputePose (own slot 13) with interpolation on and pitch list A not empty reads both pitch lists at the zoom segment's
// indices (up to the last level, 1 with fewer than two) unchecked: the manager gives the pitches with the levels.
bool PitchesCoverLevels()
{
    const uint32_t a = (Word(0x98) - Word(0x94)) / 4, b = (Word(0xa4) - Word(0xa0)) / 4;
    const uint32_t levels = (Word(0x74) - Word(0x70)) / 4, need = levels < 2 ? 1 : levels;
    return !gS1[0x205] || a == 0 || (a >= need && b >= need);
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
                                        S1::kIidMessage2,
                                        S1::kIidSelf,
                                        cITSCameraSmoothSims1Controller::kIid,
                                        0,
                                        0x12345678};
        uint32_t out = 0xc0c0c0c0u;
        const uint32_t iid = rng() % 8 ? iids[rng() % 10] : rng();
        const bool nullOut = rng() % 6 == 0;
        const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
        drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
        return;
    }
    drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, nullptr));
}

// PlaceFromViewer (settings slot 15) reads the zoom levels and both pitch lists one past its level (past the end at the
// last level) and the pitch lists and both zoom curves at it with no size check. For the call, the five lists (levels,
// curves A / B, pitches A / B) are moved into test-owned storage, their entries copied and the entries past them, up to
// one past the last level, drawn quarter steps; the object's own vector words come back after the call. Narrowing: the
// values read past a list's end are not determined by the original (whatever follows the allocation), so the test
// chooses them; the sizes are kept, so every empty() check sees the object's own lists.
struct BorrowedLists {
    static constexpr unsigned kOffsets[5] = {0x70, 0x7c, 0x88, 0x94, 0xa0};
    uint32_t saved[5][3] = {};
    bool active = false;
    explicit BorrowedLists(std::mt19937 &rng)
    {
        const uint32_t levels = (Word(0x74) - Word(0x70)) / 4;
        for (unsigned off : kOffsets)
            if ((Word(off + 4) - Word(off)) / 4 > 15) return;
        if (levels > 15) return;
        active = true;
        for (unsigned k = 0; k < 5; ++k) {
            const unsigned off = kOffsets[k];
            for (unsigned j = 0; j < 3; ++j) saved[k][j] = Word(off + 4 * j);
            const uint32_t size = (saved[k][1] - saved[k][0]) / 4;
            float *const buf = s1w.borrowed[k];
            for (uint32_t i = 0; i < size; ++i) buf[i] = reinterpret_cast<const float *>(uintptr_t(saved[k][0]))[i];
            for (uint32_t i = size; i <= levels; ++i) buf[i] = 40.0f + Quarter(rng) * 20.0f;
            Word(off) = P(buf), Word(off + 4) = P(buf + size), Word(off + 8) = P(buf + size);
        }
    }
    ~BorrowedLists()
    {
        if (!active) return;
        for (unsigned k = 0; k < 5; ++k)
            for (unsigned j = 0; j < 3; ++j) Word(kOffsets[k] + 4 * j) = saved[k][j];
    }
};

// One call of `slot` on `face`, its arguments drawn from `rng`, its answer noted. Release (on any face) only while the
// object keeps a count past the test's own reference.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    void *const self = Face(face);
    uint32_t a[8] = {};
    char ret = 'v';
    unsigned args = 0;
    float *const v = s1w.args;
    auto note = [&](uint32_t r) {
        switch (ret) {
        case 'b': drawfx::Note("answer", uint32_t(uint8_t(r))); break;
        case 'd': drawfx::Note("answer", r); break;
        default: break;
        }
    };
    drawfx::Note("call", {face, slot});
    // (the generic and settings faces are not counted interfaces: their slots 0-2 are their own)
    if (face != kOwn && face != kGeneric && face != kSettings && slot <= 2) return QueryOrCount(rng, self, slot);
    switch (face) {
    case kOwn:
        switch (slot) {
        case 0:
        case 3:
            for (unsigned i = 0; i < 3; ++i) v[i] = Quarter(rng) * 4.0f;
            a[0] = P(v), args = 1;
            break;
        case 1:
            for (unsigned i = 0; i < 4; ++i) v[i] = Quarter(rng);
            a[0] = P(v), args = 1;
            break;
        case 2: a[0] = rng() % 3 ? 0x100 + rng() % 4 : rng(), args = 1, ret = 'b'; break;
        case 4: a[0] = rng(), a[1] = P(v), args = 2; break; // (both unread)
        case 7: // a saved bookmark's zoom is clamped to the levels (read before an empty list: never empty here)
            if (!HasZoomLevels()) return;
            [[fallthrough]];
        case 6: a[0] = rng() % 4 ? rng() % 7 : rng() % 9, args = 1; break;
        case 8: a[0] = rng() % 3 ? P(gS1) : s1m::Other(), args = 1, ret = 'd'; break; // the camera copied from
        case 9: {
            int32_t lower = int32_t(0xc0c0c0c0);
            uint32_t upper = 0xc0c0c0c0u;
            float t = -9.0f;
            uint32_t z = Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f);
            if (HasZoomLevels() && rng() % 3 == 0) { // a zoom exactly on one of the levels
                const auto *levels = reinterpret_cast<const uint32_t *>(uintptr_t(Word(0x70)));
                z = levels[rng() % ((Word(0x74) - Word(0x70)) / 4)];
            }
            vtfaces::CallSlot(self, 9, 4, std::array<uint32_t, 4>{P(&lower), P(&upper), P(&t), z}.data());
            drawfx::Note("zoom segment", {uint32_t(lower), upper, Float(t)});
            return;
        }
        case 10: {
            if (!HasZoomLevels()) return; // the lists are never empty here (the body reads before an empty list)
            // A NaN or infinite zoom now and then: the clamp passes a NaN through (maxss/minss return their second
            // operand), and an infinity lands on a bound.
            const unsigned odd = rng() % 8;
            const float zoom = odd == 0   ? std::numeric_limits<float>::quiet_NaN()
                               : odd == 1 ? std::numeric_limits<float>::infinity()
                               : odd == 2 ? -std::numeric_limits<float>::infinity()
                               : rng() % 4 ? Zoom(rng)
                                           : Quarter(rng) * 100.0f;
            const float r = reinterpret_cast<float(__fastcall *)(void *, void *, float)>(vtfaces::SlotOf(self, 10))(
                self, nullptr, zoom);
            drawfx::Note("clamped", Float(r));
            return;
        }
        case 13: {
            if (!PitchesCoverLevels()) return;
            for (unsigned i = 0; i < 7; ++i) v[i] = -7.0f;
            const uint32_t r = vtfaces::CallSlot(
                self, 13, 4, std::array<uint32_t, 4>{P(v), P(v + 4), Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f), rng() % 2}.data());
            drawfx::Note("pose answer is the orientation", uint32_t(r == P(v + 4)));
            for (unsigned i = 0; i < 7; ++i) drawfx::NoteFloat("pose", v[i]);
            return;
        }
        default: break; // 5 SnapToTargets, 11 / 12 empty
        }
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    case kTarget: // DoMessage
        s1w.message[0] = rng() % 3 ? (rng() % 2 ? S1::kMessageOn : S1::kMessageOff) : rng();
        s1w.message[1] = rng();
        a[0] = P(s1w.message);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
        return;
    case kMessage: { // DoMessage(void *) 0xb46fd0: a cRZMessage2Standard with the game's table, a handled id or another
        static const uint32_t kIds[] = {0x4ca2991e, 0x0ca29915, 0x6d41f7ab, 0xad41f8d8, 0x8ca29985, 0x4ca29940,
                                        0x2ca299bd, 0xaca299bc, 0x2ca298e9, 0x6dd2fa03, 0xcca29895};
        std::memset(s1w.message2, 0, sizeof s1w.message2);
        s1w.message2[0] = P(GameAddress<void>(0xda4064));
        s1w.message2[1] = 1;
        s1w.message2[3] = rng() % 4 ? kIds[rng() % 11] : rng();
        s1w.message2[4] = rng() % 2 ? rng() % 100 : rng();
        a[0] = P(s1w.message2);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
        return;
    }
    case kBehavior:
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), a[3] = rng(), args = 4; break;
        case 4: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), args = 3; break; // the logger (OnQuery's own test: sg_camera_sims1_on_query)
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
    case kGeneric:
        switch (slot) {
        case 0: // Init: the common system's effects manager one of the held fakes, or none
            s1m::s1mw.common.Returns(4, rng() % 3 ? static_cast<const void *>(&s1w.held[rng() % 2]) : nullptr);
            ret = 'b';
            break;
        case 1: ret = 'b'; break;
        case 2: {
            const unsigned k = rng() % 3;
            a[0] = k == 2 ? 0 : P(&camfx::w.managers[k]), args = 1;
            break;
        }
        case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
        case 5: // EnableMessages: the flag (a byte: the rest of the word junk sometimes), the viewer node or none
            a[0] = rng() % 3 ? rng() % 2 : (rng() & ~0xffu) | rng() % 2, a[1] = s1c::Viewer(rng), args = 2;
            break;
        case 9: // Update: not here. This world has no frame (the managers only counted, the levels, headings and pitch
                // lists any, the marker a shape node with unsettled slots) and Update reads them unchecked; its own test
                // (sg_camera_sims1_update, the hook's adapter included) runs it over a camera in use.
            return;
        case 8: // a scene node (the heading list read at the index unchecked: only with the index inside it), or none
            a[0] = HeadingInList() && rng() % 4 ? s1m::Node() : 0, args = 1;
            break;
        case 10: a[0] = s1m::OStream(), args = 1, ret = 'b'; break; // the saved state's stream
        case 11: // a saved state in the old format (the heading list and curve B read unchecked: only with headings, and
                 // with curve B whenever curve A)
            if (Word(0x19c) == Word(0x198) || (Word(0x80) != Word(0x7c) && Word(0x8c) == Word(0x88))) return;
            s1m::s1mw.inputCount = s1m::s1mw.inputAt = 0;
            s1m::Input(rng() % 3);
            s1m::Input(uint32_t(int32_t(rng() % 9) - 2));
            s1m::Input(uint32_t(int32_t(rng() % 15) - 5));
            for (unsigned i = 0; i < 4; ++i) s1m::Input(Float(Quarter(rng) * 4.0f));
            a[0] = s1m::IStream(), args = 1, ret = 'b';
            break;
        case 4: a[0] = s1c::Source(), args = 1; break; // CopyParams: the drawn parameter block
        case 6: a[0] = rng() % 2 ? rng() : P(camfx::gData), args = 1; break; // unread
        case 13: a[0] = P(&camfx::w.bindings), args = 1; break; // RegisterBindings: the input device map (used unchecked)
        case 12: {
            const uint32_t r = vtfaces::CallSlot(self, 12, 0, a);
            sgfx::NoteText("get name", reinterpret_cast<const char *>(uintptr_t(r)));
            return;
        }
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
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    default: break; // the settings face
    }
    switch (slot) {
    case 0:
    case 1: a[0] = rng() % 2, args = 1; break;
    case 16:
    case 17: ret = 'b'; break;
    case 2: {
        const unsigned k = rng() % 3;
        a[0] = k == 2 ? 0 : P(&s1w.follow[k]);
        a[1] = P(kParts[rng() % 5]);
        a[2] = rng() % 2 ? rng() % 4 : rng();
        args = 3;
        break;
    }
    case 3:
        for (unsigned i = 0; i < 3; ++i) v[i] = Quarter(rng) * 4.0f;
        a[0] = P(v), args = 1;
        break;
    case 4:
    case 6: a[0] = List(rng() % 4), a[1] = List(rng() % 4), args = 2; break;
    case 7: a[0] = List(rng() % 4), a[1] = List(3), args = 2; break; // the second read by the first's index
    case 5: a[0] = rng() % 4 ? uint32_t(int32_t(rng() % 9) - 2) : rng(), args = 1; break;
    case 8:
    case 9: a[0] = Float(Quarter(rng) * 8.0f), args = 1; break;
    case 10: a[0] = List(rng() % 4), args = 1; break;
    case 11: a[0] = rng() % 4 ? uint32_t(int32_t(rng() % 81) - 40) : camfx::FarIndex(rng), args = 1; break;
    case 12:
    case 13: a[0] = rng() % 4 ? rng() % 12 : rng(), args = 1; break;
    case 14:
        for (unsigned i = 0; i < 4; ++i) a[i] = Float(Quarter(rng));
        args = 4;
        break;
    case 15: { // PlaceFromViewer: the viewer-ref node (used unchecked), with zoom levels (the search runs off none)
        if (!HasZoomLevels()) return;
        s1c::DrawView(rng);
        a[0] = P(&s1c::s1cw.viewerRef), args = 1;
        BorrowedLists borrowed(rng);
        if (!borrowed.active) return;
        vtfaces::CallSlot(self, 15, args, a);
        return;
    }
    case 28: // SetPose: the viewer node (524, its local transform zeros) or none, a position and an orientation
        for (unsigned i = 0; i < 8; ++i) v[i] = Quarter(rng) * 4.0f;
        a[0] = rng() % 2 ? s1m::Viewer() : 0u, a[1] = P(v), a[2] = P(v + 4), args = 3;
        break;
    case 19: {
        float nearest = -7.0f, farthest = -7.0f;
        const uint32_t r = vtfaces::CallSlot(self, 19, 2, std::array<uint32_t, 2>{P(&nearest), P(&farthest)}.data());
        drawfx::Note("zoom range", {uint32_t(uint8_t(r)), Float(nearest), Float(farthest)});
        return;
    }
    case 20: ret = 'd'; break;
    case 21:
    case 22: {
        uint32_t out[5] = {0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u};
        const uint32_t r = vtfaces::CallSlot(self, slot, 1, std::array<uint32_t, 1>{P(out + 1)}.data());
        drawfx::Note("point", {uint32_t(r == P(out + 1)), out[0], out[1], out[2], out[3], out[4]});
        return;
    }
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 18: drawfx::Note("float", Float(CallFloat(self, slot))); return;
    case 29: drawfx::Note("bookmark", drawfx::Norm(vtfaces::CallSlot(self, 29, 0, nullptr))); return;
    case 30: // restores the bookmark: its zoom clamped to the levels (never empty here)
        if (!HasZoomLevels()) return;
        for (unsigned i = 0; i < 16; ++i) v[i] = Quarter(rng) * 3.0f;
        a[0] = P(v), args = 1;
        break;
    default: break;
    }
    note(vtfaces::CallSlot(self, slot, args, a));
}

// The object's end: the manager dropped (its connections released while the object lives), then the object destroyed
// in place (the template face's deleting destructor, flag 0).
void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

// The smoothers mid-move, as the game leaves them between frames (a target set after the start, the current value not
// there yet): each float smoother's target, and the point's, planted apart from its current value on half the seeds.
void PlantSmoothers(std::mt19937 &rng)
{
    for (unsigned off : {0xb8u, 0xd4u, 0xf0u, 0x10cu, 0x128u, 0x144u})
        if (rng() % 2) Word(off + 0x10) = Float(Zoom(rng) + 0.5f);
    if (rng() % 2)
        for (unsigned i = 0; i < 3; ++i) Word(0x160 + 0x18 + 4 * i) = Float(Quarter(rng) * 4.0f + 0.5f);
}

constexpr unsigned kProgramFaces[] = {kOwn, kTarget, kBehavior, kGeneric, kMessage, kSettings};

// The test's reference, every slot of the six program faces once (the template face's only slot is the end), then a
// random program of 10-39 calls: the object's state (and in the program the world's counts) after each call.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantReferences(rng);
    PlantSmoothers(rng);
    for (unsigned face : kProgramFaces)
        for (unsigned slot = 0; slot < kFaceSlots[face]; ++slot) {
            CallOne(rng, face, slot);
            NoteObject();
        }
    PlantSmoothers(rng); // again: the walk's SnapToTargets (own slot 5) brought them all to their targets
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned face = kProgramFaces[rng() % 6];
        CallOne(rng, face, rng() % kFaceSlots[face]);
        NoteObject();
        NoteWorld();
    }
}

using A = cTSCameraSmoothSims1ControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

// The hooked entries whose bodies the image's tables and thunks reach, each with our adapter: the generic controller's
// (src/hook/tables/cTSCameraGenericController.cpp; the Sims 1 tables hold several of them) and this class's
// (src/hook/tables/cTSCameraSmoothSims1Controller.cpp). Not the constructors (the test builds with the image's), Create
// and ClassId (the lifetime test), nor the registries 0xb49da0 / 0xb49e80 (stood in on both sides by the fixture;
// their own tests) and RegisterEvents 0xb45960.
struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define S1_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
const HookedEntry kHooked[] = {
    // cTSCameraGenericController
    S1_HOOKED(0xb4d480, G::Delete), S1_HOOKED(0xb4dad0, G::SetOrientation), S1_HOOKED(0xb4d570, G::AddMessageId),
    S1_HOOKED(0xb4d880, G::QueryInterface), S1_HOOKED(0xb4d5a0, G::GetEventAttribute), S1_HOOKED(0xb49f70, G::Release),
    S1_HOOKED(0xb480c0, G::OnEvent), S1_HOOKED(0xb4ab50, G::NotifyListeners), S1_HOOKED(0xb47ec0, G::AskListeners),
    S1_HOOKED(0xb46dd0, G::Connect), S1_HOOKED(0xb46f60, G::Disconnect), S1_HOOKED(0xb49a40, G::GetEventCount),
    S1_HOOKED(0xb46720, G::GetEventIds), S1_HOOKED(0xb46e10, G::GetEventManager), S1_HOOKED(0xb4db50, G::Shutdown),
    S1_HOOKED(0xb4da80, G::SetManager), S1_HOOKED(0xb4dac0, G::SetName), S1_HOOKED(0xb4d9d0, G::CopyParams),
    S1_HOOKED(0xb4d950, G::EnableMessages), S1_HOOKED(0xb4d910, G::Reset), S1_HOOKED(0xb4dbb0, G::Update),
    S1_HOOKED(0xb4d6b0, G::RegisterBindings), S1_HOOKED(0xb4db90, G::GetPosition), S1_HOOKED(0xb4d850, G::GetOrientation),
    S1_HOOKED(0xb4d7e0, G::HasParam), S1_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothSims1Controller
    S1_HOOKED(0x35a340, A::Delete), S1_HOOKED(0xb49d00, A::QueryInterface), S1_HOOKED(0xb466f0, A::AddRef),
    S1_HOOKED(0xb49fe0, A::Release), S1_HOOKED(0xb46fa0, A::DoMessage), S1_HOOKED(0xb49310, A::GenericRegistry),
    S1_HOOKED(0xb46990, A::GetEventIds), S1_HOOKED(0xb46c10, A::TemplateGetEventAttribute),
    S1_HOOKED(0xb46cf0, A::GetEventAttribute), S1_HOOKED(0xb49a90, A::GetEventCount),
    S1_HOOKED(0xb4aeb0, A::SetTargetPoint), S1_HOOKED(0xb4bc60, A::SnapToTargets), S1_HOOKED(0xb4d1c0, A::ZoomSegment),
    S1_HOOKED(0xb46e90, A::ClampToZoomRange), S1_HOOKED(0xb4bbe0, A::Shutdown), S1_HOOKED(0xb4b730, A::UnidentifiedSlot6),
    S1_HOOKED(0xb475a0, A::FieldOfView), S1_HOOKED(0xb4bb20, A::SetFollowEnabled),
    S1_HOOKED(0xb4aea0, A::SetInterpolationEnabled), S1_HOOKED(0xb4b960, A::SetFollowTarget),
    S1_HOOKED(0xb4bb00, A::SetFollowOffset), S1_HOOKED(0xb4bbb0, A::SetZoomLevels), S1_HOOKED(0xb4b600, A::SetZoomLevel),
    S1_HOOKED(0xb4b580, A::SetZoomCurves), S1_HOOKED(0xb4b810, A::SetZoomPitches), S1_HOOKED(0xb4bb50, A::SetPitchSlope),
    S1_HOOKED(0xb4bb70, A::SetZoomScale), S1_HOOKED(0xb4b800, A::SetHeadings), S1_HOOKED(0xb4b5b0, A::SetHeadingIndex),
    S1_HOOKED(0xb4bb90, A::SetSmoothing), S1_HOOKED(0xb4b950, A::SetMoveSmoothing), S1_HOOKED(0xb4b640, A::SetZoomRamp),
    S1_HOOKED(0xb4bcd0, A::GetFollowEnabled), S1_HOOKED(0xb46710, A::GetInterpolationEnabled),
    S1_HOOKED(0xb4d140, A::GetZoomFraction), S1_HOOKED(0xb4d250, A::GetZoomRange),
    S1_HOOKED(0xb49ae0, A::GetZoomLevelCount), S1_HOOKED(0xb46f30, A::GetTargetPoint),
    S1_HOOKED(0xb46f00, A::GetCurrentPoint), S1_HOOKED(0xb46f20, A::GetMoveTarget), S1_HOOKED(0xb46ee0, A::GetMoveCurrent),
    S1_HOOKED(0xb46ec0, A::GetZoomCurrent), S1_HOOKED(0xb46ef0, A::GetNearClip),
    S1_HOOKED(0xb46ed0, A::GetFarClip), S1_HOOKED(0xb48090, A::CaptureCurrentBookmark),
    S1_HOOKED(0xb4b900, A::RestoreBookmarkFrom),
    // (lane 261123u: src/sg/cTSCameraSmoothSims1Motion.cpp)
    S1_HOOKED(0xb4cd90, A::StepPointByVelocity), S1_HOOKED(0xb4a920, A::CaptureBookmark),
    S1_HOOKED(0xb4a760, A::RestoreBookmark), S1_HOOKED(0xb49af0, A::PlaceOnScene), S1_HOOKED(0xb4aa40, A::SaveState),
    S1_HOOKED(0xb4bce0, A::SetPose), S1_HOOKED(0xb4a000, A::Reset),
    S1_HOOKED(0xb46fd0, A::DoMessage2), S1_HOOKED(0xb4aef0, A::CopyParams), S1_HOOKED(0xb4ac70, A::EnableMessages),
    S1_HOOKED(0xb475b0, A::RegisterBindings), S1_HOOKED(0xb495b0, A::PlaceFromViewer),
    // (lane 261124f; the program reaches neither: Update has no frame here, OnQuery is the logger)
    S1_HOOKED(0xb4c1b0, A::Update), S1_HOOKED(0xb48110, A::OnQuery),
};

// The frees of one deleting call: the object's own (its index and size) and how many there were.
void NoteDeletes(shape::DeleteRecorder &deletes, const void *object)
{
    uint32_t own = 0;
    for (int i = 0; i < deletes.Count(); ++i)
        if (deletes.At(i).block == object) drawfx::Note("deleted", {uint32_t(i), deletes.At(i).size}), ++own;
    drawfx::Note("deletes", {uint32_t(deletes.Count()), own});
    deletes.Release();
}

} // namespace

// Every own slot of the six program faces once (the image's tables on the original side, ours on ours, each copy with
// OnQuery logged), then a random program of them: the object's state and the world's counts after each.
DIFF_TEST(sg_camera_sims1_slots, 0xb45b70)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 camera controller", 200, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables(true);
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor, so it
// carries the image's tables and thunks; on our side each hooked body entry is patched to its adapter (what the hook
// tables install), so every slot call, and every call the bodies make through the object's tables, runs ours. Then the
// slots test's program, and the end: the in-place destruction or the deleting destructor with flag 1.
DIFF_TEST(sg_camera_sims1_adapters, 0xb4bb20)
{
    s1fx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gS1; });
    sgfx::CheckSides(ctx, "sims 1 camera controller adapters", 150, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, true);
        std::vector<std::unique_ptr<shape::CodePatch>> hooks;
        if (!original)
            for (const HookedEntry &h : kHooked) hooks.push_back(std::make_unique<shape::CodePatch>(h.rva, h.adapter));
        InstallTables(true);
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
        drawfx::Note("delete answer is the object", uint32_t(r == P(gS1)));
        NoteDeletes(deletes, gS1);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0x35a340 with flag 1 (frees the 0x47c bytes; on
// our side through the hook's adapter, which no table holds), the last Release through the behaviour or the message
// target face, or a factory-made object (Create 0xb48000) deleted through its template face; the members first given
// values and references, so their own frees and releases run. The class id too.
DIFF_TEST(sg_camera_sims1_lifetime, 0x35a340)
{
    s1fx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gS1; });
    sgfx::CheckSides(ctx, "sims 1 camera controller lifetime", 200, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        drawfx::Note("class id", original ? ctx.Original<uint32_t(__cdecl *)()>(0xb48080)() : S1::ClassId());
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = nGZEvent::cIAbstractBehavior *(__cdecl *)();
            uint8_t *const behavior =
                reinterpret_cast<uint8_t *>(original ? ctx.Original<CreateFn>(0xb48000)() : S1::Create());
            uint8_t *const object = behavior - S1::kBehaviorOffset;
            drawfx::Note("created", uint32_t(behavior != nullptr));
            for (unsigned off : {0x00u, 0x04u, 0x58u, 0x44cu, 0x454u, 0x458u, 0x460u, 0x464u, 0x468u, 0x474u, 0x478u})
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x46c));
            deletes.Begin();
            const uint32_t r =
                vtfaces::CallSlot(object + S1::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
            deletes.End();
            drawfx::Note("delete answer is the object", uint32_t(r == P(object)));
            NoteDeletes(deletes, object);
            NoteWorld();
            return;
        }
        Construct(ctx, original);
        InstallTables(true);
        PlantReferences(rng);
        const unsigned setup = rng() % 8;
        for (unsigned k = 0; k < setup; ++k) {
            static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 3}, {kOwn, 2},       {kSettings, 2},
                                               {kSettings, 4}, {kSettings, 6}, {kSettings, 10}, {kSettings, 14}};
            const auto &p = picks[rng() % 8];
            CallOne(rng, p[0], p[1]);
        }
        NoteObject();
        deletes.Begin();
        if (path == 0) {
            // The hooked entry itself: our table's slot holds the compiler's deleting destructor, so our side calls
            // the hook's adapter (what the game reaches at 0x35a340) and the original side the image's body.
            const uint32_t r = original ? vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data())
                                        : P(A::Delete(Face(kTemplate), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gS1)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kTarget;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gS1);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
