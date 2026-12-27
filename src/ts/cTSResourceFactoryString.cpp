#include "ts/cTSResourceFactoryString.h"

#include "game/vtable.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZStringResource.h"
#include "ts/cTSStringSet.h"

#include <new>

namespace {

constexpr uint32_t kPersistServiceId = 0x056b906e;
constexpr uint32_t kPersistResourceManagerIid = 0x656b8efc;

struct ResourceManagerHolder {
    RZAutoRef ref{nullptr};

    ResourceManagerHolder()
    {
        if (cIGZFrameWork *framework = RZFramework()) {
            void *raw = nullptr;
            framework->GetSystemService(kPersistServiceId, kPersistResourceManagerIid, &raw);
            ref.mObject = static_cast<cIGZUnknown *>(raw);
        }
    }
    ~ResourceManagerHolder() { ref.ReleaseObject(); }
    cIGZUnknown *Get() const { return static_cast<cIGZUnknown *>(ref.mObject); }
};

struct StringSetHolder {
    cITSStringSet *ptr = nullptr;
    ~StringSetHolder()
    {
        if (ptr) ptr->Release();
    }
};

struct StringResourceHolder {
    cRZStringResource *ptr = nullptr;
    explicit StringResourceHolder(cRZStringResource *p) : ptr(p)
    {
        if (ptr) ptr->AddRef();
    }
    ~StringResourceHolder()
    {
        if (ptr) ptr->Release();
    }
};

cGZPersistResourceKey MakeStringSetKey(const cGZPersistResourceKey &key)
{
    cGZPersistResourceKey setKey = key;
    setKey.type = cTSStringSet::kTypeSTR;
    setKey.instance = key.instance >> 16;
    return setKey;
}

} // namespace

// 0x1eb9e0
cTSResourceFactoryString *__cdecl cTSResourceFactoryString::Create()
{
    return new cTSResourceFactoryString();
}

// slot 0, folded 0x1ee220
bool cTSResourceFactoryString::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kPersistFactoryIid && riid != kTsPersistFactoryIid) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2, folded 0x1ee2f0
uint32_t cTSResourceFactoryString::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// slot 7, folded 0x1ebf10
cGZRawBool cTSResourceFactoryString::GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                 uint32_t a4, uint32_t a5)
{
    return GetPrivateResource(key, riid, out, a4, a5);
}

// slot 8, 0x1ebc00
cGZRawBool cTSResourceFactoryString::GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                        uint32_t a4, uint32_t /*a5*/)
{
    ResourceManagerHolder rm;
    StringSetHolder stringSet;
    cGZPersistResourceKey setKey = MakeStringSetKey(key);
    void *rawSet = nullptr;
    const uint8_t gotSet = As<ifaces::cIGZPersistResourceManager>(rm.Get())->GetResource(
        &setKey, cITSStringSet::kIid, &rawSet, 0, 0);
    stringSet.ptr = static_cast<cITSStringSet *>(rawSet);
    if (!gotSet) return 0;

    StringResourceHolder res(new cRZStringResource());
    const int32_t language = static_cast<signed char>(static_cast<uint8_t>(a4) - 1);
    const uint32_t index = static_cast<uint16_t>(key.instance);
    if (!stringSet.ptr->GetStringInto(res.ptr, index, language)) return 0;
    return res.ptr->QueryInterface(riid, out) ? 1u : 0u;
}

// slot 9, 0x1eb1a0
cTSResourceFactoryString *cTSResourceFactoryString::DeletingDestructor(uint32_t flags)
{
    this->cTSResourceFactoryString::~cTSResourceFactoryString();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

// 0x1eba10
cTSResourceFactoryStringDescription *__cdecl cTSResourceFactoryStringDescription::Create()
{
    return new cTSResourceFactoryStringDescription();
}

// slot 0, folded 0x1ee220
bool cTSResourceFactoryStringDescription::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kPersistFactoryIid && riid != kTsPersistFactoryIid) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2, folded 0x1ee2f0
uint32_t cTSResourceFactoryStringDescription::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// slot 7, folded 0x1ebf10
cGZRawBool cTSResourceFactoryStringDescription::GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                            uint32_t a4, uint32_t a5)
{
    return GetPrivateResource(key, riid, out, a4, a5);
}

// slot 8, 0x1ebd90
cGZRawBool cTSResourceFactoryStringDescription::GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid,
                                                                   void **out, uint32_t /*a4*/, uint32_t /*a5*/)
{
    ResourceManagerHolder rm;
    StringSetHolder stringSet;
    cGZPersistResourceKey setKey = MakeStringSetKey(key);
    void *rawSet = nullptr;
    const uint8_t gotSet = As<ifaces::cIGZPersistResourceManager>(rm.Get())->GetResource(
        &setKey, cITSStringSet::kIid, &rawSet, 0, 0);
    stringSet.ptr = static_cast<cITSStringSet *>(rawSet);
    if (!gotSet) return 0;

    StringResourceHolder res(new cRZStringResource());
    const uint32_t index = static_cast<uint16_t>(key.instance);
    if (!stringSet.ptr->GetComment(res.ptr, index, -1)) return 0;
    return res.ptr->QueryInterface(riid, out) ? 1u : 0u;
}

// slot 9, 0x1eb1d0
cTSResourceFactoryStringDescription *cTSResourceFactoryStringDescription::DeletingDestructor(uint32_t flags)
{
    this->cTSResourceFactoryStringDescription::~cTSResourceFactoryStringDescription();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

cGZRawBool __fastcall cTSResourceFactoryStringAdapters::StringGetPrivateResource(cTSResourceFactoryString *self, void *,
                                                                                 const cGZPersistResourceKey &key,
                                                                                 uint32_t riid, void **out, uint32_t a4,
                                                                                 uint32_t a5)
{
    return self->cTSResourceFactoryString::GetPrivateResource(key, riid, out, a4, a5);
}

cTSResourceFactoryString *__fastcall cTSResourceFactoryStringAdapters::StringDeletingDestructor(
    cTSResourceFactoryString *self, void *, uint32_t flags)
{
    return self->cTSResourceFactoryString::DeletingDestructor(flags);
}

cGZRawBool __fastcall cTSResourceFactoryStringAdapters::DescriptionGetPrivateResource(
    cTSResourceFactoryStringDescription *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out,
    uint32_t a4, uint32_t a5)
{
    return self->cTSResourceFactoryStringDescription::GetPrivateResource(key, riid, out, a4, a5);
}

cTSResourceFactoryStringDescription *__fastcall cTSResourceFactoryStringAdapters::DescriptionDeletingDestructor(
    cTSResourceFactoryStringDescription *self, void *, uint32_t flags)
{
    return self->cTSResourceFactoryStringDescription::DeletingDestructor(flags);
}
