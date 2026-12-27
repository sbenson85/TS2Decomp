// cTSWinProcSelectTurnOnOffDialog and its thumbnails (src/ui/cTSWinProcSelectTurnOnOffDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSString.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectTurnOnOffDialog_vftable=??_7cTSWinProcSelectTurnOnOffDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectTurnOnOffDialog_grid_vftable=??_7cTSWinProcSelectTurnOnOffDialog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectTurnOnOffDialog_msgtarget_vftable=??_7cTSWinProcSelectTurnOnOffDialog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTurnOnOffDialogThumbnail_vftable=??_7cTSWinProcTurnOnOffDialogThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcSelectTurnOnOffDialog_Constructor=??0cTSWinProcSelectTurnOnOffDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSelectTurnOnOffDialog_Destructor=??1cTSWinProcSelectTurnOnOffDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTurnOnOffDialogThumbnail_Constructor=??0cTSWinProcTurnOnOffDialogThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTurnOnOffDialogThumbnail_Destructor=??1cTSWinProcTurnOnOffDialogThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kDialogScript = 0xcafe7000;
constexpr uint32_t kThumbnailScript = 0xcafe7005;

// Windows of the thumbnail's script.
constexpr uint32_t kButton = 1;
constexpr uint32_t kPicture = 2;

constexpr uint32_t kPictureGroup = 0x499db772;
constexpr uint32_t kBufferClassId = 0xc470d325; // cGZBuffer

cITSAttractionManager *AttractionManager()
{
    return static_cast<cITSAttractionManager *>(TSGlobals()->GetAttractionManager());
}

struct AttractionName : cTSString {
    explicit AttractionName(const cTSAttraction *attraction)
    {
        Construct(attraction->mNameTable, attraction->mNameString, attraction->mNameGroup, kStringTableType);
    }
};

} // namespace

// ---- The thumbnail --------------------------------------------------------------------------------------------------

cTSWinProcTurnOnOffDialogThumbnail::cTSWinProcTurnOnOffDialogThumbnail() {}

cTSWinProcTurnOnOffDialogThumbnail::~cTSWinProcTurnOnOffDialogThumbnail() noexcept {}

bool cTSWinProcTurnOnOffDialogThumbnail::OnGenMessage5(Window *window, WindowMessage *message)
{
    const bool taken = cRZWinProc4::OnGenMessage5(window, message);
    if (taken) mWindow = window;
    return taken;
}

bool cTSWinProcTurnOnOffDialogThumbnail::OnGenMessage6(Window *window, WindowMessage *message)
{
    mWindow = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcTurnOnOffDialogThumbnail::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcTurnOnOffDialogThumbnail::OnButtonClick(Window *, WindowMessage *message)
{
    if (message->param2 == kButton) {
        PostWindowMessageWords(As<::cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandAttractionPicked,
                               static_cast<uint32_t>(mAttraction), 0);
    }
    return false;
}

void cTSWinProcTurnOnOffDialogThumbnail::SetAttraction(int32_t index)
{
    mAttraction = index;
    cITSAttractionManager *const manager = AttractionManager();
    if (!mWindow || manager == nullptr) return;
    const cTSAttraction *const attraction = manager->GetAttraction(static_cast<uint32_t>(index));
    if (attraction == nullptr) return;
    ShowPicture(attraction);
    ShowName(attraction);
}

void cTSWinProcTurnOnOffDialogThumbnail::ShowPicture(const cTSAttraction *attraction)
{
    cRZAutoRefCount<cIGZBuffer> image;
    ui_image::LoadUIImageResource(attraction->mIcon, cIGZBuffer::kIid, image.AsPPVoid(), kPictureGroup);
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()) || !image) return;
    cRZAutoRefCount<cIGZBuffer> scaled;
    // Whether there is one is the answer's low byte.
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(kBufferClassId, cIGZBuffer::kIid, scaled.AsPPVoid())) != 0) {
        auto *const window = static_cast<Window *>(picture->GetWindow());
        const cGZColorType color = image->GetNativeColorType();
        if (scaled->Init(window->GetWidth(), window->GetHeight(), color.format, color.bits))
            ui_image::ResampleBuffer(scaled.Get(), image.Get(), 0);
    }
    if (scaled) picture->SetImage(reinterpret_cast<cIGZLegacyImage *>(scaled.Get()));
}

void cTSWinProcTurnOnOffDialogThumbnail::ShowName(const cTSAttraction *attraction)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    const AttractionName name(attraction);
    button->SetTooltip(&name.mString);
}

void cTSWinProcTurnOnOffDialogThumbnail::SetSelected(bool selected)
{
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

// ---- The dialog -----------------------------------------------------------------------------------------------------

cTSWinProcSelectTurnOnOffDialog::cTSWinProcSelectTurnOnOffDialog() {}

cTSWinProcSelectTurnOnOffDialog::~cTSWinProcSelectTurnOnOffDialog() noexcept {}

bool cTSWinProcSelectTurnOnOffDialog::Run(int32_t current, const Taken *taken)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadWindow(controls.AsOut()) || !mWindow) return false;
    controls->SetOwnsWindows(false);
    auto *const windows = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    if (windows == nullptr) return false;
    if (auto *const mainWindow = static_cast<Window *>(windows->GetMainWindow())) CenterWindow(mainWindow);

    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea, false);
    mThumbMarginX[0] = 0;
    mThumbMarginY[0] = 0;
    SetWindowEnabled(mWindow.Get(), kAcceptButton, 0);
    ChooseAttractions(current, *taken);
    UpdateLayout();
    if (windows->DoModal(mWindow.Get()) == 0) mSelected = kNoAttraction;
    return true;
}

void cTSWinProcSelectTurnOnOffDialog::CenterWindow(Window *mainWindow)
{
    const int32_t x = (mainWindow->GetWidth() - mWindow->GetWidth()) / 2;
    const int32_t y = (mainWindow->GetHeight() - mWindow->GetHeight()) / 2;
    mWindow->MoveTo(x, y);
}

void cTSWinProcSelectTurnOnOffDialog::ChooseAttractions(int32_t current, const Taken &taken)
{
    cITSAttractionManager *const manager = AttractionManager();
    cTSAttractionPtrVector available;
    if (manager != nullptr) manager->GetAvailableAttractions(&available);
    mAttractions.clear();
    if (current >= 0 && manager != nullptr) {
        if (const cTSAttraction *const attraction = manager->GetAttraction(static_cast<uint32_t>(current)))
            mAttractions.push_back(attraction);
    }
    for (const cTSAttraction *const attraction : available) {
        const int32_t index = static_cast<int32_t>(attraction->mIndex);
        if (index != current && std::find(taken.begin(), taken.end(), index) == taken.end())
            mAttractions.push_back(attraction);
    }
}

bool cTSWinProcSelectTurnOnOffDialog::LoadWindow(cIGZScriptableControlSet **controls)
{
    if (controls == nullptr) return false;
    if (!LoadUIScript(kDialogScript, nullptr, nullptr, controls, true) || *controls == nullptr) return false;
    auto *const window = As<Window>((*controls)->GetWindowAt(0));
    if (window == nullptr) return false;
    if (auto *const parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this));
}

bool cTSWinProcSelectTurnOnOffDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 != cTSWinProcTurnOnOffDialogThumbnail::kCommandAttractionPicked)
        return cTSWinProcGrid::OnCommand(window, message);
    mSelected = static_cast<int32_t>(message->param2);
    SetWindowEnabled(mWindow.Get(), kAcceptButton, mSelected != kNoAttraction);
    SetPage(mCurrentPage);
    ServiceCallWithHeld(window, 1);
    return true;
}

bool cTSWinProcSelectTurnOnOffDialog::OnGridCommand(Window *window, const WindowMessage *message)
{
    if (window == nullptr || (message->param2 != kAcceptButton && message->param2 != kCancelButton))
        return cTSWinProcGrid::OnGridCommand(window, message);
    ServiceCallWithHeld(window, message->param2 == kAcceptButton);
    return true;
}

bool cTSWinProcSelectTurnOnOffDialog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mAttractions.size()) return false;
    // Every cell's procedure is a thumbnail of ours (CreateCell).
    auto *const thumbnail = static_cast<cTSWinProcTurnOnOffDialogThumbnail *>(cell->mWinProc.Get());
    const auto attraction = static_cast<int32_t>(mAttractions[index]->mIndex);
    thumbnail->SetAttraction(attraction);
    thumbnail->SetSelected(attraction == mSelected);
    return true;
}

bool cTSWinProcSelectTurnOnOffDialog::CreateCell(Window *window, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcTurnOnOffDialogThumbnail> thumbnail(new cTSWinProcTurnOnOffDialogThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSelectTurnOnOffDialogAdapters;
using ThumbnailAdapters = cTSWinProcTurnOnOffDialogThumbnailAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *window, GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
bool __fastcall Adapters::OnGridCommand(Self *self, void *, Window *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
bool __fastcall Adapters::Run(Self *self, void *, int32_t current, const Self::Taken *taken)
{
    return self->Self::Run(current, taken);
}
bool __fastcall Adapters::LoadWindow(Self *self, void *, cIGZScriptableControlSet **controls)
{
    return self->Self::LoadWindow(controls);
}

ThumbnailAdapters::Self *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall ThumbnailAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall ThumbnailAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall ThumbnailAdapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall ThumbnailAdapters::SetAttraction(Self *self, void *, int32_t attraction)
{
    self->Self::SetAttraction(attraction);
}
void __fastcall ThumbnailAdapters::SetSelected(Self *self, void *, bool selected) { self->Self::SetSelected(selected); }
