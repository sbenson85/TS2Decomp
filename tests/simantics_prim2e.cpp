// Differential test for SimAntics opcode 0x2e, Snap: PrimXObject::Prim2E (0x5a5210).
// Framework: tests/simantics_prims_person.h (one world of recording fakes, rebuilt from the seed for each side).
//
// The snap worker SnapTo (0x5a6780, tests/simantics_prim2e_snap.cpp) is stood in on both sides: it logs its fourteen
// arguments, files the scripted reports in the caller's snap state through the real SnapState::Add, writes the outcome
// and answers the scripted result. The snap state, its destructor and the report lookup run for real.
//
// Narrowing: when the globals' slot 31 says so, the original also formats the failure as text and drops the text
// (0x5a6521..0x5a66f7: the string locals are only destroyed). Ours leaves that out. What feeds the text are getters (the
// object's id, its info's name, the reason, the message lookup 0x7f0c00), so those reads are counted instead of traced; ours must make
// none, and the original must make some, or the gate was never open.
#include "simantics_prims_person.h"

#include "fuzz_helpers.h"
#include "shape.h"
#include "simantics/PrimX.h"
#include "ts_services_fixture.h"
#include "world/SnapState.h"

#include <array>

namespace {

constexpr uint32_t kRvaPrim2E = 0x5a5210;
constexpr uint32_t kRvaSnapTo = 0x5a6780;
constexpr uint32_t kRvaLookupMessage = 0x7f0c00;
constexpr uint32_t kFailure = 0x34; // the attribute a failed snap leaves its reason in

// What the fakes are here.
enum Cast : int {
    kFrame = 0, // (the framework passes fake 0 as the frame)
    kContext,
    kTable,
    kTarget,
    kModule,
    kEntryA,
    kEntryB,
    kSlotData,
    kInTheWay,
    kSecondObject,
    kSelfPerson,
    kInteraction,
    kOtherPerson,
    kSim,
    kRouting,
    kRoutingUnknown,
    kContainerSlot,
    kMessage,
    kInfo,
};

// The data the fakes hand out, in the world's scratch area (compared after the run, so nothing may write to it but
// SetAttribute).
struct Stage {
    int32_t fixed[3];
    float placed[3];
    float selfKey[3];
    float targetKey[3];
    float routingOffset[3];
    float slotVector[3];
    int32_t vbtable[2];
    void *list[8];
    void *vector[3]; // a std::vector<cITSRoutingSlot *>
    uint32_t selfRotation, targetRotation;
    uint32_t failure;
    uint32_t arguments[2];
    uint32_t flagAnswer[2];
    float portalOffset;
    uint32_t offsetElsewhere; // GetRoutingSlotOffset answers another buffer than the one it was given
};
static_assert(sizeof(Stage) <= kScratch);
Stage &St(WorldP &w)
{
    return *reinterpret_cast<Stage *>(w.scratch);
}
Stage &St()
{
    return St(*gW);
}

struct Report {
    int32_t code;
    int object; // a Cast, or -1
    uint32_t kind;
};

// The script of the seed: what the stood-in worker does, and what the seed is about (for the coverage counts).
struct Script {
    uint32_t result;
    int16_t outcome;
    std::vector<Report> reports;
    bool gateOpen;
    int message; // what the message lookup answers: 0 none, 1 "yes" with nothing, 2 an empty text, 3 a text
};
Script gScript;
bool gSnapped = false;      // SnapTo ran in this run
bool gFormatting = false;   // the original looked the stack object up again for the text's last line
uint32_t gTextReads = 0;    // reads that only feed the dropped text

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

uint32_t Log(void *self, int slot, std::initializer_list<uint32_t> args)
{
    return Hit(self, slot, static_cast<int>(args.size()), args.begin());
}

// ---- the object the handler runs for, and the stack object ----

uint32_t __fastcall GetAttribute(void *self, void *, uint32_t index)
{
    if (gFormatting) { // 0x5a6698: the reason, formatted into the text
        ++gTextReads;
        return St().failure;
    }
    const uint32_t busy = Log(self, 13, {index}) & 0xffff0000u;
    const bool isSelf = self == gW->obj;
    if (isSelf && index == kFailure) return busy | (St().failure & 0xffffu);
    if (index == 1) return isSelf ? St().selfRotation : St().targetRotation;
    return busy;
}
void __fastcall SetAttribute(void *self, void *, uint32_t index, uint32_t value)
{
    Log(self, 14, {index, value});
    if (index == kFailure) St().failure = value & 0xffffu;
}
uint32_t __fastcall GetArgument(void *self, void *, uint32_t index)
{
    const uint32_t noise = Log(self, 19, {index});
    return index < 2 ? St().arguments[index] : noise;
}
uint32_t __fastcall TestFlags(void *self, void *, uint32_t mask)
{
    const uint32_t noise = Log(self, 25, {mask});
    return mask == 0x10000u ? St().flagAnswer[0] : mask == 0x20000u ? St().flagAnswer[1] : noise;
}
// The original reads the field (+0x220) itself; ours asks the accessor (0x545ce0: fld [ecx+0x220]). Not traced.
float __fastcall GetPortalPointOffset(void *self, void *)
{
    float value;
    std::memcpy(&value, static_cast<uint8_t *>(self) + 0x220, 4);
    return value;
}
float *__fastcall GetDefinitionKey(void *self, void *, float *out)
{
    Log(self, 42, {});
    std::memcpy(out, self == gW->obj ? St().selfKey : St().targetKey, 12);
    return out;
}
float *__fastcall GetPlacedPosition(void *self, void *, float *out)
{
    Log(self, 40, {});
    const uint32_t shift = self == &gW->fk[kTarget] ? 0 : Off(self) % 7;
    for (int i = 0; i < 3; ++i) out[i] = St().placed[i] + static_cast<float>(shift);
    return out;
}
float *__fastcall GetRoutingSlotOffset(void *self, void *, float *out, uint32_t index, float radius)
{
    Log(self, 76, {index, Bits(radius)});
    std::memcpy(out, St().routingOffset, 12);
    if (!St().offsetElsewhere) return out;
    out[0] = out[1] = out[2] = 77.0f;
    return St().routingOffset;
}
template <int I> float __fastcall SlotCoordinate(void *self, void *)
{
    Log(self, 4 + I, {});
    return St().slotVector[I];
}

// ---- references: AddRef does not throw (the real ones never do, and a std::set is being built around it) ----

uint32_t __fastcall AddRef(void *self, void *)
{
    gTrace.push_back(Off(self));
    gTrace.push_back(1u << 8);
    return 2;
}
uint32_t __fastcall QueryInterface(void *self, void *, uint32_t iid, void **out)
{
    const uint32_t answer = Log(self, 0, {iid});
    if (answer) *out = reinterpret_cast<void *>(static_cast<uintptr_t>(answer));
    return answer ? 0xab00u | 1u : 0xab00u;
}
uint32_t __fastcall FindModelInterface(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    const uint32_t answer = Log(self, 9, {classId, iid});
    if (answer) *out = reinterpret_cast<void *>(static_cast<uintptr_t>(answer));
    return answer ? 0xab00u | 1u : 0xab00u;
}

// ---- the reads that also (or only) feed the dropped text ----

uint32_t __fastcall GetObjectTable(void *self, void *)
{
    if (!gSnapped) return Log(self, 26, {});
    ++gTextReads;
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gW->fk[kTable]));
}
uint32_t __fastcall GetStackObjectId(void *self, void *)
{
    if (!gSnapped) return Log(self, 12, {});
    ++gTextReads;
    return 0x1234;
}
uint32_t __fastcall TextGate(void *, void *) // the globals' slot 31
{
    return gScript.gateOpen ? 0xab01u : 0xab00u;
}
void *__fastcall FindObjectForText(void *, void *, int32_t)
{
    ++gTextReads;
    gFormatting = true;
    return &gW->fk[kTarget];
}
void *__fastcall GetObjectInfo(void *, void *)
{
    ++gTextReads;
    return &gW->fk[kInfo];
}
const char *__fastcall GetInfoName(void *, void *)
{
    ++gTextReads;
    return "Armchair";
}
uint32_t __fastcall GetObjectId(void *self, void *) // also asked by the snap state's by-object map, on both sides alike
{
    return 0xab0000u | (Off(self) & 0xffffu);
}
uint32_t __fastcall MessageLength(void *, void *) { return gScript.message == 3 ? 9u : 0u; }
const char *__fastcall MessageText(void *, void *) { return "Can't fit"; }
uint32_t __fastcall MessageRelease(void *, void *) { return 0; }
uint32_t __fastcall LookupMessage(void *, void *, void **out)
{
    ++gTextReads;
    if (gScript.message >= 2) *out = &gW->fk[kMessage];
    return gScript.message ? 0xab01u : 0xab00u;
}

// ---- the worker ----

uint32_t __fastcall SnapToStandIn(void *self, void *, float hereX, float hereY, float hereZ, float goalX, float goalY, float goalZ,
                                  void *container, int32_t slot, uint32_t ignoresRoom, uint32_t ignoresWall, int32_t rotation,
                                  uint32_t testOnly, ObjectPlacement::SnapState *state, int16_t *outcome)
{
    Tick();
    gSnapped = true;
    gTrace.insert(gTrace.end(),
                  {0x80000000u | kRvaSnapTo, Off(self), Bits(hereX), Bits(hereY), Bits(hereZ), Bits(goalX), Bits(goalY), Bits(goalZ),
                   container ? Off(container) : 0u, static_cast<uint32_t>(slot), ignoresRoom & 0xffu, ignoresWall & 0xffu,
                   static_cast<uint32_t>(rotation), testOnly & 0xffu, static_cast<uint32_t>(static_cast<uint16_t>(*outcome))});
    for (const Report &report : gScript.reports) {
        if (report.object < 0) { // about a place: the constructor below would leave the position unset without an object
            const Stage &stage = St();
            state->Add(ObjectPlacement::SnapErrorReport(report.code, {stage.placed[0], stage.placed[1], stage.placed[2]}));
            continue;
        }
        auto *const object = reinterpret_cast<ifaces::cTSObject *>(&gW->fk[report.object]);
        state->Add(ObjectPlacement::SnapErrorReport(report.code, object, report.kind));
    }
    *outcome = gScript.outcome;
    Tick(); // an error after the reports were filed: the state's destructor gives them back
    return gScript.result;
}

// ---- the world ----

float Coordinate(std::mt19937 &r)
{
    return static_cast<float>(static_cast<int32_t>(r() % 8193) - 4096) / 64.0f + (r() % 3 == 0 ? 0.0078123f : 0.0f);
}

void Build2E(WorldP &w, uint32_t seed)
{
    std::mt19937 r(seed * 2654435761u + 0x2e);
    ResetScript(seed, r);
    gSnapped = gFormatting = false;
    w.canary = 0xC0DEC0DEu;
    FillRandom(w.obj, sizeof(w.obj), r);
    InitPerson(w);
    const auto chance = [&](uint32_t percent) { return r() % 100 < percent; };
    const auto busy16 = [&](int32_t value) { return static_cast<uint32_t>(static_cast<uint16_t>(value)) | (r() & 0xffff0000u); };
    const auto slotIndex = [&] { return chance(6) ? -1 - static_cast<int32_t>(r() % 3) : static_cast<int32_t>(r() % 6); };
    const auto method = [](auto fn) { return reinterpret_cast<void *>(fn); };
    Stage &st = St(w);

    // The operands.
    for (uint8_t &b : w.param) b = static_cast<uint8_t>(r());
    const auto operand = [&](size_t offset, int32_t value) {
        const uint16_t word = static_cast<uint16_t>(value);
        std::memcpy(w.param + offset, &word, 2);
    };
    static constexpr int16_t kBadModes[] = {5, -1, 0x100, 0x104, 0x7fff};
    operand(4, slotIndex());
    operand(6, chance(3) ? kBadModes[r() % 5] : static_cast<int16_t>(r() % 5));
    operand(0xe, chance(45) ? 1 : chance(50) ? 0 : static_cast<int32_t>(r() | 2));

    // This object.
    auto *const self = reinterpret_cast<PrimXObject *>(w.obj);
    self->mContext = &w.fk[kContext];
    const float portalOffset = Coordinate(r);
    std::memcpy(w.obj + 0x220, &portalOffset, 4);
    for (void **vtable : {w.vtThis, w.fk[kTarget].vt}) {
        vtable[13] = method(&GetAttribute);
        vtable[42] = method(&GetDefinitionKey);
    }
    w.vtThis[0] = method(&QueryInterface);
    w.vtThis[14] = method(&SetAttribute);
    w.vtThis[19] = method(&GetArgument);
    w.vtThis[25] = method(&TestFlags);
    w.vtThis[46] = method(&GetPortalPointOffset);
    const bool selfIsPerson = !chance(25);
    RetObject(w.obj, 0, selfIsPerson ? &w.fk[kSelfPerson] : nullptr, w);
    st.selfRotation = busy16(static_cast<int32_t>(r() % 12) - 2);
    st.targetRotation = busy16(static_cast<int32_t>(r() % 12) - 2);
    st.failure = r() & 0xffffu;
    st.arguments[0] = busy16(slotIndex());
    st.arguments[1] = busy16(slotIndex());
    for (uint32_t &answer : st.flagAnswer) answer = NoiseAl(r, chance(4));
    for (float *v : {st.placed, st.selfKey, st.targetKey, st.routingOffset, st.slotVector})
        for (int i = 0; i < 3; ++i) v[i] = Coordinate(r);
    for (float *v : {st.selfKey, st.targetKey}) { // their third word is the level less one, an integer
        const int32_t level = static_cast<int32_t>(r() % 6) - 1;
        std::memcpy(&v[2], &level, 4);
    }
    st.offsetElsewhere = r() % 2;

    // The frame, the globals and the object table.
    void **vt = w.fk[kFrame].vt;
    vt[12] = method(&GetStackObjectId);
    RetValue(&w.fk[kFrame], 12, busy16(static_cast<int32_t>(r() % 4000) - 1000), w);
    Use(vt, 26, 0);
    RetValue(&w.fk[kFrame], 26, (r() & ~0xffu) | (chance(10) ? 0x80u + r() % 0x80 : r() % 9), w);
    Use(vt, 30, 1);
    RetValue(&w.fk[kFrame], 30, busy16(slotIndex()), w);
    vt = w.fk[kContext].vt;
    vt[26] = method(&GetObjectTable);
    vt[31] = method(&TextGate);
    RetObject(&w.fk[kContext], 26, &w.fk[kTable], w);
    vt = w.fk[kTable].vt;
    vt[29] = method(&FindObjectForText);
    Use(vt, 30, 1);
    RetObject(&w.fk[kTable], 30, chance(3) ? nullptr : &w.fk[kTarget], w);

    // The stack object.
    Fake &target = w.fk[kTarget];
    Use(target.vt, 33, 0);
    RetObject(&target, 33, st.fixed, w);
    for (int32_t &v : st.fixed) v = static_cast<int32_t>(r() % 0x800000u) - 0x100000;
    Use(target.vt, 36, 0);
    RetValue(&target, 36, busy16(static_cast<int32_t>(r() % 7) - 1), w);
    target.vt[40] = method(&GetPlacedPosition);
    target.vt[47] = method(&GetObjectId);
    target.vt[61] = method(&GetObjectInfo);
    Use(target.vt, 63, 0);
    RetObject(&target, 63, &w.fk[kModule], w);
    Use(target.vt, 68, 1);
    RetObject(&target, 68, chance(8) ? nullptr : &w.fk[kContainerSlot], w);
    target.vt[76] = method(&GetRoutingSlotOffset);
    Use(target.vt, 84, 2);
    RetValue(&target, 84, r() % 14 - 4, w);
    Use(target.vt, 250, 0);
    RetValue(&target, 250, r() % 9, w);
    Use(target.vt, 251, 1);
    RetObject(&target, 251, &w.fk[kEntryA], w);

    // Its module's routing slots, and the slots.
    Use(w.fk[kModule].vt, 52, 0);
    RetObject(&w.fk[kModule], 52, st.vector, w);
    for (int i = 0; i < 8; ++i) st.list[i] = &w.fk[i % 2 ? kEntryB : kEntryA];
    st.vector[0] = st.list;
    st.vector[1] = st.vector[2] = st.list + r() % 9;
    for (const int cast : {kEntryA, kEntryB}) {
        Fake &entry = w.fk[cast];
        Use(entry.vt, 3, 0);
        RetObject(&entry, 3, &w.fk[kSlotData], w);
        Use(entry.vt, 17, 0);
        RetValue(&entry, 17, (r() & ~0xffu) | r() % 2, w);
        Use(entry.vt, 19, 0);
        RetValue(&entry, 19, (r() & ~0xffu) | r() % 2, w);
        Use(entry.vt, 56, 0);
        RetValue(&entry, 56, chance(50) ? r() % 5 : 0u - 1 - r() % 3, w);
        Use(entry.vt, 57, 0);
        RetValue(&entry, 57, NoiseAl(r, chance(65)), w);
        Use(entry.vt, 58, 0);
        RetValue(&entry, 58, r() % 8, w);
    }
    vt = w.fk[kSlotData].vt;
    vt[4] = method(&SlotCoordinate<0>);
    vt[5] = method(&SlotCoordinate<1>);
    vt[6] = method(&SlotCoordinate<2>);
    Use(vt, 8, 0);
    RetValue(&w.fk[kSlotData], 8, (r() & ~0x20000u) | (r() % 2 ? 0x20000u : 0u), w);

    // What the worker answers, and who is in the way.
    gScript = Script();
    gScript.result = chance(15) ? 1u : chance(90) ? 0u : 2u + r() % 0x200;
    if (chance(20)) gScript.outcome = chance(50) ? int16_t(2) : static_cast<int16_t>(0x100 * (1 + r() % 200));
    static constexpr int32_t kCodes[] = {0xc, 0xc, 0xc, 0xc, 1, 5, 0xb, 0xd, 0x14, 0x2a};
    for (uint32_t n = chance(10) ? 0 : 1 + r() % 3; n; --n) {
        const int objects[] = {kInTheWay, kInTheWay, kInTheWay, kSecondObject, -1};
        gScript.reports.push_back({kCodes[r() % 10], objects[r() % 5], chance(70) ? 0u : r() % 3});
    }
    gScript.gateOpen = chance(40);
    gScript.message = static_cast<int>(r() % 4);
    for (const int cast : {kInTheWay, kSecondObject}) {
        Fake &object = w.fk[cast];
        object.vt[0] = method(&QueryInterface);
        RetObject(&object, 0, chance(15) ? nullptr : &w.fk[kOtherPerson], w);
        object.vt[1] = method(&AddRef);
        Use(object.vt, 2, 0);
        object.vt[40] = method(&GetPlacedPosition);
        object.vt[47] = method(&GetObjectId);
        Use(object.vt, 98, 0);
        RetValue(&object, 98, chance(80) ? 2u : r() % 5, w);
    }
    Use(w.fk[kSelfPerson].vt, 2, 0);
    Use(w.fk[kSelfPerson].vt, 132, 0);
    RetObject(&w.fk[kSelfPerson], 132, &w.fk[kInteraction], w);
    Use(w.fk[kInteraction].vt, 22, 0);
    RetValue(&w.fk[kInteraction], 22, 1 + r() % 100, w);
    Use(w.fk[kOtherPerson].vt, 2, 0);
    Use(w.fk[kOtherPerson].vt, 8, 0);
    RetObject(&w.fk[kOtherPerson], 8, &w.fk[kSim], w);
    w.fk[kSim].vt[9] = method(&FindModelInterface);
    RetObject(&w.fk[kSim], 9, chance(20) ? nullptr : &w.fk[kRouting], w);
    Use(w.fk[kRouting].vt, 16, 1);
    RetValue(&w.fk[kRouting], 16, NoiseAl(r, chance(60)), w);
    // The routing aggregate's cIGZUnknown is a virtual base, found through the table its second word points to.
    st.vbtable[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&w.fk[kRoutingUnknown]) - reinterpret_cast<uintptr_t>(&w.fk[kRouting].pad));
    w.fk[kRouting].pad = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(st.vbtable));
    Use(w.fk[kRoutingUnknown].vt, 2, 0);

    vt = w.fk[kMessage].vt;
    vt[2] = method(&MessageRelease);
    vt[5] = method(&MessageText);
    vt[7] = method(&MessageLength);
    w.fk[kInfo].vt[8] = method(&GetInfoName);
}

// ---- what the original did, from its trace ----

struct Seen {
    WorldP &w;
    const std::vector<uint32_t> &trace;
    // The first argument of the first call of `slot` with `args` arguments on `object`, or nothing.
    std::optional<uint32_t> Call(const void *object, uint32_t slot, uint32_t args) const
    {
        const uint32_t id = OffsetIn(object, w);
        for (size_t i = 0; i + 1 < trace.size(); ++i)
            if (trace[i] == id && trace[i + 1] == (slot << 8 | args)) return args && i + 2 < trace.size() ? trace[i + 2] : 0u;
        return std::nullopt;
    }
};

} // namespace

DIFF_TEST(PrimX_Prim2E, kRvaPrim2E)
{
    const svcfx::AllocatorScope allocator; // the snap state's nodes and the original's text
    const shape::StandIn worker(kRvaSnapTo, shape::MemberCode(&PrimXObject::SnapTo), &SnapToStandIn);
    const CodePatch lookup(ctx, kRvaLookupMessage, reinterpret_cast<void *>(&LookupMessage)); // only the original looks it up
    const auto original = ctx.Original<OrigFn>(kRvaPrim2E);

    std::array<uint32_t, 5> snappedInMode{};
    uint32_t noObject = 0, badValue = 0, badSlot = 0, noContainerSlot = 0, badMode = 0, flagged[2] = {};
    uint32_t container = 0, freePlace = 0, namedFacing = 0, approachFacing = 0, ownFacing = 0, slotFromArgument = 0;
    uint32_t startSlot = 0, badStartSlot = 0, fitted = 0, outcome = 0, noReport = 0, otherCode = 0, blockedByNobody = 0;
    uint32_t agreed = 0, refused = 0, notPersonSelf = 0, notPersonOther = 0, noAggregate = 0, notAsked = 0, notASim = 0;
    uint32_t text = 0, injected = 0;
    uint32_t textReadsOfOurs = 0;
    RunSeeds(
        ctx, 30000, [](WorldP &w, uint32_t seed) { Build2E(w, seed + fuzz::SeedOffset()); },
        [&](uint8_t *o, void *f, const void *p) {
            gTextReads = 0;
            return original(o, f, p);
        },
        [&](uint8_t *o, void *f, const void *p) {
            gTextReads = 0;
            const uint32_t result = reinterpret_cast<PrimXObject *>(o)->Prim2E(f, static_cast<const PrimParamView *>(p));
            textReadsOfOurs += gTextReads;
            return result;
        },
        [&](WorldP &w, const Trial &t) {
            const Outcome &o = t.oa;
            const Seen seen{w, o.trace};
            int16_t mode;
            std::memcpy(&mode, w.param + 6, 2);
            const Fake *const f = w.fk;
            switch (o.thrown) {
            case 0x15: ++noObject; break;
            case 0x17: ++flagged[seen.Call(w.obj, 25, 1) && (St(w).flagAnswer[0] & 0xff) ? 0 : 1]; break;
            case 8: ++badValue; break;
            case 0x1b: ++(seen.Call(w.obj, 42, 0) ? badStartSlot : badSlot); break;
            case 0x20: ++noContainerSlot; break;
            case 0x24: ++badMode; break;
            case 0x66: ++injected; break;
            default: break;
            }
            if (o.thrown >= 0) return;
            ++snappedInMode.at(static_cast<size_t>(mode));
            if (mode == 0 || mode >= 3) {
                const bool intoSlot = seen.Call(&f[kTarget], 68, 1).has_value();
                ++(intoSlot ? container : freePlace);
                const bool approach = seen.Call(&f[kEntryA], 58, 0) || seen.Call(&f[kEntryB], 58, 0);
                ++(seen.Call(&f[kTarget], 84, 2) ? namedFacing : approach ? approachFacing : ownFacing);
                if (seen.Call(w.obj, 19, 1) == 0u) ++slotFromArgument;
            }
            if (w.param[0xe] == 1 && w.param[0xf] == 0) ++startSlot;
            if (o.ret == 1) {
                ++fitted;
                return;
            }
            if (gTextReads) ++text;
            if (gScript.outcome) {
                ++outcome;
                return;
            }
            if (gScript.reports.empty()) ++noReport;
            const uint32_t reason = St(w).failure;
            const bool asked = seen.Call(&f[kInTheWay], 98, 0) || seen.Call(&f[kSecondObject], 98, 0);
            if (reason != 0xc + 2 && reason != 1) ++otherCode;
            else if (!asked) ++blockedByNobody;
            else if (reason == 1) ++agreed;
            else if (seen.Call(&f[kRouting], 16, 1)) ++refused;
            else if (seen.Call(&f[kSim], 9, 2)) ++noAggregate;
            else if (seen.Call(&f[kInTheWay], 0, 1) || seen.Call(&f[kSecondObject], 0, 1)) ++notPersonOther;
            else if (!(w.param[8] & 2)) ++notAsked;
            else ++notASim;
            if (seen.Call(&f[kRouting], 16, 1) == 0u) ++notPersonSelf;
        });

    if (textReadsOfOurs) ctx.Fail("ours read %u things for a text it does not make", textReadsOfOurs);
    for (size_t mode = 0; mode < snappedInMode.size(); ++mode)
        fuzz::RequireOccurred(ctx, ("a snap in mode " + std::to_string(mode)).c_str(), snappedInMode[mode]);
    const std::pair<const char *, uint32_t> scenarios[] = {
        {"error 0x15 (no stack object)", noObject},
        {"error 0x17 for flag 0x10000", flagged[0]},
        {"error 0x17 for flag 0x20000", flagged[1]},
        {"error 8 (no such frame value)", badValue},
        {"error 0x1b (no such routing slot)", badSlot},
        {"error 0x1b (no such start slot)", badStartSlot},
        {"error 0x20 (no such container slot)", noContainerSlot},
        {"error 0x24 (bad mode)", badMode},
        {"an error from a callee", injected},
        {"a snap into a container slot", container},
        {"a snap to a free place", freePlace},
        {"a facing looked up by name", namedFacing},
        {"a facing from the approach directions", approachFacing},
        {"the object's own facing", ownFacing},
        {"a slot number from argument 0", slotFromArgument},
        {"a start from a routing slot", startSlot},
        {"a snap that fits", fitted},
        {"a non-zero outcome", outcome},
        {"a failure without a report", noReport},
        {"a report with another code", otherCode},
        {"report 0xc without an object", blockedByNobody},
        {"report 0xc: the Sim steps aside", agreed},
        {"report 0xc: the Sim refuses", refused},
        {"report 0xc: asked with priority 0", notPersonSelf},
        {"report 0xc: no person interface", notPersonOther},
        {"report 0xc: no routing aggregate", noAggregate},
        {"report 0xc: the node does not ask", notAsked},
        {"report 0xc: not a Sim", notASim},
        {"the original's text gate open", text},
    };
    for (const auto &[what, count] : scenarios) fuzz::RequireOccurred(ctx, what, count);
}
