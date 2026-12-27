#include "ui/cTSUIToolHotKeyFilter.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"

#include <bit>
#include <cstdint>

namespace {

constexpr uint32_t kUnknownIid = 1u;

struct ScopedServiceHolder {
    ServiceQueryHolder holder{};
    ~ScopedServiceHolder() noexcept(false) { holder.ReleaseObject(); }
};

} // namespace

bool cTSUIToolHotKeyFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kUnknownIid || riid == cIGZWinMessageFilter::kIid) {
        *out = static_cast<cIGZWinMessageFilter *>(this);
        AddRef();
        return true;
    }
    *out = nullptr;
    return false;
}

bool cTSUIToolHotKeyFilter::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id != kMsgKey) return false;
    if (message->param2 == static_cast<int32_t>(kKeyDown)) {
        const auto *const event = std::bit_cast<const cIGZWinMgr::KeyEvent *>(message->param3);
        if (event->key == kKeyReturn && event->a == kModifierAlt) {
            if (!ts2_rva_10dbfd8) {
                cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);
                msg->SetType(kMsgDisplayChange);
                auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
                server->MessageSend(msg.Get());
            }
            ts2_rva_10dbfd8 = true;
            return true;
        }
        return false;
    }
    if (message->param2 == static_cast<int32_t>(kKeyUp)) {
        const auto *const event = std::bit_cast<const cIGZWinMgr::KeyEvent *>(message->param3);
        if (event->key == kKeyReturn) ts2_rva_10dbfd8 = false;
    }
    return false;
}

void __cdecl RegisterUIToolHotKeyFilter()
{
    cTSUIToolHotKeyFilter *const filter = new cTSUIToolHotKeyFilter();
    ScopedServiceHolder winMgr;
    winMgr.holder.QueryWithIdsA();
    cRZAutoRefCount<cIGZUnknown> filterRef(filter);
    static_cast<cIGZWinMgr *>(winMgr.holder.mObject)->AddMessageHook(filter);
}
