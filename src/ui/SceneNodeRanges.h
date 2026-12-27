#pragma once
// The user interface's walks over scene nodes: a system's scenes, and the nodes under one node.
#include "sg/cCompositionTreeIterators.h"
#include "sg/cSceneGraphSystem.h"

// A counted node range (cISceneGraphSystem::GetSceneNodes, cICompositionTreeNode::MakeIterator44) and its cursor.
template <class Iterator, class Range> struct SceneNodeWalk {
    Range mRange{};
    SceneNodeWalk() = default;
    SceneNodeWalk(const SceneNodeWalk &) = delete;
    SceneNodeWalk &operator=(const SceneNodeWalk &) = delete;
    ~SceneNodeWalk()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCurrent) mRange.mCurrent->Release();
    }
    bool AtEnd() { return mRange.mCurrent->IsEqual(mRange.mEnd); }
    Iterator *operator->() { return mRange.mCurrent; }
};
using SceneWalk = SceneNodeWalk<nGZSceneGraph::cISceneNodeIterator, nGZSceneGraph::cSceneNodeRange>;
using ChildNodeWalk =
    SceneNodeWalk<nGZSceneGraph::cICompositionTreeNodeIterator, nGZSceneGraph::cCompositionTreeNodeRange>;
