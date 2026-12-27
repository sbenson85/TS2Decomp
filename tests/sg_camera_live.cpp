// Differential tests of nTSSG::cCameraLive (lane 261124o; src/sg/cCameraLive.h), the live-mode camera, against the
// image: the object built in place by each side's constructor (0x3582a0, most-derived), its tables copied, then driven
// only through them (the image's on the original side, ours on ours), so every own slot of its seven faces is reached
// the way the game reaches it; the floor sampler 0x358c60 (no table holds it) called directly too. The world is s1fx's
// plus the live fakes (fixture: sg_camera_fx.h, livefx), with the Sims 1 controller's OnQuery and Update and
// FixedToPosition stood in on both sides (verified on their own). sg_camera_live_adapters runs the hooks' adapters
// through the image's tables; sg_camera_live_lifetime the deleting destructor, the releases and the factory.
//
// Narrowings (what the original does not ensure, chosen by the test): the live parameters in [0.5, 3]; the zoom levels
// not empty (and the pitch lists covering them) where a body reads them unchecked (own slot 12 with the constraints on,
// the bookmark restores, PlaceFromViewer through EnableMessages' camera-man path); a manager set before the hand-over
// message (0x358870 uses it unchecked); the settings, world, scene system, scene holder and mode object always present
// (read unchecked); the tile key's fourth word (src/sg/cCameraLive.cpp, SampleFloorHeight); BorrowedLists' past-end
// values (as sg_camera_sims1.cpp).
#include "sg_camera_fx.h"

namespace {

using namespace livefx;
using camfx::Quarter;
using s1fx::List;
using s1fx::S1;
using s1fx::s1w;

const char *const kNames[] = {"", "cam", "LiveCameraController", "a much longer controller name, past the inline buffer"};
const char *const kParts[] = {"", "head", "Bip01 Spine2", "a part name long enough to leave the string's inline buffer",
                              nullptr};

// Which path the floor sampler's direct calls take: the image's entry (the original side, and the adapters test, whose
// our side has the entry patched to our adapter) or our adapter.
bool gSampleThroughImage = true;
difftest::Context *gCtx = nullptr;

uint32_t Event(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return camfx::kConnectionChanged;
    case 1: return camfx::w.events[rng() % 4];
    case 2: return camevents::kZoomIn.mId;
    case 3: return s1fx::kS1Events[rng() % 5]->mId;
    case 4: return rng() % 2 ? Live::kEventRotateA : Live::kEventRotateB;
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

bool HasZoomLevels() { return Word(0x70) != Word(0x74); }
bool HeadingInList() { return Word(0x1a4) < (Word(0x19c) - Word(0x198)) / 4; }
bool PitchesCoverLevels()
{
    const uint32_t a = (Word(0x98) - Word(0x94)) / 4, b = (Word(0xa4) - Word(0xa0)) / 4;
    const uint32_t levels = (Word(0x74) - Word(0x70)) / 4, need = levels < 2 ? 1 : levels;
    return !gLive[0x205] || a == 0 || (a >= need && b >= need);
}
bool Constraints() { return gLive[0x489] != 0; }
bool Entering() { return gLive[0x488] != 0; }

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

// PlaceFromViewer's lists (see sg_camera_sims1.cpp's BorrowedLists): the five lists moved into test-owned storage with
// their past-end entries drawn, the object's own words put back after the call.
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

// The floor sampler 0x358c60 called directly at a drawn point, into one of the object's caches or a test buffer.
void Sample(std::mt19937 &rng)
{
    float *const v = s1w.args;
    for (unsigned i = 0; i < 4; ++i) v[i] = rng() % 3 ? -200.0f : Quarter(rng) * 2.0f;
    float *const cache = rng() % 3 == 0 ? v : reinterpret_cast<float *>(gLive + (rng() % 2 ? 0x45c : 0x46c));
    const float x = Quarter(rng) * 6.0f, y = Quarter(rng) * 6.0f;
    using SampleFn = float(__fastcall *)(void *, void *, float, float, float *);
    const SampleFn fn = gSampleThroughImage ? gCtx->Original<SampleFn>(0x358c60)
                                            : reinterpret_cast<SampleFn>(&cCameraLiveAdapters::SampleFloorHeight);
    drawfx::Note("sample at", {Float(x), Float(y), uint32_t(cache == v)});
    drawfx::NoteFloat("sample", fn(gLive, nullptr, x, y, cache));
    for (unsigned i = 0; i < 4; ++i) drawfx::NoteFloat("sample cache", cache[i]);
}

// EnableMessages' camera-man path (PlaceFromViewer over the context) runs for this call.
bool CameraManPath(uint32_t enable, uint32_t context)
{
    if (!(enable & 0xff) || Entering() || !context || Word(0x28) != P(&lw.manager)) return false;
    return lw.hasActive && lw.name && _stricmp(lw.name, "CameraMan") == 0;
}

// One call of `slot` on `face` (kFaces: the floor sampler), its arguments drawn from `rng`, its answer noted. Release
// (on any face) only while the object keeps a count past the test's own reference.
void CallOne(std::mt19937 &rng, unsigned face, unsigned slot)
{
    if (face == kFaces) {
        drawfx::Note("call", {face, 0});
        Sample(rng);
        return;
    }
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
            a[0] = P(v), args = 1;
            break;
        case 1:
            for (unsigned i = 0; i < 4; ++i) v[i] = Quarter(rng);
            a[0] = P(v), args = 1;
            break;
        case 2: a[0] = rng() % 3 ? 0x100 + rng() % 4 : rng(), args = 1, ret = 'b'; break;
        case 4: a[0] = rng(), a[1] = P(v), args = 2; break;
        case 7: // the restore clamps the bookmark's zoom to the levels (read before an empty list: never empty here)
            if (!HasZoomLevels()) return;
            a[0] = rng() % 4 ? rng() % 7 : rng() % 9, args = 1;
            // On three calls in four the bookmark's last two words (+0x38 level, +0x3c view) planted from -1, 0 and 1, as
            // LoadState 0xb48f30 streams them in (the capture's lot view answers alone rarely give 0 with a valid one),
            // the bookmark first captured (own slot 6, as the player does) when it is not valid yet. Drawn from the
            // second stream (livefx::LiveWorld::extra).
            if (std::mt19937 &x = livefx::lw.extra; a[0] < 7 && x() % 4) {
                if (!gLive[0x280 + 0x40 * a[0]]) vtfaces::CallSlot(self, 6, 1, a);
                Word(0x280 + 0x40 * a[0] + 0x38) = x() % 3 - 1;
                Word(0x280 + 0x40 * a[0] + 0x3c) = x() % 3 - 1;
            }
            break;
        case 6: a[0] = rng() % 4 ? rng() % 7 : rng() % 9, args = 1; break;
        case 8: a[0] = rng() % 3 ? P(gLive) : s1m::Other(), args = 1, ret = 'd'; break;
        case 9: {
            int32_t lower = int32_t(0xc0c0c0c0);
            uint32_t upper = 0xc0c0c0c0u;
            float t = -9.0f;
            uint32_t z = Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f);
            if (HasZoomLevels() && rng() % 3 == 0) {
                const auto *levels = reinterpret_cast<const uint32_t *>(uintptr_t(Word(0x70)));
                z = levels[rng() % ((Word(0x74) - Word(0x70)) / 4)];
            }
            vtfaces::CallSlot(self, 9, 4, std::array<uint32_t, 4>{P(&lower), P(&upper), P(&t), z}.data());
            drawfx::Note("zoom segment", {uint32_t(lower), upper, Float(t)});
            return;
        }
        case 10: {
            if (!HasZoomLevels()) return;
            const float r = reinterpret_cast<float(__fastcall *)(void *, void *, float)>(vtfaces::SlotOf(self, 10))(
                self, nullptr, rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f);
            drawfx::Note("clamped", Float(r));
            return;
        }
        case 12: { // with the constraints on: the levels' ends read unchecked, then ComputePose
            if (Constraints() && (!HasZoomLevels() || !PitchesCoverLevels())) return;
            // From the second stream: on one call in three the zoom's target (+0xe4) planted at the nearest level or
            // beyond (the player zoomed all the way in: the fraction is 1, so the point's height is its floor and the
            // clip comparison sees the ray samples' quarter steps); on one in eight a NaN target (the clamps pass it
            // through), put back after the call so the state stays a reachable one. The NaN calls run with the
            // constraints on (the settings' liveCameraConstraints set, as a seed may draw it; put back after) when the
            // pitch lists cover the levels, so the clamps are reached.
            std::mt19937 &x = livefx::lw.extra;
            const uint32_t pick = HasZoomLevels() ? x() % 24 : 23;
            const uint32_t saved = Word(0xe4);
            const uint8_t savedConstraints = gLive[0x489];
            const bool nan = pick >= 8 && pick < 11;
            if (pick < 8) {
                const float nearest = *reinterpret_cast<const float *>(uintptr_t(Word(0x74) - 4));
                Word(0xe4) = Float(nearest - float(pick % 2) * 0.5f);
            } else if (nan) {
                Word(0xe4) = 0x7fc00000u;
                if (PitchesCoverLevels()) gLive[0x489] = 1;
            }
            note(vtfaces::CallSlot(self, 12, 0, a));
            if (nan) Word(0xe4) = saved, gLive[0x489] = savedConstraints;
            return;
        }
        case 13: {
            if (!PitchesCoverLevels()) return;
            for (unsigned i = 0; i < 7; ++i) v[i] = -7.0f;
            const uint32_t r = vtfaces::CallSlot(
                self, 13, 4,
                std::array<uint32_t, 4>{P(v), P(v + 4), Float(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f), rng() % 2}
                    .data());
            drawfx::Note("pose answer is the orientation", uint32_t(r == P(v + 4)));
            for (unsigned i = 0; i < 7; ++i) drawfx::NoteFloat("pose", v[i]);
            return;
        }
        default: break; // 5 SnapToTargets, 11 empty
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
    case kMessage: { // DoMessage(void *) 0x358870: a cRZMessage2Standard with the game's table, a live id, a Sims 1 one
        static const uint32_t kIds[] = {Live::kMessageZoomOnEntry, Live::kMessageEnteringLot, Live::kMessageEnteredLot,
                                        Live::kMessageUnused,      Live::kMessageHandOver,    Live::kMessageRotateLeft,
                                        Live::kMessageRotateRight, 0x6d41f7ab,                0xad41f8d8,
                                        0x8ca29985,                0x4ca29940,                0x2ca299bd};
        std::memset(s1w.message2, 0, sizeof s1w.message2);
        s1w.message2[0] = P(GameAddress<void>(0xda4064));
        s1w.message2[1] = 1;
        // the flags byte +8 (bit 1: data1 set, as SetData1 leaves it; HasData1 0x1c05a0 reads it): mostly set or clear
        // (drawn from the second stream, livefx::LiveWorld::extra)
        std::mt19937 &x = livefx::lw.extra;
        s1w.message2[2] = x() % 4 ? (x() % 2) << 1 : x() & 0xff;
        s1w.message2[3] = rng() % 6 ? kIds[rng() % 12] : rng();
        // (the hand-over uses the manager unchecked: only with one)
        if (s1w.message2[3] == Live::kMessageHandOver && Word(0x28) == 0) s1w.message2[3] = Live::kMessageEnteredLot;
        s1w.message2[4] = rng() % 2 ? rng() % 3 : rng();
        s1w.message2[5] = rng() % 2 ? rng() % 3 : rng();
        a[0] = P(s1w.message2);
        ret = 'b';
        note(vtfaces::CallSlot(self, 3, 1, a));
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
        case 2: a[0] = rng() % 4 ? P(&lw.manager) : 0u, args = 1; break; // the live camera's manager, or none
        case 3: a[0] = P(kNames[rng() % 4]), args = 1; break;
        case 5: { // EnableMessages: the flag (a byte), the context node or none
            a[0] = rng() % 3 ? rng() % 2 : (rng() & ~0xffu) | rng() % 2;
            a[1] = rng() % 4 ? P(&lw.context) : 0u;
            args = 2;
            s1c::DrawView(rng);
            if (!CameraManPath(a[0], a[1])) break;
            if (!HasZoomLevels()) return; // PlaceFromViewer's search runs off none
            BorrowedLists borrowed(rng);
            if (!borrowed.active) return;
            vtfaces::CallSlot(self, 5, args, a);
            return;
        }
        case 9: a[0] = rng() % 3 ? rng() % 100 : rng(), a[1] = s1c::Viewer(rng), args = 2; break; // Update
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
    case 15: {
        if (!HasZoomLevels()) return;
        s1c::DrawView(rng);
        a[0] = P(&s1c::s1cw.viewerRef), args = 1;
        BorrowedLists borrowed(rng);
        if (!borrowed.active) return;
        vtfaces::CallSlot(self, 15, args, a);
        return;
    }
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

// The object's end: the manager dropped, then the object destroyed in place (the template face's deleting destructor,
// flag 0).
void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

constexpr unsigned kProgramFaces[] = {kOwn, kTarget, kBehavior, kGeneric, kMessage, kSettings, kFaces};
constexpr unsigned kProgramSlots[] = {14, 4, 15, 19, 4, 31, 1};

// The test's reference, a manager on most seeds, every slot of the program faces once (the floor sampler too), the
// entering-lot flag on half the seeds and EnableMessages again, then a random program of 10-39 calls: the object's state
// (and in the program the world's counts) after each call.
// The behaviour face's slot 3 in the image's table is its vtordisp thunk 0x358b8f (to OnEvent 0xb480c0).
void Program(std::mt19937 &rng)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantReferences(rng);
    PlantSmoothers(rng);
    if (rng() % 4) SetManager(false);
    for (unsigned k = 0; k < 7; ++k)
        for (unsigned slot = 0; slot < kProgramSlots[k]; ++slot) {
            CallOne(rng, kProgramFaces[k], slot);
            NoteObject();
        }
    if (rng() % 2) gLive[0x488] = 1; // (as message 0xb3 leaves it)
    CallOne(rng, kGeneric, 5);
    NoteObject();
    PlantSmoothers(rng);
    const unsigned steps = 10 + rng() % 30;
    for (unsigned k = 0; k < steps; ++k) {
        const unsigned pick = rng() % 7;
        CallOne(rng, kProgramFaces[pick], rng() % kProgramSlots[pick]);
        NoteObject();
        NoteWorld();
    }
    // Then own slot 12 again with the constraints on (put back after) when the pitch lists cover the levels: the zoom's
    // target at the nearest level, half a unit inside it and NaN (the clamps' order and the clip comparison reached on
    // every such seed rather than by the program's draw), the target put back after each.
    if (!HasZoomLevels() || !PitchesCoverLevels()) return;
    const uint8_t savedConstraints = gLive[0x489];
    const uint32_t saved = Word(0xe4);
    const float nearest = *reinterpret_cast<const float *>(uintptr_t(Word(0x74) - 4));
    gLive[0x489] = 1;
    for (uint32_t zoom : {Float(nearest), Float(nearest - 0.5f), 0x7fc00000u}) {
        drawfx::Note("slot 12 at", zoom);
        Word(0xe4) = zoom;
        vtfaces::CallSlot(Face(kOwn), 12, 0, nullptr);
        Word(0xe4) = saved;
        NoteObject();
    }
    gLive[0x489] = savedConstraints;
}

using L = cCameraLiveAdapters;
using A = cTSCameraSmoothSims1ControllerAdapters;
using G = cTSCameraGenericControllerAdapters;

// The hooked entries the image's tables and thunks reach, each with our adapter: this class's
// (src/hook/tables/cCameraLive.cpp), the Sims 1 controller's and the generic controller's its tables hold. Not the
// constructors (the test builds with the image's), Create (the lifetime test), the registries and RegisterEvents (as
// sg_camera_sims1.cpp), nor the Sims 1 OnQuery 0xb48110 and Update 0xb4c1b0 (stood in).
struct HookedEntry {
    uint32_t rva;
    const void *adapter;
};
#define LIVE_HOOKED(rva, fn) {rva, reinterpret_cast<const void *>(&fn)}
const HookedEntry kHooked[] = {
    // nTSSG::cCameraLive
    LIVE_HOOKED(0x358520, L::Delete), LIVE_HOOKED(0x359ac0, L::SetTargetPoint), LIVE_HOOKED(0x3595e0, L::CaptureBookmark),
    LIVE_HOOKED(0x359590, L::RestoreBookmark), LIVE_HOOKED(0x3585c0, L::UnidentifiedSlot12),
    LIVE_HOOKED(0x358c60, L::SampleFloorHeight), LIVE_HOOKED(0x358bb0, L::OnQuery), LIVE_HOOKED(0x358870, L::DoMessage2),
    LIVE_HOOKED(0x3592d0, L::Init), LIVE_HOOKED(0x359fb0, L::Shutdown), LIVE_HOOKED(0x359cb0, L::CopyParams),
    LIVE_HOOKED(0x359660, L::EnableMessages), LIVE_HOOKED(0x359520, L::Reset), LIVE_HOOKED(0x359370, L::PlaceOnScene),
    LIVE_HOOKED(0x35a030, L::Update), LIVE_HOOKED(0x359490, L::QueryInterface), LIVE_HOOKED(0x358a50, L::RegisterBindings),
    // cTSCameraGenericController
    LIVE_HOOKED(0xb4d480, G::Delete), LIVE_HOOKED(0xb4dad0, G::SetOrientation), LIVE_HOOKED(0xb4d570, G::AddMessageId),
    LIVE_HOOKED(0xb4d880, G::QueryInterface), LIVE_HOOKED(0xb4d5a0, G::GetEventAttribute),
    LIVE_HOOKED(0xb49f70, G::Release), LIVE_HOOKED(0xb480c0, G::OnEvent), LIVE_HOOKED(0xb4ab50, G::NotifyListeners),
    LIVE_HOOKED(0xb47ec0, G::AskListeners), LIVE_HOOKED(0xb46dd0, G::Connect), LIVE_HOOKED(0xb46f60, G::Disconnect),
    LIVE_HOOKED(0xb49a40, G::GetEventCount), LIVE_HOOKED(0xb46720, G::GetEventIds),
    LIVE_HOOKED(0xb46e10, G::GetEventManager), LIVE_HOOKED(0xb4db50, G::Shutdown), LIVE_HOOKED(0xb4da80, G::SetManager),
    LIVE_HOOKED(0xb4dac0, G::SetName), LIVE_HOOKED(0xb4d9d0, G::CopyParams), LIVE_HOOKED(0xb4d950, G::EnableMessages),
    LIVE_HOOKED(0xb4d910, G::Reset), LIVE_HOOKED(0xb4dbb0, G::Update), LIVE_HOOKED(0xb4d6b0, G::RegisterBindings),
    LIVE_HOOKED(0xb4db90, G::GetPosition), LIVE_HOOKED(0xb4d850, G::GetOrientation), LIVE_HOOKED(0xb4d7e0, G::HasParam),
    LIVE_HOOKED(0xb4d760, G::GetParam),
    // cTSCameraSmoothSims1Controller
    LIVE_HOOKED(0x35a340, A::Delete), LIVE_HOOKED(0xb49d00, A::QueryInterface), LIVE_HOOKED(0xb466f0, A::AddRef),
    LIVE_HOOKED(0xb49fe0, A::Release), LIVE_HOOKED(0xb46fa0, A::DoMessage), LIVE_HOOKED(0xb49310, A::GenericRegistry),
    LIVE_HOOKED(0xb46990, A::GetEventIds), LIVE_HOOKED(0xb46c10, A::TemplateGetEventAttribute),
    LIVE_HOOKED(0xb46cf0, A::GetEventAttribute), LIVE_HOOKED(0xb49a90, A::GetEventCount),
    LIVE_HOOKED(0xb4aeb0, A::SetTargetPoint), LIVE_HOOKED(0xb4bc60, A::SnapToTargets),
    LIVE_HOOKED(0xb4d1c0, A::ZoomSegment), LIVE_HOOKED(0xb46e90, A::ClampToZoomRange), LIVE_HOOKED(0xb4bbe0, A::Shutdown),
    LIVE_HOOKED(0xb4b730, A::UnidentifiedSlot6), LIVE_HOOKED(0xb475a0, A::FieldOfView), LIVE_HOOKED(0xb4bb20, A::SetFollowEnabled),
    LIVE_HOOKED(0xb4aea0, A::SetInterpolationEnabled), LIVE_HOOKED(0xb4b960, A::SetFollowTarget),
    LIVE_HOOKED(0xb4bb00, A::SetFollowOffset), LIVE_HOOKED(0xb4bbb0, A::SetZoomLevels),
    LIVE_HOOKED(0xb4b600, A::SetZoomLevel), LIVE_HOOKED(0xb4b580, A::SetZoomCurves),
    LIVE_HOOKED(0xb4b810, A::SetZoomPitches), LIVE_HOOKED(0xb4bb50, A::SetPitchSlope),
    LIVE_HOOKED(0xb4bb70, A::SetZoomScale), LIVE_HOOKED(0xb4b800, A::SetHeadings), LIVE_HOOKED(0xb4b5b0, A::SetHeadingIndex),
    LIVE_HOOKED(0xb4bb90, A::SetSmoothing), LIVE_HOOKED(0xb4b950, A::SetMoveSmoothing), LIVE_HOOKED(0xb4b640, A::SetZoomRamp),
    LIVE_HOOKED(0xb4bcd0, A::GetFollowEnabled), LIVE_HOOKED(0xb46710, A::GetInterpolationEnabled),
    LIVE_HOOKED(0xb4d140, A::GetZoomFraction), LIVE_HOOKED(0xb4d250, A::GetZoomRange),
    LIVE_HOOKED(0xb49ae0, A::GetZoomLevelCount), LIVE_HOOKED(0xb46f30, A::GetTargetPoint),
    LIVE_HOOKED(0xb46f00, A::GetCurrentPoint), LIVE_HOOKED(0xb46f20, A::GetMoveTarget),
    LIVE_HOOKED(0xb46ee0, A::GetMoveCurrent), LIVE_HOOKED(0xb46ec0, A::GetZoomCurrent), LIVE_HOOKED(0xb46ef0, A::GetNearClip),
    LIVE_HOOKED(0xb46ed0, A::GetFarClip), LIVE_HOOKED(0xb48090, A::CaptureCurrentBookmark),
    LIVE_HOOKED(0xb4b900, A::RestoreBookmarkFrom), LIVE_HOOKED(0xb4cd90, A::StepPointByVelocity),
    LIVE_HOOKED(0xb4a920, A::CaptureBookmark), LIVE_HOOKED(0xb4a760, A::RestoreBookmark),
    LIVE_HOOKED(0xb49af0, A::PlaceOnScene), LIVE_HOOKED(0xb4aa40, A::SaveState), LIVE_HOOKED(0xb4bce0, A::SetPose),
    LIVE_HOOKED(0xb4a000, A::Reset), LIVE_HOOKED(0xb46fd0, A::DoMessage2), LIVE_HOOKED(0xb4aef0, A::CopyParams),
    LIVE_HOOKED(0xb4ac70, A::EnableMessages), LIVE_HOOKED(0xb475b0, A::RegisterBindings),
    LIVE_HOOKED(0xb495b0, A::PlaceFromViewer),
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

// Every own slot of the program faces once, the floor sampler, then a random program of them (the image's tables on
// the original side, ours on ours): the object's state and the world's counts after each.
DIFF_TEST(sg_camera_live_slots, 0x3582a0)
{
    livefx::Scope scope;
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "live camera", 150, &livefx::Build, [&](bool original, std::mt19937 &rng) {
        gSampleThroughImage = original;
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
DIFF_TEST(sg_camera_live_adapters, 0x35a030)
{
    livefx::Scope scope;
    gCtx = &ctx;
    shape::DeleteRecorder deletes; // after the other patches: they unwind in reverse
    deletes.Keep([](void *block) { return block == gLive; });
    sgfx::CheckSides(ctx, "live camera adapters", 120, &livefx::Build, [&](bool original, std::mt19937 &rng) {
        gSampleThroughImage = true;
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
        drawfx::Note("delete answer is the object", uint32_t(r == P(gLive)));
        NoteDeletes(deletes, gLive);
        NoteWorld();
    });
}

// The object's end through the game's paths: the deleting destructor 0x358520 with flag 1 (frees the 0x4d0 bytes; on
// our side through the hook's adapter), the last Release through the behaviour or the message target face, or a
// factory-made object (Create 0x358b00, answered as the message face) deleted through its template face.
DIFF_TEST(sg_camera_live_lifetime, 0x358520)
{
    livefx::Scope scope;
    gCtx = &ctx;
    shape::DeleteRecorder deletes;
    deletes.Keep([](void *block) { return block == gLive; });
    sgfx::CheckSides(ctx, "live camera lifetime", 200, &livefx::Build, [&](bool original, std::mt19937 &rng) {
        gSampleThroughImage = original;
        const unsigned path = rng() % 4;
        if (path == 3) {
            using CreateFn = void *(__cdecl *)();
            uint8_t *const face = reinterpret_cast<uint8_t *>(
                original ? ctx.Original<CreateFn>(0x358b00)() : static_cast<void *>(Live::Create()));
            uint8_t *const object = face - Live::kMessage2Offset;
            drawfx::Note("created", uint32_t(face != nullptr));
            for (unsigned off : {0x00u, 0x04u, 0x08u, 0x58u, 0x4a0u, 0x4a8u, 0x4acu, 0x4b4u, 0x4b8u, 0x4bcu, 0x4c8u, 0x4ccu})
                drawfx::Note("created table", {off, drawfx::Norm(VtWord(*reinterpret_cast<uint32_t *>(object + off)))});
            drawfx::Note("created count", *reinterpret_cast<uint32_t *>(object + 0x4c0));
            for (unsigned off = 0x448; off < 0x47c; off += 4) // (0x47c: never set by either side, the heap's bytes)
                drawfx::Note("created live", {off, *reinterpret_cast<uint32_t *>(object + off)});
            drawfx::Note("created live ids", *reinterpret_cast<uint32_t *>(object + 0x484));
            deletes.Begin();
            const uint32_t r =
                vtfaces::CallSlot(object + Live::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{1}.data());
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
                                        : P(L::Delete(Face(kTemplate), nullptr, 1));
            drawfx::Note("delete answer is the object", uint32_t(r == P(gLive)));
        } else {
            const unsigned face = path == 1 ? kBehavior : kTarget;
            vtfaces::CallSlot(Face(face), 1, 0, nullptr);
            drawfx::Note("released", vtfaces::CallSlot(Face(face), 2, 0, nullptr));
        }
        deletes.End();
        NoteDeletes(deletes, gLive);
        NoteWorld();
        camfx::w.manager.Drop();
    });
}
