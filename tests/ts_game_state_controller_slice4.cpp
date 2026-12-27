// cTSGameStateController, slice 4: DoMessage (src/ts/cTSGameStateControllerDoMessage.cpp), one test for each group of
// messages, the constructor, the factory and the vtables. The three sides and what is compared are those of slice 2
// (tests/ts_game_state_controller_fixture.h). Each case sends a real message (cRZMessage2Standard) with parts drawn at
// random; the message, the object in it and the completion in its fourth word are compared afterwards too.
//
// Stood in on both sides, because they have tests of their own (slices 2, 3 and 5): the steps DoMessage runs, listed in
// Steps below, and BuildNeighborhoodLotsPath (0xc0b232). A step's stand-in logs its arguments and the controller's state.
//
// Narrowed:
// - AddRef and Release of lots, neighbourhood infos and the specification are not in the call log, only the counts at the
//   end: the original's references live until the end of the function (0xc34b9d takes one of an info that 0xc34b96 has
//   just returned, 0xc31c00 and 0xc31c5e one of the lot before), ours until the end of a handler.
// - RemovingNeighborhood: the globals' getter of the neighbourhood manager is not in the call log. The original asks
//   twice in a row (0xc31cb4 for the check, 0xc31ccb for the use), ours asks where it uses it.
// - The members of the globals that the original calls through unchecked are there: the neighbourhood (0xc35dd4), the lots'
//   group data (0xc34b81), the neighbourhood manager (0xc339af) and the family manager (0xc3484a); in
//   RemovingNeighborhood the neighbour manager too (0xc320c3).
// - 0xcbea26d7 comes with a loaded neighbourhood (0xc34b03 reads its vtable unchecked), and 0xf442d603 with a lot before
//   (0xc35bf2 reads its vtable unchecked).
// - RemovingNeighborhood: a neighbourhood always has a main one (0xc31d8e reads its vtable unchecked), and one that is a
//   main one itself goes away in the chooser only (0xc3213a reads the vtable of the main one's contents, which are not
//   loaded then: ORIGINAL-BUG in OnRemovingNeighborhood).

#include "ts_game_state_controller_fixture.h"

#include "audio/cTSAudioResourceManager.h"
#include "hook/hooks.h" // MemberAddress
#include "sg/cITSSGSystem.h"
#include "ifaces/GscObjectTable.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimSystem.h"

#include <vector>

namespace gsc_steps_test {
namespace {

constexpr uint32_t kJunk = 0x7ab10000; // above an answer of 16 or 8 bits

constexpr vtpair::Entry kControllerPairs[] = {
    {"cTSGameStateController", gsc_tables::kOriginalVTable, &gsc_tables::OwnTable<0>},
    {"cTSGameStateController (message target)", gsc_tables::kOriginalTargetVTable, &gsc_tables::OwnTable<4>},
};
REGISTER_VT_PAIRS(kControllerPairs);

// ---- What the fakes of this slice answer ----

struct Draw {
    bool stepResult;
    bool finds, accepts, hasFirst; // the neighbourhood by name, by accepted text, and the first one
    bool hasById, isMain;          // of the neighbourhood that goes away
    bool sameMain;                 // ... and the loaded one belongs to the same main one
    bool hasContents, loadsLots;
    bool isCategory13, isCategory16, isVacation;
    uint32_t homeLot, vacationLot;
    uint32_t lotTypes[3];
    int32_t dataFile;
    bool hasTemplate;
    uint32_t newKind;
    bool hasAudio;
    uint32_t hasDefinition, isPerson; // a bit for each object
    bool holds;                       // the object in the message has the interface asked for
} gDraw;

cRZString gLotName("a lot with a name longer than the small buffer");
cRZString gInfoNames[4];
cRZString gSpecificationTexts[2];
std::vector<cRZAutoRefCount<cITSObject>, GZServiceAllocator<cRZAutoRefCount<cITSObject>>> *gObjects;

uint32_t QuerySelf(Obj *self, uint32_t *a)
{
    if (!gDraw.holds) return kJunk;
    Give(a[1], IndexFrom(self, 0));
    return kJunk | 1;
}

uint32_t AnyLotType(Obj *self, uint32_t *) { return gDraw.lotTypes[IndexFrom(self, kLot)]; }
uint32_t InfoName(Obj *self, uint32_t *) { return P(&gInfoNames[IndexFrom(self, kNbh)]); }
uint32_t InfoKind(Obj *self, uint32_t *)
{
    return self == &F(kDefaultNbh) ? gDraw.newKind : gWorld.kinds[IndexFrom(self, kNbh)];
}

// kNbh goes away and belongs to kOtherNbh; the names drawn for the prefixes don't matter then.
uint32_t InfoByName(Obj *, uint32_t *) { return PointerIf(gDraw.finds, kNbh); }
uint32_t InfoAccepting(Obj *, uint32_t *) { return PointerIf(gDraw.accepts, kOtherNbh); }
uint32_t FirstInfo(Obj *, uint32_t *) { return PointerIf(gDraw.hasFirst, kSubNbh); }
uint32_t InfoById(Obj *, uint32_t *) { return PointerIf(gDraw.hasById, kNbh); }
uint32_t MainInfoByName(Obj *, uint32_t *a)
{
    const char *const name = Pointer<const char>(a[0]);
    if (std::strcmp(name, "N001") == 0) return P(&F(gDraw.isMain ? kNbh : kOtherNbh));
    return P(&F(kSubNbh));
}
uint32_t FreeName(Obj *, uint32_t *a)
{
    Pointer<cRZString>(a[0])->mString = "N017";
    return 0;
}

uint32_t Contents(Obj *, uint32_t *a)
{
    if (!gDraw.hasContents) return 0;
    if (a[1] == 0xcc2a6a30) Give(a[2], kOtherNeighbors);
    else Give(a[2], Pointer<const cGZPersistResourceKey>(a[0])->group == F(kNbh).id * 7 ? kHood : kMainHood);
    return 1;
}
uint32_t OpenPackage(Obj *, uint32_t *a)
{
    if (!gWorld.findsPackage) return 0;
    Give(a[1], kSegment3);
    return 1;
}

uint32_t NewObject(Obj *self, uint32_t *a)
{
    if (a[0] != 0x2c1e46ae) return ClassObject(self, a);
    Give(a[2], kOtherFamilies);
    return 1;
}
uint32_t Service(Obj *self, uint32_t *a)
{
    if (a[1] != cTSAudioResourceManager::kIid) return SystemService(self, a);
    if (!gDraw.hasAudio) return 0;
    Give(a[2], kAudio);
    return 1;
}

uint32_t AllObjects(Obj *, uint32_t *) { return P(gObjects); }
uint32_t ObjectDefinition(Obj *self, uint32_t *)
{
    F(kObjectDefinition).value[0] = IndexFrom(self, kObject0);
    return PointerIf(gDraw.hasDefinition >> F(kObjectDefinition).value[0] & 1, kObjectDefinition);
}
uint32_t DefinitionField(Obj *self, uint32_t *) { return gDraw.isPerson >> self->value[0] & 1 ? 1 : 2; }

// cITSObject has more slots than a fake: this one is behind them.
void *gObjectTable[240];
void __fastcall StandReport(Obj *self, void *, const char *message, bool flag)
{
    Ev(self->id);
    LogChars(message);
    Ev(flag);
}

uint32_t QuietAddRef(Obj *self, uint32_t *) { return Unlog(), uint32_t(++self->refs); }
uint32_t QuietRelease(Obj *self, uint32_t *) { return Unlog(), uint32_t(--self->refs); }

// ---- The steps ----

void LogState()
{
    LogMode();
    const Controller &c = *gWorld.controller;
    for (const uint32_t word : {P(c.mCurrentLot.Get()), P(c.mNeighborhoodInfo.Get()), P(c.mPreviousNeighborhoodInfo.Get()),
                                P(c.mDestinationNeighborhoodInfo.Get())})
        Ev(Norm(word));
    Ev(uint32_t(c.mRequestedApartment));
}

template <class T> uint32_t AsWord(T value)
{
    if constexpr (std::is_pointer_v<T>) return P(value);
    else return uint32_t(value);
}

template <uint32_t Rva, auto M> struct Step;
template <uint32_t Rva, class R, class... A, R (Controller::*M)(A...)> struct Step<Rva, M> : shape::StandIn {
    static R __fastcall Stand(Controller *, void *, A... arguments)
    {
        Note(Rva & 0xffffff);
        LogState();
        (LogArgument<A>(AsWord(arguments), '.'), ...);
        return R(gDraw.stepResult);
    }
    Step() : StandIn(Rva, M, &Stand) {}
};
template <uint32_t Rva, class R, class... A, R(__cdecl *M)(A...)> struct Step<Rva, M> : shape::StandIn {
    static R __cdecl Stand(A... arguments)
    {
        Note(Rva & 0xffffff);
        LogState();
        (LogArgument<A>(AsWord(arguments), '.'), ...);
        return R(gDraw.stepResult);
    }
    Step() : StandIn(Rva, M, &Stand) {}
};

bool __cdecl StandLots(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Note(0x23);
    LogString(name);
    Ev(userData);
    Ev(uint32_t(mask));
    static_cast<cRZString *>(out)->mString = "C:/User/Neighborhoods/N001/Lots/";
    return true;
}

struct Steps {
    Step<0xc2ee7a, &Controller::StartNextTemplate> startNextTemplate;
    Step<0xc2f421, &Controller::FinishNeighborhoodSave> finishNeighborhoodSave;
    Step<0xc2f601, &Controller::ImportSharedNeighborhood> importSharedNeighborhood;
    Step<0xc3026a, &Controller::CreateNeighborhood> createNeighborhood;
    Step<0xc36173, &Controller::LoadLot> loadLot;
    Step<0xc36489, &Controller::LoadLotByName> loadLotByName;
    Step<0xc365da, &Controller::AnswerSaveChoice> answerSaveChoice;
    Step<0xc3671c, &Controller::EnterNeighborhood> enterNeighborhood;
    Step<0xc369b7, &Controller::EnterNeighborhoodChooser> enterNeighborhoodChooser;
    Step<0xc369e8, &Controller::EvictFamily> evictFamily;
    Step<0xc36b98, &Controller::MoveFamilyOut> moveFamilyOut;
    Step<0xc36ccd, &Controller::LeaveLot> leaveLot;
    Step<0xc3705e, &Controller::FinishLeavingLot> finishLeavingLot;
    Step<0xc37230, &Controller::LeaveNeighborhood> leaveNeighborhood;
    Step<0xc37341, &Controller::SendNotification> sendNotification;
    Step<0xc375ae, &Controller::ImportNeighborhoodStep> importNeighborhoodStep;
    Step<0xc397bc, &Controller::ShowBusyWarning> showBusyWarning;
    Step<0xc398e4, &Controller::RefundLotOwner> refundLotOwner;
    Step<0xc39ae9, &Controller::TakeLotsFromFamily> takeLotsFromFamily;
    Step<0xc39b1a, &Controller::RemoveLot> removeLot;
    Step<0xc39b53, &Controller::TryQuit> tryQuit;
    Step<0xc39dc0, &Controller::RestoreTutorialNeighborhood> restoreTutorialNeighborhood;
    Step<0xc3a3c4, &Controller::RestoreMode> restoreMode;
    Step<0xc3a44a, &Controller::PostSaveNeighborhood> postSaveNeighborhood;
    Step<0xc3a53f, &Controller::AddLotToCatalog> addLotToCatalog;
    Step<0xc3a866, &Controller::ShutDownGame> shutDownGame;
    Step<0xc3adc3, &Controller::GoToLot> goToLot;
    Step<0xc3ba30, &Controller::GoToNeighborhood> goToNeighborhood;
    Step<0xc3be33, &Controller::Quit> quit;
    Step<0xc3c09f, &Controller::GoToNeighborhoodChooser> goToNeighborhoodChooser;
    Step<0xc3c26c, &Controller::UnloadNeighborhood> unloadNeighborhood;
    shape::StandIn lotsPath{0xc0b232, &BuildNeighborhoodLotsPath, &StandLots};
};

// ---- Setting them up ----

void DrawCase(std::mt19937 &rng)
{
    Draw &d = gDraw;
    d = Draw{};
    d.stepResult = rng() % 2;
    d.finds = rng() % 2;
    d.accepts = rng() % 2;
    d.hasFirst = rng() % 2;
    d.hasById = rng() % 8 != 0;
    d.isMain = rng() % 4 == 0;
    d.sameMain = rng() % 2;
    d.hasContents = rng() % 8 != 0;
    d.loadsLots = rng() % 6 != 0;
    d.isCategory13 = rng() % 4 == 0;
    d.isCategory16 = rng() % 4 == 0;
    d.isVacation = rng() % 2;
    d.homeLot = rng() % 3 ? rng() % 8 : 0;
    d.vacationLot = rng() % 2 ? rng() : 0;
    for (uint32_t &type : d.lotTypes) type = Pick(rng, {0, 0, 1, 2, 3, 5, 8, 9});
    d.dataFile = int32_t(rng() % 5) - 1;
    d.hasTemplate = rng() % 2;
    d.newKind = 1 + rng() % 7;
    d.hasAudio = rng() % 3 != 0;
    d.hasDefinition = rng() | rng();
    d.isPerson = rng() & rng();
    d.holds = true;
    for (uint32_t &kind : gWorld.kinds) kind = 1 + rng() % 7;
    constexpr const char *kTexts[] = {"a neighborhood", "", "a neighborhood with a name longer than the small buffer"};
    for (cRZString &name : gInfoNames) name.mString = kTexts[rng() % std::size(kTexts)];
    gSpecificationTexts[0].mString = "a terrain.sc4";
    gSpecificationTexts[1].mString = kTexts[rng() % std::size(kTexts)];
}

void ConfigureNeighborhoodFakes()
{
    for (unsigned info : {kNbh, kOtherNbh, kSubNbh, kDefaultNbh}) {
        F(info).Set(0, "dx", 0, &QuerySelf); // the out-parameter is only an address
        On<&cITSNeighborhoodInfo::GetName>(info, &InfoName);
        On<&cITSNeighborhoodInfo::SetFilePrefix>(info);
        On<&cITSNeighborhoodInfo::SetFieldAC>(info);
        On<&cITSNeighborhoodInfo::GetKind>(info, &InfoKind);
        On<&cITSNeighborhoodInfo::IsKind567>(info, kJunk | uint32_t(gDraw.isVacation));
        On<&cITSNeighborhoodInfo::IsCategory13WithFlag4>(info, kJunk | uint32_t(gDraw.isCategory13));
        On<&cITSNeighborhoodInfo::IsCategory16WithFlag4>(info, kJunk | uint32_t(gDraw.isCategory16));
    }
    On<&cITSNeighborhoodManager::GetByName>(kNbhManager, &InfoByName);
    On<&cITSNeighborhoodManager::FindAccepting>(kNbhManager, &InfoAccepting);
    On<&cITSNeighborhoodManager::GetById>(kNbhManager, &InfoById);
    On<&cITSNeighborhoodManager::First>(kNbhManager, &FirstInfo);
    On<&cITSNeighborhoodManager::NextFreeName>(kNbhManager, &FreeName, "x");
    F(kSpecification).Set(0, "dx", 0, &QuerySelf); // the out-parameter is only an address
    F(kSpecification).Set(13, "", &gSpecificationTexts[0]);
    F(kSpecification).Set(19, "", PointerIf(gDraw.hasTemplate, kOtherNbh));
    F(kSpecification).Set(20, "p");
    On<&nTSSG::cITSSGSystem::CheckDataFile>(kScene, uint32_t(gDraw.dataFile));

    for (unsigned hood : {kNeighborhood, kHood, kMainHood}) {
        On<&cITSNeighborhood::Initialize>(hood, 1u);
        On<&cITSNeighborhood::Shutdown>(hood, 1u);
        On<&cITSNeighborhood::SetDelegate>(hood);
        On<&cITSNeighborhood::GetSecondOwner>(hood, PointerIf(gWorld.hasGroupData, kGroupData));
        On<&cITSNeighborhood::GetOwner>(hood, &F(kSubNbh));
        On<&cITSNeighborhood::LoadLots>(hood, kJunk | uint32_t(gDraw.loadsLots));
        On<&cITSNeighborhood::ResetLots>(hood);
        On<&cITSNeighborhood::RewindLots>(hood, &RewindLots);
        On<&cITSNeighborhood::NextLot>(hood, &NextLot);
    }
    for (unsigned groupData : {kGroupData, kUnidentified34}) {
        On<&cITSNeighborhoodGroupData::Remove>(groupData);
        On<&cITSNeighborhoodGroupData::GetByKey>(groupData, &F(kHood));
    }
}

void ConfigureLotsAndPeople()
{
    for (unsigned lot : {kLot, kOtherLot, kDefaultLot}) {
        F(lot).Set(0, "dx", 0, &QuerySelf); // the out-parameter is only an address
        On<&cITSLotInfo::GetLotType>(lot, &AnyLotType);
    }
    On<&cITSBaseLotInfo::GetName>(kBaseLot, P(&gLotName));
    for (unsigned families : {kFamilies, kOtherFamilies}) {
        On<&cITSFamilyManager::RegisterMessages>(families, 1u);
        On<&cITSFamilyManager::UnregisterMessages>(families, 1u);
        On<&cITSFamilyManager::Load>(families, 1u);
        On<&cITSFamilyManager::Unload>(families);
        On<&cITSFamilyManager::Save>(families, 1u);
        On<&cITSFamilyManager::FindFamilyByLot>(families, &FamilyByLot);
    }
    for (unsigned neighbors : {kNeighbors, kOtherNeighbors}) {
        On<&cITSNeighborManager::RegisterMessages>(neighbors, 1u);
        On<&cITSNeighborManager::UnregisterMessages>(neighbors, 1u);
        On<&cITSNeighborManager::Reload>(neighbors, 1u);
        On<&cITSNeighborManager::Reset>(neighbors);
        On<&cITSNeighborManager::Save>(neighbors, 1u);
    }
    On<&cITSFamily::GetHomeLot>(kFamily, gDraw.homeLot);
    On<&cITSFamily::GetVacationLot>(kFamily, gDraw.vacationLot);
    On<&cITSFamily::SetVacationLot>(kFamily);
    On<&cITSSimulator::GetStoredClockState>(kSimulator, 0x4567u);
    On<&cITSSimSystem::GetFreeWill>(kSimSystem, kJunk | 0x5a);

    On<&ifaces::GscObjectTable::GetAllObjectsVector>(kObjects, &AllObjects);
    for (unsigned object : {kObject0, kObject1, kObject2}) {
        On<&cITSObject::GetAttributeTable>(object, &ObjectDefinition);
        F(object).vt = gObjectTable;
    }
    std::memcpy(gObjectTable, F(kObject0).table, sizeof(F(kObject0).table));
    gObjectTable[239] = reinterpret_cast<void *>(&StandReport);
    On<&cITSObjectDefinition::GetField>(kObjectDefinition, &DefinitionField);
    for (unsigned object : {kNbh, kOtherNbh, kSubNbh, kDefaultNbh, kLot, kOtherLot, kDefaultLot, kSpecification}) {
        F(object).Set(1, "", 0, &QuietAddRef);
        F(object).Set(2, "", 0, &QuietRelease);
    }
}

uint32_t AdvanceGenerations(Obj *, uint32_t *) { return LogMode(), 0; }

void ConfigureOthers()
{
    On<&cIGZFrameWork::GetSystemService>(kFramework, &Service);
    On<static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)>(kFramework, &NewObject);
    On<&cITSPersistSystem::GetResource>(kPersist, &Contents, "k.x..");
    On<&cITSPersistSystem::OpenSegment>(kPersist, &OpenPackage, ".x.ss..");
    On<&cIGZPersistResourceManager::AdvanceCacheGenerations>(kResources, &AdvanceGenerations);
    On<&cITSMainToolbar::SetPanelMode>(kToolbar, 1u);
    On<&cITSAudioResourceManager::StartPreloading>(kAudio, 1u);
}

// ---- The messages ----

// The parts of a message, in the order of the bits of kPart... in the class.
constexpr uint32_t kAllParts = 0x3f;

// What a type of message has in it.
struct Shape {
    uint32_t type;
    char object = 0;         // 'l' a lot, 'n' a neighbourhood, 's' a specification, 'm' a message, 'M' one with another in it
    bool completion = false; // the fourth word is a message (or null) whose reference the receiver takes
    bool firstIsFlag = false; // the first word is 0 or 1 rather than request flags
};

using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

MessageRef DrawReply(std::mt19937 &rng)
{
    MessageRef reply(new cRZMessage2Standard);
    reply->SetType(0x1234);
    reply->SetData1(DrawFlags(rng));
    reply->SetData2(rng() % 3 ? 1 : 0);
    reply->SetData3(rng() % 2);
    return reply;
}

// Any flags, half of the time with the bit that sets the counts back.
uint32_t DrawRequest(std::mt19937 &rng)
{
    const uint32_t flags = DrawFlags(rng) & ~0x40000u;
    return rng() % 2 ? flags | 0x40000 : flags;
}

struct Drawn {
    MessageRef message, object, inner, completion;
};

Drawn DrawMessage(const Shape &shape, std::mt19937 &rng)
{
    constexpr const char *kTexts[] = {"N001;a lot", "a lot with a name longer than the small buffer", "", "N001", "CAS!"};
    const uint32_t parts = rng() % 5 ? kAllParts : rng() | rng();
    Drawn drawn;
    drawn.message = MessageRef(new cRZMessage2Standard);
    cRZMessage2Standard &m = *drawn.message.Get();
    m.SetType(shape.type);
    const uint32_t flags = DrawRequest(rng);
    const uint32_t result = rng() % 4 ? 1 : rng() % 3;
    const uint32_t third = Pick(rng, {0, 1, 1, 2, 0xffffffff});
    const uint32_t text = rng() % 5;
    if (parts & 1) m.SetData1(shape.firstIsFlag ? flags >> 18 & 1 : flags);
    if (parts & 2) m.SetData2(result);
    if (parts & 4) m.SetData3(third);
    if (shape.completion) {
        drawn.completion = DrawReply(rng);
        const bool given = shape.type == 0x8d0d69ca || rng() % 3 != 0;
        if (parts & 8) m.SetVoid4(given ? drawn.completion.Get() : nullptr);
        if ((parts & 8) && given) drawn.completion->AddRef();
    } else if (parts & 8) {
        m.SetData4(rng());
    }
    if (parts & 0x10) m.SetString(new cRZString(kTexts[text]));
    if (parts & 0x20) {
        switch (shape.object) {
        case 'l': m.SetIGZUnknown(FakeAs<cIGZUnknown>(kLot + rng() % 2)); break;
        case 'n': m.SetIGZUnknown(FakeAs<cIGZUnknown>(kNbh + rng() % 3)); break;
        case 's': m.SetIGZUnknown(FakeAs<cIGZUnknown>(kSpecification)); break;
        case 'm':
        case 'M':
            drawn.object = DrawReply(rng);
            if (shape.object == 'M' && rng() % 3) {
                drawn.inner = DrawReply(rng);
                drawn.object->SetIGZUnknown(drawn.inner.Get());
            }
            m.SetIGZUnknown(drawn.object.Get());
            break;
        default: break;
        }
    }
    return drawn;
}

// The messages' own state, not what their words point to.
void LogPlain(const MessageRef &message)
{
    if (!message) return Ev(0);
    Ev(message->mType);
    Ev(message->mRefCount);
    Ev(message->mFlags);
    for (int i = 0; i < 3; ++i) Ev(message->mData[i]);
    Ev(message->mObject != nullptr);
    LogString(message->mString);
}

void Deliver(const Case &t, void *message)
{
    using Fn = bool(__thiscall *)(void *, void *);
    void *const face = static_cast<cIGZMessageTarget2 *>(&t.c);
    // Side 2 goes through our vtable, side 1 through the hook's entry.
    const Fn ours = t.side == 2 ? reinterpret_cast<Fn>(const_cast<void *>(gsc_tables::OwnSlot(4, 3)))
                                : reinterpret_cast<Fn>(&A::DoMessage);
    Ev(t.Function<Fn>(0xc31a9e, ours)(face, message));
}

struct NoMore {
    void operator()(const Case &) const {}
};

// Every one of `shapes` in turn, `cases` times. `more` adds to what was drawn.
template <size_t N, class More = NoMore>
void RunMessages(difftest::Context &ctx, const char *what, uint32_t cases, const Shape (&shapes)[N], More more = {})
{
    const Steps steps;
    for (const Shape &shape : shapes) {
        const auto prepare = [&](const Case &t) {
            DrawCase(t.rng);
            ConfigureNeighborhoodFakes();
            ConfigureLotsAndPeople();
            ConfigureOthers();
            // What is always there while the game runs.
            for (const auto &[slot, fake] :
                 {std::pair{6, kNeighborhood}, {7, kUnidentified34}, {8, kNbhManager}, {9, kFamilies}})
                gWorld.globals[slot] = &F(fake);
            more(t);
        };
        RunPrepared(ctx, what, cases, prepare, [&](const Case &t) {
            Drawn drawn = DrawMessage(shape, t.rng);
            Deliver(t, drawn.message.Get());
            for (const MessageRef *message : {&drawn.message, &drawn.object, &drawn.inner, &drawn.completion})
                LogPlain(*message);
        });
    }
}

} // namespace
} // namespace gsc_steps_test

DIFF_TEST(GameStateController_DoMessage_Requests, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x4beb45bb}, {0x8eb07eb9}, {0xebf16aac}, {0xcbea26d7, 'n'}, {0x2bea2063, 'n'},
                                 {0x2f90ce2e, 'n'}, {0xace5bfbe}, {0xcca3d89f}};
    RunMessages(ctx, "GameStateController_DoMessage_Requests", 500, kShapes);
    RunMessages(ctx, "GameStateController_DoMessage_Requests", 20, {{0xace5bfbe}}, [](const Case &t) {
        t.c.mModeId = Controller::kModeNeighborhood;
        t.c.mNeighborhoodInfo = nullptr;
    });
}

DIFF_TEST(GameStateController_DoMessage_Counts, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xcd91ece9}, {0xed9217de}};
    RunMessages(ctx, "GameStateController_DoMessage_Counts", 100, kShapes);
    const Steps steps;
    Run(ctx, "GameStateController_DoMessage_Counts", 60, [](const Case &t) {
        const MessageRef message(new cRZMessage2Standard);
        message->SetType(t.rng() % 2 ? 0xcd91ece9 : 0xed9217de);
        if (t.rng() % 4) message->SetData1(0);
        Deliver(t, message.Get());
    });
    Run(ctx, "GameStateController_DoMessage_Counts", 60, [](const Case &t) { // the lot becomes a template, or not
        const gz::AnyBoolean value(t.rng() % 2);
        const MessageRef message(new cRZMessage2Standard);
        message->SetType(0x0c61e46c);
        if (t.rng() % 4) message->SetVoid2(const_cast<gz::AnyBoolean *>(&value));
        Deliver(t, message.Get());
    });
}

DIFF_TEST(GameStateController_DoMessage_NotForUs, 0xc31a9e)
{
    using namespace gsc_steps_test;
    const Steps steps;
    Run(ctx, "GameStateController_DoMessage_NotForUs", 60, [](const Case &t) {
        const uint32_t which = t.rng() % 6;
        if (which == 0) return Deliver(t, nullptr);
        if (which == 1) { // not a cIGZMessage2Standard
            F(kMessage).Set(0, "dx", kJunk);
            return Deliver(t, &F(kMessage));
        }
        const MessageRef message(new cRZMessage2Standard);
        // The command to quit is one of many with this type; the others are for somebody else.
        message->SetType(which == 2 ? t.rng() : 0xed6c1159);
        if (which > 2) message->SetData1(which == 3 ? t.rng() : 0xed016522);
        Deliver(t, message.Get());
    });
}

DIFF_TEST(GameStateController_DoMessage_ClearLot, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xec1aac03}, {0x4cce5a9a, 'l'}, {0xad054f0e, 'l'}, {0xad5181c1, 'l'}};
    RunMessages(ctx, "GameStateController_DoMessage_ClearLot", 300, kShapes);
    RunMessages(ctx, "GameStateController_DoMessage_ClearLot", 40, {{0xec1aac03}},
                [](const Case &) { gWorld.globals[6] = nullptr; });
}

DIFF_TEST(GameStateController_DoMessage_PlayLots, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xcca60b55}, {0x4ca60fd7, 'l'}, {0x4d03c425}, {0x4d0444af}};
    RunMessages(ctx, "GameStateController_DoMessage_PlayLots", 200, kShapes);
}

DIFF_TEST(GameStateController_DoMessage_Started, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x6cb0b925}, {0x8cb0bd47}, {0x2cb0b7ed}};
    RunMessages(ctx, "GameStateController_DoMessage_Started", 300, kShapes);
}

DIFF_TEST(GameStateController_DoMessage_LotLoaded, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xad0bad87, 'm'}, {0x0ca62789}, {0x0ca62e86, 0, true}, {0xadadd4e2}};
    RunMessages(ctx, "GameStateController_DoMessage_LotLoaded", 200, kShapes);
}

DIFF_TEST(GameStateController_DoMessage_LotEntered, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xad750caa}, {0x6d338af6}, {0x8d338b1c}};
    RunMessages(ctx, "GameStateController_DoMessage_LotEntered", 1200, kShapes, [](const Case &t) {
        if (t.rng() % 8 == 0) Hold(t.c.mCurrentLot, kDefaultLot);
        if (t.rng() % 8 == 0) Hold(t.c.mNeighborhoodInfo, kDefaultNbh);
        if (t.rng() % 2) t.c.mModeId = Controller::kModeLot;
    });
    const Steps steps;
    Run(ctx, "GameStateController_DoMessage_LotEntered", 40, [](const Case &t) { // no lot, no neighbourhood
        if (t.rng() % 2) t.c.mCurrentLot = nullptr;
        else t.c.mNeighborhoodInfo = nullptr;
        t.c.mModeId = Controller::kModeLot;
        const MessageRef message(new cRZMessage2Standard);
        message->SetType(0x6d338af6);
        Deliver(t, message.Get());
    });
}

DIFF_TEST(GameStateController_DoMessage_LotLeft, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x2d0d20ad, 'm'},     {0x8d03c06d, 'm'}, {0x6d03d837},
                                 {0xcd03d191},          {0x0d03d4d5},      {0x0d03d4da, 'n'},
                                 {0x0d03d6e0, 0, true}, {0x4da3d8d9, 0, true}, {0x2f31d85a, 'n'},
                                 {0xf442da0f, 'm'}};
    RunMessages(ctx, "GameStateController_DoMessage_LotLeft", 200, kShapes);
    RunMessages(ctx, "GameStateController_DoMessage_LotLeft", 60, {{0x0d03d4da, 'n'}},
                [](const Case &) { gDraw.holds = false; });
}

DIFF_TEST(GameStateController_DoMessage_Saved, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xed51d9b3, 'M'}, {0x8d51c35b},      {0x0d51af08},
                                 {0x6d517f83},      {0xed51b0e4, 'n'}, {0x0d51ecc5, 'n'}};
    RunMessages(ctx, "GameStateController_DoMessage_Saved", 200, kShapes);
}

DIFF_TEST(GameStateController_DoMessage_NeighborhoodLoaded, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x4cdeb4e5, 'n'}, {0x8d0d69ca, 'n', true}, {0x4d0d7373}, {0x8d0441f9}, {0x0d0d7136},
                                 {0x6d0d7287},      {0x8da27b63},            {0xed0d4f32, 'n'}, {0xed0d4f39}};
    RunMessages(ctx, "GameStateController_DoMessage_NeighborhoodLoaded", 200, kShapes);
}

DIFF_TEST(GameStateController_DoMessage_NewNeighborhood, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x6c968570, 's'}, {0xadc99ddf, 's'}, {0xeeb870e1, 'n', false, true}, {0x4eb8713a},
                                 {0x6dc9a87c},      {0xf442da0a},      {0xf442d603}};
    RunMessages(ctx, "GameStateController_DoMessage_NewNeighborhood", 500, kShapes, [](const Case &t) {
        t.c.mInstallingTemplates = t.rng() % 4 == 0;
        Hold(t.c.mLotBefore, t.rng() % 2 ? kLot : kOtherLot);
    });
    RunMessages(ctx, "GameStateController_DoMessage_NewNeighborhood", 40, {{0xadc99ddf, 's'}, {0xeeb870e1, 'n', false, true}},
                [](const Case &) { gDraw.holds = false; });
}

DIFF_TEST(GameStateController_DoMessage_NoToolbar, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xf442da0a}};
    RunMessages(ctx, "GameStateController_DoMessage_NoToolbar", 10, kShapes, [](const Case &) { Empty(kToolbarCell); });
}

DIFF_TEST(GameStateController_DoMessage_RemovingNeighborhood, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0xc6}};
    RunMessages(ctx, "GameStateController_DoMessage_RemovingNeighborhood", 1500, kShapes, [](const Case &t) {
        On<&cITSNeighborhoodManager::GetByName>(kNbhManager, &MainInfoByName);
        gWorld.quietManager = true;
        gWorld.globals[10] = &F(kNeighbors);
        gPrefixes[0].mString = "N001";
        gPrefixes[1].mString = gDraw.sameMain ? "N001" : "N002";
        gPrefixes[2].mString = gDraw.sameMain ? "N001" : "N003";
        if (t.rng() % 8 == 0) gWorld.globals[8] = nullptr;
        if (t.rng() % 3 == 0) t.c.mModeId = Controller::kModeNeighborhoodChooser;
        if (t.rng() % 4 == 0) Hold(t.c.mNeighborhoodInfo, kDefaultNbh);
        if (t.rng() % 8 == 0) t.c.mNeighborhoodInfo = nullptr;
        if (gDraw.isMain) t.c.mModeId = Controller::kModeNeighborhoodChooser;
    });
}

DIFF_TEST(GameStateController_DoMessage_Cinematic, 0xc31a9e)
{
    using namespace gsc_steps_test;
    constexpr Shape kShapes[] = {{0x2ef0d374}, {0x4c8e7905}};
    RunMessages(ctx, "GameStateController_DoMessage_Cinematic", 200, kShapes, [](const Case &t) {
        alignas(8) static uint8_t sStorage[sizeof(*gObjects)];
        gObjects = ::new (sStorage) std::remove_pointer_t<decltype(gObjects)>;
        const uint32_t count = t.rng() % 4;
        for (uint32_t i = 0; i < count; ++i)
            gObjects->emplace_back(t.rng() % 6 ? FakeAs<cITSObject>(kObject0 + i) : nullptr);
        if (t.rng() % 4) t.c.mModeId = Controller::kModeLot;
    });
}

namespace gsc_steps_test {
namespace {

using Factory = Controller *(__cdecl *)();

// Every word of a new controller but its vtables, the fields the original leaves unset and the containers' nodes.
void CaptureNew(Blob &b, Controller &c, vtpair::Side side)
{
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(&c), side, gsc_tables::kOriginalVTable));
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(&c, 4), side, gsc_tables::kOriginalTargetVTable));
    CaptureObject(b, c);
    for (const uint32_t id : c.mMessageIds) b.push_back(id);
    for (const uint32_t offset : {0x30u, 0x34u, 0x38u, 0x3cu, 0x40u, 0x84u}) b.push_back(vtpair::WordAt(&c, offset));
    b.push_back(uint32_t(c.mNewCharacterGuids.size()));
}

} // namespace
} // namespace gsc_steps_test

DIFF_TEST(GameStateController_Constructor, 0xc2e7c6, 0xc373d7)
{
    using namespace gsc_steps_test;
    Image image;
    for (const bool factory : {false, true}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(1);
            DrawWorld(rng);
            ConfigureFakes();
            difftest::AllocationCounter allocations;
            Controller *c;
            alignas(8) uint8_t storage[sizeof(Controller)];
            std::memset(storage, 0, sizeof(storage)); // for the fields the original does not set
            Blob &b = blobs[side];
            if (factory) {
                c = side == 0 ? ctx.Original<Factory>(0xc373d7)() : Controller::Create();
            } else {
                using Fn = void *(__thiscall *)(void *);
                const Fn construct = side == 0 ? ctx.Original<Fn>(0xc2e7c6) : reinterpret_cast<Fn>(&A::Construct);
                c = static_cast<Controller *>(construct(storage));
                b.push_back(P(c) == P(storage));
            }
            b.push_back(uint32_t(allocations.Blocks()));
            CaptureNew(b, *c, side == 0 ? vtpair::Side::Original : vtpair::Side::Ours);
            if (factory) delete c;
            else c->cTSGameStateController::~cTSGameStateController();
            b.push_back(uint32_t(allocations.Blocks()));
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "GameStateController_Constructor", factory);
    }
}

// The slots whose bodies are folded with those of other classes, each called through the object's own vtable.
DIFF_TEST(GameStateController_FoldedSlots, 0x7263e4, 0x72c497, 0x6729e0, 0x255730)
{
    using namespace gsc_steps_test;
    const auto prepare = [](const Case &t) {
        Hold(t.c.mCurrentLot, kLot);
        Hold(t.c.mDestinationLotInfo, kOtherLot);
        Hold(t.c.mNeighborhoodInfo, kNbh);
        Hold(t.c.mPreviousNeighborhoodInfo, kOtherNbh);
        Hold(t.c.mDestinationNeighborhoodInfo, kSubNbh);
        t.c.mModeId = t.rng();
        t.c.mRequestedApartment = int32_t(t.rng());
        t.c.mDeferLoadStep = t.rng() % 2;
        t.c.mLotTransition.mActive = t.rng() % 2;
        t.c.mLotTransition.mLotNumber = int32_t(t.rng());
    };
    RunPrepared(ctx, "GameStateController_FoldedSlots", 40, prepare, [](const Case &t) {
        void *const object = &t.c;
        void **const slots = *static_cast<void ***>(object);
        const auto word = [&](unsigned slot) { return reinterpret_cast<uint32_t(__thiscall *)(void *)>(slots[slot])(&t.c); };
        for (const unsigned slot : {6u, 7u, 8u, 9u, 10u, 13u, 17u}) Ev(Norm(word(slot)));
        for (const unsigned slot : {5u, 15u, 27u}) Ev(word(slot));
        for (const unsigned slot : {22u, 26u}) Ev(word(slot) & 0xff); // al
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(slots[23])(&t.c, DrawBool(t.rng));
        Ev(word(1));
        void *const target = static_cast<cIGZMessageTarget2 *>(&t.c);
        Ev(reinterpret_cast<uint32_t(__thiscall *)(void *)>((*static_cast<void ***>(target))[1])(target));
    });
}

DIFF_TEST(GameStateController_AssignRef, 0xc2ee05)
{
    using namespace gsc_steps_test;
    using Ref = cRZAutoRefCount<cIGZUnknown>;
    Run(ctx, "GameStateController_AssignRef", 40, [](const Case &t) {
        const auto draw = [&] { return t.rng() % 3 ? FakeAs<cIGZUnknown>(kFamily + t.rng() % 2) : nullptr; };
        Ref target(draw());
        const Ref other(draw());
        const Ref &source = t.rng() % 4 ? other : target;
        using Fn = Ref &(__thiscall *)(void *, const Ref &);
        const auto ours = MemberAddress(static_cast<Ref &(Ref::*)(const Ref &)>(&Ref::operator=));
        Ev(&t.Function<Fn>(0xc2ee05, ours)(&target, source) == &target);
        Ev(Norm(P(target.Get())));
    });
}
