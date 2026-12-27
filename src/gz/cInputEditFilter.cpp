// cInputEditFilter (lane MC): src/gz/cInputEditFilter.h. Built for speed, as the game's (matchcheck: /O2).
#include "gz/cInputEditFilter.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kCloseMessage = 6;
constexpr uint32_t kKeyMessage = 4;
constexpr int32_t kEscape = 0x1b;
constexpr int32_t kBackQuote = 0x60;

// The message handed to the window's parent.
void ToParent(ifaces::cIGZWin *window, WindowMessage *message)
{
    static_cast<ifaces::cIGZWin *>(window->GetParent())->DoMessage(message);
}

} // namespace

bool cInputEditFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != cIGZWinMessageFilter::kIid) return false;
    *out = static_cast<cIGZWinMessageFilter *>(this);
    AddRef();
    return true;
}

uint32_t cInputEditFilter::AddRef()
{
    return cRZRefCount::AddRef();
}

uint32_t cInputEditFilter::Release()
{
    return cRZRefCount::Release();
}

bool cInputEditFilter::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kCloseMessage) {
        ToParent(window, message);
        return false;
    }
    if (message->id != kKeyMessage || (message->param1 != kEscape && message->param1 != kBackQuote)) return false;
    ToParent(window, message);
    return true;
}

bool __fastcall cInputEditFilterAdapters::QueryInterface(cInputEditFilter *self, void *, uint32_t riid, void **out)
{
    return self->cInputEditFilter::QueryInterface(riid, out);
}

bool __fastcall cInputEditFilterAdapters::FilterMessage(cInputEditFilter *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->cInputEditFilter::FilterMessage(window, message);
}

cInputEditFilter *__fastcall cInputEditFilterAdapters::DeletingDestructor(cInputEditFilter *self, void *, uint32_t flags)
{
    self->cInputEditFilter::~cInputEditFilter();
    if (flags & 1) ::operator delete(self, sizeof(*self));
    return self;
}
