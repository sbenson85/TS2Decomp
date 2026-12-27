#include <iterator>
#include <new>

#include "ui/cGZWinCombo.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinTextEdit.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinCombo_vftable=??_7cGZWinCombo@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinCombo_cIGZWinCombo_vftable=??_7cGZWinCombo@@6BcIGZWinCombo@@@")

extern "C" const uint8_t ts2_cGZWinCombo_vftable;
extern "C" const uint8_t ts2_cGZWinCombo_cIGZWinCombo_vftable;

namespace {

constexpr ptrdiff_t kComboFaceOffset = 0xf8;
static_assert(offsetof(cGZWinCombo, mComboFlags) - kComboFaceOffset == 4, "cIGZWinCombo face at +0xf8");

constexpr uint32_t kMsgNotify = 3;
constexpr uint32_t kMsgKeyDown = 5;
constexpr uint32_t kMsgKeyUp = 6;

constexpr uint32_t kKeyUp = 0x26u;
constexpr uint32_t kKeyDown = 0x28u;
constexpr uint32_t kModifierAlt = 0x4u;

constexpr int32_t kDefaultArrowWidth = 16;
constexpr int32_t kDefaultArrowHeight = 8;
constexpr int32_t kArrowFrameCount = 4;
constexpr int32_t kArrowPressedFrameIndex = 2;
constexpr int32_t kDropWidthPadding = 8;
constexpr int32_t kMainWinMaxWidthMargin = 16;
constexpr uint32_t kEditColorOutline = 8;
constexpr int32_t kAppendPosition = -2;
constexpr int32_t kMaxUnboundedSize = 0x7fffffff;
constexpr int32_t kFallbackMaxDropWidth = 1024;

constexpr uint32_t kDefaultOutlineColor = 0xff000000u;
constexpr uint32_t kFlagEnabled = 0x2u;
constexpr uint32_t kFlagListBatchUpdate = 0x10000u;

cIGZWinCtrlMgr *CtrlMgr()
{
    return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
}

} // namespace

const void *cGZWinCombo::OwnVTable()
{
    return &ts2_cGZWinCombo_vftable;
}

const void *cGZWinCombo::OwnComboVTable()
{
    return &ts2_cGZWinCombo_cIGZWinCombo_vftable;
}

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x92f716
cGZWinCombo *__cdecl cGZWinCombo::Create()
{
    return new cGZWinCombo(true);
}

// 0x9565cb
cGZWinCombo *__fastcall cGZWinComboAdapters::Construct(void *memory, void *, uint32_t editable)
{
    return new (memory) cGZWinCombo((editable & 0xffu) != 0);
}

// 0x9565cb
cGZWinCombo::cGZWinCombo(bool editable)
    : mComboFlags(0),
      mItems(),
      mSelection(-1),
      mDropDownOpen(false),
      mElementCount(0),
      mFontId(0),
      mFont(),
      mColors{kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor, kDefaultOutlineColor, kUnsetColor},
      mEditable(editable),
      mArrowImage(nullptr),
      mArrowSrcX(0),
      mArrowSrcY(0),
      mArrowWidth(kDefaultArrowWidth),
      mArrowHeight(kDefaultArrowHeight),
      mArrowDrawX(0),
      mArrowDrawY(0),
      mArrowFrameX(0),
      mButtonGutter(1),
      mGutterX(3),
      mGutterY(0),
      mDropWidthDirty(false),
      mMaxItemWidth(0)
{
    cGZWinCombo::SetNativeBackgroundColor(CtrlMgr()->GetColor(kDefaultBackColorId));
}

// 0x9566b0 (deleting destructor 0x9566ea)
cGZWinCombo::~cGZWinCombo() noexcept
{
    cGZWinCombo::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown & cGZWin overrides (+0)

// 0x956da8 (thunk 0x956de2)
bool cGZWinCombo::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinCombo::kIID) {
        return cGZWin::QueryInterface(riid, ppv);
    }
    if (ppv != nullptr) {
        *ppv = static_cast<cIGZWinCombo *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0x956738
bool cGZWinCombo::DoMessage(cGZMessage *message)
{
    const uint32_t msgType = message->mId;
    if (msgType == cGZWinTextEdit::kNotifyKey) {
        NotifySelectionChanged();
        return true;
    }
    if (msgType == cGZWinTextEdit::kNotifyMouseDown || msgType == cGZWinTextEdit::kNotifyMouseDownR) {
        if (!mEditable) {
            OpenDropList();
        }
        return true;
    }
    return cGZWin::DoMessage(message);
}

// 0x956b72
bool cGZWinCombo::Activate()
{
    if (IsActivated()) {
        return true;
    }

    if (cIGZWinCtrlMgr *const ctrlMgr = CtrlMgr()) {
        if (mArrowImage == nullptr) {
            SetArrowImage(static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kArrowImageId)), nullptr);
        }
        if (mColors[5] == kUnsetColor) {
            SetArrowColor(ctrlMgr->GetColor(kDefaultArrowColorId));
        }
        if (mFont.Get() == nullptr) {
            const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
            mFont.Assign(static_cast<cIGZFont *>(ctrlMgr->GetFont(fontId)));
        }
        if (mColors[1] == kUnsetColor) {
            SetColor(1, ctrlMgr->GetColor(kColorIdDisabledText));
        }
        if (mColors[2] == kUnsetColor) {
            SetColor(2, ctrlMgr->GetColor(kColorIdSelectedText));
        }
        if (mColors[3] == kUnsetColor) {
            SetHighlightColor(ctrlMgr->GetColor(kColorIdHighlight));
        }
    }

    if (mFont.Get() == nullptr) {
        return false;
    }

    CreateTextEdit();
    SetFlag(kFlagEnabled, IsFlagSet(kFlagEnabled) ? 1u : 0u);
    SetInitialSelection(mSelection, false);
    LayoutChildren(GetWidth(), GetHeight());
    return cGZWin::Activate();
}

// 0x95747c
bool cGZWinCombo::Teardown()
{
    Hide();
    if (mArrowImage != nullptr) {
        mArrowImage->Release();
        mArrowImage = nullptr;
    }
    mFont.Assign(nullptr);
    return cGZWin::Teardown();
}

// 0x956efb
void cGZWinCombo::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t width = right - left;
    int32_t height = bottom - top;

    cGZRect limits{};
    GetSizeLimits(&limits);
    if (width < limits.left) {
        width = limits.left;
    }
    if (height < limits.top) {
        height = limits.top;
    }

    if (width != GetWidth() || height != GetHeight()) {
        LayoutChildren(width, height);
        right = left + width;
        bottom = top + height;
    }
    cGZWin::SetArea(left, top, right, bottom);
}

// 0x9571c4
uint32_t cGZWinCombo::SetFlag(uint32_t mask, uint32_t value)
{
    if ((mask & kFlagEnabled) != 0 && mDropDownOpen) {
        return 0;
    }
    const uint32_t result = cGZWin::SetFlag(mask, value);
    if (mask == kFlagEnabled) {
        // Precondition: callers activate before toggling kFlagEnabled (matches 0x9571c4, which dereferences
        // GetTextEditChild() unchecked).
        cIGZWin *const editWin = static_cast<cIGZWin *>(GetTextEditChild()->GetWindow());
        if ((value & 0xffu) != 0) {
            editWin->SetFlag(kFlagEnabled, 1);
            mArrowFrameX = mArrowSrcX + mArrowWidth;
        } else {
            editWin->SetFlag(kFlagEnabled, 0);
            mArrowFrameX = mArrowSrcX;
        }
        Invalidate();
    }
    return result;
}

// 0x9567fd
bool cGZWinCombo::Draw()
{
    const int32_t left = mArrowDrawX + mLocalArea[0];
    const int32_t top = mArrowDrawY + mLocalArea[1];
    const int32_t right = left + mArrowWidth;
    const int32_t bottom = top + mArrowHeight;

    if (mArrowImage != nullptr) {
        cGZRect srcRect{mArrowFrameX, mArrowSrcY, mArrowFrameX + mArrowWidth, mArrowSrcY + mArrowHeight};
        cGZRect dstRect{left, top, right, bottom};
        mDrawContext->DrawTextureStretched(mArrowImage, &srcRect, &dstRect);
    } else {
        const int32_t bevelRect[4] = {left, top, right, bottom};
        GZWinDrawBevel(mDrawContext, bevelRect, mColors[5], !mDropDownOpen ? 1u : 0u);
    }
    return true;
}

// 0x957195
void cGZWinCombo::SetNativeBackgroundColor(uint32_t color)
{
    cGZWin::SetNativeBackgroundColor(color);
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        static_cast<cIGZWin *>(edit->GetWindow())->SetNativeBackgroundColor(color);
    }
}

// 0x95677c
bool cGZWinCombo::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (key == kKeyUp) {
        SetInitialSelection(mSelection - 1, true);
        return true;
    }
    if (key == kKeyDown) {
        if ((modifiers & kModifierAlt) != 0) {
            OpenDropList();
        } else {
            SetInitialSelection(mSelection + 1, true);
        }
        return true;
    }
    return SendWindowMessage(FocusFallback(), kMsgKeyDown, key, modifiers, 0);
}

// 0x93755f (folded shared_vf_93755f)
bool cGZWinCombo::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), kMsgKeyUp, key, modifiers, 0);
}

// 0x9567f0
bool cGZWinCombo::OnMouseDown(int32_t, int32_t, uint32_t)
{
    OpenDropList();
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinCombo own virtual slots (+0, slots 173..178)

// 0x957a3a
cIGZWinTextEdit *cGZWinCombo::GetTextEditChild()
{
    void *raw = nullptr;
    if (GetChildInterface(kTextEditId, cIGZWinTextEdit::kIID, &raw)) {
        auto *const edit = static_cast<cIGZWinTextEdit *>(raw);
        edit->Release();
        return edit;
    }
    return nullptr;
}

// 0x9574b2
bool cGZWinCombo::CreateTextEdit()
{
    if (GetTextEditChild() != nullptr) {
        return true;
    }

    cIGZWinCtrlMgr *const ctrlMgr = CtrlMgr();
    void *raw = nullptr;
    // Original 0x9574b2 tests only the low byte (al) of GetClassObject's return value.
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(cIGZWinTextEdit::kClassID, cIGZWinTextEdit::kIID, &raw)) == 0) {
        cGZWinTextEdit *const created = new cGZWinTextEdit(cGZWinTextEdit::kDefaultFlags);
        created->AddRef();
        raw = static_cast<cIGZWinTextEdit *>(created);
    }

    auto *const edit = static_cast<cIGZWinTextEdit *>(raw);

    auto *const editWin = static_cast<cIGZWin *>(edit->GetWindow());
    editWin->SetID(kTextEditId);
    editWin->MoveTo(0, 0);
    editWin->SetNativeBackgroundColor(GetNativeBackgroundColor());
    edit->SetFlagBits(cGZWinTextEdit::kStyleSingleLine);
    edit->SetFlagBits(cGZWinTextEdit::kStyleEditable);
    edit->SetFlagBits(cGZWinTextEdit::kStyleNotifyReturn);
    edit->SetFontObject(mFont.Get());
    edit->SetGutterX(mGutterX);
    edit->SetGutterY(mGutterY);
    edit->SetFlagBits(cGZWinTextEdit::kStyleOutline);
    edit->SetColor(kEditColorOutline, ctrlMgr->GetColor(kColorIdOutline));

    const bool inserted = InsertChild(As<ifaces::cIGZWin>(editWin));
    edit->Release();
    SetEditable(mEditable);
    return inserted;
}

// 0x957a06
cGZWinCombo::ComboItem *cGZWinCombo::GetElementPtr(int32_t index)
{
    if (index <= mElementCount - 1) {
        auto it = mItems.begin();
        for (int32_t i = 0; i < mElementCount; ++i, ++it) {
            if (i == index) {
                return &(*it);
            }
        }
    }
    return nullptr;
}

// 0x957a6d
bool cGZWinCombo::LayoutChildren(int32_t width, int32_t height)
{
    if (mArrowImage == nullptr) {
        mArrowHeight = height;
    }
    mArrowDrawX = width - mArrowWidth;
    mArrowDrawY = (height - mArrowHeight) / 2;
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        static_cast<cIGZWin *>(edit->GetWindow())->SetSize(mArrowDrawX - mButtonGutter, height);
    }
    Invalidate();
    return true;
}

// 0x957628
bool cGZWinCombo::OpenDropList()
{
    if (mDropDownOpen) {
        return false;
    }

    cGZWinListBox *const dropList = new cGZWinListBox(true);
    if (dropList == nullptr) {
        return false;
    }

    dropList->AddRef();
    mDropDownOpen = true;
    mArrowFrameX = mArrowSrcX + mArrowWidth * kArrowPressedFrameIndex;
    Invalidate();

    int32_t dropWidth = mScreenArea[2] - mScreenArea[0];
    if ((mComboFlags & kFlagAutoSizeDropWidth) != 0) {
        if (mDropWidthDirty) {
            mMaxItemWidth = 0;
            for (const ComboItem &item : mItems) {
                const int32_t itemWidth =
                    static_cast<int32_t>(mFont->GetWidth(item.text.Data(), item.text.Strlen()));
                if (itemWidth > mMaxItemWidth) {
                    mMaxItemWidth = itemWidth;
                }
            }
            mDropWidthDirty = false;
        }
        if (dropWidth < mMaxItemWidth + kDropWidthPadding) {
            dropWidth = mMaxItemWidth + kDropWidthPadding;
        }
        int32_t maxWidth = kFallbackMaxDropWidth;
        if (GetMainWindow() != nullptr) {
            maxWidth = GetMainWindow()->GetWidth() - kMainWinMaxWidthMargin;
        }
        if (dropWidth > maxWidth) {
            dropWidth = maxWidth;
        }
    }

    cIGZWinListBox *const listFace = static_cast<cIGZWinListBox *>(dropList);
    auto *const listWin = static_cast<cIGZWin *>(listFace->GetWindow());
    listWin->SetID(kDropListId);
    listWin->SetArea(mScreenArea[0], mScreenArea[3], mScreenArea[0] + dropWidth,
                     mScreenArea[3] + GetHeight());
    listWin->SetNativeBackgroundColor(GetNativeBackgroundColor());

    listFace->SetFontObject(mFont.Get());
    if (mColors[0] != kUnsetColor) {
        listFace->SetColorRGB(0, mColors[0]);
    }
    if (mColors[1] != kUnsetColor) {
        listFace->SetColorRGB(1, mColors[1]);
    }
    if (mColors[2] != kUnsetColor) {
        listFace->SetColorRGB(2, mColors[2]);
    }
    listFace->SetOutline(true);
    if (mColors[4] != kUnsetColor) {
        listFace->SetColorRGB(4, mColors[4]);
        listFace->SetColorRGB(5, mColors[4]);
    }
    if (mColors[3] != kUnsetColor) {
        listFace->SetColorRGB(3, mColors[3]);
    }
    listFace->SetScrollbarGutters(0, 0);
    listFace->SetGutters(static_cast<uint8_t>(mGutterX), static_cast<uint8_t>(mGutterY));

    listWin->SetFlag(kFlagListBatchUpdate, 0);
    for (const ComboItem &item : mItems) {
        listFace->AddElement(item.text.AsInterface(), kAppendPosition, 0);
    }
    listWin->SetFlag(kFlagListBatchUpdate, 1);

    listFace->SetInitialSelection(mSelection, false);
    const int32_t picked = static_cast<int32_t>(GetWinMgr()->DoModal(listWin));
    SetInitialSelection(picked, true);

    dropList->Teardown();
    dropList->Release();

    mArrowFrameX = mArrowSrcX + mArrowWidth;
    mDropDownOpen = false;
    Invalidate();
    return true;
}

// 0x957ae8
bool cGZWinCombo::NotifySelectionChanged()
{
    SendWindowMessage(FocusFallback(), kMsgNotify, kNotifySelectionChanged, GetID(), 0);
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinCombo (+0xf8, 51 slots)

// 0x956b29
cIGZWinTextEdit *cGZWinCombo::GetOrCreateTextEdit()
{
    if (cIGZWinTextEdit *const existing = GetTextEditChild()) {
        return existing;
    }
    if (CreateTextEdit()) {
        return GetTextEditChild();
    }
    return nullptr;
}

// 0x95724c
void cGZWinCombo::SetComboFlagBits(uint32_t mask)
{
    if ((mComboFlags & mask) == 0) {
        SetComboFlags(mComboFlags | mask);
    }
}

// 0x957264
void cGZWinCombo::SetComboFlags(uint32_t flags)
{
    const uint32_t prev = mComboFlags;
    if (flags != prev) {
        mComboFlags = flags;
        if (((prev ^ flags) & kFlagAutoSizeDropWidth) != 0) {
            mDropWidthDirty = true;
        }
    }
}

// 0x956721
void cGZWinCombo::ClearComboFlagBits(uint32_t mask)
{
    if ((mComboFlags & mask) != 0) {
        SetComboFlags(mComboFlags & ~mask);
    }
}

// 0x95727f
// Precondition: callers pass a cIGZFont* (or null); original stores the pointer untyped without QueryInterface.
void cGZWinCombo::SetFontObject(cIGZUnknown *font)
{
    mFont.Assign(static_cast<cIGZFont *>(font));
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        edit->SetFontObject(mFont.Get());
    }
}

// 0x956994
bool cGZWinCombo::GetFont(uint32_t *font)
{
    if (mFontId != 0) {
        *font = mFontId;
        return true;
    }
    return false;
}

// 0x9572d9
bool cGZWinCombo::SetFont(uint32_t font)
{
    mFontId = font;
    if (IsActivated() || mFont.Get() != nullptr) {
        const uint32_t id = mFontId != 0 ? mFontId : kDefaultFontId;
        SetFontObject(CtrlMgr()->GetFont(id));
    }
    return true;
}

// 0x956fc7
bool cGZWinCombo::SetColorRGB(uint32_t index, uint32_t rgb)
{
    if (index >= kColorCount) {
        return false;
    }
    const uint32_t prev = mColors[index];
    mColors[index] = rgb;
    if (prev == rgb) {
        return true;
    }

    cIGZWinTextEdit *const edit = GetTextEditChild();
    if (edit == nullptr) {
        return true;
    }

    switch (index) {
    case 0:
        edit->SetColorRGB(0, rgb);
        Invalidate();
        break;
    case 1:
        edit->SetColorRGB(2, rgb);
        Invalidate();
        break;
    case 2:
        edit->SetColorRGB(4, rgb);
        Invalidate();
        break;
    case 3:
        edit->SetColorRGB(5, rgb);
        Invalidate();
        break;
    case 5:
        Invalidate();
        break;
    default:
        break;
    }
    return true;
}

// 0x9568b5
// Precondition: index < kColorCount (matches 0x9568b5, which indexes mColors unchecked).
bool cGZWinCombo::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    const uint32_t color = mColors[index];
    if (color != kUnsetColor) {
        *rgb = color;
        return true;
    }
    return false;
}

// 0x95670c
bool cGZWinCombo::ResetColorRGB(uint32_t index)
{
    return SetColorRGB(index, kUnsetColor);
}

// 0x957159
bool cGZWinCombo::SetEditable(bool editable)
{
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        if (editable) {
            edit->SetFlagBits(cGZWinTextEdit::kStyleEditable);
        } else {
            edit->ClearFlagBits(cGZWinTextEdit::kStyleEditable);
        }
    }
    mEditable = editable;
    return true;
}

// 0x956e3a
bool cGZWinCombo::RemoveElementAt(int32_t index)
{
    if (index <= mElementCount - 1) {
        if (index == 0) {
            mItems.pop_front();
            --mElementCount;
            mDropWidthDirty = true;
            return true;
        }
        int32_t i = 0;
        for (auto it = mItems.begin(); it != mItems.end(); ++it, ++i) {
            if (i == index) {
                mItems.erase(it);
                --mElementCount;
                mDropWidthDirty = true;
                return true;
            }
        }
    }
    return false;
}

// 0x956e0b
bool cGZWinCombo::RemoveElement(const cIGZString *text)
{
    int32_t index = 0;
    if (!FindElement(&index, text)) {
        return false;
    }
    mDropWidthDirty = true;
    return RemoveElementAt(index);
}

// 0x956e94
bool cGZWinCombo::RemoveElements(int32_t startIndex, uint32_t count)
{
    if (startIndex > mElementCount - 1 || startIndex < 0) {
        return false;
    }
    const uint32_t available = static_cast<uint32_t>(mElementCount - startIndex);
    const uint32_t toRemove = count > available ? available : count;
    auto first = mItems.begin();
    std::advance(first, startIndex);
    auto last = first;
    for (uint32_t i = 0; i < toRemove; ++i) {
        ++last;
    }
    mItems.erase(first, last);
    mElementCount -= static_cast<int32_t>(toRemove);
    mDropWidthDirty = true;
    return true;
}

// 0x956ded
void cGZWinCombo::ClearElements()
{
    mItems.clear();
    mElementCount = 0;
    mSelection = -1;
    mDropWidthDirty = true;
}

// 0x956cfd
bool cGZWinCombo::AddElement(const cIGZString *text, int32_t position, uint32_t data)
{
    if (position == 0) {
        mItems.emplace_front(*text, data);
    } else if (position < mElementCount && position != kAppendPosition) {
        auto it = mItems.begin();
        int32_t i = 0;
        for (; it != mItems.end(); ++it, ++i) {
            if (i == position) {
                break;
            }
        }
        if (it == mItems.end()) {
            return false;
        }
        mItems.emplace(it, *text, data);
    } else {
        mItems.emplace_back(*text, data);
    }
    ++mElementCount;
    mDropWidthDirty = true;
    return true;
}

// 0x957352
bool cGZWinCombo::SetInitialSelection(int32_t index, bool notify)
{
    if (index < 0 || index >= mElementCount) {
        return false;
    }
    mSelection = index;
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        auto it = mItems.begin();
        for (int32_t i = 0; i < index; ++i) {
            ++it;
        }
        cRZString trimmed(it->text, 0, UINT32_MAX);
        rzini::TrimBoth(trimmed);
        edit->SetTextRaw(trimmed.Data(), trimmed.Strlen(), false);
    }
    Invalidate();
    if (notify) {
        NotifySelectionChanged();
    }
    return true;
}

// 0x956ab0
bool cGZWinCombo::GetSelection(int32_t *outIndex, cIGZString *outText)
{
    *outIndex = mSelection;
    GetElement(mSelection, outText);
    return true;
}

// 0x956af3
bool cGZWinCombo::GetElementWithData(int32_t index, cIGZString *outText, uint32_t *outData)
{
    ComboItem *const item = GetElementPtr(index);
    if (item == nullptr) {
        return false;
    }
    outText->Copy(*item->text.AsInterface());
    *outData = item->data;
    return true;
}

// 0x956aca
bool cGZWinCombo::GetElement(int32_t index, cIGZString *text)
{
    ComboItem *const item = GetElementPtr(index);
    if (item == nullptr) {
        return false;
    }
    text->Copy(*item->text.AsInterface());
    return true;
}

// 0x956a0c
bool cGZWinCombo::FindElement(int32_t *outIndex, const cIGZString *text)
{
    int32_t i = 0;
    for (const ComboItem &item : mItems) {
        if (text->IsEqual(*item.text.AsInterface(), true)) {
            *outIndex = i;
            return true;
        }
        ++i;
    }
    return false;
}

// 0x9569e0
bool cGZWinCombo::FindElementByData(int32_t *outIndex, uint32_t data)
{
    int32_t i = 0;
    for (const ComboItem &item : mItems) {
        if (item.data == data) {
            *outIndex = i;
            return true;
        }
        ++i;
    }
    return false;
}

// 0x95692a (folded shared_vf_95692a)
bool cGZWinCombo::GetElementCount(int32_t *outCount)
{
    *outCount = mElementCount;
    return true;
}

// 0x957058
bool cGZWinCombo::SetArrowImage(cIGZLegacyImage *image, const int32_t *rect)
{
    // Guard self-assignment to avoid refcount-1 UAF (0x957058 releases old before AddRefing new) while
    // preserving the original's Release-then-AddRef call order when replacing with a distinct image.
    if (image != mArrowImage) {
        if (mArrowImage != nullptr) {
            mArrowImage->Release();
        }
        mArrowImage = image;
        if (image != nullptr) {
            image->AddRef();
        }
    }

    if (mArrowImage != nullptr) {
        if (rect != nullptr) {
            mArrowSrcX = rect[0];
            mArrowSrcY = rect[1];
            mArrowWidth = (rect[2] - rect[0]) / kArrowFrameCount;
            mArrowHeight = rect[3] - rect[1];
        } else {
            mArrowSrcX = 0;
            mArrowSrcY = 0;
            mArrowWidth = mArrowImage->GetWidth() / kArrowFrameCount;
            mArrowHeight = mArrowImage->GetHeight();
        }
    } else {
        mArrowSrcX = 0;
        mArrowSrcY = 0;
        mArrowWidth = kDefaultArrowWidth;
        mArrowHeight = GetHeight();
    }

    const int32_t curW = GetWidth();
    const int32_t curH = GetHeight();
    SetSize(curW >= mArrowWidth ? curW : mArrowWidth, curH >= mArrowHeight ? curH : mArrowHeight);
    return true;
}

// 0x9568d4
bool cGZWinCombo::GetArrowImage(cIGZLegacyImage **image, int32_t *rect)
{
    *image = mArrowImage;
    rect[0] = mArrowSrcX;
    rect[1] = mArrowSrcY;
    rect[2] = mArrowSrcX + mArrowWidth * kArrowFrameCount;
    rect[3] = mArrowSrcY + mArrowHeight;
    return mArrowImage != nullptr;
}

// 0x957137
bool cGZWinCombo::SetArrowColor(uint32_t color)
{
    return SetColor(5, color);
}

// 0x956919
bool cGZWinCombo::GetArrowColor(uint32_t *color)
{
    return GetColor(5, color);
}

// 0x956f93
bool cGZWinCombo::SetButtonGutter(uint32_t gutter)
{
    mButtonGutter = static_cast<int8_t>(gutter);
    LayoutChildren(GetWidth(), GetHeight());
    return true;
}

// 0x9568a7
bool cGZWinCombo::GetButtonGutter(int8_t *gutter)
{
    *gutter = mButtonGutter;
    return true;
}

// 0x95740f
bool cGZWinCombo::SetGutters(int32_t x, int32_t y)
{
    mGutterX = static_cast<int8_t>(x);
    mGutterY = static_cast<int8_t>(y);
    if (cIGZWinTextEdit *const edit = GetTextEditChild()) {
        edit->SetGutterX(mGutterX);
        edit->SetGutterY(mGutterY);
        SetSize(GetWidth(), GetHeight());
    }
    return true;
}

// 0x956b5b
bool cGZWinCombo::GetGutters(int8_t *x, int8_t *y)
{
    *x = mGutterX;
    *y = mGutterY;
    return true;
}

// 0x956a4e
bool cGZWinCombo::GetSizeLimits(cGZRect *outLimits)
{
    if (mArrowImage != nullptr) {
        outLimits->left = mArrowWidth;
        outLimits->top = mArrowHeight;
    } else {
        outLimits->left = kDefaultArrowWidth;
        outLimits->top = kDefaultArrowHeight;
    }

    if (GetTextEditChild() != nullptr) {
        outLimits->left += static_cast<int32_t>(mButtonGutter) + 1;
        if (outLimits->top < 1) {
            outLimits->top = 1;
        }
    }
    outLimits->right = kMaxUnboundedSize;
    outLimits->bottom = kMaxUnboundedSize;
    return true;
}

// 0x9572b0
bool cGZWinCombo::SetColor(uint32_t index, uint32_t color)
{
    return SetColorRGB(index, ColorToRGB(color));
}

// 0x956966
// Precondition: index < kColorCount (matches 0x956966, which indexes mColors unchecked).
bool cGZWinCombo::GetColor(uint32_t index, uint32_t *color)
{
    const uint32_t rgb = mColors[index];
    if (rgb != kUnsetColor) {
        *color = ColorFromRGB(rgb);
        return true;
    }
    return false;
}

// 0x956949
// Precondition: index < kColorCount (matches 0x956949, which indexes mColors unchecked).
uint32_t cGZWinCombo::GetColorNative(uint32_t index)
{
    return ColorFromRGB(mColors[index]);
}

// 0x95670c (=slot 16)
bool cGZWinCombo::ResetColor(uint32_t index)
{
    return ResetColorRGB(index);
}

// 0x957324
bool cGZWinCombo::SetHighlightColor(uint32_t color)
{
    return SetColor(3, color);
}

// 0x9569aa
bool cGZWinCombo::GetHighlightColor(uint32_t *color)
{
    return GetColor(3, color);
}

// 0x957335
// Precondition: alpha is in [0.0f, 1.0f] (matches 0x957335, which converts alpha * 255.0 directly via ftol).
bool cGZWinCombo::SetAlpha(float alpha)
{
    const uint8_t alphaByte = static_cast<uint8_t>(static_cast<int32_t>(static_cast<double>(alpha) * 255.0));
    mColors[3] = (mColors[3] & 0x00ffffffu) | (static_cast<uint32_t>(alphaByte) << 24);
    return true;
}

// 0x9569bb
bool cGZWinCombo::GetAlpha(float *alpha)
{
    *alpha = static_cast<float>(static_cast<double>((mColors[3] >> 24) & 0xffu) * (1.0 / 255.0));
    return true;
}

// 0x957148
bool cGZWinCombo::SetOutlineColor(uint32_t color)
{
    return SetColor(4, color);
}

// 0x956938
bool cGZWinCombo::GetOutlineColor(uint32_t *color)
{
    return GetColor(4, color);
}
