#include "ts/cTSSceneGraphFileNameToResKeyConverter.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "sg/cSGResource.h"

#include <new>

namespace {

constexpr uint32_t kPersistResourceManagerServiceId = 0x056b906eu;
constexpr uint32_t kIidPersistResourceManager = 0x656b8efcu;

} // namespace

// slot 0, 0x1f6ba0
bool cTSSceneGraphFileNameToResKeyConverter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1u && riid != cIGZFileNameToResKeyConverter::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 1, shared 0x148fb0
uint32_t cTSSceneGraphFileNameToResKeyConverter::AddRef()
{
    return ++mRefCount;
}

// slot 2, shared 0x1f6db0
uint32_t cTSSceneGraphFileNameToResKeyConverter::Release()
{
    if (mRefCount < 2u) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// slot 3, shared 0x1f6b00
bool cTSSceneGraphFileNameToResKeyConverter::IsResourceFileName(const cIGZString * /*name*/, cIGZUnknown *segment)
{
    auto *dirSegment = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment);
    return dirSegment->GetExtensionMap() != nullptr;
}

// slot 4, 0x1f65d0
bool cTSSceneGraphFileNameToResKeyConverter::KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key,
                                                             cIGZUnknown *segment)
{
    auto *dirSegment = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment);
    cIGZPersistRESIDtoExtensionMap *extMap = dirSegment->GetExtensionMap();
    if (!extMap) return false;

    cRZString stem;
    cRZString ext;
    {
        cRZString full;
        full.mString.assign(name->Data(), name->Strlen());
        cRZFileName::SplitInto(&full, nullptr, nullptr, &stem, &ext);
    }

    uint32_t typeId = 0;
    if (!extMap->GetTypeForExtension(*ext.AsInterface(), &typeId)) return false;

    StringKeyParser::Result parsed{};
    const bool ok = StringKeyParser::ParseKey(&parsed, stem.ToChar(), typeId, nullptr);
    key->type = parsed.value;
    key->group = parsed.id;
    key->instance = parsed.hash24;
    key->resource = parsed.crc32;
    return ok;
}

// slot 5, 0x1f61f0
bool cTSSceneGraphFileNameToResKeyConverter::FileNameFromKey(const cGZPersistResourceKey *key, cIGZString *out,
                                                             cIGZString *extension, cIGZUnknown *segment)
{
    auto *dirSegment = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment);
    cIGZPersistRESIDtoExtensionMap *extMap = dirSegment->GetExtensionMap();
    if (!extMap) return false;

    const uint32_t typeId = key->type;
    if (!extMap->GetExtensionForType(typeId, extension)) return false;

    void *rmObj = nullptr;
    if (cIGZFrameWork *fw = RZFramework()) {
        reinterpret_cast<ifaces::cIGZFrameWork *>(fw)->GetSystemService(
            kPersistResourceManagerServiceId, kIidPersistResourceManager, &rmObj);
    }
    auto *rm = static_cast<cIGZPersistResourceManager *>(rmObj);
    if (!rm) return false;

    void *resObj = nullptr;
    const bool ok = static_cast<uint8_t>(rm->GetResource(*key, nGZSceneGraph::cISGResource::kIid, &resObj, 0, 0)) != 0;
    if (ok) {
        auto *sgRes = static_cast<nGZSceneGraph::cISGResource *>(resObj);
        out->FromChar(sgRes->GetName());
    }
    if (resObj) static_cast<cIGZUnknown *>(resObj)->Release();
    if (rm) rm->Release();
    return ok;
}

cTSSceneGraphFileNameToResKeyConverter *__fastcall cTSSceneGraphFileNameToResKeyConverterAdapters::Construct(
    void *memory, void *)
{
    return ::new (memory) cTSSceneGraphFileNameToResKeyConverter();
}

bool __fastcall cTSSceneGraphFileNameToResKeyConverterAdapters::QueryInterface(
    cTSSceneGraphFileNameToResKeyConverter *self, void *, uint32_t riid, void **out)
{
    return self->cTSSceneGraphFileNameToResKeyConverter::QueryInterface(riid, out);
}

bool __fastcall cTSSceneGraphFileNameToResKeyConverterAdapters::KeyFromFileName(
    cTSSceneGraphFileNameToResKeyConverter *self, void *, const cIGZString *name, cGZPersistResourceKey *key,
    cIGZUnknown *segment)
{
    return self->cTSSceneGraphFileNameToResKeyConverter::KeyFromFileName(name, key, segment);
}

bool __fastcall cTSSceneGraphFileNameToResKeyConverterAdapters::FileNameFromKey(
    cTSSceneGraphFileNameToResKeyConverter *self, void *, const cGZPersistResourceKey *key, cIGZString *out,
    cIGZString *extension, cIGZUnknown *segment)
{
    return self->cTSSceneGraphFileNameToResKeyConverter::FileNameFromKey(key, out, extension, segment);
}

cTSSceneGraphFileNameToResKeyConverter *__fastcall cTSSceneGraphFileNameToResKeyConverterAdapters::DeletingDestructor(
    cTSSceneGraphFileNameToResKeyConverter *self, void *, uint32_t flags)
{
    self->cTSSceneGraphFileNameToResKeyConverter::~cTSSceneGraphFileNameToResKeyConverter();
    if (flags & 1u) ::operator delete(self, sizeof(cTSSceneGraphFileNameToResKeyConverter));
    return self;
}
