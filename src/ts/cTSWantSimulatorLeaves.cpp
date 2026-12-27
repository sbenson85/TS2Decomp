// cTSWantSimulator bottom-up leaf helpers (lane 261221aa):
//   0x483930 WantRefList::Assign
//   0x484fe0 WantCopyMemoryNodes
//   0x4850c0 WantRefList::AssignFromMemoryNodes
//   0x487b90 WantCompareByWeightDesc
//   0x487bc0 WantCompareByIdAsc
//   0x491e80 WantBuildInstanceParam
//   0x498d20 WantQuoteCsv
//   0x499110 WantLerpFactor
//   0x54add0 WantGetSecondaryAspiration
//   0x551220 WantMemoryStore::CollectMatchingMemories
// (0x485a20 MemoryList::~MemoryList lives in cTSWantSimulator.cpp, hooked in src/hook/tables/cTSWantSimulator.cpp;
//  0x4841d0 _Insertion_sort and 0x484a50 _Adjust_heap are pure MSVC STL internals and stay unhooked.)
#include "ts/cTSWantSimulator.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace {

constexpr uint32_t kMaxRefListElements = 0x3fffffffu;
constexpr uint32_t kSecondaryAspirationTokenGuid = 0x53d08989u;

// Counted pointer assignment: skip self-assignment or identical pointer; otherwise AddRef new, store, Release old.
void AssignCountedSlot(void **to, void *const *from)
{
    if (from == to) return;
    void *const incoming = *from;
    void *const existing = *to;
    if (incoming == existing) return;
    if (incoming) As<::cIGZUnknown>(incoming)->AddRef();
    *to = incoming;
    if (existing) As<::cIGZUnknown>(existing)->Release();
}

// Releases counted pointers in [first, last).
void ReleaseRange(void *const *first, void *const *last)
{
    for (void *const *it = first; it != last; ++it)
        if (*it) As<::cIGZUnknown>(*it)->Release();
}

// Copies `count` counted pointers into `dest`, rolling back already-copied elements on throw.
void **CopyCountedN(void *const *from, uint32_t count, void **dest)
{
    void **out = dest;
    try {
        for (; count != 0; --count, ++from) {
            void *const object = *from;
            *out = object;
            if (object) As<::cIGZUnknown>(object)->AddRef();
            ++out;
        }
    } catch (...) {
        ReleaseRange(dest, out);
        throw;
    }
    return out;
}

// std::vector::_Clear_and_reserve_geometric for allocator-service backed WantRefList (0x498990).
void ClearAndReserveGeometric(WantRefList &list, uint32_t required)
{
    if (required > kMaxRefListElements) std::_Xlength_error("vector too long");
    const uint32_t capacity = static_cast<uint32_t>(list.mEnd - list.mFirst);
    uint32_t newCapacity = kMaxRefListElements;
    if (capacity <= kMaxRefListElements - (capacity >> 1)) {
        newCapacity = capacity + (capacity >> 1);
        if (newCapacity < required) newCapacity = required;
    }
    if (list.mFirst) {
        ReleaseRange(list.mFirst, list.mLast);
        FreeThroughAllocatorService(list.mFirst, capacity);
        list.mFirst = nullptr;
        list.mLast = nullptr;
        list.mEnd = nullptr;
    }
    GZServiceAllocatorBase allocator;
    void **const block = static_cast<void **>(GZServiceAllocatorBase::AllocateWords(allocator, newCapacity));
    list.mFirst = block;
    list.mLast = block;
    list.mEnd = block + newCapacity;
}

bool HasCompatibleParam(cITSWantInstance *memory, const WantInstanceParam *param)
{
    const WantInstanceParam *const first = memory->GetParam();
    if (first->kind != param->kind || param->value == 0) return true;
    const WantInstanceParam *const second = memory->GetParam();
    if (second->value == 0) return param->kind == 2;
    return second->value == param->value;
}

} // namespace

// 0x483930 (__thiscall, ret 8)
void WantRefList::Assign(void **first, uint32_t count)
{
    const uint32_t capacity = static_cast<uint32_t>(mEnd - mFirst);
    if (count > capacity) {
        ClearAndReserveGeometric(*this, count);
        mLast = CopyCountedN(first, count, mFirst);
        return;
    }

    const uint32_t size = static_cast<uint32_t>(mLast - mFirst);
    if (count > size) {
        void **to = mFirst;
        for (; to != mLast; ++to, ++first) AssignCountedSlot(to, first);
        mLast = CopyCountedN(first, count - size, mLast);
        return;
    }

    void **to = mFirst;
    void **const newLast = mFirst + count;
    for (; count != 0; --count, ++to, ++first) AssignCountedSlot(to, first);
    ReleaseRange(newLast, mLast);
    mLast = newLast;
}

// 0x484fe0 (__cdecl): copies `count` node->memory pointers from the intrusive list starting at `first` into `dest`.
// `ownerList` is the owning WantRefList kept on the original unwind frame (preserved for ABI).
void **__cdecl WantCopyMemoryNodes(MemoryNode *first, uint32_t count, void **dest, void *ownerList)
{
    (void)ownerList;
    void **out = dest;
    try {
        for (; count != 0; --count) {
            void *const object = first->memory;
            *out = object;
            if (object) As<::cIGZUnknown>(object)->AddRef();
            first = first->next;
            ++out;
        }
    } catch (...) {
        ReleaseRange(dest, out);
        throw;
    }
    return out;
}

// 0x4850c0 (__thiscall, ret 8)
void WantRefList::AssignFromMemoryNodes(MemoryNode *first, MemoryNode *last)
{
    uint32_t count = 0;
    for (MemoryNode *node = first; node != last; node = node->next) ++count;

    const uint32_t capacity = static_cast<uint32_t>(mEnd - mFirst);
    if (count > capacity) {
        ClearAndReserveGeometric(*this, count);
        mLast = WantCopyMemoryNodes(first, count, mFirst, this);
        return;
    }

    const uint32_t size = static_cast<uint32_t>(mLast - mFirst);
    if (count > size) {
        MemoryNode *node = first;
        for (void **to = mFirst; to != mLast; ++to, node = node->next) {
            void *const mem = node->memory;
            AssignCountedSlot(to, &mem);
        }
        mLast = WantCopyMemoryNodes(node, count - size, mLast, this);
        return;
    }

    MemoryNode *node = first;
    void **to = mFirst;
    void **const newLast = mFirst + count;
    for (; count != 0; --count, ++to, node = node->next) {
        void *const mem = node->memory;
        AssignCountedSlot(to, &mem);
    }
    ReleaseRange(newLast, mLast);
    mLast = newLast;
}

// 0x487bc0 (__cdecl): ascending signed id comparator (calls cITSWantInstance::GetId, slot 24).
bool __cdecl WantCompareByIdAsc(cITSWantInstance *a, cITSWantInstance *b)
{
    const int32_t idA = static_cast<int32_t>(a->GetId());
    const int32_t idB = static_cast<int32_t>(b->GetId());
    return idA < idB;
}

// 0x487b90 (__cdecl): descending float weight comparator (calls cITSWantInstance::GetWeight, slot 25).
bool __cdecl WantCompareByWeightDesc(cITSWantInstance *a, cITSWantInstance *b)
{
    const float weightA = a->GetWeight();
    const float weightB = b->GetWeight();
    return weightA > weightB;
}

// 0x498d20 (__cdecl): copies `in` into uninitialised `out`, doubles `"` to `""`, and wraps non-empty text in quotes.
cRZString *__cdecl WantQuoteCsv(cRZString *out, const cRZString *in)
{
    out->Construct(*in);
    const cRZString quote("\"");
    const cRZString doubled("\"\"");
    int32_t pos = out->Find(quote, 0, true);
    while (pos != -1) {
        out->mString.replace(static_cast<size_t>(pos), 1, doubled.mString);
        pos = out->Find(quote, static_cast<uint32_t>(pos) + static_cast<uint32_t>(doubled.mString.size()), true);
    }
    if (!out->mString.empty()) {
        out->mString = quote.mString + out->mString + quote.mString;
    }
    return out;
}

// 0x499110 (__cdecl): clamped linear interpolation factor for `value` within [min, max].
float __cdecl WantLerpFactor(int32_t min, int32_t max, int32_t value)
{
    if (value < min) return 0.0f;
    if (value > max) return 1.0f;
    if (max == min) return 1.0f; // here value == min == max; matches original's value == max check
    const int32_t num = static_cast<int32_t>(static_cast<uint32_t>(value) - static_cast<uint32_t>(min));
    const int32_t den = static_cast<int32_t>(static_cast<uint32_t>(max) - static_cast<uint32_t>(min));
    return static_cast<float>(num) / static_cast<float>(den);
}

// 0x54add0 (__cdecl): secondary aspiration token property 0 from person's inventory, or -1 if absent.
int16_t __cdecl WantGetSecondaryAspiration(ifaces::cITSPerson *person)
{
    cITSInventory *const inv = As<cITSInventory>(person->GetSimInventory());
    cITSInventory::Iterator found = inv->FindToken(kSecondaryAspirationTokenGuid, 0, 0, 0xffff, false, 0);
    const cITSInventory::Iterator end = inv->TokensEnd();
    if (found == end) return -1;
    cRZAutoRefCount<cITSInventoryToken> token(*found);
    return static_cast<int16_t>(token->GetProperty(0));
}

// 0x551220 (__thiscall, ret 0xc): collects non-transient memories for `wantNode`'s definition id that match `wantNode`
// and have a parameter compatible with `param`.
void WantMemoryStore::CollectMatchingMemories(cITSWantNode *wantNode, const WantInstanceParam *param, MemoryList *out)
{
    const uint32_t guid = wantNode->GetDefinition()->GetId();
    MemoryList &list = byGuid[guid];
    for (MemoryNode *node = list.head->next; node != list.head; node = node->next) {
        cITSWantInstance *const mem = As<::cITSWantInstance>(node->memory);
        if (mem->IsTransient()) continue;
        if (!wantNode->Matches(mem)) continue;
        if (!HasCompatibleParam(mem, param)) continue;
        cRZAutoRefCount<cITSWantInstance> held(mem);
        out->Append(node->memory);
    }
}

// 0x491e80 (__stdcall): constructs `out` from `node` and optional ancestor `parent`.
WantInstanceParam *__stdcall WantBuildInstanceParam(WantInstanceParam *out, cITSWantInstance *parent, cITSWantNode *node)
{
    out->Construct();
    const uint32_t kind = node->GetSubjectType();
    out->kind = kind;
    switch (kind) {
    case 0:
        out->extra = static_cast<int16_t>(node->GetIntegerField());
        return out;
    case 1:
        if (node->InheritsSubject()) {
            for (cITSWantInstance *cur = parent; cur; cur = cur->GetParentInstance()) {
                const WantInstanceParam *const p = cur->GetParam();
                if (p->kind == 1) {
                    out->value = static_cast<uint16_t>(p->value);
                    break;
                }
            }
        }
        if (const uint32_t extra = node->GetIntegerField(); extra != 0) out->extra = static_cast<int16_t>(extra);
        break;
    case 2:
        if (node->InheritsSubject()) {
            for (cITSWantInstance *cur = parent; cur; cur = cur->GetParentInstance()) {
                const WantInstanceParam *const p = cur->GetParam();
                if (p->kind == 2 && p->value != 0) {
                    out->value = p->value;
                    break;
                }
            }
        }
        if (const uint32_t obj = node->GetObjectField(); obj != 0) out->value = obj;
        if (const uint32_t extra = node->GetIntegerField(); extra != 0) out->extra = static_cast<int16_t>(extra);
        break;
    case 3:
        if (node->InheritsSubject()) {
            for (cITSWantInstance *cur = parent; cur; cur = cur->GetParentInstance()) {
                cITSWantNode *const curNode = cur->GetWantNode();
                if (curNode->GetSubjectType() == 3) {
                    out->value = curNode->GetObjectField();
                    break;
                }
            }
        }
        if (const uint32_t obj = node->GetObjectField(); obj != 0) out->value = obj;
        if (const uint32_t extra = node->GetIntegerField(); extra != 0) out->extra = static_cast<int16_t>(extra);
        break;
    case 4:
        if (node->InheritsSubject()) {
            for (cITSWantInstance *cur = parent; cur; cur = cur->GetParentInstance()) {
                const WantInstanceParam *const p = cur->GetParam();
                if (p->kind == 4) {
                    out->value = static_cast<uint16_t>(p->value);
                    break;
                }
            }
        }
        if (const uint32_t obj = node->GetObjectField(); obj != 0) out->value = static_cast<uint16_t>(obj);
        if (const int16_t extra = static_cast<int16_t>(node->GetIntegerField()); extra != 0) out->extra = extra;
        break;
    case 5:
    case 6:
        if (node->InheritsSubject()) {
            for (cITSWantInstance *cur = parent; cur; cur = cur->GetParentInstance()) {
                const WantInstanceParam *const p = cur->GetParam();
                if (p->kind == kind) {
                    out->value = p->value;
                    break;
                }
            }
        }
        if (const uint32_t obj = node->GetObjectField(); obj != 0) out->value = obj;
        if (const int16_t extra = static_cast<int16_t>(node->GetIntegerField()); extra != 0) out->extra = extra;
        break;
    default:
        break;
    }
    return out;
}
