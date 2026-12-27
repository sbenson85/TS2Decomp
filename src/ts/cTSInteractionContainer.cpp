#include "ts/cTSInteractionContainer.h"

#include "simantics/cTSInteraction.h"

#include <algorithm>

cTSInteractionContainer *__cdecl cTSInteractionContainer::Create() { return new cTSInteractionContainer; }

bool cTSInteractionContainer::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSInteractionContainer::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cTSInteractionContainer::Add(cITSInteraction *interaction) { mInteractions.emplace_back(interaction); }

cITSInteraction *cTSInteractionContainer::Get(uint32_t index) { return mInteractions[index].Get(); }

void cTSInteractionContainer::Sort(SortKey key)
{
    using Interaction = cRZAutoRefCount<cITSInteraction>;
    switch (key) {
    case kMenuOrder:
        std::stable_sort(mInteractions.begin(), mInteractions.end(), [](const Interaction &a, const Interaction &b) {
            return a && b && a->GetWord34() > b->GetWord34();
        });
        break;
    case kPriority:
        std::stable_sort(mInteractions.begin(), mInteractions.end(), [](const Interaction &a, const Interaction &b) {
            return a && b && static_cast<int32_t>(a->GetPriority()) > static_cast<int32_t>(b->GetPriority());
        });
        break;
    }
}
