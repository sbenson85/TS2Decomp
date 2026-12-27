// Differential tests of cTSCameraSmoothSims1Controller's second part (lane 261123u; src/sg/cTSCameraSmoothSims1Motion.cpp):
// the bookmarks, the saved state, placing the camera on a scene and the per-frame motion. As in sg_camera_sims1.cpp, the
// object is built in place by each side's constructor (0xb45b70), its tables copied (sg_camera_fx.h, s1fx; the world of these bodies: s1m), then given a state the way the camera controller
// manager gives it (the settings slots: zoom levels, headings, their indices, the smoothing) plus the smoothers mid-move,
// the velocity and the bookmarks planted, and the body called through its slot; the object and the world noted after.
#include "sg_camera_fx.h"

namespace {

using namespace s1fx;
using camfx::FarIndex;
using camfx::Quarter;

uint32_t F(float f) { return std::bit_cast<uint32_t>(f); }
float Zoom(std::mt19937 &rng) { return 40.0f + Quarter(rng) * 20.0f; }

void CallSettings(unsigned slot, std::initializer_list<uint32_t> args)
{
    std::vector<uint32_t> a(args);
    vtfaces::CallSlot(Face(kSettings), slot, unsigned(a.size()), a.data());
}

// The settings the manager gives a camera (SetZoomLevels 4, SetZoomLevel 5, SetHeadings 10, SetHeadingIndex 11,
// SetSmoothing 12, SetMoveSmoothing 13), the levels never empty with `levels`, the headings never empty with `headings`;
// then the smoothers mid-move (current, target, started), the velocity, the flags and +0x6c planted.
void Prepare(std::mt19937 &rng, bool levels, bool headings)
{
    vtfaces::CallSlot(Face(kBehavior), 1, 0, nullptr); // the test's reference
    PlantReferences(rng);
    const bool firstEmpty = s1w.lists[0]->empty();
    if (levels || rng() % 4) CallSettings(4, {List(levels && firstEmpty ? 3 : 0), List(rng() % 4)});
    CallSettings(5, {rng() % 4 ? uint32_t(int32_t(rng() % 9) - 2) : rng()});
    const unsigned h = headings || rng() % 3 ? 3 : 1 + rng() % 2;
    CallSettings(10, {List(h)});
    CallSettings(11, {rng() % 4 ? uint32_t(int32_t(rng() % 15) - 5) : FarIndex(rng)});
    CallSettings(12, {rng() % 4 ? rng() % 12 : rng()});
    CallSettings(13, {rng() % 4 ? rng() % 12 : rng()});
    for (unsigned off : {0xb8u, 0xd4u, 0xf0u, 0x10cu, 0x128u, 0x144u}) {
        Word(off + 0xc) = F(off == 0xb8 ? Quarter(rng) * 3.0f : Zoom(rng));
        Word(off + 0x10) = F(off == 0xb8 ? Quarter(rng) * 3.0f : Zoom(rng) + 0.5f);
        gS1[off + 0x14] = uint8_t(rng() % 2);
    }
    for (unsigned i = 0; i < 3; ++i) {
        Word(0x160 + 0xc + 4 * i) = F(Quarter(rng) * 4.0f);
        Word(0x160 + 0x18 + 4 * i) = F(Quarter(rng) * 4.0f + 0.5f);
    }
    gS1[0x160 + 0x24] = uint8_t(rng() % 2);
    for (unsigned i = 0; i < 3; ++i) Word(0x1a8 + 4 * i) = F(Quarter(rng));
    Word(0x6c) = F(Zoom(rng));
    gS1[0x200] = uint8_t(rng() % 2);
    gS1[0x201] = uint8_t(rng() % 2);
    gS1[0x204] = uint8_t(rng() % 2);
}

// The seven bookmarks (+0x280, 0x40 bytes each) as captures and restored saves leave them: valid on most seeds (none
// with `none`), the zoom level / heading index in and around their lists, headings past a whole turn either way.
void PlantBookmarks(std::mt19937 &rng, bool none)
{
    for (unsigned i = 0; i < S1::kBookmarks; ++i) {
        const unsigned b = 0x280 + 0x40 * i;
        gS1[b] = uint8_t(!none && rng() % 3 != 0);
        Word(b + 0x04) = rng() % 4 ? uint32_t(int32_t(rng() % 9) - 2) : rng();
        gS1[b + 0x08] = uint8_t(rng() % 2);
        Word(b + 0x0c) = F(rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f);
        Word(b + 0x10) = rng() % 4 ? uint32_t(int32_t(rng() % 15) - 5) : FarIndex(rng);
        gS1[b + 0x14] = uint8_t(rng() % 2);
        Word(b + 0x18) = F(Quarter(rng) * 4.0f);
        for (unsigned off = 0x1c; off < 0x38; off += 4) Word(b + off) = F(Quarter(rng) * 10.0f);
        Word(b + 0x38) = rng() % 2 ? 0xffffffffu : rng();
        Word(b + 0x3c) = rng();
    }
}

// The velocity: still, below or around the 0.001 threshold, or moving.
void PlantVelocity(std::mt19937 &rng)
{
    static const float kSmall[] = {0.0f, 0.0004f, -0.0005f, 0.0006f, 0.00058f, -0.001f, 0.0011f};
    switch (rng() % 4) {
    case 0:
        for (unsigned i = 0; i < 3; ++i) Word(0x1a8 + 4 * i) = 0;
        break;
    case 1:
        for (unsigned i = 0; i < 3; ++i) Word(0x1a8 + 4 * i) = F(kSmall[rng() % 7]);
        break;
    default:
        for (unsigned i = 0; i < 3; ++i) Word(0x1a8 + 4 * i) = F(Quarter(rng) * 0.5f);
        break;
    }
}

// A second Sims 1 camera (the one the manager switches from: CopyStateFrom 0xb49360's source), built by the side's
// constructor like the first, and its smoothers, orientation and heading offset planted.
alignas(16) uint8_t gSource[0x480];

uint32_t &SourceWord(unsigned off) { return *reinterpret_cast<uint32_t *>(gSource + off); }

void ConstructSource(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    std::memset(gSource, 0xa5, sizeof gSource);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0xb45b70)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraSmoothSims1ControllerConstructor()));
    drawfx::Note("source constructed", uint32_t(ctor(gSource, nullptr, 1) == gSource));
    vtfaces::CallSlot(gSource + S1::kBehaviorOffset, 1, 0, nullptr); // the manager's reference
    for (unsigned off : {0xb8u, 0xd4u, 0xf0u, 0x10cu, 0x128u, 0x144u}) {
        SourceWord(off + 0xc) = F(off == 0xb8 ? Quarter(rng) * 3.0f : Zoom(rng) - 1.0f);
        SourceWord(off + 0x10) = F(off == 0xb8 ? Quarter(rng) * 3.0f : Zoom(rng) + 1.5f);
        gSource[off + 0x14] = uint8_t(rng() % 2);
    }
    for (unsigned i = 0; i < 3; ++i) {
        SourceWord(0x160 + 0xc + 4 * i) = F(Quarter(rng) * 4.0f - 1.0f);
        SourceWord(0x160 + 0x18 + 4 * i) = F(Quarter(rng) * 4.0f + 1.5f);
    }
    gSource[0x160 + 0x24] = uint8_t(rng() % 2);
    for (unsigned i = 0; i < 4; ++i) SourceWord(0x1ec + 4 * i) = F(Quarter(rng));
    SourceWord(0x1fc) = F(Quarter(rng) * 3.0f);
}

// The count left (the manager's reference: the copy's own reference released), then destroyed in place (flag 0).
void DestroySource()
{
    drawfx::Note("source count", *reinterpret_cast<uint32_t *>(gSource + 0x46c));
    vtfaces::CallSlot(gSource + S1::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{0}.data());
}

void BuildWithSource(uint32_t seed, drawfx::Cells &cells)
{
    s1fx::Build(seed, cells);
    drawfx::AddRange(gSource, sizeof gSource, 0x7a000000);
}

void Finish()
{
    camfx::w.manager.Drop();
    NoteObject();
    Destroy();
    NoteWorld();
}

} // namespace

// Generic slot 0 (0xb48cc0): Init once or twice, the common system's effects manager (held at +0x440) one of two fakes
// or none each time, over a planted one or none: the reset (Reset 0xb4a000, each side's), the two notifications, the 23 message ids, the
// counts. Narrowing (a demand beyond what the game ensures): the framework always answers the common system (the app's
// first service; Init uses the answer unchecked).
DIFF_TEST(sg_camera_sims1_init, 0xb48cc0)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 init", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        if (rng() % 3 == 0) vtfaces::CallSlot(Face(kOwn), 2, 1, std::array<uint32_t, 1>{0x0ca29915u}.data());
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            const unsigned e = rng() % 4;
            s1m::s1mw.common.Returns(4, e < 2 ? static_cast<const void *>(&s1w.held[e]) : nullptr);
            drawfx::Note("init answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kGeneric), 0, 0, nullptr))));
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

// Generic slot 7 (0xb4a000): Reset once or twice over a camera in use: the manager's settings and the smoothers mid-move
// (Prepare), a follow target with its part (settings slot 2, sometimes following: slot 0), zoom curves and pitch lists
// (slots 6 / 7), the bookmarks, and every word Reset writes planted (the follow motion's smoothers with their started
// flags either way, the tolerances and steps, +0x1b8, +0x208, +0x270.., +0x444, the orientation and heading offset): the
// settings slots it calls run on each side's own bodies, the default lists' blocks allocated and freed (logged).
DIFF_TEST(sg_camera_sims1_reset, 0xb4a000)
{
    static const char *const kParts[] = {"", "head", "a_much_longer_part_name_past_sso"};
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 reset", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, rng() % 2 == 0, rng() % 2 == 0);
        if (rng() % 2) {
            const unsigned k = rng() % 3;
            CallSettings(2, {k == 2 ? 0u : P(&s1w.follow[k]), P(kParts[rng() % 3]), rng() % 4});
            if (rng() % 2) CallSettings(0, {1u});
        }
        if (rng() % 2) CallSettings(6, {List(rng() % 4), List(rng() % 4)});
        if (rng() % 2) CallSettings(7, {List(rng() % 4), List(3)});
        PlantBookmarks(rng, rng() % 4 == 0);
        for (unsigned off : {0x210u, 0x22cu}) {
            for (unsigned i = 0; i < 5; ++i) Word(off + 4 * i) = F(Quarter(rng) * 3.0f);
            Word(off) = rng() % 30;
            gS1[off + 0x14] = uint8_t(rng() % 2);
        }
        for (unsigned i = 0; i < 9; ++i) Word(0x248 + 4 * i) = F(Quarter(rng) * 3.0f);
        Word(0x248) = rng() % 30;
        gS1[0x248 + 0x24] = uint8_t(rng() % 2);
        for (unsigned off : {0xb8u, 0xd4u, 0xf0u, 0x10cu, 0x128u, 0x144u, 0x160u}) {
            Word(off) = rng() % 30;
            Word(off + 4) = F(Quarter(rng));
            Word(off + 8) = F(Quarter(rng));
        }
        for (unsigned off : {0x1b8u, 0x208u, 0x270u, 0x274u, 0x278u, 0x27cu, 0x444u, 0x1ecu, 0x1f0u, 0x1f4u, 0x1f8u, 0x1fcu,
                             0xacu, 0xb0u, 0x1a4u})
            Word(off) = rng() % 3 ? F(Quarter(rng) * 5.0f) : rng();
        gS1[0x202] = uint8_t(rng() % 2);
        gS1[0x206] = uint8_t(rng() % 2);
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            vtfaces::CallSlot(Face(kGeneric), 7, 0, nullptr);
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

// The message face's DoMessage(void *) (0xb46fd0, slot 3): one to six key messages, each a cRZMessage2Standard with the
// game's table (as the message server delivers them: GetType and GetData1 run the game's bodies on both sides), its id one
// of the 21 the body handles or another, its first value small, large (taken unsigned) or random, over planted follow
// smoothers (current, target, started either way) and rates / pan scale: the returns, every object word, and the five
// queries (the behaviour face's OnQuery stood in by s1fx::LogQuery: the event noted by its table and scalar value; OnQuery's
// own test is sg_camera_sims1_on_query) compared.
DIFF_TEST(sg_camera_sims1_do_message2, 0xb46fd0)
{
    static const uint32_t kIds[] = {0x4ca2991e, 0x0ca29915, 0x4ca2991f, 0x0ca29916, 0x6d41f7ab, 0xad41f8d8, 0xed40965a,
                                    0xed409660, 0x8ca29985, 0x4ca2994f, 0x4ca29940, 0x8ca29986, 0x2ca299bd, 0xaca299bb,
                                    0x2ca299be, 0xaca299bc, 0x2ca298e9, 0xcca298c4, 0x6dd2fa03, 0xaca2982a, 0xcca29895};
    alignas(16) static uint32_t message[0x2c / 4];
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 do message", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        std::memset(message, 0, sizeof message);
        Construct(ctx, original);
        InstallTables(true);
        Prepare(rng, rng() % 2 == 0, rng() % 2 == 0);
        for (unsigned off : {0x210u, 0x22cu}) {
            for (unsigned i = 0; i < 5; ++i) Word(off + 4 * i) = F(Quarter(rng) * 3.0f);
            Word(off) = rng() % 30;
            gS1[off + 0x14] = uint8_t(rng() % 2);
        }
        for (unsigned i = 0; i < 9; ++i) Word(0x248 + 4 * i) = F(Quarter(rng) * 3.0f);
        Word(0x248) = rng() % 30;
        gS1[0x248 + 0x24] = uint8_t(rng() % 2);
        for (unsigned off : {0x270u, 0x274u, 0x278u, 0x27cu}) Word(off) = F(Quarter(rng) * 5.0f);
        const unsigned calls = 1 + rng() % 6;
        for (unsigned k = 0; k < calls; ++k) {
            message[0] = P(ctx.image.At<void>(0xda4064));
            message[1] = 1;
            message[3] = rng() % 6 ? kIds[rng() % 21] : rng();
            switch (rng() % 4) {
            case 0: message[4] = 0x80000000u + rng() % 0x10000000u; break;
            case 1: message[4] = rng(); break;
            default: message[4] = rng() % 200; break;
            }
            message[5] = rng();
            drawfx::Note("do message", uint32_t(uint8_t(vtfaces::CallSlot(Face(kMessage), 3, 1, std::array<uint32_t, 1>{P(message)}.data()))));
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

// Own slot 4 (0xb4cd90): one to four frames, each with its velocity, the smoothing including counts past int's range
// (taken unsigned).
DIFF_TEST(sg_camera_sims1_step_point, 0xb4cd90)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 step point by velocity", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            PlantVelocity(rng);
            if (rng() % 4 == 0) CallSettings(12, {rng() % 2 ? rng() % 12 : rng()});
            vtfaces::CallSlot(Face(kOwn), 4, 2, std::array<uint32_t, 2>{rng(), P(s1w.args)}.data());
            NoteObject();
        }
        Finish();
    });
}

// Own slot 6 (0xb4a920): captures into bookmarks 0-6 and past them, the message each sends (the server logs it by
// content; the block's allocation and free logged).
DIFF_TEST(sg_camera_sims1_capture_bookmark, 0xb4a920)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 capture bookmark", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        PlantBookmarks(rng, rng() % 2 == 0);
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            const uint32_t index = rng() % 5 ? rng() % 7 : rng() % 3 ? 7 + rng() % 3 : rng();
            vtfaces::CallSlot(Face(kOwn), 6, 1, &index);
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

// Own slot 7 (0xb4a760): planted bookmarks (valid or not) restored, indices past 6 too; with no zoom levels only
// bookmarks that are not valid (a valid one's zoom is clamped to the levels, read before an empty list: the manager
// always gives a camera its levels).
DIFF_TEST(sg_camera_sims1_restore_bookmark, 0xb4a760)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 restore bookmark", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        const bool levels = rng() % 6 != 0;
        Prepare(rng, levels, false);
        PlantBookmarks(rng, !levels);
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            const uint32_t index = rng() % 6 ? rng() % 7 : rng() % 2 ? 7 : rng();
            vtfaces::CallSlot(Face(kOwn), 7, 1, &index);
            NoteObject();
            NoteWorld();
            if (levels && rng() % 3 == 0) { // a capture in between (the game's save / restore keys)
                const uint32_t to = rng() % 7;
                vtfaces::CallSlot(Face(kOwn), 6, 1, &to);
            }
        }
        Finish();
    });
}

// Generic slot 8 (0xb49af0): no node, or a scene node at the end of a chain of one to three; placed or not; the bounds
// empty, inverted on an axis, or a box; with zoom levels or none; the heading index inside the heading list (the body
// reads the list there unchecked: the manager gives a camera its headings first).
DIFF_TEST(sg_camera_sims1_place, 0xb49af0)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 place on scene", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, true);
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            const uint32_t node = rng() % 6 ? s1m::Node() : 0;
            vtfaces::CallSlot(Face(kGeneric), 8, 1, &node);
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

// Own slot 8 (0xb49360): the state copied from a second Sims 1 camera (built by the side's constructor), from the camera
// itself, or from a controller that is not a Sims 1 one (its QueryInterface answers false: nothing copied); the answer
// the source's count after the copy's reference is released (0 when nothing was copied).
DIFF_TEST(sg_camera_sims1_copy_state, 0xb49360)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 copy state", 300, &BuildWithSource, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        for (unsigned i = 0; i < 4; ++i) Word(0x1ec + 4 * i) = F(Quarter(rng));
        Word(0x1fc) = F(Quarter(rng) * 3.0f);
        ConstructSource(ctx, original, rng);
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            const unsigned pick = rng() % 6;
            const uint32_t from = pick < 4 ? P(gSource) : pick == 4 ? P(gS1) : s1m::Other();
            drawfx::Note("copy answer", vtfaces::CallSlot(Face(kOwn), 8, 1, &from));
            NoteObject();
        }
        DestroySource();
        Finish();
    });
}

// Own slot 13 (0xb4cec0): the pose at a zoom distance, from the current values or the targets; interpolation on or off,
// pitch list A empty or one of the lists (B six long), the slope, the follow offset, the orientation and heading offset
// planted, the up vector sometimes tilted (s1m::Build). With interpolation on and list A not empty, the lists cover the
// levels (the body reads both at the zoom segment's indices unchecked: the manager gives the pitches with the levels);
// otherwise interpolation is turned off.
DIFF_TEST(sg_camera_sims1_compute_pose, 0xb4cec0)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 compute pose", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, rng() % 4 != 0, false);
        const unsigned a = rng() % 5;
        if (a < 4) CallSettings(7, {List(a), List(3)});
        CallSettings(1, {uint32_t(rng() % 4 != 0)});
        CallSettings(8, {F(Quarter(rng) * 2.0f)});
        for (unsigned i = 0; i < 3; ++i) s1w.args[i] = Quarter(rng) * 2.0f;
        CallSettings(3, {P(s1w.args)});
        float q[4], norm = 0.0f;
        for (float &c : q) c = Quarter(rng), norm += c * c;
        if (norm == 0.0f) q[3] = 1.0f, norm = 1.0f;
        const float scale = rng() % 3 ? 1.0f / std::sqrt(norm) : 1.0f; // usually unit, as the orientation is kept
        for (unsigned i = 0; i < 4; ++i) Word(0x1ec + 4 * i) = F(q[i] * scale);
        Word(0x1fc) = F(Quarter(rng) * 3.0f);
        const uint32_t sizeA = (Word(0x98) - Word(0x94)) / 4, sizeB = (Word(0xa4) - Word(0xa0)) / 4;
        const uint32_t levels = (Word(0x74) - Word(0x70)) / 4, need = levels < 2 ? 1 : levels;
        if (gS1[0x205] && sizeA != 0 && (sizeA < need || sizeB < need)) CallSettings(1, {0});
        NoteObject();
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            float *const v = s1w.args + 4;
            for (unsigned i = 0; i < 8; ++i) v[i] = -7.0f;
            const float distance = rng() % 4 ? Zoom(rng) : Quarter(rng) * 100.0f;
            const uint32_t r = vtfaces::CallSlot(Face(kOwn), 13, 4,
                                                 std::array<uint32_t, 4>{P(v), P(v + 4), F(distance), rng() % 2}.data());
            drawfx::Note("pose answer is the orientation", uint32_t(r == P(v + 4)));
            for (unsigned i = 0; i < 8; ++i) drawfx::NoteFloat("pose", v[i]);
            if (rng() % 2) PlantVelocity(rng), vtfaces::CallSlot(Face(kOwn), 4, 2, std::array<uint32_t, 2>{0, P(s1w.args + 16)}.data());
        }
        Finish();
    });
}

// A float for a saved state: mostly around `centre`, sometimes far off either way.
uint32_t SavedFloat(std::mt19937 &rng, float centre, float spread)
{
    return F(rng() % 5 ? centre + Quarter(rng) * spread : Quarter(rng) * 400.0f);
}

// A saved state as SaveState 0xb4aa40 writes it (and as older saves hold it): the version (old 0-2, 3 without the two
// words, 4 the current, or later), then the old single state or a bookmark count (0-7, sometimes more, clamped) and that
// many bookmarks, valid or not, their indices in and around the lists and their zoom past either end of the levels.
uint8_t ScriptSavedState(std::mt19937 &rng)
{
    static const uint8_t kVersions[] = {0, 1, 2, 2, 3, 4, 4, 4, 5, 0xff};
    const uint8_t version = kVersions[rng() % 10];
    s1m::Input(version);
    auto index = [&](int span, int low) { return rng() % 4 ? uint32_t(int32_t(rng() % span) + low) : rng(); };
    auto heading = [&] { return rng() % 4 ? uint32_t(int32_t(rng() % 15) - 5) : FarIndex(rng); };
    if (version < 3) {
        s1m::Input(index(9, -2));
        s1m::Input(heading());
        for (unsigned i = 0; i < 3; ++i) s1m::Input(SavedFloat(rng, 0.0f, 8.0f));
        if (version == 2) {
            static const float kBlend[] = {0.0f, 1.0f, -0.25f, 1.25f, 0.5f};
            s1m::Input(F(rng() % 2 ? kBlend[rng() % 5] : Quarter(rng)));
        }
        return version;
    }
    // Past 7, the first clamped count (8) half the time; every count past 7 has its bookmarks scripted too, so a body
    // reading one too many shows in the getter log.
    const uint32_t count = rng() % 6 ? rng() % 8 : rng() % 2 ? 8 : 9 + rng() % 247;
    s1m::Input(count);
    for (uint32_t i = 0; i < (std::min)(count, 9u); ++i) {
        const uint32_t valid = rng() % 4 ? 1 + rng() % 2 * (rng() % 255) : 0;
        s1m::Input(valid);
        if (!valid) continue;
        s1m::Input(index(9, -2));
        s1m::Input(rng() % 3);
        s1m::Input(rng() % 3 ? F(Zoom(rng)) : SavedFloat(rng, 40.0f, 60.0f));
        s1m::Input(heading());
        s1m::Input(rng() % 3);
        s1m::Input(SavedFloat(rng, 0.0f, 7.0f));
        s1m::Input(SavedFloat(rng, 0.5f, 1.0f));
        for (unsigned k = 0; k < 3; ++k) s1m::Input(SavedFloat(rng, 0.0f, 8.0f));
        if (version >= 4) s1m::Input(rng() % 2 ? 0xffffffffu : rng()), s1m::Input(rng());
    }
    return version;
}

// Generic slot 11 (0xb48f30): a saved state read back from the stream (each getter logged with where it writes) over a
// prepared camera with the bookmarks planted, the zoom curves sometimes given (settings slot 6). Narrowings (demands
// beyond what the game ensures): the old format comes only with headings (the heading list is read at the index
// unchecked), the newer only with zoom levels (each valid bookmark's zoom is clamped to both ends of the levels read
// unchecked, and bookmark 0 is restored), and curve B is never empty when curve A is not (read unchecked).
DIFF_TEST(sg_camera_sims1_load_state, 0xb48f30)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 load state", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        s1m::s1mw.inputCount = s1m::s1mw.inputAt = 0;
        const uint8_t version = ScriptSavedState(rng);
        Prepare(rng, version >= 3, version < 3);
        if (rng() % 3) {
            unsigned a = rng() % 4, b = rng() % 4;
            if (!s1w.lists[a]->empty() && s1w.lists[b]->empty()) b = 3;
            CallSettings(6, {List(a), List(b)});
        }
        PlantBookmarks(rng, rng() % 5 == 0);
        const uint32_t stream = s1m::IStream();
        drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kGeneric), 11, 1, &stream))));
        drawfx::Note("script read", s1m::s1mw.inputAt);
        NoteObject();
        Finish();
    });
}

// Generic slot 10 (0xb4aa40): the saved state written to the stream (each setter logged with its value): bookmark 0
// captured first (its message sent), then the planted bookmarks, valid or not.
DIFF_TEST(sg_camera_sims1_save_state, 0xb4aa40)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 save state", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        PlantBookmarks(rng, rng() % 5 == 0);
        const uint32_t stream = s1m::OStream();
        drawfx::Note("answer", uint32_t(uint8_t(vtfaces::CallSlot(Face(kGeneric), 10, 1, &stream))));
        NoteObject();
        Finish();
    });
}

namespace {

// The viewer's local transform for SetPose: the camera's own position and orientation as they stand when it is asked
// (+0x2c, +0x38: what a viewer that already follows the camera holds), each word moved by gUlps steps, the rotation
// negated with gNegate; or, with gDrawn, s1mw.local as drawn.
int32_t gUlps[7];
bool gNegate, gDrawn;

uint32_t ViewerLocal(drawfx::Fake &, const uint32_t *a)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(a[0]));
    for (unsigned k = 0; k < 7; ++k) {
        if (gDrawn) {
            out[k] = s1m::s1mw.local[k];
            continue;
        }
        float v = std::bit_cast<float>(Word(0x2c + 4 * k));
        if (gNegate && k >= 3) v = -v;
        out[k] = std::bit_cast<float>(std::bit_cast<uint32_t>(v) + uint32_t(gUlps[k]));
    }
    return a[0];
}

int32_t DrawUlps(std::mt19937 &rng)
{
    static constexpr int32_t kSteps[] = {0, 0, 0, 1, -1, 31, -31, 32, -32, 33, -33, 5000};
    return rng() % 3 ? 0 : kSteps[rng() % std::size(kSteps)];
}

} // namespace

// Settings slot 28 (0xb4bce0): one to three poses (a position and an orientation drawn, the orientation sometimes
// pointing away from the current one), the viewer node null or the fake 524, whose local transform is the camera's own
// (as it stands after the two setters) with words moved by 0 to 5000 ulps around the 32-ulp edge, its rotation sometimes
// negated, or drawn apart; the message server's cell sometimes null. SetTransform logs the transform, the server the
// posted message by content.
DIFF_TEST(sg_camera_sims1_set_pose, 0xb4bce0)
{
    s1fx::Scope scope;
    sgfx::CheckSides(ctx, "sims 1 set pose", 300, &s1fx::Build, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, false, false);
        s1m::s1mw.viewer.On(53, &ViewerLocal);
        if (rng() % 4 == 0) *GameAddress<uint32_t>(s1m::kServer2Cell) = 0;
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            for (unsigned i = 0; i < 3; ++i) s1w.args[i] = Quarter(rng) * 40.0f;
            for (unsigned i = 0; i < 4; ++i) s1w.args[4 + i] = Quarter(rng);
            gDrawn = rng() % 6 == 0;
            gNegate = rng() % 3 == 0;
            for (int32_t &u : gUlps) u = DrawUlps(rng);
            for (float &f : s1m::s1mw.local) f = Quarter(rng) * 8.0f;
            const uint32_t viewer = rng() % 5 ? s1m::Viewer() : 0u;
            CallSettings(28, {viewer, P(s1w.args), P(s1w.args + 4)});
            NoteObject();
            NoteWorld();
        }
        Finish();
    });
}

namespace {

// A list of `n` values: `base` plus quarter steps times `spread`.
void FillList(unsigned i, uint32_t n, float base, float spread, std::mt19937 &rng)
{
    s1w.lists[i]->clear();
    for (uint32_t k = 0; k < n; ++k) s1w.lists[i]->push_back(base + Quarter(rng) * spread);
}

// The follow motion's smoothers (+0x20c turn, +0x228 tilt, +0x244 pan) mid-move: steps, tolerances, current (zero on some
// seeds: the "was it moving" tests), target, started.
void PlantFollowMotion(std::mt19937 &rng)
{
    for (unsigned off : {0x20cu, 0x228u}) {
        Word(off + 4) = rng() % 30;
        Word(off + 8) = F(Quarter(rng) * 0.25f);
        Word(off + 0xc) = F(Quarter(rng) * 0.5f);
        Word(off + 0x10) = rng() % 3 ? F(Quarter(rng) * 12.0f) : 0u;
        Word(off + 0x14) = F(Quarter(rng) * 12.0f);
        gS1[off + 0x18] = uint8_t(rng() % 2);
    }
    Word(0x248) = rng() % 30;
    Word(0x24c) = F(Quarter(rng) * 0.25f);
    Word(0x250) = F(Quarter(rng) * 0.5f);
    const bool still = rng() % 3 == 0;
    for (unsigned i = 0; i < 3; ++i) {
        Word(0x254 + 4 * i) = still ? 0u : F(Quarter(rng) * 3.0f);
        Word(0x260 + 4 * i) = F(Quarter(rng) * 3.0f);
    }
    gS1[0x26c] = uint8_t(rng() % 2);
}

} // namespace

// Generic slot 9 (0xb4c1b0): one to three frames over a camera in use. The manager's settings (Prepare: zoom levels and
// headings given; the second level list sometimes sized like the levels: a field-of-view curve, or all zero: the
// orthographic view), the zoom curves (slot 6: sized like the levels, or any), the pitch lists (slot 7), interpolation,
// slope and follow offset (slots 1, 8, 3), following (slot 0) a target (slot 2: either scene node or none, part name
// empty, short or past the small-string buffer, an id), the resolved node planted (one of the three nodes, counted),
// each node's world transform drawn or put near the point's target (inside or outside the dead zone), the follow motion's
// smoothers mid-move, the heading move sometimes not started and the headings sometimes outside 0..2pi, DoMessage's flag, the zoom word, the pan scale, the dead zone (0 to 30); the manager (slot 2, held
// on some seeds), the viewer (BuildFrame: entry count, ancestors) or none each frame. OnQuery (ours or the image's with the side)
// takes each event, the marker its point, the viewer its projection and transforms, the effects manager the detail.
// Narrowings (demands beyond what the game ensures): the zoom levels and headings are never empty (read at their indices
// unchecked), the manager is always set (asked unchecked), with interpolation on and pitch list A not empty the pitch
// lists cover the levels (as compute_pose), and the follow target is a scene node (used as one unchecked).
DIFF_TEST(sg_camera_sims1_update, 0xb4c1b0)
{
    static const char *const kParts[] = {"", "head", "a_much_longer_part_name_past_sso"};
    static const float kDeadZones[] = {0.0f, 0.5f, 1.0f, 3.0f, 30.0f};
    s1fx::Scope scope;
    s1fx::FrameScope frame;
    sgfx::CheckSides(ctx, "sims 1 update", 300, &s1fx::BuildFrame, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        const uint32_t levelsList = s1w.lists[0]->empty() ? 3 : 0;
        Prepare(rng, true, true);
        const uint32_t levels = (Word(0x74) - Word(0x70)) / 4;
        switch (rng() % 4) {
        case 0: FillList(2, levels, 0.0f, 0.0f, rng), CallSettings(4, {List(levelsList), List(2)}); break;
        case 1: FillList(2, levels, 1.0f, 0.25f, rng), CallSettings(4, {List(levelsList), List(2)}); break;
        default: break;
        }
        switch (rng() % 3) {
        case 0:
            FillList(1, levels, 1.0f, 0.5f, rng);
            FillList(2, levels, 200.0f, 40.0f, rng);
            CallSettings(6, {List(1), List(2)});
            break;
        case 1: CallSettings(6, {List(rng() % 4), List(rng() % 4)}); break;
        default: break;
        }
        const unsigned a = rng() % 5;
        if (a < 4) CallSettings(7, {List(a), List(3)});
        CallSettings(1, {uint32_t(rng() % 4 != 0)});
        CallSettings(8, {F(Quarter(rng) * 2.0f)});
        for (unsigned i = 0; i < 3; ++i) s1w.args[i] = Quarter(rng) * 2.0f;
        CallSettings(3, {P(s1w.args)});
        const uint32_t sizeA = (Word(0x98) - Word(0x94)) / 4, sizeB = (Word(0xa4) - Word(0xa0)) / 4;
        const uint32_t need = levels < 2 ? 1 : levels;
        if (gS1[0x205] && sizeA != 0 && (sizeA < need || sizeB < need)) CallSettings(1, {0});
        CallSettings(0, {uint32_t(rng() % 4 != 0)});
        Fake *const nodes[3] = {&s1w.follow[0], &s1w.follow[1], &s1w.resolved};
        const unsigned target = rng() % 4;
        CallSettings(2, {target < 2 ? P(nodes[target]) : 0u, rng() % 5 ? P(kParts[rng() % 3]) : 0u, rng() % 3});
        if (rng() % 3) {
            Fake *const r = nodes[rng() % 3];
            Word(0x1c0) = P(r), ++r->refs;
        }
        float around[3];
        for (unsigned i = 0; i < 3; ++i) around[i] = std::bit_cast<float>(Word(0x178 + 4 * i)) + s1w.args[i];
        for (Fake *n : nodes)
            if (rng() % 2) PlantWorld(*n, rng, around);
        PlantFollowMotion(rng);
        // The heading move not started yet (as before Reset) and the headings outside 0..2pi (SetHeadings takes them as
        // given), so the first target's unwrapped value shows.
        if (rng() % 3 == 0) gS1[0xcc] = 0, gS1[0x201] = 0;
        if (rng() % 3 == 0) {
            float *const h = reinterpret_cast<float *>(uintptr_t(Word(0x198)));
            for (uint32_t i = 0; i < (Word(0x19c) - Word(0x198)) / 4; ++i) h[i] += rng() % 2 ? 7.0f : -7.0f;
        }
        gS1[0x206] = uint8_t(rng() % 3 == 0);
        Word(0x208) = uint32_t(int32_t(rng() % 200) - 100);
        Word(0x278) = F(Quarter(rng) * 2.0f);
        Word(0x444) = F(kDeadZones[rng() % 5]);
        SetFrameManager();
        NoteObject();
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            const uint32_t args[2] = {rng() % 4 ? 16 + rng() % 40 : rng(), rng() % 5 ? P(&s1fw.viewer) : 0u};
            // Through the table, or (our side, odd frames) the hook's adapter as the game reaches 0xb4c1b0.
            if (!original && k % 2)
                cTSCameraSmoothSims1ControllerAdapters::Update(
                    Face(kGeneric), nullptr, args[0], reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(uintptr_t(args[1])));
            else
                vtfaces::CallSlot(Face(kGeneric), 9, 2, args);
            NoteObject();
            NoteFrameWorld();
        }
        Finish();
        NoteFrameWorld();
    });
}

// The behaviour face's OnQuery (0xb48110, slot 4): one to six events over a camera in use (Prepare: zoom levels and
// headings given, their indices, the smoothers mid-move; the bookmarks planted; the zoom word +0x208, the zoom scale
// +0xb0, the pan repeat count +0x1b8, the heading offset +0x1fc and the orientation turn +0x1ec drawn; the heading move
// sometimes not started and the headings sometimes outside 0..2pi), on the per-frame world (the manager set: its viewer
// answers the entry's field of view, the view, and both projections). Each event is one the body handles (the 23, as
// the input map and DoMessage(void *) 0xb46fd0 / Update 0xb4c1b0 build them: a cScalarEvent<float> for the pans and
// headings, the key + 0x33.. for the bookmarks (in range or not), a cVectorEvent<int> for the wheel and the mouse (zero,
// equal or either larger), a cVectorEvent<cVector<3>> for the moves, a quaternion for OrientRelative), a camera event it
// leaves to the generic controller, or random; ZoomIn drawn often, and some turns landing exactly on a listed heading.
// The answer, every object word and the world compared after each.
// Narrowings (demands beyond what the game ensures): the zoom levels are never empty (ContinueZoomMovement reads the
// level and counts the levels unchecked), the manager is always set and answers a viewer (asked unchecked).
DIFF_TEST(sg_camera_sims1_on_query, 0xb48110)
{
    static const uint32_t kFloatIds[] = {s1camevents::kAxis1.mId, s1camevents::kAxis2.mId,
                                         camevents::kContHeadingRelative.mId, camevents::kStartHeadingRelative.mId};
    static const uint32_t kKeyIds[] = {s1camevents::kSavePosition.mId, s1camevents::kRestorePosition.mId,
                                       s1camevents::kRestorePositionWithoutInterpolation.mId};
    static const uint32_t kMotionIds[] = {s1camevents::kStartZoomMovement.mId, s1camevents::kContinueZoomMovement.mId,
                                          s1camevents::kContinueRotMovement.mId};
    static const uint32_t kVectorIds[] = {camevents::kMoveTo.mId, camevents::kMoveToImmediateAndStopMotion.mId,
                                          camevents::kMoveToRelative.mId};
    static const uint32_t kNullIds[] = {camevents::kZoomIn.mId,          camevents::kZoomOut.mId,
                                        s1camevents::kZoomInMax.mId,     s1camevents::kZoomOutMax.mId,
                                        camevents::kRotateLeft.mId,      camevents::kRotateRight.mId,
                                        camevents::kOrient.mId,          camevents::kViewerUpdated.mId,
                                        s1camevents::kStartTransMovement.mId};
    static const float kPans[] = {0.0f, 1.0f, -1.0f, 0.25f, -3.5f};
    s1fx::Scope scope;
    s1fx::FrameScope frame;
    sgfx::CheckSides(ctx, "sims 1 on query", 300, &s1fx::BuildFrame, [&](bool original, std::mt19937 &rng) {
        Construct(ctx, original);
        InstallTables();
        Prepare(rng, true, true);
        PlantBookmarks(rng, rng() % 5 == 0);
        if (rng() % 3 == 0) gS1[0xcc] = 0;
        if (rng() % 3 == 0) {
            float *const h = reinterpret_cast<float *>(uintptr_t(Word(0x198)));
            for (uint32_t i = 0; i < (Word(0x19c) - Word(0x198)) / 4; ++i) h[i] += rng() % 2 ? 7.0f : -7.0f;
        }
        Word(0x208) = uint32_t(int32_t(rng() % 200) - 100);
        Word(0xb0) = F(rng() % 4 ? Quarter(rng) * 0.25f : 1.0f / 120.0f);
        Word(0x1b8) = F(rng() % 3 ? float(rng() % 6) : Quarter(rng) * 4.0f);
        Word(0x1fc) = F(Quarter(rng) * 3.0f);
        for (unsigned i = 0; i < 4; ++i) Word(0x1ec + 4 * i) = F(Quarter(rng));
        gS1[0x200] = uint8_t(rng() % 2);
        SetFrameManager();
        NoteObject();
        const unsigned calls = 1 + rng() % 6;
        for (unsigned k = 0; k < calls; ++k) {
            uint32_t *const event = reinterpret_cast<uint32_t *>(s1w.args);
            std::memset(s1w.args, 0, sizeof s1w.args);
            event[0] = rng(); // the event's table (not read)
            uint32_t type = 0;
            switch (rng() % 8) {
            case 0:
            case 1:
                type = kFloatIds[rng() % std::size(kFloatIds)];
                event[1] = F(rng() % 2 ? kPans[rng() % std::size(kPans)] : Quarter(rng) * 2.0f);
                break;
            case 2:
                type = kKeyIds[rng() % std::size(kKeyIds)];
                event[1] = rng() % 4 ? 0x33 + rng() % 7 : rng() % 2 ? 0x32u : rng();
                break;
            case 3:
            case 4: {
                type = kMotionIds[rng() % std::size(kMotionIds)];
                const int32_t x = rng() % 4 ? int32_t(rng() % 120) - 60 : 0, y = rng() % 4 ? int32_t(rng() % 120) - 60 : 0;
                event[1] = uint32_t(x);
                event[2] = uint32_t(rng() % 5 ? y : rng() % 2 ? x : -x);
                // Sometimes a turn alone whose heading lands exactly on a listed one (the first not below it), so the
                // search's >= shows.
                if (type == s1camevents::kContinueRotMovement.mId && x != 0 && rng() % 3 == 0) {
                    event[2] = 0;
                    const float heading = std::bit_cast<float>(Word(0xc4)) - float(x) * 0.003f;
                    float *const h = reinterpret_cast<float *>(uintptr_t(Word(0x198)));
                    const uint32_t count = (Word(0x19c) - Word(0x198)) / 4;
                    uint32_t i = 0;
                    while (i < count && !(h[i] >= heading)) ++i;
                    if (i < count) h[i] = heading;
                }
                break;
            }
            case 5:
                type = kVectorIds[rng() % std::size(kVectorIds)];
                for (unsigned i = 1; i < 4; ++i) event[i] = F(Quarter(rng) * 6.0f);
                break;
            case 6:
                // ZoomIn often (it reads the restored-zoom flag a ContinueZoomMovement sets).
                type = rng() % 4 ? rng() % 3 ? kNullIds[rng() % std::size(kNullIds)] : camevents::kZoomIn.mId
                                 : camevents::kOrientRelative.mId;
                for (unsigned i = 1; i < 5; ++i) event[i] = F(Quarter(rng));
                break;
            default: type = rng(); break;
            }
            const uint32_t args[3] = {type, rng() % 3 ? 0u : rng(), P(event)};
            // Through the table, or (our side, odd events) the hook's adapter as the game reaches 0xb48110.
            const uint32_t r = !original && k % 2
                                   ? uint32_t(cTSCameraSmoothSims1ControllerAdapters::OnQuery(
                                         Face(kBehavior), nullptr, args[0], args[1], reinterpret_cast<void *>(uintptr_t(args[2]))))
                                   : vtfaces::CallSlot(Face(kBehavior), 4, 3, args);
            drawfx::Note("on query", uint32_t(uint8_t(r)));
            NoteObject();
            NoteFrameWorld();
        }
        Finish();
        NoteFrameWorld();
    });
}
