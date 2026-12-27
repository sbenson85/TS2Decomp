// Differential tests for the rewards panel's two catalogs (docs/subsystems/ui-game.md, "The rewards catalogs"):
//   - cTSWinProcCareerRewardsCatalog        (0x184 bytes, vtable 0xde6e28, +8 0xde6ee4, +0xc 0xde6ef8, +0x160 0xde6f0c)
//   - cTSWinProcAspirationRewardsCatalog    (0x184 bytes, 0xde6c64, +8 0xde6d20, +0xc 0xde6d34, +0x160 0xde6d48)
//   - cTSWinProcCareerRewardThumbnail       (0x2c bytes, 0xde6f5c, +8 0xde6fc4)
//   - cTSWinProcAspirationRewardThumbnail   (0x28 bytes, 0xde6d98, +8 0xde6e00)
//   - the helpers that sort the rewards (src/ui/RewardProducts.h)
// tests/ui_winproc_want_info_popup.cpp has the callout of the wants and fears panel.
//
// The world is the inventory panel's (tests/ui_inventory_fx.h), whose stand-ins for the larger bodies of cTSWinProcGrid
// this shares; the logs hold the calls with an effect, not how often or in which order a getter is asked. Small classes of
// this file stand in on both sides for the product's callout (tests/ui_winproc_product_description_popup.cpp) and the
// lifetime aspiration benefits dialog (tests/ui_winproc_lta_rewards.cpp), both now ours.
//
// Narrowings:
//   - 0x667815 and 0x66772b: a new thumbnail's two indices are not compared: the constructors leave them unset (their
//     last stores are at 0x667853 and 0x667766). The catalogs set them before a cell is shown.
//   - 0x66b8b3 and 0x66f9e5: never run without the game's globals or the Sim's bridge: from 0x66b957 and 0x66fa48 they are
//     read through null.
//
// What the catalogs and the thumbnails share is no function of the game (it has it compiled into both classes: 0x66a71b
// and 0x66a618, 0x66b209 and 0x66afbc, 0x66d944 and 0x66d7ad), so it is declared as reached:
// testselect: src/ui/RewardsCatalogParts.size.cpp
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSWinProcAspirationRewardThumbnail.h"
#include "ui/cTSWinProcAspirationRewardsCatalog.h"
#include "ui/cTSWinProcCareerRewardThumbnail.h"
#include "ui/cTSWinProcCareerRewardsCatalog.h"
#include "ui/cTSWinProcLTARewards.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace invfx {

using CareerCatalog = cTSWinProcCareerRewardsCatalog;
using AspirationCatalog = cTSWinProcAspirationRewardsCatalog;
using CareerThumbnail = cTSWinProcCareerRewardThumbnail;
using AspirationThumbnail = cTSWinProcAspirationRewardThumbnail;

template <> const Facts &FactsFor<CareerCatalog>()
{
    static const Facts facts{CareerCatalog::kSize, 0x667862, 0x667f65, false, &cTSWinProcCareerRewardsCatalog_Constructor,
                             {{0, CareerCatalog::kOriginalVTable, 46},
                              {8, CareerCatalog::kOriginalGridVTable, 4},
                              {0xc, CareerCatalog::kOriginalMsgTargetVTable, 4},
                              {0x160, CareerCatalog::kOriginalCatalogVTable, 9}}};
    return facts;
}
template <> const Facts &FactsFor<AspirationCatalog>()
{
    static const Facts facts{AspirationCatalog::kSize, 0x667775, 0x667e39, false,
                             &cTSWinProcAspirationRewardsCatalog_Constructor,
                             {{0, AspirationCatalog::kOriginalVTable, 46},
                              {8, AspirationCatalog::kOriginalGridVTable, 4},
                              {0xc, AspirationCatalog::kOriginalMsgTargetVTable, 4},
                              {0x160, AspirationCatalog::kOriginalCatalogVTable, 9}}};
    return facts;
}
template <> const Facts &FactsFor<CareerThumbnail>()
{
    static const Facts facts{CareerThumbnail::kSize, 0x667815, 0x667eb5, false, &cTSWinProcCareerRewardThumbnail_Constructor,
                             {{0, CareerThumbnail::kOriginalVTable, 25}, {8, CareerThumbnail::kOriginalFaceVTable, 9}}};
    return facts;
}
template <> const Facts &FactsFor<AspirationThumbnail>()
{
    static const Facts facts{AspirationThumbnail::kSize, 0x66772b, 0x667d9c, false,
                             &cTSWinProcAspirationRewardThumbnail_Constructor,
                             {{0, AspirationThumbnail::kOriginalVTable, 25}, {8, AspirationThumbnail::kOriginalFaceVTable, 9}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCareerRewardsCatalog+0", CareerCatalog::kOriginalVTable, &CareerCatalog::OwnVTable},
    {"cTSWinProcCareerRewardsCatalog+8", CareerCatalog::kOriginalGridVTable, &CareerCatalog::OwnGridVTable},
    {"cTSWinProcCareerRewardsCatalog+12", CareerCatalog::kOriginalMsgTargetVTable, &CareerCatalog::OwnMsgTargetVTable},
    {"cTSWinProcCareerRewardsCatalog+352", CareerCatalog::kOriginalCatalogVTable, &CareerCatalog::OwnCatalogVTable},
    {"cTSWinProcAspirationRewardsCatalog+0", AspirationCatalog::kOriginalVTable, &AspirationCatalog::OwnVTable},
    {"cTSWinProcAspirationRewardsCatalog+8", AspirationCatalog::kOriginalGridVTable, &AspirationCatalog::OwnGridVTable},
    {"cTSWinProcAspirationRewardsCatalog+12", AspirationCatalog::kOriginalMsgTargetVTable,
     &AspirationCatalog::OwnMsgTargetVTable},
    {"cTSWinProcAspirationRewardsCatalog+352", AspirationCatalog::kOriginalCatalogVTable,
     &AspirationCatalog::OwnCatalogVTable},
    {"cTSWinProcCareerRewardThumbnail+0", CareerThumbnail::kOriginalVTable, &CareerThumbnail::OwnVTable},
    {"cTSWinProcCareerRewardThumbnail+8", CareerThumbnail::kOriginalFaceVTable, &CareerThumbnail::OwnFaceVTable},
    {"cTSWinProcAspirationRewardThumbnail+0", AspirationThumbnail::kOriginalVTable, &AspirationThumbnail::OwnVTable},
    {"cTSWinProcAspirationRewardThumbnail+8", AspirationThumbnail::kOriginalFaceVTable, &AspirationThumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

template <class T> constexpr bool kIsCareer = std::is_same_v<T, CareerCatalog> || std::is_same_v<T, CareerThumbnail>;
template <class T> std::string ClassName() { return kIsCareer<T> ? "career" : "aspiration"; }

constexpr uint32_t kGridFace = 8, kCatalogFace = 0x160, kThumbnailFace = 8;
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kDescriptionScript = 0x49064815;
constexpr uint32_t kFreeTime = 0x2000;
constexpr int32_t kAspirationSort = 0x400, kCareerSort = 0x800;
constexpr uint32_t kCareerObject = 0x7001;
template <class T> constexpr uint32_t kRewardClicked = kIsCareer<T> ? 0x2d9b72d8 : 0xed98f1f7;
template <class T> constexpr uint32_t kRefresh = kIsCareer<T> ? 0xcdb87338 : 0x8dac8cfc;

// ---- the catalogue ---------------------------------------------------------------------------------------------------

// A product of the catalogue with a name, a price and the kind of object it sells. The catalogue hands out its face as a
// product of an object, which leads to the product's own by the third entry of its virtual base table.
struct Reward : Product {
    std::string text;
    uint32_t price;
    struct Entry {
        void **vt = nullptr;
        const int32_t *bases = nullptr;
        int32_t offsets[3] = {};
    } entry;

    Reward(const std::string &label, uint32_t itsPrice) : Product(label), text(label + "'s name"), price(itsPrice)
    {
        own.table[18] = reinterpret_cast<void *>(&GetNameText);
        own.table[20] = reinterpret_cast<void *>(&GetPrice);
        entry.bases = entry.offsets;
        entry.offsets[1] = static_cast<int32_t>(U(&unknown) - U(&entry.bases));
        entry.offsets[2] = static_cast<int32_t>(U(&own) - U(&entry.bases));
    }
    static const char *__fastcall GetNameText(Face *face, void *)
    {
        return static_cast<Reward *>(face->product)->text.c_str();
    }
    static uint32_t __fastcall GetPrice(Face *face, void *) { return static_cast<Reward *>(face->product)->price; }
    cITSProduct *AsProduct() { return reinterpret_cast<cITSProduct *>(&own); }
};

uint32_t gOptions = 0;
uint32_t __cdecl StandHasOptionBits(uint32_t bits) { return Low8((gOptions & bits) == bits); }

// The callout of a product, as the catalogs know it.
bool gDescriptionLoads = true;
class FakeDescription : public cTSWinProcPopup, public cITSWinProcProductDescriptionPopup {
public:
    explicit FakeDescription(uint32_t script) : mScript(script) {}
    bool QueryInterface(uint32_t riid, void **ppv) override { return cTSWinProcPopup::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }
    uint32_t GetScriptInstance() override { return mScript; }
    bool LoadWindow() override
    {
        Log("description loads from " + X(mScript) + ": " + N(gDescriptionLoads));
        return gDescriptionLoads && cTSWinProcPopup::LoadWindow();
    }
    void Hide() override
    {
        Log("description.Hide");
        cTSWinProcPopup::Hide();
    }
    bool DestroyWindow() override
    {
        Log("description.DestroyWindow");
        return cTSWinProcPopup::DestroyWindow();
    }
    void RequestShow(ifaces::cIGZWin *trigger, uint32_t delay) override
    {
        Log("description asked for by " + NameOf(U(trigger)) + " in " + N(static_cast<int32_t>(delay)) + " at " +
            N(mAnchorX) + "," + N(mAnchorY) + "," + N(static_cast<int32_t>(mAnchorWidth)) + ", beside " +
            N(mAvoidRect.left) + "," + N(mAvoidRect.top) + "," + N(mAvoidRect.right) + "," + N(mAvoidRect.bottom) +
            " in " + NameOf(U(mParentWindow.mObject)));
        cTSWinProcPopup::RequestShow(trigger, delay);
    }
    cITSWinProcPopup *GetPopup() override { return this; }
    void SetProduct(cITSProduct *product, bool available) override
    {
        Log("description of " + reinterpret_cast<Product::Face *>(product)->product->name + ", available " + N(available) +
            ", beside " + N(mAvoidRect.right) + " in " + NameOf(U(mParentWindow.mObject)));
    }
    // The catalogs call none of these.
    void SetIsForCommunityLot(bool) override { Log("description.SetIsForCommunityLot"); }
    void SetUsesBusinessPrice(bool) override { Log("description.SetUsesBusinessPrice"); }
    void SetPrice(int32_t) override { Log("description.SetPrice"); }

private:
    uint32_t mScript;
};
static_assert(sizeof(FakeDescription) <= cTSWinProcProductDescriptionPopup::kSize);
void *__fastcall StandNewDescription(void *memory, void *, uint32_t script) { return ::new (memory) FakeDescription(script); }

// The dialog of the lifetime aspiration benefits: a counted object with the two slots the catalog calls.
struct FakeDialog {
    void **vt;
    int refs = 0;
    FakeDialog()
    {
        static void *table[28] = {};
        table[1] = reinterpret_cast<void *>(&AddRef);
        table[2] = reinterpret_cast<void *>(&Release);
        table[26] = reinterpret_cast<void *>(&Load);
        table[27] = reinterpret_cast<void *>(&Run);
        vt = table;
    }
    static uint32_t __fastcall AddRef(FakeDialog *self, void *) { return static_cast<uint32_t>(++self->refs); }
    static uint32_t __fastcall Release(FakeDialog *self, void *)
    {
        if (--self->refs > 0) return static_cast<uint32_t>(self->refs);
        Log("dialog released");
        ::operator delete(self);
        return 0;
    }
    static uint32_t __fastcall Load(FakeDialog *self, void *, int32_t id)
    {
        Log("dialog.Load(" + N(id) + ") with " + N(self->refs));
        return Low8(false); // nobody asks
    }
    static uint32_t __fastcall Run(FakeDialog *, void *) { return Log("dialog.Run"), 0u; }
};
void *__fastcall StandNewDialog(void *memory, void *) { return ::new (memory) FakeDialog; }

struct RewardStands : InventoryStands {
    shape::StandIn options{0xb39490, &appinit::HasOptionBits, &StandHasOptionBits};
    shape::StandIn description{0x78144e, const_cast<uint8_t *>(&cTSWinProcProductDescriptionPopup_Constructor),
                               &StandNewDescription};
    shape::StandIn dialog{0x78607f, &cTSWinProcLTARewards_Constructor, &StandNewDialog};
    RewardStands()
    {
        gOptions = 0;
        gDescriptionLoads = true;
    }
};

// What the inventory's world lacks: the catalogue with its rewards, the Sim's points and career, and the windows of the
// aspiration catalog beside the grid.
struct RewardParts {
    InventoryWorld &world;
    Obj catalog{"catalog"}, states{"states"}, family{"family"};
    Obj *catalogObj = &catalog, *statesObj = &states, *selected;
    std::vector<std::unique_ptr<Reward>> rewards;
    std::vector<Reward *> listed; // null for a place without an object
    int32_t points = 500;
    uint32_t familyId = 12;
    bool isHuman = true;
    std::map<uint32_t, uint16_t> personData{{0x3d, uint16_t{12}}, {0xd9, uint16_t{3}}, {0xda, uint16_t{1}}};
    Win pointsText{"pointsText", 0xa1}, benefitsMark{"benefitsMark", 0xe0000005}, deepText{"deepText", 0xa1};
    Button benefits{"benefits", 0xe0000000}, noBenefits{"noBenefits", 0xe0000001};

    explicit RewardParts(InventoryWorld &itsWorld) : world(itsWorld), selected(&itsWorld.sim.person)
    {
        world.globals.GetObj<16>(catalogObj);
        world.globals.GetObj<23>(statesObj);
        catalog.On<11, 0>([this](const uint32_t *) { return static_cast<uint32_t>(listed.size()); });
        catalog.On<13, 1>([this](const uint32_t *a) { return listed[a[0]] ? U(&listed[a[0]]->entry) : 0u; });
        states.On<14, 0>([this](const uint32_t *) { return U(&family); });
        family.Get<41>(familyId);
        world.bridge.On<9, 0>([this](const uint32_t *) { return U(selected); });
        world.wants.On<15, 1>([this](const uint32_t *a) {
            if (a[0] != U(selected)) Log("points of " + NameOf(a[0]));
            return static_cast<uint32_t>(points);
        });
        world.sim.person.On<10, 2>([this](const uint32_t *a) {
            if (a[1] != 1) Log("person data with " + N(static_cast<int32_t>(a[1])));
            return Low16(Find(personData, a[0]));
        });
        world.sim.person.On<38, 0>([this](const uint32_t *) { return Low8(isHuman); });
        world.thumbnails.On<61, 7>([this](const uint32_t *a) {
            Log("own picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(static_cast<int32_t>(a[5])) + "," +
                N(a[6] & 0xff) + ")");
            return world.Picture(world.pictures == InventoryWorld::Pictures::kPackage, "icon of " + NameOf(a[0]), a[1],
                                 a[2], a[3], a[4]);
        });
        world.scripts[kDescriptionScript] = &world.popup;
        for (Obj *control : {static_cast<Obj *>(&pointsText), static_cast<Obj *>(&benefitsMark),
                             static_cast<Obj *>(&benefits), static_cast<Obj *>(&noBenefits)})
            world.grid.children.push_back(control);
        benefits.window.flags = 1;
        noBenefits.window.flags = 2;
        for (Win *window : {&pointsText, &benefitsMark}) world.AddWindow(*window);
        for (Button *button : {&benefits, &noBenefits}) world.AddControl(*button);
        for (const Obj *object : {&catalog, &states, &family}) world.watched.push_back(object);
        FillCatalogue();
        world.tweakPanel = [this](CellPanel &panel) { AddCareerIcon(panel); };
    }

    void AddCareerIcon(CellPanel &panel)
    {
        Bitmap &icon = world.Make<Bitmap>(panel.window.name + ".careerIcon", 0xa006);
        icon.window.width = 21, icon.window.height = 17;
        world.AddControl(icon);
        panel.window.children.push_back(&icon);
    }
    Reward &AddReward(const std::string &label, uint32_t price, int32_t sorts, uint32_t guid)
    {
        rewards.push_back(std::make_unique<Reward>(label, price));
        Reward &reward = *rewards.back();
        world.watched.push_back(&reward.unknown);
        Selector &kind = world.Make<Selector>(label + "Kind", guid);
        kind.definition.fields[0x28] = sorts;
        reward.selector = &kind;
        reward.interfaces[cIObjectProduct::kInterfaceId] = &reward.object;
        listed.push_back(&reward);
        return reward;
    }
    void SetToken(uint32_t guid, uint16_t key)
    {
        difftest::NotCounted quiet;
        world.items.AddEntryCount(guid, key, 0, 1);
    }
    static Definition &DefinitionOf(Reward &reward) { return static_cast<Selector *>(reward.selector)->definition; }

    void FillCatalogue()
    {
        world.records[kCareerObject] = &world.Make<Selector>("careerKind", kCareerObject);
        AddReward("chair", 80, 1, 0x9001);
        AddReward("moneyTree", 500, kAspirationSort, 0x9002);
        AddReward("camera", 0, kCareerSort | 1, 0x9003);
        AddReward("elixir", 501, kAspirationSort | 2, 0x9004);
        Reward &course = AddReward("obstacleCourse", 10, kCareerSort | kAspirationSort, 0x9005);
        DefinitionOf(course).fields[0xd1] = kCareerObject;
        listed.push_back(nullptr);
        AddReward("wallpaper", 3, kCareerSort | kAspirationSort, 0x9006).interfaces.erase(cIObjectProduct::kInterfaceId);
        AddReward("nothing", 4, kCareerSort | kAspirationSort, 0x9007).selector = nullptr;
        static_cast<Selector *>(AddReward("unknown", 5, 0, 0x9008).selector)->definitionObj = nullptr;
        AddReward("noodle", 499, kAspirationSort | kCareerSort, 0x9009);
        Reward &hat = AddReward("hat", 0x80000000u, kAspirationSort | kCareerSort, 0x900a);
        DefinitionOf(hat).fields[0xd1] = 0x7002; // nobody's
        SetToken(0x9003, 7);
        SetToken(0x900a, 7);
        SetToken(0x9005, 6); // a token of another kind
    }
};
using RewardTweak = std::function<void(InventoryWorld &, RewardParts &)>;
struct RewardVariant {
    std::string name;
    RewardTweak tweak;
};
const RewardTweak kNoChange = [](InventoryWorld &, RewardParts &) {};

// Runs `scenario(object, world, parts)` in a world with the rewards, changed by `tweak`.
template <class T, class Scenario>
void CompareRewards(difftest::Context &ctx, const std::string &what, const std::string &expected, const RewardTweak &tweak,
                    Scenario scenario)
{
    std::unique_ptr<RewardParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts = std::make_unique<RewardParts>(world);
        tweak(world, *parts);
    };
    CompareRoutes<T>(ctx, ClassName<T>() + " " + what, expected, build,
                     [&](Tested<T> &subject, InventoryWorld &world) { scenario(subject, world, *parts); });
}

// ---- the thumbnails --------------------------------------------------------------------------------------------------

template <class T> std::string Controls(const T &thumbnail)
{
    std::string line = Names({thumbnail.mWindow.Get(), thumbnail.mButton.Get(), thumbnail.mPicture.Get(),
                              thumbnail.mAvailableMask.Get(), thumbnail.mUnavailableMask.Get()});
    if constexpr (kIsCareer<T>) line += ", icon " + NameOf(U(thumbnail.mCareerIcon.Get()));
    return line;
}
template <class T> void FillThumbnail(T &thumbnail, World &world)
{
    Fill(world, thumbnail.mWindow, "window");
    Fill(world, thumbnail.mButton, "button");
    Fill(world, thumbnail.mPicture, "picture");
    Fill(world, thumbnail.mAvailableMask, "availableMask");
    Fill(world, thumbnail.mUnavailableMask, "unavailableMask");
    if constexpr (kIsCareer<T>) Fill(world, thumbnail.mCareerIcon, "careerIcon");
}
template <class T> void Attach(Tested<T> &thumbnail, Win *window)
{
    gLogReleases = true;
    const bool done = thumbnail.template Call<bool>(6, window, static_cast<void *>(nullptr));
    gLogReleases = false;
    Log("attached " + N(done) + ", " + Controls(*thumbnail.get()));
}
template <class T> void ShowReward(Tested<T> &thumbnail, Reward *reward, bool available)
{
    Log("-- " + (reward ? reward->name : std::string("nothing")) + ", available " + N(available));
    thumbnail.template CallFace<void>(kThumbnailFace, 3, reward ? reward->AsProduct() : nullptr, Low8(available));
}
template <class T> void ThumbnailLife(Tested<T> &thumbnail, InventoryWorld &world, RewardParts &parts)
{
    CellPanel &panel = world.AddPanel();
    Attach(thumbnail, nullptr);
    ShowReward(thumbnail, parts.listed[4], true); // no window
    thumbnail.template CallFace<void>(kThumbnailFace, 4, Low8(true));
    Attach(thumbnail, &panel.window);
    Attach(thumbnail, &panel.window); // again
    Log("window " + NameOf(thumbnail.template CallFace<uint32_t>(kThumbnailFace, 8)));
    ShowReward(thumbnail, nullptr, true);
    for (Reward *reward : parts.listed) {
        if (!reward) continue;
        ShowReward(thumbnail, reward, true);
        ShowReward(thumbnail, reward, false);
    }
    for (bool selected : {true, false}) thumbnail.template CallFace<void>(kThumbnailFace, 4, Low8(selected));

    thumbnail.template CallFace<void>(kThumbnailFace, 5, 0x71u);
    thumbnail.template CallFace<void>(kThumbnailFace, 6, 0x72u);
    Log("product " + X(thumbnail.template CallFace<uint32_t>(kThumbnailFace, 7)));
    const uint32_t clicks[][2] = {{kButtonClicked, 0xa003}, {kButtonClicked, 0xa002}, {kButtonClicked + 1, 0xa003}};
    for (const auto &click : clicks) {
        WindowMessage message = Message(WindowMessage::kCommand, click[0], click[1]);
        Log("click " + X(click[1]) + ": " + N(thumbnail.template Call<bool>(13, &panel.window, &message)));
    }
    gLogReleases = true;
    Log("detached " + N(thumbnail.template Call<bool>(7, &panel.window, static_cast<void *>(nullptr))));
    gLogReleases = false;
    Log(Controls(*thumbnail.get()));
}

template <class T> void CheckThumbnail(difftest::Context &ctx)
{
    using Pictures = InventoryWorld::Pictures;
    const auto without = [](uint32_t id) {
        return [id](InventoryWorld &world, RewardParts &parts) {
            world.tweakPanel = [&parts, id](CellPanel &panel) {
                parts.AddCareerIcon(panel);
                panel.Remove(*panel.window.Find(id, false));
            };
        };
    };
    const RewardVariant variants[] = {
        {"as it is", kNoChange},
        {"without a frame", without(0xa001)},
        {"without a picture", without(0xa002)},
        {"without a button", without(0xa003)},
        {"without the mask of an available one", without(0xa004)},
        {"without the mask of the others", without(0xa005)},
        {"without an icon", without(0xa006)},
        {"with masks without images", [](InventoryWorld &world, RewardParts &parts) {
             world.tweakPanel = [&parts](CellPanel &panel) {
                 parts.AddCareerIcon(panel);
                 panel.enabledMask.image = panel.disabledMask.image = nullptr;
             };
         }},
        {"without pictures", [](InventoryWorld &world, RewardParts &) { world.pictures = Pictures::kNone; }},
        {"without the picture of a career", [](InventoryWorld &world, RewardParts &) { world.pictures = Pictures::kScene; }},
        {"without the service", [](InventoryWorld &world, RewardParts &) { world.havePictureService = false; }},
        {"without definitions", [](InventoryWorld &world, RewardParts &) { world.definitionsObj = nullptr; }},
        {"without globals", [](InventoryWorld &world, RewardParts &) { world.cells.Set(0x10cc288, nullptr); }},
    };
    for (const RewardVariant &variant : variants)
        CompareRewards<T>(ctx, "thumbnail " + variant.name, "attached 1", variant.tweak, &ThumbnailLife<T>);
}

// ---- the catalogs ----------------------------------------------------------------------------------------------------

template <class T> void LogCatalog(Tested<T> &catalog)
{
    std::string line = Count(catalog.template Call<uint32_t>(25)) + " products:";
    for (const auto &product : catalog->mProducts)
        line += " " + reinterpret_cast<Product::Face *>(product.Get())->product->name;
    Log(line + ", selected " + N(catalog->mSelected) + ", description " + N(static_cast<bool>(catalog->mDescription)));
}
template <class T>
void Send(Tested<T> &catalog, InventoryWorld &world, uint32_t id, uint32_t param1, uint32_t param2 = 0, int32_t param3 = 0)
{
    Log("-- message " + X(id) + " " + X(param1) + " " + X(param2) + " " + N(param3));
    WindowMessage message = Message(id, param1, param2);
    message.param3 = param3;
    Log("answer " + N(catalog.template Call<bool>(3, &world.grid, &message)));
    LogCatalog(catalog);
}
// The player clicks the reward `index` in the cell `cell`.
template <class T> void ClickReward(Tested<T> &catalog, InventoryWorld &world, uint32_t index, int32_t cell)
{
    Send(catalog, world, WindowMessage::kCommand, kRewardClicked<T>, index, cell);
}
template <class T> void Layout(Tested<T> &catalog, uint32_t face, const char *name)
{
    Log(std::string("-- layout by the ") + name);
    catalog.template CallFace<void>(face, 3);
    LogCatalog(catalog);
}

template <class T> void SetProductIndex(cTSWinProcGrid::GridCell &cell, uint32_t index)
{
    constexpr uint32_t kIid =
        kIsCareer<T> ? cITSWinProcCareerRewardThumbnail::kIID : cITSWinProcAspirationRewardThumbnail::kIID;
    void *thumbnail = nullptr;
    if (!cell.mWinProc || !cell.mWinProc->QueryInterface(kIid, &thumbnail)) return;
    CallSlot<void>(thumbnail, 5, index);
    CallSlot<uint32_t>(thumbnail, 2);
}

// The catalog from its window's start to its end.
template <class T> void WholeLife(Tested<T> &catalog, InventoryWorld &world, RewardParts &parts)
{
    WindowMessage message{};
    Layout(catalog, kCatalogFace, "panel"); // no window
    ClickReward(catalog, world, 0, 0);
    catalog.template CallFace<void>(kCatalogFace, 5, Low8(false));
    Log("attached " + N(catalog.template Call<bool>(6, &world.grid, &message)));
    LogCatalog(catalog);
    ClickReward(catalog, world, 0, 0); // no products yet
    Layout(catalog, kGridFace, "grid");
    Layout(catalog, kCatalogFace, "panel");
    for (uint32_t i = 0; i < catalog->mCells.size(); ++i) {
        cTSWinProcGrid::GridCell &cell = catalog->mCells[i];
        catalog.template Call<void>(30, &cell, 0x40 + i);
        if (i >= catalog.template Call<uint32_t>(25)) SetProductIndex<T>(cell, 0x99); // never filled
        WindowMessage click = Message(WindowMessage::kCommand, kButtonClicked, 0xa003);
        CallSlot<bool>(cell.mWinProc.Get(), 13, cell.mWindow.Get(), &click);
    }
    const auto count = catalog.template Call<uint32_t>(25);
    if (catalog->mCells.size() == 3) {
        for (uint32_t i = 0; i < count + 1; ++i) ClickReward(catalog, world, i, static_cast<int32_t>(i % 3));
        catalog->mExpanded = 1;
        ClickReward(catalog, world, 0, 1);
    }
    for (uint32_t expanded : {1u, 0u, 2u}) {
        catalog->mExpanded = expanded;
        Log("expanded " + N(catalog.template CallFace<bool>(kCatalogFace, 8)));
    }
    catalog->mExpanded = 0;
    catalog.template CallFace<void>(kCatalogFace, 4, 5u);
    for (int32_t selected : {1, -1, 77}) {
        Log("-- select " + N(selected));
        catalog.template CallFace<void>(kCatalogFace, 6, selected);
        LogCatalog(catalog);
        catalog.template Call<void>(26, 0u); // the page again, with that one selected
    }
    catalog.template Call<void>(26, 1u);

    Log("-- hide");
    catalog.template CallFace<void>(kCatalogFace, 5, Low8(false));
    parts.points = 10000;
    Log("-- show");
    catalog.template CallFace<void>(kCatalogFace, 5, Low8(true));
    LogCatalog(catalog);
    Log("has an available one " + N(catalog.template CallFace<bool>(kCatalogFace, 7)));
    parts.points = 0;
    Log("has one without points " + N(catalog.template CallFace<bool>(kCatalogFace, 7)));

    Send(catalog, world, kRefresh<T>, 0);
    Send(catalog, world, kRefresh<T> + 1, 0);
    world.root.flags = 0; // the panel is hidden
    Send(catalog, world, kRefresh<T>, 0);
    world.root.flags = 1;
    Send(catalog, world, WindowMessage::kCommand, cTSWinProcGrid::kCommandGrid, 0x1234);

    gLogReleases = true;
    Log("detached " + N(catalog.template Call<bool>(7, &world.grid, &message)));
    gLogReleases = false;
    LogCatalog(catalog);
    Log("attached to nothing " + N(catalog.template Call<bool>(6, static_cast<void *>(nullptr), &message)));
    Log("detached from nothing " + N(catalog.template Call<bool>(7, static_cast<void *>(nullptr), &message)));
}

// Cells that are not the catalog's own, and what is out of range.
// Asked first whether there is a reward to have, which reads the catalogue before there is a window.
template <class T> void ForeignCells(Tested<T> &catalog, InventoryWorld &world, RewardParts &)
{
    WindowMessage message{};
    Log("has an available one " + N(catalog.template CallFace<bool>(kCatalogFace, 7)));
    LogCatalog(catalog);
    catalog.template Call<uint32_t>(1); // the reference of this scenario: a cell takes one as well
    catalog.template Call<bool>(6, &world.grid, &message);
    catalog.template CallFace<void>(kCatalogFace, 3);
    cTSWinProcGrid::GridCell cell, empty, foreign;
    Log("made " + N(catalog.template Call<bool>(28, &world.grid, &cell)));
    foreign.mWindow = cell.mWindow;
    foreign.mWinProc = static_cast<cIGZWinProc *>(catalog.get());
    Product *const first = reinterpret_cast<Product::Face *>(catalog->mProducts[0].Get())->product;
    {
        difftest::NotCounted quiet;
        first->interfaces.erase(cIObjectProduct::kInterfaceId); // it sells no object any more
    }
    ClickReward(catalog, world, 0, 0);
    const auto count = catalog.template Call<uint32_t>(25);
    int32_t place = 0;
    for (cTSWinProcGrid::GridCell *each : {&cell, &empty, &foreign}) {
        Log("-- cell " + N(place++));
        for (uint32_t index : {0u, count - 1, count, 0xffffffffu})
            Log("filled " + N(catalog.template Call<bool>(27, each, index)));
        catalog.template Call<void>(30, each, 9u);
    }
    {
        difftest::NotCounted quiet;
        catalog->mCells.push_back(empty);
        catalog->mCells.push_back(cell);
    }
    catalog->mVisibleCellCount = static_cast<uint32_t>(catalog->mCells.size());
    catalog.template CallFace<void>(kCatalogFace, 6, 1);
    catalog->mVisibleCellCount = 1;
    catalog.template CallFace<void>(kCatalogFace, 6, 0);
    catalog.template Call<bool>(7, &world.grid, &message);
}

template <class T> void CheckCatalog(difftest::Context &ctx)
{
    using World = InventoryWorld;
    const RewardVariant variants[] = {
        {"as it is", kNoChange},
        {"without a catalogue", [](World &, RewardParts &parts) { parts.catalogObj = nullptr; }},
        {"with an empty catalogue", [](World &, RewardParts &parts) { parts.listed.clear(); }},
        {"with no reward to have", [](World &world, RewardParts &parts) {
             for (const auto &reward : parts.rewards) reward->price = 501;
             world.sim.inventory = nullptr;
         }},
        {"with one page of rewards", [](World &, RewardParts &parts) { parts.listed.resize(5); }},
        {"without the Sim's bridge", [](World &world, RewardParts &) {
             if (kIsCareer<T>) world.bridgeObj = nullptr; // the other one's 0x66b95e reads it through null
         }},
        {"without a selected Sim", [](World &, RewardParts &parts) { parts.selected = nullptr; }},
        {"without wants", [](World &world, RewardParts &) { world.wantsObj = nullptr; }},
        {"without a callout", [](World &, RewardParts &) { gDescriptionLoads = false; }},
        {"without a header", [](World &world, RewardParts &) { world.headerOf[0] = nullptr; }},
        {"without a place for the cells", [](World &world, RewardParts &) { world.thumbsOf[0] = nullptr; }},
        {"without a header when expanded", [](World &world, RewardParts &) { world.headerOf[1] = nullptr; }},
        {"with the scripts gone", [](World &world, RewardParts &) { world.scriptsLoad = false; }},
        {"with scripts that make no window", [](World &world, RewardParts &) {
             world.makePanel = nullptr;
             world.scripts.clear();
         }},
        {"with scripts that report a failure", [](World &world, RewardParts &) { world.scriptsReport = false; }},
    };
    for (const RewardVariant &variant : variants) {
        gDescriptionLoads = true;
        CompareRewards<T>(ctx, "catalog " + variant.name, "attached 1", variant.tweak, &WholeLife<T>);
    }
    gDescriptionLoads = true;
    CompareRewards<T>(ctx, "catalog's cells", "filled 1", kNoChange, &ForeignCells<T>);
}

template <class T> void CheckCatalogLifetime(difftest::Context &ctx)
{
    const std::string name = ClassName<T>() + " catalog";
    const auto fill = [](T &catalog, World &world) {
        Fill(world, catalog.mDescription, "description");
        Fill(world, catalog.mWindow, "window");
        for (const char *label : {"first", "second"}) {
            Reward *reward;
            {
                difftest::NotCounted quiet;
                reward = new Reward(label, 1);
                static_cast<InventoryWorld &>(world).products.emplace_back(reward);
                world.watched.push_back(&reward->unknown);
            }
            catalog.mProducts.emplace_back(reward->AsProduct());
        }
    };
    CheckInterfaces<T>(ctx, name, {cITSWinProcRewardsCatalog::kIID, cITSWinProcGrid::kIID});
    CheckDeleting<T>(ctx, name, fill);
    CheckLifetime<T>(ctx, name, fill, [](const T &catalog) {
        std::string line = "selected " + N(catalog.mSelected) + ", " + Count(catalog.mProducts.size()) +
                           " products, description " + N(static_cast<bool>(catalog.mDescription)) + ", flags " +
                           X(catalog.mFlags) + ", messages";
        for (uint32_t id : catalog.mNotifications.mIds) line += " " + X(id);
        Log(line);
    });
}
template <class T> void CheckThumbnailLifetime(difftest::Context &ctx, uint32_t iid)
{
    const std::string name = ClassName<T>() + " thumbnail";
    CheckInterfaces<T>(ctx, name, {iid});
    CheckDeleting<T>(ctx, name, FillThumbnail<T>);
    CheckLifetime<T>(ctx, name, FillThumbnail<T>, [](const T &thumbnail) { Log(Controls(thumbnail)); });
}

} // namespace

// ---- the thumbnails --------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcCareerRewardThumbnail_Lifetime, 0x667815) // and 0x667eb5, 0x66830d, 0x66b5f8
{
    RewardStands stands;
    CheckThumbnailLifetime<CareerThumbnail>(ctx, cITSWinProcCareerRewardThumbnail::kIID);
}
DIFF_TEST(TSWinProcAspirationRewardThumbnail_Lifetime, 0x66772b) // and 0x667d9c, 0x6682cc, 0x66b558
{
    RewardStands stands;
    CheckThumbnailLifetime<AspirationThumbnail>(ctx, cITSWinProcAspirationRewardThumbnail::kIID);
}
DIFF_TEST(TSWinProcCareerRewardThumbnail_Reward, 0x66d944) // and 0x66eeb9, 0x66fd6b, 0x66fb36, 0x66dcac
{
    RewardStands stands;
    CheckThumbnail<CareerThumbnail>(ctx);
}
DIFF_TEST(TSWinProcAspirationRewardThumbnail_Reward, 0x66d7ad) // and 0x66ed3e, 0x66fcdc, 0x66f99a, 0x66dc9d
{
    RewardStands stands;
    CheckThumbnail<AspirationThumbnail>(ctx);
}

// ---- the catalogs ----------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcCareerRewardsCatalog_Lifetime, 0x667862) // and 0x667f65, 0x66832c, 0x66b59d
{
    RewardStands stands;
    CheckCatalogLifetime<CareerCatalog>(ctx);
}
DIFF_TEST(TSWinProcAspirationRewardsCatalog_Lifetime, 0x667775) // and 0x667e39, 0x6682eb, 0x66b59d
{
    RewardStands stands;
    CheckCatalogLifetime<AspirationCatalog>(ctx);
}
// 0x66ee83, 0x66fd16, 0x66e392 and 0x669e54 are both catalogs'; here also 0x6699d3, 0x66fb81, 0x66dfcd, 0x669451,
// 0x66de8b, 0x66bb6a, 0x66dd5a, 0x668a39, 0x66a3ca, 0x66b209
DIFF_TEST(TSWinProcCareerRewardsCatalog_WholeLife, 0x66a71b)
{
    RewardStands stands;
    CheckCatalog<CareerCatalog>(ctx);
    CompareRewards<CareerCatalog>(
        ctx, "catalog without globals", "attached 1",
        [](InventoryWorld &world, RewardParts &) { world.cells.Set(0x10cc288, nullptr); }, &WholeLife<CareerCatalog>);
}
// and 0x66999a, 0x66f9e5, 0x66def7, 0x669343, 0x66de1f, 0x66b8b3, 0x66dcc9, 0x6689ee, 0x66a3a1, 0x669d24, 0x66afbc
DIFF_TEST(TSWinProcAspirationRewardsCatalog_WholeLife, 0x66a618)
{
    RewardStands stands;
    CheckCatalog<AspirationCatalog>(ctx);
}

// The points, and the button that leads to the lifetime aspiration benefits.
DIFF_TEST(TSWinProcAspirationRewardsCatalog_Benefits, 0x66f9e5) // and 0x66b8b3, 0x669d24, 0x66a3a1
{
    RewardStands stands;
    using World = InventoryWorld;
    const auto data = [](uint32_t index, uint16_t value) {
        return [=](World &, RewardParts &parts) { parts.personData[index] = value; };
    };
    const auto remove = [](std::vector<uint32_t> ids) {
        return [=](World &world, RewardParts &) {
            auto &children = world.grid.children;
            for (uint32_t id : ids)
                children.erase(std::remove(children.begin(), children.end(), world.grid.Find(id, false)), children.end());
        };
    };
    const RewardVariant variants[] = {
        {"with benefits to choose", kNoChange},
        {"with none left", data(0xda, 3)},
        {"with fewer than used", data(0xda, 4)},
        {"with one left", data(0xda, 2)},
        {"with negative data", data(0xda, 0xfffe)},
        {"with a wide difference", [](World &, RewardParts &parts) {
             parts.personData[0xd9] = 0x7fff;
             parts.personData[0xda] = 0x8000;
         }},
        {"of a Sim of another family", data(0x3d, 13)},
        {"of a Sim of the family 0xffff", [](World &, RewardParts &parts) {
             parts.personData[0x3d] = 0xffff;
             parts.familyId = 0xffff;
         }},
        {"of a Sim of the family -1", [](World &, RewardParts &parts) {
             parts.personData[0x3d] = 0xffff;
             parts.familyId = 0xffffffff;
         }},
        {"without a selected Sim", [](World &, RewardParts &parts) { parts.selected = nullptr; }},
        {"of a pet", [](World &, RewardParts &parts) { parts.isHuman = false; }},
        {"of a Sim with a high row", [](World &world, RewardParts &) { world.sim.row = 0xfff0; }},
        {"without the button", remove({0xe0000001})},
        {"without the other button", remove({0xe0000000})},
        {"without the windows", remove({0xa1, 0xe0000000, 0xe0000001, 0xe0000005})},
        {"with the points deeper down", [&](World &world, RewardParts &parts) {
             remove({0xa1})(world, parts);
             world.AddWindow(parts.deepText);
             world.collapsed.children.push_back(&parts.deepText);
         }},
        {"with every button hidden and disabled", [](World &, RewardParts &parts) {
             parts.benefits.window.flags = parts.noBenefits.window.flags = 0;
         }},
        {"with every button shown and enabled", [](World &, RewardParts &parts) {
             parts.benefits.window.flags = parts.noBenefits.window.flags = parts.benefitsMark.flags = 3;
         }},
        {"of another family with every button shown and enabled", [](World &, RewardParts &parts) {
             parts.benefits.window.flags = parts.noBenefits.window.flags = parts.benefitsMark.flags = 3;
             parts.familyId = 13;
         }},
        {"without points", [](World &, RewardParts &parts) { parts.points = 0; }},
        {"with negative points", [](World &, RewardParts &parts) { parts.points = -5; }},
        {"without wants", [](World &world, RewardParts &) { world.wantsObj = nullptr; }},
    };
    const auto scenario = [](Tested<AspirationCatalog> &catalog, World &world, RewardParts &) {
        WindowMessage message{};
        Log("attached " + N(catalog.Call<bool>(6, &world.grid, &message)));
        Layout(catalog, kCatalogFace, "panel");
        for (uint32_t button : {0xe0000000u, 0xe0000001u, 0xe0000005u, 0xa1u})
            Send(catalog, world, WindowMessage::kCommand, kButtonClicked, button);
        Send(catalog, world, WindowMessage::kCommand, kButtonClicked + 1, 0xe0000000);
        Layout(catalog, kCatalogFace, "panel");
        catalog.Call<bool>(7, &world.grid, &message);
    };
    for (uint32_t options : {0u, kFreeTime, 0x1fffu, 0x3000u}) {
        gOptions = options;
        for (const RewardVariant &variant : variants) {
            const auto build = [&](World &world, RewardParts &parts) {
                world.Text_(0x7fa7dc7c, 0xbb41, 0x4d, "none without the pack");
                variant.tweak(world, parts);
            };
            CompareRewards<AspirationCatalog>(ctx, "benefits " + variant.name + ", options " + X(options), "attached 1", build,
                                              scenario);
        }
    }
}

// ---- the helpers -----------------------------------------------------------------------------------------------------

DIFF_TEST(RewardProducts, 0x777e9e) // and 0x777f56, 0x777f79, 0x77800b, 0x778103
{
    RewardStands stands;
    const auto isAspirationReward = ctx.Original<bool(__cdecl *)(cITSProduct *)>(0x777e9e);
    const auto isCareerReward = ctx.Original<bool(__cdecl *)(cITSProduct *)>(0x777f79);
    const auto isUnlocked = ctx.Original<bool(__cdecl *)(cITSProduct *)>(0x778103);
    const auto isCareerObject = ctx.Original<bool(__cdecl *)(cITSObjectSelector *)>(0x777f56);
    const auto isUnlockedObject = ctx.Original<bool(__cdecl *)(cITSObjectSelector *)>(0x77800b);
    InventoryWorld world(ctx);
    RewardParts parts(world);
    uint32_t aspirationRewards = 0, careerRewards = 0, unlocked = 0;
    const auto check = [&](const std::string &what, Reward *reward) {
        cITSProduct *const product = reward ? reward->AsProduct() : nullptr;
        auto *const selector = reward && reward->selector ? reward->selector->As<cITSObjectSelector>() : nullptr;
        aspirationRewards += isAspirationReward(product);
        careerRewards += isCareerReward(product);
        unlocked += isUnlocked(product);
        Expect(ctx, isAspirationReward(product), IsAspirationReward(product), what + ": an aspiration reward");
        Expect(ctx, isCareerReward(product), IsCareerReward(product), what + ": a career reward");
        Expect(ctx, isUnlocked(product), IsCareerRewardUnlocked(product), what + ": unlocked");
        Expect(ctx, isCareerObject(selector), IsCareerReward(selector), what + "'s object: a career reward");
        Expect(ctx, isUnlockedObject(selector), IsCareerRewardUnlocked(selector), what + "'s object: unlocked");
    };
    const auto checkAll = [&](const std::string &when) {
        aspirationRewards = careerRewards = unlocked = 0;
        for (Reward *reward : parts.listed) check(when + (reward ? reward->name : "null"), reward);
    };
    checkAll("");
    Expect(ctx, 5, aspirationRewards, "the aspiration rewards seen");
    Expect(ctx, 4, careerRewards, "the career rewards seen");
    Expect(ctx, 2, unlocked, "the unlocked rewards seen");
    parts.SetToken(0x9005, 7);
    checkAll("with another token: ");
    Expect(ctx, 3, unlocked, "the unlocked rewards seen then");
    for (int32_t sorts : {0x7ff, 0x800, -1, ~0x800, 0x1000}) {
        RewardParts::DefinitionOf(*parts.listed[0]).fields[0x28] = sorts;
        check("sorts " + X(static_cast<uint32_t>(sorts)), parts.listed[0]);
    }
    Inventory *const inventory = std::exchange(world.sim.inventory, nullptr);
    checkAll("without an inventory: ");
    Expect(ctx, 0, unlocked, "the unlocked rewards seen without an inventory");
    world.sim.inventory = inventory;
    parts.selected = nullptr;
    checkAll("without a Sim: ");
    world.bridgeObj = nullptr;
    checkAll("without a bridge: ");
    world.cells.Set(0x10cc288, nullptr);
    checkAll("without globals: ");
    for (const auto &reward : parts.rewards)
        Expect(ctx, 0, static_cast<uint32_t>(reward->unknown.refs), reward->name + ": references left");
    Expect(ctx, 0, static_cast<uint32_t>(world.sim.person.refs), "the Sim's references left");
}
