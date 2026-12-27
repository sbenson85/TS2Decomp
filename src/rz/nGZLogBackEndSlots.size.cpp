// The output back end's small slots, the text formatter's name setter and the service's OnTick (nGZLog; first
// reimplemented as src/gz/GZLog.size.cpp, merged here by lane LZ).
#include "rz/nGZLog.h"

namespace nGZLog {

namespace {
constexpr uint32_t kIdUnknown = 1; // cIGZUnknown
} // namespace

bool cOutputBackEnd::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kIdUnknown:
    case cIOutputBackEnd::kIid:
        *out = static_cast<cIOutputBackEnd *>(this);
        AddRef();
        return true;
    default:
        return false;
    }
}

uint32_t cOutputBackEnd::Release()
{
    // A signed compare: a count with the top bit set takes the delete path.
    if (static_cast<int32_t>(mRefCount) > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cOutputBackEnd::AcceptFirst(cIGZLogRecord *record)
{
    if (!mEnabled || !mFormatter) return false;
    if (mFilter && !mFilter->AcceptFirst(record)) return false;
    return true;
}

bool cOutputBackEnd::Accept(cIGZLogRecord *record)
{
    if (!mEnabled || !mFormatter) return false;
    if (mFilter && !mFilter->Accept(record)) return false;
    return true;
}

std::string *cOutputBackEnd::SetName(const char *name) { return &mText.mString.assign(name); }

const char *cOutputBackEnd::Name() { return mText.mString.c_str(); }

void cOutputBackEnd::SetSynchronous(uint8_t synchronous) { mSynchronous = synchronous; }

bool cOutputBackEnd::FlushDue()
{
    // ORIGINAL-BUG: the division by mInterval is unguarded (0xc9f446 idiv), so SetFlushInterval(0) makes the next
    // record raise a divide fault. The count goes up before the division, so the fault leaves it advanced.
    const uint32_t old = mCounter;
    mCounter = old + 1;
    return static_cast<int32_t>(old) % mInterval == 0;
}

int32_t cOutputBackEnd::GroupLevel(const char *group)
{
    if (!mFilter) return 0;
    cRZAutoRefCount<cIGZLogFilterGroupLevels> levels;
    mFilter->QueryInterface(cIGZLogFilterGroupLevels::kIid, levels.AsPPVoid());
    // ORIGINAL-BUG: the answer is not checked: a filter without the group-levels face faults here.
    return levels->GroupLevel(group);
}

// ---- the hook rows' entry points for the base's slots (the rest are in nGZLogOutput.cpp) ----

bool __fastcall cOutputBackEndAdapters::QueryInterface(cOutputBackEnd *self, void *, uint32_t riid, void **out)
{
    return self->cOutputBackEnd::QueryInterface(riid, out);
}
uint32_t __fastcall cOutputBackEndAdapters::Release(cOutputBackEnd *self) { return self->cOutputBackEnd::Release(); }
bool __fastcall cOutputBackEndAdapters::AcceptFirst(cOutputBackEnd *self, void *, cIGZLogRecord *record)
{
    return self->cOutputBackEnd::AcceptFirst(record);
}
bool __fastcall cOutputBackEndAdapters::Accept(cOutputBackEnd *self, void *, cIGZLogRecord *record)
{
    return self->cOutputBackEnd::Accept(record);
}
std::string *__fastcall cOutputBackEndAdapters::SetName(cOutputBackEnd *self, void *, const char *name)
{
    return self->cOutputBackEnd::SetName(name);
}
const char *__fastcall cOutputBackEndAdapters::Name(cOutputBackEnd *self) { return self->cOutputBackEnd::Name(); }
void __fastcall cOutputBackEndAdapters::SetSynchronous(cOutputBackEnd *self, void *, uint8_t synchronous)
{
    self->cOutputBackEnd::SetSynchronous(synchronous);
}
bool __fastcall cOutputBackEndAdapters::FlushDue(cOutputBackEnd *self) { return self->cOutputBackEnd::FlushDue(); }
int32_t __fastcall cOutputBackEndAdapters::GroupLevel(cOutputBackEnd *self, void *, const char *group)
{
    return self->cOutputBackEnd::GroupLevel(group);
}

std::string *cGZLogFormatterText::SetName(const char *name)
{
    return &mName.mString.assign(name);
}

bool cService::OnTick(uint32_t arg)
{
    // Through the cIService face (slots 26 and 29), as the game dispatches them.
    cIService *service = this;
    service->SetFrame(arg);
    service->FlushOutputs();
    return true;
}

} // namespace nGZLog
