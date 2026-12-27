// Differential tests of nTSSG::cCameraNeighborhood (lane 261124o; src/sg/cCameraNeighborhood.h), the neighbourhood
// view's camera, against the image: the object built in place by each side's constructor (0x35ab10, most-derived), its
// tables copied, then driven only through them (the image's on the original side, ours on ours), so every own slot of
// its seven faces is reached the way the game reaches it. The world is livefx's plus the neighbourhood and its terrain
// (fixture: sg_camera_fx.h, hoodfx), with the Sims 1 controller's OnQuery and Update stood in on both sides (verified on
// their own). sg_camera_neighborhood_adapters runs the hooks' adapters through the image's tables;
// sg_camera_neighborhood_lifetime the deleting destructor, the releases and the factory.
//
// Narrowings (what the original does not ensure, chosen by the test): the float before the zoom levels and the floats
// past the five zoom lists' ends are drawn (hoodfx's FrontedLists; the original reads whatever the heap holds there);
// the manager always set (SetTargetPoint 0x35b8c0 and the hand-over in 0x35b080 use it unchecked; the camera manager
// sets it before any use); the neighbourhood always there (0x35b510 and message 0xb6 read it unchecked) and message 0xb6
// only with the terrain there (read unchecked: the game sends it once the neighbourhood is loaded); own slot 14 called
// with the terrain and a level inside the levels (or 0), as its only callers do; PlaceFromViewer (settings 15) and
// settings 30 only with zoom levels (as sg_camera_live.cpp); the saved-state stream's guards as sg_camera_sims1.cpp.
#include "sg_camera_fx.h"

namespace {

using namespace hoodfx;
using camfx::Quarter;
using s1fx::List;
using s1fx::S1;
using s1fx::s1w;

const char *const kNames[] = {"", "cam", "NeighborhoodCameraController", "a much longer controller name, past the inline buffer"};
const char *const kParts[] = {"", "head", "Bip01 Spine2", "a part name long enough to leave the string's inline buffer",
                              nullptr};

uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return s1fx::kS1Events[rng() % 5]->mId;
    case 4: return rng() % 2 ? Hood::kEventRotateA : Hood::kEventRotateB;
    default: return rng() % 2 ? 0x777 : rng();
    }
}
uint32_t Listener(std::mt19937 &rng) { return P(&camfx::w.listeners[rng() % 3]); }
uint32_t Float(float f) { return std::bit_cast<uint32_t>(f); }
float CallFloat(void *self, unsigned slot)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, slot))(self, nullptr);
}
float Zoom(std::mt19937 &rng) { return 40.0f + Quarter(rng) * 20.0f; }

uint32_t Levels() { return (Word(0x74) - Word(0x70)) / 4; }
bool HasZoomLevels() { return Levels() != 0; }
bool HeadingInList() { return Word(0x1a4) < (Word(0x19c) - Word(0x198)) / 4; }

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
        // (0x359490 writes the message face to `out` unchecked for its own iid: a null out only for the others)
        const bool nullOut = rng() % 6 == 0 && iid != S1::kIidMessage2;
        const uint32_t r = vtfaces::CallSlot(self, 0, 2, std::array<uint32_t, 2>{iid, nullOut ? 0 : P(&out)}.data());
        drawfx::Note("query", {iid, uint32_t(uint8_t(r)), drawfx::Norm(out)});
        return;
    }
    drawfx::Note("count", vtfaces::CallSlot(self, slot, 0, nullptr));
}

// DoMessage(void *) 0x35b080 with a cRZMessage2Standard (the game's table) of type `id`.
void SendMessage2(std::mt19937 &rng, uint32_t id)
{
    std::memset(s1w.message2, 0, sizeof s1w.message2);
    s1w.message2[0] = P(GameAddress<void>(0xda4064));
    s1w.message2[1] = 1;
    s1w.message2[2] = rng() % 4 ? (rng() % 2) << 1 : rng() & 0xff; // the flags byte (bit 1: data1 set)
    s1w.message2[3] = id;
    s1w.message2[4] = rng() % 2 ? rng() % 3 : rng();
    s1w.message2[5] = rng() % 2 ? rng() % 3 : rng();
    const uint32_t r = vtfaces::CallSlot(Face(kMessage), 3, 1, std::array<uint32_t, 1>{P(s1w.message2)}.data());
    drawfx::Note("answer", uint32_t(uint8_t(r)));
    drawfx::Note("message after", {s1w.message2[3], s1w.message2[4], s1w.message2[5]}); // its type put back
}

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
    if (face != kOwn && face != kGeneric && face != kSettings && slot <= 2) return QueryOrCount(rng, self, slot);
    switch (face) {
    case kOwn:
        switch (slot) {
        case 0:
        case 3:
            for (unsigned i = 0; i < 3; ++i) v[i] = Quarter(rng) * 8.0f;
            // SetTargetPoint's clamp (slot 3) on a NaN coordinate now and then (the ordered max keeps the bound)
            if (slot == 3 && rng() % 8 == 0) v[rng() % 2] = std::numeric_limits<float>::quiet_NaN();
            a[0] = P(v), args = 1;
            break;
        case 1:
            for (unsigned i = 0; i < 4; ++i) v[i] = Quarter(rng);
            a[0] = P(v), args = 1;
            break;
        case 2: a[0] = rng() % 3 ? 0x100 + rng() % 4 : rng(), args = 1, ret = 'b'; break;
        case 4: // the velocity planted (as the Sims 1 controller's Update leaves it): mostly a step, now and then none
            if (rng() % 4) {
                const unsigned kind = rng() % 6;
                for (unsigned i = 0; i < 3; ++i)
                    Word(0x1a8 + 4 * i) = Float(kind == 0 ? 0.0f : kind == 1 ? 0.0004f : Quarter(rng) * 0.25f);
            }
            a[0] = rng(), a[1] = P(v), args = 2;
            break;
        case 6:
        case 7: a[0] = rng() % 4 ? rng() % 7 : rng() % 9, args = 1; break;
        case 8: a[0] = rng() % 3 ? P(gHood) : s1m::Other(), args = 1, ret = 'd'; break;
        case 9: {
            int32_t lower = int32_t(0xc0c0c0c0);
            uint32_t upper = 0xc0c0c0c0u;
            float t = -9.0f;
            uint32_t z = Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f);
            if (HasZoomLevels() && rng() % 3 == 0)
                z = reinterpret_cast<const uint32_t *>(uintptr_t(Word(0x70)))[rng() % Levels()];
            vtfaces::CallSlot(self, 9, 4, std::array<uint32_t, 4>{P(&lower), P(&upper), P(&t), z}.data());
            drawfx::Note("zoom segment", {uint32_t(lower), upper, Float(t)});
            return;
        }
        case 10: {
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
        case 11: // the heading moving on half the calls (its target off the current value)
            if (rng() % 2) Word(0xc8) = Float(std::bit_cast<float>(Word(0xc4)) + Quarter(rng));
            break;
        case 13: {
            for (unsigned i = 0; i < 7; ++i) v[i] = -7.0f;
            const uint32_t r = vtfaces::CallSlot(
                self, 13, 4,
                std::array<uint32_t, 4>{P(v), P(v + 4), Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f), rng() % 2}
                    .data());
            drawfx::Note("pose answer is the orientation", uint32_t(r == P(v + 4)));
            for (unsigned i = 0; i < 7; ++i) drawfx::NoteFloat("pose", v[i]);
            return;
        }
        case 14: // IsBelowClearance: the terrain and a level inside the levels (or 0), as its callers pass them
            a[0] = HasZoomLevels() ? rng() % Levels() : 0u, a[1] = P(&hw.terrain), args = 2, ret = 'b';
            break;
        default: break; // 5 SnapToTargets, 12 empty
        }
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    case kTarget: // the Sims 1 DoMessage (cGZMessage)
        s1w.message[0] = rng() % 3 ? (rng() % 2 ? S1::kMessageOn : S1::kMessageOff) : rng();
        s1w.message[1] = rng();
        a[0] = P(s1w.message);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
        return;
    case kMessage: { // DoMessage(void *) 0x35b080: a neighbourhood id, a Sims 1 one, another
        static const uint32_t kIds[] = {Hood::kMessageHoodLoaded, Hood::kMessageHandOver, Hood::kMessageRotateLeft,
                                        Hood::kMessageRotateRight, 0x6d41f7ab, 0xad41f8d8, 0x8ca29985, 0x4ca29940,
                                        0x2ca299bd, 0x0c9c6d39};
        uint32_t id = rng() % 6 ? kIds[rng() % 10] : rng();
        // (0xb6 reads the terrain unchecked: only with one)
        if (id == Hood::kMessageHoodLoaded && !hw.terrainPresent) id = 0x2ca299bd;
        SendMessage2(rng, id);
        return;
    }
    case kBehavior:
        switch (slot) {
        case 3: a[0] = Event(rng), a[1] = rng(), a[2] = P(camfx::gData), a[3] = rng(), args = 4; break;
        case 4: a[0] = Event(rng), a[1] = rng(), a[2] = rng() % 3 ? P(camfx::gData) : 0u, args = 3, ret = 'b'; break;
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
        note(vtfaces::CallSlot(self, slot, args, a));
        return;
    case kGeneric:
        switch (slot) {
        case 0:
            s1m::s1mw.common.Returns(4, rng() % 3 ? static_cast<const void *>(&s1w.held[rng() % 2]) : nullptr);
            ret = 'b';
            break;
        case 1: ret = 'b'; break;
        case 2: a[0] = P(&lw.manager), args = 1; break; // (the manager: always one)
        case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
        case 5: // EnableMessages: the flag (a byte), the viewer node or none
            a[0] = rng() % 3 ? rng() % 2 : (rng() & ~0xffu) | rng() % 2, a[1] = s1c::Viewer(rng), args = 2;
            break;
        case 9: a[0] = rng() % 3 ? rng() % 100 : rng(), a[1] = s1c::Viewer(rng), args = 2; break; // Update (stood in)
        case 8: a[0] = HeadingInList() && rng() % 4 ? s1m::Node() : 0, args = 1; break;
        case 10: a[0] = s1m::OStream(), args = 1, ret = 'b'; break;
        case 11:
            if (Word(0x19c) == Word(0x198) || (Word(0x80) != Word(0x7c) && Word(0x8c) == Word(0x88))) return;
            s1m::s1mw.inputCount = s1m::s1mw.inputAt = 0;
            s1m::Input(rng() % 3);
            s1m::Input(uint32_t(int32_t(rng() % 9) - 2));
            s1m::Input(uint32_t(int32_t(rng() % 15) - 5));
            for (unsigned i = 0; i < 4; ++i) s1m::Input(Float(Quarter(rng) * 4.0f));
            a[0] = s1m::IStream(), args = 1, ret = 'b';
            break;
        case 4: a[0] = s1c::Source(), args = 1; break;
        case 6: a[0] = rng() % 2 ? rng() : P(camfx::gData), args = 1; break;
        case 13: a[0] = P(&camfx::w.bindings), args = 1; break;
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
    case 7: a[0] = List(rng() % 4), a[1] = List(3), args = 2; break;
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
    case 15: // PlaceFromViewer: with levels (its search runs off none)
        if (!HasZoomLevels()) return;
        s1c::DrawView(rng);
        a[0] = P(&s1c::s1cw.viewerRef), args = 1;
        break;
    case 28:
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
    case 30:
        if (!HasZoomLevels()) return;
        for (unsigned i = 0; i < 16; ++i) v[i] = Quarter(rng) * 3.0f;
        a[0] = P(v), args = 1;
        break;
    default: break;
    }
    note(vtfaces::CallSlot(self, slot, args, a));
}

// The resolved object and the held references planted (each counted once: the planted reference).
void PlantReferences(std::mt19937 &rng)
{
    if (rng() % 4) Word(0x1c0) = P(&s1w.resolved), ++s1w.resolved.refs;
    if (rng() % 2) Word(0x188) = P(&s1w.held[0]), ++s1w.held[0].refs;
    if (rng() % 2) Word(0x440) = P(&s1w.held[1]), ++s1w.held[1].refs;
}

void PlantSmoothers(std::mt19937 &rng)
{
    for (unsigned off : {0xb8u, 0xd4u, 0xf0u, 0x10cu, 0x128u, 0x144u})
        if (rng() % 2) Word(off + 0x10) = Float(Zoom(rng) + 0.5f);
    if (rng() % 2)
        for (unsigned i = 0; i < 3; ++i) Word(0x160 + 0x18 + 4 * i) = Float(Quarter(rng) * 4.0f + 0.5f);
}

// The neighbourhood loaded (message 0xb6, with the terrain), on half the calls over a placed camera (as LoadState
// leaves it).
void HoodLoaded(std::mt19937 &rng)
{
    if (!hw.terrainPresent) return;
    if (rng() % 2) gHood[0x204] = 1;
    drawfx::Note("hood loaded", uint32_t(gHood[0x204]));
    SendMessage2(rng, Hood::kMessageHoodLoaded);
    NoteObject();
}

// The object's end: the manager dropped, then the object destroyed in place (the template face's deleting destructor,
// flag 0; the lists' own words back first).
void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

// IsBelowClearance (own slot 14) at level 0 with the clearance (+0x454) `c`, the terrain flat at `height`.
bool BelowWith(float c, float height)
{
    Word(0x454) = Float(c);
    hw.flat = true, hw.flatHeight = height;
    const uint32_t r = vtfaces::CallSlot(Face(kOwn), 14, 2, std::array<uint32_t, 2>{0, P(&hw.terrain)}.data());
    hw.flat = false;
    return uint8_t(r) != 0;
}

// The upper height clamp (10000), which no random view reaches: on flat ground at 0 (as the terrain's GetHeightAt
// answers on level ground) the clearance bisected to where the view's point turns below it (the point's height), then
// the ground put at 20000 (clamped to 10000) with the clearance half a unit past the point's height less 10000. Each
// step noted; skipped when the ends don't bracket (a NaN point). The clearance put back after.
void ClampProbe()
{
    const uint32_t saved = Word(0x454);
    float lo = -1.0e6f, hi = 1.0e6f;
    const bool loBelow = BelowWith(lo, 0.0f), hiBelow = BelowWith(hi, 0.0f);
    drawfx::Note("probe ends", {uint32_t(loBelow), uint32_t(hiBelow)});
    if (!loBelow && hiBelow) {
        for (unsigned k = 0; k < 64; ++k) {
            const float mid = lo + (hi - lo) * 0.5f;
            if (mid == lo || mid == hi) break;
            (BelowWith(mid, 0.0f) ? hi : lo) = mid;
        }
        drawfx::Note("probe bracket", {Float(lo), Float(hi)});
        drawfx::Note("below at the upper clamp", uint32_t(BelowWith(hi - 9999.5f, 20000.0f)));
    }
    Word(0x454) = saved;
}

constexpr unsigned kProgramFaces[] ={kOwn, kTarget, kBehavior, kGeneric, kMessage, kSettings};
constexpr unsigned kProgramSlots[] = {15, 4, 15, 19, 4, 31};

// The test's reference, the lists fronted, the manager, on most seeds the neighbourhood loaded, every slot of the
// program faces once, the neighbourhood loaded again and EnableMessages (bookmark 0 captured first on half the seeds, so
// the restore it may run has one), then a random program of 10-39 calls: the object's state (and in the program the
// world's counts) after each. Then the clamp and the clearance at every level.
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    Front();
    PlantReferences(rng);
    PlantSmoothers(rng);
    SetManager();
    if (rng() % 4) HoodLoaded(rng);
    for (unsigned k = 0; k < 6; ++k)
        for (unsigned slot = 0; slot < kProgramSlots[k]; ++slot) {
            CallOne(rng, kProgramFaces[k], slot);
            NoteObject();
        }
    if (rng() % 2) vtfaces::CallSlot(Face(kOwn), 6, 1, std::array<uint32_t, 1>{0}.data());
    HoodLoaded(rng);
    CallOne(rng, kGeneric, 5);
    NoteObject();
    PlantSmoothers(rng);
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned pick = rng() % 6;
        CallOne(rng, kProgramFaces[pick], rng() % kProgramSlots[pick]);
        NoteObject();
        NoteWorld();
    }
    for (uint32_t level = 0; level < Levels(); ++level) {
        const uint32_t r = vtfaces::CallSlot(Face(kOwn), 14, 2, std::array<uint32_t, 2>{level, P(&hw.terrain)}.data());
        drawfx::Note("below at level", {level, uint32_t(uint8_t(r))});
    }
    if (Levels() > 0) ClampProbe();
    for (float zoom : {0.0f, 45.0f, 1000.0f, std::numeric_limits<float>::quiet_NaN()}) {
        const float r = reinterpret_cast<float(__fastcall *)(void *, void *, float)>(vtfaces::SlotOf(Face(kOwn), 10))(
            Face(kOwn), nullptr, zoom);
        drawfx::Note("clamped at", {Float(zoom), Float(r)});
    }
    NoteObject();
}

using H = cCameraNeighborhoodAdapters;
using A = cTSCameraSmoothSims1ControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

// The hooked entries the image's tables and thunks reach, each with our adapter: this class's
// (src/hook/tables/cCameraNeighborhood.cpp), the Sims 1 controller's and the generic controller's its tables hold. Not
// the constructors (the test builds with the image's), Create (the lifetime test), the registries and RegisterEvents (as
// sg_camera_sims1.cpp), nor the Sims 1 OnQuery 0xb48110 and Update 0xb4c1b0 (stood in).
struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define HOOD_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
const HookedEntry kHooked[] = {
    // nTSSG::cCameraNeighborhood
    HOOD_HOOKED(0x35ade0, H::Delete), HOOD_HOOKED(0x35b8c0, H::SetTargetPoint),
    HOOD_HOOKED(0x35bb80, H::StepPointByVelocity), HOOD_HOOKED(0x35ae70, H::ClampToZoomRange),
    HOOD_HOOKED(0x35af50, H::UnidentifiedSlot11), HOOD_HOOKED(0x35b510, H::IsBelowClearance), HOOD_HOOKED(0x35b400, H::OnQuery),
    HOOD_HOOKED(0x35b080, H::DoMessage2), HOOD_HOOKED(0x35b4b0, H::Init), HOOD_HOOKED(0x35bb00, H::Shutdown),
    HOOD_HOOKED(0x35b870, H::EnableMessages),
    // nTSSG::cCameraLive's bodies the class's tables share
    HOOD_HOOKED(0x359490, cCameraLiveAdapters::QueryInterface), HOOD_HOOKED(0x358a50, cCameraLiveAdapters::RegisterBindings),
    // cTSCameraGenericController
    HOOD_HOOKED(0xb4d480, G::Delete), HOOD_HOOKED(0xb4dad0, G::SetOrientation), HOOD_HOOKED(0xb4d570, G::AddMessageId),
    HOOD_HOOKED(0xb4d880, G::QueryInterface), HOOD_HOOKED(0xb4d5a0, G::GetEventAttribute),
    HOOD_HOOKED(0xb49f70, G::Release), HOOD_HOOKED(0xb480c0, G::OnEvent), HOOD_HOOKED(0xb4ab50, G::NotifyListeners),
    HOOD_HOOKED(0xb47ec0, G::AskListeners), HOOD_HOOKED(0xb46dd0, G::Connect), HOOD_HOOKED(0xb46f60, G::Disconnect),
    HOOD_HOOKED(0xb49a40, G::GetEventCount), HOOD_HOOKED(0xb46720, G::GetEventIds),
    HOOD_HOOKED(0xb46e10, G::GetEventManager), HOOD_HOOKED(0xb4db50, G::Shutdown), HOOD_HOOKED(0xb4da80, G::SetManager),
    HOOD_HOOKED(0xb4dac0, G::SetName), HOOD_HOOKED(0xb4d9d0, G::CopyParams), HOOD_HOOKED(0xb4d950, G::EnableMessages),
    HOOD_HOOKED(0xb4d910, G::Reset), HOOD_HOOKED(0xb4dbb0, G::Update), HOOD_HOOKED(0xb4d6b0, G::RegisterBindings),
    HOOD_HOOKED(0xb4db90, G::GetPosition), HOOD_HOOKED(0xb4d850, G::GetOrientation), HOOD_HOOKED(0xb4d7e0, G::HasParam),
    HOOD_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothSims1Controller
    HOOD_HOOKED(0x35a340, A::Delete), HOOD_HOOKED(0xb49d00, A::QueryInterface), HOOD_HOOKED(0xb466f0, A::AddRef),
    HOOD_HOOKED(0xb49fe0, A::Release), HOOD_HOOKED(0xb46fa0, A::DoMessage), HOOD_HOOKED(0xb49310, A::GenericRegistry),
    HOOD_HOOKED(0xb46990, A::GetEventIds), HOOD_HOOKED(0xb46c10, A::TemplateGetEventAttribute),
    HOOD_HOOKED(0xb46cf0, A::GetEventAttribute), HOOD_HOOKED(0xb49a90, A::GetEventCount),
    HOOD_HOOKED(0xb4aeb0, A::SetTargetPoint), HOOD_HOOKED(0xb4bc60, A::SnapToTargets),
    HOOD_HOOKED(0xb4d1c0, A::ZoomSegment), HOOD_HOOKED(0xb46e90, A::ClampToZoomRange), HOOD_HOOKED(0xb4bbe0, A::Shutdown),
    HOOD_HOOKED(0xb4b730, A::UnidentifiedSlot6), HOOD_HOOKED(0xb475a0, A::FieldOfView), HOOD_HOOKED(0xb4bb20, A::SetFollowEnabled),
    HOOD_HOOKED(0xb4aea0, A::SetInterpolationEnabled), HOOD_HOOKED(0xb4b960, A::SetFollowTarget),
    HOOD_HOOKED(0xb4bb00, A::SetFollowOffset), HOOD_HOOKED(0xb4bbb0, A::SetZoomLevels),
    HOOD_HOOKED(0xb4b600, A::SetZoomLevel), HOOD_HOOKED(0xb4b580, A::SetZoomCurves),
    HOOD_HOOKED(0xb4b810, A::SetZoomPitches), HOOD_HOOKED(0xb4bb50, A::SetPitchSlope),
    HOOD_HOOKED(0xb4bb70, A::SetZoomScale), HOOD_HOOKED(0xb4b800, A::SetHeadings), HOOD_HOOKED(0xb4b5b0, A::SetHeadingIndex),
    HOOD_HOOKED(0xb4bb90, A::SetSmoothing), HOOD_HOOKED(0xb4b950, A::SetMoveSmoothing), HOOD_HOOKED(0xb4b640, A::SetZoomRamp),
    HOOD_HOOKED(0xb4bcd0, A::GetFollowEnabled), HOOD_HOOKED(0xb46710, A::GetInterpolationEnabled),
    HOOD_HOOKED(0xb4d140, A::GetZoomFraction), HOOD_HOOKED(0xb4d250, A::GetZoomRange),
    HOOD_HOOKED(0xb49ae0, A::GetZoomLevelCount), HOOD_HOOKED(0xb46f30, A::GetTargetPoint),
    HOOD_HOOKED(0xb46f00, A::GetCurrentPoint), HOOD_HOOKED(0xb46f20, A::GetMoveTarget),
    HOOD_HOOKED(0xb46ee0, A::GetMoveCurrent), HOOD_HOOKED(0xb46ec0, A::GetZoomCurrent), HOOD_HOOKED(0xb46ef0, A::GetNearClip),
    HOOD_HOOKED(0xb46ed0, A::GetFarClip), HOOD_HOOKED(0xb48090, A::CaptureCurrentBookmark),
    HOOD_HOOKED(0xb4b900, A::RestoreBookmarkFrom), HOOD_HOOKED(0xb4cd90, A::StepPointByVelocity),
    HOOD_HOOKED(0xb4a920, A::CaptureBookmark), HOOD_HOOKED(0xb4a760, A::RestoreBookmark),
    HOOD_HOOKED(0xb49af0, A::PlaceOnScene), HOOD_HOOKED(0xb4aa40, A::SaveState), HOOD_HOOKED(0xb4bce0, A::SetPose),
    HOOD_HOOKED(0xb4a000, A::Reset), HOOD_HOOKED(0xb46fd0, A::DoMessage2), HOOD_HOOKED(0xb4aef0, A::CopyParams),
    HOOD_HOOKED(0xb4ac70, A::EnableMessages), HOOD_HOOKED(0xb475b0, A::RegisterBindings),
    HOOD_HOOKED(0xb495b0, A::PlaceFromViewer),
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

// Every own slot of the program faces once, then a random program of them (the image's tables on the original side,
// ours on ours): the object's state and the world's counts after each.
DIFF_TEST(sg_camera_neighborhood_slots, 0x35ab10)
{
    livefx::Scope scope;
    sgfx::CheckSides(ctx, "neighborhood camera", 150, &hoodfx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        NoteObject();
        Program(rng);
        Finish();
    });
}

// The hooks' adapters as the game reaches them: on both sides the object is built by the image's constructor (the
// image's tables and thunks); on our side each hooked body entry is patched to its adapter. Then the slots test's
// program, and the end: in place or the deleting destructor with flag 1.
DIFF_TEST(sg_camera_neighborhood_adapters, 0x35b080)
{
    livefx::Scope scope;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gHood; });
    sgfx::CheckSides(ctx, "neighborhood camera adapters", 120, &hoodfx::Build, [&](bool original, std::mt19937 &rng) {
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
        Unfront();
        deletes.Begin();
        const uint32_t r = vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data());
        deletes.End();
        drawfx::Note("delete answer is the object", uint32_t(r == P(gHood)));
        NoteDeletes(deletes, gHood);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0x35ade0 with flag 1 (the destructor
// 0x35acf0, then frees the 0x498 bytes; on our side through the hook's adapter), the last Release through the behaviour or the message target face, or a
// factory-made object (Create 0x35b350, answered as the message face) deleted through its template face.
DIFF_TEST(sg_camera_neighborhood_lifetime, 0x35ade0)
{
    livefx::Scope scope;
    shape::DeleteRecorder deletes;
    deletes.Keep([](void *block) { return block == gHood; });
    sgfx::CheckSides(ctx, "neighborhood camera lifetime", 200, &hoodfx::Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const face = reinterpret_cast<uint8_t *>(
                original ? ctx.Original<CreateFn>(0x35b350)() : static_cast<void *>(Hood::Create()));
            uint8_t *const object = face - Hood::kMessage2Offset;
            drawfx::Note("created", uint32_t(face != nullptr));
            for (unsigned off : kTableOffsets)
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x488));
            for (unsigned off = 0x448; off < 0x458; off += 4)
                drawfx::Note("created hood", {off, *reinterpret_cast<uint32_t *>(object + off)});
            drawfx::Note("created hood flag, ids", {uint32_t(object[0x458]), *reinterpret_cast<uint32_t *>(object + 0x460)});
            deletes.Begin();
            const uint32_t r =
                vtfaces::CallSlot(object + Hood::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
            deletes.End();
            drawfx::Note("delete answer is the object", uint32_t(r == P(object)));
            NoteDeletes(deletes, object);
            NoteWorld();
            return;
        }
        Construct(ctx, original);
        InstallTables();
        PlantReferences(rng);
        const unsigned setup = rng() % 8;
        for (unsigned k = 0; k < setup; ++k) {
            static const uint8_t picks[][2] = {{kGeneric, 2}, {kGeneric, 3}, {kOwn, 2},       {kSettings, 2},
                                               {kSettings, 4}, {kSettings, 6}, {kGeneric, 0}, {kSettings, 14}};
            const auto &p = picks[rng() % 8];
            CallOne(rng, p[0], p[1]);
        }
        NoteObject();
        deletes.Begin();
        if (path == 0) {
            const uint32_t r = original ? vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{1}.data())
                                        : P(H::Delete(Face(kTemplate), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gHood)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kTarget;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gHood);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
