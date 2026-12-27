#include "gz/cSGResource.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "sg/cSGResource.h"

#include <cstdint>
#include <new>

namespace nGZSceneGraph {

namespace {

// The vbptr (cSGResource +0x1c) seen from the slot bodies' `this` (cSGResource +0x30).
constexpr int kVbptrFromSecondary = cSGResource::kSecondaryOffset - 0x1c;

} // namespace

// 0xa3c3c0 (4 bytes): lea eax,[ecx-0x30]; ret
cSGResource *cSGResourceSubobject::GetOwner()
{
    return cSGResourceAdapters::Owner(this);
}

// 0xa3c3d0 (191 bytes): ret 4. The argument's QueryInterface gives p; then the virtual base's gives q. The
// result is 0 when both succeed and q equals p, else -1. Each non-null interface is released once.
// The original keeps p and q in a SEH frame whose cleanup releases them on unwind; this version releases
// them on the normal paths only, since nothing called here throws.
int32_t cSGResourceSubobject::CompareIdentity(void *other)
{
    void *p = nullptr;
    int32_t result = -1;
    if (static_cast<cIGZUnknown *>(other)->QueryInterface(cISGResource::kIid, &p)) {
        void *q = nullptr;
        cISGResource *base = GetOwner(); // through the vbptr at object +0x1c, as the original
        bool baseOk = base->QueryInterface(cISGResource::kIid, &q);
        if (baseOk && q == p) result = 0;
        if (q != nullptr) static_cast<cIGZUnknown *>(q)->Release();
    }
    if (p != nullptr) static_cast<cIGZUnknown *>(p)->Release();
    return result;
}

// 0xa3c4a0 (4 bytes): mov al,[ecx-7]; ret
uint8_t cSGResourceSubobject::GetFlag()
{
    return GetOwner()->mFlag;
}

// 0xa3c870 (10 bytes): mov al,[esp+4]; mov [ecx-7],al; ret 4. Only the low byte of the argument is stored.
void cSGResourceSubobject::SetFlag(uint8_t value)
{
    GetOwner()->mFlag = value;
}

// 0xa3c720 (32 bytes): ret 4. Returns the virtual base when the argument is null and the object pointer is
// not null (that is, this - 0x30 != 0, checked before the vbptr is read); otherwise null.
void *cSGResourceSubobject::GetVirtualBase(void *arg)
{
    if (arg != nullptr || GetOwner() == nullptr) return nullptr;
    // The original is cSGResource's own `index == 0 ? this : nullptr` compiled as the virtual base's slot, so it
    // reaches the vbptr from `this` (S - 0x14) rather than from the object; written the same way here, which keeps the
    // body byte-identical (the named conversion, static_cast<cISGResource *>(GetOwner()), compiles differently).
    const int *vbtable = *reinterpret_cast<const int *const *>(reinterpret_cast<uint8_t *>(this) - kVbptrFromSecondary);
    return reinterpret_cast<uint8_t *>(this) + vbtable[1] - kVbptrFromSecondary;
}

// 0xa3c770 (20 bytes): ret 4. The object's key (primary slot 3, GetKey) is copied to out; returns out.
void *cSGResourceSubobject::CopyKeyTo(void *out)
{
    new (out) cGZPersistResourceKey(static_cast<cIGZPersistResource *>(GetOwner())->GetKey());
    return out;
}

// 0xa3c6d0 (32 bytes): -1 when the resource has no segment or no key yet. Otherwise the segment's slot 21
// (GetRecordSize) answers for the resource's key (primary slot 3, GetKey).
uint32_t cSGResourceSubobject::ForwardKey()
{
    cSGResource *resource = GetOwner();
    if (resource->mSegment == nullptr || resource->mHasKey == 0) return 0xffffffffu;
    cGZPersistResourceKey key = static_cast<cIGZPersistResource *>(resource)->GetKey();
    return As<ifaces::cIGZPersistDBSegment>(resource->mSegment)->GetRecordSize(&key);
}

// 0xa3cdd0 (32 bytes): ret 4. Same pointer: nothing happens. Otherwise the new segment gains a reference
// before it is stored, and the old one, if any, is released. Always returns true (al = 1).
bool cSGResourceSubobject::SetResource(void *segment)
{
    cSGResource *resource = GetOwner();
    cIGZUnknown *old = resource->mSegment;
    if (segment != old) {
        auto *added = static_cast<cIGZUnknown *>(segment);
        if (added != nullptr) added->AddRef();
        resource->mSegment = added;
        if (old != nullptr) old->Release();
    }
    return true;
}

} // namespace nGZSceneGraph
