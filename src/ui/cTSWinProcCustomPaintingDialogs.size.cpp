// The dialogs for a picture of the player's own (src/ui/cTSWinProcCustomPaintingDialogs.h). Built /O1 as the game's.
#include "ui/cTSWinProcCustomPaintingDialogs.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/StretchBlit.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "misc/ClassesRound3.h"
#include "misc/UtilitiesD.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/TopCallersA.h"
#include "sg/cObject.h"
#include "sg/cTextureManager.h"
#include "simantics/PrimAA.h"
#include "simantics/cTSBehavior.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/ThumbnailRecordIO.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUIPropertyTable.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCustomPaintingDialog_Constructor=??0cTSWinProcCustomPaintingDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomPaintingDialog_Destructor=??1cTSWinProcCustomPaintingDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPaintingDialog_vftable=??_7cTSWinProcCustomPaintingDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPaintingDialog_objectdialog_vftable=??_7cTSWinProcCustomPaintingDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPaintingDialog_face_vftable=??_7cTSWinProcCustomPaintingDialog@@6B@")

#pragma comment(linker, "/alternatename:_cTSWinProcCustomDraftDialog_Constructor=??0cTSWinProcCustomDraftDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomDraftDialog_Destructor=??1cTSWinProcCustomDraftDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomDraftDialog_vftable=??_7cTSWinProcCustomDraftDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomDraftDialog_objectdialog_vftable=??_7cTSWinProcCustomDraftDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomDraftDialog_face_vftable=??_7cTSWinProcCustomDraftDialog@@6B@")

namespace {

using namespace custom_painting;

constexpr uint32_t kColorFormat8888 = 9;

constexpr uint32_t kPaintingsDirectoryOption = 0x10ede041;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kHelpTextTable = 0xe6;

// The text tables of the object that shows the picture, and the group with those of the game's own easels.
constexpr uint16_t kMaterialTextTable = 0x88;
constexpr uint16_t kTemplateMaterialEntry = 1;
constexpr uint16_t kSubsetTextTable = 0x87;
constexpr uint32_t kGlobalsGroup = 0x7fd46cd0;
constexpr uint8_t kLoadLocalized = 1; // UNKNOWN: what cTSString's load flag 1 does; 0x6f8b09 gives it

// The two arguments of the tree that opens the dialog.
constexpr uint32_t kArgumentSubset = 0;
constexpr uint32_t kArgumentSubsetScope = 1;
enum SubsetScope : int16_t { kSemiGlobalSubset = 1, kGlobalSubset = 2 }; // else the object's own

constexpr uint32_t kModelClassId = 0xfa1c39f7;

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<ifaces::cIGZWin *>(bitmap->GetWindow()); }
ifaces::cIGZWin *WindowOf(cIGZWinText *text) { return As<ifaces::cIGZWin>(text->GetWindow()); }

// A number of the script's properties, decimal or hexadecimal; `missing` without it.
uint32_t ReadNumber(const cTSUIPropertyTable &properties, const char *key, uint32_t missing)
{
    const char *const text = properties.GetText(key);
    return text ? StringKeyParser::ParseNumber(text) : missing;
}

cRZAutoRefCount<cIGZBuffer> NewImage(uint32_t width, uint32_t height)
{
    cRZAutoRefCount<cIGZBuffer> image;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, image.AsPPVoid());
    image->Init(width, height, kColorFormat8888, ColorFormatBits(kColorFormat8888));
    return image;
}

// A text of an object's own string tables.
class ObjectText : public cTSString {
public:
    ObjectText(uint16_t table, uint16_t entry, uint32_t group)
    {
        Construct(table, entry, group, kLoadLocalized, kStringTableType);
    }
    ~ObjectText() { Destruct(); }
};

} // namespace

// ---- the two classes -------------------------------------------------------------------------------------------------

cITSWinProcCustomPaintingDialog *__cdecl cTSWinProcCustomPaintingDialog::Create() { return new cTSWinProcCustomPaintingDialog; }

cTSWinProcCustomPaintingDialog::cTSWinProcCustomPaintingDialog() {}

cTSWinProcCustomPaintingDialog::~cTSWinProcCustomPaintingDialog() noexcept {}

cITSWinProcCustomDraftDialog *__cdecl cTSWinProcCustomDraftDialog::Create() { return new cTSWinProcCustomDraftDialog; }

cTSWinProcCustomDraftDialog::cTSWinProcCustomDraftDialog() {}

cTSWinProcCustomDraftDialog::~cTSWinProcCustomDraftDialog() noexcept {}

// ---- what they share -------------------------------------------------------------------------------------------------

template <class Face, const CustomPictureKind &kKind> CustomPictureDialog<Face, kKind>::CustomPictureDialog() {}

template <class Face, const CustomPictureKind &kKind> CustomPictureDialog<Face, kKind>::~CustomPictureDialog() noexcept {}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != Face::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<Face *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseDialog::OnGenMessage5(window, message)) return false;
    Window()->GetChildInterfaceRecursive(kTooBigText, cIGZWinText::kIID, mTooBigText.AsPPVoid());
    FindImageLoader();
    FindPreview();
    CreatePicture();
    CreateGrid();
    ListPictures();
    UpdateFitButtons();
    UpdatePreview();
    UpdateAcceptButton();
    return true;
}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mGrid = nullptr;
    mPreview = nullptr;
    mImageLoader = nullptr;
    mTooBigText = nullptr;
    return cTSWinProcBaseDialog::OnGenMessage6(window, message);
}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == cTSWinProcGrid::kMsgSelectionChanged) return OnPictureChosen();
    return cRZWinProc4::DoWinProcMessage(window, message);
}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandPickWindow)) return OnButtonClick(window, message);
    return cTSWinProcBaseDialog::OnCommand(window, message);
}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const auto button = static_cast<uint32_t>(message->param2);
    switch (button) {
    case kCancelButton: return OnCommandB();
    case kAcceptButton: return OnCommandA();
    case kRefreshButton: return RefreshPictures();
    case kHelpButton: return ShowHelp();
    default: break;
    }
    const uint32_t mode = button - kFitButtons;
    return mode < kFitModeCount && SetFitMode(mode);
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::OnCommandA()
{
    SavePicture();
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::FindImageLoader()
{
    if (!mImageLoader) picture_record::FindGimexFactory(mImageLoader.AsPPVoid());
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::FindPreview()
{
    Window()->GetChildInterface(kPreview, cIGZWinBitmap::kIID, mPreview.AsPPVoid());
    if (!mPreview) return;
    cRZAutoRefCount<cIGZBuffer> image;
    mPreview->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    if (image) return;
    ifaces::cIGZWin *const frame = WindowOf(mPreview.Get());
    image = NewImage(frame->GetWidth(), frame->GetHeight());
    mPreview->SetImage(As<cIGZLegacyImage>(image.Get()));
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::CreatePicture()
{
    cTSUIPropertyTable properties;
    properties.LoadFromChild(As<cIGZWin>(Window()), kPropertyHost);
    uint32_t width = ReadNumber(properties, "kPaintingWidth", 0);
    uint32_t height = ReadNumber(properties, "kPaintingHeight", 0);
    mBackground = ReadNumber(properties, "kPaintingBg", mBackground);

    // A size that is missing follows from the other one: the picture has the shape of the preview, or its usual one.
    uint32_t shapeWidth = mPreview ? WindowOf(mPreview.Get())->GetWidth() : 0;
    uint32_t shapeHeight = mPreview ? WindowOf(mPreview.Get())->GetHeight() : 0;
    if (shapeWidth == 0 || shapeHeight == 0) {
        shapeWidth = kKind.mDefaultWidth;
        shapeHeight = kKind.mDefaultHeight;
    }
    if (width == 0 && height == 0) {
        width = kKind.mDefaultWidth;
        height = kKind.mDefaultHeight;
    } else if (width == 0) {
        width = height * shapeWidth / shapeHeight;
    } else if (height == 0) {
        height = width * shapeHeight / shapeWidth;
    }
    mPicture = NewImage(width, height);
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::CreateGrid()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!Window()->GetChildInterfaceRecursive(kPicturesWindow, cIGZWinGen::kIID, host.AsPPVoid())) return;
    mGrid = new cTSWinProcFileThumbnailGrid;
    host->SetWinProc(mGrid.Get());
    mGrid->SetImageLoader(mImageLoader.Get());

    cTSUIPropertyTable properties;
    properties.LoadFromChild(As<cIGZWin>(Window()), kPropertyHost);
    if (const uint32_t kilobytes = ReadNumber(properties, "kMaxFileSizeInKB", 0)) mGrid->SetMaxFileSize(kilobytes * 1024);
    if (const uint32_t width = ReadNumber(properties, "kMaxImageWidth", 0)) mGrid->SetMaxWidth(width);
    if (const uint32_t height = ReadNumber(properties, "kMaxImageHeight", 0)) mGrid->SetMaxHeight(height);
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::OnPictureChosen()
{
    UpdatePreview();
    UpdateAcceptButton();
    return true;
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::RefreshPictures()
{
    ListPictures();
    UpdatePreview();
    UpdateAcceptButton();
    return true;
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::SetFitMode(uint32_t mode)
{
    if (mode != mFitMode) {
        mFitMode = mode;
        UpdatePreview();
    }
    UpdateFitButtons();
    return true;
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::ShowHelp()
{
    // The text's table, entry and group, then the title's: none.
    return kissing_points::ShowMessage(kHelpTextTable, kKind.mHelpText, kTextGroup, 0, 0, 0);
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::UpdateFitButtons()
{
    for (uint32_t mode = 0; mode < kFitModeCount; ++mode) {
        FindChildAndSetEnabled(Window(), kFitButtons + mode, mode == mFitMode);
    }
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::UpdateAcceptButton()
{
    cRZString path;
    bool isTooBig = false;
    const bool isUsable = mGrid && mGrid->mSelectedIds.size() == 1 && GetSelectedPicture(&path, &isTooBig) && !isTooBig;
    SetWindowEnabled(Window(), kAcceptButton, isUsable);
}

// ---- the picture -----------------------------------------------------------------------------------------------------

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::ListPictures()
{
    if (!mGrid) return;
    cRZString directory;
    appinit::GetAppOptionText(kPaintingsDirectoryOption, &directory, 1, 0, -1);
    cTSImgFileFilter readable;
    readable.mInner = As<ifaces::cTSImgFileFilterInner>(mImageLoader.Get());
    mGrid->SetDirectory(directory, false, &readable);
}

template <class Face, const CustomPictureKind &kKind>
bool CustomPictureDialog<Face, kKind>::GetSelectedPicture(cRZString *path, bool *isTooBig) const
{
    return mGrid && mGrid->GetSelectedFile(path, isTooBig);
}

template <class Face, const CustomPictureKind &kKind> uint32_t CustomPictureDialog<Face, kKind>::GetFit() const
{
    switch (mFitMode) {
    case kStretch: return kFitMayGrow | kFitMayShrink | kFitLetterbox;
    case kCrop: return kFitMayShrink | kFitKeepAspect | kFitCrop;
    case kWholePicture: return kFitMayShrink | kFitKeepAspect | kFitLetterbox;
    default: return 0;
    }
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::DrawPicture()
{
    if (mTooBigText) WindowOf(mTooBigText.Get())->Hide();
    if (!mPicture) return;
    cRZString path;
    bool isTooBig = false;
    if (GetSelectedPicture(&path, &isTooBig) && !isTooBig) {
        LoadPictureFile(path, mPicture.Get(), GetFit(), mBackground);
        if (kKind.mIsSketch) nTSUI::ApplySketchEffect(mPicture.Get());
    } else {
        if (isTooBig && mTooBigText) WindowOf(mTooBigText.Get())->SetVisible(true);
        mPicture->Fill(mBackground, nullptr);
    }
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::UpdatePreview()
{
    DrawPicture();
    if (!mPreview) return;
    cRZAutoRefCount<cIGZBuffer> image;
    mPreview->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    if (!image || !mPicture) {
        HidePreview();
        return;
    }
    StretchBlit(image.Get(), mPicture.Get(), mPicture->GetBoundsPtr(), image->GetBoundsPtr(), nullptr);
    WindowOf(mPreview.Get())->Invalidate();
    WindowOf(mPreview.Get())->SetVisible(true);
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::HidePreview()
{
    if (mPreview) WindowOf(mPreview.Get())->Hide();
}

// ---- the painting ----------------------------------------------------------------------------------------------------

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::SavePicture()
{
    ChooseNames();
    if (SaveTexture() && SaveMaterial()) ShowOnObject();
}

template <class Face, const CustomPictureKind &kKind> void CustomPictureDialog<Face, kKind>::ChooseNames()
{
    if (mPictureId != 0) return;
    GZCOM()->CreateGuid(&mPictureId);
    mPictureName.Sprintf(kKind.mNameFormat, mPictureId);
    nGZSceneGraph::ResolveResourceName(&mMaterialName, mPictureName.ToChar(), nTSUICAS::CurrentLotGroup(), nullptr);

    cITSObjectSelector *const info = Object() ? Object()->GetObjectInfo() : nullptr;
    if (!info) return;
    const uint32_t ownGroup = info->GetBehavior()->GetPrivateGroup();
    mTemplateMaterial = *ObjectText(kMaterialTextTable, kTemplateMaterialEntry, ownGroup).AsInterface();

    const auto subset = static_cast<uint16_t>(Object()->GetArgument(kArgumentSubset) + 1);
    uint32_t group = ownGroup;
    switch (Object()->GetArgument(kArgumentSubsetScope)) {
    case kSemiGlobalSubset: group = info->GetFileRef()->GetGroup(); break;
    case kGlobalSubset: group = kGlobalsGroup; break;
    default: break;
    }
    mSubset = *ObjectText(kSubsetTextTable, subset, group).AsInterface();
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::SaveTexture()
{
    if (!mPicture) return false;
    cRZAutoRefCount<cIGZUnknown> lot;
    GetCurrentLotSegment(lot.AsPPVoid());
    return custom_painting::SaveTexture(mPicture.Get(), mPictureName, lot.Get());
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::SaveMaterial()
{
    cRZAutoRefCount<cIGZUnknown> lot;
    GetCurrentLotSegment(lot.AsPPVoid());
    return custom_painting::SaveMaterial(mTemplateMaterial, mPictureName, lot.Get());
}

template <class Face, const CustomPictureKind &kKind> bool CustomPictureDialog<Face, kKind>::ShowOnObject()
{
    if (!Object()) return false;
    tsobject_held::HeldVirtualBase model;
    if (!Object()->QueryComponent(kModelClassId, nTSSG::cIObject::kIid, model.Out())) return false;
    static_cast<nTSSG::cIObject *>(model.Get())->ForEachSkinExtension(mMaterialName.ToChar(), mSubset.ToChar(), true);
    return true;
}

template class CustomPictureDialog<cITSWinProcCustomPaintingDialog, kCustomPainting>;
template class CustomPictureDialog<cITSWinProcCustomDraftDialog, kCustomDraft>;
