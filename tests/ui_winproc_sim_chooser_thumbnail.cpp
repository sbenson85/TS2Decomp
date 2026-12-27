// Differential tests for a Sim in the live mode's column, cTSWinProcSimChooserThumbnail, with its class factory
// (0x62f9f9). The world it runs in: tests/ui_sim_chooser_fx.h; how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h. The picture (cTSWinProcThumbnail) is a stand-in made by that class's constructor. The
// bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x62f518: the GUID (+0x10) and why the Sim is away (+0x14), which the constructor leaves as the memory was
//    (0x62f55a makes the member after them); ours start at 0. SetSim writes both before anything reads them; the scene sets
//    them to 0.
//  - 0x630114: a pet in a window without the platinum picture, which 0x630140 hides unchecked; ours goes on. Checked on
//    ours alone.
//  - 0x6302c5: a vacation token without the object that has the texts, which 0x630e9a asks for its group unchecked; ours
//    leaves the token out. Checked on ours alone.
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcSimChooserThumbnail.size.cpp
#include "fuzz_helpers.h"
#include "ui_sim_chooser_fx.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSNeighborManager.h"
#include "ts/cTSMotives.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcSimChooserThumbnail.h"

#include <new>
#include <random>

namespace clothing_test {
namespace {

using Thumb = cTSWinProcSimChooserThumbnail;
using TA = cTSWinProcSimChooserThumbnailAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSimChooserThumbnail+0", Thumb::kOriginalVTable, &Thumb::OwnVTable},
    {"cTSWinProcSimChooserThumbnail+8", Thumb::kOriginalFaceVTable, &Thumb::OwnFaceVTable},
    {"cTSWinProcSimChooserThumbnail+c", Thumb::kOriginalMessageVTable, &Thumb::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kConstructor{0x62f518, 0, -1, &cTSWinProcSimChooserThumbnail_Constructor};
const Entry kDeleting{0x62f7d3, 0, 5, Code(&TA::DeletingDestructor)};
const Entry kQueryInterface{0x62fcb5, 0, 0, Code(&TA::QueryInterface)};
const Entry kDoWinProcMessage{0x62f987, 0, 3, Code(&TA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x631a41, 0, 6, Code(&TA::OnGenMessage5)};
const Entry kOnGenMessage6{0x631e01, 0, 7, Code(&TA::OnGenMessage6)};
const Entry kOnCommand{0x631d6e, 0, 13, Code(&TA::OnCommand)};
const Entry kOnTick{0x631e6f, 0, 24, Code(&TA::OnTick)};
const Entry kOnButtonClick{0x631c47, 0, 25, Code(&TA::OnButtonClick)};
const Entry kOnButtonRightClick{0x631cf4, 0, 26, Code(&TA::OnButtonRightClick)};
const Entry kSetSim{0x62fffc, 8, 3, Code(&TA::SetSim)};
const Entry kSetSelected{0x63009e, 8, 6, Code(&TA::SetSelected)};
const Entry kDoMessage{0x62f84e, 12, 3, Code(&TA::DoMessage)};
const Entry kUpdateAspiration{0x630114, 0, -1, Code(&TA::UpdateAspiration)};
const Entry kUpdateMood{0x63145b, 0, -1, Code(&TA::UpdateMood)};
const Entry kUpdateSelected{0x63163d, 0, -1, Code(&TA::UpdateSelected)};
const Entry kUpdateStatus{0x6302c5, 0, -1, Code(&TA::UpdateStatus)};

constexpr uint32_t kRightClick = 0x287259f0;
constexpr uint32_t kSimButton = 0x2000, kAwaySimButton = 0x3000, kFollowed = 0x4000, kPlatinum = 0x9000;
constexpr uint32_t kGuid = 0x51d1d5, kOtherGuid = 0x51d1d6;
constexpr uint32_t kVacationToken = 0x334f2151, kNicenessToken = 0xb4c9b749;

// ---- The picture ----------------------------------------------------------------------------------------------------

int gPicturesLeft;
bool gPictureAttaches;

// What the constructor makes of the picture's memory: only the face the thumbnail uses.
class StandPicture final : public cITSWinProcThumbnail {
public:
    static constexpr uint32_t kFaceOffset = 8;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        const uint32_t left = --mRefs;
        if (left == 0) {
            Log("the picture is destroyed");
            --gPicturesLeft;
            ::operator delete(reinterpret_cast<uint8_t *>(this) - kFaceOffset);
        }
        return left;
    }
    void *AsWinProc() override { return nullptr; }
    bool AttachToChild(cIGZWin *parent, uint32_t child) override
    {
        Log("picture.AttachToChild(" + Tag(parent) + "," + Hex(child) + ")");
        return gPictureAttaches;
    }
    void *GetWindow() override { return nullptr; }
    bool SetObject(cIGZUnknown *) override { return Log("picture.SetObject"), true; }
    bool SetObjectInfo(cITSObjectSelector *) override { return Log("picture.SetObjectInfo"), true; }
    bool SetImageKey(cIGZUnknown *person) override { return Log("picture.SetImageKey(" + Tag(person) + ")"), true; }
    bool UpdateThumbnail(const uint32_t *color) override
    {
        return Log("picture.UpdateThumbnail(" + Hex(*color) + ")"), true;
    }
    void SetUseSmallIcon(bool on) override { Log("picture.SetUseSmallIcon(" + N(on) + ")"); }
    void SetUsesCache(bool on) override { Log("picture.SetUsesCache(" + N(on) + ")"); }
    void SetCaption(const cIGZString *) override { Log("picture.SetCaption"); }

private:
    uint32_t mRefs = 0;
};
void *__fastcall StandConstructPicture(void *memory)
{
    ++gPicturesLeft;
    new (static_cast<uint8_t *>(memory) + StandPicture::kFaceOffset) StandPicture;
    return memory;
}

struct ThumbScene;
ThumbScene *gThumb = nullptr;
bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group);

struct ThumbStands : TextStands {
    shape::StandIn picture{0x75e6d8, const_cast<uint8_t *>(&cTSWinProcThumbnail_Constructor), &StandConstructPicture};
    shape::StandIn image{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
};

// ---- The scene ------------------------------------------------------------------------------------------------------

// A fake whose table is longer than the shared fakes'. `at` holds the slots past those; it is taken once the others are set.
struct LongTable {
    std::vector<void *> table;
    void Give(Thing &thing, int slot, void *body)
    {
        const InFake inFake;
        table.assign(thing.obj.table.begin(), thing.obj.table.end());
        table.resize(size_t(slot) + 1);
        table[size_t(slot)] = body;
        thing.obj.vt = table.data();
    }
};
uint32_t __fastcall StandCoolingDown(void *, void *);
uint32_t __fastcall StandAvailable(void *, void *);
float __fastcall StandMotive(void *, void *, uint32_t motive);

struct EffectToken {
    uint32_t guid;
    std::vector<int16_t> properties;
};

struct ThumbScene : Scene<Thumb> {
    ControlServices services{*this};
    WindowServices heard{*this, services};
    ButtonThing simButton{"simButton", kSimButton}, awayButton{"awayButton", kAwaySimButton};
    WindowThing followed{"followed", kFollowed}, platinum{"platinum", kPlatinum};
    // fakes: cITSWinProcThumbnail, cIGZBuffer, cITSMotives, cITSWantSimulator, cITSNeighborManager, cITSNeighbor,
    // GscObjectDefTable, cITSObjectSelector
    Thing picture{"picture"}, colors{"colors"}, motives{"motives"}, wants{"wants"}, neighbors{"neighbors"},
        neighbor{"neighbor"}, objectDefs{"objectDefs"}, benefits{"benefits"}, witch{"witch"}, otherPerson{"otherPerson"},
        otherObject{"otherObject"}, otherInfo{"otherInfo"};
    LongTable personTable, objectTable;
    std::map<uint32_t, uint32_t> data; // the person's
    std::map<const WindowThing *, bool> enabled;
    bool human = true, pet = false, youngAdult = false, forced = false, coolingDown = false, unselectable = false,
         available = true, hasWants = true, hasMotives = true, hasColors = true, locks = true, hasSimInventory = true,
         hasNeighborhood = true, hasNeighborManager = true, hasBridge = true;
    Thing *selected = &person;
    int32_t score = 10;
    float mood = 0;
    uint32_t rows = 100, followedObject = 0;
    std::map<uint32_t, int16_t> clock{{0, 7}, {1, 3}}; // the simulator's hour and day

    ThumbScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeleting)
    {
        const InFake inFake;
        gThumb = this;
        Expect(*this, side == 0 || (d->mGuid == 0 && d->mAway == 0), "our constructor clears the GUID and the reasons");
        d->mGuid = d->mAway = 0;
        names[Face(12)] = "self+c";
        for (Thing *t : {static_cast<Thing *>(&simButton), static_cast<Thing *>(&simButton.window),
                         static_cast<Thing *>(&awayButton), static_cast<Thing *>(&awayButton.window),
                         static_cast<Thing *>(&followed), static_cast<Thing *>(&platinum), &picture, &colors, &motives,
                         &wants, &neighbors, &neighbor, &objectDefs, &benefits, &witch, &otherPerson, &otherObject,
                         &otherInfo})
            Know(*t);
        services.Extend(*this, window);
        services.Extend(*this, oldParent);
        window.parent = &oldParent;
        window.parts[{kSimButton, cIGZWinBtn::kIID}] = &simButton;
        window.parts[{kAwaySimButton, cIGZWinBtn::kIID}] = &awayButton;
        window.parts[{kFollowed, ::cIGZWin::kIid}] = &followed;
        window.parts[{kPlatinum, ::cIGZWin::kIid}] = &platinum;
        platinum.Spy(&Win::SetDelays, "SetDelays");
        for (WindowThing *w : {&simButton.window, &awayButton.window}) {
            enabled[w] = true;
            w->Do(SlotOf(&Win::IsFlagSet), 1, [this, w](const uint32_t *a) {
                if (a[0] != 2) Log(w->obj.label + ".IsFlagSet(" + Hex(a[0]) + ")");
                return Answered<bool>(enabled[w]);
            });
        }
        SetPictures();
        SetPerson();
        SetGlobals();
        SetInventory();
        gPicturesLeft = 0;
        gPictureAttaches = true;
    }
    ~ThumbScene() override { gThumb = nullptr; }

    void SetPictures()
    {
        using Picture = cITSWinProcThumbnail;
        picture.Spy(&Picture::SetImageKey, "SetImageKey");
        picture.Do(SlotOf(&Picture::UpdateThumbnail), 1, [](const uint32_t *a) {
            Log("picture.UpdateThumbnail(" + Hex(*reinterpret_cast<const uint32_t *>(a[0])) + ")");
            return Answered<bool>(1);
        });
        colors.Get(&cIGZBuffer::GetHeight, [this] { return rows; });
        colors.Spy(&cIGZBuffer::Lock, "Lock", [this](const uint32_t *) { return locks; });
        colors.Spy(&cIGZBuffer::Unlock, "Unlock");
        colors.Spy(&cIGZBuffer::GetPixel, "GetPixel", [](const uint32_t *a) { return 0xff000000u | a[1]; });
    }
    void SetPerson()
    {
        using P = cITSPerson;
        person.faces[P::kIid] = &person;
        person.Get(&P::IsHuman, [this] { return human; });
        person.Get(&P::IsPet, [this] { return pet; });
        person.Get(&P::IsYoungAdult, [this] { return youngAdult; });
        person.Get(&P::IsAutonomyForced, [this] { return forced; });
        person.Get(&P::GetUnidentified492Bit1, [this] { return 0x7e57ab00u | (unselectable ? 1u : 0u); });
        person.Get(&P::GetMotives, [this] { return hasMotives ? U(motives.get()) : 0u; });
        motives.obj.table[size_t(SlotOf(&cITSMotives::GetMotive))] = reinterpret_cast<void *>(&StandMotive);
        person.Get(&P::GetPersonData, [this](const uint32_t *a) {
            if (a[1] != 1) Log("person.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            const auto it = data.find(a[0]);
            return 0x7e570000u | (it == data.end() ? 0u : it->second & 0xffff); // a half word
        });
        person.Do(SlotOf(&P::SetPersonData), 3, [this](const uint32_t *a) {
            Log("person.SetPersonData(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + "," + Hex(a[2]) + ")");
            data[a[0]] = a[1] & 0xffff;
            return 0u;
        });
        personTable.Give(person, SlotOf(&P::IsTargetCoolingDown), reinterpret_cast<void *>(&StandCoolingDown));
        objectTable.Give(simObject, SlotOf(&cITSObject::IsAvailable), reinterpret_cast<void *>(&StandAvailable));

        otherPerson.faces[P::kIid] = &otherPerson;
        otherPerson.Get(&P::GetSimObject, [this] { return U(otherObject.get()); });
        otherObject.Get(&cITSObject::GetObjectInfo, [this] { return U(otherInfo.get()); });
        otherInfo.Get(&cITSObjectSelector::GetGUID, [] { return kOtherGuid; });
    }
    void SetGlobals()
    {
        globals.Get(&cITSGlobals::GetWantFearService, [this] { return hasWants ? U(wants.get()) : 0u; });
        wants.Spy(&cITSWantSimulator::ScoreAttributeA2, "ScoreAttributeA2", [this](const uint32_t *) { return uint32_t(score); });
        globals.Get(&cITSGlobals::GetNeighborManager, [this] { return U(neighbors.get()); });
        neighbors.Spy(&ifaces::cITSNeighborManager::GetNeighbor, "GetNeighbor",
                      [this](const uint32_t *) { return U(neighbor.get()); });
        neighbor.Do(SlotOf(&cITSNeighbor::BuildDisplayName), 1, [](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("Bella"); // short: no allocation
            return Answered<bool>(1);
        });
        globals.Get(&cITSGlobals::GetObjectDefTable, [this] { return U(objectDefs.get()); });
        objectDefs.Spy(&ifaces::GscObjectDefTable::FindRecord, "FindRecord", [this](const uint32_t *a) {
            return a[0] == 0x534cb40b ? U(benefits.get()) : a[0] == 0xb4b33ab5 ? U(witch.get()) : 0u;
        });
        benefits.Get(&cITSObjectSelector::GetGroup, [] { return 0x7f000abcu; });
        witch.Get(&cITSObjectSelector::GetGroup, [] { return 0x7f000defu; });
        globals.Get(&cITSGlobals::GetUIBridge, [this] { return hasBridge ? U(bridge.get()) : 0u; });
        bridge.Get(&cITSUIBridge::GetSelectedPerson, [this] { return selected ? U(selected->get()) : 0u; });
        bridge.Spy(&cITSUIBridge::SelectPerson, "SelectPerson", 0u); // the answer isn't used
        toolbar.Get(&cITSMainToolbar::GetFollowedObject, [this] { return followedObject; });
        toolbar.Spy(&cITSMainToolbar::FollowPerson, "FollowPerson");
        toolbar.Spy(&cITSMainToolbar::SetFollowedPerson, "SetFollowedPerson");
    }
    void SetInventory()
    {
        globals.Get(&cITSGlobals::GetNeighborhood, [this] { return hasNeighborhood ? U(neighborhood.get()) : 0u; });
        neighborhood.Spy(&cITSNeighborhood::GetSimInventory, "GetSimInventory",
                         [this](const uint32_t *) { return hasSimInventory ? U(inventory.get()) : 0u; });
        constexpr int kFindToken = 25; // seven words: the hidden pointer and the six arguments
        inventory.On(kFindToken, 0, [this](void *, const uint32_t *a) {
            const InFake inFake;
            Log("inventory.FindToken(" + Hex(a[1]) + "," + Hex(a[2] & 0xffff) + "," + Hex(a[3] & 0xffff) + "," +
                Hex(a[4] & 0xffff) + "," + Hex(a[5] & 0xff) + "," + Hex(a[6] & 0xffff) + ")");
            void **found = tokens.data();
            while (found != tokens.data() + tokens.size() && static_cast<TokenThing *>(ThingAt(*found))->guid != a[1]) ++found;
            Out(a[0], found);
            return a[0];
        });
        inventory.obj.table[kFindToken] = reinterpret_cast<void *>(&Wide<kFindToken, std::make_index_sequence<7>>::Call);
        simulator.Get(&cITSSimulator::GetGlobal, [this](const uint32_t *a) {
            if (clock.count(a[0]) == 0) Log("simulator.GetGlobal(" + Hex(a[0]) + ")");
            return uint32_t(uint16_t(clock[a[0]]));
        });
    }
    Thing *ThingAt(const void *p)
    {
        for (Thing *thing : all)
            if (thing->get() == p) return thing;
        return nullptr;
    }
    void GiveTokens(const std::vector<EffectToken> &effects)
    {
        const InFake inFake;
        for (const EffectToken &effect : effects) {
            TokenThing &token = NewToken("token" + N(tokens.size()), effect.guid, effect.properties);
            token.Do(SlotOf(&cITSInventoryToken::PropertiesBegin), 1, [&token](const uint32_t *a) {
                Out(a[0], token.properties.data());
                return a[0];
            });
            token.Do(SlotOf(&cITSInventoryToken::PropertiesEnd), 1, [&token](const uint32_t *a) {
                Out(a[0], token.properties.data() + token.properties.size());
                return a[0];
            });
            tokens.push_back(token.get());
        }
    }
    // As after OnGenMessage5, with fakes in every place.
    void Come()
    {
        d->mWindow = window.As<Win>();
        d->mThumbnail = picture.As<cITSWinProcThumbnail>();
        d->mMoodColors = colors.As<cIGZBuffer>();
        d->mButton = simButton.As<cIGZWinBtn>();
        d->mAwayButton = awayButton.As<cIGZWinBtn>();
        d->mFollowedMark = followed.As<Win>();
        d->mPlatinumPicture = platinum.As<Win>();
        d->mVacationBenefits = benefits.As<cITSObjectSelector>();
        d->mWitchController = witch.As<cITSObjectSelector>();
    }
    // As after SetSim.
    void Seat(bool asPet = false)
    {
        const InFake inFake;
        human = !asPet;
        pet = asPet;
        d->mPerson = person.As<cITSPerson>();
        d->mGuid = kGuid;
        d->mIsPet = asPet;
        d->mName.FromChar("Bella");
    }
    std::string Fields() override
    {
        std::string ids;
        for (const uint32_t id : d->mWindowMessages.mIds) ids += Hex(id) + " ";
        ids += "/ ";
        for (const uint32_t id : d->mMessageIds) ids += Hex(id) + " ";
        return "guid " + Hex(d->mGuid) + " away " + Hex(d->mAway) + " name " + d->mName.ToChar() + " flags " + N(d->mSelected) +
               N(d->mPlatinum) + N(d->mIsPet) + " ids " + ids + "picture " + (d->mThumbnail ? "yes" : "no") + " person " +
               RefText(d->mPerson) + " window " + RefText(d->mWindow) + " colors " + RefText(d->mMoodColors) + " buttons " +
               RefText(d->mButton) + " " + RefText(d->mAwayButton) + " marks " + RefText(d->mFollowedMark) + " " +
               RefText(d->mPlatinumPicture) + " texts " + RefText(d->mVacationBenefits) + " " + RefText(d->mWitchController) +
               " " + RefText(d->mUnidentified7C);
    }
};

uint32_t __fastcall StandCoolingDown(void *, void *) { return Answered<bool>(gThumb->coolingDown); }
uint32_t __fastcall StandAvailable(void *, void *) { return Answered<bool>(gThumb->available); }
float __fastcall StandMotive(void *, void *, uint32_t motive)
{
    if (motive != 3) Log("motives.GetMotive(" + Hex(motive) + ")");
    return gThumb->mood;
}
bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    const InFake inFake;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    if (gThumb->hasColors) gThumb->colors.HandOut(U(out));
    return gThumb->hasColors;
}

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(ThumbScene &)> &body)
{
    Both<ThumbScene>(ctx, what, body);
    if (gPicturesLeft != 0) ctx.Fail("%s: %d pictures left", what.c_str(), gPicturesLeft);
}

// ---- The tests ------------------------------------------------------------------------------------------------------

// With the destructor 0x62f692 and the deleting one 0x62f7d3.
DIFF_TEST(SimChooserThumbnail_Lifetime, 0x62f518)
{
    ThumbStands stands;
    Run(ctx, "constructed", [](ThumbScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumb::kOriginalVTable}, {8, Thumb::kOriginalFaceVTable}, {12, Thumb::kOriginalMessageVTable}});
    });
    DestroyedByEither<ThumbScene, Thumb>(ctx, 0x62f692, &cTSWinProcSimChooserThumbnail_Destructor, kDeleting,
                                         [](ThumbScene &s) {
                                             s.Come();
                                             s.Seat();
                                             s.d->mUnidentified7C = s.controls.As<cIGZUnknown>();
                                         });
}

DIFF_TEST(SimChooserThumbnail_Create, 0x62f9f9)
{
    ThumbStands stands;
    CheckFactory(ctx, 0x62f9f9, &Thumb::Create, 8,
                 {{0, Thumb::kOriginalVTable}, {8, Thumb::kOriginalFaceVTable}, {12, Thumb::kOriginalMessageVTable}});
}

DIFF_TEST(SimChooserThumbnail_QueryInterface, 0x62fcb5)
{
    ThumbStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcSimChooserThumbnail::kIid, 0x452294aau, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [iid](ThumbScene &s) { AskInterface(s, kQueryInterface, iid, {8, 12}); });
}

// The window comes and goes, with GetSim (0x1e0950) and GetWindow (0x16e970) in between.
DIFF_TEST(SimChooserThumbnail_Window, 0x631a41)
{
    ThumbStands stands;
    enum { kWhole, kNoWindow, kNoColors, kNoButtons, kNoMarks, kNotAttached, kWithSim, kWithSimAndNoButton, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ThumbScene &s) {
            if (variant == kNoColors) s.hasColors = false;
            if (variant == kNoButtons || variant == kWithSimAndNoButton) {
                s.window.parts.erase({kSimButton, cIGZWinBtn::kIID});
                s.window.parts.erase({kAwaySimButton, cIGZWinBtn::kIID});
            }
            if (variant == kNoMarks) {
                s.window.parts.erase({kFollowed, ::cIGZWin::kIid});
                s.window.parts.erase({kPlatinum, ::cIGZWin::kIid});
            }
            gPictureAttaches = variant != kNotAttached;
            if (variant >= kWithSim) s.d->mPerson = s.person.As<cITSPerson>();
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, variant == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            Log(Tag(cc_test::CallSlot<void *>(s.Face(8), 4)) + " in " + Tag(cc_test::CallSlot<void *>(s.Face(8), 5)));
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(SimChooserThumbnail_DoWinProcMessage, 0x62f987)
{
    ThumbStands stands;
    enum { kSeen, kHidden, kParentHidden, kVariants };
    for (const uint32_t id : {Thumb::kUpdateMoodMessage, uint32_t(WindowMessage::kCommand), uint32_t(WindowMessage::kTick), 0x7777u}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            Run(ctx, "message " + Hex(id) + " variant " + N(variant), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                if (variant == kHidden) s.services.visible[&s.window] = false;
                if (variant == kParentHidden) s.services.visible[&s.oldParent] = false;
                WindowMessage message = Message(id, kCommandButton, kSimButton);
                s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
            });
        }
    }
}

// The commands (0x631d6e) and what each button does, by itself too.
DIFF_TEST(SimChooserThumbnail_OnButtonClick, 0x631c47)
{
    ThumbStands stands;
    enum { kWhole, kNoPerson, kNoGlobals, kNoBridge, kNoToolbar, kNoButtons, kVariants };
    for (const uint32_t button : {kSimButton, kAwaySimButton, 0x2001u, 0u}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            for (const bool selected : {false, true}) {
                const auto set = [=](ThumbScene &s) {
                    s.Come();
                    s.Seat();
                    s.d->mSelected = selected;
                    if (variant == kNoPerson) s.d->mPerson = nullptr;
                    if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
                    if (variant == kNoBridge) s.hasBridge = false;
                    if (variant == kNoToolbar) s.cells.Set(kCellToolbar, nullptr);
                    if (variant == kNoButtons) s.d->mButton = nullptr, s.d->mAwayButton = nullptr;
                };
                const std::string what = "button " + Hex(button) + " variant " + N(variant) + " selected " + N(selected);
                Run(ctx, what, [=](ThumbScene &s) {
                    set(s);
                    WindowMessage message = Message(3, kCommandButton, button);
                    s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
                });
                for (const uint32_t command : {kCommandButton, kRightClick, 0u}) {
                    Run(ctx, what + " command " + Hex(command), [=](ThumbScene &s) {
                        set(s);
                        WindowMessage message = Message(3, command, button);
                        s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
                    });
                }
            }
        }
    }
}

DIFF_TEST(SimChooserThumbnail_OnButtonRightClick, 0x631cf4)
{
    ThumbStands stands;
    enum { kWhole, kNoPerson, kNoToolbar, kFollowing, kUnavailable, kFollowingUnavailable, kVariants };
    for (const uint32_t button : {kSimButton, kAwaySimButton, 0x3001u}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            Run(ctx, "button " + Hex(button) + " variant " + N(variant), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                if (variant == kNoPerson) s.d->mPerson = nullptr;
                if (variant == kNoToolbar) s.cells.Set(kCellToolbar, nullptr);
                if (variant == kFollowing || variant == kFollowingUnavailable) s.followedObject = kGuid;
                s.available = variant != kUnavailable && variant != kFollowingUnavailable;
                WindowMessage message = Message(3, kRightClick, button);
                s.CallBool("OnButtonRightClick", kOnButtonRightClick, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(SimChooserThumbnail_OnTick, 0x631e6f)
{
    ThumbStands stands;
    enum { kWhole, kNoPerson, kNoInfo, kNoButton, kNoAwayButton, kNoToolbar, kNoMark, kFollowing, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (int state = 0; state < 8; ++state) {
            Run(ctx, "variant " + N(variant) + " state " + N(state), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                s.data[0x34] = 1; // the status is brought up to date too
                s.unselectable = (state & 1) != 0;
                s.enabled[&s.simButton.window] = (state & 2) != 0;
                s.enabled[&s.awayButton.window] = (state & 4) != 0;
                if (variant == kNoPerson) s.d->mPerson = nullptr;
                if (variant == kNoInfo) s.hasInfo = false;
                if (variant == kNoButton) s.d->mButton = nullptr;
                if (variant == kNoAwayButton) s.d->mAwayButton = nullptr;
                if (variant == kNoToolbar) s.cells.Set(kCellToolbar, nullptr);
                if (variant == kNoMark) s.d->mFollowedMark = nullptr;
                if (variant == kFollowing) s.followedObject = kGuid;
                s.CallBool("OnTick", kOnTick, s.window.get());
            });
        }
    }
}

DIFF_TEST(SimChooserThumbnail_SetSim, 0x62fffc)
{
    ThumbStands stands;
    enum { kWhole, kNobody, kPet, kNoWindow, kOtherSelected, kNegativeRow, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ThumbScene &s) {
            if (variant != kNoWindow) s.Come();
            s.human = variant != kPet;
            s.pet = variant == kPet;
            s.score = 80;
            s.data[0x34] = 0x100;
            if (variant == kOtherSelected) s.selected = &s.otherPerson;
            if (variant == kNegativeRow) s.simRow = 0x8123;
            s.CallVoid("SetSim", kSetSim, variant == kNobody ? nullptr : s.person.get());
            s.Dump("set");
            s.CallVoid("SetSim", kSetSim, static_cast<void *>(nullptr));
        });
    }
}

DIFF_TEST(SimChooserThumbnail_SetSelected, 0x63009e)
{
    ThumbStands stands;
    for (const bool selected : {false, true}) {
        for (int parts = 0; parts < 8; ++parts) {
            Run(ctx, "selected " + N(selected) + " parts " + N(parts), [=](ThumbScene &s) {
                s.Come();
                s.d->mSelected = !selected;
                if ((parts & 1) == 0) s.d->mWindow = nullptr;
                if ((parts & 2) == 0) s.d->mButton = nullptr;
                if ((parts & 4) == 0) s.d->mAwayButton = nullptr;
                s.CallVoid("SetSelected", kSetSelected, selected);
            });
        }
    }
}

DIFF_TEST(SimChooserThumbnail_UpdateSelected, 0x63163d)
{
    ThumbStands stands;
    enum { kSame, kOther, kNobodySelected, kNoPerson, kNoGlobals, kNoBridge, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const bool before : {false, true}) {
            Run(ctx, "variant " + N(variant) + " before " + N(before), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                s.d->mSelected = before;
                if (variant == kOther) s.selected = &s.otherPerson;
                if (variant == kNobodySelected) s.selected = nullptr;
                if (variant == kNoPerson) s.d->mPerson = nullptr;
                if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
                if (variant == kNoBridge) s.hasBridge = false;
                s.CallVoid("UpdateSelected", kUpdateSelected);
            });
        }
    }
}

DIFF_TEST(SimChooserThumbnail_DoMessage, 0x62f84e)
{
    ThumbStands stands;
    enum {
        kWhole, kNone, kNotStandard, kOtherType, kHidden, kParentHidden, kNoObject, kNotPerson, kOtherPerson, kNoInfo, kVariants
    };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ThumbScene &s) {
            s.Come();
            s.Seat();
            s.score = 80;
            if (variant == kHidden) s.services.visible[&s.window] = false;
            if (variant == kParentHidden) s.services.visible[&s.oldParent] = false;
            if (variant == kNoInfo) s.hasInfo = false;
            // fakes: cIGZMessage2Standard
            Thing &message = s.New<Thing>("message");
            if (variant != kNotStandard) message.faces[cIGZMessage2Standard::kIid] = &message;
            message.Get(&cIGZMessage2Standard::GetType,
                        [=] { return variant == kOtherType ? 0x2d2fa4e8u : Thumb::kMsgAspirationChanged; });
            message.Get(&cIGZMessage2Standard::HasIGZUnknown, [=] { return variant != kNoObject; });
            Thing *const about = variant == kNotPerson ? &s.controls : variant == kOtherPerson ? &s.otherPerson : &s.person;
            message.Get(&cIGZMessage2Standard::GetIGZUnknown, [about] { return U(about->get()); });
            s.CallBool("DoMessage", kDoMessage, variant == kNone ? nullptr : message.get());
            Expect(s, Logged("ScoreAttributeA2") == (variant == kWhole), "the score is asked for");
        });
    }
}

DIFF_TEST(SimChooserThumbnail_UpdateAspiration, 0x630114)
{
    ThumbStands stands;
    enum { kWhole, kNoPerson, kNoGlobals, kNoWants, kNoPicture, kNeither, kPet, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const int32_t score : {-1, 0, 74, 75, 76, 100}) {
            for (int state = 0; state < 4; ++state) {
                Run(ctx, "variant " + N(variant) + " score " + N(score) + " state " + N(state), [=](ThumbScene &s) {
                    s.Come();
                    s.Seat(variant == kPet);
                    if (variant == kNoPerson) s.d->mPerson = nullptr;
                    if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
                    if (variant == kNoWants) s.hasWants = false;
                    if (variant == kNoPicture) s.d->mPlatinumPicture = nullptr;
                    if (variant == kNeither) s.human = false;
                    s.score = score;
                    s.d->mPlatinum = (state & 1) != 0;
                    s.CallVoid("UpdateAspiration", kUpdateAspiration, (state & 2) != 0);
                });
            }
        }
    }
    // Ours alone: a pet without the picture (see the narrowings).
    gLog.clear();
    {
        ThumbScene s(ctx, 1, true);
        s.Come();
        s.Seat(true);
        s.d->mPlatinumPicture = nullptr;
        s.CallVoid("UpdateAspiration", kUpdateAspiration, true);
        Expect(s, Logged("UpdateThumbnail"), "the mood is shown");
        s.Finish();
    }
    gLog.clear();
}

DIFF_TEST(SimChooserThumbnail_UpdateMood, 0x63145b)
{
    ThumbStands stands;
    enum { kWhole, kPlatinumNow, kNoPerson, kNoWindow, kNoColors, kNoPicture, kNoMotives, kNoLock, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ThumbScene &s) {
            s.Come();
            s.Seat();
            if (variant == kPlatinumNow) s.d->mPlatinum = true;
            if (variant == kNoPerson) s.d->mPerson = nullptr;
            if (variant == kNoWindow) s.d->mWindow = nullptr;
            if (variant == kNoColors) s.d->mMoodColors = nullptr;
            if (variant == kNoPicture) s.d->mThumbnail = nullptr;
            if (variant == kNoMotives) s.hasMotives = false;
            if (variant == kNoLock) s.locks = false;
            s.CallVoid("UpdateMood", kUpdateMood);
            Expect(s, Logged("UpdateThumbnail") == (variant == kWhole || variant == kNoLock), "a colour is set");
        });
    }
    for (const uint32_t rows : {1u, 2u, 37u, 64u, 100u, 199u, 200u, 256u, 1000u}) {
        for (const float mood : {-32000.0f, -101.0f, -100.0f, -99.9f, -99.0f, -98.0f, -50.5f, -1.0f, -0.9f, 0.0f, 0.9f, 1.0f, 33.3f,
                                 99.0f, 99.99f, 100.0f, 101.0f, 32000.0f}) {
            Run(ctx, "rows " + N(rows) + " mood " + std::to_string(mood), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                s.rows = rows;
                s.mood = mood;
                s.CallVoid("UpdateMood", kUpdateMood);
            });
        }
    }
}

// ---- Why the Sim is away --------------------------------------------------------------------------------------------

void UpdateStatus(ThumbScene &s, bool force) { s.CallVoid("UpdateStatus", kUpdateStatus, force); }

// Each reason and each pair of them, for a human, a young adult, one who acts on their own, and a pet.
DIFF_TEST(SimChooserThumbnail_Reasons, 0x6302c5)
{
    ThumbStands stands;
    for (const char who : {'h', 'y', 'f', 'p'}) {
        for (int first = 0; first <= 10; ++first) {
            for (int second = first; second <= 10; ++second) {
                const uint32_t away = (1u << first | 1u << second) & 0x3ff; // the tenth: at home
                Run(ctx, std::string("who ") + who + " away " + Hex(away), [=](ThumbScene &s) {
                    s.Come();
                    s.Seat(who == 'p');
                    s.youngAdult = who == 'y';
                    s.forced = who == 'f';
                    s.data[0x34] = away;
                    UpdateStatus(s, true);
                });
            }
        }
    }
}

DIFF_TEST(SimChooserThumbnail_StatusChanges, 0x6302c5)
{
    ThumbStands stands;
    for (const bool pet : {false, true}) {
        for (const bool force : {false, true}) {
            for (int state = 0; state < 32; ++state) {
                Run(ctx, "pet " + N(pet) + " force " + N(force) + " state " + N(state), [=](ThumbScene &s) {
                    s.Come();
                    s.Seat(pet);
                    s.data[0x34] = (state & 1) != 0 ? 0x8001 : 0; // a half word with its sign
                    s.data[0x9f] = (state & 2) != 0 ? 0xffff : 0xfffb;
                    s.d->mAway = (state & 4) != 0 ? 0xffff8001u : 0;
                    s.coolingDown = (state & 8) != 0;
                    s.data[0x54] = (state & 16) != 0 ? 0x80 : 0xff7f;
                    UpdateStatus(s, force);
                });
            }
        }
    }
    enum { kNoPerson, kNoWindow, kNoButton, kNoAwayButton, kNoButtons, kNoGlobals, kNoNeighborhood, kNoInventory, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const uint32_t away : {0u, 1u}) {
            Run(ctx, "variant " + N(variant) + " away " + N(away), [=](ThumbScene &s) {
                s.Come();
                s.Seat();
                s.GiveTokens({{kVacationToken, {1, 130}}});
                s.data[0x34] = away;
                s.data[0x1f] = 0x8012; // the inventory's Sim
                if (variant == kNoPerson) s.d->mPerson = nullptr;
                if (variant == kNoWindow) s.d->mWindow = nullptr;
                if (variant == kNoButton || variant == kNoButtons) s.d->mButton = nullptr;
                if (variant == kNoAwayButton || variant == kNoButtons) s.d->mAwayButton = nullptr;
                if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
                if (variant == kNoNeighborhood) s.hasNeighborhood = false;
                if (variant == kNoInventory) s.hasSimInventory = false;
                UpdateStatus(s, true);
            });
        }
    }
}

// The effects that last some hours: each alone at the edges of its numbers, then several together.
DIFF_TEST(SimChooserThumbnail_Effects, 0x6302c5)
{
    ThumbStands stands;
    const auto check = [&ctx](const std::string &what, const std::vector<EffectToken> &effects, bool away = false) {
        Run(ctx, what, [&](ThumbScene &s) {
            s.Come();
            s.Seat();
            s.data[0x34] = away;
            s.GiveTokens(effects);
            UpdateStatus(s, true);
        });
    };
    for (const int benefit : {-1, 0, 1, 7, 8, 9})
        for (const int minutes : {-61, -1, 0, 59, 60, 61, 119, 120, 1441})
            check("benefit " + N(benefit) + " minutes " + N(minutes), {{kVacationToken, {int16_t(benefit), int16_t(minutes)}}});
    for (const std::vector<int16_t> &few : {std::vector<int16_t>{}, {2}, {2, 200, 9}}) {
        check("properties " + N(few.size()), {{kVacationToken, few}}, true);
        check("then another " + N(few.size()), {{kVacationToken, few}, {kVacationToken, {3, 60}}, {0x1234, {4, 60}}});
        check("niceness properties " + N(few.size()), {{kNicenessToken, few}, {kNicenessToken, {1, 3, 9}}});
    }
    for (const int amount : {-5, 0, 1})
        for (const int day : {2, 3, 4, -3})
            for (const int hour : {0, 6, 7, 8, 9, 23, -7})
                check("niceness " + N(amount) + " day " + N(day) + " hour " + N(hour),
                      {{kNicenessToken, {int16_t(amount), int16_t(day), int16_t(hour)}}});

    // Without the object that has the texts of the potion's (0x63102b looks), and ours alone without the benefits' (see the
    // narrowings).
    Run(ctx, "no controller", [](ThumbScene &s) {
        s.Come();
        s.Seat();
        s.d->mWitchController = nullptr;
        s.GiveTokens({{kNicenessToken, {1, 3, 9}}});
        UpdateStatus(s, true);
    });
    gLog.clear();
    {
        ThumbScene s(ctx, 1, true);
        s.Come();
        s.Seat();
        s.d->mVacationBenefits = nullptr;
        s.GiveTokens({{kVacationToken, {1, 130}}});
        UpdateStatus(s, true);
        Expect(s, Logged("simButton.SetTooltip(\"Bella\")"), "the name alone");
        s.Finish();
    }
    gLog.clear();

    int several = 0, both = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 rng(seed);
        const auto pick = [&rng](int from, int to) { return from + int(rng() % uint32_t(to - from + 1)); };
        std::vector<EffectToken> effects;
        int vacations = 0, potions = 0;
        for (int count = pick(0, 6); count > 0; --count) {
            const int kind = pick(0, 9);
            const uint32_t guid = kind < 5 ? kVacationToken : kind < 8 ? kNicenessToken : 0x1234u;
            std::vector<int16_t> properties;
            const int size = pick(0, 9) == 0 ? pick(0, 1) : 3;
            for (int i = 0; i < size; ++i) properties.push_back(int16_t(pick(0, 7)));
            if (guid == kVacationToken && size > 1) properties[1] = int16_t(pick(0, 300));
            if (guid == kVacationToken && size > 1 && pick(0, 9) == 0) properties[0] = 8;
            vacations += guid == kVacationToken;
            potions += guid == kNicenessToken;
            effects.push_back({guid, properties});
        }
        several += vacations > 1;
        both += vacations > 0 && potions > 0;
        const auto away = static_cast<uint32_t>(rng() % 0x400);
        const auto hour = static_cast<int16_t>(pick(0, 23)), day = static_cast<int16_t>(pick(0, 7));
        Run(ctx, "seed " + N(seed), [&](ThumbScene &s) {
            s.Come();
            s.Seat(seed % 3 == 0);
            s.youngAdult = seed % 2 == 0;
            s.clock = {{0, hour}, {1, day}};
            s.data[0x34] = seed % 4 == 0 ? away : 0;
            s.GiveTokens(effects);
            UpdateStatus(s, true);
        });
    }
    fuzz::RequireOccurred(ctx, "several benefits", uint64_t(several), 10);
    fuzz::RequireOccurred(ctx, "a benefit and a potion", uint64_t(both), 10);
}

} // namespace
} // namespace clothing_test
