// src/ui/cTSWinProcAddToInventoryPanel.h
#include "ui/cTSWinProcAddToInventoryPanel.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSObject.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcAddToInventoryPanel_Constructor=??0cTSWinProcAddToInventoryPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAddToInventoryPanel_Destructor=??1cTSWinProcAddToInventoryPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAddToInventoryPanel_vftable=??_7cTSWinProcAddToInventoryPanel@@6B@")

namespace {

constexpr int32_t kButtonToggled = 0x287259f6; // cGZWinBtn's command
constexpr uint32_t kBitmapIid = 0xc12cea13;
constexpr uint32_t kTextIid = 0x212cdc1f;
constexpr uint32_t kPictureFormat = 3;

using ImageRef = cRZAutoRefCount<cIGZLegacyImage>;

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

cITSUIThumbnailService *ThumbnailService()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
}

// Gives the bitmap an empty image of its window's size, unless it has one.
void NeedImage(cIGZWinBitmap *bitmap)
{
    ImageRef image;
    bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    if (image) return;
    cRZAutoRefCount<cIGZBuffer> empty;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, empty.AsPPVoid());
    empty->Init(WindowOf(bitmap)->GetWidth(), WindowOf(bitmap)->GetHeight(), kPictureFormat, ColorFormatBits(kPictureFormat));
    bitmap->SetImage(As<cIGZLegacyImage>(empty.Get()));
}

} // namespace

cTSWinProcAddToInventoryPanel::cTSWinProcAddToInventoryPanel() {}

cTSWinProcAddToInventoryPanel::~cTSWinProcAddToInventoryPanel() noexcept {}

bool cTSWinProcAddToInventoryPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, kBitmapIid, mPicture.AsPPVoid());
    return true;
}

bool cTSWinProcAddToInventoryPanel::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    return true;
}

bool cTSWinProcAddToInventoryPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kButtonToggled && OnButton(window, message);
}

bool cTSWinProcAddToInventoryPanel::OnButton(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param2 != kAddButton) return false;
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandAddObject, mObjectId, 0);
    return true;
}

bool cTSWinProcAddToInventoryPanel::ShowObject(cITSObject *object, const cIGZString *)
{
    mObjectId = object ? static_cast<int16_t>(object->GetObjectId()) : 0;
    if (!mWindow) return false;
    for (uint32_t control : {kAddButton, kText, kPicture})
        SetChildFlagNotify(As<ifaces::cIGZWin>(mWindow.Get()), control, object != nullptr, 0);
    SetChildFlagNotify(As<ifaces::cIGZWin>(mWindow.Get()), kNoObjectText, object == nullptr, 0);
    if (!object) return false;
    if (mPicture) ShowPicture(object);
    ShowText(object);
    return false;
}

void cTSWinProcAddToInventoryPanel::ShowPicture(cITSObject *object)
{
    ImageRef picture;
    if (cITSUIThumbnailService *const thumbnails = ThumbnailService()) {
        NeedImage(mPicture.Get());
        cIGZWin *const window = WindowOf(mPicture.Get());
        thumbnails->GetScaledSceneThumbnail(As<cIGZUnknown>(object), window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                            picture.AsPPVoid());
    }
    if (picture) {
        WindowOf(mPicture.Get())->SetVisible(true);
        mPicture->SetImage(picture.Get());
    } else {
        WindowOf(mPicture.Get())->Hide();
    }
}

void cTSWinProcAddToInventoryPanel::ShowText(cITSObject *object)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (!mWindow->GetChildInterfaceRecursive(kText, kTextIid, text.AsPPVoid())) return;
    if (mTextFormat.IsEmpty()) mTextFormat = *text->GetWindow()->GetCaption();
    cRZString name;
    object->GetNameInto(&name, false);
    cRZString caption;
    caption.Sprintf(mTextFormat.ToChar(), name.ToChar());
    text->SetCaption(&caption);
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcAddToInventoryPanelAdapters;

cTSWinProcAddToInventoryPanel *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcAddToInventoryPanel::~cTSWinProcAddToInventoryPanel();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
bool __fastcall Adapters::ShowObject(Self *self, void *, cITSObject *object, const cIGZString *unused)
{
    return self->Self::ShowObject(object, unused);
}
