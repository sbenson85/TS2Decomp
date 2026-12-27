#include "ts/cEdithObjectFunctionTable.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <cstring>
#include <new>

cEdithObjectFunctionTable *cEdithObjectFunctionTable::Create()
{
    auto *table = new (std::nothrow) cEdithObjectFunctionTable;
    if (table) table->mFunctions.reserve(kInitialCapacity);
    return table;
}

bool cEdithObjectFunctionTable::QueryInterface(uint32_t riid, void **out)
{
    // The answer is referenced through its own face (the +4 face's AddRef is the same body behind an adjustor).
    if (riid == kClassId || riid == kSerializableIid) {
        cIEdithObjectFunctionTable *face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    if (riid == cTSPersistResourceImpl::kIidUnknown || riid == cTSPersistResourceImpl::kIidPersistResource) {
        cTSPersistResourceImpl *face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return false;
}

uint32_t cEdithObjectFunctionTable::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cEdithObjectFunctionTable::Write(ifaces::cIGZOStream *stream)
{
    // The zero-filled name field is built in a heap block, as the game's is.
    const std::vector<uint8_t> header(kHeaderBytes);
    stream->SetVoid(header.data(), kHeaderBytes);
    stream->SetSint32(0);
    stream->SetSint32(0);
    stream->SetSint32(static_cast<int32_t>(kGZCLSID));
    stream->SetSint32(static_cast<int32_t>(mFunctions.size()));
    for (cEdithObjectFunction &function : mFunctions) function.Write(stream);
    return stream->GetError() == 0;
}

bool cEdithObjectFunctionTable::Read(ifaces::cIGZIStream *stream)
{
    stream->Skip(kHeaderBytes);
    int32_t unused[3];
    for (int32_t &word : unused) stream->GetSint32(&word);
    int32_t count = 0;
    stream->GetSint32(&count);
    // The entries read are appended to those already held.
    mFunctions.insert(mFunctions.end(), static_cast<uint32_t>(count), cEdithObjectFunction());
    for (cEdithObjectFunction &function : mFunctions) function.Read(stream);
    return stream->GetError() == 0;
}

uint32_t cEdithObjectFunctionTable::GetTreeId(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mFunctions.size()) return 0;
    return static_cast<uint16_t>(mFunctions[static_cast<uint32_t>(index)].GetTreeId());
}

uint32_t cEdithObjectFunctionTable::GetFalseTreeId(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mFunctions.size()) return 0;
    return static_cast<uint16_t>(mFunctions[static_cast<uint32_t>(index)].GetFalseTreeId());
}

void cEdithObjectFunctionTable::CopyFrom(cIEdithObjectFunctionTable *other)
{
    const uint32_t count = other->GetCount();
    mFunctions.resize(count);
    for (uint32_t i = 0; i < count; ++i) mFunctions[i].CopyFrom(other->GetFunction(static_cast<int32_t>(i)));
}

cIEdithObjectFunction *cEdithObjectFunctionTable::GetFunction(int32_t index)
{
    if (index < 0) return nullptr;
    // An index past the end grows the table with default entries.
    if (static_cast<uint32_t>(index) >= mFunctions.size()) mFunctions.resize(static_cast<uint32_t>(index) + 1);
    return &mFunctions[static_cast<uint32_t>(index)];
}
