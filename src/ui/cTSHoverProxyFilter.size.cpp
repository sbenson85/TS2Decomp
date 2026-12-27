// cTSHoverProxyFilter (src/ui/cTSHoverProxyFilter.h).
#include "ui/cTSHoverProxyFilter.h"

#include "gz/cGZMessageServer.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/cRZString.h"
#include "ui/GZWinHelpers.h"

#include <cstdint>
#include <new>

namespace {

// A message to the message server (nothing without one); true when the service took it.
bool Send(uint32_t id, uint32_t data1)
{
    cIGZMessageServer *server = GetMessageServer();
    if (server == nullptr) return false;
    cGZMessage message{};
    message.mId = id;
    message.mData1 = data1;
    return server->MessageSend(&message);
}

} // namespace

bool cTSHoverProxyFilter::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr || riid != kIid) return false;
    *out = static_cast<cIGZWinMessageFilter *>(this);
    AddRef();
    return true;
}

uint32_t cTSHoverProxyFilter::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cTSHoverProxyFilter::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id == WindowMessage::kMouseEnter) {
        if (mWindow != nullptr && !mShown) {
            cRZString text;
            GZWinTooltipRequest request;
            void *face = nullptr;
            const bool noButton = !mWindow->QueryInterface(cIGZWinBtn::kIID, &face);
            cIGZWinBtn *const button = static_cast<cIGZWinBtn *>(face);
            if (noButton) {
                text = *mWindow->GetCaption();
            } else {
                button->GetTooltip(&text);
                if (button->IsStyleSet(cIGZWinBtn::kStyleTooltipFlag1)) request.flags |= cIGZWinBtn::kTooltipFlag1;
                if (button->IsStyleSet(cIGZWinBtn::kStyleTooltipFlag2)) request.flags |= cIGZWinBtn::kTooltipFlag2;
            }
            mWindow->GetScreenArea(request.area);
            if (text.Strlen() != 0) {
                request.text = &text;
                if (Send(kShowTooltipMessage, reinterpret_cast<uintptr_t>(&request))) {
                    mTooltipId = request.id;
                    mShown = true;
                }
            }
            if (button != nullptr) button->Release();
        }
    } else if (message->id == WindowMessage::kMouseExit) {
        if (mWindow != nullptr && mShown && message->object != mWindow) {
            if (!mWindow->IsAncestorOf(static_cast<ifaces::cIGZWin *>(message->object))) {
                if (Send(kHideTooltipMessage, mTooltipId)) mShown = false;
            }
        }
    }
    return false;
}

cTSHoverProxyFilter *__fastcall cTSHoverProxyFilterAdapters::Construct(void *memory, void *, cIGZWin *window)
{
    return ::new (memory) cTSHoverProxyFilter(window);
}
