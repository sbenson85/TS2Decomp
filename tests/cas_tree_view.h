#pragma once
// The nodes of a std::map or std::set as the containers of the image and ours lay them out, for the tests that compare the
// shape of two trees (each node's depth and colour) or empty one with the image's own erase.
#include <cstdint>

struct TreeView {
    struct Node {
        Node *mLeft;
        Node *mParent; // the head's: the root
        Node *mRight;
        uint8_t mColor;
        uint8_t mIsNil;
    };
    Node *mHead;
    uint32_t mSize;

    template <class Container> static TreeView &Of(Container &container) { return reinterpret_cast<TreeView &>(container); }
    template <class Container> static const TreeView &Of(const Container &container)
    {
        return reinterpret_cast<const TreeView &>(container);
    }
    bool LooksEmpty() const { return mSize == 0 && mHead->mLeft == mHead && mHead->mParent == mHead && mHead->mRight == mHead; }
    // Empties it by the image's erase of a subtree (this, the tree, the root), as the owner's destructor calls it; the head is
    // kept.
    template <class Erase> void EraseAll(Erase erase)
    {
        erase(this, this, mHead->mParent);
        mHead->mLeft = mHead->mParent = mHead->mRight = mHead;
        mSize = 0;
    }
};
static_assert(sizeof(TreeView) == 8);
