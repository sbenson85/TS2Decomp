// cTSWinProcAlbumBlogBinThumbnail (src/ui/cTSWinProcAlbumBlogBinThumbnail.h).
// Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"

#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "ui/AlbumPictures.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBinThumbnail_vftable=??_7cTSWinProcAlbumBlogBinThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBinThumbnail_face_vftable=??_7cTSWinProcAlbumBlogBinThumbnail@@6BcITSWinProcAlbumBlogBinThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumBlogBinThumbnail_Constructor=??0cTSWinProcAlbumBlogBinThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumBlogBinThumbnail_Destructor=??1cTSWinProcAlbumBlogBinThumbnail@@UAE@XZ")

using namespace nTSUI;

namespace {

constexpr uint16_t kPlaceholderTable = 0xa9;
constexpr uint16_t kPlaceholderEntry = 0x22;

constexpr uint32_t kEditFlagDisableNewlines = 0x800;
constexpr uint32_t kEditFlagWrap = 0x20000;
constexpr uint32_t kEditFlagSelectOnFocus = 0x8000;

// What stands in an entry the player has not written.
album::TableText Placeholder() { return {kPlaceholderTable, kPlaceholderEntry}; }

} // namespace

cTSWinProcAlbumBlogBinThumbnail::cTSWinProcAlbumBlogBinThumbnail() = default;

cTSWinProcAlbumBlogBinThumbnail::~cTSWinProcAlbumBlogBinThumbnail() noexcept = default;

bool cTSWinProcAlbumBlogBinThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcAlbumBlogBinThumbnail::kIID) {
        *ppv = static_cast<cITSWinProcAlbumBlogBinThumbnail *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcAlbumBlogBinThumbnail::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgEditSubmit) {
        if (reinterpret_cast<void *>(message->param1) == mCaptionEdit.Get()) {
            cRZString text;
            mCaptionEdit->GetText(text);
            if (text.Strlen() != 0 && mAlbumEntry.Get() != nullptr) {
                mAlbumEntry->SetText(text.ToChar());
            }
        }
        return true;
    }
    if (message->id == kMsgEditFocusLost) {
        if (reinterpret_cast<void *>(message->param1) == mCaptionEdit.Get()) {
            cRZString text;
            mCaptionEdit->GetText(text);
            if (text.Strlen() == 0) {
                mCaptionEdit->SetText(Placeholder().AsInterface(), false);
            }
        }
        return true;
    }
    if (message->id == kMsgEditFocusGain) {
        if (reinterpret_cast<void *>(message->param1) == mCaptionEdit.Get()) {
            if (!mSelected) {
                if (mWindow.Get() != nullptr) {
                    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
                    winMgr->SetFocus(mWindow.Get());
                    PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), 3, kCommandThumbSelected,
                                           GetAlbumIndex(), GetSlotId());
                }
            } else {
                cRZString text;
                mCaptionEdit->GetText(text);
                if (text.Strlen() != 0) {
                    if (std::strcmp(text.ToChar(), Placeholder().ToChar()) == 0) {
                        cRZString empty;
                        mCaptionEdit->SetText(&empty, false);
                    }
                }
                mCaptionEdit->ScrollToBottom();
                mCaptionEdit->SetInsertIndex(text.Strlen());
            }
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcAlbumBlogBinThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return true;

    mWindow->GetChildInterfaceRecursive(kControlThumbImage, cIGZWinBitmap::kIID, mThumbImage.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlCaptionEdit, cIGZWinTextEdit::kIID, mCaptionEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlSelectButton, cIGZWinBtn::kIID, mSelectButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlHighlightImage, cIGZWinBitmap::kIID, mHighlightImage.AsPPVoid());

    if (mCaptionEdit.Get() != nullptr) {
        mCaptionEdit->SetFlagBits(kEditFlagDisableNewlines);
        mCaptionEdit->SetFlagBits(kEditFlagWrap);
        mCaptionEdit->SetFlagBits(kEditFlagSelectOnFocus);
    }
    return true;
}

bool cTSWinProcAlbumBlogBinThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mThumbImage = nullptr;
    mSelectButton = nullptr;
    mCaptionEdit = nullptr;
    mHighlightImage = nullptr;
    mAlbumEntry = nullptr;
    return true;
}

bool cTSWinProcAlbumBlogBinThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcAlbumBlogBinThumbnail::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param2 != kControlSelectButton) return false;
    if (mWindow.Get() != nullptr) {
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), 3, kCommandThumbSelected, GetAlbumIndex(),
                               GetSlotId());
    }
    return true;
}

void cTSWinProcAlbumBlogBinThumbnail::Hide()
{
    if (mWindow.Get() != nullptr) mWindow->Hide();
}

void cTSWinProcAlbumBlogBinThumbnail::Show()
{
    if (mWindow.Get() != nullptr) mWindow->SetVisible(1);
}

void cTSWinProcAlbumBlogBinThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (selected) {
        if (mSelectButton.Get() != nullptr) mSelectButton->SetOn();
        if (mHighlightImage.Get() != nullptr) {
            album::WindowOf(mHighlightImage.Get())->SetVisible(1);
        }
        if (mCaptionEdit.Get() != nullptr) {
            auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
            winMgr->SetFocus(static_cast<ifaces::cIGZWin *>(mCaptionEdit->GetWindow()));
        }
    } else {
        if (mSelectButton.Get() != nullptr) mSelectButton->SetOff();
        if (mHighlightImage.Get() != nullptr) {
            album::WindowOf(mHighlightImage.Get())->Hide();
        }
    }
}

void cTSWinProcAlbumBlogBinThumbnail::SetAlbumEntry(cIAlbumEntry *entry)
{
    mAlbumEntry = entry;
    ShowEntry();
}

void cTSWinProcAlbumBlogBinThumbnail::ShowEntry()
{
    if (!mAlbumEntry) {
        if (mWindow) mWindow->Hide();
        return;
    }
    cRZString text(*mAlbumEntry->GetText());
    if (mCaptionEdit &&
        static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->GetFocus() != mCaptionEdit->GetWindow()) {
        if (text.IsEmpty()) text = Placeholder().ToChar();
        mCaptionEdit->SetText(&text, false);
    }

    const cRZString name(*mAlbumEntry->GetThumbnailFilename());
    if (name.IsEmpty()) {
        mWindow->Hide();
        return;
    }
    if (!album::AlbumManager()) return;
    if (const auto picture = album::LoadedPicture(album::Joined(*CurrentAlbumDirectory(), name)))
        album::ShowPicture(mThumbImage.Get(), picture.Get(), nullptr);
}

using Adapters = cTSWinProcAlbumBlogBinThumbnailAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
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
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
void __fastcall Adapters::SetAlbumEntry(Face *face, void *, cIAlbumEntry *entry)
{
    static_cast<Self *>(face)->Self::SetAlbumEntry(entry);
}
void __fastcall Adapters::ShowEntry(Self *self, void *) { self->ShowEntry(); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->OnButtonClick(window, message);
}
