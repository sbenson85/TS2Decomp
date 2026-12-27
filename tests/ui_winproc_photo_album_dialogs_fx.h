#pragma once
// The photo album dialogs (src/ui/cTSWinProcPhotoAlbumDialogs.h) in their world (lane 261226za): the storytelling album's of
// tests/ui_album_widgets_fx.h, the two bins as recording fakes, controls that take the real bins, the target with its
// arguments, and for the dialog that makes albums the shop's definitions, the object the painting goes on with its model, and
// stand-ins for what loads and saves the painting (tests/ui_custom_painting_helpers.cpp has those).
//
// Used by tests/ui_winproc_photo_album_dialogs.cpp and tests/ui_winproc_photo_album_dialogs_making.cpp. How the sides are
// run and what is compared: tests/ui_clothing_dialogs_fx.h. Only the factories are hooked, so "our function" of a slot is
// what our vtable holds; the private functions run through the slots.
#include "ui_album_and_viewfinder_fx.h"

#include "ifaces/GscObjectDefTable.h"
#include "sg/cObject.h"
#include "simantics/PrimAA.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithObjectDefinition.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/cTSWinProcPhotoAlbumDialogs.h"

namespace clothing_test {

using Making = cTSWinProcCreatePhotoAlbum;
using Viewing = cTSWinProcViewPhotoAlbum;

constexpr int kHears = 8, kObjectDialog = 0xc, kOwnFace = 0x10; // the faces
constexpr uint32_t kClick = 0x287259f6;
constexpr uint32_t kSnapshotsId = 0x6c855807, kShotsId = 0x4debc7e1; // the bins' controls; the viewer's shots have the first
constexpr uint32_t kFrameBitmap = 0x6ded4cb5, kNoSnapshotsId = 0xcd869748;
constexpr uint32_t kPaintingButton = 0x71, kAlbumButton = 0x72, kAddButton = 0x2c8006bf, kRemoveButton = 0xecbce67f,
                   kCloseButton = 0xcc800571;
constexpr uint32_t kNewId = 0x1a2b3c4d; // what CreateGuid makes
constexpr uint32_t kOwnGroup = 0x44440001, kSemiGlobalGroup = 0x44440002;

template <class T> Entry ProcSlot(uint32_t rva, int slot) { return SlotEntry(rva, 0, slot, T::OwnVTable()); }
template <class T> Entry HearsSlot(uint32_t rva, int slot) { return SlotEntry(rva, kHears, slot, T::OwnMsgTarget2VTable()); }
template <class T> Entry DialogSlot(uint32_t rva, int slot)
{
    return SlotEntry(rva, kObjectDialog, slot, T::OwnObjectDialogVTable());
}

// fakes: cITSWinProcSnapshotBin
struct SnapshotBinThing : Thing {
    WindowThing window{"bin.win", 1};
    uint32_t count = 2;
    SnapshotBinThing() : Thing("bin")
    {
        using Bin = cITSWinProcSnapshotBin;
        Spy(&Bin::SetAlbum, "SetAlbum");
        Spy(&Bin::Clear, "Clear");
        Spy(&Bin::Fill, "Fill");
        Get(&Bin::GetCount, [this] { return count; });
        Get(&Bin::GetWindow, [this] { return U(window.get()); });
        Spy(&Bin::ShowIndex, "ShowIndex");
        Spy(&Bin::SelectByName, "SelectByName");
    }
};
// fakes: cITSWinProcAlbumShotsBin
struct ShotsBinThing : Thing {
    WindowThing window{"shots.win", 1};
    int32_t selected = 1;
    uint32_t count = 4;
    std::string thumbnail = "tthumbnail_00000011_00000001.jpg"; // of the selected shot; none when empty
    ShotsBinThing() : Thing("shots")
    {
        using Bin = cITSWinProcAlbumShotsBin;
        Spy(&Bin::SetAlbum, "SetAlbum");
        Spy(&Bin::Refill, "Refill");
        Get(&Bin::GetWindow, [this] { return U(window.get()); });
        Get(&Bin::GetCount, [this] { return count; });
        Get(&Bin::GetSelected, [this] { return selected; });
        Spy(&Bin::Select, "Select", [this](const uint32_t *a) { return uint32_t(selected = int32_t(a[0])); });
        // Not a fake's body: what the caller's string allocates counts.
        On(SlotOf(&Bin::GetSelectedThumbnail), 1, [this](void *, const uint32_t *a) {
            if (!thumbnail.empty()) reinterpret_cast<cIGZString *>(a[0])->FromChar(thumbnail.c_str());
            return Answered<void>(0);
        });
    }
};
// fakes: cIGZWinText
struct LabelThing : Thing {
    WindowThing window{"label.win", 1};
    LabelThing() : Thing("label")
    {
        Get(&cIGZWinText::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinText::SetCaption, "SetCaption");
    }
};
// A control that takes a bin as its window procedure. fakes: cIGZWinProcHost
struct BinControl {
    uint32_t id;
    Thing host;
    WindowThing window;
    cIGZWinProc *procedure = nullptr;
    BinControl(const std::string &name, uint32_t controlId)
        : id(controlId), host(name + "Host"), window(name + "Window", controlId)
    {
    }
    // A window that goes tells its procedure and lets go of it.
    void LetGo()
    {
        cIGZWinProc *const gone = std::exchange(procedure, nullptr);
        if (gone == nullptr) return;
        WindowMessage message{};
        cc_test::CallSlot<bool>(gone, 7, window.get(), &message);
        gone->Release();
    }
};
// An object of the shop, and its definition. fakes: cITSObjectSelector, cITSObjectDefinition
struct ProductThing : Thing {
    Thing definition;
    int32_t price;
    ProductThing(const std::string &name, int32_t cost) : Thing(name), definition(name + ".definition"), price(cost)
    {
        Get(&cITSObjectSelector::GetDefinition, [this] { return U(definition.get()); });
        definition.Get(&cITSObjectDefinition::GetField, [this](const uint32_t *a) {
            if (a[0] != 0x12) Log(obj.label + ".GetField(" + Hex(a[0]) + ")");
            return uint32_t(price) | 0x7e570000u; // a price is a half word
        });
    }
};
// The model of the object the painting goes on: cIGZUnknown is a virtual base, so it is a real class here.
class PaintedModel final : public ModelSlots<103> {
public:
    int net = 0;
    virtual void ForEachSkinExtension(const char *material, const char *subset, uint32_t force) // slot 104
    {
        Log("model.ForEachSkinExtension(" + std::string(material) + "," + subset + "," + N(force & 0xff) + ")");
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++net, 2; }
    uint32_t Release() override { return --net, 1; }
};

// ---- The two scenes -------------------------------------------------------------------------------------------------

template <class T> struct PhotoAlbumScene : AlbumScene<T> {
    using World::Know;
    using World::window;
    using World::gameState;
    using AlbumScene<T>::a;
    using Scene<T>::d;

    ShotsBinThing shots;
    std::vector<std::unique_ptr<BinControl>> controlsOfBins;
    bool albumSelected = false;
    std::map<uint32_t, int16_t> targetArguments{{0, int16_t(0x8011)}, {1, int16_t(0x9022)}};

    PhotoAlbumScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor,
                    const Entry &destructor)
        : AlbumScene<T>(context, whichSide, directRoute, constructor, destructor)
    {
        const InFake inFake;
        this->names[this->Face(kHears)] = "self+8";
        // The words the original leaves as the heap had them.
        if (whichSide == 1 && (d->mUnidentified24 != 0 || d->mState != T::kIdle || d->mTarget != nullptr || d->mObject != nullptr))
            context.Fail("ours does not start idle");
        d->mUnidentified24 = 0;
        d->mState = T::kIdle;
        d->mTarget = d->mObject = nullptr;

        Know(shots);
        Know(shots.window);
        for (int i = 0; i < 4; ++i) a.NewEntry(a.album, std::string(1, "tmfn"[i]) + "|00000011_0000000" + N(i) + ".jpg");
        BitmapThing &frame = this->NewBitmap("frame", kFrameBitmap, window);
        frame.image = &a.mask;
        window.parts[{kFrameBitmap, cIGZWinBitmap::kIID}] = &frame;
        window.On(SlotOf(&Win::DestroyWindow), 1, [this](void *, const uint32_t *w) {
            Log("window.DestroyWindow(" + Tag(reinterpret_cast<void *>(w[0])) + ")");
            for (const auto &control : controlsOfBins)
                if (control->window.get() == reinterpret_cast<void *>(w[0])) control->LetGo();
            return Answered<bool>(1);
        });
        // Another album is the current one until one is selected.
        a.manager.Spy(&cIAlbumManager::SelectAlbum, "SelectAlbum", [this](const uint32_t *) { return albumSelected = true, 1u; });
        a.manager.Get(&cIAlbumManager::GetCurrentAlbum,
                      [this] { return albumSelected ? U(a.album.get()) : U(a.otherAlbum.get()); });
        a.manager.Spy(&cIAlbumManager::DeleteAlbum, "DeleteAlbum");
        a.manager.Spy(&cIAlbumManager::SaveAlbum, "SaveAlbum");
        this->target.Get(&cITSObject::GetArgument, [this](const uint32_t *w) {
            const auto it = targetArguments.find(w[0]);
            if (it == targetArguments.end()) Log("target.GetArgument(" + Hex(w[0]) + ")");
            return it == targetArguments.end() ? 0u : uint32_t(uint16_t(it->second));
        });
    }
    ~PhotoAlbumScene() override
    {
        const InFake inFake;
        controlsOfBins.clear();
    }

    void NewBinControl(const std::string &name, uint32_t id)
    {
        controlsOfBins.push_back(std::make_unique<BinControl>(name, id));
        BinControl &control = *controlsOfBins.back();
        Know(control.host);
        Know(control.window);
        a.Extend(control.window);
        control.window.parent = &window;
        control.window.width = 200;
        WindowThing &area = this->NewWindow(name + "Area", 0x1006, control.window);
        area.width = 130;
        area.height = 100;
        a.Extend(area);
        window.parts[{id, cIGZWinProcHost::kIID}] = &control.host;
        // Not a fake's body: what the bin allocates counts.
        control.host.On(SlotOf(&cIGZWinProcHost::SetWinProc), 1, [&control](void *, const uint32_t *args) {
            control.procedure = reinterpret_cast<cIGZWinProc *>(args[0]);
            Log(control.host.obj.label + ".SetWinProc");
            control.procedure->AddRef();
            WindowMessage message{};
            cc_test::CallSlot<bool>(control.procedure, 6, control.window.get(), &message);
            return Answered<bool>(1);
        });
    }
    // A thumbnail's window, by the control its bin is in.
    virtual uint32_t ShotsControl() const = 0;
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        uint32_t id = 0;
        for (WindowThing *at = parent; at != nullptr && at != &window; at = at->parent) id = at->id;
        if (id == ShotsControl()) {
            a.FillShotCell(cell);
        } else {
            a.FillSnapshotCell(cell);
        }
        return cell;
    }

    std::string AtModal() override { return "showing=" + N(d->mIsShowing) + " state=" + N(d->mState); }
    // A bin of the dialog's own has no name.
    std::string Fields() override
    {
        std::string line = "window=" + RefText(d->mWindow) + " manager=" + RefText(d->mManager) + " album=" + RefText(d->mAlbum) +
                           " showing=" + N(d->mIsShowing) + " 24=" + Hex(d->mUnidentified24) + " picture=" + TextOf(&d->mPicture) +
                           " shots=" + RefText(d->mShots) + " state=" + N(d->mState) + " target=" + Tag(d->mTarget) + " object=" +
                           Tag(d->mObject) + " heard=";
        for (const uint32_t type : d->mHeardMessages) line += Hex(type) + " ";
        return line + a.StateText();
    }
    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mManager = a.manager.As<cIAlbumManager>();
        d->mAlbum = a.album.As<cIAlbum>();
        d->mShots = shots.As<cITSWinProcAlbumShotsBin>();
        d->mTarget = this->target.template As<cITSObject>();
        d->mObject = this->boundObject.template As<cITSObject>();
        d->mIsShowing = true;
        d->mState = T::kOpen;
    }
    void Pick(const std::string &fileName)
    {
        this->Counted([&] { d->mPicture.mString = kAlbumDirectory + fileName; });
    }
    void Click(const Entry &onCommand, uint32_t button)
    {
        WindowMessage message = Message(3, kClick, button);
        this->CallBool(("OnCommand " + Hex(button)).c_str(), onCommand, window.get(), &message);
        this->Dump("clicked");
    }
    // Sends the dialog a message of the server's.
    void Hear(const Entry &doMessage, uint32_t type, const char *text = nullptr, const uint32_t *data1 = nullptr)
    {
        cRZAutoRefCount<cRZMessage2Standard> message;
        {
            const InFake inFake;
            message = nTSUI::album::NewMessage(type);
            if (data1 != nullptr) message->SetData1(*data1);
            const cRZAutoRefCount<cRZString> string(new cRZString(text != nullptr ? text : ""));
            if (text != nullptr) message->SetString(string.Get());
        }
        this->CallBool("DoMessage", doMessage, static_cast<void *>(static_cast<cIGZMessage2 *>(message.Get())));
        this->Dump("heard");
        const InFake inFake;
        message = nullptr;
    }
};

struct ViewingScene : PhotoAlbumScene<Viewing> {
    ViewingScene(difftest::Context &context, int whichSide, bool directRoute)
        : PhotoAlbumScene(context, whichSide, directRoute, {0x70b168, 0, -1, &cTSWinProcViewPhotoAlbum_Constructor},
                          ProcSlot<Viewing>(0x70b2ed, 5))
    {
        const InFake inFake;
        NewBinControl("shots", kSnapshotsId);
    }
    uint32_t ShotsControl() const override { return kSnapshotsId; }
    std::string Fields() override
    {
        return PhotoAlbumScene::Fields() + " 48=" + Hex(d->mUnidentified48) + " 54=" + Hex(d->mUnidentified54) + " 5c=" +
               RefText(d->mUnidentified5c) + " 60=" + N(int64_t(d->mUnidentified60.size()));
    }
};

struct MakingScene : PhotoAlbumScene<Making> {
    SnapshotBinThing bin;
    LabelThing label;
    Thing definitions{"definitions"}, behavior{"behavior"}, lotSegment{"lotSegment"}; // fakes: GscObjectDefTable, cITSBehavior
    ProductThing painting{"paintingProduct", 500}, book{"albumProduct", 200};
    PictureThing canvas{"canvas", 301, 200};
    ButtonThing *paintingButton, *albumButton;
    PaintedModel model;
    std::array<void *, 320> objectSlots; // cITSObject has more slots than a fake
    std::map<uint32_t, int16_t> objectArguments{{0, 4}, {1, 0}};
    bool hasProducts = true, savesTexture = true, savesMaterial = true;

    MakingScene(difftest::Context &context, int whichSide, bool directRoute);
    uint32_t ShotsControl() const override { return kShotsId; }
    std::string Fields() override;
    void TakeAll();
};
inline MakingScene *gMaking = nullptr;

inline void __fastcall SetPhaseState(void *self, void *, uint32_t state) // cITSObject's slot 296
{
    Log(Tag(self) + ".SetPhaseState(" + Hex(state) + ")");
}
inline MakingScene::MakingScene(difftest::Context &context, int whichSide, bool directRoute)
    : PhotoAlbumScene(context, whichSide, directRoute, {0x7091f5, 0, -1, &cTSWinProcCreatePhotoAlbum_Constructor},
                      ProcSlot<Making>(0x709436, 5))
{
    const InFake inFake;
    gMaking = this;
    names[&model] = "model";
    for (Thing *t : {static_cast<Thing *>(&bin), static_cast<Thing *>(&bin.window), static_cast<Thing *>(&label),
                     static_cast<Thing *>(&label.window), &definitions, &behavior, &lotSegment, static_cast<Thing *>(&painting),
                     &painting.definition, static_cast<Thing *>(&book), &book.definition, static_cast<Thing *>(&canvas)})
        Know(*t);
    NewBinControl("snapshots", kSnapshotsId);
    NewBinControl("shots", kShotsId);
    window.parts[{kNoSnapshotsId, cIGZWinText::kIID}] = &label;

    paintingButton = &NewButton("paintingButton", kPaintingButton, window);
    albumButton = &NewButton("albumButton", kAlbumButton, window);
    for (const auto &[button, id] : {std::pair{paintingButton, kPaintingButton}, {albumButton, kAlbumButton}}) {
        window.parts[{id, cIGZWinBtn::kIID}] = button;
        const char *const tooltip = id == kPaintingButton ? "Paint it" : "Bind it";
        button->Get(&cIGZWinBtn::GetTooltip, [tooltip](const uint32_t *w) {
            reinterpret_cast<cIGZString *>(w[0])->FromChar(tooltip); // short: no allocation
            return 1u;
        });
    }

    globals.Get(&cITSGlobals::GetObjectDefTable, [this] { return U(definitions.get()); });
    definitions.Get(&ifaces::GscObjectDefTable::FindRecord, [this](const uint32_t *w) {
        if (!hasProducts) return 0u;
        if (w[0] == 0xb34f535f) return U(painting.get());
        if (w[0] == 0xb2ddef6b) return U(book.get());
        Log("definitions.FindRecord(" + Hex(w[0]) + ")");
        return 0u;
    });
    com.Do(SlotOf(&cIGZCOM::CreateGuid), 1, [](const uint32_t *w) {
        Log("com.CreateGuid");
        *reinterpret_cast<uint32_t *>(w[0]) = kNewId;
        return Answered<bool>(1);
    });

    // The object the painting goes on.
    gameState.Get(&cITSGameStateController::GetCurrentLotGroupId, [] { return 0x7f000007u; });
    boundObject.Get(&cITSObject::GetArgument, [this](const uint32_t *w) {
        const auto it = objectArguments.find(w[0]);
        if (it == objectArguments.end()) Log("boundObject.GetArgument(" + Hex(w[0]) + ")");
        return it == objectArguments.end() ? 0u : uint32_t(uint16_t(it->second));
    });
    boundObject.Get(&cITSObject::GetObjectInfo, [this] { return hasInfo ? U(info.get()) : 0u; });
    boundObject.Do(SlotOf(&cITSObject::QueryComponent), 3, [this](const uint32_t *w) {
        if (w[0] != 0xfa1c39f7u || w[1] != nTSSG::cIObject::kIid) Log("asks for " + Hex(w[0]) + "," + Hex(w[1]));
        if (!hasModel) return Answered<bool>(0);
        ++model.net;
        Out(w[2], &model);
        return Answered<bool>(1);
    });
    info.Get(&cITSObjectSelector::GetBehavior, [this] { return U(behavior.get()); });
    info.Get(&cITSObjectSelector::GetFileRef, [this] { return U(fileRef.get()); });
    behavior.Get(&cITSBehavior::GetPrivateGroup, [] { return kOwnGroup; });
    fileRef.Get(&cITSObjectFileRef::GetGroup, [] { return kSemiGlobalGroup; });
    objectSlots.fill(nullptr);
    std::copy(boundObject.obj.table.begin(), boundObject.obj.table.end(), objectSlots.begin());
    objectSlots[296] = reinterpret_cast<void *>(&SetPhaseState);
    boundObject.obj.vt = objectSlots.data();
}

inline std::string MakingScene::Fields()
{
    return PhotoAlbumScene::Fields() + " bin=" + RefText(d->mBin) + "," + N(d->mPickedSnapshot) + " 5c=" +
           Hex(d->mUnidentified5c) + " painting=" + RefText(d->mPainting) + " background=" + Hex(d->mBackground) + " id=" +
           Hex(d->mPictureId) + " '" + TextOf(&d->mPictureName) + "' '" + TextOf(&d->mMaterialName) + "' '" +
           TextOf(&d->mTemplateMaterial) + "' '" + TextOf(&d->mSubset) + "' model=" + N(model.net);
}

inline void MakingScene::TakeAll()
{
    PhotoAlbumScene::TakeAll();
    d->mBin = bin.As<cITSWinProcSnapshotBin>();
    d->mPainting = canvas.As<cIGZBuffer>();
    d->mPickedSnapshot = 4;
    d->mBackground = 0xff102030;
}

inline bool __cdecl StandLoadPictureFile(const cIGZString &path, cIGZBuffer *buffer, uint32_t fit, uint32_t background)
{
    Log("LoadPictureFile(" + TextOf(&path) + "," + Tag(buffer) + "," + Hex(fit) + "," + Hex(background) + ")");
    return true;
}
inline bool __cdecl StandSaveTexture(cIGZBuffer *picture, const cIGZString &name, cIGZUnknown *segment)
{
    Log("SaveTexture(" + Tag(picture) + "," + TextOf(&name) + "," + Tag(segment) + ")");
    return gMaking->savesTexture;
}
inline bool __cdecl StandSaveMaterial(const cIGZString &from, const cIGZString &name, cIGZUnknown *segment)
{
    Log("SaveMaterial(" + TextOf(&from) + "," + TextOf(&name) + "," + Tag(segment) + ")");
    return gMaking->savesMaterial;
}
inline bool __cdecl StandLotSegment(void **out)
{
    const InFake inFake;
    gMaking->lotSegment.HandOut(U(out));
    return true;
}
inline cTSString *__fastcall StandObjectText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                             uint32_t flags, uint32_t type)
{
    const InFake inFake;
    Log("object text " + Hex(table & 0xffff) + "," + Hex(entry & 0xffff) + "," + Hex(group) + "," + Hex(flags & 0xff) + "," +
        Hex(type));
    self->ConstructEmpty();
    self->mString.FromChar(("O" + N(table & 0xffff) + "," + N(entry & 0xffff)).c_str()); // short: no allocation
    return self;
}

// The stand-ins beyond the album's: what loads and saves the painting, and the texts of an object's own tables.
struct MakingStands {
    AlbumStands stands;
    shape::StandIn loadPicture{0xb71740, &custom_painting::LoadPictureFile, &StandLoadPictureFile};
    shape::StandIn saveTexture{0xc251a0, &custom_painting::SaveTexture, &StandSaveTexture};
    shape::StandIn saveMaterial{0xc24f90, &custom_painting::SaveMaterial, &StandSaveMaterial};
    shape::StandIn lotSegment{0x54a410, &GetCurrentLotSegment, &StandLotSegment};
    shape::StandIn objectText{
        0x1d0df0,
        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
        &StandObjectText};
};

template <class S>
void RunDialog(difftest::Context &ctx, const std::string &what, const std::function<void(S &)> &body)
{
    RunAlbum<S>(ctx, what, [&body](S &s) {
        body(s);
        s.Counted([&s] {
            for (const auto &control : s.controlsOfBins) control->LetGo();
        });
    });
}

} // namespace clothing_test
