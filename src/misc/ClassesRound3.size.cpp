#include "misc/ClassesRound3.h"

#include <new>

#include "ifaces/cTSImgFileFilterInner.h"
#include "game/game.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZHTTPFtpClient.h"

// Size-built members of src/misc/ClassesRound3.h.

// ---- cCompletionObj ----

bool cCompletionObj::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    if (iid == 1) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cCompletionObj::Release()
{
    const uint32_t count = mRefCount - 1;
    mRefCount = count;
    if (count != 0) return count;
    delete this;
    return 0;
}

// ---- cHitSem ----

bool cHitSem::QueryInterface(uint32_t iid, void **out)
{
    switch (iid) {
    case kIid:
        *out = this;
        AddRef();
        return true;
    case 1:
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

bool cHitSem::GetName(cIGZString &out)
{
    out.Copy(mName);
    return true;
}

// ---- cRZFTPClientLowLevel ----

uint32_t cRZFTPClientLowLevel::Release()
{
    uint32_t count = mRefCount;
    if (count > 1) {
        mRefCount = --count;
        return count;
    }
    Destroy();
    return 0;
}

cRZFTPClientLowLevel::~cRZFTPClientLowLevel()
{
    cRZFTPClientLowLevelAdapters::Destruct(reinterpret_cast<rzftp::cRZFTPClientLowLevel *>(this), nullptr);
}

void cRZFTPClientLowLevel::Destroy()
{
    cRZFTPClientLowLevelAdapters::Shutdown(reinterpret_cast<rzftp::cRZFTPClientLowLevel *>(this), nullptr);
    delete this;
}

// ---- cTSImgFileFilter ----

bool cTSImgFileFilter::QueryInterface(uint32_t iid, void **out)
{
    if (out && iid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

bool cTSImgFileFilter::Accept(void *file)
{
    if (mInner && mInner->UnidentifiedSlot10(file)) return true;
    return false;
}

// ---- cRZFTPClient ----

bool cRZFTPClient::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    if (iid == 1) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cRZFTPClient::Release()
{
    uint32_t count = mRefCount;
    if (count > 1) {
        mRefCount = --count;
        return count;
    }
    Destroy();
    return 0;
}

cRZFTPClient::~cRZFTPClient()
{
    cRZFTPClientAdapters::Destruct(reinterpret_cast<rzftp::cRZFTPClient *>(this), nullptr);
}

void cRZFTPClient::Destroy()
{
    cRZFTPClientAdapters::Shutdown(reinterpret_cast<rzftp::cRZFTPClient *>(this), nullptr);
    delete this;
}
