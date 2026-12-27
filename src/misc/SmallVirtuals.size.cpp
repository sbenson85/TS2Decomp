#include "misc/SmallVirtuals.h"

#include <new>

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSGameTip.h"

// Size-built small slots (src/misc/SmallVirtuals.h).

bool cGameTipFilter::IsIncluded(void *tip)
{
    if (!tip) return false;
    uint32_t category = static_cast<cITSGameTip *>(tip)->GetCategory();
    return (mCategoryMask & (1u << (category & 31))) != 0;
}

bool __fastcall cGameTipFilterAdapters::IsIncluded(cGameTipFilter *self, void *, void *tip)
{
    return self->cGameTipFilter::IsIncluded(tip);
}

bool cTSAnchorFilter::IsIncluded(void *object)
{
    if (!object) return false;
    auto *win = As<ifaces::cIGZWin>(object);
    return static_cast<int32_t>(win->GetID()) == mType && win->IsVisibleInTree();
}

bool __fastcall cTSAnchorFilterAdapters::IsIncluded(cTSAnchorFilter *self, void *, void *object)
{
    return self->cTSAnchorFilter::IsIncluded(object);
}

cTSUISimCtrl::~cTSUISimCtrl()
{
    if (mSim.mObject) static_cast<cIGZUnknown *>(mSim.mObject)->Release();
}

cTSUISimCtrl *__fastcall cTSUISimCtrlAdapters::DeletingDestructor(cTSUISimCtrl *self, void *, uint32_t flags)
{
    self->cTSUISimCtrl::~cTSUISimCtrl();
    if (flags & 1) ::operator delete(self, sizeof(cTSUISimCtrl));
    return self;
}

void cTSUISimCtrl::SetSim(void *sim, bool refresh)
{
    mSim.Assign(sim);
    if (refresh) Refresh();
}
