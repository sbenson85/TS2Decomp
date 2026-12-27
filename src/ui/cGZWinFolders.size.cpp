#include "ui/cGZWinFolders.h"

#include "gz/WrapInt.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"

#include <cmath>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cGZWinFolders_face_vftable=??_7cGZWinFolders@@6BcIGZWinFolders@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinFolders_vftable=??_7cGZWinFolders@@6BcGZWin@@@")

namespace {

// cGZWinFolderRow has cIGZWinFolderRow at +0 and cGZWin at +4.
ifaces::cIGZWin *FolderRowWindow(cIGZWinFolderRow *row)
{
    cGZWin *const win = static_cast<cGZWinFolderRow *>(row);
    return reinterpret_cast<ifaces::cIGZWin *>(win);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x92f640
cIGZWinFolders *__cdecl cGZWinFolders::Create()
{
    return new cGZWinFolders();
}

// 0x96b4e7
cGZWinFolders::cGZWinFolders()
    : mEntries(),
      mRows(),
      mFontId(0),
      mFont(),
      mImage(nullptr),
      mTabImageHalfWidth(0),
      mTabImageHeight(0),
      mDirty(true),
      mRowCount(0)
{
    cGZWin::SetArea(16, 16, 32, 32);
}

// 0x96b5ca (deleting: face +4 slot 170, 0x96b62d)
// ORIGINAL-BUG: 0x96b5ca releases mFont (+0x110) but never releases mImage (+0x114) (only Teardown releases mImage);
// preserved for differential match.
cGZWinFolders::~cGZWinFolders() noexcept = default;

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown

// 0x96c02d (thunk 0x96c04f)
bool cGZWinFolders::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinFolders::kIID) {
        *ppv = static_cast<cIGZWinFolders *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinFolders (face at +0)

// 0x96b677
bool cGZWinFolders::AddElement(const cIGZString *text, int32_t data)
{
    FolderEntry entry;
    entry.mText.Copy(*text);
    entry.mData = data;
    mEntries.push_back(entry);
    mDirty = true;
    return true;
}

// 0x96b6c8
bool cGZWinFolders::InsertElement(uint32_t index, const cIGZString *text, int32_t data)
{
    FolderEntry entry;
    entry.mText.Copy(*text);
    entry.mData = data;
    auto it = mEntries.end();
    if (index < mEntries.size()) {
        it = mEntries.begin();
        std::advance(it, index);
    }
    mEntries.insert(it, entry);
    mDirty = true;
    return true;
}

// 0x96c627
bool cGZWinFolders::SelectByData(int32_t data)
{
    if (mDirty) {
        RebuildRows();
    }
    for (cIGZWinFolderRow *const row : mRows) {
        if (row->SelectByData(data)) {
            mRows.remove(row);
            mRows.push_front(row);
            return true;
        }
        row->ClearSelection();
    }
    return false;
}

// 0x96c5b9
bool cGZWinFolders::SelectByText(const cIGZString *text)
{
    if (mDirty) {
        RebuildRows();
    }
    for (cIGZWinFolderRow *const row : mRows) {
        if (row->SelectByText(text)) {
            mRows.remove(row);
            mRows.push_front(row);
            return true;
        }
        row->ClearSelection();
    }
    return false;
}

// 0x96b8e3
bool cGZWinFolders::RemoveElements(int32_t startIndex, uint32_t count)
{
    auto first = mEntries.begin();
    std::advance(first, startIndex);
    auto last = mEntries.end();
    if (static_cast<uint32_t>(startIndex) + count < mEntries.size()) {
        last = first;
        std::advance(last, count);
    }
    mEntries.erase(first, last);
    mDirty = true;
    return true;
}

// 0x96b8cc
void cGZWinFolders::ClearElements()
{
    mEntries.clear();
    mDirty = true;
}

// 0x96be60
bool cGZWinFolders::GetSelectedText(cIGZString *text)
{
    if (mRows.empty()) {
        return false;
    }
    return mRows.front()->GetSelectedText(text);
}

// 0x96be42
bool cGZWinFolders::GetSelectedData(int32_t *data)
{
    if (mRows.empty()) {
        return false;
    }
    return mRows.front()->GetSelectedData(data);
}

// 0x96c45d
void cGZWinFolders::SetFontObject(cIGZFont *font)
{
    if (mFont.Get() != font) {
        mFont = font;
        mDirty = true;
        Invalidate();
    }
}

// 0x96be29
bool cGZWinFolders::GetFont(uint32_t *font)
{
    if (mFontId == 0) {
        return false;
    }
    *font = mFontId;
    return true;
}

// 0x96c48a
bool cGZWinFolders::SetFont(uint32_t font)
{
    mFontId = font;
    if (IsActivated() || mFont.Get() != nullptr) {
        const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        SetFontObject(static_cast<cIGZFont *>(ctrlMgr->GetFont(fontId)));
    }
    return true;
}

// 0x96c544
void cGZWinFolders::SetImage(cIGZLegacyImage *image)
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
    mDirty = true;
    Invalidate();
}

// 0x96c057
bool cGZWinFolders::RebuildRows()
{
    if (!mDirty) {
        return true;
    }
    if (!IsActivated()) {
        return false;
    }

    for (cIGZWinFolderRow *const row : mRows) {
        ifaces::cIGZWin *const rowWin = FolderRowWindow(row);
        rowWin->Teardown();
        DestroyWindow(rowWin);
    }
    mRows.clear();
    mRowCount = 0;

    int32_t maxTabWidth = 0;
    int32_t totalWidth = 0;
    for (const FolderEntry &entry : mEntries) {
        const uint32_t textWidth = mFont->GetWidth(entry.mText.ToChar(), entry.mText.Strlen());
        const uint32_t sidePad = cGZWinFolderRow::TabEdgePad(mTabImageHalfWidth);
        const int32_t tabWidth =
            static_cast<int32_t>(textWidth + sidePad * 2u + cGZWinFolderRow::kTabTextPadding);
        if (maxTabWidth < tabWidth) {
            maxTabWidth = tabWidth;
        }
        totalWidth = wrapint::Add(totalWidth, tabWidth);
    }
    if (!mEntries.empty() && totalWidth < 0) {
        return false;
    }
    if (maxTabWidth > GetWidth()) {
        return false;
    }

    const float rowRatio = static_cast<float>(totalWidth) / static_cast<float>(GetWidth());
    int32_t initialRows = static_cast<int32_t>(static_cast<float>(std::ceil(static_cast<double>(rowRatio))));
    if (initialRows < 1) {
        initialRows = 1;
    }

    for (int32_t i = 0; i < initialRows; ++i) {
        cGZWinFolderRow *const row = new cGZWinFolderRow();
        row->AddRef();
        row->SetFont(mFont.Get());
        row->SetImage(mImage);
        ifaces::cIGZWin *const rowWin = FolderRowWindow(row);
        rowWin->SetArea(0, 0, GetWidth(), mTabImageHeight);
        InsertChild(rowWin);
        rowWin->SetFlag(0x800u, 1u);
        mRows.push_back(row);
        ++mRowCount;
        row->Release();
    }

    auto rowIt = mRows.begin();
    for (const FolderEntry &entry : mEntries) {
        if (rowIt == mRows.end()) {
            rowIt = mRows.begin();
        }
        while (!(*rowIt)->AddElement(&entry.mText, entry.mData)) {
            ++rowIt;
            if (rowIt == mRows.end()) {
                cGZWinFolderRow *const newRow = new cGZWinFolderRow();
                newRow->SetFont(mFont.Get());
                newRow->SetImage(mImage);
                ifaces::cIGZWin *const newRowWin = FolderRowWindow(newRow);
                newRowWin->SetArea(0, 0, GetWidth(), mTabImageHeight);
                InsertChild(newRowWin);
                mRows.push_back(newRow);
                ++mRowCount;
                rowIt = mRows.begin();
            }
        }
        ++rowIt;
    }

    for (cIGZWinFolderRow *const row : mRows) {
        row->ExpandTabsToWidth();
    }
    const int32_t rowStep = wrapint::Sub(mTabImageHeight, 4);
    SetHeight(wrapint::Add(wrapint::Mul(rowStep, static_cast<int32_t>(mRowCount)), 4));
    Invalidate();
    mDirty = false;
    return true;
}

// 0x96bd8c
void cGZWinFolders::GetElementCount(uint32_t *count)
{
    *count = mEntries.size();
}

// 0x96bddd
bool cGZWinFolders::GetElementWithData(int32_t index, cIGZString *text, int32_t *data)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mEntries.size()) {
        return false;
    }
    auto it = mEntries.begin();
    std::advance(it, index);
    text->Copy(it->mText);
    *data = it->mData;
    return true;
}

// 0x96bd9b
bool cGZWinFolders::GetElement(int32_t index, cIGZString *text)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mEntries.size()) {
        return false;
    }
    auto it = mEntries.begin();
    std::advance(it, index);
    text->Copy(it->mText);
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cGZWin overrides (face at +4)

// 0x96bf5b
bool cGZWinFolders::Activate()
{
    cGZWin::Activate();
    if (mFont.Get() == nullptr) {
        if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
            mFont = static_cast<cIGZFont *>(ctrlMgr->GetFont(fontId));
        }
    }
    if (mImage == nullptr) {
        if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            mImage = static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kDefaultTabImageId));
            if (mImage != nullptr) {
                mImage->AddRef();
                mTabImageHalfWidth = static_cast<uint32_t>(mImage->GetWidth()) >> 1;
                mTabImageHeight = mImage->GetHeight();
            }
        }
    }
    if (mDirty) {
        RebuildRows();
    }
    return true;
}

// 0x96c6bd
bool cGZWinFolders::Teardown()
{
    if (mImage != nullptr) {
        mImage->Release();
        mImage = nullptr;
    }
    mFont = nullptr;
    return cGZWin::Teardown();
}

// 0x96bd26
bool cGZWinFolders::Draw()
{
    if (mDirty) {
        RebuildRows();
    }
    int32_t rowIndex = 0;
    const int32_t rowStep = wrapint::Sub(mTabImageHeight, 4);
    for (auto it = mRows.rbegin(); it != mRows.rend(); ++it, ++rowIndex) {
        ifaces::cIGZWin *const rowWin = FolderRowWindow(*it);
        rowWin->MoveTo(0, wrapint::Mul(rowStep, rowIndex));
        rowWin->Draw();
    }
    return true;
}

// 0x96bbbe
bool cGZWinFolders::OnMouseDown(int32_t /*x*/, int32_t y, uint32_t /*keys*/)
{
    const int32_t rowStep = wrapint::Sub(mTabImageHeight, 4);
    const int32_t totalHeight = wrapint::Add(wrapint::Mul(rowStep, static_cast<int32_t>(mRowCount)), 4);
    if (y < totalHeight) {
        // ORIGINAL-BUG: 0x96bbbe divides by (mTabImageHeight - 4) without guarding against 0.
        const uint32_t clickedFromTop = static_cast<uint32_t>(y) / static_cast<uint32_t>(rowStep);
        const int32_t rawIndex = static_cast<int32_t>(mRowCount - clickedFromTop) - 1;
        const int32_t targetIndex = rawIndex < 0 ? 0 : rawIndex;

        int32_t idx = 0;
        for (cIGZWinFolderRow *const row : mRows) {
            if (idx != targetIndex) {
                row->ClearSelection();
            }
            ++idx;
        }
        auto it = mRows.begin();
        std::advance(it, targetIndex);
        cIGZWinFolderRow *const clickedRow = *it;
        mRows.remove(clickedRow);
        mRows.push_front(clickedRow);
        SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyTabChanged, GetID(), 0u);
        Invalidate();
    }
    return false;
}
