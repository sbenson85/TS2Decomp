// Differential tests for cTSWinPersonHead (src/ui/cTSWinPersonHead.h, 0x1e0 bytes) and the brush of its round window
// (lanes 261220n and 261226s). tests/ui_sim_dialog_fx.h says how a case runs: a head of each side, made by its own
// constructor, is entered through its own vtables, so everything it calls on itself is its side's too. The scene's object is
// the head's +0xc: the window face's count is at +4 of that, where Scene::Dump reads it.
// cTSWinPersonHead::SetArea (0x5c2af8) has its test in tests/ui_win_scene_db_shape.cpp.
//
// What cTSWinSceneDBShape does of its own is tested there and stood in here, on both sides; the last test runs it for real.
//
// Narrowings:
//   - 0x5c224f cTSWinPersonHead: DEVIATION(init): the original's constructors (the base's called at 0x5c2262) leave
//     mNeedsUpdate, mLastTickMs, the smoothed values' first word and the base's bounds and rectangles as the memory was, ours
//     zero them: Settle sets them on both sides.
//   - 0x5c2de9 SetPersonHead: clothes without parts of their own are only worn by a person with a definition, as every person
//     in the game has one: 0x5c30a8 reads it unchecked.

#include "ui_sim_dialog_fx.h"

#include "cas/cTSSimOutfitData.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cITSPerson.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSPersistSystem.h"
#include "ui/SimHeadAccessories.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSimView.h"

#include <bit>
#include <cmath>
#include <random>

namespace head_test {

using namespace simdlg;
using Head = cTSWinPersonHead;
using HeadFace = cITSWinPersonHead;
using ShapeFace = cITSWinSceneDBShape;
using Outfit = nTSCASCore::cITSSimOutfitData;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinPersonHead+0", Head::kVTable, &Head::OwnVTable},
    {"cTSWinPersonHead+4", Head::kWinVTable, &Head::OwnWinVTable},
    {"cTSWinPersonHead+364", Head::kHeadVTable, &Head::OwnHeadVTable},
    {"cViewportBrush", cViewportBrush::kVTable, &cViewportBrush::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The slot of a virtual member, from the compiler's thunk for it.
template <class Member> int Slot(Member member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return static_cast<int>(offset / 4);
}

constexpr int kObject = 0xc; // where the scene's object is in the head
constexpr int kShape = -kObject, kWindow = 4 - kObject, kHead = 0x16c - kObject;
constexpr int kOrientationSlot = 33, kDeletingSlot = 170;
const Entry kDeletingSlotEntry{0x5c2495, kWindow, kDeletingSlot, // the original's thunk
                               static_cast<void *const *>(const_cast<void *>(Head::OwnWinVTable()))[kDeletingSlot]};

constexpr uint32_t kCellWinMgr2 = 0x10cc2e4, kCellGraphicSystem = 0x10ca87c, kCellDraw2D = 0x10ca8fc,
                   kCellPersist = 0x10faf6c;

std::string F(float value) { return Hex(FloatWord(value)); }
std::string Floats(const float *values, int count)
{
    std::string text;
    for (int i = 0; i < count; ++i) text += (i > 0 ? " " : "") + F(values[i]);
    return text;
}
template <class T> T *At(uint32_t address) { return reinterpret_cast<T *>(address); }

// ---- Fakes of classes with a virtual base ------------------------------------------------------------------------------

// The class's own slots are at the front, its cIGZUnknown (this Thing, that counts) and its other base behind the offsets at
// +4. fakes: nTSSG::cIPerson, nGZSceneDBAnim::cIChoreoQueue, nGZSceneDBAnim::cIAnimManager
struct ModelThing : Thing {
    struct Front {
        void **table;
        const int32_t *offsets;
        ModelThing *owner;
    } front;
    void *slots[128]{};
    int32_t offsets[3]{};
    std::map<int, Body> bodies;

    explicit ModelThing(const std::string &name) : Thing(name)
    {
        front = {slots, offsets, this};
        const auto toBase = static_cast<int32_t>(static_cast<char *>(get()) - reinterpret_cast<char *>(&front.offsets));
        offsets[1] = toBase;
        offsets[2] = toBase;
    }
    void *Get() { return &front; }
    void HandOutFront(uint32_t address)
    {
        ++net;
        Out(address, Get());
    }
    template <int Index, class Seq> struct Caller;
    template <int Index, size_t... I> struct Caller<Index, std::index_sequence<I...>> {
        static uint32_t __fastcall Call(Front *self, void *, Word<I>... args)
        {
            difftest::NotCounted notCounted;
            const uint32_t words[] = {args..., 0};
            return self->owner->bodies.at(Index)(words);
        }
    };
    template <int Index, int Arity> void DoFront(Body body)
    {
        bodies[Index] = std::move(body);
        slots[Index] = reinterpret_cast<void *>(&Caller<Index, std::make_index_sequence<Arity>>::Call);
    }
};

// fakes: nTSCASCore::cITSSimOutfitData
struct OutfitThing : Thing {
    bool isValid = true;
    uint32_t ages = 0, genders = 0;
    float stretch = 1.0f;

    explicit OutfitThing(const std::string &name) : Thing(name)
    {
        Say(Slot(&Outfit::CopyFrom), "CopyFrom", "px");
        Answer(Slot(&Outfit::HasAllValidParts), [this] { return Al(isValid); });
        Answer(Slot(&Outfit::GetAges), [this] { return ages; });
        Answer(Slot(&Outfit::GetGenders), [this] { return genders; });
        Answer(Slot(&Outfit::GetHeadParts), [] { return 0x43u; });
        Say(Slot(&Outfit::MergeFrom), "MergeFrom", "p");
        Say(Slot(&Outfit::SetContentGroup), "SetContentGroup", "x");
        Say(Slot(&Outfit::ApplyParts), "ApplyParts", "pxxbb");
        obj.table[Slot(&Outfit::GetStretch)] = reinterpret_cast<void *>(&Stretch);
    }
    static float __fastcall Stretch(void *self)
    {
        return static_cast<OutfitThing *>(reinterpret_cast<Fake *>(self))->stretch; // the fake's object is its first member
    }
};

// ---- The scene ----------------------------------------------------------------------------------------------------------

struct HeadScene : Scene {
    HeadScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        cells.Set(uiworld::kCellWinMgrCache, nullptr);
        cells.Set(kCellWinMgr2, nullptr);
        winMgr.Say(Slot(&cIGZWinMgr::RegisterWindow), "RegisterWindow", "p");
        winMgr.Say(Slot(&cIGZWinMgr::UnregisterWindow), "UnregisterWindow", "p");
        winMgr.Say(Slot(&cIGZWinMgr::OnWindowRemoved), "OnWindowRemoved", "p");
        winMgr.Say(Slot(&cIGZWinMgr::RemoveTimerWindow), "RemoveTimerWindow", "p");
        winMgr.Answer(Slot(&cIGZWinMgr::GetKeyboard), [] { return 0u; });
    }
    Head *TheHead() const { return reinterpret_cast<Head *>(static_cast<uint8_t *>(object) - kObject); }
    template <class T> T &Field(uint32_t offset)
    {
        return *reinterpret_cast<T *>(reinterpret_cast<uint8_t *>(TheHead()) + offset);
    }
    // A counted reference of the head's.
    void Put(uint32_t offset, Thing &thing) { thing.HandOut(U(&Field<void *>(offset))); }
    void Put(uint32_t offset, ModelThing &thing) { thing.HandOutFront(U(&Field<void *>(offset))); }
    // Takes back what Put put there.
    void Take(uint32_t offset, Thing &thing)
    {
        --thing.net;
        Field<void *>(offset) = nullptr;
    }
    static void *__fastcall Construct(void *memory, void *) { return ::new (memory) Head; }

    void Make()
    {
        Build(Head::kSize, 0x5c224f, *reinterpret_cast<const uint8_t *>(&Construct), "head", {});
        Settle(static_cast<uint8_t *>(object));
    }
    // From the head itself to the scene's object.
    void Settle(uint8_t *head)
    {
        object = head + kObject;
        names[object] = "head's inside";
        names[Face(kShape)] = "head";
        names[Face(kWindow)] = "head's window";
        names[Face(kHead)] = "head's face";
        // What only our constructors set.
        for (const uint32_t offset : {0x10cu, 0x110u, 0x114u, 0x134u, 0x15cu, 0x160u}) Field<float>(offset) = 0.0f;
        Field<cGZRect>(0x148) = {0, 0, 0, 0};
        TheHead()->mNeedsUpdate = false;
        TheHead()->mLastTickMs = 0;
        TheHead()->mYawSmooth.mUnidentified00 = 0;
        TheHead()->mPitchSmooth.mUnidentified00 = 0;
    }
    // A slot of the head's own table.
    template <class R, class... Args> R Ask(int face, int slot, Args... args)
    {
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            cc_test::CallSlot<R>(Face(face), slot, args...);
            blocks += long(counter.Blocks());
        } else {
            const R answer = cc_test::CallSlot<R>(Face(face), slot, args...);
            blocks += long(counter.Blocks());
            return answer;
        }
    }
    template <class... Args> void AskBool(const char *what, int face, int slot, Args... args)
    {
        Log(std::string(what) + " begins");
        const bool answer = Ask<bool>(face, slot, args...);
        Log(std::string(what) + " = " + N(answer));
    }
    // One of the class's functions that are no slots: the image's at `rva` or our member, on the head.
    template <class Fn, class Ours, class... Args> bool Run(uint32_t rva, Ours ours, Args... args)
    {
        const auto fn = side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(shape::MemberCode(ours));
        difftest::AllocationCounter counter;
        const bool answer = fn(TheHead(), args...);
        blocks += long(counter.Blocks());
        return answer;
    }
    static const Entry &DeletingEntry() { return kDeletingSlotEntry; }
    void DumpFields(const std::string &at) override
    {
        const Head &head = *TheHead();
        Log(at + "head node " + Tag(Field<void *>(0x170)) + " person " + Tag(Field<void *>(0x174)) + " shape " +
            Tag(Field<void *>(0x178)) + " outfit " + Tag(Field<void *>(0x1dc)));
        Log(at + "base " + Floats(&head.mBaseRotation.x, 4) + " track " + N(head.mTrackMouse) + " 18d " +
            N(head.mUnidentified18D) + " update " + N(head.mNeedsUpdate) + " round " + N(head.mUseRoundClip) + " snap " +
            N(head.mSmoothSnapPending) + " at " + N(head.mLookAtX) + "," + N(head.mLookAtY) + " zoom " + F(head.mZoomScale) +
            " tick " + N(int32_t(head.mLastTickMs)));
        for (const cTSCameraSmoothFloat *const value : {&head.mYawSmooth, &head.mPitchSmooth})
            Log(at + "smooth " + N(value->mSteps) + " " + F(value->mMinChangeSq) + " " + F(value->mMinChange) + " " +
                F(value->mCurrent) + " " + F(value->mTarget) + " " + N(value->mStarted));
        Log(at + "bounds " + Floats(&Field<float>(0x10c), 3));
    }
    vtpair::Side Side() const { return side == 0 ? vtpair::Side::Original : vtpair::Side::Ours; }
    void DumpClassTables()
    {
        for (const auto &[face, table] : {std::pair{kShape, Head::kVTable}, std::pair{kWindow, Head::kWinVTable},
                                          std::pair{kHead, Head::kHeadVTable}})
            Log("table " + N(face) + " " + N(vtpair::IsTableOf(vtpair::WordAt(Face(face), 0), Side(), table)));
    }
};

// ---- Stand-ins --------------------------------------------------------------------------------------------------------

bool __cdecl StandWindowProperty(cIGZWin *, uint32_t id, uint32_t value)
{
    Log("window property " + Hex(id) + " = " + Hex(value));
    return true;
}

template <class M> void *ShapeBody(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(cTSWinSceneDBShape::OwnVTable())));
}
// The window face's slot may hold a thunk (sub ecx, 4; jmp body): the body then.
template <class M> void *ShapeWindowBody(M member)
{
    auto *const code = static_cast<uint8_t *>(
        shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(cTSWinSceneDBShape::OwnWinVTable()))));
    if (code[0] != 0x83 || code[1] != 0xe9 || code[2] != 4 || code[3] != 0xe9) return code;
    int32_t distance;
    std::memcpy(&distance, code + 4, 4);
    return code + 8 + distance;
}

bool gBaseAnswer = true;
bool __fastcall StandActivate(void *)
{
    Log("shape Activate");
    return gBaseAnswer;
}
bool __fastcall StandTeardown(void *)
{
    Log("shape Teardown");
    return gBaseAnswer;
}
bool __fastcall StandDraw(void *)
{
    Log("shape Draw");
    return gBaseAnswer;
}
void __fastcall StandUpdateAnimation(void *) { Log("shape UpdateAnimation"); }
void __fastcall StandUpdateScaledViewport(void *) { Log("shape UpdateScaledViewport"); }
void __fastcall StandSetAnimate(void *, void *, bool animate) { Log("shape SetAnimate " + N(animate)); }
void __fastcall StandScaleLight(void *, void *, float scale) { Log("shape ScaleLightIntensities " + F(scale)); }
bool __fastcall StandSetShapeNode(void *, void *, void *node, uint32_t unused)
{
    Log("shape SetShapeNodeSimple " + Tag(node) + " " + Hex(unused));
    return gBaseAnswer;
}
void __fastcall StandFrameShape(void *, void *, float zoom, float tilt)
{
    Log("shape FrameShapeZoom " + F(zoom) + " " + F(tilt));
}
bool __fastcall StandPlayAnimation(void *, void *, const cIGZString *name, uint32_t loops, uint32_t a3, float speed)
{
    Log(std::string("shape PlayAnimation ") + name->ToChar() + " " + N(int32_t(loops)) + " " + N(int32_t(a3)) + " " + F(speed));
    return true;
}
bool __fastcall StandViewerRotation(void *, void *, const float *rotation)
{
    Log("shape SetViewerRotation " + Floats(rotation, 4));
    return true;
}

struct HeadStands : Stands {
    shape::StandIn property{0xb6e230, &SetWindowUint32Property, &StandWindowProperty};
    HeadStands() { gBaseAnswer = true; }
};
struct ShapeStands : HeadStands {
    shape::StandIn activate{0x5ccbd4, ShapeWindowBody(&cIGZWin::Activate), &StandActivate};
    shape::StandIn teardown{0x5cd3b0, ShapeWindowBody(&cIGZWin::Teardown), &StandTeardown};
    shape::StandIn draw{0x5cca98, ShapeWindowBody(&cIGZWin::Draw), &StandDraw};
    shape::StandIn updateAnimation{0x5cbe90, ShapeBody(&ShapeFace::UpdateAnimation), &StandUpdateAnimation};
    shape::StandIn updateViewport{0x5cc5b5, ShapeBody(&ShapeFace::UpdateScaledViewport), &StandUpdateScaledViewport};
    shape::StandIn setAnimate{0x5cceb5, ShapeBody(&ShapeFace::SetAnimate), &StandSetAnimate};
    shape::StandIn scaleLight{0x5ccd27, ShapeBody(&ShapeFace::ScaleLightIntensities), &StandScaleLight};
    shape::StandIn setShapeNode{0x5cd383, ShapeBody(&ShapeFace::SetShapeNodeSimple), &StandSetShapeNode};
    shape::StandIn frameShape{0x5cc14e, ShapeBody(&ShapeFace::FrameShapeZoom), &StandFrameShape};
    shape::StandIn playAnimation{0x5cb663, ShapeBody(&ShapeFace::PlayAnimation), &StandPlayAnimation};
    shape::StandIn viewerRotation{0x5cd2a6, ShapeBody(&ShapeFace::SetViewerRotation), &StandViewerRotation};
};

// ---- Life -------------------------------------------------------------------------------------------------------------

struct FilledScene : HeadScene {
    // Everything a head holds. fakes: graph nodes and what the shape window keeps
    Thing headNode{"headNode"}, shapeNode{"shapeNode"}, outfit{"outfit"}, root{"root"}, shapeOfBase{"shapeOfBase"},
        sceneNode{"sceneNode"}, viewer{"viewer"};
    ModelThing person{"person"}, animManager{"animManager"}, animTimer{"animTimer"}, queue{"queue"};

    FilledScene(difftest::Context &context, int whichSide, bool directRoute) : HeadScene(context, whichSide, directRoute)
    {
        for (Thing *const thing : {&headNode, &shapeNode, &outfit, &root, &shapeOfBase, &sceneNode, &viewer}) Know(*thing);
        for (ModelThing *const model : {&person, &animManager, &animTimer, &queue}) KnowModel(*model);
    }
    void KnowModel(ModelThing &model)
    {
        Know(model);
        names[model.Get()] = model.obj.label;
        names[model.get()] = model.obj.label + "'s base";
    }
    void Fill()
    {
        Put(0x104, root);
        Put(0x108, shapeOfBase);
        Put(0x118, sceneNode);
        Put(0x11c, viewer);
        Put(0x120, animManager);
        Put(0x124, animTimer);
        Put(0x128, queue);
        Put(0x170, headNode);
        Put(0x174, person);
        Put(0x178, shapeNode);
        Put(0x1dc, outfit);
    }
};

void __fastcall DestroyOurs(Head *head, void *) { head->Head::~Head(); }
// As 0x5c249d is called: with the whole object, which our window table's thunk finds again.
void *__fastcall DeleteOurs(Head *head, void *, uint32_t flags)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    return reinterpret_cast<Fn>(const_cast<void *>(kDeletingSlotEntry.ours))(static_cast<cGZWin *>(head), flags);
}

// The head face's counts go through the thunks 0x5c24ed and 0x5c2aed; a head is deleted through 0x5c249d.
DIFF_TEST(UI_WinPersonHead_Lifetime, 0x5c224f)
{
    HeadStands stands;
    Both<FilledScene>(ctx, "constructed", [&](FilledScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {kShape, kWindow, kHead}) {
            for (const int slot : {1, 1, 2, 1, 2}) Log("counts " + N(int32_t(s.Ask<uint32_t>(face, slot))));
        }
        s.Fill();
    });
    Both<FilledScene>(ctx, "created", [&](FilledScene &s) {
        const auto create = s.side == 0 ? ctx.Original<HeadFace *(__cdecl *)()>(0x5c2686) : &Head::Create;
        difftest::AllocationCounter counter;
        HeadFace *const made = create();
        s.blocks += long(counter.Blocks()) - 1; // but its own, which Finish counts
        s.Settle(reinterpret_cast<uint8_t *>(made) - 0x16c);
        s.DumpClassTables();
        s.Dump("created");
    });
    DestroyedEitherWay<FilledScene>(ctx, 0x5c23b9, *reinterpret_cast<const uint8_t *>(&DestroyOurs),
                                    {0x5c249d, 0, -1, Code(&DeleteOurs)},
                                    [](FilledScene &s) {
                                        s.Make();
                                        s.Fill();
                                        s.object = s.TheHead();
                                    });
}

// Through the window's thunk 0x5c2a9b and the head face's 0x5c2aa3 as well.
DIFF_TEST(UI_WinPersonHead_QueryInterface, 0x5c2a6d)
{
    HeadStands stands;
    for (const uint32_t iid : {HeadFace::kIID, Head::kIid, cIGZWin::kIid, 1u, 0xdeadbeefu}) {
        for (const int face : {kShape, kWindow, kHead}) {
            Both<HeadScene>(ctx, "iid " + Hex(iid) + " face " + N(face), [&](HeadScene &s) {
                s.Make();
                void *out = &s;
                const bool found = s.Ask<bool>(face, 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
            });
        }
    }
}

// ---- The simple slots -------------------------------------------------------------------------------------------------

// AsShape 0x5c2503, SetLightingMode 0x5c29bf, SetTrackMouse 0x5c32d5, SetLookAtPoint 0x5c32e7, SetCameraAngle 0x5c2b6c,
// SetRoundClip 0x5c2b60, SetZoomScale 0x5c2b50, SetNeedsUpdate 0x5c2b30.
DIFF_TEST(UI_WinPersonHead_SimpleSlots, 0x5c29bf)
{
    ShapeStands stands;
    Both<HeadScene>(ctx, "faces", [&](HeadScene &s) {
        s.Make();
        Log("window " + Tag(s.Ask<void *>(kHead, Slot(&HeadFace::AsWindow))) + " shape " +
            Tag(s.Ask<void *>(kHead, Slot(&HeadFace::AsShape))));
        Log("the anchor's area is at " +
            N(int32_t(s.Ask<uint32_t>(kWindow, Slot(&cIGZWin::GetAnchorAreaPtr)) - U(s.Face(kWindow)))));
    });
    for (const bool on : {false, true}) {
        Both<HeadScene>(ctx, "set to " + N(on), [&](HeadScene &s) {
            s.Make();
            s.TheHead()->mTrackMouse = s.TheHead()->mUseRoundClip = s.TheHead()->mUnidentified18D = !on;
            s.AskBool("lighting", kHead, Slot(&HeadFace::SetLightingMode), on);
            s.Dump("lit");
            s.AskBool("track", kHead, Slot(&HeadFace::SetTrackMouse), on);
            s.Dump("tracking");
            s.AskBool("round", kHead, Slot(&HeadFace::SetRoundClip), on);
            s.Dump("round");
            s.Ask<void>(kHead, Slot(&HeadFace::SetNeedsUpdate), on);
            s.Dump("needs update");
            s.AskBool("zoom", kHead, Slot(&HeadFace::SetZoomScale), on ? 2.5f : -0.0f);
        });
    }
    // From each point looked at to each other.
    constexpr int32_t kPoints[][2] = {{-1, -1}, {10, 20}, {-1, 7}, {7, -1}, {0, 0}, {-2, -2}};
    for (const auto &from : kPoints) {
        for (const auto &to : kPoints) {
            Both<HeadScene>(ctx, "look " + N(from[0]) + "," + N(from[1]) + " to " + N(to[0]) + "," + N(to[1]),
                            [&](HeadScene &s) {
                                s.Make();
                                s.TheHead()->mLookAtX = from[0];
                                s.TheHead()->mLookAtY = from[1];
                                s.AskBool("look", kHead, Slot(&HeadFace::SetLookAtPoint), to[0], to[1]);
                            });
        }
    }
    Both<FilledScene>(ctx, "camera and base rotation", [&](FilledScene &s) {
        s.Make();
        s.Put(0x11c, s.viewer);
        s.viewer.Do(Slot(&nGZSceneGraph::cIViewerRefNode::SetPerspective), 2, [](const uint32_t *a) {
            Log("viewer.SetPerspective(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0u;
        });
        for (const float degrees : {0.0f, 1.0f, 10.0f, 17.3f, 45.0f, -30.0f, 1.0e30f, 3.0e38f})
            s.AskBool("camera", kHead, Slot(&HeadFace::SetCameraAngle), degrees);
        const math::Quaternion rotation{1.0f, 2.0f, 3.0f, 4.0f};
        s.Ask<void>(kHead, Slot(&HeadFace::SetBaseRotation), &rotation);
        math::Quaternion read{};
        s.Ask<void>(kHead, Slot(&HeadFace::GetBaseRotation), &read);
        Log("base " + Floats(&read.x, 4));
    });
}

// Activate 0x5c29ee, Teardown 0x5c3af6, ClearPerson 0x5c435c.
DIFF_TEST(UI_WinPersonHead_ActivateAndTeardown, 0x5c29ee)
{
    ShapeStands stands;
    for (const bool answer : {true, false}) {
        for (const bool hasPerson : {true, false}) {
            Both<FilledScene>(ctx, "base " + N(answer) + " person " + N(hasPerson), [&](FilledScene &s) {
                gBaseAnswer = answer;
                s.Make();
                s.AskBool("activate", kWindow, Slot(&cIGZWin::Activate));
                s.Put(0x170, s.headNode);
                s.Put(0x178, s.shapeNode);
                if (hasPerson) s.Put(0x174, s.person);
                gLogRefs = true;
                s.AskBool("teardown", kWindow, Slot(&cIGZWin::Teardown));
                gLogRefs = false;
                s.Dump("torn down");
                if (hasPerson) s.Put(0x174, s.person);
                using Clear = bool(__thiscall *)(Head *);
                Log("clear " + N(s.Run<Clear>(0x5c435c, &Head::ClearPerson)));
            });
        }
    }
}

DIFF_TEST(UI_WinPersonHead_SetOutfitData, 0x5c3314)
{
    HeadStands stands;
    for (const bool isMade : {true, false}) {
        Both<FilledScene>(ctx, "made " + N(isMade), [&](FilledScene &s) {
            s.Make();
            OutfitThing &made = s.New<OutfitThing>("made");
            OutfitThing &given = s.New<OutfitThing>("given");
            s.com.Do(3, 3, [&](const uint32_t *a) {
                Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                if (!isMade) return Al(false);
                made.HandOut(a[2]);
                return Al(true);
            });
            const int slot = Slot(&HeadFace::SetOutfitData);
            s.Ask<void>(kHead, slot, static_cast<void *>(nullptr), 1u, 2u);
            s.Ask<void>(kHead, slot, given.get(), 1u, 2u);
            s.Ask<void>(kHead, slot, given.get(), 0u, 0u);
        });
    }
}

// ---- The brush --------------------------------------------------------------------------------------------------------

constexpr int kMostCorners = 80;

struct GraphicsScene : FilledScene {
    // fakes: cIGraphicSystemDX, cIDeviceDX, cDeviceStateDX, cIDraw2D, cIGZDrawContext
    Thing graphics{"graphics"}, device{"device"}, state{"state"}, draw2D{"draw2D"}, drawContext{"drawContext"};
    bool hasDevice = true, isReady = true, locks = true;
    float vertices[5 * kMostCorners]{};
    uint16_t indices[3 * kMostCorners]{};
    void *material = nullptr;

    GraphicsScene(difftest::Context &context, int whichSide, bool directRoute) : FilledScene(context, whichSide, directRoute)
    {
        using namespace nGZGraphic4;
        for (Thing *const thing : {&graphics, &device, &state, &draw2D, &drawContext}) Know(*thing);
        cells.Set(kCellGraphicSystem, graphics.get());
        cells.Set(kCellDraw2D, draw2D.get());
        graphics.Answer(21, [this] { return hasDevice ? 0u : ~0u; });
        graphics.Do(24, 1, [this](const uint32_t *) { return U(device.get()); });
        device.Answer(Slot(&cIDeviceDX::GetStateConst), [this] { return U(state.get()); });
        device.Answer(Slot(&cIDeviceDX::IsDeviceReady), [this] { return Al(isReady); });
        device.Do(Slot(&cIDeviceDX::Clear), 4, [](const uint32_t *a) {
            Log("device.Clear(" + Hex(a[0]) + ",[" + Floats(At<float>(a[1]), 4) + "]," + Hex(a[2]) + "," + Hex(a[3]) + ")");
            return 0u;
        });
        state.Do(Slot(&cDeviceStateDX::ApplyStateCommand), 1, [](const uint32_t *a) {
            const auto *const bytes = At<uint8_t>(a[0]);
            std::string line = "state command " + Hex(bytes[4]) + " size " + N(*At<uint16_t>(a[0] + 6)) + ": " + N(bytes[8]);
            if (bytes[4] != 0x15) line += " " + N(bytes[9]); // 0x15 has the one byte
            Log(line);
            return 0u;
        });
        drawContext.Say(Slot(&cIGZDrawContext::BeginBatch), "BeginBatch");
        drawContext.Say(Slot(&cIGZDrawContext::EndBatch), "EndBatch");
        draw2D.Do(Slot(&cIDraw2D::SetMaterial), 1, [this](const uint32_t *a) {
            material = At<void>(a[0]);
            Log(std::string("draw2D.SetMaterial(") + (material == nullptr ? "null" : IsBrush(material) ? "brush" : "other") + ")");
            return 0u;
        });
        draw2D.Do(Slot(&cIDraw2D::PushClip), 5, [](const uint32_t *a) {
            const auto *const rect = At<int32_t>(a[2]);
            Log("draw2D.PushClip(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ",[" + N(rect[0]) + "," + N(rect[1]) + "," +
                N(rect[2]) + "," + N(rect[3]) + "]," + N(a[3] & 0xff) + "," + Hex(a[4]) + ")");
            return 0u;
        });
        draw2D.Say(Slot(&cIDraw2D::PopClip), "PopClip");
        draw2D.DoWide<22, 6>([this](const uint32_t *a) {
            std::string line = "draw2D.FillTriangle(";
            for (int i = 0; i < 6; ++i) line += N(int32_t(a[i])) + " ";
            Log(line + ") with a brush of count " + N(int32_t(vtpair::WordAt(material, 4))));
            return 0u;
        });
        draw2D.DoWide<36, 6>([this](const uint32_t *a) {
            Log("draw2D.LockBatch(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
            Out(a[2], vertices);
            Out(a[3], vertices + 2);
            Out(a[4], vertices + 3);
            Out(a[5], indices);
            return Al(locks);
        });
        draw2D.Say(Slot(&cIDraw2D::DrawBatch), "DrawBatch");
        viewer.Do(Slot(&nGZSceneGraph::cIViewerRefNode::GetClearInfo), 1, [](const uint32_t *a) {
            Log("viewer.GetClearInfo");
            *At<nGZSceneGraph::cViewerClearInfo>(a[0]) = {0x77, {0.1f, 0.2f, 0.3f, 0.4f}, 0.5f, 9};
            return 0u;
        });
        viewer.Do(Slot(&nGZSceneGraph::cIViewerRefNode::SetClearInfo), 1, [](const uint32_t *a) {
            const auto *const info = At<nGZSceneGraph::cViewerClearInfo>(a[0]);
            Log("viewer.SetClearInfo(" + Hex(info->mFlags) + " [" + Floats(info->mColor, 4) + "] " + F(info->mDepth) + " " +
                Hex(info->mStencil) + ")");
            return 0u;
        });
    }
    bool IsBrush(void *brush) const { return vtpair::IsTableOf(vtpair::WordAt(brush, 0), Side(), cViewportBrush::kVTable); }
    std::string Batch() const
    {
        std::string text = Floats(vertices, int(std::size(vertices)));
        for (const uint16_t index : indices) text += " " + N(index);
        return text;
    }
};

// Constructor 0x5c23ac, QueryInterface 0x5c2aae, Release 0x2c1170, GetStateBlock 0x6c6a0, Draw 0x5c2524, destructor 0x5c244e and
// deleting destructor 0x5c24bf.
DIFF_TEST(UI_WinPersonHead_Brush, 0x5c2524)
{
    HeadStands stands;
    const auto withBrush = [&](const std::string &what, auto body) {
        Both<GraphicsScene>(ctx, what, [&](GraphicsScene &s) {
            s.Make();
            difftest::AllocationCounter counter;
            void *brush = ::operator new(sizeof(cViewportBrush));
            std::memset(brush, 0xa7, sizeof(cViewportBrush));
            if (s.side == 0) ctx.Original<void *(__thiscall *)(void *)>(0x5c23ac)(brush);
            else ::new (brush) cViewportBrush;
            {
                difftest::NotCounted notCounted;
                s.names[brush] = "brush";
                Log("a brush " + N(s.IsBrush(brush)) + " count " + N(int32_t(vtpair::WordAt(brush, 4))));
            }
            body(s, brush);
            s.blocks += long(counter.Blocks());
        });
    };
    for (const uint32_t iid : {1u, 0xdc004962u, 0u, 0xdeadbeefu}) {
        withBrush("iid " + Hex(iid), [&](GraphicsScene &s, void *brush) {
            const bool foundNowhere = cc_test::CallSlot<bool>(brush, 0, iid, static_cast<void **>(nullptr));
            void *out = &s;
            const bool found = cc_test::CallSlot<bool>(brush, 0, iid, &out);
            const uint32_t count = cc_test::CallSlot<uint32_t>(brush, 1);
            uint32_t counts = count;
            for (uint32_t i = 0; i < count; ++i) counts = counts * 10 + cc_test::CallSlot<uint32_t>(brush, 2);
            difftest::NotCounted notCounted;
            Log("no place " + N(foundNowhere) + " found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)) +
                " counts " + N(int32_t(counts)));
        });
    }
    for (const uint32_t flags : {0u, 1u}) {
        withBrush("deleted " + N(int32_t(flags)), [&](GraphicsScene &, void *brush) {
            const void *const block =
                cc_test::CallSlot<void *>(brush, 3, static_cast<void *>(nullptr), static_cast<void *>(nullptr));
            const bool isItself = cc_test::CallSlot<void *>(brush, 5, flags) == brush;
            if (flags == 0) ::operator delete(brush);
            Log(std::string(block == nullptr ? "no" : "a") + " state block, itself " + N(isItself));
        });
    }
    for (const bool locks : {true, false}) {
        for (const uint32_t count : {0u, 1u, 2u, 3u, 4u, 5u, 64u, uint32_t(kMostCorners)}) {
            withBrush("draws " + N(int32_t(count)) + " locks " + N(locks), [&](GraphicsScene &s, void *brush) {
                s.locks = locks;
                float points[2 * kMostCorners], values[kMostCorners];
                for (int i = 0; i < 2 * kMostCorners; ++i) points[i] = 1.25f * i - 17.0f;
                for (int i = 0; i < kMostCorners; ++i) values[i] = 1000.0f + i;
                std::memset(s.vertices, 0x77, sizeof s.vertices);
                std::memset(s.indices, 0x77, sizeof s.indices);
                cc_test::CallSlot<void>(brush, 4, s.draw2D.get(), count & 1, count, points, values);
                {
                    difftest::NotCounted notCounted;
                    Log(s.Batch());
                }
                cc_test::CallSlot<uint32_t>(brush, 1);
                cc_test::CallSlot<uint32_t>(brush, 2);
            });
        }
    }
}

DIFF_TEST(UI_WinPersonHead_Draw, 0x5c26cf)
{
    ShapeStands stands;
    const auto draw = [&](const std::string &what, auto prepare) {
        Both<GraphicsScene>(ctx, what, [&](GraphicsScene &s) {
            gBaseAnswer = true;
            s.Make();
            Head &head = *s.TheHead();
            head.mDrawContext = reinterpret_cast<cIGZDrawContext *>(s.drawContext.get());
            s.Put(0x11c, s.viewer);
            const int32_t area[] = {10, 20, 110, 100}, screen[] = {310, 420, 410, 500};
            std::memcpy(head.mArea, area, sizeof area);
            std::memcpy(head.mScreenArea, screen, sizeof screen);
            prepare(s, head);
            s.AskBool("draw", kWindow, Slot(&cIGZWin::Draw));
            head.mDrawContext = nullptr;
        });
    };
    draw("no device", [](GraphicsScene &s, Head &) { s.hasDevice = false; });
    draw("not ready", [](GraphicsScene &s, Head &) { s.isReady = false; });
    draw("square", [](GraphicsScene &, Head &) {});
    draw("the base fails", [](GraphicsScene &, Head &) { gBaseAnswer = false; });
    draw("tracking", [](GraphicsScene &s, Head &head) {
        head.mTrackMouse = true;
        s.Field<cGZRect>(0x148) = {0, 0, 100, 100};
        head.mLookAtX = 30;
        head.mLookAtY = 60;
        s.headNode.Do(Slot(&nGZSceneGraph::cITransformNode::SetRotation), 1, [](const uint32_t *) {
            Log("headNode.SetRotation");
            return 0u;
        });
        s.Put(0x170, s.headNode);
        Thing &timer = s.New<Thing>("timer");
        timer.Answer(3, [] { return 123u; });
        s.services[{0x68e9565a, 0x48e9562e}] = &timer;
    });
    constexpr int32_t kAreas[][4] = {{10, 20, 110, 100}, {0, 0, 0, 0}, {5, 5, 6, 8}, {-40, 3, 61, 204}, {0, 0, 1601, 1201}};
    for (const auto &area : kAreas) {
        draw("round " + N(area[2]) + "," + N(area[3]), [&](GraphicsScene &, Head &head) {
            head.mUseRoundClip = true;
            std::memcpy(head.mArea, area, sizeof head.mArea);
        });
    }
}

// ---- The orientation ----------------------------------------------------------------------------------------------------

DIFF_TEST(UI_WinPersonHead_WrapHeadAngle, 0x5c2a0a)
{
    const auto original = ctx.Original<float(__stdcall *)(float)>(0x5c2a0a);
    std::mt19937 rng(0x5c2a0a + fuzz::SeedOffset());
    std::uniform_real_distribution<float> angles(-40.0f, 40.0f);
    constexpr float kTwoPi = 6.2831855f;
    std::vector<float> values{-kTwoPi, -0.5f, 0.0f, -0.0f, 1.25f, kTwoPi, std::nextafter(kTwoPi, 0.0f), 15.0f, -1.0e-9f,
                              std::nanf("")};
    for (int i = 0; i < 500; ++i) values.push_back(angles(rng));
    for (const float angle : values) {
        ++ctx.cases;
        const float a = original(angle), b = WrapHeadAngle(angle);
        if (FloatWord(a) != FloatWord(b)) ctx.Fail("%g: %g, ours %g", angle, a, b);
    }
}

// fakes: nGZSceneGraph::cIArrayAttributeEntryIterator over names; a clone is the scene's
struct NameIterator : Thing {
    using Names = std::vector<const char *>;
    const Names *names;
    size_t place;
    NameIterator(Scene &scene, const std::string &name, const Names &all, size_t first)
        : Thing(name), names(&all), place(first)
    {
        Do(3, 0, [this, &scene](const uint32_t *) {
            Log(obj.label + ".Clone()");
            return U(scene.New<NameIterator>(scene, obj.label + "'", *names, place).get());
        });
        Do(4, 1, [this](const uint32_t *a) {
            return Al(place == static_cast<NameIterator *>(At<Fake>(a[0]))->place);
        });
        Do(5, 1, [this](const uint32_t *a) {
            *At<nGZSceneGraph::cArrayAttributeEntryName>(a[0]) = {"group", (*names)[place]};
            return a[0];
        });
        Do(6, 0, [this](const uint32_t *) { return uint32_t(++place); });
    }
};

struct FaceScene : FilledScene {
    // fakes: cIGZTimerService, cIShapeRefNode, ifaces::cITSPerson
    Thing timer{"timer"}, shapeRef{"shapeRef"}, simPerson{"simPerson"};
    NameIterator::Names directions, stretches;
    size_t cursorAt = 0; // where the range's cursor is when it is handed out
    int32_t mouse[2] = {120, 80};
    uint32_t now = 500;
    bool isHuman = true, hasShapeRef = true, hasSimPerson = true;

    FaceScene(difftest::Context &context, int whichSide, bool directRoute) : FilledScene(context, whichSide, directRoute)
    {
        for (Thing *const thing : {&timer, &shapeRef, &simPerson}) Know(*thing);
        cells.Set(kCellWinMgr2, winMgr.get());
        winMgr.Do(Slot(&cIGZWinMgr::GetCursorPos), 2, [this](const uint32_t *a) {
            *At<int32_t>(a[0]) = mouse[0];
            *At<int32_t>(a[1]) = mouse[1];
            return 0u;
        });
        services[{0x68e9565a, 0x48e9562e}] = &timer;
        timer.Answer(3, [this] { return now; });
        headNode.Do(Slot(&nGZSceneGraph::cITransformNode::SetRotation), 1, [](const uint32_t *a) {
            Log("headNode.SetRotation(" + Floats(At<float>(a[0]), 4) + ")");
            return 0u;
        });
        person.DoFront<19, 0>([this](const uint32_t *) { return hasSimPerson ? U(simPerson.get()) : 0u; });
        simPerson.Answer(38, [this] { return Al(isHuman); });
        shapeNode.Do(0, 2, [this](const uint32_t *a) {
            if (a[0] != nGZSceneGraph::cIShapeRefNode::kIid || !hasShapeRef) return Al(false);
            shapeRef.HandOut(a[1]);
            return Al(true);
        });
        shapeRef.Do(7, 3, [](const uint32_t *a) {
            // The value: a kind's table, then its floats.
            Log("shapeRef.SetAttribute(" + Hex(a[0]) + "," + N(int32_t(a[1])) + "," +
                Floats(At<float>(a[2]) + 1, a[0] == kStretch ? 1 : 2) + ")");
            return Al(true);
        });
        shapeRef.Do(51, 2, [this](const uint32_t *a) {
            Log("shapeRef.MakeIterator51(" + Hex(a[1]) + ")");
            const bool isDirection = a[1] == kDirection;
            const auto &names = isDirection ? directions : stretches;
            const size_t places[] = {names.empty() ? 0 : cursorAt, 0, names.size()};
            for (int i = 0; i < 3; ++i)
                New<NameIterator>(*this, (isDirection ? "direction" : "stretch") + N(i), names, places[i]).HandOut(a[0] + 4 * i);
            return a[0];
        });
    }
    static constexpr uint32_t kDirection = 0x09f5fdb6, kStretch = 0x09f5fdb0;
};

// The search below a node without a face of its own is tests/sg_utilities.cpp's.
cIGZUnknown *StandShapeRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    auto &scene = static_cast<FaceScene &>(*gScene);
    Log("ShapeRefOfNodeOrSubtree(" + Tag(node) + ")");
    return scene.hasShapeRef ? scene.shapeRef.As<cIGZUnknown>() : nullptr;
}

struct FaceStands : ShapeStands {
    shape::StandIn shapeRef{0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef};
};

DIFF_TEST(UI_WinPersonHead_UpdateHeadOrientation, 0x5c3b16)
{
    FaceStands stands;
    const auto update = [&](const std::string &what, auto prepare) {
        Both<FaceScene>(ctx, what, [&](FaceScene &s) {
            s.Make();
            s.Put(0x170, s.headNode);
            s.Field<cGZRect>(0x148) = {0, 0, 100, 100};
            s.TheHead()->mZoomScale = 1.5f;
            s.TheHead()->mBaseRotation = {0.1f, -0.3f, 0.2f, 0.9f};
            prepare(s, *s.TheHead());
            for (int frame = 0; frame < 3; ++frame) {
                s.Ask<void>(kShape, kOrientationSlot);
                s.Dump("turned");
                s.now += frame == 0 ? 16 : 100;
            }
        });
    };
    update("no head", [](FaceScene &s, Head &) { s.Take(0x170, s.headNode); });
    update("the cursor", [](FaceScene &, Head &) {});
    update("the cursor, before it settles", [](FaceScene &, Head &head) { head.mSmoothSnapPending = true; });
    for (const uint32_t last : {398u, 399u, 400u, 401u})
        update("since " + N(int32_t(last)), [last](FaceScene &, Head &head) {
            head.mLastTickMs = last;
            head.mLookAtX = 30;
        });
    for (const auto &[x, y] : {std::pair{-1, 20}, std::pair{20, -1}, std::pair{150, 20}, std::pair{-500, -500},
                              std::pair{5000, 5000}, std::pair{50, 50}, std::pair{49, 51}})
        update("at " + N(x) + "," + N(y), [x = x, y = y](FaceScene &, Head &head) {
            head.mLookAtX = x;
            head.mLookAtY = y;
        });
    for (const cGZRect view : {cGZRect{0, 0, 200, 90}, cGZRect{10, 20, 61, 241}, cGZRect{0, 0, 0, 0}, cGZRect{50, 50, 50, 90}})
        update("view " + N(view.right) + "," + N(view.bottom), [view](FaceScene &s, Head &head) {
            s.Field<cGZRect>(0x148) = view;
            head.mLookAtX = view.left + (view.right - view.left) / 2; // 0 / 0 in an empty view
            head.mLookAtY = 60;
        });
    update("not aimed yet", [](FaceScene &, Head &head) {
        head.mYawSmooth.mStarted = head.mPitchSmooth.mStarted = false;
        head.mLookAtX = 10;
        head.mLookAtY = 90;
    });
    for (const auto &[yaw, pitch] : {std::pair{0.09f, 0.05f}, std::pair{3.0f, 0.0f}, std::pair{0.0f, 3.0f}})
        update("from " + F(yaw) + "," + F(pitch), [yaw = yaw, pitch = pitch](FaceScene &, Head &head) {
            head.mSmoothSnapPending = true;
            head.mLookAtX = head.mLookAtY = 50;
            head.mYawSmooth.mCurrent = yaw;
            head.mPitchSmooth.mCurrent = pitch;
        });

    struct Eyes {
        const char *what;
        NameIterator::Names directions, stretches;
    };
    const Eyes kEyes[] = {{"no names", {}, {}},
                          {"both", {"eyedirection", "other"}, {"l_eyestretch", "r_eyestretch"}},
                          {"later", {"other", "EyeDirection", "eyedirection"}, {"x", "R_EyeStretch", "eyestretch", "L_EYESTRETCH"}},
                          {"no match", {"eyedirections", "l_eyestretch"}, {"eyedirection"}}};
    for (const Eyes &eyes : kEyes) {
        for (const int who : {0, 1, 2, 3}) {
            for (const size_t cursorAt : {size_t(0), size_t(1)}) {
                update(std::string("eyes ") + eyes.what + " of " + N(who) + " from " + N(int32_t(cursorAt)),
                       [&](FaceScene &s, Head &head) {
                           s.directions = eyes.directions;
                           s.stretches = eyes.stretches;
                           s.cursorAt = cursorAt;
                           s.Put(0x178, s.shapeNode);
                           head.mLookAtX = 30;
                           head.mLookAtY = 90;
                           if (who > 0) s.Put(0x174, s.person);
                           s.isHuman = who != 2;
                           s.hasSimPerson = who != 3;
                       });
            }
        }
    }
    update("a shape without a face", [](FaceScene &s, Head &) {
        s.hasShapeRef = false;
        s.Put(0x178, s.shapeNode);
    });
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::mt19937 rng(seed ^ 0x5c3b16);
        const auto random = [&](int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); };
        const int32_t width = random(1, 700), height = random(1, 700), x = random(-900, 900), y = random(-900, 900);
        const float yaw = random(-900, 900) * 0.01f, pitch = random(-900, 900) * 0.01f;
        const bool human = (rng() & 1) != 0;
        const uint32_t tick = rng() % 600;
        update("seed " + N(int32_t(seed)), [&](FaceScene &s, Head &head) {
            s.Field<cGZRect>(0x148) = {7, 11, 7 + width, 11 + height};
            head.mLookAtX = x;
            head.mLookAtY = y;
            head.mYawSmooth.mCurrent = yaw;
            head.mPitchSmooth.mCurrent = pitch;
            head.mLastTickMs = tick;
            s.isHuman = human;
            s.Put(0x174, s.person);
        });
    }
}

DIFF_TEST(UI_WinPersonHead_AttributeNames, 0x5c2455)
{
    HeadStands stands;
    const NameIterator::Names names{"eyedirection", "second", "third"};
    for (const bool hasOld : {false, true}) {
        for (const size_t place : {size_t(0), size_t(1)}) {
            Both<FaceScene>(ctx, "old " + N(hasOld) + " at " + N(int32_t(place)), [&](FaceScene &s) {
                s.Make();
                HeadAttrRange from, to;
                const auto fill = [&](HeadAttrRange &range, const char *of) {
                    const size_t places[] = {place, 0, names.size()};
                    for (int i = 0; i < 3; ++i)
                        s.New<NameIterator>(s, of + N(i), names, places[i]).HandOut(U(&range) + 4 * i);
                };
                fill(from, "from");
                if (hasOld) fill(to, "to");
                const auto say = [&](const char *when) {
                    Log(std::string(when) + " " + Tag(to.mCursor.Get()) + " " + Tag(to.mBegin.Get()) + " " +
                        Tag(to.mEnd.Get()) + " " + s.Counts());
                };
                if (s.side == 0) ctx.Original<void(__thiscall *)(void *, const void *)>(0x5c2455)(&to, &from);
                else to.Assign(from);
                say("assigned");
                for (int i = 0; i < 2; ++i) {
                    if (s.side == 0) ctx.Original<void(__thiscall *)(void *)>(0x5c2a4a)(&to);
                    else to.ResetToBegin();
                    say("reset");
                    to.mCursor->Next();
                }
                const auto read = s.side == 0 ? ctx.Original<decltype(&ReadHeadAttrIdName)>(0x5c250a) : &ReadHeadAttrIdName;
                const nGZSceneGraph::cArrayAttributeEntryName name = read(to.mCursor.Get());
                Log(std::string(name.mGroup) + " " + name.mName);
            });
        }
    }
}

// ---- A person's head ----------------------------------------------------------------------------------------------------

bool gAttaches = true;
bool __fastcall StandAttachHead(void *, void *, void *model, float stretch)
{
    Log("AttachHead(" + Tag(model) + "," + F(stretch) + ")");
    return gAttaches;
}
void __cdecl StandCopyOutfitSkins(void *source, void *model, uint32_t parts)
{
    Log("CopyOutfitSkins(" + Tag(source) + "," + Tag(model) + "," + Hex(parts) + ")");
}
void __cdecl StandCopyGripObjects(const char *grip, void *source, void *model)
{
    Log(std::string("CopyGripObjects(") + grip + "," + Tag(source) + "," + Tag(model) + ")");
}

constexpr uint32_t kOwnGuid = 0x1234, kOtherGuid = 0x00560034, kOwnGroup = 0x7f001111, kOtherGroup = 0x7f002222;

struct PersonScene : FilledScene {
    // fakes: a sim as cIGZUnknown and as cITSObject, ifaces::cITSPerson, ifaces::cTSObject, GscObjectDefTable,
    // cITSObjectSelector, cITSObjectFileRef, cITSPersistSystem, cICompositionTreeNode
    Thing sim{"sim"}, simObject{"simObject"}, simPerson{"simPerson"}, owner{"owner"}, ownSelector{"ownSelector"},
        otherSelector{"otherSelector"}, ownFile{"ownFile"}, otherFile{"otherFile"}, definitions{"definitions"},
        persist{"persist"}, skeleton{"skeleton"};
    std::map<std::pair<uint32_t, uint32_t>, OutfitThing *> saved; // by group and number
    std::map<uint32_t, uint16_t> data{{0x77, 0x34}, {0x78, 0x56}};
    int madeCount = 0;
    bool isObject = true, isPerson = true, hasOwnSelector = true, hasOtherSelector = true, hasSkeleton = true;
    bool newOutfitsValid = true;

    PersonScene(difftest::Context &context, int whichSide, bool directRoute) : FilledScene(context, whichSide, directRoute)
    {
        for (Thing *const thing : {&sim, &simObject, &simPerson, &owner, &ownSelector, &otherSelector, &ownFile, &otherFile,
                                   &definitions, &persist, &skeleton})
            Know(*thing);
        sim.Do(0, 2, [this](const uint32_t *a) {
            if (a[0] != cTSObject::kIidITSObject || !isObject) return Al(false);
            simObject.HandOut(a[1]);
            return Al(true);
        });
        simObject.Do(9, 3, [this](const uint32_t *a) {
            Log("QueryComponent(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!isPerson) return Al(false);
            person.HandOutFront(a[2]);
            return Al(true);
        });
        person.DoFront<19, 0>([this](const uint32_t *) { return U(simPerson.get()); });
        person.Answer(120, [this] { return U(owner.get()); });
        // The high half of the answer means nothing.
        simPerson.Do(10, 2, [this](const uint32_t *a) { return 0xabcd0000u | (a[1] == 1 ? data[a[0]] : 0x7777u); });
        owner.Answer(61, [this] { return U(ownSelector.get()); });
        ownSelector.Answer(28, [] { return kOwnGuid; });
        globals.Answer(Slot(&cITSGlobals::GetObjectDefTable), [this] { return U(definitions.get()); });
        definitions.Do(14, 1, [this](const uint32_t *a) {
            if (a[0] == kOwnGuid) return hasOwnSelector ? U(ownSelector.get()) : 0u;
            if (a[0] == kOtherGuid) return hasOtherSelector ? U(otherSelector.get()) : 0u;
            Log("asks for " + Hex(a[0]));
            return 0u;
        });
        ownSelector.Answer(67, [this] { return U(ownFile.get()); });
        otherSelector.Answer(67, [this] { return U(otherFile.get()); });
        ownFile.Answer(11, [] { return kOwnGroup; });
        otherFile.Answer(11, [] { return kOtherGroup; });
        cells.Set(kCellPersist, persist.get());
        persist.Do(Slot(&cITSPersistSystem::GetResource), 5, [this](const uint32_t *a) {
            const auto *const key = At<uint32_t>(a[0]);
            Log("GetResource(" + Hex(key[0]) + " " + Hex(key[1]) + " " + Hex(key[2]) + " " + Hex(key[3]) + "," + Hex(a[1]) + "," +
                Hex(a[3]) + "," + Hex(a[4]) + ")");
            const auto it = saved.find({key[1], key[2]});
            if (it == saved.end()) return Al(false);
            it->second->HandOut(a[2]);
            return Al(true);
        });
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            OutfitThing &made = NewOutfit("new outfit " + N(madeCount++));
            made.isValid = newOutfitsValid;
            made.HandOut(a[2]);
            return Al(true);
        });
    }
    OutfitThing &NewOutfit(const std::string &name)
    {
        OutfitThing &made = New<OutfitThing>(name);
        made.stretch = name.size() * 0.125f;
        made.Do(Slot(&Outfit::LoadSkeletonModel), 1, [this, name](const uint32_t *a) {
            Log(name + ".LoadSkeletonModel()");
            if (hasSkeleton) skeleton.HandOut(a[0]);
            return 0u;
        });
        return made;
    }
    void Save(uint32_t group, uint32_t number, bool isValid = true, uint32_t ages = 0, uint32_t genders = 0)
    {
        OutfitThing &made = NewOutfit((group == kOwnGroup ? "own " : "other's ") + N(int32_t(number)));
        made.isValid = isValid;
        made.ages = ages;
        made.genders = genders;
        saved[{group, number}] = &made;
    }
};

struct PersonStands : ShapeStands {
    shape::StandIn attachHead{0x5c3362, &Head::AttachHead, &StandAttachHead};
    shape::StandIn copySkins{0x3a9bd0, &CopyOutfitSkins, &StandCopyOutfitSkins};
    shape::StandIn copyGrip{0x3a98d0, &CopyGripObjects, &StandCopyGripObjects};
};

struct PersonCase {
    const char *what;
    void (*prepare)(PersonScene &);
};
// What both slots need.
const PersonCase kPersonCases[] = {
    {"all there", [](PersonScene &) {}},
    {"not attached", [](PersonScene &) { gAttaches = false; }},
    {"no object", [](PersonScene &s) { s.isObject = false; }},
    {"no person", [](PersonScene &s) { s.isPerson = false; }},
    {"no definition of the other", [](PersonScene &s) { s.hasOtherSelector = false; }},
    {"no definitions", [](PersonScene &s) { s.hasOwnSelector = s.hasOtherSelector = false; }},
    {"nothing saved", [](PersonScene &s) { s.saved.clear(); }},
    {"no skeleton", [](PersonScene &s) { s.hasSkeleton = false; }},
    {"a person before", [](PersonScene &s) { s.Put(0x174, s.person); }},
};

DIFF_TEST(UI_WinPersonHead_SetPersonOutfit, 0x5c2ba8)
{
    PersonStands stands;
    const int slot = Slot(&HeadFace::SetPersonOutfit);
    for (const PersonCase &person : kPersonCases) {
        for (const uint32_t parts : {0u, 1u, 2u, 3u, 0x40u, 0xfffffffcu}) {
            Both<PersonScene>(ctx, std::string(person.what) + " parts " + Hex(parts), [&](PersonScene &s) {
                gAttaches = true;
                s.Make();
                s.Save(kOwnGroup, 1);
                s.Save(kOtherGroup, 1);
                person.prepare(s);
                s.AskBool("set", kHead, slot, s.sim.get(), parts);
            });
        }
    }
    Both<PersonScene>(ctx, "nobody", [&](PersonScene &s) {
        s.Make();
        s.Put(0x174, s.person);
        s.AskBool("set", kHead, slot, static_cast<void *>(nullptr), 1u);
    });
}

DIFF_TEST(UI_WinPersonHead_SetPersonHead, 0x5c2de9)
{
    PersonStands stands;
    const int slot = Slot(&HeadFace::SetPersonHead);
    const auto set = [&](const std::string &what, uint32_t category, uint32_t parts, auto prepare) {
        Both<PersonScene>(ctx, what, [&](PersonScene &s) {
            gAttaches = true;
            s.Make();
            prepare(s);
            s.AskBool("set", kHead, slot, s.sim.get(), category, parts);
        });
    };
    for (const PersonCase &person : kPersonCases) {
        for (const bool isValid : {true, false}) {
            set(std::string(person.what) + " valid " + N(isValid), 0x20, 3, [&](PersonScene &s) {
                s.Save(kOwnGroup, 1);
                s.Save(kOtherGroup, 1, isValid);
                person.prepare(s);
            });
        }
    }
    set("no definition of its own", 0x20, 3, [](PersonScene &s) {
        s.Save(kOtherGroup, 1);
        s.hasOwnSelector = false;
    });
    Both<PersonScene>(ctx, "nobody", [&](PersonScene &s) {
        s.Make();
        s.Put(0x174, s.person);
        s.AskBool("set", kHead, slot, static_cast<void *>(nullptr), 1u, 1u);
    });
    for (const auto &[low, high] : {std::pair{0, 0}, std::pair{0x34, 0}, std::pair{0, 0x56}, std::pair{0x8034, 0x9056}})
        set("clothes of " + Hex(low) + "/" + Hex(high), 0, 0, [low = low, high = high](PersonScene &s) {
            s.data[0x77] = uint16_t(low);
            s.data[0x78] = uint16_t(high);
            s.Save(kOwnGroup, 1);
            s.Save(kOtherGroup, 1);
        });
    for (const bool isValid : {true, false}) {
        set("an outfit given, valid " + N(isValid), 1, 2, [&](PersonScene &s) {
            s.Put(0x1dc, s.NewOutfit("given"));
            s.newOutfitsValid = isValid;
            s.Save(kOwnGroup, 1, true, 8, 1);
            s.Save(kOtherGroup, 2, false, 8, 1);
        });
    }
    // Which of the other's outfits suits: the ages and genders of its first and second, for a person of 8 and 1.
    struct Masks {
        uint32_t ages, genders;
    };
    const Masks kMasks[] = {{0, 0}, {8, 1}, {8, 2}, {0x10, 1}, {0x18, 3}, {0, 2}, {0x10, 0}};
    for (const Masks &first : kMasks) {
        for (const Masks &second : kMasks) {
            for (const int count : {1, 2, 3}) {
                set("masks " + Hex(first.ages) + "/" + N(int32_t(first.genders)) + " " + Hex(second.ages) + "/" +
                        N(int32_t(second.genders)) + " of " + N(count),
                    0x20, 3, [&](PersonScene &s) {
                        s.Save(kOwnGroup, 1, true, 8, 1);
                        s.Save(kOwnGroup, 2, false, 8, 1); // not looked at: the clothes are the other's
                        s.Save(kOwnGroup, 3, false, 8, 1);
                        s.Save(kOtherGroup, 1, false, first.ages, first.genders);
                        if (count > 1) s.Save(kOtherGroup, 2, false, second.ages, second.genders);
                        if (count > 2) s.Save(kOtherGroup, 3, false, 8, 3);
                    });
            }
        }
    }
    set("nothing of its own saved", 0x20, 3, [](PersonScene &s) { s.Save(kOtherGroup, 1, false); });
}

// ---- AttachHead -----------------------------------------------------------------------------------------------------------

struct PoseScene : PersonScene {
    // fakes: cIShapeRefNode, cITranslatedCuboidBound, cITransformNode, what the animation helpers make
    Thing holder{"holder"}, bound{"bound"}, foundHead{"foundHead"};
    ModelThing dynamics{"dynamics"}, animation{"animation"};
    float shapeData[6]{};
    bool hasHead = true, hasDynamics = true;

    PoseScene(difftest::Context &context, int whichSide, bool directRoute) : PersonScene(context, whichSide, directRoute)
    {
        for (Thing *const thing : {&holder, &bound, &foundHead}) Know(*thing);
        KnowModel(dynamics);
        KnowModel(animation);
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            (a[1] == nGZSceneGraph::cIShapeRefNode::kIid ? holder : bound).HandOut(a[2]);
            return Al(true);
        });
        holder.Say(45, "AddChild", "p");
        queue.DoFront<31, 1>([](const uint32_t *a) {
            Log("queue.SetScale(" + Hex(a[0]) + ")");
            return 0u;
        });
        queue.DoFront<41, 0>([](const uint32_t *) {
            Log("queue.ClearIKTargets()");
            return 0u;
        });
        queue.DoFront<40, 1>([](const uint32_t *a) {
            Log("queue.CollectIKTargets(" + N(a[0] & 0xff) + ")");
            return 0u;
        });
        animManager.DoFront<2, 2>([](const uint32_t *a) {
            Log("animManager.Update(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
        foundHead.Do(53, 1, [](const uint32_t *a) {
            const float values[] = {11.0f, 12.0f, 13.0f, 0.5f, -0.25f, 0.125f, 0.75f};
            std::memcpy(At<void>(a[0]), values, sizeof values);
            return a[0];
        });
        // The shape's data, to write and to read: one body in the game (0x18ea60), which the original asks as the latter.
        for (const int slot : {43, 44}) bound.Answer(slot, [this] { return U(shapeData); });
        bound.Do(39, 1, [this](const uint32_t *a) {
            Log("bound.GetBoundBox of " + Floats(shapeData, 6));
            const float box[] = {-1.5f, 2.25f, 3.0f, 4.0f, 7.5f, 3.75f}; // another box, to tell what is read from it
            std::memcpy(At<void>(a[0]), box, sizeof box);
            return a[0];
        });
        root.Do(64, 1, [](const uint32_t *a) {
            Log("root.SetTranslation(" + Floats(At<float>(a[0]), 3) + ")");
            return 0u;
        });
    }
};
PoseScene &ThePose() { return static_cast<PoseScene &>(*gScene); }

void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Log(std::string("FindNodeByName(") + name + "," + Tag(node) + "," + N(skipFlag) + ")");
    return ThePose().hasHead ? ThePose().foundHead.get() : nullptr;
}
void __cdecl StandMorphs(int32_t age, uint32_t fitness, void *queue)
{
    Log("ApplyOutfitMorphs(" + N(age) + "," + N(int32_t(fitness)) + "," + Tag(queue) + ")");
}
bool __cdecl StandScaleSkeleton(void *queue, float scale, uint32_t skipModel)
{
    Log("ScaleSkeleton(" + Tag(queue) + "," + F(scale) + "," + N(skipModel & 0xff) + ")");
    return true;
}
bool __cdecl StandDynamics(void *queue, uint32_t enable, uint32_t freeze, void **out)
{
    Log("MakeDynamicsBehaviors(" + Tag(queue) + "," + N(enable & 0xff) + "," + N(int32_t(freeze)) + "," + Tag(*out) + ")");
    ThePose().dynamics.HandOutFront(U(out)); // also when there is nothing to move
    return ThePose().hasDynamics;
}
bool __cdecl StandAttachAnimation(void **out, void *target, void *scene, void *placement, void *animation, uint32_t now,
                                  uint32_t start, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *blend,
                                  uint32_t a13, uint32_t a14, uint32_t a15, uint32_t a16, void *a17, void *a18, void *a19,
                                  uint32_t a20, uint32_t a21)
{
    std::string line = "AttachAnimation(" + Tag(*out);
    for (void *const object : {target, scene, placement, animation, blend, a17, a18, a19}) line += "," + Tag(object);
    for (const uint32_t word : {now, start, a7, a8, a9, a10, a11, a13, a14, a15, a16, a20, a21}) line += " " + Hex(word);
    Log(line + ")");
    ThePose().animation.HandOutFront(U(out));
    return true;
}
const float *__cdecl StandRelativeTransform(float *out, void *bone, void *node)
{
    Log("RelativeTransform(" + Tag(bone) + "," + Tag(node) + ")");
    const float place[] = {0.3f, -0.7f, 1.9f, 0.1f, 0.2f, 0.3f, 0.4f};
    std::memcpy(out, place, sizeof place);
    return out;
}
void __fastcall StandSetAreaRect(void *self, void *, const int32_t *rect)
{
    Log("SetAreaRect(" + Tag(self) + "," + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
}

struct PoseStands : ShapeStands {
    shape::StandIn findNode{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn morphs{0x3ad940, &ApplyOutfitMorphs, &StandMorphs};
    shape::StandIn scale{0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &StandScaleSkeleton};
    shape::StandIn makeDynamics{0xae5840, &nGZSceneGraph::MakeDynamicsBehaviors, &StandDynamics};
    shape::StandIn attachAnimation{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttachAnimation};
    shape::StandIn relative{0xaeb2c0, &nGZSceneGraph::RelativeTransform, &StandRelativeTransform};
    shape::StandIn setAreaRect{0x62ab36, shape::OurVirtualBody<cGZWin>(&cGZWin::SetAreaRect), &StandSetAreaRect};
};

DIFF_TEST(UI_WinPersonHead_AttachHead, 0x5c3362)
{
    PoseStands stands;
    const auto attach = [&](const std::string &what, bool hasModel, auto prepare) {
        Both<PoseScene>(ctx, what, [&](PoseScene &s) {
            gBaseAnswer = true;
            s.Make();
            s.Put(0x104, s.root);
            s.Put(0x120, s.animManager);
            s.Put(0x128, s.queue);
            s.Put(0x174, s.person);
            const int32_t area[] = {10, 20, 110, 100};
            std::memcpy(s.TheHead()->mArea, area, sizeof area);
            s.data = {{0x3a, 0x20}, {0x51, 40}, {0xba, 0}};
            prepare(s);
            gLogRefs = true;
            using Attach = bool(__thiscall *)(Head *, void *, float);
            const bool attached = s.Run<Attach>(0x5c3362, &Head::AttachHead, hasModel ? s.skeleton.get() : nullptr, 1.125f);
            gLogRefs = false;
            Log("attached " + N(attached));
        });
    };
    for (const int species : {-1, 0, 1, 2, 3, 4}) {
        for (const int age : {-1, 0, 1, 2, 3, 0xf, 0x10, 0x12, 0x13, 0x33}) {
            attach("species " + N(species) + " age " + N(age), true, [&](PoseScene &s) {
                s.data[0xba] = uint16_t(species);
                s.data[0x3a] = uint16_t(age);
                s.data[0x51] = uint16_t(age * 100 - 7);
            });
        }
    }
    attach("no model", false, [](PoseScene &) {});
    attach("a model before", true, [](PoseScene &s) {
        s.Put(0x178, s.shapeNode);
        s.Put(0x170, s.headNode);
    });
    attach("no person", true, [](PoseScene &s) { s.Take(0x174, s.person); });
    attach("no head", true, [](PoseScene &s) { s.hasHead = false; });
    attach("not shown", true, [](PoseScene &) { gBaseAnswer = false; });
    attach("no dynamics", true, [](PoseScene &s) { s.hasDynamics = false; });
    attach("no queue", true, [](PoseScene &s) { s.Take(0x128, s.queue); });
}

// ---- The real base ----------------------------------------------------------------------------------------------------

bool __fastcall StandWindowActivate(void *)
{
    Log("cGZWin::Activate");
    return true;
}
void __fastcall StandWindowSetArea(void *, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    Log("cGZWin::SetArea(" + N(left) + "," + N(top) + "," + N(right) + "," + N(bottom) + ")");
}
void __fastcall StandWindowSetFlag(void *, void *, uint32_t flag, uint32_t value)
{
    Log("cGZWin::SetFlag(" + Hex(flag) + "," + Hex(value & 0xff) + ")");
}

// The head with cTSWinSceneDBShape's own Activate, SetScene and GetScene (CP#82).
DIFF_TEST(UI_WinPersonHead_BaseSceneDBShapeDispatch, 0x5c29ee)
{
    HeadStands stands;
    shape::StandIn activate{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandWindowActivate};
    shape::StandIn setArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandWindowSetArea};
    shape::StandIn setFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandWindowSetFlag};
    Both<FilledScene>(ctx, "activated", [&](FilledScene &s) {
        s.Make();
        s.com.Do(3, 3, [&s](const uint32_t *a) {
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            Thing *const made = a[0] == 0x25232b11   ? &s.sceneNode
                                : a[0] == 0xdca76dbb ? &s.viewer
                                : a[0] == 0x65246462 ? &s.root
                                                     : nullptr;
            if (made == nullptr) return Al(false);
            made->HandOut(a[2]);
            return Al(true);
        });
        s.sceneNode.Say(45, "AddChild", "p");
        s.viewer.Do(91, 1, [](const uint32_t *) { return 0u; });
        s.viewer.Say(97, "SetRenderType", "x");
        s.viewer.Do(110, 1, [](const uint32_t *a) {
            At<uint32_t>(a[0])[0] = 640;
            At<uint32_t>(a[0])[1] = 480;
            return a[0];
        });
        s.viewer.Say(124, "ResizeEntries", "d");
        s.viewer.Do(128, 5, [](const uint32_t *) { return 0u; });
        s.viewer.Say(132, "SetPerspective", "xx");
        s.AskBool("activate", kWindow, Slot(&cIGZWin::Activate));
        Log("scene " + Tag(s.Ask<void *>(kShape, Slot(&ShapeFace::GetScene))) + " animates " + N(s.Field<uint8_t>(0x12c)));
        s.Ask<void>(kShape, Slot(&ShapeFace::SetScene), s.sceneNode.get());
    });
}

} // namespace head_test
