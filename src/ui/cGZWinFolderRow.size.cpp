#include "ui/cGZWinFolderRow.h"

#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h"

#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cGZWinFolderRow_face_vftable=??_7cGZWinFolderRow@@6BcIGZWinFolderRow@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinFolderRow_vftable=??_7cGZWinFolderRow@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinFolderRow_Constructor=??0cGZWinFolderRow@@QAE@XZ")

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

// 0x96b487
cGZWinFolderRow::cGZWinFolderRow()
    : mImage(nullptr),
      mTabImageHalfWidth(0),
      mTabImageHeight(0),
      mTabs(),
      mUnidentified110(5),
      mFont(nullptr),
      mSelectedIndex(-1),
      mTabCount(0)
{
}

// 0x96b5b3 (deleting: face +4 slot 170, 0x96b60b, thunk 0x96b5fb)
// ORIGINAL-BUG: 0x96b5b3 never releases mImage (+0xfc) (only Teardown releases mImage);
// preserved for differential match.
cGZWinFolderRow::~cGZWinFolderRow() noexcept = default;

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown

// 0x96c003 (thunk 0x96c025)
bool cGZWinFolderRow::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinFolderRow::kIID) {
        *ppv = static_cast<cIGZWinFolderRow *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinFolderRow (face at +0)

// 0x96b82b
bool cGZWinFolderRow::CanFitElement(const cIGZString *text)
{
    const int32_t rowWidth = GetWidth();
    const int32_t textWidth = static_cast<int32_t>(mFont->GetWidth(text->ToChar(), text->Strlen()));
    // An empty row always accepts a single tab whose text is at least as wide as the row.
    if (textWidth >= rowWidth && mTabCount == 0) {
        return true;
    }
    const uint32_t sidePad = TabEdgePad(mTabImageHalfWidth);
    const int32_t usedWidth = CalcUsedWidth();
    const int32_t totalWidth =
        wrapint::Add(wrapint::Add(usedWidth, textWidth), static_cast<int32_t>(sidePad * 2u + kTabTextPadding));
    return totalWidth <= rowWidth;
}

// 0x96b732
bool cGZWinFolderRow::AddElement(const cIGZString *text, int32_t data)
{
    if (mFont == nullptr) {
        return false;
    }
    TabEntry entry;
    const int32_t usedWidth = CalcUsedWidth();
    const uint32_t textWidth = mFont->GetWidth(text->ToChar(), text->Strlen());
    const uint32_t sidePad = TabEdgePad(mTabImageHalfWidth);
    entry.mTabRect.left = usedWidth;
    entry.mTabRect.top = 0;
    entry.mTabRect.right = wrapint::Add(usedWidth, static_cast<int32_t>(textWidth + sidePad * 2u + kTabTextPadding));
    entry.mTabRect.bottom = mTabImageHeight;
    if (entry.mTabRect.right > GetWidth()) {
        return false;
    }
    entry.mText = *text;
    entry.mData = data;
    mTabs.push_back(entry);
    ++mTabCount;
    return true;
}

// 0x96c6eb
// Widens tabs round-robin by 1 px per step (shifting subsequent tabs right) until usedWidth reaches GetWidth().
bool cGZWinFolderRow::ExpandTabsToWidth()
{
    uint32_t usedWidth = static_cast<uint32_t>(CalcUsedWidth());
    auto it = mTabs.begin();
    while (usedWidth < static_cast<uint32_t>(GetWidth()) && it != mTabs.end()) {
        it->mTabRect.right = wrapint::Add(it->mTabRect.right, 1);
        ++it;
        for (auto next = it; next != mTabs.end(); ++next) {
            next->mTabRect.left = wrapint::Add(next->mTabRect.left, 1);
            next->mTabRect.right = wrapint::Add(next->mTabRect.right, 1);
        }
        ++usedWidth;
        if (it == mTabs.end()) {
            it = mTabs.begin();
        }
    }
    return true;
}

// 0x96c448
void cGZWinFolderRow::SetFont(cIGZFont *font)
{
    if (mFont != font) {
        mFont = font;
    }
}

// 0x96b8a5
void cGZWinFolderRow::ClearSelection()
{
    mSelectedIndex = -1;
}

// 0x96beab
bool cGZWinFolderRow::GetSelectedText(cIGZString *text)
{
    if (mSelectedIndex < 0) {
        return false;
    }
    auto it = mTabs.begin();
    std::advance(it, mSelectedIndex);
    text->Copy(it->mText);
    return true;
}

// 0x96be7e
bool cGZWinFolderRow::GetSelectedData(int32_t *data)
{
    if (mSelectedIndex < 0) {
        return false;
    }
    auto it = mTabs.begin();
    std::advance(it, mSelectedIndex);
    *data = it->mData;
    return true;
}

// 0x96c417
bool cGZWinFolderRow::SelectByData(int32_t data)
{
    int32_t index = 0;
    for (const TabEntry &tab : mTabs) {
        if (tab.mData == data) {
            mSelectedIndex = index;
            return true;
        }
        ++index;
    }
    return false;
}

// 0x96c3d5
bool cGZWinFolderRow::SelectByText(const cIGZString *text)
{
    int32_t index = 0;
    for (const TabEntry &tab : mTabs) {
        if (tab.mText.IsEqual(text, true)) {
            mSelectedIndex = index;
            return true;
        }
        ++index;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// Non-virtual helpers

// 0x96c4db
void cGZWinFolderRow::SetImage(cIGZLegacyImage *image)
{
    if (image == mImage) {
        return;
    }
    if (image != nullptr) {
        image->AddRef();
    }
    if (mImage != nullptr) {
        mImage->Release();
    }
    mImage = image;
    if (image != nullptr) {
        mTabImageHalfWidth = static_cast<uint32_t>(image->GetWidth()) >> 1;
        mTabImageHeight = image->GetHeight();
    } else {
        mTabImageHalfWidth = 0;
        mTabImageHeight = 0;
    }
}

// 0x96b8ad
int32_t cGZWinFolderRow::CalcUsedWidth() const
{
    int32_t total = 0;
    for (const TabEntry &tab : mTabs) {
        total = wrapint::Add(total, wrapint::Sub(tab.mTabRect.right, tab.mTabRect.left));
    }
    return total;
}

// 0x96b945
void cGZWinFolderRow::DrawTab(const TabEntry *tab, bool selected, bool isFirst, bool isLast)
{
    const int32_t capWidth = static_cast<int32_t>(TabEdgePad(mTabImageHalfWidth));
    // A selected tab expands 2 px outward over adjacent unselected tabs (not past row ends).
    int32_t leftExpand = 0;
    int32_t rightExpand = 0;
    if (selected) {
        if (!isFirst) {
            leftExpand = -2;
        }
        if (!isLast) {
            rightExpand = 2;
        }
    }

    cGZRect srcRect{0, 0, capWidth, mTabImageHeight};
    if (selected) {
        srcRect.left = static_cast<int32_t>(mTabImageHalfWidth);
        srcRect.right = wrapint::Add(static_cast<int32_t>(mTabImageHalfWidth), capWidth);
    }

    // Left cap (stretched).
    cGZRect dstRect{
        wrapint::Add(wrapint::Add(tab->mTabRect.left, leftExpand), mLocalArea[0]),
        mLocalArea[1],
        wrapint::Add(wrapint::Add(wrapint::Add(tab->mTabRect.left, capWidth), leftExpand), mLocalArea[0]),
        wrapint::Add(mLocalArea[1], mTabImageHeight),
    };
    mDrawContext->DrawTextureStretched(mImage, &srcRect, &dstRect);

    // Center fill (clipped).
    srcRect.left = wrapint::Add(srcRect.left, capWidth);
    srcRect.right = wrapint::Add(srcRect.right, capWidth);
    dstRect.left = wrapint::Add(wrapint::Add(wrapint::Add(tab->mTabRect.left, mLocalArea[0]), capWidth), leftExpand);
    dstRect.top = mLocalArea[1];
    dstRect.right =
        wrapint::Add(wrapint::Add(wrapint::Sub(mLocalArea[0], capWidth), rightExpand), tab->mTabRect.right);
    dstRect.bottom = wrapint::Add(mLocalArea[1], mTabImageHeight);
    mDrawContext->DrawTextureClipped(mImage, &srcRect, &dstRect, 0, 0);

    // Right cap (stretched).
    const int32_t rightShift = wrapint::Sub(static_cast<int32_t>(mTabImageHalfWidth), wrapint::Mul(capWidth, 2));
    srcRect.left = wrapint::Add(srcRect.left, rightShift);
    srcRect.right = wrapint::Add(srcRect.right, rightShift);
    dstRect.left =
        wrapint::Add(wrapint::Add(wrapint::Sub(tab->mTabRect.right, capWidth), mLocalArea[0]), rightExpand);
    dstRect.top = mLocalArea[1];
    dstRect.right = wrapint::Add(wrapint::Add(tab->mTabRect.right, mLocalArea[0]), rightExpand);
    dstRect.bottom = wrapint::Add(mLocalArea[1], mTabImageHeight);
    mDrawContext->DrawTextureStretched(mImage, &srcRect, &dstRect);

    if (mFont != nullptr) {
        cGZRect textRect = tab->mTabRect;
        const uint32_t lineHeight = mFont->GetLineHeight(0, 0);
        const int32_t padY =
            wrapint::Sub(wrapint::Sub(textRect.bottom, textRect.top), static_cast<int32_t>(lineHeight)) / 2;
        textRect.left = wrapint::Add(textRect.left, mLocalArea[0]);
        textRect.top = wrapint::Add(wrapint::Add(textRect.top, padY), mLocalArea[1]);
        textRect.right = wrapint::Add(textRect.right, mLocalArea[0]);
        textRect.bottom = wrapint::Add(textRect.bottom, mLocalArea[1]);
        mFont->DrawBox(mTargetBuffer, &textRect, tab->mText.mString.c_str(),
                       static_cast<uint32_t>(tab->mText.mString.size()), kAlignCenter, kTextColorDefault,
                       kTextColorDefault, nullptr, nullptr);
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWin overrides (face at +4)

// 0x96bedc
bool cGZWinFolderRow::Activate()
{
    cGZWin::Activate();
    if (mFont == nullptr) {
        if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            mFont = static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId));
        }
    }
    if (mImage == nullptr) {
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        // ORIGINAL-BUG: 0x96bedc does not null-check ctrlMgr before calling GetImage (unlike the font lookup above).
        mImage = static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kDefaultTabImageId));
        if (mImage != nullptr) {
            mImage->AddRef();
            mTabImageHalfWidth = static_cast<uint32_t>(mImage->GetWidth()) >> 1;
            mTabImageHeight = mImage->GetHeight();
        }
    }
    return true;
}

// 0x96c695
bool cGZWinFolderRow::Teardown()
{
    if (mImage != nullptr) {
        mImage->Release();
        mImage = nullptr;
    }
    mFont = nullptr;
    return cGZWin::Teardown();
}

// 0x96bc8c
bool cGZWinFolderRow::Draw()
{
    const int32_t lastIndex = wrapint::Sub(static_cast<int32_t>(mTabCount), 1);
    const TabEntry *selectedTab = nullptr;
    int32_t index = 0;
    for (const TabEntry &tab : mTabs) {
        if (index == mSelectedIndex) {
            selectedTab = &tab;
        } else {
            DrawTab(&tab, false, index == 0, index == lastIndex);
        }
        ++index;
    }
    if (selectedTab != nullptr) {
        DrawTab(selectedTab, true, mSelectedIndex == 0, mSelectedIndex == lastIndex);
    }
    return true;
}

// 0x96bb5a
bool cGZWinFolderRow::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    int32_t index = 0;
    for (const TabEntry &tab : mTabs) {
        if (x >= tab.mTabRect.left && x <= tab.mTabRect.right) {
            mSelectedIndex = index;
            break;
        }
        ++index;
    }
    ConvertPointTo(mParent, &x, &y);
    return SendWindowMessage(mParent, WindowMessage::kMouseDown, static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                             keys);
}
