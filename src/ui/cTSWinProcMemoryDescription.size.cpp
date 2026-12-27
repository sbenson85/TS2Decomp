// cTSWinProcMemoryDescription (src/ui/cTSWinProcMemoryDescription.h). Built /O1 as the game's.
#include "ui/cTSWinProcMemoryDescription.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters2.h" // GetUIServiceManager
#include "ui/UINameText.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcMemoryDescription_Constructor=??0cTSWinProcMemoryDescription@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcMemoryDescription_Destructor=??1cTSWinProcMemoryDescription@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMemoryDescription_vftable=??_7cTSWinProcMemoryDescription@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMemoryDescription_popup_vftable=??_7cTSWinProcMemoryDescription@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMemoryDescription_face_vftable=??_7cTSWinProcMemoryDescription@@6B@")

namespace {

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kSubjectTable = 0x91;
constexpr uint16_t kSubjectText = 0x11; // of the full name

cRZAutoRefCount<cIGZWinText> FindText(cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinText> text;
    window->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

} // namespace

cTSWinProcMemoryDescription::cTSWinProcMemoryDescription() {}

cTSWinProcMemoryDescription::~cTSWinProcMemoryDescription() noexcept {}

bool cTSWinProcMemoryDescription::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMemoryDescription::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMemoryDescription *>(this);
    AddRef();
    return true;
}

bool cTSWinProcMemoryDescription::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    mLeastHeight = PopupWindow()->GetHeight();
    if (ifaces::cIGZWin *const frame = PopupWindow()->GetChildWindowFromID(kPictureFrame)) {
        mFrameTop = frame->GetTop();
        mBelowFrame = mLeastHeight - frame->GetBottom();
    }
    return true;
}

bool cTSWinProcMemoryDescription::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMemory = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

// ---- what it shows ---------------------------------------------------------------------------------------------------

void cTSWinProcMemoryDescription::OnBeforeShow()
{
    if (!mMemory || !PopupWindow()) return;
    const cRZAutoRefCount<cITSObjectSelector> subject(mMemory->GetSubject());

    if (const auto title = FindText(PopupWindow(), kTitle)) title->SetCaption(mMemory->GetName());
    int32_t y = ShowSubjectName(subject.Get(), mFrameTop);
    cRZAutoRefCount<cIGZWin> frame;
    if (PopupWindow()->GetChildInterface(kPictureFrame, cIGZWin::kIid, frame.AsPPVoid())) {
        frame->MoveTo(frame->GetLeft(), y);
        ShowSubjectPicture(subject.Get(), frame.Get());
    }
    y = ShowDescription(y);

    auto bottom = static_cast<uint32_t>(y);
    if (frame) bottom = std::max(bottom, static_cast<uint32_t>(frame->GetBottom()));
    PopupWindow()->SetHeight(std::max(bottom + mBelowFrame, mLeastHeight));
    UpdateLayout();
}

// Only Sims have a name of their own to show.
int32_t cTSWinProcMemoryDescription::ShowSubjectName(cITSObjectSelector *subject, int32_t y)
{
    const auto control = FindText(PopupWindow(), kSubjectName);
    if (!control) return y;
    if (!subject || !subject->IsPortalType()) {
        control->GetWindow()->Hide();
        return y;
    }
    cRZString firstName, lastName, text;
    subject->CopyCatalogName(&firstName);
    subject->CopyCatalogDescription(&lastName);
    const cRZString fullName(*ui_text::JoinFullName(&firstName, &lastName));
    text.Sprintf(vacation_ui::TableText(kSubjectTable, kSubjectText, kTextGroup).ToChar(), fullName.ToChar());
    control->SetCaption(&text);
    control->GetWindow()->SetVisible(1);
    return control->GetWindow()->GetBottom();
}

int32_t cTSWinProcMemoryDescription::ShowDescription(int32_t y)
{
    const auto control = FindText(PopupWindow(), kDescription);
    if (!control) return y;
    control->GetWindow()->MoveTo(control->GetWindow()->GetLeft(), y);
    control->SetCaption(mMemory->GetDescription());
    control->SizeToText(false, false);
    return control->GetWindow()->GetBottom();
}

void cTSWinProcMemoryDescription::ShowSubjectPicture(cITSObjectSelector *subject, cIGZWin *frame)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    auto *const pictureWindow = static_cast<cIGZWin *>(picture->GetWindow());
    pictureWindow->Hide();
    if (!mPictureMask) picture->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());
    if (!mPictureMask) return;
    const uint32_t width = mPictureMask->GetWidth();
    const uint32_t height = mPictureMask->GetHeight();
    cITSUIServiceManager *const services = subject ? GetUIServiceManager() : nullptr;
    auto *const thumbnails = services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
    if (!thumbnails) return;

    cRZAutoRefCount<cIGZBuffer> image;
    bool isPrebuilt = false;
    if (subject->IsPortalType()) {
        thumbnails->GetScaledSelectorThumbnail(subject, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, true);
    } else {
        thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, subject, width, height, cIGZBuffer::kIid, image.AsPPVoid(),
                                              true, 0);
    }
    if (!image) return;
    ui_image::ApplyAlphaMask(mPictureMask.Get(), image.Get());
    picture->SetImage(As<cIGZLegacyImage>(image.Get()));
    pictureWindow->SetFlag(cGZWin::kFlagBufferAlpha, !isPrebuilt);
    pictureWindow->SetVisible(1);
}
