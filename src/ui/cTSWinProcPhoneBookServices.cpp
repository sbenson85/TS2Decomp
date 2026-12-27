// cTSWinProcPhoneBookServices and cTSWinProcPhoneServices (src/ui/cTSWinProcPhoneBookServices.h).
#include "ui/cTSWinProcPhoneBookServices.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookServices_Constructor=??0cTSWinProcPhoneBookServices@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookServices_Destructor=??1cTSWinProcPhoneBookServices@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookServices_vftable=??_7cTSWinProcPhoneBookServices@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookServices_face_vftable=??_7cTSWinProcPhoneBookServices@@6BcITSWinProcPhoneBookDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookServices_object_dialog_vftable=??_7cTSWinProcPhoneBookServices@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookServices_services_vftable=??_7cTSWinProcPhoneBookServices@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneServices_Constructor=??0cTSWinProcPhoneServices@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneServices_Destructor=??1cTSWinProcPhoneServices@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneServices_vftable=??_7cTSWinProcPhoneServices@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneServices_face_vftable=??_7cTSWinProcPhoneServices@@6BcITSWinProcPhoneBookDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneServices_object_dialog_vftable=??_7cTSWinProcPhoneServices@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneServices_services_vftable=??_7cTSWinProcPhoneServices@@6BcTSWinProcPhoneBookServices@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneServices_phone_services_vftable=??_7cTSWinProcPhoneServices@@6BcITSWinProcPhoneServices@@@")

namespace {

constexpr uint32_t kMarginColumnWidth = 3;
constexpr uint32_t kFlagBufferAlpha = 0x40; // the window's flag for SetFlag: drawn with its image's own alpha

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPhoneBookServices::cTSWinProcPhoneBookServices() { mScriptInstance = kDialogScript; }

cTSWinProcPhoneBookServices::~cTSWinProcPhoneBookServices() noexcept {}

cITSWinProcPhoneBookServices *__cdecl cTSWinProcPhoneBookServices::Create() { return new cTSWinProcPhoneBookServices; }

bool cTSWinProcPhoneBookServices::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPhoneBookServices::kIID) return cTSWinProcPhoneBookDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPhoneBookServices *>(this);
    AddRef();
    return true;
}

cTSWinProcPhoneServices::cTSWinProcPhoneServices() {}

cTSWinProcPhoneServices::~cTSWinProcPhoneServices() noexcept {}

cITSWinProcPhoneServices *__cdecl cTSWinProcPhoneServices::Create() { return new cTSWinProcPhoneServices; }

bool cTSWinProcPhoneServices::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPhoneServices::kIID) return cTSWinProcPhoneBookServices::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPhoneServices *>(this);
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookServices::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPhoneBookDialog::OnGenMessage5(window, message)) return false;
    mWindow->GetChildInterface(kInstructionText, cIGZWinText::kIID, mInstruction.AsPPVoid());
    mWindow->GetChildInterface(kNameText, cIGZWinText::kIID, mName.AsPPVoid());
    if (mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid()))
        mPicture->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());

    if (InitListBox(kList, cITSWinListBox::kIid, mList.AsPPVoid())) {
        mList->AddColumn(kMarginColumnWidth);
        mList->AddColumn(static_cast<uint32_t>(mList->AsIGZWin()->GetWidth()) - kMarginColumnWidth);
        mList->AddSortCriterion(kNameColumn, true, nullptr);
    }
    return true;
}

bool cTSWinProcPhoneBookServices::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandListSelection) || !mList || message->param2 != kList)
        return cTSWinProcPhoneBookDialog::OnCommand(window, message);

    const int32_t row = mList->GetFirstSelectedRow();
    if (row == -1) {
        if (mName) mName->GetWindow()->Hide();
        if (mPicture) static_cast<ifaces::cIGZWin *>(mPicture->GetWindow())->Hide();
        SetAcceptEnabled(0);
        return true;
    }
    if (mName) ShowName(static_cast<uint32_t>(row));
    if (mPicture && mPictureMask) ShowPicture(static_cast<uint32_t>(row));
    SetAcceptEnabled(1);
    return true;
}

bool cTSWinProcPhoneBookServices::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    return cTSWinProcPhoneBookDialog::OnButtonClick(window, message);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookServices::AcceptChoice()
{
    if (!cTSWinProcPhoneBookDialog::AcceptChoice() || !mStackObject) return false;
    if (ObjectIds *const picked = GetIdList()) {
        picked->clear();
        picked->push_back(static_cast<int16_t>(GetSelectedKey()));
    }
    return true;
}

bool cTSWinProcPhoneServices::AcceptChoice()
{
    if (!cTSWinProcPhoneBookDialog::AcceptChoice() || !mStackObject) return false;
    if (ObjectIds *const picked = GetIdList()) {
        const uint32_t definitionId = GetSelectedKey();
        picked->clear();
        picked->push_back(static_cast<int16_t>(definitionId));
        picked->push_back(static_cast<int16_t>(definitionId >> 16));
    }
    return true;
}

bool cTSWinProcPhoneBookServices::OnBeforeModal()
{
    SetAcceptEnabled(0);
    if (mInstruction) {
        const cRZString text = GetTextOr(0, kInstructionDefaultText);
        mInstruction->SetCaption(&text);
    }
    ClearServices();
    ListServices();
    if (mList) { // DEVIATION(ub-fix): 0x6df735 sorts the list unchecked, then checks it for the rest
        mList->Sort();
        mList->SelectRow(0, true, true, false);
    }
    return cTSWinProcPhoneBookDialog::OnBeforeModal();
}

void cTSWinProcPhoneBookServices::ShowName(uint32_t row)
{
    cRZString name;
    if (!mList->GetCellText(row, kNameColumn, &name)) return;
    cRZString text;
    text.Sprintf(GetTextOr(1, kNameFormatText).ToChar(), name.ToChar());
    mName->SetCaption(&text);
    mName->GetWindow()->SetVisible(1);
}

void cTSWinProcPhoneBookServices::ShowPicture(uint32_t row)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(mPicture->GetWindow());
    window->SetFlag(kFlagBufferAlpha, 1);
    uint32_t cellData = 0;
    mList->GetCellData(row, kNameColumn, &cellData);
    const cRZAutoRefCount<cIGZBuffer> image = LoadServicePicture(reinterpret_cast<cITSObjectSelector *>(cellData));
    if (!image) {
        window->Hide();
        return;
    }
    ui_image::ApplyAlphaMask(mPictureMask.Get(), image.Get());
    mPicture->SetImage(As<cIGZLegacyImage>(image.Get()));
    window->SetVisible(1);
}

// The Sim's portrait when the service is a Sim, else the object's catalogue picture. One of the catalogue's ready-made
// pictures is drawn without its own alpha.
cRZAutoRefCount<cIGZBuffer> cTSWinProcPhoneBookServices::LoadServicePicture(cITSObjectSelector *selector)
{
    cRZAutoRefCount<cIGZBuffer> image;
    cITSUIServiceManager *const services = selector ? GetUIServiceManager() : nullptr;
    auto *const thumbnails = services ? As<cITSUIThumbnailService>(services->GetService3()) : nullptr;
    if (!thumbnails) return image;
    const uint32_t width = mPictureMask->GetWidth();
    const uint32_t height = mPictureMask->GetHeight();
    if (selector->IsPortalType()) {
        thumbnails->GetScaledSelectorThumbnail(selector, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, true);
        return image;
    }
    bool isPrebuilt = false;
    if (thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, selector, width, height, cIGZBuffer::kIid, image.AsPPVoid(),
                                              true, 0))
        static_cast<ifaces::cIGZWin *>(mPicture->GetWindow())->SetFlag(kFlagBufferAlpha, !isPrebuilt);
    return image;
}

// ---- the services ----------------------------------------------------------------------------------------------------

void cTSWinProcPhoneBookServices::ListServices()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (!objects || !mStackObject) return;
    const ObjectIds *const ids = GetIdList();
    if (!ids) return;
    for (const int16_t id : *ids) {
        if (auto *const object = As<ifaces::cTSObject>(objects->FindObject(id)))
            AddService(As<cITSObjectSelector>(object->GetObjectInfo()), static_cast<uint32_t>(id));
    }
}

void cTSWinProcPhoneServices::ListServices()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const definitions = globals ? globals->GetObjectDefTable() : nullptr;
    if (!definitions || !mStackObject) return;
    const ObjectIds *const words = GetIdList();
    if (!words) return;
    for (size_t i = 0; i + 1 < words->size(); i += 2) {
        const uint32_t definitionId =
            static_cast<uint16_t>((*words)[i]) | static_cast<uint32_t>(static_cast<uint16_t>((*words)[i + 1])) << 16;
        if (void *const definition = definitions->FindRecord(definitionId))
            AddService(As<cITSObjectSelector>(definition), definitionId);
    }
}

void cTSWinProcPhoneBookServices::AddService(cITSObjectSelector *selector, uint32_t key)
{
    if (!mList || !selector) return;
    cRZString name;
    if (!selector->CopyCatalogName(&name)) return;
    AddRow(mList.Get(), nullptr, key);
    AddTextToLastRow(mList.Get(), &name, selector);
}

void cTSWinProcPhoneBookServices::ClearServices()
{
    if (mList) mList->ClearRows(true);
}

uint32_t cTSWinProcPhoneBookServices::GetSelectedKey()
{
    const int32_t row = mList ? mList->GetFirstSelectedRow() : -1;
    uint32_t key = 0;
    return row != -1 && mList->GetRowKey(static_cast<uint32_t>(row), &key) ? key : 0;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPhoneBookServicesAdapters;
using PhoneServicesAdapters = cTSWinProcPhoneServicesAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPhoneBookServices *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPhoneBookServices::~cTSWinProcPhoneBookServices(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
bool __fastcall Adapters::OnBeforeModal(Self *self) { return self->Self::OnBeforeModal(); }
void __fastcall Adapters::ListServices(Self *self) { self->Self::ListServices(); }

bool __fastcall PhoneServicesAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPhoneServices *__fastcall PhoneServicesAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPhoneServices::~cTSWinProcPhoneServices(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall PhoneServicesAdapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
void __fastcall PhoneServicesAdapters::ListServices(Self *self) { self->Self::ListServices(); }
