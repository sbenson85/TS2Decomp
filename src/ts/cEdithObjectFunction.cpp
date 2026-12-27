#include "ts/cEdithObjectFunction.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

bool cEdithObjectFunction::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid && riid != kClassIid) return false;
    *out = static_cast<cIEdithObjectFunction *>(this);
    AddRef();
    return true;
}

uint32_t cEdithObjectFunction::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cEdithObjectFunction::Write(ifaces::cIGZOStream *stream)
{
    stream->SetSint16(mFalseTreeId);
    stream->SetSint16(mTreeId);
    return stream->GetError() == 0;
}

bool cEdithObjectFunction::Read(ifaces::cIGZIStream *stream)
{
    stream->GetSint16(&mFalseTreeId);
    stream->GetSint16(&mTreeId);
    return stream->GetError() == 0;
}

void cEdithObjectFunction::CopyFrom(cIEdithObjectFunction *other)
{
    mFalseTreeId = other->GetFalseTreeId();
    mTreeId = other->GetTreeId();
}
