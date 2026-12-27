// Differential tests for the parts the pet dialogs are made of (lane 261226o): the images of items (src/ui/ItemImages.h),
// what they ask about a neighbour (src/ui/NeighborCatalog.h), the one-item picture, the personality and learned-behaviour
// controls (src/ui/cTSUISimpleThumbnail.h, cTSUITraitsCtrl.h, cTSUILearnedBehaviorsListCtrl.h), the Sim a control holds
// (src/misc/SmallVirtuals.h), the list-box methods only these dialogs call (src/ui/cTSUIWinListBox.h) and the two base
// dialog methods (src/ui/PetDialogShared.h). The world: tests/ui_clothing_dialogs_fx.h, tests/ui_pet_dialogs_fx.h.
//
// Narrowings (what the original does that is not compared; the last addresses are the instructions):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
//  - 0x54a1c0 (GetPetValue): of the tree's four arguments only the first, the pet, is compared (set at 0x54a23d); the others
//    are whatever is on the original's stack. Ours passes zeros.
// Preconditions (what the original reads through unchecked):
//  - 0x7d6382 (GetItemImage): an item, 0x7d63a1.
//  - 0x7c5d6d (cTSUISimpleThumbnail::Attach): a window, 0x7c5d99.
//  - 0x54a1c0 (GetPetValue): the globals and the object table's module, 0x54a1d6 and 0x54a1dd.

#include "ui_overlay_fx.h"
#include "ui_pet_dialogs_fx.h"

#include "misc/SmallVirtuals.h"
#include "sg/cCustomEventHandler2.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ItemImages.h"
#include "ui/NeighborCatalog.h"
#include "ui/ObjectPicture.h"
#include "ui/PetDialogShared.h"
#include "ui/cTSUILearnedBehaviorsListCtrl.h"
#include "ui/cTSUISimpleThumbnail.h"
#include "ui/cTSUITraitsCtrl.h"

extern "C" const uint8_t cTSUISimCtrl_Destructor;

namespace clothing_test {
namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUISimpleThumbnail+0", cTSUISimpleThumbnail::kOriginalVTable, &cTSUISimpleThumbnail::OwnVTable},
    {"cTSUITraitsCtrl+0", cTSUITraitsCtrl::kOriginalVTable, &cTSUITraitsCtrl::OwnVTable},
    {"cTSUILearnedBehaviorsListCtrl+0", cTSUILearnedBehaviorsListCtrl::kOriginalVTable,
     &cTSUILearnedBehaviorsListCtrl::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- Images ----------------------------------------------------------------------------------------------------------

constexpr ThumbnailSize kSizes[] = {{44, 33}, {0, 33}, {44, 0}, {-1, 5}, {5, -1}};

DIFF_TEST(PetWidgets_ItemImages, 0x7d6382)
{
    PetStands stands;
    using ItemFn = bool(__cdecl *)(cIGZUnknown *, void **, const ThumbnailSize *);
    const auto run = [&](int kind, int variant, const ThumbnailSize &size) {
        // 0 a behaviour, 1 and 2 an overlay, 3 a definition, 4 and 5 an object, 6 nothing the function knows
        return [&ctx, kind, variant, size](World &world, Pets &pets) {
            Thing *item;
            {
                const InFake inFake;
                OverlayThing &overlay = NewOverlay(world, variant == 1 ? 0x99 : 0x11);
                overlay.ages = 0x10;
                overlay.genders = 1;
                overlay.species = 2;
                BehaviorThing &behavior = pets.NewBehavior("sit", 0x51);
                if (variant == 1) behavior.definition = nullptr;
                Thing &selector = world.New<Thing>("selector");
                selector.faces[cTSObjectSelector::kInterfaceId] = &selector;
                Thing &object = world.New<Thing>("object");
                object.faces[cTSObject::kIidITSObject] = &object;
                object.Get(&cITSObject::GetObjectInfo, [&world] { return U(world.info.get()); });
                overlay.mesh.faces[OverlayThing::Mesh::kInterfaceId] = &overlay.mesh;
                overlay.texture.faces[OverlayThing::Texture::kInterfaceId] = &overlay.texture;
                Thing *const items[] = {&behavior, &overlay.mesh, &overlay.texture, &selector,
                                        &object,   &object,       &world.lot};
                item = items[kind];
                pets.drawsOwnPictures = kind == 4;
                pets.hasThumbnails = variant != 2;
                pets.draws = variant != 3;
            }
            void *image = nullptr;
            const bool got = SideOf<ItemFn>(world, 0x7d6382, &GetItemImage)(item->As<cIGZUnknown>(),
                                                                          variant == 4 ? nullptr : &image, &size);
            Log("got " + N(got) + " " + Tag(image));
        };
    };
    for (int kind = 0; kind < 7; ++kind) {
        for (int variant = 0; variant < 5; ++variant) {
            for (const ThumbnailSize &size : kSizes) {
                const std::string what =
                    "kind " + N(kind) + " variant " + N(variant) + " " + N(size.width) + "x" + N(size.height);
                const auto log = EachSide(ctx, what, run(kind, variant, size));
                if (variant == 0 && Has(log, "got 1 image") != (kind != 6)) ctx.Fail("%s: images", what.c_str());
            }
        }
    }
}

DIFF_TEST(PetWidgets_ItemImageParts, 0x7d64f8)
{
    PetStands stands;
    const ThumbnailSize size{40, 30};
    for (const bool hasSubject : {true, false}) {
        for (const bool hasOut : {true, false}) {
            EachSide(ctx, "subject " + N(hasSubject) + " out " + N(hasOut), [&](World &world, Pets &pets) {
                OverlayThing *overlay;
                BehaviorThing *behavior;
                {
                    const InFake inFake;
                    overlay = &NewOverlay(world, 0x11);
                    behavior = &pets.NewBehavior("sit", 0x51);
                }
                void *image = nullptr;
                void **const out = hasOut ? &image : nullptr;
                const auto of = [&](Thing &subject) { return hasSubject ? subject.get() : nullptr; };
                bool got = SideOf(world, 0x7d64f8, &GetBehaviorImage)(static_cast<cITSLearnedBehavior *>(of(*behavior)),
                                                                     out, &size);
                Log("behaviour " + N(got) + " " + Tag(image));
                image = nullptr;
                got = SideOf(world, 0x7d6563, &GetOverlayImage)(static_cast<OverlayThing::Mesh *>(of(overlay->mesh)), out,
                                                                &size);
                Log("overlay " + N(got) + " " + Tag(image));
                image = nullptr;
                got = SideOf(world, 0x7d60a0, &GetOverlayEntryImage)(static_cast<cITSSkinEntryBase *>(of(*overlay)), out,
                                                                     &size);
                Log("entry " + N(got) + " " + Tag(image));
            });
        }
    }
}

// The copies of functions we have: an interface asked for (0x7d6066, 0x5b4484) and the thumbnail service (0x7d658b).
DIFF_TEST(PetWidgets_Copies, 0x7d6066)
{
    PetStands stands;
    for (const uint32_t rva : {0x7d6066u, 0x5b4484u}) {
        for (const uint32_t iid : {cIGZBuffer::kIid, 0xdeadbeefu}) {
            EachSide(ctx, "query " + Hex(rva) + " " + Hex(iid), [&](World &world, Pets &pets) {
                Thing *image;
                {
                    const InFake inFake;
                    image = &pets.NewImage("image");
                }
                const auto answer = SideOf(world, rva, &nTSSG::QueryCounted)(image->As<cIGZUnknown>(), iid, 0);
                void *held;
                std::memcpy(&held, &answer, sizeof held);
                Log("answer " + Tag(held) + " counts " + world.CountsText());
            });
        }
    }
    for (const bool has : {true, false}) {
        EachSide(ctx, "service " + N(has), [&](World &world, Pets &pets) {
            pets.hasThumbnails = has;
            Log("service " + Tag(SideOf(world, 0x7d658b, &GetThumbnailService)()));
        });
    }
}

// ---- Neighbours ------------------------------------------------------------------------------------------------------

DIFF_TEST(PetWidgets_NeighborNames, 0x54a640)
{
    PetStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        const auto log = EachSide(ctx, "variant " + N(variant), [&](World &world, Pets &pets) {
            NeighborThing *pet;
            {
                const InFake inFake;
                pet = &pets.New(7, "Rex");
                pet->hasDefinition = variant != 1;
                pet->hasName = variant != 2;
                pet->hasTexts = variant != 3;
                pet->namesAreTaken = variant != 4;
                if (variant != 5) pet->texts.faces[cITSCatalogResource::kIid] = &pet->texts;
            }
            auto *const neighbor = variant == 6 ? nullptr : pet->As<cITSNeighbor>();
            cRZString name("before");
            const bool got = SideOf(world, 0x54a640, &GetNeighborName)(neighbor, &name);
            Log("name " + N(got) + " " + name.ToChar());
            cRZString other("Fido");
            Log("renamed " + N(SideOf(world, 0x54b730, &SetNeighborName)(neighbor, &other)));
        });
        if (variant == 0 && (!Has(log, "name 1 Rex") || !Has(log, "SetName(\"Fido\")"))) ctx.Fail("no name");
    }
}

// An object's RunTreeByName.
bool gTreeRuns;
uint32_t __fastcall RunTree(void *self, void *, void *owner, uint32_t subject, const char *tree, const uint16_t *arguments,
                            uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    const InFake inFake;
    Log(Tag(self) + ".RunTreeByName(" + Tag(owner) + "," + Hex(subject) + "," + tree + "," + Hex(result) + "," + Hex(flag) +
        "," + Hex(keepTemps & 0xff) + ")");
    Log("arguments " + N(arguments[0]));
    return Answered<bool>(gTreeRuns);
}

DIFF_TEST(PetWidgets_PetValue, 0x54a1c0)
{
    PetStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        gTreeRuns = variant != 1;
        const auto log = EachSide(ctx, "variant " + N(variant), [&](World &world, Pets &pets) {
            ServiceRefVector objects{nullptr, nullptr, nullptr};
            NeighborThing *pet;
            {
                const InFake inFake;
                pet = &pets.New(0x1234, "Rex");
                Thing &definition = world.New<Thing>("definition");
                Thing &global = world.New<Thing>("globalDefinition");
                Thing &plain = world.New<Thing>("plain"), &bare = world.New<Thing>("bare");
                Thing &first = world.New<Thing>("first"), &second = world.New<Thing>("second");
                Thing &owner = world.New<Thing>("owner");
                using Definition = ifaces::cITSObjectDefinition;
                definition.Get(&Definition::GetField, [](const uint32_t *a) { return a[0] == 0x2a ? 2u : 1u; });
                global.Get(&Definition::GetField, [](const uint32_t *a) { return a[0] == 0x2a ? 1u : 0u; });
                for (Thing *object : {&plain, &bare, &first, &second}) {
                    Thing *const its = object == &plain ? &definition : object == &bare ? nullptr : &global;
                    object->Get(&cITSObject::GetAttributeTable, [its] { return its != nullptr ? U(its->get()) : 0u; });
                    object->Get(&cITSObject::GetTreeOwner, [&owner] { return U(owner.get()); });
                    object->Get(&cITSObject::GetObjectId, [] { return 0x321; });
                    object->Get(&cITSObject::GetArgument, [](const uint32_t *a) { return a[0] == 0 ? 0xff9cu : 9u; });
                    pets.tables.push_back(std::make_unique<TallTable>(
                        *object, std::initializer_list<std::pair<int, void *>>{
                                     {SlotOf(&cITSObject::RunTreeByName), reinterpret_cast<void *>(&RunTree)}}));
                }
                world.objects.Get(&cIEdithObjectModule::GetAllObjectsVector, [&objects] { return U(&objects); });
                if (variant != 2) {
                    objects.PushBack(nullptr);
                    objects.PushBack(bare.get());
                    objects.PushBack(plain.get());
                }
                if (variant < 2 || variant == 5) objects.PushBack(first.get());
                if (variant == 5) objects.PushBack(second.get());
            }
            Log("value " + N(SideOf(world, 0x54a1c0, &GetPetValue)(variant == 6 ? nullptr : pet->As<cITSNeighbor>())));
            const InFake inFake;
            objects.ReleaseAndFree();
        });
        if (variant == 0 && (!Has(log, "arguments 4660") || !Has(log, "value -100"))) ctx.Fail("no value");
    }
}

// ---- The widgets -----------------------------------------------------------------------------------------------------

// A widget in a world, made by the side's constructor in memory filled with garbage.
template <class T> struct Widget : World {
    Pets pets;
    T *d = nullptr;
    Entry destroy;

    Widget(difftest::Context &context, int whichSide, const Entry &constructor, const Entry &destructor)
        : World(context, whichSide, true), pets(*this), destroy(destructor)
    {
        void *memory = ::operator new(T::kSize);
        std::memset(memory, 0xa7, T::kSize);
        d = static_cast<T *>(memory);
        Call<void *>(constructor);
        names[d] = "self";
        const auto ofSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(d, 0), ofSide, T::kOriginalVTable)));
    }
    template <class R, class... Args> R Call(const Entry &entry, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        const Fn fn = side == 0 ? ctx.Original<Fn>(entry.rva) : reinterpret_cast<Fn>(const_cast<void *>(entry.ours));
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            fn(d, args...);
            blocks += long(counter.Blocks());
        } else {
            const R result = fn(d, args...);
            blocks += long(counter.Blocks());
            return result;
        }
    }
    virtual std::string Fields() = 0;
    void Dump(const char *when)
    {
        Log(std::string(when) + ": " + Fields());
        Log(std::string(when) + ": counts " + CountsText());
    }
    void Finish()
    {
        Dump("end");
        T *const object = d;
        Log(Call<void *>(destroy, 0u) == object ? "destroyed" : "answers another");
        Log("counts " + CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
        ::operator delete(static_cast<void *>(object));
    }
};
template <class S> void Run(difftest::Context &ctx, const std::string &what, const std::function<void(S &)> &body)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        S scene(ctx, side);
        body(scene);
        scene.Finish();
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, what, logs[0], logs[1]);
    if (logs[1].back().find("blocks 0/0") == std::string::npos)
        ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].back().c_str());
}
// By the destructor itself, and by the deleting one with flag 1, which frees the block too.
template <class S>
void Destroyed(difftest::Context &ctx, uint32_t destructorRva, const uint8_t *destructor, uint32_t size,
               const std::function<void(S &)> &fill)
{
    for (const bool deletes : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            S scene(ctx, side);
            fill(scene);
            void *const object = scene.d;
            if (deletes) {
                shape::DeleteRecorder recorder;
                recorder.Begin();
                scene.template Call<void *>(scene.destroy, 1u);
                recorder.End();
                if (recorder.Count() == 0 || !recorder.Is(recorder.Count() - 1, object, size))
                    ctx.Fail("not deleted: side %d", side);
                recorder.Release();
            } else {
                scene.template Call<void>(Entry{destructorRva, 0, -1, destructor});
                ::operator delete(object);
            }
            Log("counts " + scene.CountsText());
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "destroyed " + N(deletes), logs[0], logs[1]);
    }
}

using SA = cTSUISimpleThumbnailAdapters;
const Entry kPictureAttach{0x7c5d6d, 0, -1, Code(&SA::Attach)}, kPictureSetItem{0x7c5e59, 0, -1, Code(&SA::SetItem)},
    kPictureSetImage{0x7c5e0d, 0, -1, Code(&SA::SetImage)}, kPictureWidth{0x7c5d54, 0, -1, Code(&SA::GetWidth)},
    kPictureHeight{0x7c5d19, 0, -1, Code(&SA::GetHeight)}, kPictureSize{0x7c5d32, 0, -1, Code(&SA::GetSize)};

struct PictureScene : Widget<cTSUISimpleThumbnail> {
    BitmapThing *picture, *shape;
    Thing *mask;
    PictureScene(difftest::Context &context, int whichSide)
        : Widget(context, whichSide, {0x7c5c7a, 0, -1, &cTSUISimpleThumbnail_Constructor},
                 {0x7c5cfa, 0, 0, Code(&SA::DeletingDestructor)})
    {
        const InFake inFake;
        picture = &pets.NewPicture("picture", 0x31, window);
        shape = &pets.NewPicture("shape", 0x32, window);
        mask = &pets.NewImage("mask");
        shape->image = mask;
    }
    std::string Fields() override { return "picture " + RefText(d->mPicture) + " mask " + RefText(d->mMask); }
    void Attach(uint32_t pictureId, uint32_t maskId) { Call<void>(kPictureAttach, window.get(), pictureId, maskId); }
    void Measure()
    {
        ThumbnailSize size{-7, -7};
        Log("answers it " + N(Call<ThumbnailSize *>(kPictureSize, &size) == &size));
        Log("size " + N(size.width) + "x" + N(size.height) + " " + N(Call<int32_t>(kPictureWidth)) + "x" +
            N(Call<int32_t>(kPictureHeight)));
    }
};

DIFF_TEST(PetWidgets_SimpleThumbnail, 0x7c5d6d)
{
    PetStands stands;
    for (int variant = 0; variant < 5; ++variant) {
        Run<PictureScene>(ctx, "variant " + N(variant), [&](PictureScene &s) {
            BehaviorThing *behavior;
            Thing *image;
            {
                const InFake inFake;
                behavior = &s.pets.NewBehavior("sit", 0x51);
                image = &s.pets.NewImage("another");
                if (variant == 2) s.shape->image = nullptr;
                if (variant == 4) s.pets.draws = false;
            }
            s.Measure();
            if (variant == 3) s.Attach(0x41, 0x42); // no such children
            else s.Attach(0x31, variant == 1 ? 0 : 0x32);
            s.Dump("attached");
            s.Measure();
            s.Call<void>(kPictureSetItem, behavior->get());
            s.Call<void>(kPictureSetItem, s.lot.get()); // of no kind with an image
            s.Call<void>(kPictureSetItem, static_cast<void *>(nullptr));
            s.Call<void>(kPictureSetImage, image->get());
            s.Call<void>(kPictureSetImage, static_cast<void *>(nullptr));
            if (variant == 0) {
                Expect(s, Logged("ApplyAlphaMask(mask,image0)"), "the image is cut");
                Expect(s, Logged("SetVisible(0x0)"), "it is hidden without one");
                s.Attach(0x32, 0x31); // again, the other way round
                s.Dump("attached again");
            }
        });
    }
    Destroyed<PictureScene>(ctx, 0x7c5ca4, &cTSUISimpleThumbnail_Destructor, cTSUISimpleThumbnail::kSize,
                            [](PictureScene &s) { s.Attach(0x31, 0x32); });
}

using RA = cTSUITraitsCtrlAdapters;
const Entry kTraitsAttach{0x7c6aea, 0, -1, Code(&RA::Attach)}, kTraitsClear{0x7c6b5a, 0, -1, Code(&RA::Clear)},
    kTraitsShow{0x7c6bb6, 0, -1, Code(&RA::ShowNeighbor)};

struct TraitsScene : Widget<cTSUITraitsCtrl> {
    TraitsScene(difftest::Context &context, int whichSide)
        : Widget(context, whichSide, {0x7c6a60, 0, -1, &cTSUITraitsCtrl_Constructor},
                 {0x7c6acb, 0, 0, Code(&RA::DeletingDestructor)})
    {
    }
    std::string Fields() override
    {
        std::string text = "traits";
        for (const auto &trait : d->mTraits) text += " " + RefText(trait);
        return text;
    }
    void HaveTraits(uint32_t firstId, uint32_t without)
    {
        const InFake inFake;
        for (uint32_t i = 0; i < 6; ++i)
            if (i != without) NewWindow("trait" + N(i), firstId + i, window);
    }
};

DIFF_TEST(PetWidgets_Traits, 0x7c6bb6)
{
    PetStands stands;
    for (const uint32_t without : {9u, 0u, 2u, 4u}) {
        Run<TraitsScene>(ctx, "without " + N(without), [&](TraitsScene &s) {
            s.HaveTraits(0x40, without);
            Log("no window " + N(s.Call<int32_t>(kTraitsAttach, static_cast<void *>(nullptr), 0x40u)));
            s.Call<void>(kTraitsClear); // nothing to clear yet
            Log("found " + N(s.Call<int32_t>(kTraitsAttach, s.window.get(), 0x40u)));
            s.Dump("attached");
            NeighborThing *pet;
            {
                const InFake inFake;
                pet = &s.pets.New(7, "Rex");
            }
            for (const uint32_t traits : {0u, 0x3ffu, 0x155u, 0x2aau, 0x1e4u, 0xfc00u}) {
                pet->attributes[cTSUITraitsCtrl::kTraitsAttribute] = uint16_t(traits);
                Log("traits " + Hex(traits));
                s.Call<void>(kTraitsShow, pet->get());
            }
            pet->isPet = false;
            Log("a human");
            s.Call<void>(kTraitsShow, pet->get());
            Log("nobody");
            s.Call<void>(kTraitsShow, static_cast<void *>(nullptr));
            s.Call<void>(kTraitsClear);
        });
    }
    Destroyed<TraitsScene>(ctx, 0x7c6a8a, &cTSUITraitsCtrl_Destructor, cTSUITraitsCtrl::kSize, [](TraitsScene &s) {
        s.HaveTraits(0x40, 9);
        s.Call<int32_t>(kTraitsAttach, s.window.get(), 0x40u);
    });
}

using LA = cTSUILearnedBehaviorsListCtrlAdapters;
const Entry kLearnedAttach{0x78009a, 0, -1, Code(&LA::Attach)}, kLearnedSetSim{0x780251, 0, -1, Code(&LA::SetSim)},
    kLearnedRefresh{0x780156, 0, -1, Code(&LA::Refresh)};

struct LearnedScene : Widget<cTSUILearnedBehaviorsListCtrl> {
    WindowThing *text;
    ListBoxThing *list;
    NeighborThing *pet;
    LearnedScene(difftest::Context &context, int whichSide)
        : Widget(context, whichSide, {0x77ffe2, 0, -1, &cTSUILearnedBehaviorsListCtrl_Constructor},
                 {0x78007b, 0, 0, Code(&LA::DeletingDestructor)})
    {
        const InFake inFake;
        text = &NewWindow("nothing", 0x101, window);
        text->caption.FromChar("<%s>");
        list = &pets.NewListBox("list", 0x102, window);
        pet = &pets.New(7, "Rex");
        person.faces[cITSPerson::kIid] = &person;
        pets.HavePersonLearn();
        simObject.Get(&cITSObject::GetObjectInfo, [this] { return U(pet->definition.get()); });
    }
    std::string Fields() override
    {
        return "text " + RefText(d->mNothingText) + " format " + d->mNothingFormat.ToChar() + " list " +
               Tag(d->mList.mListBox) + " sim " + Tag(d->mList.mSim.mObject) + " mask " + Hex(d->mList.mTypeMask);
    }
};

DIFF_TEST(PetWidgets_LearnedBehaviors, 0x780156)
{
    PetStands stands;
    for (int variant = 0; variant < 5; ++variant) {
        Run<LearnedScene>(ctx, "variant " + N(variant), [&](LearnedScene &s) {
            if (variant == 1) s.window.parts.erase({0x101, ::cIGZWin::kIid});
            if (variant == 2) s.window.parts.erase({0x102, cITSWinListBox::kIid});
            if (variant == 3) s.pet->hasName = false;
            Log("no window " + N(s.Call<bool>(kLearnedAttach, static_cast<void *>(nullptr), 0x100u)));
            s.Call<void>(kLearnedRefresh);
            Log("attached " + N(s.Call<bool>(kLearnedAttach, s.window.get(), 0x100u)));
            s.Dump("attached");
            s.Call<void>(kLearnedSetSim, s.pet->get(), 1u);
            s.Dump("a pet that has learned nothing");
            if (variant == 0) Expect(s, Logged("nothing.SetCaption(<Rex>)"), "the sentence names the pet");
            {
                const InFake inFake;
                for (const char *name : {"sit", "heel"})
                    s.pet->learned.behaviors.push_back(&s.pets.NewBehavior(name, uint32_t(name[0])));
                s.pets.ofPerson.behaviors = {s.pet->learned.behaviors[1]};
            }
            s.Call<void>(kLearnedRefresh);
            if (variant == 0) Expect(s, s.list->rows.size() == 2, "both are listed");
            s.Call<void>(kLearnedSetSim, s.person.get(), 0u);
            s.Dump("not refreshed");
            s.Call<void>(kLearnedRefresh);
            s.pets.ofPerson.behaviors.clear();
            s.Call<void>(kLearnedRefresh);
            s.Call<void>(kLearnedSetSim, s.lot.get(), 1u); // neither person nor neighbour
            s.Call<void>(kLearnedSetSim, static_cast<void *>(nullptr), 1u);
        });
    }
    Destroyed<LearnedScene>(ctx, 0x780021, &cTSUILearnedBehaviorsListCtrl_Destructor,
                            cTSUILearnedBehaviorsListCtrl::kSize, [](LearnedScene &s) {
                                s.Call<bool>(kLearnedAttach, s.window.get(), 0x100u);
                                s.Call<void>(kLearnedSetSim, s.pet->get(), 1u);
                            });
}

// Calls a function of the side with a `this`.
template <class R, class... Args, class Ours>
R CallOn(World &world, uint32_t rva, Ours ours, void *self, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    const Fn fn = world.side == 0 ? world.ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(Code(ours)));
    return fn(self, args...);
}

// The Sim a control holds: its destructor (0x77f779) and deleting destructor (0x77f908).
DIFF_TEST(PetWidgets_SimCtrl, 0x77f779)
{
    Stands stands;
    for (const bool holds : {true, false}) {
        for (const int how : {0, 1, 2}) {
            EachSide(ctx, "holds " + N(holds) + " how " + N(how), [&](World &world, Pets &) {
                auto *const block = static_cast<uint32_t *>(::operator new(sizeof(cTSUISimCtrl)));
                block[0] = 0xa7a7a7a7;
                block[1] = holds ? U(world.person.get()) : 0;
                if (how == 0) {
                    CallOn<void>(world, 0x77f779, &cTSUISimCtrl_Destructor, block);
                    ::operator delete(block);
                    return;
                }
                const void *const answer =
                    CallOn<void *>(world, 0x77f908, &cTSUISimCtrlAdapters::DeletingDestructor, block, how == 1 ? 0u : 1u);
                Log("answers it " + N(answer == block));
                if (how == 1) ::operator delete(block);
            });
        }
    }
}

// ---- The list boxes --------------------------------------------------------------------------------------------------

namespace BA = cTSUIWinListBoxAdapters;
namespace SL = cTSWinSimListBoxAdapters;

DIFF_TEST(PetWidgets_ListBoxControl, 0x7d5914)
{
    PetStands stands;
    for (int variant = 0; variant < 3; ++variant) {
        EachSide(ctx, "variant " + N(variant), [&](World &world, Pets &pets) {
            ListBoxThing *list, *other;
            {
                const InFake inFake;
                list = &pets.NewListBox("list", 1, world.window);
                other = &pets.NewListBox("other", 2, world.window);
            }
            alignas(4) uint8_t memory[sizeof(cTSUIWinListBox)];
            std::memset(memory, 0xa7, sizeof memory);
            CallOn<void *>(world, 0x7d58e8, &BA::Ctor, memory, variant == 1 ? other->get() : nullptr);
            auto *const box = reinterpret_cast<cTSUIWinListBox *>(memory);
            const auto dump = [&](const char *what) {
                Log(std::string(what) + " " + Tag(box->mListBox) + " " + world.CountsText());
            };
            const auto attach = [&](void *control) {
                Log("attached " + N(CallOn<bool>(world, 0x7d5914,
                                                 static_cast<bool(__fastcall *)(cTSUIWinListBox *, void *, cITSWinListBox *)>(
                                                     &BA::Attach),
                                                 memory, control)));
                dump("holds");
            };
            cTSUIPropertyTable props;
            const auto attachWith = [&](void *control) {
                Log("attached with " +
                    N(CallOn<bool>(world, 0x7d598a, &BA::AttachWithProperties, memory, control, &props)));
                dump("holds");
            };
            CallOn<void>(world, 0x7d5d65, &BA::SetShown, memory, 1u);
            attach(nullptr);
            attach(list->get());
            for (const uint32_t shown : {1u, 0u}) CallOn<void>(world, 0x7d5d65, &BA::SetShown, memory, shown);
            attach(list->get());
            attachWith(other->get());
            if (variant == 2) attachWith(nullptr);
            CallOn<void>(world, 0x7d5d8f, &BA::Detach, memory);
            dump("detached");
            CallOn<void>(world, 0x7d5d8f, &BA::Detach, memory);
        });
    }
}

// The Sim the list is for: none, a human, a pet, or known as a pet neighbour only.
enum class ListOwner { None, Human, Pet, PetNeighbor };

void ListSims(World &world, Pets &pets, ListOwner kind, int variant)
{
    ListBoxThing *list;
    std::set<int32_t> ids;
    {
        const InFake inFake;
        list = &pets.NewListBox("list", 1, world.window);
        NeighborThing &owner = pets.New(world.simRow, "Ann");
        owner.hasTable = variant != 1;
        if (kind == ListOwner::PetNeighbor) owner.attributes[0xba] = 1;
        world.person.Get(&cITSPerson::GetPersonData, [kind](const uint32_t *a) {
            return a[0] == 0xba && a[1] == 1 ? 0x77770000u | uint32_t(kind == ListOwner::Pet) : 0x7777u;
        });
        for (uint16_t id = 1; id <= 13; ++id) {
            NeighborThing &made = pets.New(id, "pet" + N(id));
            made.attributes[0xba] = id % 3 == 0 ? 0 : 1;
            ids.insert(id);
            const uint32_t bit = 1u << (id - 1);
            owner.relationships[id] = variant == 3 ? bit | bit << 1 | bit << 2 : bit;
        }
        owner.relationships[13] = 0;
        owner.relationships[3] = 0x10; // a friend that is no pet
        pets.New(14, "pet14");         // the owner has nothing with this one
        ids.insert({14, 77});          // 77 is nobody
    }
    alignas(4) uint8_t memory[cTSWinSimListBox::kSize];
    std::memset(memory, 0xa7, sizeof memory);
    CallOn<void *>(world, 0x7da30a, &SL::Ctor, memory, variant == 2 ? nullptr : list->get());
    auto *const box = reinterpret_cast<cTSWinSimListBox *>(memory);
    if (variant != 4) {
        const InFake inFake;
        for (uint32_t i = 0; i < cTSWinSimListBox::kIconCount; ++i)
            pets.NewImage("icon" + N(i)).HandOut(U(&box->mImages[i].mObject));
    }
    const auto refresh = [&] { CallOn<void>(world, 0x7da4a4, &SL::Refresh, memory); };
    const auto setPerson = [&](void *person) {
        CallOn<void>(world, 0x7da682, &SL::SetPerson, memory, person);
        Log("person " + RefText(box->mPerson) + " " + RefText(box->mNeighbor) + " " + RefText(box->mRelationships) + " " +
            world.CountsText());
    };
    const auto setIds = [&](const void *set, bool refreshes) {
        CallOn<void>(world, 0x7c5f21, &SL::SetIds, memory, set, uint32_t(refreshes));
        Log("rows " + N(list->rows.size()) + " own ids " + N(box->mOwnIds ? int64_t(box->mOwnIds->size()) : -1));
    };
    const auto chosen = [&] {
        Log("chosen " + N(CallOn<uint32_t>(world, 0x7da492, &SL::GetSelectedNeighborId, memory)));
    };
    refresh(); // nobody to list
    if (kind != ListOwner::None) {
        setPerson(world.person.get());
        setPerson(world.person.get()); // again
        if (kind == ListOwner::PetNeighbor) box->mPerson = nullptr;
    }
    if (variant == 5) pets.hasManager = false;
    setIds(&ids, false);
    setIds(&ids, true);
    chosen();
    if (list->rows.size() > 2) list->rows[2].selected = true;
    chosen();
    const std::vector<int32_t> shared{3, 2};
    if (variant == 6) {
        box->mSharedIds = &shared;
        refresh();
        setIds(&ids, true);
    }
    {
        const InFake inFake;
        ids = {2};
    }
    setIds(&ids, true);
    setIds(nullptr, true);
    setPerson(nullptr);
    CallOn<void>(world, 0x7da367, &SL::Dtor, memory);
    const InFake inFake;
    ids.clear();
}

DIFF_TEST(PetWidgets_SimList, 0x7da4a4)
{
    PetStands stands;
    for (const ListOwner kind : {ListOwner::None, ListOwner::Human, ListOwner::Pet, ListOwner::PetNeighbor}) {
        for (int variant = 0; variant < 7; ++variant) {
            const auto log = EachSide(ctx, "owner " + N(int(kind)) + " variant " + N(variant),
                                      [&](World &world, Pets &pets) { ListSims(world, pets, kind, variant); });
            if (kind != ListOwner::Human || variant != 0) continue;
            for (int icon = 0; icon < 9; ++icon)
                if (!Has(log, ",icon" + N(icon) + ",")) ctx.Fail("icon %d is not shown", icon);
        }
    }
}

// ---- The base dialog's -----------------------------------------------------------------------------------------------

DIFF_TEST(PetWidgets_BaseDialog, 0x7b2535)
{
    PetStands stands;
    using A = pet_dialogs::BaseDialogAdapters;
    for (const bool hasWindow : {true, false}) {
        EachSide(ctx, "window " + N(hasWindow), [&](World &world, Pets &) {
            {
                const InFake inFake;
                ButtonThing &button = world.New<ButtonThing>("button", 5);
                world.Know(button.window);
                world.window.parts[{5, cIGZWinBtn::kIID}] = &button;
            }
            alignas(4) uint8_t memory[sizeof(cTSWinProcBaseDialog)] = {};
            auto *const dialog = reinterpret_cast<cTSWinProcBaseDialog *>(memory);
            dialog->mWindow.mObject = hasWindow ? world.window.As<cIGZUnknown>() : nullptr;
            for (const uint32_t id : {5u, 6u}) {
                for (const uint32_t on : {1u, 0u}) {
                    Log("shown " + N(CallOn<bool>(world, 0x7b2535, &A::ShowChild, memory, id, on)));
                    Log("on " + N(CallOn<bool>(world, 0x7b25f1, &A::SetChildButtonOn, memory, id, on)));
                }
            }
        });
    }
}

} // namespace
} // namespace clothing_test
