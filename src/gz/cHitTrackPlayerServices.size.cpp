// The getters of the services a HIT track player uses: see cHitTrackPlayerServices.h.
#include "gz/cHitTrackPlayerServices.h"

ScopedRef *__fastcall GetHitManService(ScopedRef *holder)
{
    QueryServiceInto<cIHitMan::kServiceId, cIHitMan::kIid>(&holder->mObject);
    return holder;
}

ScopedRef *__fastcall GetSoundManagerService(ScopedRef *holder)
{
    QueryServiceInto<cGZSndMgr::kServiceId, cIGZSndMgr::kIid>(&holder->mObject);
    return holder;
}

cIHitMan *__cdecl GetCachedHitMan()
{
    cIHitMan *&cell = ts2_rva_10f51bc;
    if (cell == nullptr) {
        ScopedRef held;
        cell = static_cast<cIHitMan *>(GetHitManService(&held)->mObject);
        held.ReleaseObject();
    }
    return cell;
}

cIGZSndMgr *__cdecl GetCachedSoundManager()
{
    cIGZSndMgr *&cell = ts2_rva_10f51b8;
    if (cell == nullptr) {
        ScopedRef held;
        cell = static_cast<cIGZSndMgr *>(GetSoundManagerService(&held)->mObject);
        held.ReleaseObject();
    }
    return cell;
}
