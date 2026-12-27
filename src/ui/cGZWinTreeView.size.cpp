#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <new>
#include <vector>

#include "ui/cGZWinTreeView.h"

#include "gz/GZScanConvert.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h"       // ColorFormatBits, GetGraphicSystem
#include "gz/cRZKeyboard.h"     // cRZKeyboard::AsyncKeyDown
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"    // GetCachedServiceObjectB
#include "rz/cRZStopwatch.h"
#include "ui/cGZWinToolTip.h"   // GZWinDrawBufferRectOutline

#pragma comment(linker, "/alternatename:_ts2_cGZWinTreeView_face_vftable=??_7cGZWinTreeView@@6BcIGZWinTreeView@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinTreeView_vftable=??_7cGZWinTreeView@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinTreeViewDrag_vftable=??_7cGZWinTreeViewDrag@@6B@")

namespace {

constexpr uint32_t kMsgWindowNotify = 3;
constexpr uint32_t kInputEventEndModal = 0x0fu;
constexpr uint32_t kKeyReturn = 0x0du;
constexpr uint32_t kKeyEscape = 0x1bu;
constexpr uint32_t kKeyPageUp = 0x21u;
constexpr uint32_t kKeyPageDown = 0x22u;
constexpr uint32_t kKeyEnd = 0x23u;
constexpr uint32_t kKeyHome = 0x24u;
constexpr uint32_t kKeyLeft = 0x25u;
constexpr uint32_t kKeyUp = 0x26u;
constexpr uint32_t kKeyRight = 0x27u;
constexpr uint32_t kKeyDown = 0x28u;
constexpr uint32_t kKeyShift = 0x10u;
constexpr uint32_t kKeyControl = 0x11u;
constexpr uint32_t kMouseLeftButtonFlag = 0x10u;

constexpr uint32_t kLockFill = 0x8001u;
constexpr uint32_t kLockLine = 0x8004u;
constexpr uint32_t kLockRectOutline = 0x8008u;
constexpr uint32_t kLockBlt = 0x8010u;

constexpr int32_t kPosFirst = -2;
constexpr int32_t kPosLast = -3;
constexpr int32_t kPosSorted = -4;

constexpr uint32_t kInvalidNodeId = 0xffffffffu;
constexpr uint32_t kInvalidImageId = 0xffffffffu;
constexpr int32_t kDefaultScrollbarThickness = 0x10;

cIGZWinCtrlMgr *CtrlMgr()
{
    return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
}

// 0x5c69b3: true when the rectangle has zero or negative width or height.
bool IsRectEmpty(const cGZRect &rect)
{
    return rect.left >= rect.right || rect.top >= rect.bottom;
}

// 0x5c8b6d: inclusive point-in-rectangle hit test.
bool RectContainsInclusive(const cGZRect &rect, int32_t x, int32_t y)
{
    return x >= rect.left && y >= rect.top && x <= rect.right && y <= rect.bottom;
}

// 0x5c9060: bounding union of two rectangles.
void UnionRectInto(cGZRect &dst, const cGZRect &a, const cGZRect &b)
{
    dst.left = std::min(a.left, b.left);
    dst.top = std::min(a.top, b.top);
    dst.right = std::max(a.right, b.right);
    dst.bottom = std::max(a.bottom, b.bottom);
}

// 0x9ce1d0 + 0x9ce080: scan-convert and fill a 2D triangle into a buffer.
void FillTriangle(cIGZBuffer *buffer, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t color)
{
    std::vector<PolygonSpan> spans;
    const float points[6] = {x0, y0, x1, y1, x2, y2};
    GZScanConvertPolygon(&spans, points, 3);

    const cGZRect bounds = *buffer->GetBoundsPtr();
    auto it = spans.begin();
    while (it != spans.end() && it->y < bounds.top) {
        ++it;
    }
    if (!buffer->Lock(kLockFill)) {
        return;
    }
    for (; it != spans.end(); ++it) {
        if (it->y >= bounds.bottom) {
            break;
        }
        int32_t left = std::max<int32_t>(it->x0, bounds.left);
        int32_t right = std::min<int32_t>(it->x1, bounds.right);
        if (left < right) {
            buffer->FillCoords(color, left, it->y, right, it->y + 1, nullptr);
        }
    }
    buffer->Unlock(kLockFill);
}

} // namespace

// ---- cGZWinTreeViewNodeInfo -----------------------------------------------------------------------------------------

cGZWinTreeViewNodeInfo::cGZWinTreeViewNodeInfo()
    : mText(nullptr),
      mData(0),
      mImageNormal(kInvalidImageId),
      mImageSelected(kInvalidImageId),
      mImageExpanded(kInvalidImageId),
      mImageExpandedSelected(kInvalidImageId),
      mFont(nullptr),
      mColorNormalFg(0),
      mColorSelectedFg(0xffffffffu),
      mColorNormalBg(0xffffffffu),
      mColorSelectedBg(0),
      mExpanded(true),
      mIsRoot(false),
      mVisible(true),
      mSelected(false),
      mChildIds()
{
    cRZString *str = new cRZString();
    mText = str;
    mText->AddRef();
}

cGZWinTreeViewNodeInfo::~cGZWinTreeViewNodeInfo()
{
    if (mText) {
        mText->Release();
        mText = nullptr;
    }
}

// ---- cGZWinTreeView::TreeNode ---------------------------------------------------------------------------------------

cGZWinTreeView::TreeNode::TreeNode()
    : mId(0),
      mPosition(kPosLast),
      mText(),
      mData(0),
      mFont(nullptr),
      mColorNormalFg(0),
      mColorSelectedFg(0),
      mColorNormalBg(0),
      mColorSelectedBg(0),
      mImageNormal(0),
      mImageSelected(0),
      mImageExpanded(0),
      mImageExpandedSelected(0),
      mExpanded(false),
      mIsRoot(false),
      mSelected(false),
      mInVisibleList(false),
      mHasBoxRect(false),
      mHasTextRect(false),
      mHasIconRect(false),
      mPendingDelete(false),
      mBoxRect{0, 0, 0, 0},
      mTextRect{0, 0, 0, 0},
      mIconRect{0, 0, 0, 0},
      mVisibleRow(0),
      mParent(nullptr),
      mChildren(),
      mChildCount(0)
{
}

cGZWinTreeView::TreeNode::~TreeNode() = default;

// ---- cGZWinTreeView factory, ctor, dtor, cIGZUnknown ----------------------------------------------------------------

cGZWin *__cdecl cGZWinTreeView::Create()
{
    cGZWinTreeView *view = new cGZWinTreeView();
    return static_cast<cGZWin *>(view);
}

cGZWinTreeView::cGZWinTreeView()
    : cIGZWinTreeView(),
      cGZWin(),
      mNextNodeId(0),
      mNodes(),
      mUnidentified108(),
      mVisibleNodes(),
      mSelectedNodes(),
      mRootNode(nullptr),
      mDefaultFont(nullptr),
      mDefaultIconSize(kDefaultIconSize),
      mInitialized(false),
      mLayoutDirty(false),
      mSelectionDirty(false),
      mHasHScroll(false),
      mHasVScroll(false),
      mDragInsertAbove(false),
      mBgColor(kUnsetColor),
      mRowHeight(0x10),
      mMaxIconWidth(0),
      mMinMaxBoxSize(9),
      mIconGutter(3),
      mMarginX(3),
      mMarginY(3),
      mScrollX(0),
      mScrollbarSize(0),
      mTreeFlags(kDefaultFlags),
      mTreeBuffer(nullptr),
      mHScrollbar(nullptr),
      mVScrollbar(nullptr),
      mFirstVisibleRow(0),
      mLastVisibleRow(0),
      mTotalVisibleRows(0),
      mVisibleRowCapacity(0),
      mFullVisibleRows(0),
      mLineColor(0),
      mLineThickness(1),
      mDefaultColors{kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor},
      mSrcViewportRect{0, 0, 0, 0},
      mDstViewportRect{0, 0, 0, 0},
      mEmptyString(),
      mImages()
{
}

cGZWinTreeView::~cGZWinTreeView() noexcept = default;

bool cGZWinTreeView::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinTreeView::kIID) {
        *ppv = static_cast<cIGZWinTreeView *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

uint32_t cGZWinTreeView::Release()
{
    if (mRefCount > 1) {
        return --mRefCount;
    }
    Teardown();
    delete this;
    return 0;
}

// ---- cIGZWinTreeView configuration & image slots (3..22) ------------------------------------------------------------

void cGZWinTreeView::SetFlag(uint32_t mask, bool on)
{
    if (on) {
        if ((mTreeFlags & mask) != 0) {
            return;
        }
        mTreeFlags |= mask;
    } else {
        if ((mTreeFlags & mask) == 0) {
            return;
        }
        mTreeFlags &= ~mask;
    }
    mLayoutDirty = true;
    Invalidate();
}

bool cGZWinTreeView::IsFlagSet(uint32_t mask)
{
    return (mTreeFlags & mask) != 0;
}

void cGZWinTreeView::SetMargins(int32_t marginX, int32_t marginY)
{
    if (mMarginX != marginX || mMarginY != marginY) {
        mMarginX = marginX;
        mLayoutDirty = true;
        mMarginY = marginY;
        Invalidate();
    }
}

void cGZWinTreeView::GetMargins(int32_t *marginX, int32_t *marginY)
{
    *marginX = mMarginX;
    *marginY = mMarginY;
}

void cGZWinTreeView::SetIconGutter(uint32_t value)
{
    if (mIconGutter != value) {
        mIconGutter = value;
        mLayoutDirty = true;
        Invalidate();
    }
}

void cGZWinTreeView::SetBaseColor(uint32_t color, uint32_t thickness)
{
    mLineColor = color;
    mLineThickness = thickness;
}

void cGZWinTreeView::GetBaseColor(uint32_t *color, uint32_t *thickness)
{
    *color = mLineColor;
    *thickness = mLineThickness;
}

void cGZWinTreeView::SetValue1336(uint32_t value)
{
    if (mRowHeight != value) {
        mRowHeight = value;
        mLayoutDirty = true;
        Invalidate();
    }
}

void cGZWinTreeView::SetMinMaxBoxSize(uint32_t value)
{
    if (value > mDefaultIconSize) {
        value = mDefaultIconSize;
    }
    if (mMinMaxBoxSize != value) {
        mMinMaxBoxSize = value;
        mLayoutDirty = true;
        Invalidate();
    }
}

void cGZWinTreeView::SetColor133f(uint32_t color)
{
    uint32_t rgb = ColorToRGB(color);
    if (mBgColor != rgb) {
        mBgColor = rgb;
        mLayoutDirty = true;
        Invalidate();
    }
}

uint32_t cGZWinTreeView::GetBackgroundColor()
{
    return ColorFromRGB(mBgColor);
}

void cGZWinTreeView::SetHighlightColor(uint32_t color)
{
    if (mDefaultColors[3] != color) {
        mDefaultColors[3] = color;
        if (!mSelectedNodes.empty()) {
            mLayoutDirty = true;
            Invalidate();
        }
    }
}

bool cGZWinTreeView::SetDefaultImage(uint32_t index, cIGZLegacyImage *image, const cGZRect *rect)
{
    if (index >= 4) {
        return false;
    }
    if (mImages.size() <= index) {
        mImages.resize(index + 1);
    }
    if (image) {
        image->AddRef();
    }
    if (mImages[index].mImage) {
        mImages[index].mImage->Release();
    }
    mImages[index].mImage = image;
    mImages[index].mRect = *rect;
    if (image && IsRectEmpty(mImages[index].mRect)) {
        uint32_t h = image->GetHeight();
        uint32_t w = image->GetWidth();
        mImages[index].mRect = {0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)};
    }
    uint32_t iconW = static_cast<uint32_t>(mImages[index].mRect.right - mImages[index].mRect.left);
    if (mMaxIconWidth < iconW) {
        mMaxIconWidth = iconW;
    }
    uint32_t iconH = static_cast<uint32_t>(mImages[index].mRect.bottom - mImages[index].mRect.top);
    if (mRowHeight < iconH) {
        mRowHeight = iconH + 2;
    }
    return true;
}

uint32_t cGZWinTreeView::AddImage(cIGZLegacyImage *image, const int32_t *rect)
{
    if (!image) {
        return kInvalidImageId;
    }
    image->AddRef();
    ImageEntry entry;
    entry.mImage = image;
    entry.mRect = {rect[0], rect[1], rect[2], rect[3]};
    if (IsRectEmpty(entry.mRect)) {
        uint32_t h = image->GetHeight();
        uint32_t w = image->GetWidth();
        entry.mRect = {0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)};
    }
    uint32_t iconW = static_cast<uint32_t>(entry.mRect.right - entry.mRect.left);
    if (mMaxIconWidth < iconW) {
        mMaxIconWidth = iconW;
    }
    uint32_t iconH = static_cast<uint32_t>(entry.mRect.bottom - entry.mRect.top);
    if (mRowHeight < iconH) {
        mRowHeight = iconH + 2;
    }
    mImages.push_back(entry);
    return static_cast<uint32_t>(mImages.size() - 1);
}

bool cGZWinTreeView::GetImage(uint32_t number, cIGZLegacyImage **image, int32_t *rect)
{
    if (number >= mImages.size()) {
        return false;
    }
    *image = mImages[number].mImage;
    rect[0] = mImages[number].mRect.left;
    rect[1] = mImages[number].mRect.top;
    rect[2] = mImages[number].mRect.right;
    rect[3] = mImages[number].mRect.bottom;
    return true;
}

void cGZWinTreeView::ClearExtraImages()
{
    if (mImages.size() > 4) {
        for (size_t i = 4; i < mImages.size(); ++i) {
            if (mImages[i].mImage) {
                mImages[i].mImage->Release();
            }
        }
        mImages.resize(4);
    }
}

// ---- cIGZWinTreeView node manipulation & queries (23..58) -----------------------------------------------------------

cGZWinTreeView::TreeNode *cGZWinTreeView::FindNode(uint32_t nodeId)
{
    auto it = mNodes.find(nodeId);
    return it != mNodes.end() ? it->second : nullptr;
}

uint32_t cGZWinTreeView::AddNodeWithImages(uint32_t parent, int32_t position, const cIGZString *text,
                                           uint32_t imgNormal, uint32_t imgSelected,
                                           uint32_t imgExpanded, uint32_t imgExpandedSelected)
{
    if (!mInitialized) {
        EnsureInitialized();
    }
    cGZWinTreeViewNodeInsert desc;
    desc.mParentId = parent;
    desc.mPosition = position;
    desc.mInfo.mText->Copy(*text);
    desc.mInfo.mData = 0;
    desc.mInfo.mExpanded = false;
    desc.mInfo.mIsRoot = false;
    desc.mInfo.mImageNormal = imgNormal;
    desc.mInfo.mImageSelected = imgSelected;
    desc.mInfo.mImageExpanded = imgExpanded;
    desc.mInfo.mImageExpandedSelected = imgExpandedSelected;
    desc.mInfo.mFont = mDefaultFont;
    desc.mInfo.mColorNormalFg = mDefaultColors[0];
    desc.mInfo.mColorSelectedFg = mDefaultColors[2];
    desc.mInfo.mColorNormalBg = mDefaultColors[1];
    desc.mInfo.mColorSelectedBg = mDefaultColors[3];
    return AddNodeStruct(&desc);
}

uint32_t cGZWinTreeView::AddNode(uint32_t parent, int32_t position, const cRZString *text, uint32_t flag)
{
    if (!mInitialized) {
        EnsureInitialized();
    }
    cGZWinTreeViewNodeInsert desc;
    desc.mParentId = parent;
    desc.mPosition = position;
    desc.mInfo.mText->Copy(*text);
    desc.mInfo.mData = flag;
    desc.mInfo.mExpanded = false;
    desc.mInfo.mIsRoot = false;
    desc.mInfo.mImageNormal = 0;
    desc.mInfo.mImageSelected = 1;
    desc.mInfo.mImageExpanded = 2;
    desc.mInfo.mImageExpandedSelected = 3;
    desc.mInfo.mFont = mDefaultFont;
    desc.mInfo.mColorNormalFg = mDefaultColors[0];
    desc.mInfo.mColorSelectedFg = mDefaultColors[2];
    desc.mInfo.mColorNormalBg = mDefaultColors[1];
    desc.mInfo.mColorSelectedBg = mDefaultColors[3];
    return AddNodeStruct(&desc);
}

uint32_t cGZWinTreeView::AddNodeStruct(const cGZWinTreeViewNodeInsert *desc)
{
    if (!mInitialized) {
        EnsureInitialized();
    }
    // 0x93e05c: cmp dword ptr [ebx + 0x104], 0 (mNodes._Mysize)
    if (mNodes.empty()) {
        return kInvalidNodeId;
    }
    TreeNode *parent = FindNode(desc->mParentId);
    if (!parent) {
        return kInvalidNodeId;
    }

    TreeNode *node = new TreeNode();
    node->mPosition = desc->mPosition;
    node->mId = mNextNodeId++;
    node->mText.Copy(*desc->mInfo.mText);
    node->mData = desc->mInfo.mData;
    node->mExpanded = desc->mInfo.mExpanded;
    node->mIsRoot = false;
    node->mSelected = false;
    node->mPendingDelete = false;
    node->mImageNormal = desc->mInfo.mImageNormal;
    node->mImageSelected = desc->mInfo.mImageSelected;
    node->mImageExpanded = desc->mInfo.mImageExpanded;
    node->mImageExpandedSelected = desc->mInfo.mImageExpandedSelected;

    cIGZFont *font = desc->mInfo.mFont ? desc->mInfo.mFont : mDefaultFont;
    node->mFont = font;
    if (font->GetLineHeight(0, 0) > mRowHeight) {
        mRowHeight = node->mFont->GetLineHeight(0, 0);
    }

    node->mColorNormalFg = desc->mInfo.mColorNormalFg;
    node->mColorSelectedFg = desc->mInfo.mColorSelectedFg;
    node->mColorNormalBg = desc->mInfo.mColorNormalBg;
    node->mColorSelectedBg = desc->mInfo.mColorSelectedBg;
    node->mParent = parent;

    const int32_t pos = desc->mPosition;
    if (pos == kPosFirst) {
        parent->mChildren.push_front(node);
    } else if (pos == kPosLast) {
        parent->mChildren.push_back(node);
    } else if (pos == kPosSorted) {
        auto it = parent->mChildren.begin();
        while (it != parent->mChildren.end() && (*it)->mText.mString < node->mText.mString) {
            ++it;
        }
        parent->mChildren.insert(it, node);
    } else {
        TreeNode *sibling = FindNode(static_cast<uint32_t>(pos));
        if (!sibling) {
            // Deviation from 0x93e1d0: the original leaks `node` here after incrementing mNextNodeId; freed in this port.
            delete node;
            return kInvalidNodeId;
        }
        auto it = parent->mChildren.begin();
        while (it != parent->mChildren.end() && (*it)->mId != sibling->mId) {
            ++it;
        }
        if (it == parent->mChildren.end()) {
            parent->mChildren.push_front(node);
        } else {
            parent->mChildren.insert(it, node);
        }
    }

    ++parent->mChildCount;
    mLayoutDirty = true;
    Invalidate();
    mNodes[node->mId] = node;
    return node->mId;
}

void cGZWinTreeView::MoveNode(uint32_t nodeId, uint32_t newParentId, int32_t position)
{
    TreeNode *node = FindNode(nodeId);
    TreeNode *newParent = FindNode(newParentId);
    if (!node || !newParent || !node->mParent) {
        return;
    }
    TreeNode *oldParent = node->mParent;
    auto oldIt = std::find(oldParent->mChildren.begin(), oldParent->mChildren.end(), node);

    auto insertPos = newParent->mChildren.begin();
    if (position == kPosFirst) {
        insertPos = newParent->mChildren.begin();
    } else if (position == kPosLast) {
        insertPos = newParent->mChildren.end();
    } else if (position > 0) {
        auto it = newParent->mChildren.begin();
        while (it != newParent->mChildren.end() && (*it)->mId != static_cast<uint32_t>(position)) {
            ++it;
        }
        if (it != newParent->mChildren.end()) {
            insertPos = std::next(it);
        } else {
            insertPos = newParent->mChildren.begin();
        }
    }

    newParent->mChildren.splice(insertPos, oldParent->mChildren, oldIt);
    --oldParent->mChildCount;
    ++newParent->mChildCount;
    node->mParent = newParent;
    mLayoutDirty = true;
    Invalidate();
}

bool cGZWinTreeView::RemoveNode(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    if (node->mParent) {
        TreeNode *parent = node->mParent;
        for (auto it = parent->mChildren.begin(); it != parent->mChildren.end(); ++it) {
            if ((*it)->mId == node->mId) {
                parent->mChildren.erase(it);
                --parent->mChildCount;
                break;
            }
        }
    }
    MarkSubtreeForDelete(node);
    for (auto it = mNodes.begin(); it != mNodes.end();) {
        TreeNode *cur = it->second;
        if (cur->mPendingDelete) {
            delete cur;
            it = mNodes.erase(it);
        } else {
            ++it;
        }
    }
    mLayoutDirty = true;
    Invalidate();
    return true;
}

bool cGZWinTreeView::GetNodeInfo(uint32_t nodeId, cGZWinTreeViewNodeInfo *out)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    out->mExpanded = node->mExpanded;
    out->mIsRoot = node->mIsRoot;
    out->mSelected = node->mSelected;
    out->mVisible = IsNodeVisible(nodeId);
    out->mImageExpanded = node->mImageExpanded;
    out->mImageExpandedSelected = node->mImageExpandedSelected;
    out->mImageNormal = node->mImageNormal;
    out->mImageSelected = node->mImageSelected;
    out->mFont = node->mFont;
    out->mText->Copy(node->mText);
    out->mData = node->mData;
    out->mColorNormalBg = node->mColorNormalBg;
    out->mColorSelectedBg = node->mColorSelectedBg;
    out->mColorNormalFg = node->mColorNormalFg;
    out->mColorSelectedFg = node->mColorSelectedFg;
    out->mChildIds.clear();
    for (TreeNode *child : node->mChildren) {
        out->mChildIds.push_back(child->mId);
    }
    return true;
}

bool cGZWinTreeView::SetNodeInfo(uint32_t nodeId, const cGZWinTreeViewNodeInfo *info)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    if (info->mExpanded != node->mExpanded) {
        node->mExpanded = info->mExpanded;
        uint32_t msg = info->mExpanded ? kNotifyNodeExpanded : kNotifyNodeCollapsed;
        SendWindowMessage(FocusFallback(), msg, GetID(), node->mId, 0);
    }
    if (info->mVisible) {
        EnsureNodeVisible(nodeId);
    }
    if (info->mSelected != node->mSelected) {
        if (info->mSelected) {
            SetNodeSelected(nodeId, 0);
        } else {
            DeselectNode(nodeId);
        }
    }
    node->mImageExpanded = info->mImageExpanded;
    node->mImageExpandedSelected = info->mImageExpandedSelected;
    node->mImageNormal = info->mImageNormal;
    node->mImageSelected = info->mImageSelected;
    SetNodeFont(nodeId, info->mFont);
    node->mText.Copy(*info->mText);
    node->mData = info->mData;
    node->mColorNormalBg = info->mColorNormalBg;
    node->mColorSelectedBg = info->mColorSelectedBg;
    node->mColorNormalFg = info->mColorNormalFg;
    node->mColorSelectedFg = info->mColorSelectedFg;
    mLayoutDirty = true;
    Invalidate();
    return true;
}

cIGZString *cGZWinTreeView::GetNodeText(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? static_cast<cIGZString *>(&node->mText) : static_cast<cIGZString *>(&mEmptyString);
}

bool cGZWinTreeView::SetNodeText(uint32_t nodeId, const cRZString *text)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    node->mText.Copy(*text);
    mLayoutDirty = true;
    Invalidate();
    return true;
}

uint32_t cGZWinTreeView::GetNodeData(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? node->mData : 0;
}

bool cGZWinTreeView::SetNodeData(uint32_t nodeId, uint32_t data)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    node->mData = data;
    return true;
}

uint32_t cGZWinTreeView::GetNodeImage(uint32_t nodeId, uint32_t index)
{
    TreeNode *node = FindNode(nodeId);
    if (node) {
        switch (index) {
        case 0: return node->mImageNormal;
        case 1: return node->mImageSelected;
        case 2: return node->mImageExpanded;
        case 3: return node->mImageExpandedSelected;
        default: break;
        }
    }
    return kInvalidImageId;
}

bool cGZWinTreeView::SetNodeImage(uint32_t nodeId, uint32_t index, uint32_t image)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    switch (index) {
    case 0: node->mImageNormal = image; break;
    case 1: node->mImageSelected = image; break;
    case 2: node->mImageExpanded = image; break;
    case 3: node->mImageExpandedSelected = image; break;
    default: return false;
    }
    mLayoutDirty = true;
    Invalidate();
    return true;
}

void cGZWinTreeView::SetDefaultFont(cIGZFont *font)
{
    if (mDefaultFont != font) {
        if (font) {
            font->AddRef();
        }
        if (mDefaultFont) {
            mDefaultFont->Release();
        }
        mDefaultFont = font;
    }
}

cIGZFont *cGZWinTreeView::GetNodeFont(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? node->mFont : nullptr;
}

bool cGZWinTreeView::SetNodeFont(uint32_t nodeId, cIGZFont *font)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    cIGZFont *resolved = font ? font : mDefaultFont;
    if (node->mFont != resolved) {
        node->mFont = resolved;
        if (resolved->GetLineHeight(0, 0) > mRowHeight) {
            mRowHeight = node->mFont->GetLineHeight(0, 0);
        }
        mLayoutDirty = true;
        Invalidate();
    }
    return true;
}

uint32_t cGZWinTreeView::GetDefaultColor(int32_t index)
{
    if (index < 4) {
        return mDefaultColors[index];
    }
    return 0;
}

void cGZWinTreeView::SetDefaultColor(int32_t index, uint32_t color)
{
    if (index < 4) {
        mDefaultColors[index] = color;
    }
}

uint32_t cGZWinTreeView::GetNodeColor(uint32_t nodeId, uint32_t index)
{
    TreeNode *node = FindNode(nodeId);
    if (node) {
        switch (index) {
        case 0: return node->mColorNormalFg;
        case 1: return node->mColorNormalBg;
        case 2: return node->mColorSelectedFg;
        case 3: return node->mColorSelectedBg;
        default: break;
        }
    }
    return 0;
}

bool cGZWinTreeView::SetNodeColor(uint32_t nodeId, uint32_t index, uint32_t color)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    switch (index) {
    case 0: node->mColorNormalFg = color; break;
    case 1: node->mColorNormalBg = color; break;
    case 2: node->mColorSelectedFg = color; break;
    case 3: node->mColorSelectedBg = color; break;
    default: return false;
    }
    mLayoutDirty = true;
    Invalidate();
    return true;
}

uint8_t cGZWinTreeView::IsNodeExpanded(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? static_cast<uint8_t>(node->mExpanded) : 0;
}

bool cGZWinTreeView::SetNodeExpanded(uint32_t nodeId, bool on)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    if (node->mExpanded != on) {
        node->mExpanded = on;
        mLayoutDirty = true;
        Invalidate();
        uint32_t msg = node->mExpanded ? kNotifyNodeExpanded : kNotifyNodeCollapsed;
        SendWindowMessage(FocusFallback(), msg, GetID(), node->mId, 0);
    }
    return true;
}

bool cGZWinTreeView::IsNodeVisible(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    if (mLayoutDirty) {
        UpdateLayout();
    }
    if (!node->mInVisibleList) {
        return false;
    }
    return node->mVisibleRow >= mFirstVisibleRow && node->mVisibleRow < mFirstVisibleRow + mFullVisibleRows;
}

bool cGZWinTreeView::EnsureNodeVisible(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    if (mLayoutDirty) {
        UpdateLayout();
    }
    if (!node->mInVisibleList) {
        for (TreeNode *anc = node->mParent; anc != nullptr; anc = anc->mParent) {
            if (!anc->mExpanded) {
                anc->mExpanded = true;
                SendWindowMessage(FocusFallback(), kNotifyNodeExpanded, GetID(), anc->mId, 0);
            }
        }
        UpdateLayout();
        if (!node->mInVisibleList) {
            return false;
        }
    }
    uint32_t row = node->mVisibleRow;
    if (row < mFirstVisibleRow) {
        if (mVScrollbar) {
            mVScrollbar->SetValue(static_cast<int32_t>(row));
        }
    } else if (row >= mFirstVisibleRow + mFullVisibleRows) {
        if (mVScrollbar) {
            mVScrollbar->SetValue(static_cast<int32_t>(row - mFullVisibleRows + 1));
        }
    }
    return true;
}

uint32_t cGZWinTreeView::GetNodeChildCount(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? node->mChildCount : 0;
}

bool cGZWinTreeView::GetNodeChildren(uint32_t nodeId, uint32_t *outIds)
{
    if (!outIds) {
        return false;
    }
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    for (TreeNode *child : node->mChildren) {
        *outIds++ = child->mId;
    }
    return true;
}

uint8_t cGZWinTreeView::IsNodeSelected(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? static_cast<uint8_t>(node->mSelected) : 0;
}

uint32_t cGZWinTreeView::GetNodeParent(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    if (!node || !node->mParent) {
        return kInvalidNodeId;
    }
    return node->mParent->mId;
}

int32_t cGZWinTreeView::GetNodePosition(uint32_t nodeId)
{
    TreeNode *node = FindNode(nodeId);
    return node ? node->mPosition : -1;
}

uint32_t cGZWinTreeView::GetSelectedCount()
{
    return static_cast<uint32_t>(mSelectedNodes.size());
}

uint32_t cGZWinTreeView::GetFirstSelectedNode()
{
    if (!mSelectedNodes.empty()) {
        return mSelectedNodes.front()->mId;
    }
    return kInvalidNodeId;
}

bool cGZWinTreeView::GetSelectedNodes(uint32_t *outIds)
{
    for (size_t i = 0; i < mSelectedNodes.size(); ++i) {
        outIds[i] = mSelectedNodes[i]->mId;
    }
    return true;
}

bool cGZWinTreeView::SetNodeSelected(uint32_t nodeId, uint32_t clearOthers)
{
    TreeNode *node = FindNode(nodeId);
    if (!node) {
        return false;
    }
    bool cleared = false;
    size_t count = mSelectedNodes.size();
    bool needClearCheck = node->mSelected ? (count >= 2) : (count != 0);
    if (needClearCheck) {
        if (static_cast<uint8_t>(clearOthers) != 0 || !IsFlagSet(kFlagMultiSelect)) {
            for (auto it = mSelectedNodes.begin(); it != mSelectedNodes.end();) {
                (*it)->mSelected = false;
                it = mSelectedNodes.erase(it);
            }
            cleared = true;
        }
    }
    if (!node->mSelected) {
        EnsureNodeVisible(nodeId);
        node->mSelected = true;
        mSelectedNodes.push_back(node);
    } else if (!cleared) {
        return true;
    }
    Invalidate();
    SendWindowMessage(FocusFallback(), kNotifySelectionChanged, GetID(), 0, 0);
    return true;
}

bool cGZWinTreeView::DeselectNode(uint32_t nodeId)
{
    for (auto it = mSelectedNodes.begin(); it != mSelectedNodes.end(); ++it) {
        if ((*it)->mId == nodeId) {
            (*it)->mSelected = false;
            mSelectedNodes.erase(it);
            Invalidate();
            SendWindowMessage(FocusFallback(), kNotifySelectionChanged, GetID(), 0, 0);
            return true;
        }
    }
    return false;
}

bool cGZWinTreeView::ClearSelection()
{
    if (!mSelectedNodes.empty()) {
        for (TreeNode *node : mSelectedNodes) {
            node->mSelected = false;
        }
        mSelectedNodes.clear();
        Invalidate();
        SendWindowMessage(FocusFallback(), kNotifySelectionChanged, GetID(), 0, 0);
    }
    return true;
}

// ---- cGZWin overrides (+4 face) -------------------------------------------------------------------------------------

bool cGZWinTreeView::DoMessage(cGZMessage *message)
{
    if (message->mId == kMsgWindowNotify) {
        if (message->mData1 == kMsgScrollValueChanged) {
            if (message->mNumber == kHScrollId) {
                mScrollX = mHScrollbar->GetValue();
            }
            if (message->mNumber == kVScrollId) {
                int32_t val = mVScrollbar->GetValue();
                mFirstVisibleRow = static_cast<uint32_t>(val);
                uint32_t last = static_cast<uint32_t>(val) + mVisibleRowCapacity - 1;
                mLastVisibleRow = last;
                if (last > mTotalVisibleRows - 1) {
                    mLastVisibleRow = mTotalVisibleRows - 1;
                }
            }
        }
    }
    return cGZWin::DoMessage(message);
}

bool cGZWinTreeView::Activate()
{
    cGZWin::Activate();
    if (!mInitialized) {
        EnsureInitialized();
    }
    UpdateLayout();
    return true;
}

bool cGZWinTreeView::Teardown()
{
    mSelectedNodes.clear();
    mVisibleNodes.clear();
    for (auto &kv : mNodes) {
        delete kv.second;
    }
    mNodes.clear();
    for (ImageEntry &img : mImages) {
        if (img.mImage) {
            img.mImage->Release();
        }
    }
    mImages.clear();
    if (mDefaultFont) {
        mDefaultFont->Release();
        mDefaultFont = nullptr;
    }
    if (mTreeBuffer) {
        mTreeBuffer->Release();
        mTreeBuffer = nullptr;
    }
    if (mHScrollbar) {
        mHScrollbar->Release();
        mHScrollbar = nullptr;
    }
    if (mVScrollbar) {
        mVScrollbar->Release();
        mVScrollbar = nullptr;
    }
    return cGZWin::Teardown();
}

void cGZWinTreeView::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
    mLayoutDirty = true;
}

bool cGZWinTreeView::Draw()
{
    if (mLayoutDirty) {
        UpdateLayout();
    }
    if (IsFlagSet(kFlagFillBackground)) {
        mDrawContext->SetColor(mBgColor);
        cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        mDrawContext->FillRect(&localRect);
    }
    if (mTotalVisibleRows != 0) {
        if (mSelectionDirty) {
            PruneDeselectedNodes();
            mSelectionDirty = false;
        }
        if (IsFlagSet(kFlagFillBackground)) {
            if (mTreeBuffer->Lock(kLockFill)) {
                cGZRect bounds = *mTreeBuffer->GetBoundsPtr();
                mTreeBuffer->FillRect(mBgColor, &bounds, nullptr);
                mTreeBuffer->Unlock(kLockFill);
            }
        }
        uint32_t rowIndex = 0;
        std::vector<bool> branchMask;
        DrawTreeRecursive(mRootNode, &rowIndex, 0, &branchMask, false);
        cGZRect srcRect{
            mSrcViewportRect.left + mScrollX,
            mSrcViewportRect.top,
            mSrcViewportRect.right + mScrollX,
            mSrcViewportRect.bottom,
        };
        mDrawContext->DrawTextureStretched(mTreeBuffer, &srcRect, &mDstViewportRect);
    }
    return true;
}

bool cGZWinTreeView::OnKeyDown(uint32_t key, uint32_t /*modifiers*/)
{
    if (key == kKeyEscape) {
        ClearSelection();
        return true;
    }
    if (key == kKeyReturn) {
        for (TreeNode *node : mSelectedNodes) {
            SendWindowMessage(FocusFallback(), kNotifyNodeActivated, GetID(), node->mId, 0);
            if (node->mHasBoxRect || node->mIsRoot) {
                bool wasExpanded = node->mExpanded;
                node->mExpanded = !wasExpanded;
                if (wasExpanded) {
                    DeselectSubtree(node, false, true);
                    mSelectionDirty = true;
                }
                mLayoutDirty = true;
                Invalidate();
                uint32_t msg = node->mExpanded ? kNotifyNodeExpanded : kNotifyNodeCollapsed;
                SendWindowMessage(FocusFallback(), msg, GetID(), node->mId, 0);
            }
        }
        return true;
    }

    size_t selCount = mSelectedNodes.size();
    int32_t targetRow = 0;
    if (selCount != 0) {
        targetRow = static_cast<int32_t>(mSelectedNodes.back()->mVisibleRow);
    }

    switch (key) {
    case kKeyPageUp:
        targetRow -= static_cast<int32_t>(mFullVisibleRows);
        break;
    case kKeyPageDown:
        targetRow += static_cast<int32_t>(mFullVisibleRows);
        break;
    case kKeyEnd:
        targetRow = static_cast<int32_t>(mTotalVisibleRows) - 1;
        break;
    case kKeyUp:
        targetRow -= 1;
        break;
    case kKeyHome:
        targetRow = 0;
        break;
    case kKeyLeft:
        if (selCount != 0) {
            TreeNode *cur = mVisibleNodes[static_cast<size_t>(targetRow)];
            if (cur->mExpanded) {
                SetNodeExpanded(cur->mId, false);
            } else if (cur->mParent) {
                targetRow = static_cast<int32_t>(cur->mParent->mVisibleRow);
            }
        }
        break;
    case kKeyRight:
        if (selCount != 0) {
            TreeNode *cur = mVisibleNodes[static_cast<size_t>(targetRow)];
            if (!cur->mExpanded) {
                SetNodeExpanded(cur->mId, true);
            } else {
                targetRow += 1;
            }
        }
        break;
    case kKeyDown:
        targetRow += 1;
        break;
    default:
        return true;
    }

    if (mTotalVisibleRows == 0 || mVisibleNodes.empty()) {
        // ORIGINAL-BUG: 0x93c8be wraps (mTotalVisibleRows - 1) to 0xffffffff and indexes mVisibleNodes out of bounds;
        // guarded here to avoid C++ UB / OOB access on an empty tree.
        return true;
    }
    uint32_t clamped = targetRow < 0 ? 0u : static_cast<uint32_t>(targetRow);
    if (clamped >= mVisibleNodes.size()) {
        clamped = static_cast<uint32_t>(mVisibleNodes.size()) - 1;
    }
    SetNodeSelected(mVisibleNodes[clamped]->mId, 1);
    return true;
}

namespace {
cRZStopwatch &ClickStopwatch()
{
    static cRZStopwatch sTimer(4);
    return sTimer;
}
uint32_t gLastClickTime = 0;
uint32_t gLastClickNodeId = 0;
cGZRect gLastClickRect{0, 0, 0, 0};
} // namespace

void cGZWinTreeView::ResetClickStateForTests()
{
    ClickStopwatch().Construct(4);
    gLastClickTime = 0;
    gLastClickNodeId = 0;
    gLastClickRect = {0, 0, 0, 0};
}

bool cGZWinTreeView::OnMouseDown(int32_t x, int32_t y, uint32_t /*keys*/)
{
    cRZStopwatch &sClickStopwatch = ClickStopwatch();
    uint32_t &sLastClickTime = gLastClickTime;
    uint32_t &sLastClickNodeId = gLastClickNodeId;
    cGZRect &sLastClickRect = gLastClickRect;

    bool ctrlDown = cRZKeyboard::AsyncKeyDown(kKeyControl);
    bool shiftDown = cRZKeyboard::AsyncKeyDown(kKeyShift);
    bool isDoubleClick = false;

    TreeNode *node = HitTestNode(x, y);
    if (!node) {
        return false;
    }
    EnsureNodeVisible(node->mId);

    if (sLastClickTime == 0) {
        sClickStopwatch.Restart();
        sLastClickNodeId = node->mId;
        sLastClickTime = 1;
    } else {
        if (sLastClickNodeId == node->mId) {
            cIGZWinCtrlMgr *ctrlMgr = CtrlMgr();
            uint32_t elapsed = sClickStopwatch.Elapsed() - sLastClickTime;
            if (elapsed < ctrlMgr->GetUnidentifiedD4()) {
                isDoubleClick = true;
            }
        }
        sLastClickNodeId = node->mId;
        sLastClickTime = sClickStopwatch.Elapsed();
    }

    int32_t bufX = x + (mScrollX - mMarginX);
    int32_t bufY = y - mMarginY;

    if (node->mHasBoxRect && RectContainsInclusive(node->mBoxRect, bufX, bufY)) {
        sLastClickRect = node->mBoxRect;
        bool wasExpanded = node->mExpanded;
        node->mExpanded = !wasExpanded;
        if (wasExpanded) {
            DeselectSubtree(node, false, true);
            mSelectionDirty = true;
        }
        mLayoutDirty = true;
        Invalidate();
        uint32_t msg = node->mExpanded ? kNotifyNodeExpanded : kNotifyNodeCollapsed;
        SendWindowMessage(FocusFallback(), msg, GetID(), node->mId, 0);
        SendWindowMessage(FocusFallback(), kNotifyNodeClicked, node->mId, 0, 0);
        return true;
    }

    const cGZRect *hitRect = nullptr;
    if (node->mHasIconRect && RectContainsInclusive(node->mIconRect, bufX, bufY)) {
        hitRect = &node->mIconRect;
    } else if (node->mHasTextRect && RectContainsInclusive(node->mTextRect, bufX, bufY)) {
        hitRect = &node->mTextRect;
    }

    if (hitRect) {
        bool handledDoubleClick = false;
        if (isDoubleClick && sLastClickRect == *hitRect) {
            SendWindowMessage(FocusFallback(), kNotifyNodeActivated, GetID(), node->mId, 0);
            if (node->mHasBoxRect || node->mIsRoot) {
                bool wasExpanded = node->mExpanded;
                node->mExpanded = !wasExpanded;
                if (wasExpanded) {
                    DeselectSubtree(node, false, true);
                    mSelectionDirty = true;
                }
                mLayoutDirty = true;
                Invalidate();
                uint32_t msg = node->mExpanded ? kNotifyNodeExpanded : kNotifyNodeCollapsed;
                SendWindowMessage(FocusFallback(), msg, GetID(), node->mId, 0);
                handledDoubleClick = true;
            }
        } else {
            sLastClickRect = *hitRect;
        }

        if (!handledDoubleClick) {
            if (IsFlagSet(kFlagMultiSelect)) {
                if (ctrlDown) {
                    if (node->mSelected) {
                        DeselectNode(node->mId);
                    } else {
                        SetNodeSelected(node->mId, 0);
                    }
                } else if (shiftDown) {
                    uint32_t firstSel = kInvalidNodeId;
                    uint32_t lastSel = kInvalidNodeId;
                    uint32_t rangeStart = kInvalidNodeId;
                    uint32_t rangeEnd = kInvalidNodeId;
                    for (TreeNode *vis : mVisibleNodes) {
                        if (vis->mSelected) {
                            if (firstSel == kInvalidNodeId) {
                                firstSel = vis->mId;
                            }
                            lastSel = vis->mId;
                        }
                    }
                    if (firstSel != kInvalidNodeId && lastSel != kInvalidNodeId) {
                        TreeNode *firstNode = FindNode(firstSel);
                        if (node->mVisibleRow < firstNode->mVisibleRow) {
                            rangeStart = node->mId;
                            rangeEnd = lastSel;
                        } else {
                            rangeStart = firstSel;
                            rangeEnd = node->mId;
                        }
                    }
                    ClearSelection();
                    if (rangeStart != kInvalidNodeId && rangeEnd != kInvalidNodeId) {
                        bool inRange = false;
                        SelectRangeRecursive(this, 0, rangeStart, rangeEnd, &inRange);
                    } else {
                        SetNodeSelected(node->mId, 1);
                    }
                } else {
                    SetNodeSelected(node->mId, 1);
                }
            } else {
                SetNodeSelected(node->mId, 1);
            }
        }
    }

    SendWindowMessage(FocusFallback(), kNotifyNodeClicked, node->mId, 0, 0);
    return true;
}

bool cGZWinTreeView::OnMouseDownR(int32_t x, int32_t y, uint32_t /*keys*/)
{
    TreeNode *node = HitTestNode(x, y);
    if (!node) {
        return false;
    }
    EnsureNodeVisible(node->mId);
    int32_t bufX = x + (mScrollX - mMarginX);
    int32_t bufY = y - mMarginY;
    if ((node->mHasIconRect && RectContainsInclusive(node->mIconRect, bufX, bufY)) ||
        (node->mHasTextRect && RectContainsInclusive(node->mTextRect, bufX, bufY))) {
        SetNodeSelected(node->mId, 1);
        SendWindowMessage(FocusFallback(), kNotifyNodeRightClicked, node->mId, 0, 0);
        SendWindowMessage(FocusFallback(), kNotifyNodeClicked, node->mId, 0, 0);
    }
    return true;
}

bool cGZWinTreeView::OnMouseMove(int32_t x, int32_t y, uint32_t keys)
{
    if (mSelectedNodes.empty() || (keys & kMouseLeftButtonFlag) == 0) {
        return true;
    }
    TreeNode *hit = HitTestNode(x, y);
    if (hit && hit->mSelected) {
        return true;
    }

    uint8_t allowDrag = 0;
    cGZMessage queryMsg{};
    queryMsg.mId = kNotifyQueryDrag;
    queryMsg.mData1 = GetID();
    queryMsg.mObject = &allowDrag;
    queryMsg.mData3 = 0;
    if (!FocusFallback()->DoMessage(&queryMsg) || allowDrag == 0) {
        return true;
    }

    int32_t minLeft = 0;
    int32_t maxRight = 0;
    int32_t totalHeight = 0;
    for (TreeNode *sel : mSelectedNodes) {
        cGZRect bounds{0, 0, 0, 0};
        if (sel->mHasBoxRect) {
            bounds = sel->mBoxRect;
        }
        if (sel->mHasIconRect) {
            if (!IsRectEmpty(bounds)) {
                UnionRectInto(bounds, bounds, sel->mIconRect);
            } else {
                bounds = sel->mIconRect;
            }
        }
        if (sel->mHasTextRect) {
            if (!IsRectEmpty(bounds)) {
                UnionRectInto(bounds, bounds, sel->mTextRect);
            } else {
                bounds = sel->mTextRect;
            }
        }
        if (bounds.left < minLeft) {
            minLeft = bounds.left;
        }
        if (maxRight < bounds.right) {
            maxRight = bounds.right;
        }
        totalHeight += static_cast<int32_t>(mRowHeight);
    }

    ifaces::cIGZGraphicSystem *gfx = GetGraphicSystem();
    cIGZBuffer *dragBuffer = nullptr;
    if (!gfx->CreateBuffer(&dragBuffer)) {
        return true;
    }

    if (dragBuffer->Init(static_cast<uint32_t>(maxRight - minLeft), static_cast<uint32_t>(totalHeight), 1,
                         ColorFormatBits(1))) {
        if (dragBuffer->Lock(kLockFill)) {
            dragBuffer->Fill(0xffffffffu, nullptr);
            dragBuffer->Unlock(kLockFill);
        }

        std::vector<TreeNode *> draggedNodes(mSelectedNodes);
        ClearSelection();

        int32_t drawY = 0;
        for (TreeNode *node : draggedNodes) {
            DrawNode(dragBuffer, node, 0, drawY);
            drawY += static_cast<int32_t>(mRowHeight);
        }

        cGZWinTreeViewDrag *dragWin = new cGZWinTreeViewDrag(this, &draggedNodes, dragBuffer, 0, 0);
        dragWin->AddRef();

        ifaces::cIGZWinMgr *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetWinMgr());
        winMgr->DoModal(dragWin);
        dragWin->Teardown();
        dragWin->Release();
        dragWin = nullptr;

        if (!mSelectedNodes.empty()) {
            uint32_t targetId = mSelectedNodes.front()->mId;
            uint32_t dropParentId = targetId;
            uint32_t dropAfterId = static_cast<uint32_t>(kPosFirst);
            if (mDragInsertAbove) {
                dropParentId = GetNodeParent(targetId);
                TreeNode *targetNode = FindNode(targetId);
                TreeNode *parentNode = FindNode(dropParentId);
                dropAfterId = targetId;
                if (targetNode && parentNode) {
                    auto it = std::find(parentNode->mChildren.begin(), parentNode->mChildren.end(), targetNode);
                    if (it == parentNode->mChildren.begin() || it == parentNode->mChildren.end()) {
                        dropAfterId = static_cast<uint32_t>(kPosFirst);
                    } else {
                        dropAfterId = (*std::prev(it))->mId;
                    }
                }
            }
            ClearSelection();
            for (TreeNode *node : draggedNodes) {
                SetNodeSelected(node->mId, 0);
            }
            SendWindowMessage(FocusFallback(), kNotifyDragDropped, GetID(), dropParentId, dropAfterId);
        }

        mDragInsertAbove = false;
        Invalidate();
        dragBuffer->Shutdown();
    }

    dragBuffer->Release();
    return true;
}

bool cGZWinTreeView::OnMouseWheel(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/, int32_t delta)
{
    if (mVScrollbar) {
        if (delta < 0) {
            if (mFullVisibleRows + mFirstVisibleRow < mTotalVisibleRows) {
                mVScrollbar->SetValue(static_cast<int32_t>(mFirstVisibleRow + 1));
            }
        } else {
            if (mFirstVisibleRow != 0) {
                mVScrollbar->SetValue(static_cast<int32_t>(mFirstVisibleRow - 1));
            }
        }
    }
    return true;
}

// ---- cGZWinTreeView internal helpers --------------------------------------------------------------------------------

void cGZWinTreeView::EnsureInitialized()
{
    if (mInitialized) {
        return;
    }
    mInitialized = true;
    if (mBgColor == kUnsetColor) {
        mBgColor = 0xffffffffu;
    }
    if (mDefaultColors[0] == kUnsetColor) {
        mDefaultColors[0] = ConvertRGBToNative(0, 0, 0);
    }
    if (mDefaultColors[1] == kUnsetColor) {
        mDefaultColors[1] = ConvertRGBToNative(255, 255, 255);
    }
    if (mDefaultColors[2] == kUnsetColor) {
        mDefaultColors[2] = ConvertRGBToNative(255, 255, 255);
    }
    if (mDefaultColors[3] == kUnsetColor) {
        mDefaultColors[3] = ConvertRGBToNative(0, 0, 0);
    }
    if (!mDefaultFont) {
        cIGZWinCtrlMgr *ctrlMgr = CtrlMgr();
        mDefaultFont = static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId));
        if (mDefaultFont) {
            mDefaultFont->AddRef();
        }
    }
    InitDefaultImages();
    if (!mRootNode) {
        EnsureRootNode();
    }
    if (!mTreeBuffer) {
        ifaces::cIGZGraphicSystem *gfx = GetGraphicSystem();
        if (gfx && gfx->CreateBuffer(&mTreeBuffer)) {
            if (!mTreeBuffer->Init(1, 1, 1, ColorFormatBits(1))) {
                mTreeBuffer->Release();
                mTreeBuffer = nullptr;
            }
        }
    }
}

void cGZWinTreeView::InitDefaultImages()
{
    ifaces::cIGZGraphicSystem *gfx = GetGraphicSystem();
    if (!gfx) {
        return;
    }
    cIGZWinCtrlMgr *ctrlMgr = CtrlMgr();
    if (!ctrlMgr) {
        return;
    }

    uint32_t blueColor = ConvertRGBToNative(0, 0, 0x96);
    uint32_t redColor = ConvertRGBToNative(0xdc, 0, 0);
    uint32_t transparentColor = ctrlMgr->GetColor(kTransparentColorId);

    // Default image 0: solid blue square.
    if (mImages.empty() || !mImages[0].mImage) {
        cIGZBuffer *buf = nullptr;
        if (gfx->CreateBuffer(&buf)) {
            if (buf->Init(mDefaultIconSize, mDefaultIconSize, 1, ColorFormatBits(1))) {
                if (buf->Lock(kLockFill)) {
                    buf->Fill(blueColor, nullptr);
                    buf->Unlock(kLockFill);
                }
            }
            // cIGZWinTreeView stores cIGZBuffer* image surfaces in mImages (slots 9/10 GetWidth/GetHeight match
            // cIGZLegacyImage); cast only at the cIGZWinTreeView interface boundary, matching 0x93daf4.
            cGZRect emptyRect{0, 0, 0, 0};
            SetDefaultImage(0, reinterpret_cast<cIGZLegacyImage *>(buf), &emptyRect);
            buf->Release();
        }
    }

    // Default image 1: solid red square.
    if (mImages.size() < 2 || !mImages[1].mImage) {
        cIGZBuffer *buf = nullptr;
        if (gfx->CreateBuffer(&buf)) {
            if (buf->Init(mDefaultIconSize, mDefaultIconSize, 1, ColorFormatBits(1))) {
                if (buf->Lock(kLockFill)) {
                    buf->Fill(redColor, nullptr);
                    buf->Unlock(kLockFill);
                }
            }
            cGZRect emptyRect{0, 0, 0, 0};
            SetDefaultImage(1, reinterpret_cast<cIGZLegacyImage *>(buf), &emptyRect);
            buf->Release();
        }
    }

    // Default image 2: blue triangle on transparent background.
    if (mImages.size() < 3 || !mImages[2].mImage) {
        cIGZBuffer *buf = nullptr;
        if (gfx->CreateBuffer(&buf)) {
            if (buf->Init(mDefaultIconSize, mDefaultIconSize, 1, ColorFormatBits(1))) {
                buf->SetTransparency(transparentColor);
                if (buf->Lock(kLockFill)) {
                    buf->Fill(transparentColor, nullptr);
                    buf->Unlock(kLockFill);
                }
                float sz = static_cast<float>(mDefaultIconSize);
                FillTriangle(buf, 0.0f, 0.0f, sz * 0.5f, sz, sz, 0.0f, blueColor);
            }
            cGZRect emptyRect{0, 0, 0, 0};
            SetDefaultImage(2, reinterpret_cast<cIGZLegacyImage *>(buf), &emptyRect);
            buf->Release();
        }
    }

    // Default image 3: red triangle on transparent background.
    if (mImages.size() < 4 || !mImages[3].mImage) {
        cIGZBuffer *buf = nullptr;
        if (gfx->CreateBuffer(&buf)) {
            if (buf->Init(mDefaultIconSize, mDefaultIconSize, 1, ColorFormatBits(1))) {
                buf->SetTransparency(transparentColor);
                if (buf->Lock(kLockFill)) {
                    buf->Fill(transparentColor, nullptr);
                    buf->Unlock(kLockFill);
                }
                float sz = static_cast<float>(mDefaultIconSize);
                FillTriangle(buf, 0.0f, 0.0f, sz * 0.5f, sz, sz, 0.0f, redColor);
            }
            cGZRect emptyRect{0, 0, 0, 0};
            SetDefaultImage(3, reinterpret_cast<cIGZLegacyImage *>(buf), &emptyRect);
            buf->Release();
        }
    }
}

void cGZWinTreeView::EnsureRootNode()
{
    if (mRootNode) {
        return;
    }
    TreeNode *root = new TreeNode();
    root->mId = 0;
    root->mExpanded = true;
    root->mIsRoot = true;
    root->mSelected = false;
    root->mParent = nullptr;
    root->mData = 0;
    root->mPendingDelete = false;
    root->mImageExpanded = 2;
    root->mImageExpandedSelected = 3;
    root->mImageNormal = 0;
    root->mImageSelected = 1;
    root->mFont = mDefaultFont;
    root->mColorNormalFg = mDefaultColors[0];
    root->mColorSelectedFg = mDefaultColors[2];
    root->mColorNormalBg = mDefaultColors[1];
    root->mColorSelectedBg = mDefaultColors[3];

    uint32_t rootId = mNextNodeId++;
    mRootNode = root;
    mNodes[rootId] = root;
}

void cGZWinTreeView::LayoutNodes(TreeNode *node, uint32_t *rowIndex, uint32_t depth, uint32_t *maxWidth)
{
    if (!node) {
        return;
    }
    if (!node->mIsRoot || IsFlagSet(kFlagRoot)) {
        node->mVisibleRow = *rowIndex;
        node->mInVisibleList = true;
        mVisibleNodes.push_back(node);
    }

    uint32_t iconBoxPad = 0;
    if (IsFlagSet(kFlagNodeIcons) && mMaxIconWidth > mMinMaxBoxSize) {
        iconBoxPad = (mMaxIconWidth - mMinMaxBoxSize) >> 1;
    }

    uint32_t x = 0;
    if (node->mIsRoot) {
        if (!IsFlagSet(kFlagRoot)) {
            for (TreeNode *child : node->mChildren) {
                LayoutNodes(child, rowIndex, depth, maxWidth);
            }
            return;
        }
    } else {
        uint32_t step = mMinMaxBoxSize + mIconGutter + iconBoxPad;
        x = step * depth + step;
    }

    uint32_t textX = x + mMaxIconWidth + mIconGutter;
    uint32_t textW = node->mFont->GetWidth(node->mText.mString.c_str(), node->mText.mString.size());
    uint32_t totalW = textX + textW + kTextPaddingX;
    if (totalW > *maxWidth) {
        *maxWidth = totalW;
    }

    ++(*rowIndex);
    if (node->mExpanded) {
        uint32_t nextDepth = node->mIsRoot ? depth : depth + 1;
        for (TreeNode *child : node->mChildren) {
            LayoutNodes(child, rowIndex, nextDepth, maxWidth);
        }
    }
}

void cGZWinTreeView::UpdateScrollbarVisibility()
{
    mHasHScroll = false;
    mHasVScroll = false;

    int32_t winW = mLocalArea[2] - mLocalArea[0];
    int32_t bufW = static_cast<int32_t>(mTreeBuffer->GetWidth());
    int32_t hOverflow = mMarginX * 2 - winW + bufW;

    int32_t innerH = (mLocalArea[3] - mLocalArea[1]) - mMarginY * 2;
    int32_t fitRows = static_cast<int32_t>(
        std::floor(static_cast<double>(static_cast<float>(static_cast<uint32_t>(innerH)) /
                                       static_cast<float>(mRowHeight))));
    int32_t vOverflow = static_cast<int32_t>(mTotalVisibleRows) - fitRows;

    if (hOverflow > 0) {
        EnsureHScrollbar();
        mHasHScroll = true;
    }
    if (vOverflow > 0) {
        EnsureVScrollbar();
        mHasVScroll = true;
    }

    if (!mHasHScroll) {
        if (!mHasVScroll || hOverflow + mScrollbarSize <= 0) {
            RemoveHScrollbar();
        } else {
            mHasHScroll = true;
            EnsureHScrollbar();
        }
    } else if (!mHasVScroll) {
        int32_t extraRows = static_cast<int32_t>(
            std::ceil(static_cast<double>(static_cast<float>(static_cast<uint32_t>(mScrollbarSize)) /
                                          static_cast<float>(mRowHeight))));
        if (vOverflow + extraRows > 0) {
            mHasVScroll = true;
        }
        EnsureHScrollbar();
    } else {
        EnsureHScrollbar();
    }

    if (!mHasVScroll) {
        RemoveVScrollbar();
    } else {
        EnsureVScrollbar();
    }

    LayoutScrollbars();
}

void cGZWinTreeView::UpdateScrollbarRanges()
{
    if (mHasHScroll) {
        int32_t winW = mLocalArea[2] - mLocalArea[0];
        int32_t bufW = static_cast<int32_t>(mTreeBuffer->GetWidth());
        int32_t maxH = mMarginX * 2 - winW + bufW;
        if (mHasVScroll) {
            maxH += mScrollbarSize;
        }
        int32_t curMin = 0;
        int32_t curMax = 0;
        mHScrollbar->GetRange(&curMin, &curMax);
        if (curMax != maxH) {
            mHScrollbar->SetRange(0, maxH);
            mHScrollbar->SetLinePageCount(maxH, maxH);
            if (mHScrollbar->GetValue() > maxH) {
                mHScrollbar->SetValue(maxH);
            }
        }
    }

    if (mHasVScroll) {
        uint32_t innerH = static_cast<uint32_t>((mLocalArea[3] - mLocalArea[1]) - mMarginY * 2);
        uint32_t fitRows = innerH / mRowHeight;
        int32_t maxV = static_cast<int32_t>(mTotalVisibleRows - fitRows);
        if (mHasHScroll) {
            int32_t extraRows = static_cast<int32_t>(
                std::ceil(static_cast<double>(static_cast<float>(static_cast<uint32_t>(mScrollbarSize)) /
                                              static_cast<float>(mRowHeight))));
            maxV += extraRows;
        }
        int32_t curMin = 0;
        int32_t curMax = 0;
        mVScrollbar->GetRange(&curMin, &curMax);
        if (curMax != maxV) {
            mVScrollbar->SetRange(0, maxV);
            int32_t pageCount = fitRows != 0
                                    ? static_cast<int32_t>((mTotalVisibleRows + fitRows - 1) / fitRows)
                                    : maxV;
            mVScrollbar->SetLinePageCount(maxV, pageCount);
            if (mVScrollbar->GetValue() > maxV) {
                mVScrollbar->SetValue(maxV);
            }
        }
    }
}

void cGZWinTreeView::EnsureHScrollbar()
{
    if (HasChildWithID(kHScrollId)) {
        return;
    }
    cIGZWinCtrlMgr *ctrlMgr = CtrlMgr();
    if (!ctrlMgr) {
        return;
    }
    mHScrollbar = static_cast<cIGZWinScrollbar *>(
        ctrlMgr->CreateScrollbar(kHScrollId, cIGZWinScrollbar::kHorizontal, 0, 0, 0));
    if (!mHScrollbar) {
        return;
    }
    int32_t imgRect[4]{};
    cIGZLegacyImage *img = nullptr;
    int32_t flag = 0;
    ifaces::cIGZWin *sbWin = static_cast<ifaces::cIGZWin *>(mHScrollbar->GetWindow());
    if (mHScrollbar->GetImage(imgRect, &img, &flag)) {
        mScrollbarSize = sbWin->GetHeight();
    } else {
        mScrollbarSize = kDefaultScrollbarThickness;
        sbWin->SetHeight(mScrollbarSize);
    }
    InsertChild(static_cast<ifaces::cIGZWin *>(mHScrollbar->GetWindow()));
}

void cGZWinTreeView::EnsureVScrollbar()
{
    if (HasChildWithID(kVScrollId)) {
        return;
    }
    cIGZWinCtrlMgr *ctrlMgr = CtrlMgr();
    if (!ctrlMgr) {
        return;
    }
    mVScrollbar = static_cast<cIGZWinScrollbar *>(
        ctrlMgr->CreateScrollbar(kVScrollId, cIGZWinScrollbar::kVertical, 0, 0, 0));
    if (!mVScrollbar) {
        return;
    }
    int32_t imgRect[4]{};
    cIGZLegacyImage *img = nullptr;
    int32_t flag = 0;
    ifaces::cIGZWin *sbWin = static_cast<ifaces::cIGZWin *>(mVScrollbar->GetWindow());
    if (mVScrollbar->GetImage(imgRect, &img, &flag)) {
        mScrollbarSize = sbWin->GetWidth();
    } else {
        mScrollbarSize = kDefaultScrollbarThickness;
        sbWin->SetWidth(mScrollbarSize);
    }
    InsertChild(static_cast<ifaces::cIGZWin *>(mVScrollbar->GetWindow()));
}

void cGZWinTreeView::RemoveHScrollbar()
{
    if (mHScrollbar) {
        DestroyWindow(static_cast<ifaces::cIGZWin *>(mHScrollbar->GetWindow()));
        mHScrollbar->Release();
        mHScrollbar = nullptr;
    }
}

void cGZWinTreeView::RemoveVScrollbar()
{
    if (mVScrollbar) {
        DestroyWindow(static_cast<ifaces::cIGZWin *>(mVScrollbar->GetWindow()));
        mVScrollbar->Release();
        mVScrollbar = nullptr;
    }
}

void cGZWinTreeView::LayoutScrollbars()
{
    if (mVScrollbar) {
        ifaces::cIGZWin *vWin = static_cast<ifaces::cIGZWin *>(mVScrollbar->GetWindow());
        int32_t bottom = mHasHScroll ? (mLocalArea[3] - mScrollbarSize) : mLocalArea[3];
        vWin->SetHeight(bottom - mLocalArea[1]);
        vWin = static_cast<ifaces::cIGZWin *>(mVScrollbar->GetWindow());
        vWin->MoveTo((mLocalArea[2] - mScrollbarSize) - mLocalArea[0], 0);
    }
    if (mHScrollbar) {
        ifaces::cIGZWin *hWin = static_cast<ifaces::cIGZWin *>(mHScrollbar->GetWindow());
        int32_t right = mHasVScroll ? (mLocalArea[2] - mScrollbarSize) : mLocalArea[2];
        hWin->SetWidth(right - mLocalArea[0]);
        hWin = static_cast<ifaces::cIGZWin *>(mHScrollbar->GetWindow());
        hWin->MoveTo(0, (mLocalArea[3] - mLocalArea[1]) - mScrollbarSize);
    }
}

void cGZWinTreeView::UpdateLayout()
{
    mVisibleNodes.clear();
    for (auto &kv : mNodes) {
        kv.second->mInVisibleList = false;
    }

    uint32_t maxWidth = 0;
    mTotalVisibleRows = 0;
    LayoutNodes(mRootNode, &mTotalVisibleRows, 0, &maxWidth);

    uint32_t localH = static_cast<uint32_t>(mLocalArea[3] - mLocalArea[1]);
    uint32_t contentH = mTotalVisibleRows * mRowHeight;
    uint32_t targetH = (contentH <= localH) ? contentH : (localH + mRowHeight);

    if (maxWidth != mTreeBuffer->GetWidth() || targetH != mTreeBuffer->GetHeight()) {
        mTreeBuffer->Uninitialize();
        if (mTotalVisibleRows == 0) {
            mTreeBuffer->Init(1, 1, 1, ColorFormatBits(1));
        } else {
            mTreeBuffer->Init(maxWidth, targetH, 1, ColorFormatBits(1));
        }
    }

    UpdateScrollbarVisibility();
    UpdateScrollbarRanges();

    if (!mHasHScroll) {
        mScrollX = 0;
    }
    int32_t vScrollReserve = 0;
    if (!mHasVScroll) {
        mFirstVisibleRow = 0;
        mLastVisibleRow = mTotalVisibleRows - 1;
    } else {
        vScrollReserve = mScrollbarSize;
    }

    uint32_t viewW = static_cast<uint32_t>(
        (mLocalArea[2] - mLocalArea[0]) - mMarginX * 2 - vScrollReserve);
    int32_t hScrollReserve = mHasHScroll ? mScrollbarSize : 0;
    uint32_t viewH = static_cast<uint32_t>(
        (mLocalArea[3] - mLocalArea[1]) - mMarginY * 2 - hScrollReserve);

    if (mTreeBuffer->GetWidth() <= viewW) {
        viewW = mTreeBuffer->GetWidth();
    }
    if (mTreeBuffer->GetHeight() <= viewH) {
        viewH = mTreeBuffer->GetHeight();
    }

    int32_t dstLeft = mLocalArea[0] + mMarginX;
    int32_t dstTop = mLocalArea[1] + mMarginY;
    mSrcViewportRect = {0, 0, static_cast<int32_t>(viewW), static_cast<int32_t>(viewH)};
    mDstViewportRect = {dstLeft, dstTop, dstLeft + static_cast<int32_t>(viewW), dstTop + static_cast<int32_t>(viewH)};

    mFullVisibleRows = viewH / mRowHeight;
    mVisibleRowCapacity = static_cast<uint32_t>(
        std::ceil(static_cast<double>(static_cast<float>(viewH) / static_cast<float>(mRowHeight))));

    mLastVisibleRow = mFirstVisibleRow + mVisibleRowCapacity - 1;
    if (mLastVisibleRow - mFirstVisibleRow < mVisibleRowCapacity - 1) {
        mFirstVisibleRow = mTotalVisibleRows - mVisibleRowCapacity - 1;
        mLastVisibleRow = mFirstVisibleRow + mVisibleRowCapacity - 1;
        if (mVScrollbar) {
            mVScrollbar->SetValue(static_cast<int32_t>(mFirstVisibleRow));
        }
    }

    mLayoutDirty = false;
}

void cGZWinTreeView::DrawNode(cIGZBuffer *buffer, TreeNode *node, int32_t x, int32_t y)
{
    if (IsFlagSet(kFlagNodeIcons)) {
        uint32_t imgIndex = kInvalidImageId;
        if (node->mExpanded && node->mChildCount != 0) {
            if (node->mImageExpanded != kInvalidImageId) {
                imgIndex = node->mImageExpanded;
            }
            if (node->mSelected && node->mImageExpandedSelected != kInvalidImageId) {
                imgIndex = node->mImageExpandedSelected;
            }
        } else {
            if (node->mImageNormal != kInvalidImageId) {
                imgIndex = node->mImageNormal;
            }
            if (node->mSelected && node->mImageSelected != kInvalidImageId) {
                imgIndex = node->mImageSelected;
            }
        }
        if (imgIndex != kInvalidImageId && imgIndex < mImages.size()) {
            // ORIGINAL-BUG: 0x93bb53 indexes mImages[imgIndex] without bounds-checking imgIndex; guarded here against OOB UB.
            const ImageEntry &entry = mImages[imgIndex];
            cGZRect srcRect = entry.mRect;
            if (buffer->Lock(kLockBlt)) {
                int32_t iconW = srcRect.right - srcRect.left;
                int32_t iconH = srcRect.bottom - srcRect.top;
                int32_t dstLeft = x + static_cast<int32_t>((mMaxIconWidth - static_cast<uint32_t>(iconW)) >> 1);
                int32_t dstTop = y + static_cast<int32_t>((mRowHeight - static_cast<uint32_t>(iconH)) >> 1);
                cGZRect dstRect{dstLeft, dstTop, dstLeft + iconW, dstTop + iconH};
                // 0x93bb53: mImages entries are cIGZBuffer* surfaces passed directly to Blt.
                cIGZBuffer *iconBuffer = reinterpret_cast<cIGZBuffer *>(entry.mImage);
                buffer->Blt(iconBuffer, &srcRect, &dstRect, nullptr);
                buffer->Unlock(kLockBlt);
                node->mHasIconRect = true;
                node->mIconRect = dstRect;
            }
        }
    }

    int32_t textLeft = x + static_cast<int32_t>(mMaxIconWidth + mIconGutter);
    int32_t textTop = y;
    const char *strPtr = node->mText.mString.c_str();
    uint32_t strLen = node->mText.mString.size();
    int32_t textW = static_cast<int32_t>(node->mFont->GetWidth(strPtr, strLen));
    cGZRect textRect{textLeft, textTop, textLeft + textW + kTextPaddingX, textTop + static_cast<int32_t>(mRowHeight)};

    uint32_t fgColor = node->mColorNormalFg;
    uint32_t bgColor = node->mColorNormalBg;
    if (node->mSelected) {
        if (buffer->Lock(kLockFill)) {
            cGZRect fillRect = textRect;
            if (mDragInsertAbove) {
                uint8_t r0 = 0, g0 = 0, b0 = 0;
                uint8_t r1 = 0, g1 = 0, b1 = 0;
                buffer->ConvertNativeValueToRGB(mDefaultColors[1], &r0, &g0, &b0);
                buffer->ConvertNativeValueToRGB(mDefaultColors[3], &r1, &g1, &b1);
                uint32_t blendColor = buffer->ConvertRGBValueToNative(
                    static_cast<uint8_t>((static_cast<uint32_t>(r0) + r1) >> 1),
                    static_cast<uint8_t>((static_cast<uint32_t>(g0) + g1) >> 1),
                    static_cast<uint8_t>((static_cast<uint32_t>(b0) + b1) >> 1));
                buffer->Fill(blendColor, &textRect);
                fillRect.bottom = (fillRect.bottom + fillRect.top * 3 + 2) >> 2;
                fillRect.left = buffer->GetBoundsPtr()->left;
                fillRect.right = buffer->GetBoundsPtr()->right;
                buffer->Fill(mDefaultColors[3], &fillRect);
            } else {
                buffer->Fill(mDefaultColors[3], &textRect);
            }
            buffer->Unlock(kLockFill);
        }
        fgColor = node->mColorSelectedFg;
        bgColor = node->mColorSelectedBg;
    }

    node->mFont->DrawText(buffer, textLeft + kTextPaddingX, textTop + kTextPaddingY, strPtr, strLen, fgColor, bgColor,
                          nullptr, nullptr);
    if (buffer == mTreeBuffer) {
        node->mHasTextRect = true;
        node->mTextRect = textRect;
    }
}

void cGZWinTreeView::DrawTreeRecursive(TreeNode *node, uint32_t *rowIndex, uint32_t depth,
                                       std::vector<bool> *branchMask, bool isLastChild)
{
    if (!node) {
        return;
    }
    node->mHasBoxRect = false;
    node->mHasTextRect = false;
    node->mHasIconRect = false;

    uint32_t iconBoxPad = 0;
    if (IsFlagSet(kFlagNodeIcons)) {
        // 0x93be7e: unchecked unsigned subtraction; after InitDefaultImages mMaxIconWidth >= mDefaultIconSize >= mMinMaxBoxSize.
        iconBoxPad = (mMaxIconWidth - mMinMaxBoxSize) >> 1;
    }

    int32_t x = 0;
    int32_t rowY = 0;
    int32_t contentOffset = 0;

    if (node->mIsRoot) {
        if (!IsFlagSet(kFlagRoot)) {
            uint32_t remaining = node->mChildCount;
            for (TreeNode *child : node->mChildren) {
                bool childIsLast = (remaining == 1);
                branchMask->push_back(!childIsLast);
                DrawTreeRecursive(child, rowIndex, depth, branchMask, childIsLast);
                branchMask->pop_back();
                --remaining;
            }
            return;
        }
    } else {
        uint32_t step = mMinMaxBoxSize + mIconGutter + iconBoxPad;
        x = static_cast<int32_t>(step * depth + iconBoxPad);
        rowY = static_cast<int32_t>((*rowIndex - mFirstVisibleRow) * mRowHeight);

        if (*rowIndex >= mFirstVisibleRow) {
            if (IsFlagSet(kFlagTreeLines)) {
                for (uint32_t i = 0; i < branchMask->size(); ++i) {
                    if ((*branchMask)[i] && i != depth) {
                        int32_t lineX = static_cast<int32_t>(step * i + iconBoxPad + (mMinMaxBoxSize >> 1));
                        if (mTreeBuffer->Lock(kLockLine)) {
                            mTreeBuffer->DrawLine(lineX, rowY, lineX, rowY + static_cast<int32_t>(mRowHeight),
                                                  mLineColor, static_cast<int32_t>(mLineThickness));
                            mTreeBuffer->Unlock(kLockLine);
                        }
                    }
                }

                int32_t boxTop = rowY + static_cast<int32_t>((mRowHeight - mMinMaxBoxSize) >> 1);
                if (node->mChildCount != 0) {
                    if (mTreeBuffer->Lock(kLockRectOutline)) {
                        cGZRect boxRect{x, boxTop, x + static_cast<int32_t>(mMinMaxBoxSize),
                                        boxTop + static_cast<int32_t>(mMinMaxBoxSize)};
                        GZWinDrawBufferRectOutline(mTreeBuffer, &boxRect, mLineColor,
                                                   static_cast<int32_t>(mLineThickness));
                        mTreeBuffer->Unlock(kLockRectOutline);
                        node->mHasBoxRect = true;
                        node->mBoxRect = boxRect;
                    }
                    uint32_t half = mMinMaxBoxSize >> 1;
                    uint32_t barLen = half;
                    if ((mMinMaxBoxSize & 1) == 0) {
                        if ((half & 1) == 0) {
                            barLen = half - 1;
                        }
                    } else {
                        if ((half & 1) != 0) {
                            barLen = half - 1;
                        }
                    }
                    uint32_t pad = (mMinMaxBoxSize - barLen) >> 1;
                    uint32_t barEnd = pad + barLen;

                    if (mTreeBuffer->Lock(kLockLine)) {
                        int32_t midY = boxTop + static_cast<int32_t>(half);
                        mTreeBuffer->DrawLine(x + static_cast<int32_t>(pad), midY,
                                              x + static_cast<int32_t>(barEnd), midY,
                                              mLineColor, static_cast<int32_t>(mLineThickness));
                        mTreeBuffer->Unlock(kLockLine);
                    }
                    if (!node->mExpanded && mTreeBuffer->Lock(kLockLine)) {
                        int32_t midX = x + static_cast<int32_t>(half);
                        mTreeBuffer->DrawLine(midX, boxTop + static_cast<int32_t>(pad),
                                              midX, boxTop + static_cast<int32_t>(barEnd),
                                              mLineColor, static_cast<int32_t>(mLineThickness));
                        mTreeBuffer->Unlock(kLockLine);
                    }
                } else {
                    uint32_t half = mMinMaxBoxSize >> 1;
                    if (mTreeBuffer->Lock(kLockLine)) {
                        int32_t midX = x + static_cast<int32_t>(half);
                        int32_t midY = boxTop + static_cast<int32_t>(half);
                        int32_t boxRight = x + static_cast<int32_t>(mMinMaxBoxSize);
                        int32_t boxBottom = boxTop + static_cast<int32_t>(mMinMaxBoxSize);

                        mTreeBuffer->DrawLine(midX, midY, boxRight, midY,
                                              mLineColor, static_cast<int32_t>(mLineThickness));
                        if (IsFlagSet(kFlagRoot) || (!IsFlagSet(kFlagRoot) && *rowIndex > 0)) {
                            mTreeBuffer->DrawLine(midX, boxTop, midX, midY,
                                                  mLineColor, static_cast<int32_t>(mLineThickness));
                        }
                        if (!isLastChild) {
                            mTreeBuffer->DrawLine(midX, midY, midX, boxBottom,
                                                  mLineColor, static_cast<int32_t>(mLineThickness));
                        }
                        uint32_t extLen = IsFlagSet(kFlagNodeIcons) ? mIconGutter : (mMinMaxBoxSize + mIconGutter);
                        mTreeBuffer->DrawLine(boxRight, midY, boxRight + static_cast<int32_t>(extLen), midY,
                                              mLineColor, static_cast<int32_t>(mLineThickness));
                        if (IsFlagSet(kFlagRoot) || (!IsFlagSet(kFlagRoot) && *rowIndex > 0)) {
                            mTreeBuffer->DrawLine(midX, rowY, midX, boxTop,
                                                  mLineColor, static_cast<int32_t>(mLineThickness));
                        }
                        if (!isLastChild) {
                            mTreeBuffer->DrawLine(midX, boxBottom, midX, rowY + static_cast<int32_t>(mRowHeight),
                                                  mLineColor, static_cast<int32_t>(mLineThickness));
                        }
                        mTreeBuffer->Unlock(kLockLine);
                    }
                }
            }
            contentOffset = static_cast<int32_t>(mMinMaxBoxSize + mIconGutter);
        }
    }

    if (*rowIndex >= mFirstVisibleRow) {
        if (IsFlagSet(kFlagTreeLines) && node->mChildCount != 0 && node->mExpanded) {
            if (mTreeBuffer->Lock(kLockLine)) {
                int32_t dropX = x + contentOffset + static_cast<int32_t>((mMinMaxBoxSize >> 1) + iconBoxPad);
                int32_t halfRow = static_cast<int32_t>(mRowHeight >> 1);
                int32_t dropY0 = rowY + halfRow;
                mTreeBuffer->DrawLine(dropX, dropY0, dropX, dropY0 + halfRow,
                                      mLineColor, static_cast<int32_t>(mLineThickness));
                mTreeBuffer->Unlock(kLockLine);
            }
        }
        DrawNode(mTreeBuffer, node, x + contentOffset, rowY);
    }

    ++(*rowIndex);
    if (*rowIndex <= mLastVisibleRow && node->mExpanded && node->mChildCount != 0) {
        uint32_t nextDepth = node->mIsRoot ? depth : depth + 1;
        uint32_t remaining = node->mChildCount;
        for (TreeNode *child : node->mChildren) {
            bool childIsLast = (remaining == 1);
            branchMask->push_back(!childIsLast);
            DrawTreeRecursive(child, rowIndex, nextDepth, branchMask, childIsLast);
            branchMask->pop_back();
            --remaining;
        }
    }
}

cGZWinTreeView::TreeNode *cGZWinTreeView::HitTestNode(int32_t x, int32_t y)
{
    int32_t relX = x - mMarginX;
    int32_t relY = y - mMarginY;
    if (RectContainsInclusive(mSrcViewportRect, relX, relY)) {
        uint32_t rowOffset = static_cast<uint32_t>(relY) / mRowHeight;
        if (rowOffset <= mLastVisibleRow - mFirstVisibleRow) {
            uint32_t idx = mFirstVisibleRow + rowOffset;
            if (idx < mVisibleNodes.size()) {
                // ORIGINAL-BUG: 0x93d691 indexes mVisibleNodes without checking mVisibleNodes.size(); guarded here against OOB UB.
                return mVisibleNodes[idx];
            }
        }
    }
    return nullptr;
}

void cGZWinTreeView::MarkSubtreeForDelete(TreeNode *node)
{
    if (!node) {
        return;
    }
    if (node->mChildCount != 0) {
        for (auto it = node->mChildren.begin(); it != node->mChildren.end();) {
            MarkSubtreeForDelete(*it);
            it = node->mChildren.erase(it);
            --node->mChildCount;
        }
    }
    if (node->mSelected) {
        DeselectNode(node->mId);
    }
    if (!node->mIsRoot) {
        node->mPendingDelete = true;
    }
}

void cGZWinTreeView::DeselectSubtree(TreeNode *node, bool keepSelected, bool skipSelf)
{
    if (!node) {
        return;
    }
    if (!keepSelected && !skipSelf) {
        node->mSelected = false;
    }
    for (TreeNode *child : node->mChildren) {
        DeselectSubtree(child, keepSelected, false);
    }
}

void cGZWinTreeView::PruneDeselectedNodes()
{
    bool removedAny = false;
    for (auto it = mSelectedNodes.begin(); it != mSelectedNodes.end();) {
        if (!(*it)->mSelected) {
            it = mSelectedNodes.erase(it);
            removedAny = true;
        } else {
            ++it;
        }
    }
    if (removedAny) {
        SendWindowMessage(FocusFallback(), kNotifySelectionChanged, GetID(), 0, 0);
    }
}

void cGZWinTreeView::UpdateDragTarget(const std::vector<TreeNode *> *dragged, int32_t x, int32_t y,
                                      uint32_t /*unused*/)
{
    uint32_t quarterRow = mRowHeight >> 2;
    TreeNode *target = HitTestNode(x, y + static_cast<int32_t>(quarterRow));
    bool insertAbove =
        (static_cast<uint32_t>(y + static_cast<int32_t>(quarterRow) - mMarginY) % mRowHeight) < (mRowHeight >> 1);
    TreeNode *currentFirst = mSelectedNodes.empty() ? nullptr : mSelectedNodes.front();

    if (mDragInsertAbove != insertAbove || currentFirst != target) {
        TreeNode *validTarget = target;
        for (TreeNode *anc = target; validTarget != nullptr && anc != nullptr; anc = anc->mParent) {
            for (TreeNode *d : *dragged) {
                if (anc == d) {
                    validTarget = nullptr;
                    break;
                }
            }
        }
        mDragInsertAbove = insertAbove;
        if (!validTarget) {
            ClearSelection();
        } else {
            SetNodeSelected(validTarget->mId, 1);
        }
        Invalidate();
    }
}

void __cdecl cGZWinTreeView::SelectRangeRecursive(cIGZWinTreeView *tree, uint32_t nodeId,
                                                  uint32_t startId, uint32_t endId, bool *inRange)
{
    if (!tree) {
        return;
    }
    if (*inRange) {
        tree->SetNodeSelected(nodeId, 0);
    } else if (nodeId == startId) {
        tree->SetNodeSelected(startId, 0);
        *inRange = true;
    }
    if (nodeId == endId) {
        tree->SetNodeSelected(startId, 0);
        *inRange = false;
        return;
    }
    cGZWinTreeViewNodeInfo info;
    tree->GetNodeInfo(nodeId, &info);
    for (uint32_t childId : info.mChildIds) {
        SelectRangeRecursive(tree, childId, startId, endId, inRange);
    }
}

// ---- cGZWinTreeViewDrag ---------------------------------------------------------------------------------------------

cGZWinTreeViewDrag::cGZWinTreeViewDrag(cGZWinTreeView *treeView,
                                       const std::vector<cGZWinTreeView::TreeNode *> *dragged,
                                       cIGZBuffer *dragBuffer, int32_t offsetX, int32_t offsetY)
    : cGZWin(),
      mTreeView(treeView),
      mDraggedNodes(dragged),
      mDragBuffer(dragBuffer),
      mOffsetX(offsetX),
      mOffsetY(offsetY)
{
}

bool cGZWinTreeViewDrag::Activate()
{
    if (!cGZWin::Activate()) {
        return false;
    }
    const cGZRect *bounds = mDragBuffer->GetBoundsPtr();
    int32_t area[4] = {bounds->left, bounds->top, bounds->right, bounds->bottom};
    int32_t cx = 0;
    int32_t cy = 0;
    static_cast<ifaces::cIGZWinMgr *>(GetWinMgr())->GetCursorPos(&cx, &cy);
    GetParent()->ScreenToWindow(&cx, &cy);
    int32_t dx = (cx - mOffsetX) - area[0];
    int32_t dy = (cy - mOffsetY) - area[1];
    area[0] += dx;
    area[2] += dx;
    area[1] += dy;
    area[3] += dy;
    SetAreaRect(area);
    SetCapture();
    return true;
}

bool cGZWinTreeViewDrag::Teardown()
{
    ReleaseCapture();
    return cGZWin::Teardown();
}

bool cGZWinTreeViewDrag::Draw()
{
    const cGZRect *srcBounds = mDragBuffer->GetBoundsPtr();
    cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    mDrawContext->IntersectClip(&localRect);
    mDrawContext->DrawTextureStretched(mDragBuffer, srcBounds, &localRect);
    return true;
}

bool cGZWinTreeViewDrag::OnMouseUp(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    static_cast<ifaces::cIGZWinMgr *>(mWinMgr)->SendInputEvent(
        kInputEventEndModal, std::bit_cast<uint32_t>(this), 0);
    return true;
}

bool cGZWinTreeViewDrag::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    ConvertPointTo(GetParent(), &x, &y);
    MoveTo(x - mOffsetX, y - mOffsetY);
    SetVisible(true);
    int32_t tx = mArea[0];
    int32_t ty = mArea[1];
    ifaces::cIGZWin *treeWin = static_cast<ifaces::cIGZWin *>(mTreeView->GetWindow());
    GetParent()->ConvertPointTo(treeWin, &tx, &ty);
    mTreeView->UpdateDragTarget(mDraggedNodes, tx, ty, 0);
    return true;
}
