// Differential tests for the helpers of the windows about a Sim's own business:
//   - the free functions of src/ui/BusinessUIHelpers.h
//   - cTSUISkillsCtrl (0x2c bytes, vtable 0xe0101c), cTSUISimViewCtrl (0xc bytes, 0xe010ec), CASComponentList (0xc bytes)
//   - cTSWinProcCameraCtrl (0x30 bytes, vtables 0xe03184, +8 0xe031fc)
// The world is tests/ui_business_manage_fx.h's. A scenario runs with the game's functions and with ours, those with a hook
// row through it; the logs must be the same, and nothing may be left behind.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the
//     functions. Their answers show in what the code does.
//   - 0x54d310 and 0x54d400 hand the tree only a first argument; the original leaves the other three as they are on its
//     stack (0x54d33f, 0x54d3a8 and 0x54d421 set the first), ours are 0. The tree has one parameter.
//   - 0x54d090 rounds by adding 1.5 * 2^23 (0x54d19e), which is off for results from 2^22 on; the test stays below.
#include "ui_business_manage_fx.h"
#include "vt_pairs.h"

#include "fuzz_helpers.h"
#include "hooked_table.h"
#include "ui/CASComponentList.h"
#include "ui/cTSUISimViewCtrl.h"
#include "ui/cTSUISkillsCtrl.h"

#include <random>

using namespace vacdlg;
using CameraCtrl = cTSWinProcCameraCtrl;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUISkillsCtrl+0", cTSUISkillsCtrl::kOriginalVTable, &cTSUISkillsCtrl::OwnVTable},
    {"cTSUISimViewCtrl+0", cTSUISimViewCtrl::kOriginalVTable, &cTSUISimViewCtrl::OwnVTable},
    {"cTSWinProcCameraCtrl+0", CameraCtrl::kOriginalVTable, &CameraCtrl::OwnVTable},
    {"cTSWinProcCameraCtrl+8", CameraCtrl::kOriginalFaceVTable, &CameraCtrl::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// One side's functions: the game's at their RVAs; ours by the hook row, or `mine` without one.
struct Side {
    difftest::Context &ctx;
    bool ours;
    template <class Fn> Fn At(uint32_t rva, Fn mine) const
    {
        if (!ours) return ctx.Original<Fn>(rva);
        const HookSpec *const hook = hookedtable::HookAt(rva);
        return hook ? reinterpret_cast<Fn>(hook->replacement) : mine;
    }
    // A member: its hook row's code when it has one, else `mine`, which takes the object first.
    template <class R, class... A, class Mine> R Member(uint32_t rva, void *self, Mine mine, A... a) const
    {
        using Fn = R(__thiscall *)(void *, A...);
        if (!ours) return ctx.Original<Fn>(rva)(self, a...);
        if (const HookSpec *const hook = hookedtable::HookAt(rva)) return reinterpret_cast<Fn>(hook->replacement)(self, a...);
        return mine(a...);
    }
    // A member that has a hook row.
    template <class R, class... A> R Hooked(uint32_t rva, void *self, A... a) const
    {
        const HookSpec *const hook = ours ? hookedtable::HookAt(rva) : nullptr;
        if (ours && !hook) std::abort(); // no such row: the test is wrong
        const auto code = ours ? hook->replacement : ctx.image.At<void>(rva);
        return reinterpret_cast<R(__thiscall *)(void *, A...)>(code)(self, a...);
    }
};

using Tweak = std::function<void(ManageWorld &)>;

template <class Scenario>
void Both(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    std::vector<std::string> original;
    for (bool ours : {false, true}) {
        ManageWorld world(ctx);
        tweak(world);
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            scenario(Side{ctx, ours}, world);
            blocks = counter.Blocks();
        }
        world.LogReferences();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s: %d blocks left (%s)", what.c_str(), static_cast<int>(blocks), ours ? "ours" : "original");
        if (!ours) {
            original = gLog;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
        } else {
            SameLogs(ctx, what, original, gLog);
        }
    }
}
const Tweak kPlain = [](ManageWorld &) {};

constexpr uint32_t kCareer = 0x12345678;

// Six Sims with jobs of every kind, and the careers the game has.
void Workers(ManageWorld &world)
{
    difftest::NotCounted quiet;
    world.AddSim(1, "Ann", "Atwork").SetCareer(kCareer, 3);
    Sim &bob = world.AddSim(2, "Bob", "Onlot");
    bob.SetCareer(kCareer, 4);
    bob.onLot = true;
    bob.title = "Grand Poobah of the longest title";
    Sim &cleo = world.AddSim(3, "Cleo", "Woman");
    cleo.SetCareer(kCareer, 2);
    cleo.neighbor.isWoman = true;
    world.AddSim(4, "Dan", "Nojob");
    Sim &eve = world.AddSim(5, "Eve", "Employee");
    eve.Set(0xc3, 12);
    eve.Set(0xc4, 0xff38);
    eve.onLot = true;
    Sim &fay = world.AddSim(6, "Fay", "Gone");
    fay.SetCareer(0x99990000, 5); // no such career
    fay.available = false;
    fay.onLot = true;
    fay.Set(0xc4, 77);
    world.AddSim(7, "Gus", "Hired").Set(0xc3, 0x8000);
    for (auto &sim : world.sims)
        if (sim) sim->treeAnswer = static_cast<uint16_t>(sim->neighbor.id * 11);

    auto &career = world.Make<SimObject>("career");
    auto &definition = world.Make<Obj>("careerDefinition");
    auto &trees = world.Make<Obj>("careerTrees");
    auto &constants = world.Make<Obj>("careerConstants");
    career.On<61, 0>([&definition](const uint32_t *) { return U(&definition); });
    career.On<89, 0>([&trees](const uint32_t *) { return U(&trees); });
    static uint32_t group;
    group = 0x7f123456;
    definition.Get<66>(group);
    constants.faces[0x5b267c89] = &constants;
    constants.On<11, 1>([](const uint32_t *a) { return a[0] == 0 ? 0x5a5a000au : 0x5a5a0033u; }); // ten levels
    trees.On<29, 3>([&constants](const uint32_t *a) {
        Log("career.GetConstants(" + X(a[0]) + ")");
        return constants.Query(a[1], a[2]) ? 1u : 0u;
    });
    world.objectsByGuid[kCareer] = &career;
    for (uint16_t entry = 0; entry < 40; ++entry) world.Text_(group, 0x93, entry, "career text number " + N(entry));

    // The object that runs a tree for a neighbour who is not there.
    world.controller.On<19, 1>([](const uint32_t *a) { return a[0] == 0 ? 0x7e57ff85u : 0x6666u; });
    LogFirstArgumentOnly(world.controller);
}
Obj *NeighborOf(ManageWorld &world, int index) { return index < 0 ? nullptr : &world.sims[index]->neighbor; }

} // namespace

// ---- the business ----------------------------------------------------------------------------------------------------

DIFF_TEST(BusinessUIHelpers_Value, 0x54cb80)
{
    ManageStands stands;
    struct Case {
        int32_t rank;
        float perRank, perWage;
        std::vector<int32_t> wages;
    };
    const Case cases[] = {
        {0, 1, 1, {}},           {5, 250.5f, 1.5f, {}},     {5, 250.5f, 1.5f, {100, -20, 33}}, {-5, 250.5f, 1.5f, {100}},
        {-1, 10, 1, {9}},        {-1, 10, 1, {10}},         {-1, 10, 1, {11}},                 {3, -1000, 0.1f, {30001}},
        {1000, 1000, 0, {5, 6}}, {1, 0.99f, 0.33f, {1, 2}},
    };
    for (const Case &c : cases) {
        for (int tuned = 0; tuned < 4; ++tuned) {
            Both(ctx, "value of rank " + N(c.rank), "value",
                 [&](ManageWorld &w) {
                     w.tuningFloats.clear();
                     if (tuned & 1) w.tuningFloats[4] = c.perRank;
                     if (tuned & 2) w.tuningFloats[5] = c.perWage;
                     w.info.summary.mRank = c.rank;
                     for (size_t i = 0; i < c.wages.size(); ++i) {
                         w.info.employeeIds.push_back(static_cast<int16_t>(i - 1));
                         w.info.employees[static_cast<int16_t>(i - 1)] = {99, c.wages[i]};
                     }
                     w.info.employeeIds.push_back(1234); // nobody the business knows
                 },
                 [](const Side &side, ManageWorld &world) {
                     const auto value = side.At(0x54cb80, &business_ui::ComputeBusinessValue);
                     Log("value " + N(value(world.info.As<cITSBusinessInfo>())) + ", of none " + N(value(nullptr)));
                 });
        }
    }
}

DIFF_TEST(BusinessUIHelpers_PriceLevels, 0x54d1c0) // and 0x54d090
{
    ManageStands stands;
    const auto text = [](double value) {
        uint64_t bits;
        std::memcpy(&bits, &value, sizeof bits);
        return X(static_cast<uint32_t>(bits >> 32)) + ":" + X(static_cast<uint32_t>(bits));
    };
    for (bool there : {true, false}) {
        Both(ctx, there ? "factors" : "factors without constants", "factor",
             [there](ManageWorld &w) {
                 w.levelConstantsThere = there;
                 for (uint32_t i = 0; i < 14; ++i) w.cells.Set(0x10dafd8 + 4 * i, 0u);
             },
             [&](const Side &side, ManageWorld &) {
                 const auto factor = side.At(0x54d1c0, &business_ui::PriceLevelFactor);
                 for (uint32_t level : {3u, 0u, 1u, 2u, 4u, 5u, 6u, 7u, 8u, 0x80000000u, 0xffffffffu})
                     Log("factor " + X(level) + " " + text(factor(level)));
             });
    }
    std::vector<float> wholesales = {0.8f, 1.0f, 0.55f, 2.25f, 0.01f}, multipliers = {1.0f, 0.7f, 1.31f, 0.0f, -2.0f};
    for (uint32_t seed : fuzz::Seeds(40)) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> plausible(0.3f, 1.5f);
        wholesales.push_back(plausible(rng));
        multipliers.push_back(plausible(rng));
    }
    for (size_t i = 0; i < wholesales.size(); ++i) {
        for (bool found : {true, false}) {
            Both(ctx, "markups " + N(static_cast<int32_t>(i)), "markup",
                 [&](ManageWorld &w) {
                     w.wholesale = wholesales[i];
                     w.info.summary.mWholesaleMultiplier = multipliers[i];
                     w.hasInfo = found;
                 },
                 [](const Side &side, ManageWorld &) {
                     const auto markup = side.At(0x54d090, &business_ui::MarkupOfPriceLevel);
                     for (uint32_t level = 0; level <= 8; ++level) Log("markup " + N(markup(7, level)));
                 });
        }
    }
}

// ---- the people ------------------------------------------------------------------------------------------------------

DIFF_TEST(BusinessUIHelpers_JobTitle, 0x54ced0)
{
    ManageStands stands;
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"no objects", [](ManageWorld &w) { w.objectsObj = nullptr; }},
        {"no careers", [](ManageWorld &w) { w.objectsByGuid.clear(); }},
        {"no definition", [](ManageWorld &w) { w.objectsByGuid[kCareer]->On<61, 0>([](const uint32_t *) { return 0u; }); }},
        {"no title on the lot", [](ManageWorld &w) { w.sims[1]->title = nullptr; }},
        {"no level", [](ManageWorld &w) { w.sims[0]->Set(0x39, 0); }},
        {"below zero", [](ManageWorld &w) { w.sims[0]->Set(0x39, 0xffff); }},
        {"no constants", [](ManageWorld &w) {
             for (const auto &object : w.made)
                 if (object->name == "careerConstants") object->faces.clear();
         }},
        {"only a high half", [](ManageWorld &w) { w.sims[0]->SetCareer(0x120000, 1), w.objectsByGuid[0x120000] = w.objectsByGuid[kCareer]; }},
        {"only a low half", [](ManageWorld &w) { w.sims[0]->SetCareer(0x34, 1), w.objectsByGuid[0x34] = w.objectsByGuid[kCareer]; }},
    };
    for (const auto &variant : variants) {
        Both(ctx, std::string("titles, ") + variant.name, "title",
             [&](ManageWorld &w) { Workers(w), variant.tweak(w); },
             [](const Side &side, ManageWorld &world) {
                 const auto title = side.At(0x54ced0, &business_ui::GetJobTitle);
                 for (int i = -1; i < world.simCount; ++i) {
                     cRZString text("left alone");
                     const bool any = title(reinterpret_cast<cITSNeighbor *>(NeighborOf(world, i)), text.AsInterface());
                     Log("title " + N(any) + " '" + text.mString + "'");
                 }
             });
    }
}

DIFF_TEST(BusinessUIHelpers_Wages, 0x54d400) // and 0x54d310, 0x54d470, 0x54d630
{
    ManageStands stands;
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"trees run", [](ManageWorld &w) {
             for (auto &sim : w.sims)
                 if (sim) sim->object.script = [](const std::string &, int16_t) { return true; };
             w.controller.script = [](const std::string &, int16_t) { return true; };
         }},
        {"no global object", [](ManageWorld &w) { w.lotObjects = {nullptr}; }},
        {"no objects", [](ManageWorld &w) { w.objectsObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        const bool objects = std::string(variant.name) != "no objects";
        Both(ctx, std::string("wages, ") + variant.name, "wage",
             [&](ManageWorld &w) {
                 Workers(w), variant.tweak(w);
                 for (int i = 0; i < w.simCount; ++i) w.sims[i]->personData[0xc4] += 1000; // the wage of one on the lot
             },
             [&](const Side &side, ManageWorld &world) {
                 const auto ofPerson = side.At(0x54d400, &business_ui::FairWageOfPerson);
                 const auto ofNeighbor = side.At(0x54d310, &business_ui::FairWageOfNeighbor);
                 const auto wage = side.At(0x54d470, &business_ui::WageOfNeighbor);
                 const auto hasJob = side.At(0x54d630, &business_ui::HasJob);
                 Log("fair wage of nobody " + N(ofPerson(nullptr)));
                 for (int i = -1; i < world.simCount; ++i) {
                     auto *const neighbor = reinterpret_cast<cITSNeighbor *>(NeighborOf(world, i));
                     if (objects) {
                         if (i >= 0) Log("fair wage of a person " + N(ofPerson(world.sims[i]->AsPerson())));
                         Log("fair wage " + N(ofNeighbor(neighbor)));
                         Log("wage " + N(wage(neighbor)));
                     }
                     if (objects || i < 0) Log("has a job " + N(hasJob(neighbor)));
                 }
                 if (!objects) Log("no wage");
             });
    }
}

DIFF_TEST(BusinessUIHelpers_Camera, 0x6f1db2) // and 0x6f3c42, 0x6f1323, 0x54a3a0
{
    ManageStands stands;
    Both(ctx, "camera", "toolbar.SetFollowedPerson(Bob.person,1)", &Workers, [](const Side &side, ManageWorld &world) {
        const auto go = side.At(0x6f1db2, &business_ui::GoToNeighbor);
        const auto follow = side.At(0x6f3c42, &business_ui::ToggleFollowNeighbor);
        const auto before = side.At(0x6f1323, &business_ui::IsShownBefore);
        for (int32_t id = 0; id <= world.simCount + 1; ++id) {
            go(id);
            for (int32_t followed : {0, id}) {
                world.followedObject = followed ? static_cast<uint32_t>(followed) + 0x40000u : 0u;
                follow(id);
            }
            for (int32_t other = 0; other <= world.simCount + 1; ++other)
                Log(N(id) + " before " + N(other) + ": " + N(before(static_cast<int16_t>(id), static_cast<int16_t>(other))));
        }
    });
    Both(ctx, "current lot", "lot 7", kPlain, [](const Side &side, ManageWorld &world) {
        const auto lot = side.At(0x54a3a0, &business_ui::CurrentLotNumber);
        Log("lot " + N(lot()));
        world.currentLot = -3;
        Log("lot " + N(lot()));
        world.gameStateObj = nullptr;
        void **const cell = side.ctx.image.At<void *>(0x10cc2a8);
        void *const kept = std::exchange(*cell, nullptr);
        Log("lot " + N(lot()));
        *cell = kept;
    });
}

DIFF_TEST(BusinessUIHelpers_Ask, 0x743ea1)
{
    ManageStands stands;
    for (uint32_t answer : {0u, 1u, 2u}) {
        Both(ctx, "question " + N(answer), "toolbar.ShowDialog(Really?,The Game,3,0,null)",
             [answer](ManageWorld &w) { w.dialogAnswer = answer; },
             [](const Side &side, ManageWorld &) {
                 const cRZString text("Really?");
                 Log("answer " + N(side.At(0x743ea1, &business_ui::AskYesOrNo)(text.AsInterface())));
             });
    }
}

// ---- the skills ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSUISkillsCtrl_All, 0x7c3574) // and 0x7c34ea, 0x7c3514, 0x7c3555, 0x7c36e5, 0x7c371c, 0x7c3738, 0x7c3789
{
    ManageStands stands;
    constexpr uint32_t kFirst = 0x7100;
    for (uint32_t flags : {0u, 1u, 2u, 3u, 4u, 5u, 8u, 0xfu, 0xfffffff0u, 0x16u}) {
        for (uint32_t missing : {0u, 0x3ffu, 0x155u}) {
            Both(ctx, "skills, flags " + X(flags) + ", without " + X(missing), "attached",
                 [&](ManageWorld &w) {
                     Workers(w);
                     for (uint32_t skill = 0; skill < 12; ++skill) { // two more than there are skills
                         w.sims[0]->Set(8 + skill, static_cast<uint16_t>(0xff00 + 100 * skill));
                         w.sims[1]->Set(8 + skill, static_cast<uint16_t>(90 * skill));
                         if (missing >> skill & 1) continue;
                         Win &bar = w.Make<Win>("skill" + N(skill), kFirst + 8 + skill);
                         w.Extend(bar);
                         w.plain.children.push_back(&bar);
                     }
                 },
                 [&](const Side &side, ManageWorld &world) {
                     alignas(4) uint8_t memory[cTSUISkillsCtrl::kSize];
                     std::memset(memory, 0xcd, sizeof memory);
                     side.Hooked<void *>(0x7c34ea, memory);
                     auto &skills = *reinterpret_cast<cTSUISkillsCtrl *>(memory);
                     const auto bars = [&] {
                         std::string text;
                         for (const auto &bar : skills.mBars) text += bar ? "1" : "0";
                         Log("bars " + text);
                     };
                     bars();
                     side.Hooked<void>(0x7c36e5, memory);
                     Log("attached to nothing: " + N(side.Hooked<int32_t>(0x7c3574, memory, static_cast<void *>(nullptr), kFirst, flags)));
                     Log("attached: " + N(side.Hooked<int32_t>(0x7c3574, memory, static_cast<void *>(&world.plain), kFirst, flags)));
                     bars();
                     for (int sim : {0, 1, -1}) {
                         side.Hooked<void>(0x7c3738, memory, static_cast<void *>(NeighborOf(world, sim)));
                         side.Hooked<void>(0x7c3789, memory, static_cast<void *>(sim < 0 ? nullptr : &world.sims[sim]->person));
                     }
                     gLogReleases = true;
                     side.Hooked<void>(0x7c371c, memory);
                     gLogReleases = false;
                     bars();
                     Log("attached: " + N(side.Hooked<int32_t>(0x7c3574, memory, static_cast<void *>(&world.plain), kFirst, flags)));
                     gLogReleases = true;
                     side.Hooked<void>(0x7c3514, memory);
                     gLogReleases = false;
                 });
        }
    }
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        Both(ctx, "skills deleted, flags " + N(flags), "itself", kPlain, [flags](const Side &side, ManageWorld &) {
            void *const memory = ::operator new(cTSUISkillsCtrl::kSize);
            side.Hooked<void *>(0x7c34ea, memory);
            difftest::FreeRecorder frees;
            void *const result = CallSlot<void *>(memory, 0, flags);
            frees.Stop();
            const bool freed = frees.Freed(memory);
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
        });
    }
}

// ---- the view of a Sim -----------------------------------------------------------------------------------------------

namespace {

struct ViewWindow {
    Win window{"viewWindow", 0x61}, buttons{"cameraButtons", cTSUISimViewCtrl::kCameraButtons};
    SimView view{"simView", cTSUISimViewCtrl::kSimView};
    explicit ViewWindow(ManageWorld &world)
    {
        window.children = {&view, &buttons};
        world.Watch(window);
        world.Watch(buttons);
        world.WatchControl(view);
    }
};
std::string Hex(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return X(bits);
}
void LogCamera(const CameraCtrl *camera)
{
    Log("turn " + Hex(camera->mTurnSpeed) + " of " + Hex(camera->mUpAxisRotationSpeed) + ", zoom " + Hex(camera->mZoom) + " by " +
        Hex(camera->mZoomSpeed) + " of " + Hex(camera->mZoomStep) + " in " + Hex(camera->mZoomMin) + "-" + Hex(camera->mZoomMax) +
        ", offset " + Hex(camera->mVerticalOffset) + ", window " + N(static_cast<bool>(camera->mWindow)));
}
void Press(void *camera, Win &window, uint32_t button, uint32_t held, int32_t command = CameraCtrl::kCommandButtonHeld)
{
    WindowMessage message = Message(WindowMessage::kCommand, static_cast<uint32_t>(command), button);
    message.param3 = held;
    Log("pressed " + X(button) + " " + X(held) + ": " + N(CallSlot<bool>(camera, 3, &window, &message)));
}
constexpr uint32_t kCameraButtons[] = {CameraCtrl::kTurnLeft, CameraCtrl::kTurnRight, CameraCtrl::kZoomOut, CameraCtrl::kZoomIn, 0x1234u};

const Variant<ManageWorld> kCameras[] = {
    {"plain", kPlain},
    {"its own numbers", [](ManageWorld &w) {
         w.cameraProperties = {{"kUpAxisRotationSpeed", "0.25"}, {"kZoomSpeed", "0.375"}, {"kZoomMin", "0.5"},
                               {"kZoomMax", "1.75"}, {"kVerticalOffset", "-0.125"}};
     }},
    {"one number", [](ManageWorld &w) { w.cameraProperties = {{"kZoomSpeed", "4.5"}}; }},
};

} // namespace

DIFF_TEST(TSUISimViewCtrl_All, 0x7c4085) // and 0x7c3f02, 0x7c3f2c, 0x7c3f82, 0x7c3fa1, 0x7c405d, 0x7c406c
{
    ManageStands stands;
    for (const auto &camera : kCameras) {
        for (int parts = 0; parts < 4; ++parts) { // without the view, without the buttons
            Both(ctx, std::string("view, ") + camera.name + " " + N(parts), "attached", camera.tweak,
                 [parts](const Side &side, ManageWorld &world) {
                     std::unique_ptr<ViewWindow> made;
                     {
                         difftest::NotCounted quiet;
                         made = std::make_unique<ViewWindow>(world);
                         made->window.children.clear();
                         if (!(parts & 1)) made->window.children.push_back(&made->view);
                         if (!(parts & 2)) made->window.children.push_back(&made->buttons);
                     }
                     alignas(4) uint8_t memory[cTSUISimViewCtrl::kSize];
                     std::memset(memory, 0xcd, sizeof memory);
                     side.Hooked<void *>(0x7c3f02, memory);
                     auto &view = *reinterpret_cast<cTSUISimViewCtrl *>(memory);
                     const auto update = [&](const char *what) {
                         Log(std::string("-- ") + what);
                         side.Hooked<void>(0x7c4085, memory);
                         if (view.mCameraCtrl) LogCamera(view.mCameraCtrl.Get());
                     };
                     const auto dress = [&](bool turn) {
                         side.Hooked<void>(0x7c405d, memory, static_cast<void *>(&world.lots), 0x20u, 3u, Junk(turn));
                     };
                     update("nothing yet");
                     dress(true);
                     Log("attached " + N(side.Hooked<bool>(0x7c3fa1, memory, static_cast<void *>(&made->window))) + ", view " +
                         N(static_cast<bool>(view.mSimView)) + ", camera " + N(static_cast<bool>(view.mCameraCtrl)));
                     dress(true);
                     dress(false);
                     update("attached");
                     if (view.mCameraCtrl) {
                         for (uint32_t button : kCameraButtons) {
                             Press(view.mCameraCtrl.Get(), made->buttons, button, 1);
                             for (int i = 0; i < 3; ++i) update("held");
                             Press(view.mCameraCtrl.Get(), made->buttons, button, 0);
                             update("let go");
                         }
                     }
                     gLogReleases = true;
                     side.Hooked<void>(0x7c406c, memory);
                     gLogReleases = false;
                     Log("view " + N(static_cast<bool>(view.mSimView)) + ", camera " + N(static_cast<bool>(view.mCameraCtrl)));
                     update("detached");
                     side.Hooked<bool>(0x7c3fa1, memory, static_cast<void *>(&made->window));
                     gLogReleases = true;
                     side.Hooked<void>(0x7c3f2c, memory);
                     gLogReleases = false;
                     for (const Obj *object : std::initializer_list<const Obj *>{&made->window, &made->buttons, &made->view})
                         Log(object->name + " " + N(object->refs));
                     difftest::NotCounted quiet;
                     world.watched.clear();
                     made.reset();
                 });
        }
    }
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        Both(ctx, "view deleted, flags " + N(flags), "itself", kPlain, [flags](const Side &side, ManageWorld &) {
            void *const memory = ::operator new(cTSUISimViewCtrl::kSize);
            side.Hooked<void *>(0x7c3f02, memory);
            difftest::FreeRecorder frees;
            void *const result = CallSlot<void *>(memory, 0, flags);
            frees.Stop();
            const bool freed = frees.Freed(memory);
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
        });
    }
}

DIFF_TEST(TSWinProcCameraCtrl_All, 0x7d9fc5) // and 0x7da04b, 0x7da09c, 0x7da105, 0x7da14a, 0x7da25e, 0x7da2ea, 0x7da0bb, 0x7c4c87
{
    ManageStands stands;
    // The game also runs 0x7c4c87 on a grid of another class (0x6f891b). The window's answer does not matter.
    for (bool taken : {true, false}) {
        Both(ctx, "another class's object", "handed on: 1", kPlain, [taken](const Side &side, ManageWorld &world) {
            alignas(4) uint8_t grid[0x1a0];
            std::memset(grid, 0xcd, sizeof grid);
            world.plain.gen.On<7, 1>([&grid, taken](const uint32_t *a) {
                return Log("handed on: " + N(reinterpret_cast<uint8_t *>(a[0]) == grid)), taken;
            });
            const auto attach = [&grid](cIGZWinGen *w) { return reinterpret_cast<CameraCtrl *>(grid)->AttachTo(w); };
            Log("attached " + N(side.Member<bool>(0x7c4c87, grid, attach, reinterpret_cast<cIGZWinGen *>(&world.plain.gen))));
        });
    }
    for (const auto &variant : kCameras) {
        for (bool window : {true, false}) {
            for (uint32_t flags : {0u, 1u, 2u, 3u}) {
                Both(ctx, std::string("camera, ") + variant.name, "pressed", variant.tweak,
                     [&](const Side &side, ManageWorld &world) {
                         void *const memory = ::operator new(CameraCtrl::kSize);
                         std::memset(memory, 0xcd, CameraCtrl::kSize);
                         auto *const generic = reinterpret_cast<cIGZWinGen *>(&world.plain.gen);
                         side.Member<void *>(0x7d9fc5, memory, [&](cIGZWinGen *w) -> void * { return ::new (memory) CameraCtrl(w); },
                                             window ? generic : nullptr);
                         auto *const camera = static_cast<CameraCtrl *>(memory);
                         LogCamera(camera);
                         const auto attach = [&](cIGZWinGen *w) { return camera->AttachTo(w); };
                         Log("attached to nothing " + N(side.Member<bool>(0x7c4c87, memory, attach, static_cast<cIGZWinGen *>(nullptr))));
                         if (!window) Log("attached " + N(side.Member<bool>(0x7c4c87, memory, attach, generic)));
                         LogCamera(camera);
                         for (uint32_t button : kCameraButtons) {
                             for (uint32_t held : {1u, 0u, 0x100u}) {
                                 Press(camera, world.plain, button, held);
                                 LogCamera(camera);
                                 Log("speeds " + Hex(CallSlot<float>(camera, 25)) + " " + Hex(CallSlot<float>(camera, 26)) + " " +
                                     Hex(CallSlot<float>(camera, 27)));
                                 for (bool advance : {false, true, true, true})
                                     Log("zoom " + Hex(CallSlot<float>(camera, 28, Junk(advance))));
                             }
                             Press(camera, world.plain, button, 1, 0x4321); // another command
                             LogCamera(camera);
                             camera->mTurnSpeed = camera->mZoomSpeed = 0.0f;
                         }
                         // The zoom's ends.
                         for (float speed : {-0.75f, 0.75f, 20.0f}) {
                             camera->mZoomSpeed = speed;
                             for (int i = 0; i < 3; ++i) Log("zoom " + Hex(CallSlot<float>(camera, 28, Junk(true))));
                         }
                         for (uint32_t offset : {0u, 8u}) {
                             void *const face = static_cast<uint8_t *>(memory) + offset;
                             CallSlot<uint32_t>(face, 1);
                             for (uint32_t iid : {cITSWinProcCameraCtrl::kIid, 1u, 0x5678u}) {
                                 void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                                 const bool known = CallSlot<bool>(face, 0, iid, &out);
                                 Log(X(iid) + ": " + (known ? "+" + N(static_cast<int32_t>(U(out) - U(memory))) : "no " + X(U(out))) + " " +
                                     N(CallSlot<bool>(face, 0, iid, static_cast<void **>(nullptr))));
                                 if (known) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
                             }
                         }
                         WindowMessage message{};
                         gLogReleases = true;
                         if (flags & 2) Log("detached " + N(CallSlot<bool>(camera, 7, &world.plain, &message)));
                         difftest::FreeRecorder frees;
                         void *const result = CallSlot<void *>(memory, 5, flags);
                         frees.Stop();
                         gLogReleases = false;
                         const bool freed = frees.Freed(memory);
                         Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
                         if (!freed) ::operator delete(memory);
                     });
            }
        }
    }
}

// ---- the sim editor's panels -----------------------------------------------------------------------------------------

DIFF_TEST(CASComponentList_All, 0x7c3d1e) // and 0x7c3bb4, 0x7c3c47, 0x7c3e23, 0x7c3ea2, 0x7c3ed4
{
    ManageStands stands;
    struct Panel : Obj {
        bool active;
        Win window;
        Panel(const std::string &label, uint32_t id, bool open) : Obj(label), active(open), window(label + ".window", id)
        {
            On<3, 1>([this](const uint32_t *a) { return Log(name + ".Init(" + NameOf(a[0]) + ")"), true; });
            On<6, 0>([this](const uint32_t *) { return active = true, Log(name + ".Open"), true; });
            On<7, 0>([this](const uint32_t *) { return active = false, Log(name + ".Close"), true; });
            Get<9>(active);
            On<10, 0>([this](const uint32_t *) { return U(&window); });
        }
    };
    for (uint32_t open = 0; open < 8; ++open) {
        Both(ctx, "panels, open " + N(static_cast<int32_t>(open)), "added", kPlain, [open](const Side &side, ManageWorld &world) {
            CASComponentList list; // its constructor and destructor are the vector's
            Panel *panels[4];
            for (uint32_t i = 0; i < 4; ++i) // the last one has the second one's window
                panels[i] = &world.Make<Panel>("panel" + N(static_cast<int32_t>(i)), i == 3 ? 0x71u : 0x70u + i, (open >> i & 1) != 0);
            const auto active = [&] {
                Log("active " + N(side.Member<int32_t>(0x7c3e23, &list, [&] { return list.GetActiveIndex(); })));
            };
            const auto select = [&](int32_t index) {
                Log("-- select " + N(index));
                side.Member<void>(0x7c3c47, &list, [&](int32_t i) { list.Select(i); }, index);
                active();
            };
            const auto look = [&](int32_t index) {
                Obj *const found = side.Hooked<Obj *>(0x7c3bb4, &list, index);
                Log("panel " + N(index) + " " + NameOf(U(found)) + ", window " +
                    X(side.Member<uint32_t>(0x7c3ea2, &list, [&](int32_t i) { return list.GetWindowId(i); }, index)));
            };
            active();
            look(0);
            select(0);
            for (Panel *panel : {static_cast<Panel *>(nullptr), panels[0], panels[1], panels[3], panels[2], panels[0]})
                Log("added " + N(side.Hooked<int32_t>(0x7c3d1e, &list, static_cast<void *>(panel))));
            active();
            for (int32_t index : {-1, 0, 1, 2, 3, 0x7fffffff}) look(index);
            side.Hooked<void>(0x7c3ed4, &list, static_cast<void *>(&world.lots));
            for (int32_t index : {1, 1, 2, 0, -1, 2, 3}) select(index);
        });
    }
}
