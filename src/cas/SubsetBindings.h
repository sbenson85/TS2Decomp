#pragma once
#include "sg/cShape.h"
#include "sg/cSubsetBindingIterator.h"

namespace nTSCASCore {

// A walk over a shape's subset bindings.
class SubsetBindings {
public:
    explicit SubsetBindings(nGZSceneGraph::cIShape *shape) { shape->GetSubsetBindings(&mRange, nullptr); }
    SubsetBindings(const SubsetBindings &) = delete;
    ~SubsetBindings()
    {
        if (mRange.mEnd != nullptr) mRange.mEnd->Release();
        if (mRange.mBegin != nullptr) mRange.mBegin->Release();
        if (mRange.mCursor != nullptr) mRange.mCursor->Release();
    }
    bool AtEnd() const { return mRange.mCursor->IsEqual(mRange.mEnd); }
    void Next() { mRange.mCursor->Next(); }
    nGZSceneGraph::cSubsetBinding Get() const
    {
        nGZSceneGraph::cSubsetBinding binding;
        mRange.mCursor->Get(&binding);
        return binding;
    }

private:
    nGZSceneGraph::SubsetBindingRange mRange = {nullptr, nullptr, nullptr};
};

} // namespace nTSCASCore
