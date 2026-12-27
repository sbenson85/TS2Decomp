#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <vector>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"
#include "ui/cIGZWinTreeView.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"        // cIGZBuffer, cGZRect
#include "rz/cRZString.h"

class cIGZFont;

// cGZWinTreeView: a hierarchical tree-view control with collapsible nodes, optional icons/tree-lines,
// scrollbars, multi-selection, and drag-and-drop (RVAs 1.18.0.187).
// Created by cGZWinTreeView::Create (0x92f856, COM class 0x3ae8bae1).
//
// Faces (RTTI order): cIGZWinTreeView at +0 (vtable 0xe54f1c, 60 slots), cGZWin at +4 (vtable 0xe55010, 173 slots).
// Size 0x1ec (the deleting destructor 0x93b393 frees 0x1ec bytes).
class cGZWinTreeView : public cIGZWinTreeView, public cGZWin {
public:
    static constexpr uint32_t kFaceVTable = 0xe54f1c; // cIGZWinTreeView face at +0
    static constexpr uint32_t kVTable = 0xe55010;     // cGZWin face at +4
    static constexpr uint32_t kSize = 0x1ec;
    static constexpr uint32_t kClassId = cIGZWinTreeView::kClassID;

    static constexpr uint32_t kDefaultIconSize = 11;
    static constexpr uint32_t kDefaultFlags = 0x2c; // kFlagFillBackground | kFlagTreeLines | kFlagNodeIcons (0x20|0x08|0x04)
    static constexpr int32_t kTextPaddingX = 3;
    static constexpr int32_t kTextPaddingY = 1;
    static constexpr uint32_t kUnsetColor = 0xdeadbeef;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kTransparentColorId = 0x08963f6c;
    static constexpr uint32_t kVScrollId = 0x1756bac6;
    static constexpr uint32_t kHScrollId = 0x1756bac7;

    static constexpr uint32_t kMsgScrollValueChanged = 0x887113a3;
    static constexpr uint32_t kNotifySelectionChanged = 0x1af5a13a;
    static constexpr uint32_t kNotifyNodeActivated = 0x1af5a13b;
    static constexpr uint32_t kNotifyNodeExpanded = 0x1af5a13c;
    static constexpr uint32_t kNotifyNodeCollapsed = 0x1af5a13d;
    static constexpr uint32_t kNotifyNodeRightClicked = 0x1af5a13e;
    static constexpr uint32_t kNotifyNodeClicked = 0x1af5a13f;
    static constexpr uint32_t kNotifyQueryDrag = 0x1af5a140;
    static constexpr uint32_t kNotifyDragDropped = 0x1af5a141;

    // One entry in mImages (0x14 bytes: counted image buffer + source rectangle).
    struct ImageEntry {
        cIGZLegacyImage *mImage = nullptr; // +0x00
        cGZRect mRect{0, 0, 0, 0};         // +0x04
    };

    // Internal tree node owned by mNodes (0x9c bytes; ctor 0x93b043, dtor 0x93b2ef).
    struct TreeNode {
        uint32_t mId;                      // +0x00
        int32_t mPosition;                 // +0x04
        cRZString mText;                   // +0x08 (0x20 bytes)
        uint32_t mData;                    // +0x28
        cIGZFont *mFont;                   // +0x2c
        uint32_t mColorNormalFg;           // +0x30
        uint32_t mColorSelectedFg;         // +0x34
        uint32_t mColorNormalBg;           // +0x38
        uint32_t mColorSelectedBg;         // +0x3c
        uint32_t mImageNormal;             // +0x40
        uint32_t mImageSelected;           // +0x44
        uint32_t mImageExpanded;           // +0x48
        uint32_t mImageExpandedSelected;   // +0x4c
        bool mExpanded;                    // +0x50
        bool mIsRoot;                      // +0x51
        bool mSelected;                    // +0x52
        bool mInVisibleList;               // +0x53
        bool mHasBoxRect;                  // +0x54
        bool mHasTextRect;                 // +0x55
        bool mHasIconRect;                 // +0x56
        bool mPendingDelete;               // +0x57
        cGZRect mBoxRect;                  // +0x58
        cGZRect mTextRect;                 // +0x68
        cGZRect mIconRect;                 // +0x78
        uint32_t mVisibleRow;              // +0x88
        TreeNode *mParent;                 // +0x8c
        std::list<TreeNode *> mChildren;   // +0x90 (8 bytes)
        uint32_t mChildCount;              // +0x98

        TreeNode();
        ~TreeNode();
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    // 0x92f856: COM class 0x3ae8bae1 factory (returns cGZWin +4 face).
    static cGZWin *__cdecl Create();

    cGZWinTreeView();                    // 0x93b123
    // Release() runs Teardown() first to free TreeNodes and images, matching original 0x93b323 which only tidies
    // container storage and destroys cGZWin.
    ~cGZWinTreeView() noexcept override; // 0x93b323 (deleting: face +4 slot 170, 0x93b393)
    cGZWinTreeView(const cGZWinTreeView &) = delete;
    cGZWinTreeView &operator=(const cGZWinTreeView &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x93e4fa (thunk 0x93e51c)
    uint32_t AddRef() override { return ++mRefCount; }       // 1 (folded 0x146a40; thunk 0x37b3c3)
    uint32_t Release() override;                             // 2, 0x93e7c3 (thunk 0x93e7d8)

    // cIGZWinTreeView (face at +0, 60 slots).
    void SetFlag(uint32_t mask, bool on) override;                                         // 3, 0x93efda
    bool IsFlagSet(uint32_t mask) override;                                                // 4, 0x93da17
    void SetMargins(int32_t marginX, int32_t marginY) override;                            // 5, 0x93eaf3
    void GetMargins(int32_t *marginX, int32_t *marginY) override;                          // 6, 0x93d60a
    void SetIconGutter(uint32_t value) override;                                           // 7, 0x93eb61
    int32_t GetIconGutter() override { return static_cast<int32_t>(mIconGutter); }         // 8 (folded 0x151b40)
    void SetBaseColor(uint32_t color, uint32_t thickness) override;                        // 9, 0x93eb88
    void GetBaseColor(uint32_t *color, uint32_t *thickness) override;                      // 10, 0x93d676
    void SetValue1336(uint32_t value) override;                                            // 11, 0x93efb3
    int32_t GetRowHeight() override { return static_cast<int32_t>(mRowHeight); }           // 12 (folded 0x93d9b2)
    void SetMinMaxBoxSize(uint32_t value) override;                                        // 13, 0x93eb9f
    int32_t GetMinMaxBoxSize() override { return static_cast<int32_t>(mMinMaxBoxSize); }   // 14 (folded 0x4190b0)
    void SetColor133f(uint32_t color) override;                                            // 15, 0x93ea6e
    uint32_t GetBackgroundColor() override;                                                // 16, 0x93d5df
    void SetHighlightColor(uint32_t color) override;                                       // 17, 0x93eb2c
    uint32_t GetHighlightColor() override { return mDefaultColors[3]; }                    // 18, 0x93d625
    bool SetDefaultImage(uint32_t index, cIGZLegacyImage *image, const cGZRect *rect) override; // 19, 0x93b3d7
    uint32_t AddImage(cIGZLegacyImage *image, const int32_t *rect) override;               // 20, 0x93b4c9
    bool GetImage(uint32_t number, cIGZLegacyImage **image, int32_t *rect) override;       // 21, 0x93d62c
    void ClearExtraImages() override;                                                      // 22, 0x93b7fc
    uint32_t AddNodeWithImages(uint32_t parent, int32_t position, const cIGZString *text,
                               uint32_t imgNormal, uint32_t imgSelected,
                               uint32_t imgExpanded, uint32_t imgExpandedSelected) override; // 23, 0x93deff
    uint32_t AddNode(uint32_t parent, int32_t position, const cRZString *text, uint32_t flag) override; // 24, 0x93df9f
    uint32_t AddNodeStruct(const cGZWinTreeViewNodeInsert *desc) override;                 // 25, 0x93e042
    void MoveNode(uint32_t nodeId, uint32_t newParentId, int32_t position) override;       // 26, 0x93f151
    bool RemoveNode(uint32_t nodeId) override;                                             // 27, 0x93e81c
    void RemoveAllNodes() override { RemoveNode(0); }                                      // 28 (folded 0x93e7e0)
    bool GetNodeInfo(uint32_t nodeId, cGZWinTreeViewNodeInfo *out) override;               // 29, 0x93d7ce
    bool SetNodeInfo(uint32_t nodeId, const cGZWinTreeViewNodeInfo *info) override;        // 30, 0x93ed1d
    cIGZString *GetNodeText(uint32_t node) override;                                       // 31, 0x93d8eb
    bool SetNodeText(uint32_t node, const cRZString *text) override;                       // 32, 0x93ee23
    uint32_t GetNodeData(uint32_t node) override;                                          // 33, 0x93d94b
    bool SetNodeData(uint32_t node, uint32_t data) override;                               // 34, 0x93eec3
    uint32_t GetNodeImage(uint32_t node, uint32_t index) override;                         // 35, 0x93d78f
    bool SetNodeImage(uint32_t node, uint32_t index, uint32_t image) override;             // 36, 0x93ecb5
    void SetDefaultFont(cIGZFont *font) override;                                          // 37, 0x93eaa7
    cIGZFont *GetNodeFont(uint32_t node) override;                                         // 38, 0x93d778
    bool SetNodeFont(uint32_t node, cIGZFont *font) override;                              // 39, 0x93ec46
    uint32_t GetDefaultColor(int32_t index) override;                                      // 40, 0x93d5f3
    void SetDefaultColor(int32_t index, uint32_t color) override;                          // 41, 0x93eadc
    uint32_t GetNodeColor(uint32_t node, uint32_t index) override;                         // 42, 0x93d90d
    bool SetNodeColor(uint32_t node, uint32_t index, uint32_t color) override;             // 43, 0x93ee5b
    uint8_t IsNodeExpanded(uint32_t node) override;                                        // 44, 0x93d761
    bool SetNodeExpanded(uint32_t node, bool on) override;                                 // 45, 0x93ebd1
    bool IsNodeVisible(uint32_t node) override;                                            // 46, 0x93d962
    bool EnsureNodeVisible(uint32_t node) override;                                        // 47, 0x93eee0
    uint32_t GetNodeChildCount(uint32_t node) override;                                    // 48, 0x93d747
    bool GetNodeChildren(uint32_t node, uint32_t *outIds) override;                        // 49, 0x93d70d
    uint8_t IsNodeSelected(uint32_t node) override;                                        // 50, 0x93d8d4
    uint32_t GetNodeParent(uint32_t node) override;                                        // 51, 0x93d8b3
    int32_t GetNodePosition(uint32_t node) override;                                       // 52, 0x93d89b
    uint32_t GetSelectedCount() override;                                                  // 53, 0x93da07
    uint32_t GetFirstSelectedNode() override;                                              // 54, 0x93d9b9
    bool GetSelectedNodes(uint32_t *outIds) override;                                      // 55, 0x93d9d0
    bool SetNodeSelected(uint32_t node, uint32_t clearOthers) override;                    // 56, 0x93b586
    bool DeselectNode(uint32_t node) override;                                             // 57, 0x93e8f4
    bool ClearSelection() override;                                                        // 58, 0x93b846
    void *GetWindow() override { return static_cast<cGZWin *>(this); }                     // 59 (folded 0x1c04e0)

    // cGZWin overrides (face at +4).
    bool DoMessage(cGZMessage *message) override;                                    // 3, 0x93bad4
    bool Activate() override;                                                        // 4, 0x93da27
    bool Teardown() override;                                                        // 5, 0x93f022
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x93ea4b
    bool Draw() override;                                                            // 101, 0x93d41a
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // 151, 0x93c8be
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                  // 155, 0x93caa6
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;                 // 156, 0x93ceb6
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                  // 159, 0x93cf6c
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override;  // 160, 0x93d3d2

    // Internal helpers (0x93* family).
    TreeNode *FindNode(uint32_t nodeId);
    void EnsureInitialized();                                                              // 0x93e255
    void InitDefaultImages();                                                              // 0x93daf4
    void EnsureRootNode();                                                                 // 0x93b960
    void UpdateLayout();                                                                   // 0x93e524
    void LayoutNodes(TreeNode *node, uint32_t *rowIndex, uint32_t depth, uint32_t *maxWidth); // 0x93c6f0
    void UpdateScrollbarVisibility();                                                      // 0x93b666
    void UpdateScrollbarRanges();                                                          // 0x93f23a
    void EnsureHScrollbar();                                                               // 0x93b8b0
    void EnsureVScrollbar();                                                               // 0x93ba24
    void RemoveHScrollbar();                                                               // 0x93e7e8
    void RemoveVScrollbar();                                                               // 0x93e967
    void LayoutScrollbars();                                                               // 0x93e38c
    void DrawTreeRecursive(TreeNode *node, uint32_t *rowIndex, uint32_t depth,
                           std::vector<bool> *branchMask, bool isLastChild);               // 0x93be48
    void DrawNode(cIGZBuffer *buffer, TreeNode *node, int32_t x, int32_t y);               // 0x93bb53
    TreeNode *HitTestNode(int32_t x, int32_t y);                                           // 0x93d691
    void MarkSubtreeForDelete(TreeNode *node);                                             // 0x93c851
    void DeselectSubtree(TreeNode *node, bool keepSelected, bool skipSelf);                // 0x93f434
    void PruneDeselectedNodes();                                                           // 0x93f3cb
    // 0x93e441 never reads its 4th argument (ret 16); the only caller, cGZWinTreeViewDrag::OnMouseMove (0x93d319),
    // passes 0.
    void UpdateDragTarget(const std::vector<TreeNode *> *dragged, int32_t x, int32_t y,
                          uint32_t unused);                                                // 0x93e441
    static void __cdecl SelectRangeRecursive(cIGZWinTreeView *tree, uint32_t nodeId,
                                             uint32_t startId, uint32_t endId, bool *inRange); // 0x93e99b
    static void ResetClickStateForTests();

    // Fields past cIGZWinTreeView (+0) and cGZWin (+4..+0xfb).
    uint32_t mNextNodeId;                        // +0xfc
    std::map<uint32_t, TreeNode *> mNodes;       // +0x100 (8 bytes)
    // +0x108 is an unused std::vector of 4-byte elements: made by the ctor 0x93b123 and tidied by the dtor 0x93b323,
    // and none of the tree view's methods (0x93b043..0x93f434) reads or writes +0x108..+0x110.
    std::vector<uint32_t> mUnidentified108;      // +0x108 (12 bytes)
    std::vector<TreeNode *> mVisibleNodes;       // +0x114 (12 bytes)
    std::vector<TreeNode *> mSelectedNodes;      // +0x120 (12 bytes)
    TreeNode *mRootNode;                         // +0x12c
    cIGZFont *mDefaultFont;                      // +0x130
    uint32_t mDefaultIconSize;                   // +0x134 (default 11 px for InitDefaultImages)
    bool mInitialized;                           // +0x138
    bool mLayoutDirty;                           // +0x139
    bool mSelectionDirty;                        // +0x13a
    bool mHasHScroll;                            // +0x13b
    bool mHasVScroll;                            // +0x13c
    bool mDragInsertAbove;                       // +0x13d
    uint32_t mBgColor;                           // +0x140
    uint32_t mRowHeight;                         // +0x144
    uint32_t mMaxIconWidth;                      // +0x148
    uint32_t mMinMaxBoxSize;                     // +0x14c
    uint32_t mIconGutter;                        // +0x150
    int32_t mMarginX;                            // +0x154
    int32_t mMarginY;                            // +0x158
    int32_t mScrollX;                            // +0x15c
    int32_t mScrollbarSize;                      // +0x160
    uint32_t mTreeFlags;                         // +0x164 (default 0x2c)
    cIGZBuffer *mTreeBuffer;                     // +0x168
    cIGZWinScrollbar *mHScrollbar;               // +0x16c
    cIGZWinScrollbar *mVScrollbar;               // +0x170
    uint32_t mFirstVisibleRow;                   // +0x174
    uint32_t mLastVisibleRow;                    // +0x178
    uint32_t mTotalVisibleRows;                  // +0x17c
    uint32_t mVisibleRowCapacity;                // +0x180
    uint32_t mFullVisibleRows;                   // +0x184
    uint32_t mLineColor;                         // +0x188
    uint32_t mLineThickness;                     // +0x18c
    uint32_t mDefaultColors[4];                  // +0x190 (0 normalFg, 1 normalBg, 2 selectedFg, 3 selectedBg/highlight)
    cGZRect mSrcViewportRect;                    // +0x1a0
    cGZRect mDstViewportRect;                    // +0x1b0
    cRZString mEmptyString;                      // +0x1c0 (0x20 bytes)
    std::vector<ImageEntry> mImages;             // +0x1e0 (12 bytes)
};

// cGZWinTreeViewDrag: modal drag-ghost overlay window created by cGZWinTreeView::OnMouseMove (0x93cf6c).
// Single face: cGZWin at +0 (vtable 0xe552c8, 173 slots). Size 0x10c (deleting dtor 0x93b3b5).
class cGZWinTreeViewDrag : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe552c8;
    static constexpr uint32_t kSize = 0x10c;

    static const void *OwnVTable();

    cGZWinTreeViewDrag(cGZWinTreeView *treeView, const std::vector<cGZWinTreeView::TreeNode *> *dragged,
                       cIGZBuffer *dragBuffer, int32_t offsetX, int32_t offsetY); // 0x93b2aa
    ~cGZWinTreeViewDrag() noexcept override = default;                            // deleting: slot 170, 0x93b3b5
    cGZWinTreeViewDrag(const cGZWinTreeViewDrag &) = delete;
    cGZWinTreeViewDrag &operator=(const cGZWinTreeViewDrag &) = delete;

    bool Activate() override;                                           // 4, 0x93da4e
    bool Teardown() override;                                           // 5, 0x93f141
    bool Draw() override;                                               // 101, 0x93d572
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;       // 157, 0x93d3be
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;     // 159, 0x93d319

    cGZWinTreeView *mTreeView;                                    // +0xf8
    const std::vector<cGZWinTreeView::TreeNode *> *mDraggedNodes; // +0xfc
    cIGZBuffer *mDragBuffer;                                      // +0x100
    int32_t mOffsetX;                                             // +0x104
    int32_t mOffsetY;                                             // +0x108
};

extern "C" const OwnedVTable ts2_cGZWinTreeView_face_vftable;
extern "C" const OwnedVTable ts2_cGZWinTreeView_vftable;
extern "C" const OwnedVTable ts2_cGZWinTreeViewDrag_vftable;
inline const void *cGZWinTreeView::OwnFaceVTable() { return &ts2_cGZWinTreeView_face_vftable; }
inline const void *cGZWinTreeView::OwnVTable() { return &ts2_cGZWinTreeView_vftable; }
inline const void *cGZWinTreeViewDrag::OwnVTable() { return &ts2_cGZWinTreeViewDrag_vftable; }

static_assert(sizeof(cGZWinTreeView::ImageEntry) == 0x14, "cGZWinTreeView::ImageEntry size");
static_assert(sizeof(cGZWinTreeView::TreeNode) == 0x9c, "cGZWinTreeView::TreeNode size");
static_assert(offsetof(cGZWinTreeView::TreeNode, mText) == 0x08, "TreeNode::mText");
static_assert(offsetof(cGZWinTreeView::TreeNode, mData) == 0x28, "TreeNode::mData");
static_assert(offsetof(cGZWinTreeView::TreeNode, mFont) == 0x2c, "TreeNode::mFont");
static_assert(offsetof(cGZWinTreeView::TreeNode, mImageNormal) == 0x40, "TreeNode::mImageNormal");
static_assert(offsetof(cGZWinTreeView::TreeNode, mExpanded) == 0x50, "TreeNode::mExpanded");
static_assert(offsetof(cGZWinTreeView::TreeNode, mBoxRect) == 0x58, "TreeNode::mBoxRect");
static_assert(offsetof(cGZWinTreeView::TreeNode, mTextRect) == 0x68, "TreeNode::mTextRect");
static_assert(offsetof(cGZWinTreeView::TreeNode, mIconRect) == 0x78, "TreeNode::mIconRect");
static_assert(offsetof(cGZWinTreeView::TreeNode, mVisibleRow) == 0x88, "TreeNode::mVisibleRow");
static_assert(offsetof(cGZWinTreeView::TreeNode, mParent) == 0x8c, "TreeNode::mParent");
static_assert(offsetof(cGZWinTreeView::TreeNode, mChildren) == 0x90, "TreeNode::mChildren");
static_assert(offsetof(cGZWinTreeView::TreeNode, mChildCount) == 0x98, "TreeNode::mChildCount");

static_assert(sizeof(cGZWinTreeView) == 0x1ec, "cGZWinTreeView size");
static_assert(offsetof(cGZWinTreeView, mNextNodeId) == 0xfc, "cGZWinTreeView::mNextNodeId");
static_assert(offsetof(cGZWinTreeView, mNodes) == 0x100, "cGZWinTreeView::mNodes");
static_assert(offsetof(cGZWinTreeView, mUnidentified108) == 0x108, "cGZWinTreeView::mUnidentified108");
static_assert(offsetof(cGZWinTreeView, mVisibleNodes) == 0x114, "cGZWinTreeView::mVisibleNodes");
static_assert(offsetof(cGZWinTreeView, mSelectedNodes) == 0x120, "cGZWinTreeView::mSelectedNodes");
static_assert(offsetof(cGZWinTreeView, mRootNode) == 0x12c, "cGZWinTreeView::mRootNode");
static_assert(offsetof(cGZWinTreeView, mDefaultFont) == 0x130, "cGZWinTreeView::mDefaultFont");
static_assert(offsetof(cGZWinTreeView, mDefaultIconSize) == 0x134, "cGZWinTreeView::mDefaultIconSize");
static_assert(offsetof(cGZWinTreeView, mInitialized) == 0x138, "cGZWinTreeView::mInitialized");
static_assert(offsetof(cGZWinTreeView, mDragInsertAbove) == 0x13d, "cGZWinTreeView::mDragInsertAbove");
static_assert(offsetof(cGZWinTreeView, mBgColor) == 0x140, "cGZWinTreeView::mBgColor");
static_assert(offsetof(cGZWinTreeView, mRowHeight) == 0x144, "cGZWinTreeView::mRowHeight");
static_assert(offsetof(cGZWinTreeView, mMaxIconWidth) == 0x148, "cGZWinTreeView::mMaxIconWidth");
static_assert(offsetof(cGZWinTreeView, mMinMaxBoxSize) == 0x14c, "cGZWinTreeView::mMinMaxBoxSize");
static_assert(offsetof(cGZWinTreeView, mIconGutter) == 0x150, "cGZWinTreeView::mIconGutter");
static_assert(offsetof(cGZWinTreeView, mMarginX) == 0x154, "cGZWinTreeView::mMarginX");
static_assert(offsetof(cGZWinTreeView, mMarginY) == 0x158, "cGZWinTreeView::mMarginY");
static_assert(offsetof(cGZWinTreeView, mScrollX) == 0x15c, "cGZWinTreeView::mScrollX");
static_assert(offsetof(cGZWinTreeView, mScrollbarSize) == 0x160, "cGZWinTreeView::mScrollbarSize");
static_assert(offsetof(cGZWinTreeView, mTreeFlags) == 0x164, "cGZWinTreeView::mTreeFlags");
static_assert(offsetof(cGZWinTreeView, mTreeBuffer) == 0x168, "cGZWinTreeView::mTreeBuffer");
static_assert(offsetof(cGZWinTreeView, mHScrollbar) == 0x16c, "cGZWinTreeView::mHScrollbar");
static_assert(offsetof(cGZWinTreeView, mVScrollbar) == 0x170, "cGZWinTreeView::mVScrollbar");
static_assert(offsetof(cGZWinTreeView, mFirstVisibleRow) == 0x174, "cGZWinTreeView::mFirstVisibleRow");
static_assert(offsetof(cGZWinTreeView, mLastVisibleRow) == 0x178, "cGZWinTreeView::mLastVisibleRow");
static_assert(offsetof(cGZWinTreeView, mTotalVisibleRows) == 0x17c, "cGZWinTreeView::mTotalVisibleRows");
static_assert(offsetof(cGZWinTreeView, mVisibleRowCapacity) == 0x180, "cGZWinTreeView::mVisibleRowCapacity");
static_assert(offsetof(cGZWinTreeView, mFullVisibleRows) == 0x184, "cGZWinTreeView::mFullVisibleRows");
static_assert(offsetof(cGZWinTreeView, mLineColor) == 0x188, "cGZWinTreeView::mLineColor");
static_assert(offsetof(cGZWinTreeView, mLineThickness) == 0x18c, "cGZWinTreeView::mLineThickness");
static_assert(offsetof(cGZWinTreeView, mDefaultColors) == 0x190, "cGZWinTreeView::mDefaultColors");
static_assert(offsetof(cGZWinTreeView, mSrcViewportRect) == 0x1a0, "cGZWinTreeView::mSrcViewportRect");
static_assert(offsetof(cGZWinTreeView, mDstViewportRect) == 0x1b0, "cGZWinTreeView::mDstViewportRect");
static_assert(offsetof(cGZWinTreeView, mEmptyString) == 0x1c0, "cGZWinTreeView::mEmptyString");
static_assert(offsetof(cGZWinTreeView, mImages) == 0x1e0, "cGZWinTreeView::mImages");

static_assert(sizeof(cGZWinTreeViewDrag) == 0x10c, "cGZWinTreeViewDrag size");
static_assert(offsetof(cGZWinTreeViewDrag, mTreeView) == 0xf8, "cGZWinTreeViewDrag::mTreeView");
static_assert(offsetof(cGZWinTreeViewDrag, mDraggedNodes) == 0xfc, "cGZWinTreeViewDrag::mDraggedNodes");
static_assert(offsetof(cGZWinTreeViewDrag, mDragBuffer) == 0x100, "cGZWinTreeViewDrag::mDragBuffer");
static_assert(offsetof(cGZWinTreeViewDrag, mOffsetX) == 0x104, "cGZWinTreeViewDrag::mOffsetX");
static_assert(offsetof(cGZWinTreeViewDrag, mOffsetY) == 0x108, "cGZWinTreeViewDrag::mOffsetY");
