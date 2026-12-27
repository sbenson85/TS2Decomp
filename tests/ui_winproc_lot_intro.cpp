// Differential tests for cTSWinProcLotIntro (0x74 bytes, vtables 0xdd9044, +4 0xdd905c, +8 0xdd9074), the screens the game
// shows on its way to a lot, a neighbourhood or Create-a-Sim. docs/subsystems/ui-game/game-state-and-save.md, "The
// transition screens".
//
// Each scenario runs on an object the original built and on ours, in the loading screen's world
// (tests/ui_winproc_game_load_fx.h) with a family, a lot and an inventory added, and the logs must be the same: every call
// with an effect in its order, and all the screen holds.
//
// fakes: cITSFamily, cITSFamilyManager, cITSLotInfo, cITSBaseLotInfo, cITSNeighborhood, cITSInventory, cITSInventoryToken,
// cITSObjectSelector, cITSObjectDefinition, cIEdithObjectModule, cITSObject, cITSUIThumbnailService, cIGZLegacyImage
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked.
//   - 0x5bef0d has the set-up of a text three times over, each with its calls in another order (it is hidden at 0x5bf077
//     after its colour, at 0x5bf101 before it, at 0x5bf1d0 after its flag); none of them depends on another. The calls
//     between the text's creation and its insertion are compared as a set (SortTextSetUps).
//   - 0x5be26a leaves the window and its size unset (0x5be2aa stores +0x18 and 0x5be2b1 +0x20, 0x5be2d3 +0x44 and 0x5be2d6
//     +0x50, nothing +0x1c, +0x48 or +0x4c), ours clears them: compared once 0x5bef0d set them.
//   - 0x5c00b3 asks the window for its buffer at 0x5c00e6 and drops it; ours does not ask.
#include "ui_winproc_game_load_fx.h"
#include "vt_pairs.h"

#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGameStateController.h"
#include "ui/ElideText.h"
#include "ui/cGZWinGen.h"
#include "ui/cTSWinProcLotIntro.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace vacdlg {
inline const ClassFacts kLotIntro{
    0x74,
    0x5be26a,
    0x5be349,
    {{0, cTSWinProcLotIntro::kOriginalVTable, 5},
     {4, cTSWinProcLotIntro::kOriginalWinProcVTable, 5},
     {8, cTSWinProcLotIntro::kOriginalMessageTargetVTable, 4}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcLotIntro>() { return kLotIntro; }
} // namespace vacdlg

using namespace loadfx;

namespace {

using Intro = cTSWinProcLotIntro;
using Transition = Intro::Transition;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLotIntro+0", Intro::kOriginalVTable, &Intro::OwnVTable},
    {"cTSWinProcLotIntro+4", Intro::kOriginalWinProcVTable, &Intro::OwnWinProcVTable},
    {"cTSWinProcLotIntro+8", Intro::kOriginalMessageTargetVTable, &Intro::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kScreenGroup = 0x7f3a262a, kFamilyGroup = 0x7fa7dc7c;
constexpr uint32_t kWitchFlight = 0x153df2a2, kWalkingCar = 0x9327ce01, kAirportShuttle = 0x13203c11,
                   kRestorableCar = 0x5424fd22, kOtherCar = 0x1111, kSofa = 0x2222;

int32_t Pick(std::mt19937 &rng, int32_t from, int32_t to)
{
    return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
}
bool Coin(std::mt19937 &rng) { return (rng() >> 7 & 1) != 0; }

// ---- the world -------------------------------------------------------------------------------------------------------

// A picture whose rectangle does not start at 0, 0.
struct Image : Buffer {
    int32_t rect[4];
    Image(const std::string &label, int32_t w, int32_t h) : Buffer(label, w, h), rect{3, 5, 3 + w, 5 + h}
    {
        On<12, 0>([this](const uint32_t *) { return U(rect); });
    }
};

struct IntroWorld;
IntroWorld *gIntro = nullptr;

// An object on the lot: only slot 293 is asked, which is past the end of an Obj's table.
struct LotObject {
    static constexpr int kMaterialSlot = 293;
    void **vt = table;
    void *table[kMaterialSlot + 1] = {};
    Obj *materials[2];
    static uint32_t __fastcall MaterialAt(LotObject *self, void *, uint32_t index) { return U(self->materials[index]); }
    LotObject(Obj &first, Obj &second) : materials{&first, &second}
    {
        table[kMaterialSlot] = reinterpret_cast<void *>(&MaterialAt);
    }
};

struct Token : Obj {
    uint32_t guid, objectId;
    Token(uint32_t itsGuid, uint32_t itsObject) : Obj("token" + X(itsGuid)), guid(itsGuid), objectId(itsObject)
    {
        Get<6>(guid);
        Get<27>(objectId);
    }
};

struct Household : Obj {
    cRZString title;
    uint32_t id, memberCount = 3;
    Household(uint32_t itsId, const std::string &itsTitle)
        : Obj("family" + N(static_cast<int32_t>(itsId))), title(itsTitle), id(itsId)
    {
        On<24, 1>([this](const uint32_t *a) { return a[0] == 3 ? memberCount : 0x99u; });
        On<37, 0>([this](const uint32_t *) { return U(&title); });
        Get<41>(id);
    }
};

struct Selector : Obj { // with its definition
    Obj definition;
    Obj *definitionObj = &definition;
    uint32_t function;
    Selector(const std::string &label, uint32_t itsFunction)
        : Obj(label), definition(label + ".definition"), function(itsFunction)
    {
        GetObj<4>(definitionObj);
        definition.On<3, 1>([this](const uint32_t *a) { return a[0] == 0x5e ? function : 0x7777u; });
    }
};

struct IntroWorld : LoadWorld {
    // The lot, and who lives there.
    Obj lotInfo{"lotInfo"}, baseLotInfo{"baseLotInfo"};
    Obj *lotInfoObj = &lotInfo, *baseLotInfoObj = &baseLotInfo;
    int32_t lotNumber = 12;
    uint32_t lotType = 0;
    cRZString baseName{"A Lot"};
    Household *resident = nullptr, *visitor = nullptr, *newcomer = nullptr; // made in Create-a-Sim
    bool lotFlagsLocked = false;
    LotTransitionInfo journey{};

    Hood *owner = nullptr, *destination = nullptr; // the current neighbourhood's, and the one the game goes to
    Obj mainNeighborhood{"mainNeighborhood"}, resource{"resource"}, mainResource{"mainResource"};
    Obj *mainNeighborhoodObj = nullptr;
    uint32_t group = 0x51, mainGroup = 0x52;

    // What the family travels in.
    Obj inventory_{"inventory_"};
    Obj *inventoryObj = &inventory_;
    std::vector<Obj *> tokens;
    std::map<uint32_t, Obj *> selectors; // by guid
    Obj materialA{"materialA"}, materialB{"materialB"};
    LotObject lotObject{materialA, materialB};
    std::map<uint32_t, int16_t> objectIds; // the object made from a stored one; 0: none
    bool objectFound = true;

    bool haveFamilyPicture = true;
    int32_t letterWidth = 9;
    uint32_t playUntil = 0;

    explicit IntroWorld(difftest::Context &ctx) : LoadWorld(ctx)
    {
        difftest::NotCounted quiet;
        gIntro = this;
        screen.On<98, 2>([](const uint32_t *a) {
            return Log("screen.SetCursor(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        screen.On<107, 0>([](const uint32_t *) { return 0u; }); // its buffer, which nothing is done with
        com.On<3, 3>([this](const uint32_t *a) {
            Obj *const object = missingClasses.count(a[0]) ? nullptr : &MakeControl(a[0]);
            Log("make " + X(a[0]) + (object ? "" : " failed"));
            if (!object) return Put(a[2], nullptr), Bool(false);
            return Bool(object->Query(a[1], a[2]));
        });

        Text_(kScreenGroup, 0x84, 0x10, "loading");
        Text_(kScreenGroup, 0x84, 0x2c, "the chooser");
        Text_(kScreenGroup, 0xcd, 0x13, "making a neighbourhood");
        Text_(kFamilyGroup, 7, 3, "a new family");
        Text_(kFamilyGroup, 7, 4, "the %s family");
        Text_(kFamilyGroup, 200, 1, "the %s household");
        Text_(kFamilyGroup, 200, 2, "a new student");

        controller_.On<8, 0>([this](const uint32_t *) { return U(destination); });
        controller_.GetObj<13>(lotInfoObj);
        controller_.On<15, 0>([](const uint32_t *) { return 0x21u; });
        controller_.On<16, 0>([this](const uint32_t *) { return U(newcomer); });
        controller_.Get<26>(lotFlagsLocked);
        controller_.On<28, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &journey, sizeof journey);
            return 0u;
        });
        lotInfo.GetObj<4>(baseLotInfoObj);
        lotInfo.Get<18>(lotNumber);
        lotInfo.On<19, 0>([this](const uint32_t *) { return U(&baseName); });
        baseLotInfo.Get<8>(lotType);
        families.On<10, 1>([this](const uint32_t *a) { return static_cast<int32_t>(a[0]) == lotNumber ? U(resident) : 0u; });
        families.On<11, 1>([this](const uint32_t *a) { return a[0] == 0x21 ? U(visitor) : 0u; });
        neighborhood.GetObj<11>(mainNeighborhoodObj);
        neighborhood.On<15, 0>([this](const uint32_t *) { return U(owner); });
        neighborhood.On<16, 0>([this](const uint32_t *) { return U(&resource); });
        neighborhood.GetObj<36>(inventoryObj);
        mainNeighborhood.On<16, 0>([this](const uint32_t *) { return U(&mainResource); });
        resource.Get<6>(group);
        mainResource.Get<6>(mainGroup);
        inventory_.On<28, 1>([this](const uint32_t *a) { return Put(a[0], tokens.data()), a[0]; });
        inventory_.On<29, 1>([this](const uint32_t *a) { return Put(a[0], tokens.data() + tokens.size()), a[0]; });

        definitions.On<14, 1>([this](const uint32_t *a) { return U(vacdlg::Find(selectors, a[0])); });
        objects.faces[cIEdithObjectModule::kIid] = &objects;
        objects.On<88, 4>([this](const uint32_t *a) {
            const auto *placement = reinterpret_cast<const uint16_t *>(a[3]);
            Log("objects.Load(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + ",[" + N(placement[0]) + "," + N(placement[1]) +
                "," + N(placement[2]) + "," + N(placement[3]) + "])");
            // Only ax is the answer.
            return 0x5a5a0000u | static_cast<uint16_t>(vacdlg::Find(objectIds, a[0]));
        });
        objects.On<29, 1>([this](const uint32_t *a) {
            for (const auto &made : objectIds)
                if (static_cast<uint32_t>(static_cast<int32_t>(made.second)) == a[0]) return objectFound ? U(&lotObject) : 0u;
            return Log("no object " + X(a[0])), 0u;
        });
        objects.On<17, 1>([](const uint32_t *a) { return Log("objects.Delete(" + N(a[0] & 0xffff) + ")"), 0u; });
        thumbnails.On<6, 5>([this](const uint32_t *a) {
            Log("family picture(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")" + (haveFamilyPicture ? "" : " failed"));
            if (!haveFamilyPicture) return Put(a[4], nullptr), Bool(false);
            return Bool(Make<Image>("family picture", 300, 310).Query(a[3], a[4]));
        });
        thumbnails.On<38, 7>([this](const uint32_t *a) {
            const bool found = !previewFails;
            Log("preview(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + NameOf(a[2]) + "," + N(a[3]) + "," + N(a[4]) + ")" +
                (found ? "" : " failed"));
            if (!found) return Put(a[6], nullptr), Bool(false);
            return Bool(Make<Image>("preview of " + NameOf(a[0]), 320, 200).Query(a[5], a[6]));
        });

        owner = &Make<Hood>(1, 1, "N001");
        destination = &Make<Hood>(2, 1, "N002");
        current = owner;
        for (Hood *hood : {owner, destination}) {
            hood->On<16, 1>([hood](const uint32_t *a) {
                return Bool(hood->prefix.mString == reinterpret_cast<const char *>(a[0]));
            });
        }
        for (Obj *object : {&lotInfo, &baseLotInfo, &mainNeighborhood, &resource, &mainResource, &inventory_, &materialA,
                            &materialB, &neighborhood, &families, &definitions, &objects})
            watched.push_back(object);
        gLog.clear();
    }
    ~IntroWorld() { gIntro = nullptr; }
    bool previewFails = false;

    // A control of the loading screen's world, with what only these screens ask of it.
    Obj &MakeControl(uint32_t classId)
    {
        difftest::NotCounted quiet;
        Obj &object = *MakeOf(classId);
        if (classId == kTextClass) {
            auto &text = static_cast<TextControl &>(object);
            text.On<5, 2>([this, &text](const uint32_t *a) {
                text.window.width = letterWidth * static_cast<int32_t>(captions[&text.window].mString.size());
                return Log(text.name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), Bool(true);
            });
            text.On<8, 2>([&text](const uint32_t *a) {
                return Log(text.name + ".SetColorRGB(" + N(a[0]) + "," + X(a[1]) + ")"), Bool(true);
            });
            text.On<23, 2>([&text](const uint32_t *a) {
                return Log(text.name + ".SetMargins(" + N(a[0]) + "," + N(a[1]) + ")"), Bool(true);
            });
        }
        if (classId == kPlayerClass) {
            object.Get<10>(playUntil);
            object.On<9, 1>([this, &object](const uint32_t *a) {
                playUntil = a[0];
                return Log(object.name + ".PlayUntil(" + X(a[0]) + ")"), 0u;
            });
        }
        return object;
    }
    template <class I> Control &GiveControl(cRZAutoRefCount<I> &member, uint32_t classId)
    {
        auto &control = static_cast<Control &>(MakeControl(classId));
        member = control.As<I>();
        difftest::NotCounted quiet;
        control.window.parent = &screen;
        screen.children.push_back(&control.window);
        return control;
    }
    void AddToken(uint32_t guid, uint32_t objectId, int16_t id)
    {
        tokens.push_back(&Make<Token>(guid, objectId));
        if (objectId) objectIds[objectId] = id;
    }
    void AddSelector(uint32_t guid, uint32_t function)
    {
        selectors[guid] = &Make<Selector>("selector" + X(guid), function);
    }
};

// Everything the family may travel in, or nothing.
void AddVehicles(IntroWorld &world, std::mt19937 &rng)
{
    constexpr uint32_t kGuids[] = {kWitchFlight, kWalkingCar, kAirportShuttle, kRestorableCar, kOtherCar, kSofa};
    for (uint32_t guid : kGuids) {
        if (rng() % 6 == 0) continue;
        const bool isVehicle = guid != kRestorableCar && guid != kSofa;
        world.AddSelector(guid, (isVehicle ? 0x20u : 0u) | (Coin(rng) ? 0x504u : 0u));
        if (rng() % 8 == 0) static_cast<Selector *>(world.selectors[guid])->definitionObj = nullptr;
    }
    const int count = Pick(rng, 0, 6);
    for (int i = 0; i < count; ++i) {
        if (rng() % 8 == 0) {
            world.tokens.push_back(nullptr);
            continue;
        }
        const int16_t id = rng() % 6 == 0 ? int16_t{0} : static_cast<int16_t>(Pick(rng, -40, 400) * 2 + 1);
        world.AddToken(kGuids[rng() % std::size(kGuids)], rng() % 5 == 0 ? 0u : 0x900u + i, id);
    }
    world.objectFound = rng() % 8 != 0;
    world.previewFails = rng() % 5 == 0;
    if (Coin(rng)) world.mainNeighborhoodObj = &world.mainNeighborhood;
}

std::string RandomText(std::mt19937 &rng)
{
    constexpr int kLengths[] = {0, 1, 12, 75, 76, 77, 94, 95, 96, 130};
    return std::string(kLengths[rng() % std::size(kLengths)], static_cast<char>('a' + rng() % 26));
}

// A place to go to and somebody to go there.
void Arrange(IntroWorld &world, std::mt19937 &rng)
{
    constexpr int32_t kLetters[] = {5, 8, 9, 10};
    world.letterWidth = kLetters[rng() % std::size(kLetters)];
    world.desk.width = Pick(rng, 640, 2000), world.desk.height = Pick(rng, 480, 1200);
    world.screen.left = Pick(rng, -9, 9), world.screen.top = Pick(rng, -9, 9);
    world.screen.width = Pick(rng, 640, 2000), world.screen.height = Pick(rng, 480, 1200);
    world.animationWidth = Pick(rng, 1, 1500), world.animationHeight = Pick(rng, 1, 1300);
    world.animationThere = rng() % 6 != 0;
    world.lotType = rng() % 12;
    world.baseName.mString = RandomText(rng);
    world.lotFlagsLocked = Coin(rng);
    if (rng() % 3 == 0) world.resident = &world.Make<Household>(7u, RandomText(rng));
    if (rng() % 3 == 0) world.visitor = &world.Make<Household>(8u, RandomText(rng));
    if (rng() % 3 != 0) world.newcomer = &world.Make<Household>(9u, RandomText(rng));
    for (Household *family : {world.resident, world.visitor, world.newcomer})
        if (family && rng() % 5 == 0) family->memberCount = 0;
    world.haveFamilyPicture = rng() % 6 != 0;
    for (Hood *hood : {world.owner, world.destination}) {
        hood->kind = rng() % 10;
        hood->category = Pick(rng, 2, 4);
        hood->title.mString = RandomText(rng);
    }
    if (rng() % 6 == 0) world.destination->prefix.mString = "Tutorial";
    world.journey.mActive = Coin(rng);
    world.journey.mLotNumber = Coin(rng) ? world.lotNumber : 77;
    AddVehicles(world, rng);
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

bool __cdecl StandIntroPicture(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImage(" + X(instance) + "," + X(group) + ")");
    if (gIntro->missingImages.count(instance)) return Put(U(out), nullptr), false;
    return gIntro->Make<Image>("image" + X(instance), 412, 207).Query(iid, U(out));
}
void __cdecl StandElide(cRZString *text, uint32_t font, int32_t width, int32_t height, bool wrap)
{
    Log("Elide(" + std::string(text->ToChar()) + "," + X(font) + "," + N(width) + "," + N(height) + "," + N(wrap) + ")");
    difftest::NotCounted quiet;
    text->mString.resize(std::min<size_t>(text->mString.size(), 12)); // no longer than the string itself holds
}
struct IntroStands : LoadStands {
    shape::StandIn introPicture{0x743877, &ui_image::LoadUIImageResource, &StandIntroPicture};
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElide};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

void LogIntro(Intro &intro)
{
    std::string steps;
    for (int i = 0; i < 17; ++i) steps += " " + X(intro.mStepsOfParts[i]);
    Log("to " + N(static_cast<int32_t>(intro.mTransition)) + ", window " + NameOf(U(intro.mWindow)) + " " + N(intro.mWidth) +
        "x" + N(intro.mHeight) + ", color " + X(intro.mBackgroundColor) + ", step " + X(intro.mStepCount) + " part " +
        X(intro.mAnimationPart) + " ticks " + X(intro.mTickCount) + ", travels " + N(intro.mIsWalking) +
        N(intro.mIsByShuttle) + N(intro.mIsFlying) + ", ids " + N(static_cast<int32_t>(intro.mMessageIds.size())) + ", refs " +
        N(static_cast<int32_t>(intro.mRefCount)) + ", " + N(intro.mUnidentified10) + " " + X(intro.mUnidentified18) +
        (intro.mDeferredStep ? ", a step waits" : ""));
    Log("steps" + steps);
    Log(Names({intro.mTitleFont.Get(), intro.mTextFont.Get(), intro.mFamily.Get(), intro.mLot.Get(), intro.mTextAbove.Get(),
               intro.mTitle.Get(), intro.mTextBelow.Get(), intro.mFamilyPicture.Get(), intro.mPicture.Get(),
               intro.mAnimation.Get()}));
}

// See the narrowings: the calls that set up a new text, in no order.
void SortTextSetUps()
{
    difftest::NotCounted quiet;
    auto from = gLog.begin();
    while ((from = std::find(from, gLog.end(), "make " + X(kTextClass))) != gLog.end()) {
        ++from;
        const auto to = std::find_if(from, gLog.end(), [](const std::string &line) {
            return line.find(".InsertChild(") != std::string::npos || line.find("make ") == 0;
        });
        std::sort(from, to);
        from = to;
    }
}

class Introduction {
public:
    Introduction(Subject<Intro> &itsSubject, IntroWorld &itsWorld) : subject(itsSubject), world(itsWorld)
    {
        subject->mWindow = world.screen.As<cIGZWin>();
        subject->mWidth = world.desk.width, subject->mHeight = world.desk.height;
        subject->mRefCount = 1;
        HoodWorld::listener = U(subject.get()) + 8;
    }
    Intro *operator->() { return subject.get(); }
    void Send(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
    {
        WindowMessage message = Message(id, param1, param2);
        const bool handled = subject.CallFace<bool>(4, 3, &world.screen, &message);
        Log("message " + X(id) + " " + N(handled));
        LogIntro(*subject.get());
    }
    void GoTo(uint32_t transition)
    {
        subject.Call<void>(3, transition);
        Send(cGZWinGen::kAttachedMessage);
    }
    void Hear(cRZMessage2Standard &message)
    {
        const bool handled = subject.CallFace<bool>(8, 3, static_cast<void *>(&message));
        Log("heard " + X(message.GetType()) + " " + N(handled));
        LogIntro(*subject.get());
    }
    void Hear(uint32_t type)
    {
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(type);
        Hear(*message.Get());
    }
    // A load step is due: `next` is the message that lets it go ahead.
    void Step(uint32_t next)
    {
        cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard), message(new cRZMessage2Standard);
        step->SetType(next);
        message->SetType(Intro::kMsgDeferredStep);
        message->SetIGZUnknown(step.Get());
        Hear(*message.Get());
    }
    // Any of the screen's parts, each there or not; the texts come together, as the screen makes them.
    void GiveParts(std::mt19937 &rng, uint32_t parts)
    {
        const auto place = [&rng](Control &control) {
            control.window.left = Pick(rng, -50, 900), control.window.top = Pick(rng, -50, 700);
            control.window.width = Pick(rng, 0, 1300), control.window.height = Pick(rng, 0, 1000);
        };
        if (parts & 1) place(world.GiveControl(subject->mTextAbove, kTextClass));
        if (parts & 2) place(world.GiveControl(subject->mTitle, kTextClass));
        if (parts & 4) place(world.GiveControl(subject->mTextBelow, kTextClass));
        if (parts & 8) place(world.GiveControl(subject->mFamilyPicture, kBitmapClass));
        if (parts & 16) place(world.GiveControl(subject->mPicture, kBitmapClass));
        if (parts & 32) place(world.GiveControl(subject->mAnimation, kPlayerClass));
    }

    Subject<Intro> &subject;
    IntroWorld &world;
};
constexpr uint32_t kTexts = 7;

// Runs `scenario(intro, world)` on both sides and compares what they did. The original must have done `expected`.
template <class Build, class Scenario>
void CompareIntros(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build,
                   Scenario scenario)
{
    CompareSides<Intro, IntroWorld>(ctx, what, expected, build, [&](Subject<Intro> &subject, IntroWorld &world) {
        Introduction intro(subject, world);
        scenario(intro, world);
        LogIntro(*subject.get());
        SortTextSetUps();
    });
}
void Untouched(IntroWorld &) {}

} // namespace

// ---- life cycle ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLotIntro_Lifetime, 0x5be26a) // and 0x5be349
{
    IntroStands stands;
    const std::function<void(Intro &, World &)> fill = [](Intro &intro, World &world) {
        Fill(world, intro.mTitleFont, "title font"), Fill(world, intro.mTextFont, "text font");
        Fill(world, intro.mFamily, "family"), Fill(world, intro.mLot, "lot"), Fill(world, intro.mTextAbove, "above");
        Fill(world, intro.mTitle, "title"), Fill(world, intro.mTextBelow, "below");
        Fill(world, intro.mFamilyPicture, "family picture"), Fill(world, intro.mPicture, "picture");
        Fill(world, intro.mAnimation, "animation"), Fill(world, intro.mDeferredStep, "step");
    };
    CheckLifetime<Intro>(ctx, "LotIntro", fill, [](const Intro &object) {
        auto &intro = const_cast<Intro &>(object);
        intro.mWindow = nullptr; // see the narrowings
        intro.mWidth = intro.mHeight = 0;
        LogIntro(intro);
        for (uint32_t id : intro.mMessageIds) Log("listens to " + X(id));
    });
}

DIFF_TEST(TSWinProcLotIntro_Create, 0x5be7e4) // and 0x5beb35, 0x5bead8
{
    IntroStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        IntroWorld world(ctx);
        gLog.clear();
        const auto create = route == Route::kOriginal ? ctx.Original<cITSWinProcTransitionScreen *(__cdecl *)()>(0x5be7e4)
                                                      : &Intro::Create;
        for (uint32_t references : {0u, 1u, 2u, 3u}) {
            difftest::AllocationCounter counter;
            auto *const intro = reinterpret_cast<uint8_t *>(create());
            auto &fields = *reinterpret_cast<Intro *>(intro);
            Log(N(static_cast<int32_t>(_msize(intro))) + " bytes, " + N(static_cast<int32_t>(fields.mRefCount)) + " references");
            fields.mWindow = nullptr; // see the narrowings
            fields.mWidth = fields.mHeight = 0;
            // Every face counts for the whole object and knows the others.
            for (uint32_t face : {0u, 4u, 8u}) {
                for (uint32_t iid : {1u, 0x2ca3dcdbu, 0x22e85d8eu, 0x452294aau, 0x4522949au, 0x999u, 0u}) {
                    void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                    const bool known = CallSlot<bool>(intro + face, 0, iid, &out);
                    Log("+" + N(static_cast<int32_t>(face)) + " " + X(iid) + " " +
                        (known ? "is at +" + N(static_cast<int32_t>(U(out) - U(intro))) : "unknown, " + X(U(out))) + ", " +
                        N(static_cast<int32_t>(fields.mRefCount)) + " references");
                }
                Log("one more: " + N(static_cast<int32_t>(CallSlot<uint32_t>(intro + face, 1))));
                Log("one less: " + N(static_cast<int32_t>(CallSlot<uint32_t>(intro + face, 2))));
            }
            // Slots 3 and 4 of the first face, and the one of the window procedure that hears of no message.
            CallSlot<void>(intro, 3, 0x1234u);
            CallSlot<void>(intro, 4, 0x4321u);
            Log("hears " + N(CallSlot<bool>(intro + 4, 4, nullptr, 7u, 1u, 2u, 3u)));
            LogIntro(fields);

            fields.mRefCount = references;
            const uint32_t face = references % 3 * 4;
            bool freed = false;
            for (int release = 0; release < 3 && !freed; ++release) {
                difftest::FreeRecorder frees;
                const uint32_t left = CallSlot<uint32_t>(intro + face, 2);
                frees.Stop();
                freed = frees.Freed(intro);
                Log("released, " + N(static_cast<int32_t>(left)) + (freed ? ", gone" : ""));
            }
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left");
            Expect(ctx, 1, freed, "freed");
        }
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "create", original, gLog);
    }
}

// ---- the window's messages -------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLotIntro_Messages, 0x5be74d) // and 0x5c00b3
{
    IntroStands stands;
    CompareIntros(ctx, "every message", "message 0x1b 1", Untouched, [](Introduction &intro, IntroWorld &) {
        intro->mTransition = static_cast<Transition>(2);
        for (const auto &[from, to] : {std::pair{0u, 0x60u}, std::pair{0xa2bf8ac0u, 0xa2bf8ae0u}})
            for (uint32_t id = from; id <= to; ++id) intro.Send(id, 0x187259f6u, 7);
        for (uint32_t id : {7u, 0x1bu, 0xa2bf8acdu, 0xa2bf8aceu, 0xa2bf8ad3u, 0xa2bf8ad5u, 0xa2bf8ad6u}) {
            WindowMessage message = Message(id);
            Log("without a window " + N(intro.subject.CallFace<bool>(4, 3, nullptr, &message)));
        }
    });
    // Painting: the background, and the step that waited for the animation.
    for (int way = 0; way < 8; ++way) {
        CompareIntros(ctx, "paint " + N(way), "context.FillRect", Untouched, [&](Introduction &intro, IntroWorld &world) {
            std::mt19937 rng(way);
            if (way & 1) intro.GiveParts(rng, 32);
            world.animationPlaying = (way & 2) != 0;
            if (way & 4) intro.Hear(Intro::kMsgSelectSomebody);
            for (uint32_t color : {0xff01233eu, 0x01ffffffu, 0u}) {
                intro->mBackgroundColor = color;
                world.screen.width += 5;
                intro.Send(cGZWinGen::kPaintedMessage);
            }
            world.animationPlaying = false;
            intro.Send(cGZWinGen::kPaintedMessage);
        });
    }
}

DIFF_TEST(TSWinProcLotIntro_AttachAndDetach, 0x5bef0d) // and 0x5bfc6e
{
    IntroStands stands;
    uint64_t families = 0, walks = 0, flights = 0, shuttles = 0, cars = 0, destroyed = 0, tutorials = 0, cut = 0;
    for (uint32_t transition = 0; transition < 9; ++transition) {
        for (uint32_t seed : fuzz::Seeds(transition == 0 || transition == 3 ? 400 : 120)) {
            const std::string what = "attach " + std::to_string(transition) + ", seed " + std::to_string(seed);
            const auto build = [&](IntroWorld &world) {
                std::mt19937 rng(seed);
                Arrange(world, rng);
            };
            CompareIntros(ctx, what, "game.SetDeferLoadStep(1)", build, [&](Introduction &intro, IntroWorld &world) {
                if (seed % 9 == 0) world.MakePlain(world.screen);
                intro->mWindow = nullptr;
                intro->mWidth = intro->mHeight = 0;
                intro.GoTo(transition);
                if (seed % 3 == 0) intro.Step(0x500);
                intro.Send(cGZWinGen::kDetachedMessage);
                families += Holds("family picture(");
                walks += Holds("LoadUIImage(0xacdc0023"), flights += Holds("LoadUIImage(0xc11f0001");
                shuttles += Holds("LoadUIImage(0xacdc0035"), cars += Holds("SetImage(preview of");
                destroyed += Holds("screen.DestroyWindow(animation"), tutorials += Holds("LoadUIImage(0x8da3adf4");
                cut += Holds("Elide(");
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a family's picture", families, 100);
    fuzz::RequireOccurred(ctx, "a walk", walks, 5);
    fuzz::RequireOccurred(ctx, "a flight", flights, 5);
    fuzz::RequireOccurred(ctx, "a shuttle", shuttles, 5);
    fuzz::RequireOccurred(ctx, "a car", cars, 20);
    fuzz::RequireOccurred(ctx, "an animation went with the screen", destroyed, 300);
    fuzz::RequireOccurred(ctx, "the tutorial or the chooser", tutorials, 50);
    fuzz::RequireOccurred(ctx, "a long title was cut", cut, 50);

    // Without one of the things a screen asks for.
    using Without = Variant<IntroWorld>;
    const std::vector<Without> variants = {
        {"globals", [](IntroWorld &world) { world.cells.Set(0x10cc288, nullptr); }},
        {"a neighbourhood", [](IntroWorld &world) { world.neighborhoodObj = nullptr; }},
        {"a lot", [](IntroWorld &world) { world.lotInfoObj = nullptr, world.journey.mActive = false; }},
        {"families", [](IntroWorld &world) { world.familiesObj = nullptr; }},
        {"a destination", [](IntroWorld &world) { world.destination = nullptr; }},
        {"texts", [](IntroWorld &world) { world.missingClasses = {kTextClass}; }},
        {"bitmaps", [](IntroWorld &world) { world.missingClasses = {kBitmapClass}; }},
        {"a player", [](IntroWorld &world) { world.missingClasses = {kPlayerClass}; }},
        {"pictures", [](IntroWorld &world) {
             for (uint32_t id = 0x8da3adf0; id <= 0x8da3adfa; ++id) world.missingImages.insert(id);
         }},
        {"an inventory", [](IntroWorld &world) { world.inventoryObj = nullptr; }},
    };
    for (const Without &variant : variants) {
        for (uint32_t transition : {0u, 1u, 3u, 5u, 6u, 7u}) {
            for (uint32_t seed = 0; seed < 8; ++seed) {
                const auto build = [&](IntroWorld &world) {
                    std::mt19937 rng(seed + 9000);
                    Arrange(world, rng);
                    variant.tweak(world);
                };
                CompareIntros(ctx, "to " + std::to_string(transition) + " without " + variant.name + " " + std::to_string(seed),
                              "message", build, [&](Introduction &intro, IntroWorld &) {
                                  intro.GoTo(transition);
                                  intro.Send(cGZWinGen::kDetachedMessage);
                              });
            }
        }
    }
}

DIFF_TEST(TSWinProcLotIntro_Layout, 0x5bfd86)
{
    IntroStands stands;
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareIntros(ctx, "layout, seed " + std::to_string(seed), "message 0xa2bf8ad3 0",
                      [&](IntroWorld &world) {
                          std::mt19937 rng(seed + 500);
                          Arrange(world, rng);
                      },
                      [&](Introduction &intro, IntroWorld &) {
                          std::mt19937 rng(seed);
                          intro.GiveParts(rng, rng() & 0x3f);
                          intro.Send(cGZWinGen::kLayoutMessage);
                      });
    }
}

// ---- the parts of a screen -------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLotIntro_ShowTexts, 0x5beb69)
{
    IntroStands stands;
    uint64_t cut = 0, whole = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        const auto build = [&](IntroWorld &world) {
            std::mt19937 rng(seed + 500);
            Arrange(world, rng);
        };
        CompareIntros(ctx, "texts, seed " + std::to_string(seed), "to 0", build, [&](Introduction &intro, IntroWorld &world) {
            std::mt19937 rng(seed);
            if (seed % 11) intro.GiveParts(rng, kTexts);
            if (seed % 7) intro->mTextFont = world.FontOf(1).As<cIGZFont>();
            intro->mWidth = Pick(rng, 640, 2000), intro->mHeight = Pick(rng, 480, 1200);
            const cRZString title(RandomText(rng)), above(RandomText(rng)), below(RandomText(rng));
            Member(ctx, intro.subject, 0x5beb69, &Intro::ShowTexts, title, above, below);
            Log("still " + std::string(title.ToChar()));
            ++(Holds("Elide(") ? cut : whole);
        });
    }
    fuzz::RequireOccurred(ctx, "a title was cut", cut, 60);
    fuzz::RequireOccurred(ctx, "a title was left whole", whole, 60);
}

DIFF_TEST(TSWinProcLotIntro_AddFamilyPicture, 0x5be460)
{
    IntroStands stands;
    const std::vector<Variant<IntroWorld>> variants = {
        {"as it is", Untouched},
        {"no members", [](IntroWorld &world) { world.resident->memberCount = 0; }},
        {"no picture", [](IntroWorld &world) { world.haveFamilyPicture = false; }},
        {"no bitmap", [](IntroWorld &world) { world.missingClasses = {kBitmapClass}; }},
        {"no services", [](IntroWorld &world) { world.haveServices = false, world.cells.Set(0x10cc2a0, nullptr); }},
    };
    for (const auto &variant : variants) {
        for (bool hasFamily : {false, true}) {
            const auto build = [&](IntroWorld &world) {
                world.resident = &world.Make<Household>(0x707u, "Newbie");
                variant.tweak(world);
            };
            CompareIntros(ctx, "family picture, " + variant.name, "to 0", build, [&](Introduction &intro, IntroWorld &world) {
                if (hasFamily) intro->mFamily = world.resident->As<cITSFamily>();
                for (int time = 0; time < 2; ++time) Member(ctx, intro.subject, 0x5be460, &Intro::AddFamilyPicture);
            });
        }
    }
}

DIFF_TEST(TSWinProcLotIntro_ShowPicture, 0x5bece8)
{
    IntroStands stands;
    for (uint32_t way = 0; way < 64; ++way) {
        const auto build = [&](IntroWorld &world) {
            world.animationThere = (way & 1) != 0;
            if (way & 2) world.missingClasses.insert(kPlayerClass);
            if (way & 4) world.missingClasses.insert(kBitmapClass);
            if (way & 8) world.missingImages.insert(0x4321);
        };
        CompareIntros(ctx, "picture " + std::to_string(way), "make", build, [&](Introduction &intro, IntroWorld &world) {
            std::mt19937 rng(way);
            intro.GiveParts(rng, way % 3 ? kTexts : 0);
            for (int time = 0; time < 2; ++time) { // the second takes the place of the first
                Image *const given = way & 16 ? &world.Make<Image>("given", 90, 80) : nullptr;
                Member(ctx, intro.subject, 0x5bece8, &Intro::ShowPicture, 0x1234u, way & 32 ? 0x4321u : 0u,
                       reinterpret_cast<cIGZLegacyImage *>(given));
            }
        });
    }
}

DIFF_TEST(TSWinProcLotIntro_GetVehiclePicture, 0x5be81c)
{
    IntroStands stands;
    uint64_t found = 0, none = 0, kept = 0;
    const auto check = [&](const std::string &what, const std::function<void(IntroWorld &)> &build, uint32_t iid) {
        CompareIntros(ctx, "vehicle, " + what, "vehicle ", build, [&](Introduction &intro, IntroWorld &) {
            void *picture = nullptr;
            const bool isThere = Member(ctx, intro.subject, 0x5be81c, &Intro::GetVehiclePicture, iid, &picture);
            Log("vehicle " + N(isThere) + " " + NameOf(U(picture)));
            if (picture) CallSlot<uint32_t>(picture, 2);
            ++(isThere ? found : none);
            kept += Holds("failed");
        });
    };
    for (uint32_t seed : fuzz::Seeds(1500)) {
        check("seed " + std::to_string(seed),
              [&](IntroWorld &world) {
                  std::mt19937 rng(seed);
                  AddVehicles(world, rng);
              },
              seed % 9 ? kIidBuffer : 0x999u);
    }
    fuzz::RequireOccurred(ctx, "a vehicle was found", found, 300);
    fuzz::RequireOccurred(ctx, "no vehicle was found", none, 300);
    fuzz::RequireOccurred(ctx, "a vehicle had no picture", kept, 50);

    const auto withCar = [](IntroWorld &world) {
        world.AddSelector(kOtherCar, 0x20);
        world.AddToken(kOtherCar, 0x900, 41);
    };
    const std::vector<Variant<IntroWorld>> variants = {
        {"services", [](IntroWorld &world) { world.haveServices = false, world.cells.Set(0x10cc2a0, nullptr); }},
        {"thumbnails", [](IntroWorld &world) { world.thumbnailsObj = nullptr; }},
        {"definitions", [](IntroWorld &world) { world.definitionsObj = nullptr; }},
        {"objects", [](IntroWorld &world) { world.objectsObj = nullptr; }},
        {"a neighbourhood", [](IntroWorld &world) { world.neighborhoodObj = nullptr; }},
        {"an inventory", [](IntroWorld &world) { world.inventoryObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        check("without " + variant.name, [&](IntroWorld &world) { withCar(world), variant.tweak(world); }, kIidBuffer);
    }
}

DIFF_TEST(TSWinProcLotIntro_GetNeighborhoodKind, 0x5beaaf)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)()>(0x5beaaf);
    IntroWorld world(ctx);
    for (uint32_t kind = 0; kind < 12; ++kind) {
        world.owner->kind = kind;
        Expect(ctx, original(), Intro::GetNeighborhoodKind(), "kind " + std::to_string(kind));
    }
    Expect(ctx, 11, original(), "the original's kind");
    world.current = nullptr;
    Expect(ctx, original(), Intro::GetNeighborhoodKind(), "no neighbourhood");
    world.controllerObj = nullptr;
    Expect(ctx, original(), Intro::GetNeighborhoodKind(), "no game state");
    world.cells.Set(0x10cc288, nullptr);
    Expect(ctx, original(), Intro::GetNeighborhoodKind(), "no globals");
}

// ---- the load steps --------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcLotIntro_LoadSteps, 0x5be5b5)
{
    IntroStands stands;
    uint64_t atOnce = 0, later = 0;
    // A whole journey: more steps than any screen has, with paints in between.
    for (uint32_t transition : {0u, 1u, 3u, 5u, 6u, 7u}) {
        for (uint32_t seed : fuzz::Seeds(12)) {
            const auto build = [&](IntroWorld &world) {
                std::mt19937 rng(seed + 40);
                Arrange(world, rng);
                world.animationThere = seed % 5 != 0;
                world.frameCount = seed % 4 ? 160 : Pick(rng, 1, 160);
            };
            CompareIntros(ctx, "steps to " + std::to_string(transition) + ", seed " + std::to_string(seed), "heard 0x6da2a629 1",
                          build, [&](Introduction &intro, IntroWorld &world) {
                              std::mt19937 rng(seed);
                              intro.GoTo(transition);
                              for (uint32_t step = 0; step < 50; ++step) {
                                  intro.Step(0x500 + step);
                                  ++(intro->mDeferredStep ? later : atOnce);
                                  world.animationPlaying = rng() % 3 == 0;
                                  if (rng() % 4) intro.Send(cGZWinGen::kPaintedMessage);
                              }
                              intro.Hear(Coin(rng) ? Intro::kMsgSelectSomebody : Intro::kMsgUnidentifiedReady);
                              world.animationPlaying = false;
                              intro.Send(cGZWinGen::kPaintedMessage);
                          });
        }
    }
    fuzz::RequireOccurred(ctx, "a step went ahead at once", atOnce, 500);
    fuzz::RequireOccurred(ctx, "a step waited for the animation", later, 500);

    CompareIntros(ctx, "other messages", "heard 0x9a 1", Untouched, [](Introduction &intro, IntroWorld &) {
        for (uint32_t type : {0u, 0x99u, 0x9au, 0x9bu, 0x6da2a628u, 0x6da2a62au, 0x4dd5c36bu, 0x4dd5c36du, 0xecac2836u,
                              0xecac2837u, 0xecac2838u, 0xcca3d89fu})
            intro.Hear(type);
    });
}

DIFF_TEST(TSWinProcLotIntro_ShowScript, 0x5be5b5)
{
    IntroStands stands;
    for (uint32_t way = 0; way < 32; ++way) {
        const auto build = [&](IntroWorld &world) {
            world.scriptsLoad = (way & 4) != 0;
            world.scriptsReport = (way & 8) != 0;
            if (way & 16) world.scripts[0xed90cafe] = &world.Make<Win>("script.win", 5u);
        };
        CompareIntros(ctx, "script " + std::to_string(way), "heard 0x4dd5c36c 1", build,
                      [&](Introduction &intro, IntroWorld &) {
                          std::mt19937 rng(way);
                          if (way & 1) intro.GiveParts(rng, 32);
                          intro.Hear(Intro::kMsgShowScript);
                          for (uint32_t data : {0u, 1u, 2u}) {
                              cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
                              message->SetType(Intro::kMsgShowScript);
                              if (way & 2) message->SetData1(data);
                              else message->SetData2(data);
                              intro.Hear(*message.Get());
                          }
                      });
    }
}
