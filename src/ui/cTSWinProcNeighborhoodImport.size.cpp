// cTSWinProcNeighborhoodImport (src/ui/cTSWinProcNeighborhoodImport.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodImport.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportBlockers.h"
#include "gz/cIGZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/DirectoryScan.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSProductInfo.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodImport_vftable=??_7cTSWinProcNeighborhoodImport@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodImport_face_vftable=??_7cTSWinProcNeighborhoodImport@@6BcITSWinProcNeighborhoodImport@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodImport_Constructor=??0cTSWinProcNeighborhoodImport@@QAE@XZ")

using namespace nhood_preview;
using vacation_ui::TableText;
using Window = ifaces::cIGZWin;

namespace {

constexpr int32_t kNoRow = -1;
constexpr uint32_t kFileColumn = 1; // the list's column with the file's name
constexpr uint32_t kTerrainsFolder = 0x6d9b87bc; // the option with the SC4Terrains folder

constexpr char kTerrainExtension[] = ".sc4";
constexpr uint32_t kTerrainExtensionLength = 4;
constexpr char kImageExtension[] = "png";
constexpr uint32_t kImageType = 0x856ddbac;
constexpr uint32_t kDirectorySegmentClass = 0xa079ce1b;

// The kinds of neighbourhood with a dialog text of their own; the first is the one of all three in this product.
constexpr uint32_t kFirstHolidayKind = 5;
constexpr uint32_t kSecondHolidayKind = 6;
constexpr uint32_t kThirdHolidayKind = 7;
constexpr uint32_t kSharedDialogProduct = 10;

// The answer of the functions that give a bool in a word whose other bytes mean nothing.
bool Succeeded(uint32_t answer) { return static_cast<uint8_t>(answer) != 0; }

bool GetTerrainsFolder(cRZString &folder) { return appinit::GetAppOptionText(kTerrainsFolder, &folder, 1, 0, -1); }

} // namespace

cTSWinProcNeighborhoodImport::cTSWinProcNeighborhoodImport() {}

cTSWinProcNeighborhoodImport::~cTSWinProcNeighborhoodImport() noexcept {}

bool cTSWinProcNeighborhoodImport::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kIID) {
        *ppv = static_cast<cITSWinProcNeighborhoodImport *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodImport::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyChar) {
        if (message->param1 == kKeyEscape) {
            ServiceCallWithHeld(window, kCancelled);
            return true;
        }
        if (message->param1 == kKeyEnter) {
            if (mList->GetFirstSelectedRow() == kNoRow) return false;
            WindowMessage accept = ButtonClick(kAcceptButton);
            return OnButtonClick(window, &accept);
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcNeighborhoodImport::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    if (!mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kPropertiesWindow)) return true;
    LoadListStyle(mProperties, mListParts, mListStyle);
    if (SetUpListBox(kList, cITSWinListBox::kIid, mList.AsPPVoid())) AddListColumns(mList.Get());
    LoadDefaultImage(mPicture.Get(), mDefaultImage);
    GetChildCaption(mWindow.Get(), kCaption, &mCaptionFormat);
    return true;
}

bool cTSWinProcNeighborhoodImport::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    return nhood_preview::SetUpListBox(mWindow.Get(), id, mListParts, mListStyle, iid, out);
}

bool cTSWinProcNeighborhoodImport::OnGenMessage6(Window *window, WindowMessage *message)
{
    mAcceptButton = nullptr;
    mUnidentified14 = nullptr;
    mList = nullptr;
    mListParts.Clear();
    mDefaultImage = nullptr;
    mPicture = nullptr;
    mThumbnail = nullptr;
    if (mNameDialog) {
        window->DestroyWindow(mNameDialog->GetWindow());
        mNameDialog = nullptr;
    }
    mNameDialogControls = nullptr;
    mWindow = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcNeighborhoodImport::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != kCommandRowSelected) return false;
    if (!mList || message->param2 != kList) return true;

    if (auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())) winMgr->SetFocus(mWindow.Get());
    const int32_t row = mList->GetFirstSelectedRow();
    if (row == kNoRow) {
        if (mAcceptButton) As<Window>(mAcceptButton->GetWindow())->SetFlag(kFlagEnabled, 0);
        if (mPicture) static_cast<Window *>(mPicture->GetWindow())->Hide();
        return true;
    }
    cRZString fileName;
    if (mList->GetCellText(static_cast<uint32_t>(row), kFileColumn, &fileName)) SelectTerrain(fileName);
    return true;
}

void cTSWinProcNeighborhoodImport::SelectTerrain(cRZString &fileName)
{
    cRZString path;
    GetTerrainsFolder(path);
    path.Append(*fileName.AsInterface());
    mTerrainFile = *path.AsInterface();
    if (mAcceptButton) As<Window>(mAcceptButton->GetWindow())->SetFlag(kFlagEnabled, 1);
    if (!mPicture) return;

    fileName.Erase(fileName.Strlen() - kTerrainExtensionLength, kTerrainExtensionLength);
    mTerrainName = *fileName.AsInterface();
    cRZAutoRefCount<cIGZLegacyImage> image;
    LoadTerrainImage(&fileName, image.AsPPVoid(), true);
    mPicture->SetImage(image ? image.Get() : mDefaultImage.Get());
    static_cast<Window *>(mPicture->GetWindow())->SetVisible(1);
}

bool cTSWinProcNeighborhoodImport::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    if (message->param2 == kAcceptButton) {
        AskForNameAndDescription();
        return true;
    }
    if (message->param2 == kCancelButton) {
        ServiceCallWithHeld(window, kCancelled);
        return true;
    }
    return false;
}

bool cTSWinProcNeighborhoodImport::CreateNameDialog()
{
    if (!mNameDialog) {
        mNameDialog = new cTSWinProcNeighborhoodImportNameAndDescr;
        mNameDialog->Init(mNameDialogControls.AsOut());
    }
    return static_cast<bool>(mNameDialog);
}

void cTSWinProcNeighborhoodImport::AskForNameAndDescription()
{
    if (!CreateNameDialog()) return;
    cRZString fileName;
    if (mList) mList->GetCellText(static_cast<uint32_t>(mList->GetFirstSelectedRow()), kFileColumn, &fileName);
    if (mNameDialog->Run(&fileName) != cITSWinProcNeighborhoodImportNameAndDescr::kAccepted) return;
    mNameDialog->GetDescription(&mDescription);
    mNameDialog->GetName(&mName);
    mNameDialog->GetTerrainType(&mTerrainType);
    if (!LoadTerrainImage(&mTerrainName, mThumbnail.AsPPVoid(), false)) mThumbnail = mDefaultImage;
    ServiceCallWithHeld(mWindow.Get(), kCreate);
}

// ---- cITSWinProcNeighborhoodImport ----------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodImport::Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category)
{
    if (controls == nullptr) return false;
    cTSUIPropertyTable scripts;
    cRZAutoRefCount<cIGZScriptableControlSet> indexScript;
    if (LoadUIScript(kIndexScript, nullptr, nullptr, indexScript.AsOut(), true)) {
        scripts.LoadFromWindow(As<::cIGZWin>(indexScript->FindWindowById(kScriptsWindow)));
    }
    mKind = kind;
    if (cTSProductInfo::RunningProduct() == kSharedDialogProduct && (kind == kSecondHolidayKind || kind == kThirdHolidayKind)) {
        kind = kFirstHolidayKind;
    }
    cRZString key;
    key.Sprintf("Script_%d_%d", kind, category);
    const uint32_t script = scripts.GetNumber(key.ToChar(), true);
    return LoadDialogWindow(script != 0 ? script : kDefaultScript, this, controls);
}

uint32_t cTSWinProcNeighborhoodImport::Run()
{
    uint32_t choice = kCancelled;
    if (mWindow && !mRunning) {
        const WindowManagerRef winMgr;
        if (winMgr) {
            mRunning = true;
            vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
            if (mPicture) static_cast<Window *>(mPicture->GetWindow())->Hide();
            ShowCaption();
            FillList();
            if (mList) mList->SelectRow(0, true, true, false);
            choice = winMgr->DoModal(mWindow.Get());
        }
    }
    mRunning = false; // even for a second call while the dialog is up
    return choice;
}

// The holiday kinds are named in the caption.
void cTSWinProcNeighborhoodImport::ShowCaption()
{
    uint16_t kindName;
    switch (mKind) {
    case kFirstHolidayKind: kindName = 0x16; break;
    case kSecondHolidayKind: kindName = 0x18; break;
    case kThirdHolidayKind: kindName = 0x17; break;
    default: return;
    }
    if (mCaptionFormat.IsEmpty()) return;
    cRZString caption;
    caption.Sprintf(mCaptionFormat.ToChar(), TableText(0xdd, kindName, kStringGroup).ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kCaption, &caption);
}

void cTSWinProcNeighborhoodImport::FillList()
{
    if (!mList) return;
    mList->ClearRows(true);
    SetChildFlagNotify(mWindow.Get(), kEmptyText, 0, 0);
    cRZString folder;
    GetTerrainsFolder(folder);
    if (!as2::DirectoryExists(&folder)) {
        appbase::CreateDirectories(&folder);
        return;
    }
    DirectoryScan scan(&folder, false, false, false);
    dscan::PathList files;
    scan.ListFiles(&files);
    if (files.empty()) {
        cRZAutoRefCount<cIGZWinText> text;
        if (mWindow->GetChildInterface(kEmptyText, cIGZWinText::kIID, text.AsPPVoid())) {
            cRZString caption(TableText(0x83, 0x22, kStringGroup).ToChar());
            caption.Append("\n");
            caption.Append(*folder.AsInterface());
            text->SetCaption(&caption);
            As<Window>(text->GetWindow())->SetVisible(1);
        }
        return;
    }
    for (const dscan::Path &file : files) {
        if (!rzstring::EndsWith(file.s, kTerrainExtension, kTerrainExtensionLength, true)) continue;
        AddTextRow(mList.Get(), &file.s, mListStyle, StringKeyParser::Crc24(file.s.ToChar(), false));
    }
}

bool cTSWinProcNeighborhoodImport::GetTerrainFile(cIGZString *path)
{
    path->Copy(mTerrainFile);
    return path->Strlen() != 0;
}

void cTSWinProcNeighborhoodImport::GetName(cIGZString *name) { name->Copy(mName); }

void cTSWinProcNeighborhoodImport::GetDescription(cIGZString *description) { description->Copy(mDescription); }

cIGZUnknown *cTSWinProcNeighborhoodImport::GetThumbnail() { return mThumbnail.Get(); }

void cTSWinProcNeighborhoodImport::GetTerrainType(cIGZString *type) { type->Copy(mTerrainType); }

void cTSWinProcNeighborhoodImport::Center()
{
    if (!mRunning) return;
    const WindowManagerRef winMgr;
    if (winMgr) vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
    if (mNameDialog) mNameDialog->Center();
}

// ---- The terrains' pictures -----------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodImport::GetTerrainTypeOfFile(const cIGZString *fileName, cIGZString *type)
{
    const TerrainType *const terrain = TerrainTypeOfFile(*fileName);
    if (terrain == nullptr) return false;
    *type = *terrain->mName;
    return true;
}

bool cTSWinProcNeighborhoodImport::LoadTerrainImage(const cIGZString *name, void **image, bool typeFromName)
{
    cRZString imageName(*name);
    cRZString terrainType;
    if (typeFromName) {
        cRZString fileName(*name);
        fileName.Append(kTerrainExtension);
        GetTerrainTypeOfFile(&fileName, &terrainType);
    } else {
        terrainType = *mTerrainType.AsInterface();
    }
    if (const TerrainType *const terrain = FindTerrainType(terrainType)) imageName.Append(terrain->mFileSuffix);

    cRZAutoRefCount<cIGZPersistResourceManager> manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
    cRZString path;
    if (!manager || !GetTerrainsFolder(path)) return false;

    // The folder's pictures are resources for as long as this takes.
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> folder;
    if (!Succeeded(GZCOM()->GetClassObject(kDirectorySegmentClass, cIGZPersistDBSegmentDirectoryFiles::kIid,
                                           folder.AsPPVoid()))) {
        return false;
    }
    folder->SetHashNameInstances(true);
    if (cIGZPersistRESIDtoExtensionMap *const extensions = folder->GetExtensionMap()) {
        extensions->AddExtension(kImageType, cRZString(kImageExtension));
    }
    if (!folder->Init()) return false;
    bool loaded = false;
    if (folder->SetPath(path) && Succeeded(manager->AddSegment(folder->AsPersistDBSegment()))) {
        loaded = LoadImageFile(manager.Get(), folder.Get(), imageName, image);
        manager->RemoveSegment(folder->AsPersistDBSegment());
    }
    folder->Shutdown();
    return loaded;
}

bool cTSWinProcNeighborhoodImport::LoadImageFile(cIGZPersistResourceManager *manager,
                                                 cIGZPersistDBSegmentDirectoryFiles *folder, const cRZString &name,
                                                 void **image)
{
    cGZPersistResourceKey key{};
    const cRZString extension(kImageExtension);
    if (!folder->KeyFromFileName(&name, &extension, &key)) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> resource;
    if (!Succeeded(manager->GetResource(key, cIGZPersistBufferResource::kIid, resource.AsPPVoid(), 0, 0))) return false;
    cRZAutoRefCount<cIGZBuffer> buffer;
    return resource->QueryBuffer(cIGZBuffer::kIid, buffer.AsPPVoid()) && buffer->QueryInterface(cIGZBuffer::kIid, image);
}
