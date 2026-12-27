// Differential test for nTSSG::cAnimatable's carrying slot (lane 261127q; src/sg/AnimatableCarry.cpp): cIAnimatable
// slot 9 CarryOutTransfer (0x274c20). Hook shape: the original runs on the same fakes as ours.
//
// The animatable is a wide fake whose virtual-base word 2 is its cIObject (slot 120 GetOwner, the owner). `this` is the
// animatable + 0x1bc, as the vtordisp thunks hand it. The request is a wide fake answering the cIAnimRequest getters
// the carry primitives fill (PrimT71 and PrimS2A set the status 0x65 / 0x66, the object, the source or target and its
// slot). The app singleton (cell 0x10cc288; slot 26 its object table, slot 29 FindObject: the carried object first,
// the target second), the carried object (cTSObject 71 linked object, 74 container slot, 13 attribute, 170 / 171 / 174
// the moves), its container, the target, the owner (47 id, 36 level, 9 the model face) and the model (word 1 its
// references, word 2 its composition node: slot 54 the world transform, through the hidden result pointer) are wide
// fakes. Stood in on both sides (shape::StandIn over the image's function and ours): 0x7e8aa0 (the slot snap check,
// CanSnapIntoSlot) and ObjectPlacement::Validate 0x7e8c60. Ours and the original reach the verified world helpers (PositionToTileCentre,
// AngleToNotch, FacingToNotchOffset, RotateByQuaternion) each on its own side.
//
// Compared after each run: the event log (calls with their arguments, the positions and facings by value), the result's
// low byte (the image leaves the rest of eax), the fakes, the references and the cell.
//
// Narrowings (docs/lane/test.md): the model face is written exactly when FindModelInterface answers true (a
// QueryInterface; a true answer with nothing written would read a null model on both sides). The world transform's
// floats are finite (the game's transforms are; NaN reaching atan2 is the CRT's business, not the body's). No throw path.
#include "code_patch.h"
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "world/ObjectPlacement.h"
#include "simantics/PrimSpatialHelpers.h"
#include "sg/cAnimatableFaces.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using namespace svcfx;
using nTSSG::animatable_faces::cAnimatableAdapters;
using sgwide::W;

constexpr uint32_t kCells[] = {kAppCell};
constexpr char kCellKinds[] = "p";
constexpr uint32_t kFace = 0x1bc; // CarryOutTransfer's `this`: the cIAnimatable face

enum : uint32_t { evSnap = 0x91, evPlace = 0x92, evFacing = 0x93, evPosition = 0x94 };

uint32_t Al(uint32_t v) { return 0xabcd0000u | (v & 0xff); }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }

enum : unsigned {
    wThis = 0,
    wObj,
    wReq,
    wApp,
    wObjects,
    wObject,
    wContainer,
    wTarget,
    wOwner,
    wModel,
    wModelUnk,
    wNode,
    wEnd,
};
static_assert(wEnd <= sgwide::kWide);

struct Draw {
    uint32_t state, intAC, flags, int7C, int9C;
    uint32_t object, target, linked, linkedIsOwner, slot, containerId, ownerId, level, step;
    uint32_t model, snapOk, placeOk;
    float xf[7];
};
Draw gD;
unsigned gFinds;

// ---- customs ----
uint32_t FindObject(sgwide::Wide *, uint32_t *) // (id): the carried object, then the target
{
    const unsigned n = gFinds++;
    if (n == 0) return gD.object ? P(&W(wObject)) : 0u;
    return gD.target ? P(&W(wTarget)) : 0u;
}
uint32_t Model(sgwide::Wide *, uint32_t *args) // (class, iid, &model)
{
    if (gD.model) {
        sgwide::Out(args, 2, P(&W(wModel)));
        ++W(wModelUnk).refs;
    }
    return Al(gD.model);
}
uint32_t WorldTransform(sgwide::Wide *, uint32_t *args) // (&result): 7 floats, translation then quaternion
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gD.xf, sizeof gD.xf);
    return args[0];
}
uint32_t SetFacing(sgwide::Wide *, uint32_t *args) // (&facing, flag)
{
    Ev(evFacing), Ev(*reinterpret_cast<const uint32_t *>(uintptr_t(args[0])));
    return 0;
}
uint32_t SetPosition(sgwide::Wide *, uint32_t *args) // (&position, 0, flag)
{
    const uint32_t *const p = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    Ev(evPosition), Ev(p[0]), Ev(p[1]), Ev(p[2]);
    return 0;
}

// ---- stand-ins (both sides): shape::StandIn over the image's function and ours ----
// 0x7e8aa0 (object, container, slot, snap state): callers read al.
uint32_t __cdecl StandSnap(void *object, void *container, int32_t slot, void *state)
{
    Ev(evSnap), Ev(Norm(P(object))), Ev(Norm(P(container))), Ev(uint32_t(slot)), Ev(P(state));
    return Al(gD.snapOk);
}
// 0x7e8c60 ObjectPlacement::Validate (object, position, facing, two sizes, word, flags): callers read al.
uint32_t __cdecl StandPlace(void *object, const uint32_t *position, const uint32_t *facing, float a, float b, uint32_t c,
                            uint32_t d)
{
    Ev(evPlace), Ev(Norm(P(object)));
    Ev(position[0]), Ev(position[1]), Ev(position[2]), Ev(*facing);
    Ev(Bits(a)), Ev(Bits(b)), Ev(c), Ev(d);
    return Al(gD.placeOk);
}

struct Fixture {
    Globals globals;
    shape::StandIn snap{0x7e8aa0u, &primspatial::SpatialChecks::CanSnapIntoSlot, &StandSnap};
    shape::StandIn place{0x7e8c60u, &ObjectPlacement::Validate, &StandPlace};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
    }
};

void Wire()
{
    W(wThis).Base(2, &W(wObj));
    W(wObj).Set(120, 0, &W(wOwner));

    sgwide::Wide &req = W(wReq);
    req.Set(52, 0, gD.state);
    req.Set(53, 0, gD.intAC);
    req.Set(28, 0, gD.flags);
    req.Set(48, 0, gD.int7C);
    req.Set(50, 0, gD.int9C);
    req.Set(23, "d");
    req.Set(19, "d");
    req.Set(21, "d");

    W(wApp).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &FindObject);

    sgwide::Wide &object = W(wObject);
    object.Set(71, 0, !gD.linked ? 0u : gD.linkedIsOwner ? P(&W(wOwner)) : P(&W(wContainer)));
    object.Set(74, 0, Junk16(gD.slot));
    object.Set(13, "d", Junk16(gD.step));
    object.Set(174, "pdd");
    object.Set(170, "pd", 0u, &SetFacing);
    object.Set(171, "pdd", 0u, &SetPosition);
    W(wContainer).Set(47, 0, Junk16(gD.containerId));

    sgwide::Wide &owner = W(wOwner);
    owner.Set(47, 0, Junk16(gD.ownerId));
    owner.Set(36, 0, Junk16(gD.level));
    owner.Set(9, "ddp", 0u, &Model);

    W(wModel).Base(1, &W(wModelUnk));
    W(wModel).Base(2, &W(wNode));
    W(wNode).Set(54, "p", 0u, &WorldTransform);
}

float Coord(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(gen() % 64)) * 10.0f + 5.0f; // a tile centre
    case 3: return float(int(gen() % 64)) * 10.0f;        // a tile edge
    default: return float(int32_t(gen() % 200000) - 50000) / 97.0f;
    }
}

void DrawCase(std::mt19937 &gen)
{
    Draw &d = gD;
    d.state = Pick(gen, {0x65, 0x65, 0x65, 0x66, 0x66, 0x66, 0x66, 0x67, 0x68, 0x64, 0x69, 0, 0xffffffffu, 0x80000000u,
                         0x7fffffffu, 0x10065u, gen()});
    d.intAC = Pick(gen, {0, 1, 0x7fff, 0x8000, 0xffff, 0x10000u, 0x12348001u, gen()});
    d.flags = Pick(gen, {0, 1, 2, 3, 0xffffffffu, 0xfffffffeu, gen()});
    d.object = gen() % 8 != 0;
    d.target = gen() % 6 != 0;
    d.linked = gen() % 6 != 0;
    d.linkedIsOwner = gen() % 2;
    // Ids at the 16-bit sign boundary, equal often (container and owner; container and the source GetTargetId).
    d.ownerId = Pick(gen, {1, 0x7fff, 0x8000, 0xffff, gen() & 0xffff});
    d.containerId = gen() % 2 ? d.ownerId : Pick(gen, {1, 0x7fff, 0x8000, 0xffff, gen() & 0xffff});
    // The source / target: none (0, or a zero low half with the high half set), the container's id as the game
    // sign-extends it, the same low half without the sign, or other.
    const uint32_t sext = uint32_t(int32_t(int16_t(d.containerId)));
    d.int7C = Pick(gen, {0, 0, 0x10000u, 0xffff0000u, sext, sext, sext, d.containerId, 1, gen()});
    // The container slot (sign-extended from 16 bits) against the source slot and the carrying side.
    d.slot = Pick(gen, {0, 0, 1, 1, 0xffff, 0x8000, 2, 0x10001u});
    const uint32_t slotSext = uint32_t(int32_t(int16_t(d.slot)));
    d.int9C = Pick(gen, {slotSext, slotSext, 0, 1, 0xffffffffu, 0xffff, gen()});
    d.level = Pick(gen, {0, 1, 1, 2, 0x8000, 0xffff, gen() & 0xffff});
    // The facing step: none, dividing every notch, dividing some, negative, and the 16-bit extremes.
    d.step = Pick(gen, {0, 0, 1, 2, 3, 4, 8, 0xffff, 0xfffe, 0x8000, 0x7fff, gen() & 0xffff});
    d.model = gen() % 6 != 0;
    d.snapOk = Pick(gen, {0, 1, 1, 0x100, 0xff});
    d.placeOk = Pick(gen, {0, 1, 1, 0x100, 0xff});
    for (unsigned i = 0; i < 3; ++i) d.xf[i] = Coord(gen);
    // The rotation: identity, quarter and half turns about z, an eighth turn, a turn about another axis, or random.
    const float h = 0.70710677f, s = 0.38268343f, c = 0.9238795f;
    float q[4] = {0, 0, 0, 1};
    switch (gen() % 8) {
    case 0: break;
    case 1: q[2] = h, q[3] = h; break;
    case 2: q[2] = 1, q[3] = 0; break;
    case 3: q[2] = -h, q[3] = h; break;
    case 4: q[2] = s, q[3] = c; break;
    case 5: q[0] = h, q[3] = h; break;
    default:
        for (float &v : q) v = float(int32_t(gen() % 20001) - 10000) / 10000.0f;
    }
    for (unsigned i = 0; i < 4; ++i) d.xf[3 + i] = q[i];
}

} // namespace

// 0x274c20 CarryOutTransfer: the status negative (-1, INT_MIN), done (0x67, 0x68), take, put, or other (0, 0x64, 0x69, a
// high half over 0x65); the object found or not, its id's low half at the sign boundary; the side odd or even; take with
// no source (linked or not) or a source whose id matches as the game sign-extends it or only unsigned, and whose slot
// matches or not; put from the owner's slot (the container the owner or not, ids equal in 16 bits, the slot the side or
// not) onto the floor (GetTargetId zero, or zero only in its low half) or into a target found or not; the snap check and
// the placement check true, false or true only in a high byte; the model face answered or not; the owner's level and
// the facing step at the 16-bit extremes, the step dividing the notch or not; the transform turned by quarter, half and
// eighth turns and others.
DIFF_TEST(sg_animatable_carry, 0x274c20)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *);
    auto original = ctx.Original<Fn>(0x274c20);
    gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x274c20u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            gFinds = 0;
            *GameAddress<void *>(kAppCell) = &W(wApp);
            void *const face = reinterpret_cast<uint8_t *>(&W(wThis)) + kFace;
            auto *const request = reinterpret_cast<nTSSG::cIAnimRequest *>(&W(wReq));
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = side == 0 ? original(face, request)
                                              : uint32_t(cAnimatableAdapters::CarryOutTransfer(face, nullptr, request));
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result & 0xff);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "carry", seed);
    }
}
