// Differential tests for four small classes cTSSimCOMDirector registers (lane 261226g), each object made by the side's own
// factory and called through its own vtables:
//   cTSBusinessObject               0x47db40 the factory, 0x47dce0 QueryInterface (thunk 0x47dd1f), 0x47daa0 the deleting
//                                   destructor, 0x47dbe0 GetOwnerId, 0x47dca0 IsEmployee, 0x47dc60 IsNeighborEmployee,
//                                   0x47dbf0 Load, 0x47db20 Unload; the helpers 0x54a860 OwnerOfLot, 0x54d4b0 GetWageFactors
//   cTSNewNeighborhoodSpecification 0x473de0 the factory, 0x477310 QueryInterface (thunk 0x47733f), 0x472650 the destructor,
//                                   0x472aa0 the deleting one, 0x479a70 SetName, 0x479c20 SetTerrainFile, 0x4799b0
//                                   SetDescription, 0x479c60 SetThumbnail, 0x479c50 SetTerrainType, 0x479930 SetCategory,
//                                   0x476210 CopyFromTemplate, 0x473b00 DescribeNeighborhood
//   cTSMissingObject                0x4cbaf0 the factory, 0x4cbbb0 QueryInterface, 0x4cba80 the deleting destructor, 0x4cbb70
//                                   Init
//   cTSSimLoopProbe                 0x4de850 the factory, 0x4deab0 QueryInterface, 0x4dddc0 the deleting destructor, 0x4ddf10
//                                   BeginLoop, 0x4de630 EndLoop, 0x4dde60 BeginObject, 0x4de300 EndObject, 0x4de2a0
//                                   GetLoopCount, 0x4de9f0 GetLoop, 0x4de9e0 GetMaxLoops
// Narrowed:
//   0x473de0: the kind and the category of a new specification are not compared: 0x473edc sets the last field before them,
//     they stay as the heap had them; ours are 0 (DEVIATION(init)). Every other run sets them first.
//   0x4de300: the two bytes after a sample's object id are not compared: 0x4de34c copies them from the stack.
#include "ts_sim_com_director_fx.h"

#include "rz/cRZStopwatch.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSBusinessObject.h"
#include "ts/cTSMissingObject.h"
#include "ts/cTSNewNeighborhoodSpecification.h"
#include "ts/cTSSimLoopProbe.h"
#include "ui/UIQueries.h"

#include <bit>
#include <iterator>

using namespace simcomfx;

namespace {

const vtpair::Entry kTables[] = {
    {"cTSBusinessObject", cTSBusinessObject::kVTable, &TableOf<cTSBusinessObject, 0, 8>},
    {"cTSBusinessObject (+8)", cTSBusinessObject::kBusinessVTable, &TableOf<cTSBusinessObject, 8, 8>},
    {"cTSNewNeighborhoodSpecification", cTSNewNeighborhoodSpecification::kVTable,
     &TableOf<cTSNewNeighborhoodSpecification, 0, 8>},
    {"cTSNewNeighborhoodSpecification (+8)", cTSNewNeighborhoodSpecification::kSpecificationVTable,
     &TableOf<cTSNewNeighborhoodSpecification, 8, 8>},
    {"cTSMissingObject", cTSMissingObject::kVTable, &TableOf<cTSMissingObject, 0>},
    {"cTSSimLoopProbe", cTSSimLoopProbe::kVTable, &TableOf<cTSSimLoopProbe, 0>},
};
REGISTER_VT_PAIRS(kTables);

constexpr uint32_t kForeignId = 0x51a37cef;

// QueryInterface, AddRef and Release through each face of a class of ours without a base class table to compare, and the
// deleting destructor with flags 0 and 1.
template <class Build> void Lifetime(difftest::Context &ctx, uint32_t size, int deletingSlot, std::initializer_list<uint32_t> ids, Build &&build)
{
    for (const uint32_t id : ids)
        Compare(ctx, "QueryInterface", id, [&](int side, Blob &b) {
            void *const object = build(side);
            auto *out = reinterpret_cast<void *>(uintptr_t(sided::kUntouched));
            b.push_back(CallSlot<uint8_t>(object, 0, id, &out));
            b.push_back(sided::Where(out, object, size));
            b.push_back(vtpair::WordAt(object, 4));
            CallSlot<void *>(object, deletingSlot, 1u);
        });
    for (const uint32_t count : {0u, 1u, 2u, 0x80000000u, 0xffffffffu})
        for (const int slot : {1, 2})
            Compare(ctx, slot == 1 ? "AddRef" : "Release", count, [&](int side, Blob &b) {
                void *const object = build(side);
                std::memcpy(At(object, 4), &count, 4);
                difftest::FreeRecorder rec;
                b.push_back(CallSlot<uint32_t>(object, slot));
                rec.Stop();
                sided::FreedSizes(b, rec);
                b.push_back(rec.Freed(object));
                if (rec.Freed(object)) return;
                b.push_back(vtpair::WordAt(object, 4));
                CallSlot<void *>(object, deletingSlot, 1u);
            });
    for (const uint32_t flags : {0u, 1u, 2u, 3u})
        Compare(ctx, "the deleting destructor", flags, [&](int side, Blob &b) {
            void *const object = build(side);
            difftest::FreeRecorder rec;
            b.push_back(CallSlot<void *>(object, deletingSlot, flags) == object);
            rec.Stop();
            sided::FreedSizes(b, rec);
            b.push_back(rec.Freed(object));
            if (!rec.Freed(object)) ::operator delete(object);
        });
}

// ---- cTSBusinessObject -----------------------------------------------------------------------------------------------

enum : unsigned { kApp, kLots, kLotInfo, kInfo, kOtherInfo, kPerson, kNeighbor, kSimObject, kDefinition, kBehavior, kConstants };

constexpr Face kBusinessFaces[] = {{0, cTSBusinessObject::kVTable}, {8, cTSBusinessObject::kBusinessVTable}};

int32_t gLoadableLot;   // the lot that has a business (either info), others have none
unsigned gLoadedInfo;   // the fake it is
bool gFindsSimObject;
int16_t gPercent[6];

// GetLotBusinessInfo's stand-in (0x54c930, ours already): as the resource system, a counted info or an untouched pointer.
bool __cdecl StandLotBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber)
{
    Ev(evNote), Ev(1), Ev(lotNumber), Ev(*out != nullptr);
    if (int32_t(lotNumber) != gLoadableLot) return false;
    Obj &info = F(gLoadedInfo);
    ++info.refs;
    void *const object = &info;
    std::memcpy(out, &object, sizeof(object));
    return true;
}

cITSObject *__cdecl StandGlobalObject()
{
    Ev(evNote), Ev(2);
    return gFindsSimObject ? reinterpret_cast<cITSObject *>(&F(kSimObject)) : nullptr;
}

uint32_t GiveConstants(Obj *, uint32_t *args)
{
    if (!F(kBehavior).value[0]) return fuzz::DirtyBool(false);
    ++F(kConstants).refs;
    void *const object = &F(kConstants);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[2])), &object, sizeof(object));
    return fuzz::DirtyBool(true);
}
uint32_t GiveConstant(Obj *, uint32_t *args) { return 0xbeef0000u | uint16_t(gPercent[args[0] % std::size(gPercent)]); }

// The app, its lots and the global simulation object's constants, of which any link can be missing.
void BuildBusinessWorld(std::mt19937 &rng, bool complete)
{
    const auto missing = [&] { return !complete && rng() % 8 == 0; };
    const bool noLots = missing(), noLot = missing(), noDefinition = missing(), noBehavior = missing();
    F(kApp).Set(7, "", noLots ? nullptr : &F(kLots));
    F(kLots).Set(18, "d", noLot ? nullptr : &F(kLotInfo));
    F(kLotInfo).Set(33, "", rng());
    gFindsSimObject = !missing();
    F(kSimObject).Set(61, "", noDefinition ? nullptr : &F(kDefinition));
    F(kDefinition).Set(18, "", noBehavior ? nullptr : &F(kBehavior));
    F(kBehavior).Set(29, "ddp", 0, &GiveConstants);
    F(kBehavior).Values("d");
    F(kBehavior).value[0] = !missing();
    F(kConstants).Set(9, "", complete ? 1 + rng() % 6 : rng() % 7);
    F(kConstants).Set(11, "d", 0, &GiveConstant);
    for (int16_t &percent : gPercent) percent = int16_t(rng() % 4 ? rng() % 300 : rng());
}

void WageState(Blob &b, const WageFactors &factors)
{
    b.push_back(uint32_t(factors.size()));
    b.push_back(uint32_t(factors.capacity()));
    for (const float factor : factors) b.push_back(std::bit_cast<uint32_t>(factor));
}

void BusinessState(Blob &b, int, void *object)
{
    auto *const business = static_cast<cTSBusinessObject *>(object);
    b.push_back(business->mRefCount);
    b.push_back(uint32_t(business->mLotNumber));
    b.push_back(Norm(P(business->mInfo.Get())));
    WageState(b, business->mWageFactors);
}

void *MakeBusiness(int side) { return Make<cTSBusinessObject>(side, 0x47db40, 8); }

struct BusinessStands {
    shape::StandIn info{0x54c930, &GetLotBusinessInfo, &StandLotBusinessInfo};
    shape::StandIn global{0x54aaf0, &FindGlobalSimulationObject, &StandGlobalObject};
};

} // namespace

DIFF_TEST(BusinessObject_Create, 0x47db40)
{
    AllocatorScope allocator;
    CompareNew<cTSBusinessObject>(ctx, 0x47db40, 8, {kBusinessFaces[0], kBusinessFaces[1]}, &BusinessState);
}

DIFF_TEST(BusinessObject_UnknownSlots, 0x47dce0)
{
    AllocatorScope allocator;
    sided::UnknownSlots(ctx, {sizeof(cTSBusinessObject), 4, {kBusinessFaces[0], kBusinessFaces[1]}, {0, cRZUnknown::kVTable}, 3,
                              {0, 1, cITSBusinessObject::kIid, cITSBusinessObject::kIid + 1, kForeignId}, &MakeBusiness});
    for (const uint32_t id : {1u, cITSBusinessObject::kIid, 0u})
        Compare(ctx, "QueryInterface into null", id, [&](int side, Blob &b) {
            void *const object = MakeBusiness(side);
            b.push_back(CallSlot<uint8_t>(object, 0, id, static_cast<void **>(nullptr)));
            Destroy(b, object);
        });
}

// Random runs of the business face's slots; the state after every call.
DIFF_TEST(BusinessObject_Runs, 0x47dbf0)
{
    AllocatorScope allocator;
    Globals globals;
    BusinessStands stands;
    uint32_t loaded = 0, reloaded = 0, employed = 0, unemployed = 0, owned = 0;
    for (const uint32_t seed : fuzz::Seeds(600)) {
        Compare(ctx, "a run", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            BuildBusinessWorld(rng, seed % 2 == 0);
            globals.Set(kAppCell, &F(kApp));
            void *const object = MakeBusiness(side);
            void *const face = At(object, 8);
            for (int step = 0; step < 14; ++step) {
                const int32_t lot = int32_t(rng() % 4);
                gLoadableLot = int32_t(rng() % 4);
                gLoadedInfo = rng() % 2 ? kInfo : kOtherInfo;
                // Data 0xc3, the lot number of the employer, comes back with junk above its 16 bits.
                const uint32_t employer = 0x7a5c0000u | uint16_t(rng() % 6 == 0 ? -1 : int(rng() % 3));
                F(kPerson).Set(10, "dd", employer);
                F(kNeighbor).Set(16, "d", employer);
                const bool wasLoaded = CallSlot<bool>(face, 3);
                switch (rng() % 8) {
                case 0: CallSlot<void>(face, 10); break;
                case 1:
                case 2: {
                    const uint8_t answer = CallSlot<uint8_t>(face, 9, lot);
                    b.push_back(answer);
                    if (side == 1 && answer) wasLoaded ? ++reloaded : ++loaded;
                    break;
                }
                case 3: {
                    const uint32_t owner = CallSlot<uint32_t>(face, 5);
                    b.push_back(owner);
                    if (side == 1 && owner) ++owned;
                    break;
                }
                case 4: b.push_back(Norm(CallSlot<uint32_t>(face, 6))); break;
                case 5: b.push_back(CallSlot<uint32_t>(face, 4)); break;
                default: {
                    const bool neighbor = rng() % 2, nobody = rng() % 8 == 0;
                    Obj *const who = nobody ? nullptr : &F(neighbor ? kNeighbor : kPerson);
                    const uint8_t answer = CallSlot<uint8_t>(face, neighbor ? 8 : 7, who);
                    b.push_back(answer);
                    if (side == 1 && wasLoaded && who) answer ? ++employed : ++unemployed;
                    break;
                }
                }
                BusinessState(b, side, object);
            }
            Destroy(b, object);
        });
    }
    fuzz::RequireOccurred(ctx, "a business was loaded", loaded, 50);
    fuzz::RequireOccurred(ctx, "a business was loaded over another", reloaded, 50);
    fuzz::RequireOccurred(ctx, "someone works there", employed, 50);
    fuzz::RequireOccurred(ctx, "someone works elsewhere", unemployed, 50);
    fuzz::RequireOccurred(ctx, "the lot has an owner", owned, 50);
}

// Without the app there is no lot to own. (A null app cell makes the getter build one, so the getter itself is stood in for.)
static cITSGlobals *__cdecl NoGlobals() { return nullptr; }

DIFF_TEST(OwnerOfLot, 0x54a860)
{
    AllocatorScope allocator;
    Globals globals;
    uint32_t owned = 0;
    for (const uint32_t seed : fuzz::Seeds(60))
        Compare(ctx, "OwnerOfLot", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            BuildBusinessWorld(rng, false);
            globals.Set(kAppCell, &F(kApp));
            const auto lot = int32_t(rng());
            const int32_t owner = side == 0 ? Game<int32_t(__cdecl *)(int32_t)>(0x54a860)(lot) : OwnerOfLot(lot);
            b.push_back(uint32_t(owner));
            if (side == 1 && owner) ++owned;
        });
    fuzz::RequireOccurred(ctx, "an owner", owned, 20);

    const shape::StandIn none(0x20ddfb, &TSGlobals, &NoGlobals);
    Compare(ctx, "OwnerOfLot without the app", 0, [&](int side, Blob &b) {
        b.push_back(uint32_t(side == 0 ? Game<int32_t(__cdecl *)(int32_t)>(0x54a860)(3) : OwnerOfLot(3)));
    });
}

DIFF_TEST(GetWageFactors, 0x54d4b0)
{
    AllocatorScope allocator;
    BusinessStands stands;
    uint32_t read = 0, refused = 0, shrunk = 0;
    for (const uint32_t seed : fuzz::Seeds(300))
        Compare(ctx, "GetWageFactors", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            BuildBusinessWorld(rng, false);
            WageFactors factors(rng() % 7, 0.5f); // it grows, shrinks or stays
            const size_t before = factors.size();
            const bool answer =
                side == 0 ? Game<bool(__cdecl *)(WageFactors *)>(0x54d4b0)(&factors) : GetWageFactors(&factors);
            b.push_back(answer);
            WageState(b, factors);
            if (side == 1) answer ? ++read : ++refused;
            if (side == 1 && factors.size() < before) ++shrunk;
        });
    fuzz::RequireOccurred(ctx, "factors read", read, 50);
    fuzz::RequireOccurred(ctx, "no factors", refused, 50);
    fuzz::RequireOccurred(ctx, "fewer than before", shrunk, 10);
}

// ---- cTSNewNeighborhoodSpecification ---------------------------------------------------------------------------------

namespace {

using Specification = cTSNewNeighborhoodSpecification;
constexpr Face kSpecificationFaces[] = {{0, Specification::kVTable}, {8, Specification::kSpecificationVTable}};

void *MakeSpecification(int side) { return Make<Specification>(side, 0x473de0, 8); }

void SpecificationObjects(Blob &b, int side, void *object)
{
    auto *const specification = static_cast<Specification *>(object);
    b.push_back(specification->mRefCount);
    for (const cRZString *text : {&specification->mName, &specification->mTerrainFile, &specification->mDescription,
                                  &specification->mTerrainType}) {
        TableWord(b, side, text, {0, cRZString::kVTable});
        AddText(b, *text);
        b.push_back(text->mRefCount);
    }
    b.push_back(Norm(P(specification->mThumbnail.Get())));
    b.push_back(Norm(P(specification->mTemplate.Get())));
}

void SpecificationState(Blob &b, int side, void *object)
{
    SpecificationObjects(b, side, object);
    b.push_back(static_cast<Specification *>(object)->mKind);
    b.push_back(uint32_t(static_cast<Specification *>(object)->mCategory));
}

void *MakeFilledSpecification(int side)
{
    void *const object = MakeSpecification(side);
    const cRZString text("a text too long for the string's own buffer");
    for (const int slot : {3, 4, 5, 7}) CallSlot<void>(At(object, 8), slot, static_cast<const cIGZString *>(&text));
    return object;
}

// Slots 3 and 5 of the neighbourhood info take a plain text.
uint32_t NoteText(Obj *, uint32_t *args)
{
    const auto *text = reinterpret_cast<const char *>(uintptr_t(args[0]));
    Ev(evNote), Ev(uint32_t(std::strlen(text)));
    for (; *text; ++text) Ev(uint8_t(*text));
    return 0;
}

} // namespace

DIFF_TEST(NewNeighborhoodSpecification_Create, 0x473de0)
{
    CompareNew<Specification>(ctx, 0x473de0, 8, {kSpecificationFaces[0], kSpecificationFaces[1]}, &SpecificationObjects);
}

DIFF_TEST(NewNeighborhoodSpecification_UnknownSlots, 0x477310)
{
    sided::UnknownSlots(ctx, {sizeof(Specification), 4, {kSpecificationFaces[0], kSpecificationFaces[1]},
                              {0, cRZUnknown::kVTable}, 3, {0, 1, Specification::kIID, Specification::kIID + 1, kForeignId},
                              &MakeFilledSpecification});
}

DIFF_TEST(NewNeighborhoodSpecification_Runs, 0x476210)
{
    enum : unsigned { kInfoA, kInfoB, kPictureA, kPictureB };
    uint32_t copied = 0, described = 0, replaced = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Compare(ctx, "a run", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeSpecification(side);
            void *const face = At(object, 8);
            CallSlot<void>(face, 8, uint32_t(rng()));
            CallSlot<void>(face, 9, int32_t(rng()));
            for (int step = 0; step < 12; ++step) {
                const uint32_t what = rng() % 13;
                cRZString name(RandomText(rng)), description(RandomText(rng));
                Obj &info = F(rng() % 2 ? kInfoA : kInfoB);
                info.Set(4, "", static_cast<cIGZString *>(&name));
                info.Set(6, "", static_cast<cIGZString *>(&description));
                info.Set(18, "", rng());
                info.Set(22, "", rng());
                info.Set(3, "x", 0, &NoteText); // logged by its characters: it is the inside of a string
                info.Set(5, "x", 0, &NoteText);
                info.Set(17, "d");
                info.Set(21, "d");
                Obj *const given = rng() % 6 ? &info : nullptr;
                auto *const held = static_cast<Specification *>(object)->mTemplate.Get();
                switch (what) {
                case 0:
                case 1:
                case 2:
                case 3: {
                    const int slots[] = {3, 4, 5, 7};
                    CallSlot<void>(face, slots[what], static_cast<const cIGZString *>(&name));
                    break;
                }
                case 4: CallSlot<void>(face, 6, rng() % 4 ? &F(rng() % 2 ? kPictureA : kPictureB) : nullptr); break;
                case 5: CallSlot<void>(face, 8, uint32_t(rng())); break;
                case 6: CallSlot<void>(face, 9, int32_t(rng())); break;
                case 7: CallSlot<void>(face, 10, given); break;
                case 8:
                case 9:
                    CallSlot<void>(face, 11, given);
                    if (side == 1 && given) ++copied;
                    break;
                case 10:
                case 11:
                    CallSlot<void>(face, 20, given);
                    if (side == 1 && given) ++described;
                    break;
                default:
                    for (const int slot : {12, 13, 14, 16})
                        b.push_back(sided::Where(CallSlot<const void *>(face, slot), object, sizeof(Specification)));
                    b.push_back(Norm(CallSlot<uint32_t>(face, 15)));
                    b.push_back(CallSlot<uint32_t>(face, 17));
                    b.push_back(CallSlot<uint32_t>(face, 18));
                    b.push_back(Norm(CallSlot<uint32_t>(face, 19)));
                }
                if (side == 1 && held && static_cast<Specification *>(object)->mTemplate.Get() != held) ++replaced;
                SpecificationState(b, side, object);
            }
            Destroy(b, object);
        });
    }
    fuzz::RequireOccurred(ctx, "a template copied", copied, 100);
    fuzz::RequireOccurred(ctx, "a neighbourhood described", described, 100);
    fuzz::RequireOccurred(ctx, "a template replaced", replaced, 100);
}

// ---- cTSMissingObject ------------------------------------------------------------------------------------------------

namespace {

void *MakeMissing(int side) { return Make<cTSMissingObject>(side, 0x4cbaf0, 0); }

void MissingState(Blob &b, int side, void *object)
{
    auto *const missing = static_cast<cTSMissingObject *>(object);
    b.push_back(missing->mRefCount);
    TableWord(b, side, &missing->mName, {0, cRZString::kVTable});
    AddText(b, missing->mName);
    b.push_back(missing->mName.mRefCount);
    b.push_back(missing->mGuid);
    b.push_back(uint32_t(missing->mObjectType));
    b.push_back(uint32_t(missing->mSaveIndex));
    b.push_back(missing->mTileFlag);
    b.push_back(missing->mProxyGuid);
}

void *MakeNamedMissing(int side)
{
    void *const object = MakeMissing(side);
    const cRZString name("a name too long for the string's own buffer");
    CallSlot<uint8_t>(object, 3, static_cast<const cIGZString *>(&name), 1u, 2u, 3u, 4u, 5u);
    return object;
}

} // namespace

DIFF_TEST(MissingObject_Create, 0x4cbaf0)
{
    CompareNew<cTSMissingObject>(ctx, 0x4cbaf0, 0, {{0, cTSMissingObject::kVTable}}, &MissingState);
}

DIFF_TEST(MissingObject_Lifetime, 0x4cbbb0)
{
    Lifetime(ctx, sizeof(cTSMissingObject), 10, {0, 1, cTSMissingObject::kIid, cTSMissingObject::kIid + 1, kForeignId},
             &MakeNamedMissing);
}

DIFF_TEST(MissingObject_Init, 0x4cbb70)
{
    for (const uint32_t seed : fuzz::Seeds(200))
        Compare(ctx, "Init", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeMissing(side);
            for (int step = 0; step < 3; ++step) {
                const cRZString name(RandomText(rng));
                const uint32_t guid = rng(), type = rng(), index = rng(), tileFlag = rng(), last = rng();
                b.push_back(CallSlot<uint8_t>(object, 3, static_cast<const cIGZString *>(&name), guid, type, index, tileFlag, last));
                MissingState(b, side, object);
                b.push_back(sided::Where(CallSlot<const void *>(object, 4), object, sizeof(cTSMissingObject)));
                for (const int slot : {5, 6, 8, 9}) b.push_back(CallSlot<uint32_t>(object, slot));
                b.push_back(CallSlot<uint16_t>(object, 7));
            }
            Destroy(b, object);
        });
}

// ---- cTSSimLoopProbe -------------------------------------------------------------------------------------------------

namespace {

// The stopwatches are stood in for: a real one reads the machine's clock.
void NoteWatch(uint32_t what, const cRZStopwatch *watch) { Ev(evNote), Ev(what), Ev(Norm(P(watch))); }
uint32_t gElapsed;
void __fastcall StandRestart(cRZStopwatch *watch) { NoteWatch(0x10, watch); }
void __fastcall StandStop(cRZStopwatch *watch) { NoteWatch(0x11, watch); }
uint32_t __fastcall StandElapsed(const cRZStopwatch *watch) { return NoteWatch(0x12, watch), gElapsed; }

struct WatchStands {
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &StandStop};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
};

void *MakeProbe(int side) { return Make<cTSSimLoopProbe>(side, 0x4de850, 0); }

void LoopState(Blob &b, const cITSSimLoopProbe::Loop &loop)
{
    b.push_back(uint32_t(loop.mTicks));
    b.push_back(uint32_t(loop.mSamples.size()));
    b.push_back(uint32_t(loop.mSamples.capacity()));
    for (const auto &sample : loop.mSamples) b.push_back(uint32_t(sample.mObjectId)), b.push_back(sample.mElapsed);
}

void ProbeState(Blob &b, int, void *object)
{
    auto *const probe = static_cast<cTSSimLoopProbe *>(object);
    b.push_back(probe->mRefCount);
    b.push_back(uint32_t(probe->mLoopNumber));
    b.push_back(uint32_t(probe->mLoops.size()));
    b.push_back(uint32_t(probe->mLoops.capacity()));
    for (const cRZStopwatch *watch : {&probe->mObjectWatch, &probe->mLoopWatch}) {
        b.push_back(uint32_t(watch->mMode));
        b.push_back(uint32_t(watch->mStart | watch->mStart >> 32));
        b.push_back(uint32_t(watch->mAccumulated | watch->mAccumulated >> 32));
    }
}

} // namespace

DIFF_TEST(SimLoopProbe_Create, 0x4de850)
{
    AllocatorScope allocator;
    CompareNew<cTSSimLoopProbe>(ctx, 0x4de850, 0, {{0, cTSSimLoopProbe::kVTable}}, &ProbeState);
}

DIFF_TEST(SimLoopProbe_Lifetime, 0x4deab0)
{
    AllocatorScope allocator;
    Globals globals;
    WatchStands watches;
    globals.Set(kAppCell, &F(0));
    Lifetime(ctx, sizeof(cTSSimLoopProbe), 10, {0, 1, cTSSimLoopProbe::kIid, cTSSimLoopProbe::kIid + 1, kForeignId},
             [](int side) {
                 F(0).Set(3, "", &F(1));
                 F(1).Set(18, "", 5);
                 void *const object = MakeProbe(side);
                 AddRange(object, sizeof(cTSSimLoopProbe), kObjectTag);
                 for (int loop = 0; loop < 2; ++loop) {
                     CallSlot<void>(object, 3);
                     CallSlot<void>(object, 6, 7);
                     CallSlot<void>(object, 4);
                 }
                 return object;
             });
}

// Loops as the simulator would run them, past the 300 that are kept; the loops looked at now and then.
DIFF_TEST(SimLoopProbe_Loops, 0x4ddf10)
{
    AllocatorScope allocator;
    Globals globals;
    WatchStands watches;
    uint32_t wrapped = 0, sampled = 0, restarted = 0;
    for (const uint32_t seed : fuzz::Seeds(12)) {
        Compare(ctx, "loops", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            F(0).Set(3, "", &F(1));
            globals.Set(kAppCell, &F(0));
            void *const object = MakeProbe(side);
            AddRange(object, sizeof(cTSSimLoopProbe), kObjectTag);
            b.push_back(CallSlot<uint32_t>(object, 7));
            const int loops = seed % 3 == 0 ? 20 : 620;
            for (int loop = 0; loop < loops; ++loop) {
                const int begins = rng() % 16 ? 1 : 2; // a loop begun again starts anew
                for (int i = 0; i < begins; ++i) {
                    F(1).Set(18, "", rng());
                    CallSlot<void>(object, 3);
                    for (uint32_t n = rng() % 4; n > 0; --n) {
                        const uint32_t id = rng(); // the slots take its low half
                        gElapsed = rng();
                        CallSlot<void>(object, 5, id);
                        CallSlot<void>(object, 6, id);
                        if (side == 1) ++sampled;
                    }
                }
                if (side == 1 && begins == 2) ++restarted;
                CallSlot<void>(object, 4);
                if (side == 1 && loop >= 300) ++wrapped;
                if (rng() % 8 == 0) { // after the loop's end: into the next one's record
                    gElapsed = rng();
                    CallSlot<void>(object, 6, 0x12340003);
                }
                b.push_back(CallSlot<uint32_t>(object, 7));
                b.push_back(CallSlot<uint32_t>(object, 9));
                const auto index = int32_t(rng() % 700) - 1;
                const auto *const record = CallSlot<const cITSSimLoopProbe::Loop *>(object, 8, index);
                b.push_back(uint32_t(record - static_cast<cTSSimLoopProbe *>(object)->mLoops.data()));
                LoopState(b, *record);
                ProbeState(b, side, object);
            }
            for (const auto &loop : static_cast<cTSSimLoopProbe *>(object)->mLoops) LoopState(b, loop);
            Destroy(b, object);
        });
    }
    fuzz::RequireOccurred(ctx, "a loop over an old one", wrapped, 100);
    fuzz::RequireOccurred(ctx, "a sample", sampled, 1000);
    fuzz::RequireOccurred(ctx, "a loop begun again", restarted, 20);
}
