// cTSGameStateController, slice 2: Init (slot 3) and the private steps that DoMessage runs
// (src/ts/cTSGameStateControllerHelpers.cpp). DoMessage itself and the constructor are not written yet. Each case runs
// three sides on an object built from the same draw, in a world of recording fakes (tests/ts_services_fixture.h):
//   side 0: the original function on an object with the original vtables (its callees among the steps are the original's),
//   side 1: ours on an object with the original vtables,
//   side 2: ours on an object with our own vtables (Init through its slot, the steps through their adapters).
// Compared: results, every call on a fake in order with its arguments (texts, keys and messages by content, a message's
// completion message included), the object's members and containers, the fakes' counts and the blocks left live.
//
// Stood in on both sides (they have tests of their own): cTSString's constructor (0x1d0e90), GetAppOptionText (0x1d0c00),
// AddAppOption (0x1d0d10), GetOptionMask (0xb39380), cRZFile::CopyPath (0x1c0ff8), BuildNeighborhoodLotsPathFromChars
// (0xc0b29b), ApplyNeighborhoodWeather (0xc49442) and GetCurrentDeviceCached (0x18ae40).
//
// Narrowed:
// - 0xc2f1e8 and 0xc3be33: the lot's base-lot and type getters are left out of the call log. They only read, and
//   CanResetNeighborhood's original asks for the type before each comparison (0xc393b0, as in slice 1).
// - 0xc3ba30: the globals' getter of the neighbourhood manager is left out of the call log (the original asks for the
//   manager at 0xc3bd45 and does not use it).
// - 0xc37412: the image's exception handler can't run in the harness (the loader never registered the mapped image, as in
//   tests/gz_guarded_loaders.cpp), so where the object table can't be read, side 0 makes the calls of the handler's block
//   (0xc37439..0xc37492) itself.
// - 0xc2f421: a reply is always given when the neighbourhood is dropped (the original derefs it on the way to the next load).
// - 0xc365da, 0xc36173 and 0xc36489: a reply is given wherever the original writes to it unchecked.
// - 0xc3705e: flag 0x400 is cleared when mCurrentLot is null (0xc3718a..0xc3718e passes mCurrentLot to
//   RestoreTutorialLot 0xc39b9d, which dereferences it unchecked).

#include "ts_game_state_controller_fixture.h"

DIFF_TEST(GameStateController_Init, 0xc39427)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_Init", 60, [](const Case &t) {
        using Fn = bool(__thiscall *)(void *);
        const Fn fn = t.Function<Fn>(0xc39427, const_cast<void *>(gsc_tables::OwnSlot(0, 3)));
        for (uint32_t i = 0, n = t.rng() % 4; i < n; ++i) t.c.mMessageIds.insert(uint32_t(t.rng() % 100));
        const bool again = t.rng() % 3 == 0;
        Ev(fn(&t.c));
        if (again) Ev(fn(&t.c)); // what is there already is kept
        const auto made = [](const void *controller) {
            Ev(Norm(P(controller)));
            Ev(vtpair::ToGame(vtpair::WordAt(controller, 0)));
        };
        made(t.c.mStartupController.Get());
        made(t.c.mLoadLotController.Get());
        made(t.c.mSaveLotController.Get());
        made(t.c.mLoadNeighborhoodController.Get());
        made(t.c.mSaveNeighborhoodController.Get());
        t.c.mStartupController = nullptr;
        t.c.mLoadLotController = nullptr;
        t.c.mSaveLotController = nullptr;
        t.c.mLoadNeighborhoodController = nullptr;
        t.c.mSaveNeighborhoodController = nullptr;
    });
}

DIFF_TEST(GameStateController_SendNotification, 0xc37341)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_SendNotification", 60, [](const Case &t) {
        const uint32_t type = t.rng() % 4 ? t.rng() : 0;
        const uint32_t data = t.rng();
        const uint32_t flag = DrawBool(t.rng);
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(0xc37341, &A::SendNotification)(&t.c, type, data,
                                                                                                             flag);
    });
}

DIFF_TEST(GameStateController_PostQuitRequest, 0xc3981f)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_PostQuitRequest", 20, [](const Case &t) {
        t.Function<void(__thiscall *)(void *, uint32_t)>(0xc3981f, &A::PostQuitRequest)(&t.c, t.rng());
    });
}

DIFF_TEST(GameStateController_TryQuit, 0xc39b53)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_TryQuit", 120, [](const Case &t) {
        if (t.rng() % 4 == 0) Empty(kWindowsCell);
        Ev(t.Function<bool(__thiscall *)(void *)>(0xc39b53, &A::TryQuit)(&t.c));
    });
}

DIFF_TEST(GameStateController_ShowBusyWarning, 0xc397bc)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_ShowBusyWarning", 4,
        [](const Case &t) { t.Function<void(__cdecl *)()>(0xc397bc, &Controller::ShowBusyWarning)(); });
}

DIFF_TEST(GameStateController_PostStart, 0xc3a7a2)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_PostStart", 40, [](const Case &t) {
        const cRZString name(t.rng() % 2 ? "N001" : "a neighborhood name that needs a block of its own");
        const uint32_t flags = t.rng();
        const uint32_t notify = t.rng();
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, const cIGZString *)>(0xc3a7a2, &A::PostStart)(&t.c, flags,
                                                                                                                notify, &name);
    });
}

DIFF_TEST(GameStateController_ChooseStartingNeighborhood, 0xc31969)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_ChooseStartingNeighborhood", 400, [](const Case &t) {
        constexpr const char *kNames[] = {"", "", "N002", "a neighborhood name that needs a block of its own"};
        const cRZString name(kNames[t.rng() % 4]);
        cRZString out("what was in the string before the call was made");
        const uint32_t missing = t.rng() % 8;
        uint32_t flags = t.rng();
        t.Function<void(__thiscall *)(void *, const cIGZString *, cRZString *, uint32_t *)>(
            0xc31969, &A::ChooseStartingNeighborhood)(&t.c, missing >= 6 ? nullptr : &name, missing == 0 ? nullptr : &out,
                                                      missing == 1 ? nullptr : &flags);
        LogString(&out);
        Ev(flags);
    });
}

DIFF_TEST(GameStateController_RestoreMode, 0xc3a3c4)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_RestoreMode", 20,
        [](const Case &t) { t.Function<void(__thiscall *)(void *)>(0xc3a3c4, &A::RestoreMode)(&t.c); });
}

DIFF_TEST(GameStateController_ClearLotTransition, 0xc3615d)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_ClearLotTransition", 20,
        [](const Case &t) { t.Function<void(__thiscall *)(void *)>(0xc3615d, &A::ClearLotTransition)(&t.c); });
}

DIFF_TEST(GameStateController_AskBeforeLeaving, 0xc2f1e8)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_AskBeforeLeaving", 1200, [](const Case &t) {
        gWorld.quietLotType = true;
        const uint32_t flags = DrawFlags(t.rng);
        uint32_t out = t.rng();
        Ev(t.Function<bool(__thiscall *)(void *, uint32_t, uint32_t *)>(0xc2f1e8, &A::AskBeforeLeaving)(&t.c, flags, &out));
        Ev(out);
    });
}

DIFF_TEST(GameStateController_Quit, 0xc3be33)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_Quit", 1500, [](const Case &t) {
        gWorld.quietLotType = true;
        t.Function<void(__thiscall *)(void *, uint32_t)>(0xc3be33, &A::Quit)(&t.c, DrawFlags(t.rng));
    });
}

DIFF_TEST(GameStateController_GoToNeighborhoodChooser, 0xc3c09f)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_GoToNeighborhoodChooser", 600, [](const Case &t) {
        t.Function<void(__thiscall *)(void *, uint32_t)>(0xc3c09f, &A::GoToNeighborhoodChooser)(&t.c, DrawFlags(t.rng));
    });
}

DIFF_TEST(GameStateController_GoToNeighborhood, 0xc3ba30)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_GoToNeighborhood", 1200, [](const Case &t) {
        gWorld.quietManager = true;
        const cRZString name(t.rng() % 2 ? "" : "N003");
        void *const info = t.rng() % 4 ? &F(kNbh + t.rng() % 3) : nullptr;
        const uint32_t flags = DrawFlags(t.rng);
        t.Function<void(__thiscall *)(void *, uint32_t, void *, const cIGZString *)>(0xc3ba30, &A::GoToNeighborhood)(
            &t.c, flags, info, t.rng() % 4 ? &name : nullptr);
    });
}

DIFF_TEST(GameStateController_ShutDownGame, 0xc3a866)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_ShutDownGame", 600, [](const Case &t) {
        if (t.rng() % 16 == 0) Empty(svcfx::kAppCell);
        t.Function<void(__thiscall *)(void *)>(0xc3a866, &A::ShutDownGame)(&t.c);
    });
}

DIFF_TEST(GameStateController_TemplateFilter, 0xc2ebbe)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_TemplateFilter", 200, [](const Case &t) {
        if (t.rng() % 6 == 0) t.c.mNeighborhoodInfo = nullptr;
        if (t.rng() % 6 == 0) Empty(kControllerCell);
        alignas(4) uint8_t storage[sizeof(cTSTemplatesToInstallFilter)];
        std::memset(storage, 0x5a, sizeof(storage));
        using Fn = cTSTemplatesToInstallFilter *(__thiscall *)(void *);
        cTSTemplatesToInstallFilter *const filter = t.Function<Fn>(0xc2ebbe, &A::ConstructFilter)(storage);
        Ev(static_cast<void *>(filter) == storage);
        LogFilter(*filter);
        filter->cTSTemplatesToInstallFilter::~cTSTemplatesToInstallFilter();
    });
}

DIFF_TEST(GameStateController_StartNextTemplate, 0xc2ee7a)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_StartNextTemplate", 500, [](const Case &t) {
        gWorld.globals[8] = &F(kNbhManager);
        if (t.rng() % 6 == 0) Empty(kUIServicesCell);
        for (uint32_t i = 0, n = t.rng() % 3; i < n; ++i) t.c.mLinkedObjects.PushBack(&F(kOtherNbh + t.rng() % 2));
        for (uint32_t i = 0, n = 1 + t.rng() % 3; i < n; ++i) t.c.mItems.PushBack(&F(kItemSpecification));
        Ev(t.Function<bool(__thiscall *)(void *)>(0xc2ee7a, &A::StartNextTemplate)(&t.c));
    });
}

DIFF_TEST(GameStateController_EnterNeighborhood, 0xc3671c)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_EnterNeighborhood", 500, [](const Case &t) {
        gWorld.globals[6] = &F(kNeighborhood);
        gWorld.globals[8] = &F(kNbhManager);
        gWorld.globals[9] = &F(kFamilies);
        t.c.mItems.PushBack(&F(kItemSpecification));
        const uint32_t fromLot = DrawBool(t.rng);
        const uint32_t notify = DrawBool(t.rng);
        const uint32_t skipTemplates = DrawBool(t.rng);
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(0xc3671c, &A::EnterNeighborhood)(
            &t.c, fromLot, notify, skipTemplates);
    });
}

DIFF_TEST(GameStateController_LeaveNeighborhood, 0xc37230)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_LeaveNeighborhood", 10,
        [](const Case &t) { t.Function<void(__thiscall *)(void *)>(0xc37230, &A::LeaveNeighborhood)(&t.c); });
}

DIFF_TEST(GameStateController_PostSaveNeighborhood, 0xc3a44a)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_PostSaveNeighborhood", 200, [](const Case &t) {
        if (t.rng() % 5 == 0) Empty(kToolbarCell);
        if (t.rng() % 5 == 0) t.c.mNeighborhoodInfo = nullptr;
        const Reply completion;
        const uint32_t flags = t.rng();
        const uint32_t notify = t.rng() % 3 ? t.rng() : 0;
        t.Function<void(__thiscall *)(void *, uint32_t, void *, uint32_t)>(0xc3a44a, &A::PostSaveNeighborhood)(
            &t.c, flags, t.rng() % 3 ? completion.Get() : nullptr, notify);
    });
}

DIFF_TEST(GameStateController_FinishNeighborhoodSave, 0xc2f421)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_FinishNeighborhoodSave", 800, [](const Case &t) {
        gWorld.globals[6] = &F(kNeighborhood);
        gWorld.globals[24] = &F(kDefinitions);
        const Reply reply;
        const uint32_t flags = DrawFlags(t.rng);
        const bool hasSucceeded = t.rng() % 6 != 0;
        const bool keepsLoaded = t.rng() % 2;
        const uint32_t succeeded = Junk(t.rng, hasSucceeded);
        const uint32_t keepLoaded = Junk(t.rng, keepsLoaded);
        void *const given = (!hasSucceeded || keepsLoaded) && t.rng() % 6 == 0 ? nullptr : reply.Get();
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *)>(0xc2f421, &A::FinishNeighborhoodSave)(
            &t.c, flags, succeeded, keepLoaded, given);
    });
}

DIFF_TEST(GameStateController_UnloadNeighborhood, 0xc3c26c)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_UnloadNeighborhood", 800, [](const Case &t) {
        gWorld.globals[6] = &F(kNeighborhood);
        gWorld.globals[24] = &F(kDefinitions);
        if (t.rng() % 5 == 0) t.c.mNeighborhoodInfo = nullptr;
        t.Function<void(__thiscall *)(void *, uint32_t)>(0xc3c26c, &A::UnloadNeighborhood)(&t.c, t.rng() % 5);
    });
}

DIFF_TEST(GameStateController_RemoveUnownedApartments, 0xc3c6d6)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_RemoveUnownedApartments", 200, [](const Case &t) {
        gWorld.globals[6] = &F(kNeighborhood);
        gWorld.globals[9] = &F(kFamilies);
        t.Function<void(__thiscall *)(void *)>(0xc3c6d6, &A::RemoveUnownedApartments)(&t.c);
    });
}

DIFF_TEST(GameStateController_LoadLotByName, 0xc36489)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_LoadLotByName", 800, [](const Case &t) {
        constexpr const char *kNames[] = {"CAS!", "yacas!", "CAS", "a lot's name that needs a block of its own"};
        const cRZString name(kNames[t.rng() % 4]);
        const Reply reply;
        const uint32_t flags = DrawFlags(t.rng);
        const uint32_t notify = DrawBool(t.rng);
        const uint32_t data2 = t.rng();
        const uint32_t data3 = t.rng() % 3;
        using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, const cIGZString *, uint32_t, uint32_t, void *);
        Ev(t.Function<Fn>(0xc36489, &A::LoadLotByName)(&t.c, flags, notify, t.rng() % 8 ? &name : nullptr, data2, data3,
                                                       reply.Get()));
    });
}

DIFF_TEST(GameStateController_LoadLot, 0xc36173)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_LoadLot", 500, [](const Case &t) {
        if (t.rng() % 6 == 0) Empty(kCatalogCell);
        if (t.rng() % 6 == 0) Empty(svcfx::kPersistCell);
        void *const lot = t.rng() % 6 ? DrawLot(t.rng) : nullptr;
        const Reply reply;
        const uint32_t flags = DrawFlags(t.rng);
        const uint32_t notify = DrawBool(t.rng);
        const uint32_t data2 = t.rng();
        const uint32_t data3 = t.rng();
        void *const given = lot && t.rng() % 6 == 0 ? nullptr : reply.Get();
        using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
        Ev(t.Function<Fn>(0xc36173, &A::LoadLot)(&t.c, flags, notify, lot, data2, data3, given));
    });
}

DIFF_TEST(GameStateController_AnswerSaveChoice, 0xc365da)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_AnswerSaveChoice", 200, [](const Case &t) {
        const Reply reply;
        const uint32_t flags = DrawFlags(t.rng);
        const bool goesOn = t.rng() % 3 != 0;
        const bool saves = t.rng() % 2;
        const uint32_t proceed = Junk(t.rng, goesOn);
        const uint32_t save = Junk(t.rng, saves);
        void *const given = !(goesOn && saves) && t.rng() % 4 == 0 ? nullptr : reply.Get();
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *)>(0xc365da, &A::AnswerSaveChoice)(
            &t.c, flags, proceed, save, given);
    });
}

DIFF_TEST(GameStateController_LeaveLot, 0xc36ccd)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_LeaveLot", 400, [](const Case &t) {
        const Reply completion;
        const uint32_t flags = DrawFlags(t.rng);
        const uint32_t notify = t.rng() % 3 ? t.rng() : 0;
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, void *)>(0xc36ccd, &A::LeaveLot)(&t.c, flags, notify,
                                                                                                   completion.Get());
    });
}

DIFF_TEST(GameStateController_FinishLeavingLot, 0xc3705e)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_FinishLeavingLot", 600, [](const Case &t) {
        uint32_t flags = DrawFlags(t.rng);
        if (t.rng() % 6 == 0) Empty(kCatalogCell);
        if (t.rng() % 6 == 0) {
            t.c.mCurrentLot = nullptr;
            flags &= ~0x400u; // the tutorial's lot is read there
        }
        const Reply reply;
        const bool hasSucceeded = t.rng() % 6 != 0;
        const uint32_t succeeded = Junk(t.rng, hasSucceeded);
        t.Function<void(__thiscall *)(void *, uint32_t, uint32_t, void *)>(0xc3705e, &A::FinishLeavingLot)(
            &t.c, flags, succeeded, t.rng() % 5 ? reply.Get() : nullptr);
    });
}

DIFF_TEST(GameStateController_EvictFamily, 0xc369e8)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_EvictFamily", 600, [](const Case &t) {
        gWorld.globals[9] = &F(kFamilies);
        if (t.rng() % 4) t.c.mModeId = t.rng() % 2 ? Controller::kModeLot : Controller::kModeNeighborhood;
        void *const lot = t.rng() % 8 ? DrawLot(t.rng) : nullptr;
        const uint32_t unused = t.rng();
        // GetApartmentDeposit asks the neighbourhood the globals hold.
        Ev(t.Function<bool(__thiscall *)(void *, uint32_t, void *)>(0xc369e8, &A::EvictFamily)(&t.c, unused, lot));
    });
}

DIFF_TEST(GameStateController_MoveFamilyOut, 0xc36b98)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_MoveFamilyOut", 800, [](const Case &t) {
        const uint32_t missing = t.rng() % 16;
        gWorld.globals[6] = &F(kNeighborhood);
        Ev(t.Function<bool(__thiscall *)(void *, void *, void *, void *)>(0xc36b98, &A::MoveFamilyOut)(
            &t.c, missing == 0 ? nullptr : &F(kFamilies), missing == 1 ? nullptr : &F(kNeighborhood),
            missing == 2 ? nullptr : &F(kLot)));
    });
}

DIFF_TEST(GameStateController_ApartmentDeposit, 0xc374b1)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_ApartmentDeposit", 200, [](const Case &t) {
        gWorld.globals[6] = &F(kNeighborhood);
        const int32_t number = int32_t(t.rng());
        Ev(uint32_t(t.Function<int32_t(__thiscall *)(void *, int32_t)>(0xc374b1, &A::GetApartmentDeposit)(&t.c, number)));
    });
}

DIFF_TEST(GameStateController_AddLotToCatalog, 0xc3a53f)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_AddLotToCatalog", 60, [](const Case &t) {
        Ev(t.Function<bool(__thiscall *)(void *, void *)>(0xc3a53f, &A::AddLotToCatalog)(&t.c, DrawLot(t.rng)));
    });
}

DIFF_TEST(GameStateController_RestoreTutorialLot, 0xc39b9d)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_RestoreTutorialLot", 100, [](const Case &t) {
        if (t.rng() % 6 == 0) t.c.mNeighborhoodInfo = nullptr;
        t.Function<void(__thiscall *)(void *, void *)>(0xc39b9d, &A::RestoreTutorialLot)(&t.c, DrawLot(t.rng));
    });
}

DIFF_TEST(GameStateController_DeleteAllObjects, 0xc37412)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_DeleteAllObjects", 60, [](const Case &t) {
        const bool faults = t.rng() % 2;
        if (faults && t.side == 0) {
            FakeAs<cITSGlobals>(kGlobals)->GetObjectTable();
            const cGZPersistResourceKey key{0x1c4a276c, 0x1c0532fa, 0xff97f5cd, 0x84e9979b};
            cIGZPersistDBSegment *segment;
            const auto resources = [] {
                return static_cast<cIGZPersistResourceManager *>(FakeAs<cITSPersistSystem>(kPersist)->GetResourceManager());
            };
            if (!resources()->FindSegmentWithKey(key, &segment)) return;
            resources()->RemoveSegment(segment);
            segment->Release();
            return;
        }
        gWorld.faults = faults;
        t.Function<void(__thiscall *)(void *)>(0xc37412, &A::DeleteAllObjects)(&t.c);
    });
}

DIFF_TEST(GameStateController_FindObjectTable, 0xc2e5d0)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_FindObjectTable", 20, [](const Case &t) {
        void *out = &t.c;
        Ev(t.Function<uint32_t(__cdecl *)(void **)>(0xc2e5d0, &Controller::FindObjectTable)(&out));
        Ev(Norm(P(out)));
    });
}

DIFF_TEST(GameStateController_CollectSegments, 0xc48ea0)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_CollectSegments", 1500, [](const Case &t) {
        const uint32_t missing = t.rng() % 12;
        if (missing == 0) Empty(svcfx::kAppCell);
        if (missing == 1) Empty(kControllerCell);
        OwnedRefVector segments;
        for (uint32_t i = 0, n = t.rng() % 3; i < n; ++i) segments.PushBack(&F(kSegment0 + t.rng() % 4));
        const int32_t category = int32_t(t.rng() % 3);
        void *const lot = t.rng() % 4 ? DrawLot(t.rng) : nullptr;
        void *const info = &F(kNbh + t.rng() % 3);
        t.Function<void(__cdecl *)(void *, void *, int32_t, void *, void *)>(0xc48ea0, &Controller::CollectSegments)(
            &F(kPersist), &segments, category, lot, info);
        LogVector(&segments);
    });
}

namespace gsc_steps_test {

using WriteFn = void(__cdecl *)(void *, void *);

void RunWrite(difftest::Context &ctx, const char *what, uint32_t rva, void(__cdecl *ours)(cITSLotInfo *, cITSNeighborhoodInfo *))
{
    Run(ctx, what, 300, [rva, ours](const Case &t) {
        if (t.rng() % 6 == 0) Empty(svcfx::kPersistCell);
        void *const lot = t.rng() % 4 ? DrawLot(t.rng) : nullptr;
        t.Function<WriteFn>(rva, ours)(lot, &F(kNbh + t.rng() % 3));
    });
}

} // namespace gsc_steps_test

DIFF_TEST(GameStateController_CommitSegmentsWithBackup, 0xc49151)
{
    using namespace gsc_steps_test;
    RunWrite(ctx, "GameStateController_CommitSegmentsWithBackup", 0xc49151, &Controller::CommitSegmentsWithBackup);
}

DIFF_TEST(GameStateController_CommitSegments, 0xc491e4)
{
    using namespace gsc_steps_test;
    RunWrite(ctx, "GameStateController_CommitSegments", 0xc491e4, &Controller::CommitSegments);
}

DIFF_TEST(GameStateController_FlushSegments, 0xc49278)
{
    using namespace gsc_steps_test;
    RunWrite(ctx, "GameStateController_FlushSegments", 0xc49278, &Controller::FlushSegments);
}
