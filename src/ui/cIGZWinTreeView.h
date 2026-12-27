#pragma once

#include <cstdint>
#include <list>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cIGZString;
class cRZString;
struct cGZRect;

// Per-node descriptor passed to cIGZWinTreeView::GetNodeInfo / SetNodeInfo (0x38 bytes; ctor 0x93b0ca, dtor 0x93b30d).
struct cGZWinTreeViewNodeInfo {
    cIGZString *mText;               // +0x00 (allocated cRZString, counted)
    uint32_t mData;                  // +0x04
    uint32_t mImageNormal;           // +0x08
    uint32_t mImageSelected;         // +0x0c
    uint32_t mImageExpanded;         // +0x10
    uint32_t mImageExpandedSelected; // +0x14
    cIGZFont *mFont;                 // +0x18
    uint32_t mColorNormalFg;         // +0x1c
    uint32_t mColorSelectedFg;       // +0x20
    uint32_t mColorNormalBg;         // +0x24
    uint32_t mColorSelectedBg;       // +0x28
    bool mExpanded;                  // +0x2c
    bool mIsRoot;                    // +0x2d
    bool mVisible;                   // +0x2e
    bool mSelected;                  // +0x2f
    std::list<uint32_t> mChildIds;   // +0x30

    cGZWinTreeViewNodeInfo();
    ~cGZWinTreeViewNodeInfo();
};
static_assert(sizeof(cGZWinTreeViewNodeInfo) == 0x38, "cGZWinTreeViewNodeInfo size");

// Insertion descriptor passed to cIGZWinTreeView::AddNodeStruct (0x40 bytes).
struct cGZWinTreeViewNodeInsert {
    uint32_t mParentId;              // +0x00
    int32_t mPosition;               // +0x04 (-2 first, -3 last, -4 sorted, or sibling node id)
    cGZWinTreeViewNodeInfo mInfo;    // +0x08
};
static_assert(sizeof(cGZWinTreeViewNodeInsert) == 0x40, "cGZWinTreeViewNodeInsert size");

// The tree view window class's face (GZWinTreeView, iid 0x3ae8bad2; cGZWinTreeView's vtable 0xe54f1c, slots 3 .. 59). A node is
// a number; node 0 is the root.
class cIGZWinTreeView : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x3ae8bad2;
    static constexpr uint32_t kClassID = 0x3ae8bae1;
    static constexpr uint32_t kFlagRoot = 0x2;           // displayroot
    static constexpr uint32_t kFlagNodeIcons = 0x4;      // displaynodeicons
    static constexpr uint32_t kFlagTreeLines = 0x8;      // displaytreelines
    static constexpr uint32_t kFlagMultiSelect = 0x10;   // multiselect
    static constexpr uint32_t kFlagFillBackground = 0x20;

    virtual void SetFlag(uint32_t mask, bool on) = 0;                                         // 3 (0x93efda)
    virtual bool IsFlagSet(uint32_t mask) = 0;                                                // 4 (0x93da17)
    virtual void SetMargins(int32_t marginX, int32_t marginY) = 0;                            // 5 (0x93eaf3)
    virtual void GetMargins(int32_t *marginX, int32_t *marginY) = 0;                          // 6 (0x93d60a) eax-ignored: scratch pointer from out-param store
    virtual void SetIconGutter(uint32_t value) = 0;                                           // 7 (0x93eb61): icongutter 0x1405
    virtual int32_t GetIconGutter() = 0;                                                      // 8 (folded 0x151b40): icongutter
    virtual void SetBaseColor(uint32_t color, uint32_t thickness) = 0;                        // 9 (0x93eb88)
    virtual void GetBaseColor(uint32_t *color, uint32_t *thickness) = 0;                      // 10 (0x93d676) eax-ignored: scratch pointer from out-param store
    virtual void SetValue1336(uint32_t value) = 0;                                            // 11 (0x93efb3): row height (0x1336)
    virtual int32_t GetRowHeight() = 0;                                                       // 12 (folded 0x93d9b2)
    virtual void SetMinMaxBoxSize(uint32_t value) = 0;                                        // 13 (0x93eb9f): minmaxboxsize 0x1406
    virtual int32_t GetMinMaxBoxSize() = 0;                                                   // 14 (folded 0x4190b0)
    virtual void SetColor133f(uint32_t color) = 0;                                            // 15 (0x93ea6e): background color (0x133f)
    virtual uint32_t GetBackgroundColor() = 0;                                                // 16 (0x93d5df)
    virtual void SetHighlightColor(uint32_t color) = 0;                                       // 17 (0x93eb2c): attribute 0x408
    virtual uint32_t GetHighlightColor() = 0;                                                 // 18 (0x93d625)
    virtual bool SetDefaultImage(uint32_t index, cIGZLegacyImage *image, const cGZRect *rect) = 0; // 19 (0x93b3d7)
    virtual uint32_t AddImage(cIGZLegacyImage *image, const int32_t *rect) = 0;               // 20 (0x93b4c9)
    virtual bool GetImage(uint32_t number, cIGZLegacyImage **image, int32_t *rect) = 0;       // 21 (0x93d62c)
    virtual void ClearExtraImages() = 0;                                                      // 22 (0x93b7fc)
    virtual uint32_t AddNodeWithImages(uint32_t parent, int32_t position, const cIGZString *text,
                                       uint32_t imgNormal, uint32_t imgSelected,
                                       uint32_t imgExpanded, uint32_t imgExpandedSelected) = 0; // 23 (0x93deff)
    // 24: a node under `parent` (a node number) at `position` (-2 first, -3 last, -4 sorted) with its text; its number
    virtual uint32_t AddNode(uint32_t parent, int32_t position, const cRZString *text, uint32_t flag) = 0; // 24 (0x93df9f)
    virtual uint32_t AddNodeStruct(const cGZWinTreeViewNodeInsert *desc) = 0;                 // 25 (0x93e042)
    virtual void MoveNode(uint32_t nodeId, uint32_t newParentId, int32_t position) = 0;       // 26 (0x93f151)
    virtual bool RemoveNode(uint32_t nodeId) = 0;                                             // 27 (0x93e81c)
    virtual void RemoveAllNodes() = 0;                                                        // 28 (folded 0x93e7e0)
    virtual bool GetNodeInfo(uint32_t nodeId, cGZWinTreeViewNodeInfo *out) = 0;               // 29 (0x93d7ce)
    virtual bool SetNodeInfo(uint32_t nodeId, const cGZWinTreeViewNodeInfo *info) = 0;        // 30 (0x93ed1d)
    virtual cIGZString *GetNodeText(uint32_t node) = 0;                                       // 31 (0x93d8eb)
    virtual bool SetNodeText(uint32_t node, const cRZString *text) = 0;                       // 32 (0x93ee23)
    virtual uint32_t GetNodeData(uint32_t node) = 0;                                          // 33 (0x93d94b)
    virtual bool SetNodeData(uint32_t node, uint32_t data) = 0;                               // 34 (0x93eec3)
    virtual uint32_t GetNodeImage(uint32_t node, uint32_t index) = 0;                         // 35 (0x93d78f)
    virtual bool SetNodeImage(uint32_t node, uint32_t index, uint32_t image) = 0;             // 36 (0x93ecb5): 0 normal, 1 selected, 2 expanded, 3 both
    virtual void SetDefaultFont(cIGZFont *font) = 0;                                          // 37 (0x93eaa7)
    virtual cIGZFont *GetNodeFont(uint32_t node) = 0;                                         // 38 (0x93d778)
    virtual bool SetNodeFont(uint32_t node, cIGZFont *font) = 0;                              // 39 (0x93ec46)
    virtual uint32_t GetDefaultColor(int32_t index) = 0;                                      // 40 (0x93d5f3)
    virtual void SetDefaultColor(int32_t index, uint32_t color) = 0;                          // 41 (0x93eadc)
    virtual uint32_t GetNodeColor(uint32_t node, uint32_t index) = 0;                         // 42 (0x93d90d): a native colour
    virtual bool SetNodeColor(uint32_t node, uint32_t index, uint32_t color) = 0;             // 43 (0x93ee5b): 0 fg, 1 bg, 2/3 hilited
    virtual uint8_t IsNodeExpanded(uint32_t node) = 0;                                        // 44 (0x93d761)
    virtual bool SetNodeExpanded(uint32_t node, bool on) = 0;                                 // 45 (0x93ebd1)
    virtual bool IsNodeVisible(uint32_t node) = 0;                                            // 46 (0x93d962)
    virtual bool EnsureNodeVisible(uint32_t node) = 0;                                        // 47 (0x93eee0)
    virtual uint32_t GetNodeChildCount(uint32_t node) = 0;                                    // 48 (0x93d747)
    virtual bool GetNodeChildren(uint32_t node, uint32_t *outIds) = 0;                        // 49 (0x93d70d)
    virtual uint8_t IsNodeSelected(uint32_t node) = 0;                                        // 50 (0x93d8d4)
    virtual uint32_t GetNodeParent(uint32_t node) = 0;                                        // 51 (0x93d8b3)
    virtual int32_t GetNodePosition(uint32_t node) = 0;                                       // 52 (0x93d89b)
    virtual uint32_t GetSelectedCount() = 0;                                                  // 53 (0x93da07)
    virtual uint32_t GetFirstSelectedNode() = 0;                                              // 54 (0x93d9b9)
    virtual bool GetSelectedNodes(uint32_t *outIds) = 0;                                      // 55 (0x93d9d0)
    virtual bool SetNodeSelected(uint32_t node, uint32_t clearOthers) = 0;                    // 56 (0x93b586)
    virtual bool DeselectNode(uint32_t node) = 0;                                             // 57 (0x93e8f4)
    virtual bool ClearSelection() = 0;                                                        // 58 (0x93b846)
    virtual void *GetWindow() = 0;                                                            // 59 (folded 0x1c04e0)
};
