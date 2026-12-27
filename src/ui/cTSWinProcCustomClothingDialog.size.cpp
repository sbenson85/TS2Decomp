// cTSWinProcCustomClothingDialog (src/ui/cTSWinProcCustomClothingDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCustomClothingDialog.h"

#include "app/AppInit.h"        // GetAppOptionText
#include "app/AppServices2.h"   // DirectoryExists
#include "app/ReportBlockers.h" // CreateDirectories
#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h" // ShapeMaterialHandle
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/SetRadioButton.h"
#include "ui/SewingDialogShared.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinSimView.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomClothingDialog_vftable=??_7cTSWinProcCustomClothingDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomClothingDialog_face_vftable=??_7cTSWinProcCustomClothingDialog@@6BcITSWinProcCustomClothingDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomClothingDialog_objectdialog_vftable=??_7cTSWinProcCustomClothingDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomClothingDialog_Constructor=??0cTSWinProcCustomClothingDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomClothingDialog_Destructor=??1cTSWinProcCustomClothingDialog@@UAE@XZ")

using namespace clothing;
using namespace nTSCASCore;
using Window = ifaces::cIGZWin;
using BitmapRef = cRZAutoRefCount<cIGZWinBitmap>;
using BufferRef = cRZAutoRefCount<cIGZBuffer>;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6;

constexpr uint32_t kPieceCount = cTSWinProcCustomClothingDialog::kPieceCount;
constexpr uint32_t kSwatchesPerPage = cTSWinProcCustomClothingDialog::kSwatchesPerPage;
constexpr uint32_t kSwatchesPerPiece = cTSWinProcCustomClothingDialog::kSwatchesPerPiece;

// Windows of the script.
constexpr uint32_t kPieceGroups[kPieceCount] = {0x10, 0x20, 0x30}; // around the swatches' buttons
constexpr uint32_t kPieceStrips[kPieceCount] = {0x1caef, 0x2caef, 0x3caef}; // around the swatches' pictures
constexpr uint32_t kSwatchCells[kSwatchesPerPage] = {0x1000caef, 0x2000caef, 0x3000caef}; // in a strip
constexpr uint32_t kCellMask = 1;           // its image has the shape of a swatch
constexpr uint32_t kFirstCellPicture = 0x61; // of the first cell; the others follow
constexpr uint32_t kPatternFrame = 0xcaef;
constexpr uint32_t kPatternPicture = 0x99;

constexpr uint32_t kFemale = 1;

// The collection of outfits that can be sewn from fabrics.
constexpr char kDesignBinName[] = "custom skins ep7";
constexpr uint32_t kClothesBinType = 0x80;
constexpr uint32_t kDesignSkinFlags = 0x29;

// The subsets of such an outfit's mesh: the pieces and the skin that shows.
constexpr const char *kPieceSubsets[kPieceCount] = {"Part1", "Part2", "Part3"};
constexpr char kFleshSubset[] = "flesh";

constexpr uint32_t kSewnOutfitsFolderOption = 0x2c900c4c; // GetAppOptionText

// What the machine sews for an age: the image of the outfit, the first of its eighteen swatches' and the name its
// materials start with, for women and men (the same for toddlers and children).
struct Pattern {
    uint32_t mAges;
    uint32_t mPatternImage[2];
    uint32_t mFirstSwatchImage[2];
    const char *mMaterialPrefix[2];
};
constexpr Pattern kPatterns[] = {
    {kAgeToddler, {0xbb40206, 0xbb40206}, {0xbb4a000, 0xbb4a000}, {"puBodySewingMachine_Part", "puBodySewingMachine_Part"}},
    {kAgeChild, {0xbb40207, 0xbb40207}, {0xbb4a030, 0xbb4a030}, {"cuBodySewingMachine_Part", "cuBodySewingMachine_Part"}},
    {kAgeTeen, {0xbb40204, 0xbb40205}, {0xbb4a050, 0xbb4a080}, {"tfBodySewingMachine_Part", "tmBodySewingMachine_Part"}},
    {kAgeAdult, {0xbb40202, 0xbb40203}, {0xbb4a110, 0xbb4a140}, {"afBodySewingMachine_Part", "amBodySewingMachine_Part"}},
    {kAgeYoungAdult, {0xbb40202, 0xbb40203}, {0xbb4a110, 0xbb4a140}, {"afBodySewingMachine_Part", "amBodySewingMachine_Part"}},
    {kAgeElder, {0xbb40200, 0xbb40201}, {0xbb4a170, 0xbb4a200}, {"efBodySewingMachine_Part", "emBodySewingMachine_Part"}},
};

const Pattern *PatternOfAge(uint32_t age)
{
    for (const Pattern &pattern : kPatterns) {
        if (pattern.mAges == age) return &pattern;
    }
    return nullptr;
}

size_t IndexOfGender(uint32_t gender) { return gender == kFemale ? 0 : 1; }

// Which swatch a button is; false when it is none.
bool FindSwatchButton(uint32_t button, uint32_t &piece, uint32_t &place)
{
    for (piece = 0; piece < kPieceCount; ++piece) {
        for (place = 0; place < kSwatchesPerPage; ++place) {
            if (cTSWinProcCustomClothingDialog::SwatchButton(piece, place) == button) return true;
        }
    }
    return false;
}

template <class T> cRZAutoRefCount<T> FindControl(Window *window, uint32_t id)
{
    cRZAutoRefCount<T> control;
    window->GetChildInterfaceRecursive(id, T::kIID, control.AsPPVoid());
    return control;
}

Window *WindowOf(cIGZWinFlatRect *rect) { return reinterpret_cast<Window *>(rect->GetWindow()); }

void SetImage(cIGZWinBitmap *bitmap, cIGZBuffer *image)
{
    bitmap->SetImage(reinterpret_cast<cIGZLegacyImage *>(image));
}

BufferRef LoadImage(uint32_t instance)
{
    BufferRef image;
    ui_image::LoadUIImageResource(instance, cIGZBuffer::kIid, image.AsPPVoid(), kUIImageGroup);
    return image;
}

// The key of the resource a material was read from; false when there is no such material.
bool FindMaterialKey(const char *name, Key &key)
{
    const nGZSceneGraph::ShapeMaterialHandle handle(name);
    const nGZSceneGraph::MaterialInfo info = GetCachedQueriedObject()->GetInfo(handle.mIndex);
    if (info.material == nullptr) return false;
    static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->GetResourceConst()->CopyKeyTo(&key);
    return true;
}

} // namespace

cITSWinProcCustomClothingDialog *__cdecl CreateCustomClothingDialog() { return new cTSWinProcCustomClothingDialog; }

cTSWinProcCustomClothingDialog::cTSWinProcCustomClothingDialog()
{
    for (auto &buttons : mSwatchButtons) buttons.reserve(10);
    mMaterialName = "%s%d%s%d";
}

cTSWinProcCustomClothingDialog::~cTSWinProcCustomClothingDialog() noexcept {}

bool cTSWinProcCustomClothingDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcCustomClothingDialog::kIid) {
        *ppv = static_cast<cITSWinProcCustomClothingDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcCustomClothingDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcCustomClothingDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    for (const uint32_t id : kPieceGroups) {
        if (Window *group = FindChild(mWindow.Get(), id)) SetUserDataOfTree(group, mWindow.Get());
    }
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) SelectSwatch(SwatchButton(piece, 0));
    return true;
}

bool cTSWinProcCustomClothingDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mOutfit = nullptr;
    mSimView = nullptr;
    mOwned.clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcCustomClothingDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcCustomClothingDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (!mWindow || window == nullptr) return false;
    switch (message->param2) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    default: break;
    }
    PressSwatch(message->param2);
    TurnPage(message->param2);
    return false;
}

bool cTSWinProcCustomClothingDialog::LoadWindows()
{
    if (mWindow || !LoadDialogWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this))) return false;
    CollectSwatchButtons();
    ShowPattern();
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) {
        SetWindowEnabled(mWindow.Get(), kFirstPageButton + 2 * piece, false);
    }
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) {
        ShowSwatches(piece, piece * kSwatchesPerPiece);
        mFirstSwatch[piece] = 0;
    }
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) mSwatchButtons[piece][mSelectedSwatch[piece]]->SetOn();
    return true;
}

void cTSWinProcCustomClothingDialog::CollectSwatchButtons()
{
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) {
        for (uint32_t place = 0; place < kSwatchesPerPage; ++place) {
            const auto button = FindControl<cIGZWinBtn>(mWindow.Get(), SwatchButton(piece, place));
            if (button) mSwatchButtons[piece].push_back(button);
        }
    }
}

void cTSWinProcCustomClothingDialog::ShowPattern()
{
    if (!FindControl<cIGZWinFlatRect>(mWindow.Get(), kPatternFrame)) return;
    const BitmapRef picture = FindControl<cIGZWinBitmap>(mWindow.Get(), kPatternPicture);
    if (picture) SetImage(picture.Get(), LoadImage(Image(0, kPatternImage)).Get());
}

// ---- The fabrics ----------------------------------------------------------------------------------------------------

uint32_t cTSWinProcCustomClothingDialog::Image(uint32_t swatch, uint32_t kind)
{
    const Pattern *pattern = PatternOfAge(mAge);
    if (pattern == nullptr) return 0;
    const size_t gender = IndexOfGender(mGender);
    return kind == kPatternImage ? pattern->mPatternImage[gender] : pattern->mFirstSwatchImage[gender] + swatch;
}

void cTSWinProcCustomClothingDialog::ShowSwatches(uint32_t piece, uint32_t firstSwatch)
{
    if (!mWindow) return;
    const auto strip = FindControl<cIGZWinFlatRect>(mWindow.Get(), kPieceStrips[piece]);
    if (!strip) return;
    for (uint32_t place = 0; place < kSwatchesPerPage; ++place) {
        const auto cell = FindControl<cIGZWinFlatRect>(WindowOf(strip.Get()), kSwatchCells[place]);
        if (!cell) continue;
        const BitmapRef picture = FindControl<cIGZWinBitmap>(WindowOf(cell.Get()), kFirstCellPicture + place);
        if (!picture) continue;
        const BitmapRef frame = FindControl<cIGZWinBitmap>(WindowOf(cell.Get()), kCellMask);
        if (!frame) continue;
        BufferRef mask;
        frame->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
        const BufferRef image = LoadImage(Image(firstSwatch + place, kSwatchImage));
        ui_image::ApplyAlphaMask(mask.Get(), image.Get());
        SetImage(picture.Get(), image.Get());
    }
}

void cTSWinProcCustomClothingDialog::TurnPage(uint32_t button)
{
    const uint32_t index = button - kFirstPageButton;
    if (index >= 2 * kPieceCount) return;
    const uint32_t piece = index / 2;
    const bool secondPage = index % 2 != 0;
    const uint32_t firstSwatch = secondPage ? kSwatchesPerPage : 0;
    ShowSwatches(piece, piece * kSwatchesPerPiece + firstSwatch);
    mFirstSwatch[piece] = firstSwatch;
    UpdateSwatchButtons(piece, secondPage);
    const uint32_t backButton = kFirstPageButton + 2 * piece;
    SetWindowEnabled(mWindow.Get(), backButton + 1, !secondPage);
    SetWindowEnabled(mWindow.Get(), backButton, secondPage);
}

void cTSWinProcCustomClothingDialog::UpdateSwatchButtons(uint32_t piece, bool secondPage)
{
    Window *group = FindChild(mWindow.Get(), kPieceGroups[piece]);
    const uint32_t selected = mSelectedSwatch[piece];
    // ORIGINAL-BUG: the first swatch of the second page (3) passes for one of the first page, whose first button it
    // lights.
    const bool isShown = secondPage ? selected >= kSwatchesPerPage : selected <= kSwatchesPerPage;
    for (uint32_t place = 0; place < kSwatchesPerPage; ++place) {
        SetRadioButton(group, SwatchButton(piece, place), isShown && selected % kSwatchesPerPage == place);
    }
}

bool cTSWinProcCustomClothingDialog::SelectSwatch(uint32_t button)
{
    uint32_t piece, place;
    if (!FindSwatchButton(button, piece, place)) return false;
    mCurrentPiece = piece + 1;
    mSelectedSwatch[piece] = mFirstSwatch[piece] + place;
    mSelectedButton[piece] = button;
    return true;
}

// The swatch a button is for chosen, and the button lit in place of its neighbours.
void cTSWinProcCustomClothingDialog::PressSwatch(uint32_t button)
{
    uint32_t piece, place;
    if (!FindSwatchButton(button, piece, place)) return;
    SelectSwatch(button);
    Window *group = FindChild(mWindow.Get(), kPieceGroups[piece]);
    SetRadioButton(group, button, true);
    for (uint32_t other = 0; other < kSwatchesPerPage; ++other) {
        if (other != place) SetRadioButton(group, SwatchButton(piece, other), false);
    }
}

// ---- Sewing ---------------------------------------------------------------------------------------------------------

const char *cTSWinProcCustomClothingDialog::MaterialName(uint32_t pieceNumber, uint32_t fabricNumber)
{
    const Pattern *pattern = PatternOfAge(mAge);
    if (pattern == nullptr) return "";
    mMaterialName.Sprintf("%s%d%s%d", pattern->mMaterialPrefix[IndexOfGender(mGender)], pieceNumber, "_dm", fabricNumber);
    return mMaterialName.ToChar();
}

// The outfit's pieces in the fabrics chosen; what shows of the body stays as the pattern has it.
void cTSWinProcCustomClothingDialog::SetMaterials(cTSSkinEntry &skin, cITSSkinEntry *pattern)
{
    cTSSkinMaterialOverride pieces[kPieceCount];
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) pieces[piece].SetSubset(kPieceSubsets[piece]);
    cTSSkinMaterialOverride flesh;
    flesh.SetSubset(kFleshSubset);

    MaterialOverrideList materials;
    pattern->GetMaterialOverrides(materials);
    for (cITSSkinMaterialOverride *material : materials) {
        for (cTSSkinMaterialOverride &piece : pieces) {
            if (_stricmp(material->GetSubset(), piece.GetSubset()) == 0) piece.SetShape(material->GetShape());
        }
        if (_stricmp(material->GetSubset(), kFleshSubset) == 0) {
            flesh.SetShape(material->GetShape());
            flesh.SetResourceKey(material->GetResourceKey());
        }
    }

    skin.mOverrides.clear();
    skin.AddMaterialOverride(&flesh);
    for (uint32_t piece = 0; piece < kPieceCount; ++piece) {
        Key material;
        if (!FindMaterialKey(MaterialName(piece + 1, mSelectedSwatch[piece] + 1), material)) continue;
        pieces[piece].SetResourceKey(material);
        skin.AddMaterialOverride(&pieces[piece]);
    }
}

// Each choice of fabrics makes a skin of its own, a digit each past the pattern's.
Key cTSWinProcCustomClothingDialog::KeyOfDesign(const Key &pattern) const
{
    Key key = pattern;
    key.instance += (mSelectedSwatch[2] * 10 + mSelectedSwatch[1]) * 10 + mSelectedSwatch[0];
    key.resource = 0;
    return key;
}

// The skin written to the package of sewn outfits, which the skin catalog then reads. False when that failed and the
// same design was not sewn before.
bool cTSWinProcCustomClothingDialog::SaveOutfit(cTSSkinEntry &skin)
{
    cRZString folder;
    appinit::GetAppOptionText(kSewnOutfitsFolderOption, &folder, 1, 0, -1);
    if (!as2::DirectoryExists(&folder)) appbase::CreateDirectories(&folder);
    cRZString fileName("SewnOutfits");
    cRZAutoRefCount<cITSPersistDBSegment> package;
    // ORIGINAL-BUG: when the package cannot be opened, nothing stops the use of it.
    PersistSystem()->OpenSegment(cITSPersistDBSegment::kIid, package.AsPPVoid(), 1, &folder, &fileName, 1, 1);
    SkinEntryRef sewnBefore;
    const bool isThere =
        PersistSystem()->SaveResource(static_cast<cIGZPersistResource *>(&skin), package->GetPersistDBSegment()) != 0 ||
        LoadSkin(skin.GetKey(), sewnBefore);
    if (isThere) sewing::StoreSkinKey(mTarget, skin.GetKey());
    SkinCatalog()->AddSource(package->GetPersistDBSegment(), true);
    return isThere;
}

void cTSWinProcCustomClothingDialog::SewOutfit()
{
    cRZAutoRefCount<cITSBinInfo> bin;
    CASSystem()->FindBinByName(kDesignBinName, cITSBinInfo::kInterfaceId, bin.AsPPVoid());
    if (bin && bin->GetTypeMask() != kClothesBinType) return;
    CASItemVector items;
    CASSystem()->GetSkinFragments(bin.Get(), &items, mAge, mGender, nullptr, nullptr, 0xffffffff, 0xffffffff, 0xffffffff,
                                  kDesignSkinFlags, nullptr);
    if (items.empty()) return;
    auto *pattern = static_cast<cITSSkinEntry *>(items.front().refs[CASItem::kRefBinSkin].Get());
    if (pattern == nullptr) return;

    const cRZAutoRefCount<cTSSkinEntry> skin(new cTSSkinEntry);
    skin->CopyFrom(pattern->GetSkinEntryBase());
    skin->SetAge(static_cast<uint8_t>(mAge));
    if (pattern->HasMaterialOverrides()) SetMaterials(*skin.Get(), pattern);
    skin->SetKey(KeyOfDesign(skin->GetKey()));
    SaveOutfit(*skin.Get());
}

bool cTSWinProcCustomClothingDialog::AcceptChanges()
{
    if (!mWindow) return false;
    SewOutfit();
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcCustomClothingDialog::CancelChanges()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcCustomClothingDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcCustomClothingDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    cITSGlobals *globals = mTarget != nullptr && object != nullptr ? TSGlobals() : nullptr;
    if (globals == nullptr) return;

    if (ifaces::GscObjectTable *objects = globals->GetObjectTable()) {
        mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int16_t>(object->GetObjectId())));
    }
    if (mIsPlan) {
        const auto &operand = *static_cast<const DialogOperand *>(parameters);
        ReadPlanParameters(As<ifaces::cTSTreeStackElem>(object), operand.mFirstLocal);
        mTarget->SetArgument(0, 0);
    } else {
        mAge = mTarget->GetArgument(4);
        mGender = mTarget->GetArgument(5);
        mStockLeft = 0;
        mStockMax = 0;
    }
    mCategory = kCategoryCasual1;
    mPart = kPartBody;
    mHasSeparates = true;

    sewing::CreateOutfit(mOutfit);
    mOutfit->SetPartValues(kPartFace, 0x80);
    cRZAutoRefCount<cITSPerson> person;
    if (globals->GetFamilyManager() != nullptr && mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        BindSim(person.Get());
    }
}

// Of the locals of a plan (cTSWinProcSewClothingDialog::ReadPlanParameters) only the room left and in all.
void cTSWinProcCustomClothingDialog::ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal)
{
    const auto hasLocal = [frame, firstLocal](uint32_t i) { return firstLocal + i < frame->GetLocalCount(); };
    const auto local = [frame, firstLocal](uint32_t i) { return static_cast<int16_t>(frame->GetLocal(firstLocal + i)); };
    if (hasLocal(3)) mStockLeft = local(3);
    if (hasLocal(4)) mStockMax = local(4);
}

void cTSWinProcCustomClothingDialog::BindSim(cITSPerson *person)
{
    mSpecies = person->BodyKind();
    mFamily = FamilyOf(person);
    if (mFamily != nullptr) sewing::AddOwnedClothes(mOwned, mFamily);
}

bool cTSWinProcCustomClothingDialog::Show()
{
    LoadWindows();
    bool shown = false;
    auto *winMgr = mWindow && !mBusy ? static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()) : nullptr;
    if (winMgr != nullptr) {
        mBusy = true;
        mState = kOpen;
        vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar != nullptr) toolbar->PushPause();
        mFunds = sewing::FamilyFunds();
        SelectionChanged(false);
        winMgr->DoModal(mWindow.Get());
        mWindow->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
        shown = true;
    }
    mBusy = false;
    return shown;
}

void cTSWinProcCustomClothingDialog::Accept()
{
    CancelChanges();
    mState = kClosed;
}

cRZString &cTSWinProcCustomClothingDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcCustomClothingDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
bool __fastcall Adapters::AcceptChanges(Self *self) { return self->Self::AcceptChanges(); }
bool __fastcall Adapters::CancelChanges(Self *self) { return self->Self::CancelChanges(); }
bool __fastcall Adapters::SelectSwatch(Self *self, void *, uint32_t button) { return self->Self::SelectSwatch(button); }
bool __fastcall Adapters::IsOwned(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsOwned(key);
}
void __fastcall Adapters::SetTarget(ObjectFace *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(ObjectFace *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(ObjectFace *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(ObjectFace *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(ObjectFace *face) { return &static_cast<Self *>(face)->Self::GetName(); }
uint32_t __fastcall Adapters::Image(Self *self, void *, uint32_t swatch, uint32_t kind)
{
    return self->Image(swatch, kind);
}
void __fastcall Adapters::ShowSwatches(Self *self, void *, uint32_t piece, uint32_t firstSwatch)
{
    self->ShowSwatches(piece, firstSwatch);
}
void __fastcall Adapters::TurnPage(Self *self, void *, uint32_t button) { self->TurnPage(button); }
void __fastcall Adapters::UpdateSwatchButtons(Self *self, void *, bool secondPage, uint32_t pieceNumber)
{
    self->UpdateSwatchButtons(pieceNumber - 1, secondPage);
}
const char *__fastcall Adapters::MaterialName(Self *self, void *, uint32_t pieceNumber, uint32_t fabricNumber)
{
    return self->MaterialName(pieceNumber, fabricNumber);
}
void __fastcall Adapters::SewOutfit(Self *self) { self->SewOutfit(); }
