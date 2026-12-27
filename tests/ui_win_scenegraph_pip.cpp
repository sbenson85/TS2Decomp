// Differential tests for cTSWinSceneGraphPIP (0x114 bytes, vtables 0xde4474, +0xf8 0xde472c), the control that shows a second
// view of the scene in a window. docs/subsystems/ui-game.md, "The picture-in-picture view".
//
// Each scenario runs on an object the original built and on ours, each called through its own vtables; the logs hold every
// call with an effect and, after each step, all the control holds. The viewer node, the scene and the services that are told of
// the camera are fakes; the window itself is real.
//
// Narrowings:
//   - 0x62a72d uses the viewer (0x62a7c5) without asking whether the COM made one, and so does 0x62abda (0x62abef): a COM without the
//     class is not tried.
//   - 0x62aafe (0x62ab1a) does not check for a null `ppv`: not tried with its own interface.
//
// fakes: cIViewerRefNode, cISceneNode, cITSEffectsManager, cITSSGSystem, cISceneManager, cIGZDrawContext
#include "ui_winproc_neighborhood_fx.h"

#include "fuzz_helpers.h"
#include "ui/cTSWinSceneGraphPIP.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace vacdlg {
inline const ClassFacts kSceneGraphPIP{0x114,
                                       0x62a72d,
                                       0x62a7ea,
                                       {{0, cTSWinSceneGraphPIP::kOriginalVTable, 173},
                                        {0xf8, cTSWinSceneGraphPIP::kOriginalViewVTable, 11}}};
template <> inline const ClassFacts &FactsOf<cTSWinSceneGraphPIP>() { return kSceneGraphPIP; }
} // namespace vacdlg

using namespace hoodfx;

namespace {

using View = cTSWinSceneGraphPIP;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinSceneGraphPIP+0", View::kOriginalVTable, &View::OwnVTable},
    {"cTSWinSceneGraphPIP+f8", View::kOriginalViewVTable, &View::OwnViewVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0xf8;
constexpr uint32_t kSlotActivate = 4, kSlotTeardown = 5, kSlotSetArea = 64, kSlotDraw = 101, kSlotDelete = 170;
enum FaceSlot : unsigned {
    kAsIGZWin = 3,
    kGetFieldOfView,
    kHasNoTarget,
    kGetCamera,
    kSetFlags,
    kSetTarget,
    kUpdateCamera,
    kSetCameraOffset,
};

std::string Words(const uint32_t *words, int count)
{
    std::string line;
    for (int i = 0; i < count; ++i) line += (i ? "," : "") + X(words[i]);
    return line;
}

struct ViewWorld : HoodWorld {
    Obj context{"context"}, effects{"effects"}, sceneSystem{"sceneSystem"}, sceneManager{"sceneManager"},
        imposters{"imposters"}, occupants{"occupants"}, mainViewer{"mainViewer"}, mainCamera{"mainCamera"},
        scenes[2] = {Obj("scene0"), Obj("scene1")};
    Obj *impostersObj = &imposters, *occupantsObj = &occupants, *mainCameraObj = &mainCamera, *mainViewerObj = &mainViewer;
    Win parent{"parent", 0x71};
    int cameras = 0;
    uint32_t targetSize[3] = {1024, 768, 0x3f800000};

    explicit ViewWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        difftest::NotCounted quiet;
        cells.Set(0x10f51ac, &winMgr);
        cells.Set(0x10cc458, &sceneSystem);
        cells.Set(kEffectsCell, &effects);
        const auto note = [](const char *what) {
            return [what](const uint32_t *) { return Log("winMgr." + std::string(what)), Bool(true); };
        };
        winMgr.On<18, 1>(note("RegisterWindow"));
        winMgr.On<19, 1>(note("UnregisterWindow"));
        winMgr.On<20, 1>(note("OnWindowRemoved"));
        winMgr.On<25, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<37, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<39, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<52, 1>([](const uint32_t *a) { // a screen twice as wide, three times as high, and moved
            auto *const r = reinterpret_cast<int32_t *>(a[0]);
            r[0] = 2 * r[0] + 1, r[1] = 3 * r[1] + 2, r[2] = 2 * r[2] + 3, r[3] = 3 * r[3] + 5;
            return 0u;
        });
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]) + " as " + X(a[1]));
            Obj &camera = MakeCamera();
            ++camera.refs;
            return Put(a[2], &camera), Bool(true);
        });
        context.On<43, 0>([](const uint32_t *) { return Log("context.BeginBatch"), 0u; });
        context.On<44, 0>([](const uint32_t *) { return Log("context.EndBatch"), 0u; });
        effects.On<40, 1>([this](const uint32_t *a) { return Log("effects.SetCamera(" + NameOf(a[0]) + ")"), Told(a[0]); });
        effects.On<41, 1>([this](const uint32_t *a) {
            return Log("effects.SetCameraAndRefresh(" + NameOf(a[0]) + ")"), Told(a[0]);
        });
        effects.GetObj<43>(mainCameraObj);
        static Obj *managerPtr;
        managerPtr = &sceneManager;
        sceneSystem.GetObj<33>(managerPtr);
        sceneSystem.GetObj<41>(occupantsObj);
        sceneSystem.GetObj<43>(impostersObj);
        sceneManager.GetObj<18>(mainViewerObj);
        imposters.On<9, 1>([](const uint32_t *a) { return Log("imposters.Update(" + NameOf(a[0]) + ")"), 0u; });
        occupants.On<11, 1>([](const uint32_t *a) { return Log("occupants.UpdateFade(" + NameOf(a[0]) + ")"), 0u; });
        for (Obj &scene : scenes) {
            scene.On<45, 1>([&scene](const uint32_t *a) { return Log(scene.name + ".AddChild(" + NameOf(a[0]) + ")"), 0u; });
            scene.On<46, 1>([&scene](const uint32_t *a) { return Log(scene.name + ".RemoveChild(" + NameOf(a[0]) + ")"), 0u; });
        }
        Add(parent), parent.flags = 1;
        parent.On<104, 0>([](const uint32_t *) { return Log("parent.SetNeedsRedraw"), 0u; });
        for (Obj *object : {&context, &effects, &sceneSystem, &sceneManager, &imposters, &occupants, &mainViewer, &mainCamera,
                            &scenes[0], &scenes[1], &winMgr})
            watched.push_back(object);
        gLog.clear();
    }
    static constexpr uint32_t kEffectsCell = 0x10faf84;
    uint32_t Told(uint32_t camera) // the effects keep what they are told of, and let go of the last one
    {
        mainCameraObj = reinterpret_cast<Obj *>(camera);
        return 0;
    }
    Obj &MakeCamera()
    {
        difftest::NotCounted quiet;
        Obj &camera = Make<Obj>("camera" + N(++cameras));
        const auto log = [&camera](const char *what, int count) {
            return [&camera, what, count](const uint32_t *a) {
                return Log(camera.name + "." + what + "(" + Words(a, count) + ")"), 0u;
            };
        };
        camera.On<97, 1>(log("SetRenderType", 1));
        camera.On<110, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), targetSize, sizeof targetSize);
            return a[0];
        });
        camera.On<123, 0>(log("Render", 0));
        camera.On<124, 1>(log("ResizeEntries", 1));
        camera.On<125, 2>([&camera](const uint32_t *a) {
            return Log(camera.name + ".SetEntryPlacement(" + N(a[0]) + "; " + Words(reinterpret_cast<const uint32_t *>(a[1]), 7) + ")"),
                   0u;
        });
        camera.On<128, 5>(log("SetViewport", 5));
        camera.On<132, 2>(log("SetPerspective", 2));
        camera.On<134, 3>(log("SetNearFar", 3));
        return camera;
    }
};

void LogView(View &view)
{
    uint32_t numbers[4];
    std::memcpy(numbers, &view.mViewFlags, sizeof numbers);
    Log("shows " + NameOf(U(view.mTarget.Get())) + " through " + NameOf(U(view.mCamera.Get())) + ", " + Words(numbers, 4) +
        ", flags " + X(view.mFlags) + (view.mNeedsRedraw ? ", redraws" : "") + ", refs " +
        N(static_cast<int32_t>(view.mRefCount)) + ", at " + N(view.mArea[0]) + "," + N(view.mArea[1]) + "," + N(view.mArea[2]) +
        "," + N(view.mArea[3]) + ", screen " + Words(reinterpret_cast<const uint32_t *>(view.mScreenArea), 4) + ", local " + N(view.mLocalArea[2]) + "x" + N(view.mLocalArea[3]));
}
template <class R, class... A> R OnFace(Subject<View> &view, unsigned slot, A... a) { return view.CallFace<R>(kFace, slot, a...); }

float RandomFloat(std::mt19937 &rng) { return static_cast<float>(static_cast<int32_t>(rng())) / 16777216.0f; }

} // namespace

DIFF_TEST(TSWinSceneGraphPIP_Lifetime, 0x62a86b) // and 0x62a72d, 0x62a7ea, 0x62a849, 0x62aafe, 0x62aae6, 0x62acdd
{
    HoodStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        ViewWorld world(ctx);
        gLog.clear();
        const auto create = route == Route::kOriginal ? ctx.Original<uint8_t *(__cdecl *)()>(0x62a86b)
                                                      : reinterpret_cast<uint8_t *(__cdecl *)()>(&View::Create);
        for (int way = 0; way < 6; ++way) {
            difftest::AllocationCounter counter;
            uint8_t *const face = create();
            uint8_t *const object = face - kFace;
            auto &view = *reinterpret_cast<View *>(object);
            Log(N(static_cast<int32_t>(_msize(object))) + " bytes");
            LogView(view);
            for (uint8_t *from : {object, face}) {
                for (uint32_t iid : {1u, 0x22ba0121u, cITSWinSceneGraphPIP::kIid, cITSWinSceneGraphPIP::kIid + 1, 0x999u}) {
                    void *out = nullptr;
                    const bool known = CallSlot<bool>(from, 0, iid, &out);
                    Log(X(iid) + (known ? " is at " + N(static_cast<int32_t>(U(out) - U(object))) : " unknown") + ", refs " +
                        N(static_cast<int32_t>(view.mRefCount)));
                }
                Log("one more " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 1))));
                Log("one less " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 2))));
            }
            Log("window at " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, kAsIGZWin) - U(object))));
            if (way & 1) {
                Log("activated " + N(CallSlot<bool>(object, kSlotActivate)) + ", flags " + X(view.mFlags));
                Log("again " + N(CallSlot<bool>(object, kSlotActivate)));
            }
            if (way != 2) CallSlot<void>(face, kSetTarget, &world.scenes[0]);
            if (way >= 4) view.mCamera = nullptr;
            if (way != 3) {
                Log("torn down " + N(CallSlot<bool>(object, kSlotTeardown)));
                LogView(view);
            }
            gLogReleases = true;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (way < 2) {
                    view.mRefCount = 1;
                    CallSlot<uint32_t>(face, 2);
                } else {
                    const uint32_t flags = way == 2 ? 0u : 1u;
                    Log("deleted " + N(CallSlot<uint8_t *>(object, kSlotDelete, flags) == object));
                }
                frees.Stop();
                freed = frees.Freed(object);
            }
            gLogReleases = false;
            Log(freed ? "freed" : "kept");
            if (!freed) ::operator delete(object);
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left, way " + N(way));
        }
        world.LogReferences();
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "view lifetime", original, gLog);
    }
}

// Random views: scenes that come and go, areas, cameras and frames.
DIFF_TEST(TSWinSceneGraphPIP_Views, 0x62a8b4) // and 0x62ab87, 0x62abda, 0x62ab50, 0x62ab69, 0x54dd20, 0x5c6af5, 0x2a3870
{
    HoodStands stands;
    uint64_t rendered = 0, blank = 0, placed = 0, areas = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        CompareSides<View, ViewWorld>(ctx, "view, seed " + std::to_string(seed), "camera1.ResizeEntries(0x1)", [&](ViewWorld &world) {
            std::mt19937 rng(seed);
            constexpr uint32_t kSizes[] = {1, 640, 1024, 1920, 0x7fffffff, 0x80000001, 0xffffffff};
            for (int i = 0; i < 2; ++i) world.targetSize[i] = kSizes[rng() % std::size(kSizes)];
            if (rng() % 4 == 0) world.impostersObj = nullptr;
            if (rng() % 4 == 0) world.occupantsObj = nullptr;
            if (rng() % 4 == 0) world.mainCameraObj = nullptr;
            if (rng() % 4 == 0) world.mainViewerObj = nullptr;
        }, [&](Subject<View> &view, ViewWorld &world) {
            std::mt19937 rng(seed + 1);
            view->mDrawContext = world.context.As<cIGZDrawContext>();
            view->mParent = world.parent.As<ifaces::cIGZWin>();
            for (int step = 0; step < 16; ++step) {
                view->mNeedsRedraw = false;
                switch (rng() % 9) {
                case 0: {
                    const uint32_t which = rng() % 3;
                    OnFace<void>(view, kSetTarget, which < 2 ? &world.scenes[which] : nullptr);
                    break;
                }
                case 1: {
                    int32_t area[4];
                    for (int i = 0; i < 4; ++i) area[i] = static_cast<int32_t>(rng() % 3 ? rng() % 900 : view->mArea[i]);
                    if (rng() % 3 == 0) std::memcpy(area, view->mArea, sizeof area);
                    view->mParent = nullptr; // the parent's areas are not wanted
                    view.Call<void>(kSlotSetArea, area[0], area[1], area[2], area[3]);
                    view->mParent = world.parent.As<ifaces::cIGZWin>();
                    ++areas;
                    break;
                }
                case 2: {
                    const uint32_t mask = rng() % 4, on = Junk(rng() % 2 != 0);
                    OnFace<void>(view, kSetFlags, mask, on);
                    break;
                }
                case 3: {
                    const float nearClip = RandomFloat(rng), farClip = RandomFloat(rng);
                    OnFace<void>(view, kSetCameraOffset, nearClip, farClip);
                    break;
                }
                case 4:
                case 5: {
                    float place[7], point[3];
                    for (float &number : place) number = RandomFloat(rng) / 128.0f;
                    for (float &number : point) number = RandomFloat(rng);
                    const float distance = RandomFloat(rng);
                    view->mFieldOfView = RandomFloat(rng);
                    OnFace<void>(view, kUpdateCamera, static_cast<const void *>(place), static_cast<const void *>(point), distance);
                    ++placed;
                    break;
                }
                case 6: {
                    if (rng() % 8 == 0) view->mCamera = nullptr, OnFace<void>(view, kSetTarget, &world.scenes[1]);
                    Log("camera " + NameOf(OnFace<uint32_t>(view, kGetCamera)) + ", no target " +
                        N(OnFace<bool>(view, kHasNoTarget)));
                    const float fieldOfView = OnFace<float>(view, kGetFieldOfView);
                    uint32_t bits;
                    std::memcpy(&bits, &fieldOfView, sizeof bits);
                    Log("field of view " + X(bits));
                    if (!view->mCamera) view->mCamera = world.MakeCamera().As<nGZSceneGraph::cIViewerRefNode>();
                    break;
                }
                default:
                    (view->mCamera && view->mTarget ? rendered : blank) += 1;
                    for (int32_t &edge : view->mScreenArea) edge = static_cast<int32_t>(rng() % 3000) - 500;
                    Log("drawn " + N(view.Call<bool>(kSlotDraw)));
                }
                LogView(*view.get());
            }
            view->mParent = nullptr;
        });
    }
    fuzz::RequireOccurred(ctx, "a scene was drawn", rendered, 400);
    fuzz::RequireOccurred(ctx, "there was nothing to draw", blank, 200);
    fuzz::RequireOccurred(ctx, "the camera was placed", placed, 800);
    fuzz::RequireOccurred(ctx, "the area was set", areas, 400);
}
