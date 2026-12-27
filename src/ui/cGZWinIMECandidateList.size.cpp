// cGZWinIMECandidateList (lane 261219y): standalone-shape implementation of the IME candidate list window.
// Built for size (/O1) in the game.
#include "ui/cGZWinIMECandidateList.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinGrid.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/cRZString.h"
#include "ui/cIGZWinGrid.h"

#include <bit>
#include <new>
#include <string>

cGZWinIMECandidateList::cGZWinIMECandidateList()
    : cGZWinGen(), mIMEFlags(0), mColors{}, mFocusWindow(), mGrid(), mFont()
{
}

cGZWinIMECandidateList::~cGZWinIMECandidateList() noexcept = default;

cIGZWinIMECandidateList *__cdecl cGZWinIMECandidateList::Create() { return new cGZWinIMECandidateList(); }

bool cGZWinIMECandidateList::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinIMECandidateList::kIid) {
        *ppv = static_cast<cIGZWinIMECandidateList *>(this);
        AddRef();
        return true;
    }
    return cGZWinGen::QueryInterface(riid, ppv);
}

bool cGZWinIMECandidateList::DoMessage(cGZMessage *message)
{
    const uint32_t id = message->mId;
    if (id == kMsgKeyEvent) {
        if (mFocusWindow) return As<ifaces::cIGZWin>(mFocusWindow.Get())->DoMessage(message);
    } else if (id == cGZWinIMEServerW32::kMsgCandidatesChanged) {
        OnCandidatesChanged(std::bit_cast<const cGZIMECandidates *>(message->mData1));
    } else if (id == kMsgCandidateSelectionChanged) {
        OnSelectionChanged(std::bit_cast<const cGZIMECandidates *>(message->mData1));
    }
    return cGZWin::DoMessage(message);
}

bool cGZWinIMECandidateList::Activate()
{
    if (IsActivated()) return true;

    SetArea(10, 10, 100, 100);
    SetFlag(0x10000, 1);
    SetID(kWindowId);

    mFocusWindow.Assign(static_cast<cIGZUnknown *>(As<ifaces::cIGZWinMgr>(mWinMgr)->GetFocus()));
    if (mFocusWindow) {
        auto *const focusWin = As<ifaces::cIGZWin>(mFocusWindow.Get());
        int32_t x = 0;
        int32_t y = focusWin->GetHeight() + 2;
        focusWin->ConvertPointTo(mParent, &x, &y);
        MoveTo(x, y);
    } else {
        MoveTo(32, 32);
    }

    SetGenFlag(kFlagMoveable, true);
    SetGenFlag(kFlagSizeable, false);
    SetGenFlag(kFlagDefaultKeys, false);
    SetGenFlag(kFlagCloseVisible, false);
    SetGenFlag(kFlagGoBackVisible, false);
    SetGenFlag(kFlagMinMaxVisible, false);
    SetGenFlag(kFlagCloseDisabled, true);
    SetGenFlag(kFlagGoBackDisabled, true);
    SetGenFlag(kFlagMinMaxDisabled, true);
    SetGenFlag(kFlagNoTitleBar, true);
    SetGenFlag(kFlagNoFill, false);
    SetGenFlag(kFlagNoOutline, true);
    SetGenFlag(kFlagNoPaint, false);

    SetBackgroundColor(128, 128, 128);
    SetGutters(16, 16);
    cGZWinGen::Activate();

    if (!mFont) {
        ServiceQueryHolder ctrlMgr{};
        ctrlMgr.QueryWithIdsC();
        if (ctrlMgr.mObject) {
            SetFontObject(static_cast<cIGZWinCtrlMgr *>(ctrlMgr.mObject)->GetFont(kDefaultFontId));
        }
        ctrlMgr.ReleaseObject();
    }

    SetColor(0, ConvertRGBToNative(0, 0, 0));
    SetColor(1, ConvertRGBToNative(255, 255, 255));
    SetColor(2, ConvertRGBToNative(0, 0, 0));
    SetColor(3, ConvertRGBToNative(255, 255, 255));
    SetColor(4, ConvertRGBToNative(255, 255, 255));
    SetColor(5, ConvertRGBToNative(0, 0, 0));

    mGrid.Assign(cGZWinGrid::Create());

    auto *const grid = As<cIGZWinGrid>(mGrid.Get());
    grid->SetFontObject(mFont.Get());
    grid->SetMargins(0, 0, 0, 0);
    grid->SetUpList(2, 1, true);
    grid->ClearFlags(2);
    grid->ClearFlags(4);
    grid->SetFlags(0x200);
    grid->SetFlags(0x20);
    grid->ClearFlags(0x40);
    grid->SetFlags(0x1000);
    grid->ClearFlags(1);
    grid->GetWindow()->SetFlag(2, 0);
    grid->GetWindow()->SetNativeBackgroundColor(mColors[1]);
    for (uint32_t i = 0; i < kColorCount; ++i) {
        grid->SetColor(mColors[i], i);
    }
    InsertChild(grid->GetWindow());

    ScopedRef msgServer{};
    AcquireMessageServer(&msgServer);
    if (msgServer.mObject) {
        auto *const server = As<ifaces::cIGZMessageServer>(msgServer.mObject);
        cGZWin *const target = static_cast<cGZWin *>(this);
        server->AddNotification(target, cGZWinIMEServerW32::kMsgCandidatesChanged);
        server->AddNotification(target, kMsgCandidateSelectionChanged);
    }
    msgServer.ReleaseObject();
    return true;
}

bool cGZWinIMECandidateList::Teardown()
{
    if (IsActivated()) {
        if (HasCapture()) ReleaseCapture();
        if (mFocusWindow) {
            As<ifaces::cIGZWinMgr>(mWinMgr)->SetFocus(mFocusWindow.Get());
            mFocusWindow.Assign(nullptr);
        }

        ScopedRef msgServer{};
        AcquireMessageServer(&msgServer);
        if (msgServer.mObject) {
            auto *const server = As<ifaces::cIGZMessageServer>(msgServer.mObject);
            cGZWin *const target = static_cast<cGZWin *>(this);
            server->RemoveNotification(target, cGZWinIMEServerW32::kMsgCandidatesChanged);
            server->RemoveNotification(target, kMsgCandidateSelectionChanged);
        }
        msgServer.ReleaseObject();
    }
    return cGZWinGen::Teardown();
}

void cGZWinIMECandidateList::SetFontObject(cIGZUnknown *font)
{
    mFont.Assign(static_cast<cIGZFont *>(font));
    IsActivated(); // Preserved from original for virtual call-log parity.
}

bool cGZWinIMECandidateList::GetColor(int32_t index, uint32_t *native)
{
    if (index < static_cast<int32_t>(kColorCount)) {
        *native = mColors[index];
        return true;
    }
    return false;
}

bool cGZWinIMECandidateList::SetColor(int32_t index, uint32_t color)
{
    if (index < static_cast<int32_t>(kColorCount)) {
        mColors[index] = color;
        return true;
    }
    return false;
}

void cGZWinIMECandidateList::SetIMEFlagBits(uint32_t mask)
{
    if ((mIMEFlags & mask) == 0) SetIMEFlags(mIMEFlags | mask);
}

void cGZWinIMECandidateList::SetIMEFlags(uint32_t flags)
{
    if (flags != mIMEFlags) {
        mIMEFlags = flags;
        IsActivated(); // Preserved from original for virtual call-log parity.
    }
}

void cGZWinIMECandidateList::ClearIMEFlagBits(uint32_t mask)
{
    if ((mIMEFlags & mask) != 0) SetIMEFlags(mIMEFlags & ~mask);
}

bool cGZWinIMECandidateList::IsIMEFlagSet(uint32_t mask) { return (mIMEFlags & mask) != 0; }

void cGZWinIMECandidateList::UpdateCandidates(const cGZIMECandidates *candidates)
{
    const int32_t lineHeight = static_cast<int32_t>(mFont->GetLineHeight(0, 0));
    auto *const grid = As<cIGZWinGrid>(mGrid.Get());
    cGZRect cellBounds{};
    grid->GetCellBounds(&cellBounds);
    const int32_t existingRows = cellBounds.bottom - cellBounds.top;
    if (existingRows != 0) grid->DeleteRows(0, existingRows, 3);
    grid->SetDefaultRowHeight(lineHeight);

    int32_t col0Width = 12;
    int32_t col1Width = 12;
    for (uint32_t i = 0; i < candidates->count; ++i) {
        cRZString text;
        text.Sprintf("%d", i + 1);
        grid->SetCellText(0, static_cast<int32_t>(i), text.Data(), text.Strlen(), true, false);
        const int32_t w0 = static_cast<int32_t>(mFont->GetWidth(text.Data(), text.Strlen())) + 2;
        if (w0 > col0Width) col0Width = w0;

        std::u16string wide(candidates->items[i]);
        ConvertBytesToString(wide.data(), wide.size(), 0x10, text.AsInterface());
        grid->SetCellText(1, static_cast<int32_t>(i), text.Data(), text.Strlen(), true, false);
        const int32_t w1 = static_cast<int32_t>(mFont->GetWidth(text.Data(), text.Strlen())) + 2;
        if (w1 > col1Width) col1Width = w1;
    }

    const int32_t pad = lineHeight / 8;
    const int32_t col0Base = col0Width + 4;
    const int32_t col1Final = col1Width + (pad + 2) * 2;
    const int32_t gridWidth = col0Base + col1Final;
    const uint32_t visibleRows = candidates->count > 9u ? 9u : candidates->count;
    const int32_t gridHeight = static_cast<int32_t>(visibleRows) * (lineHeight + pad * 2);

    grid->SetCellPadding(pad, pad, pad, pad);
    grid->SetColumnWidth(0, 1, col0Base + pad * 2);
    grid->SetColumnWidth(1, 1, col1Final);
    grid->GetWindow()->SetSize(gridWidth, gridHeight);
    grid->GetWindow()->MoveTo(6, 6);
    grid->SelectCell(0, static_cast<int32_t>(candidates->selection));
    grid->EnsureCellVisible(0, static_cast<int32_t>(candidates->selection));

    SetSize(gridWidth + 14, gridHeight + 12);

    const int32_t parentHeight = mParent->GetHeight();
    const int32_t parentWidth = mParent->GetWidth();
    const int32_t *const areaPtr = GetAreaPtr();
    int32_t left = areaPtr[0];
    int32_t top = areaPtr[1];
    int32_t right = areaPtr[2];
    int32_t bottom = areaPtr[3];
    bool moved = false;

    if (left <= 0) {
        left = 1;
        moved = true;
    }
    if (top <= 0) {
        top = 1;
        moved = true;
    }
    if (right >= parentWidth) {
        const int32_t dx = parentWidth - right - 1;
        left += dx;
        right += dx;
        moved = true;
    }
    if (bottom >= parentHeight) {
        const int32_t dy = parentHeight - bottom - 1;
        top += dy;
        bottom += dy;
        moved = true;
    }
    if (moved) SetArea(left, top, right, bottom);
    Invalidate();
}
