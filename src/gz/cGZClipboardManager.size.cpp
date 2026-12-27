#include "gz/cGZClipboardManager.h"
#include "game/vtable.h"

#include "game/game.h"
#include "ifaces/cIGZCriticalSection.h"

#include <new>

namespace {

using Clip = cIGZClipboard;

// Holds the manager's lock through its cIGZCriticalSection vtable, as the original does.
struct Locked {
    explicit Locked(cRZCriticalSection *lock) : mLock(As<ifaces::cIGZCriticalSection>(lock)) { mLock->Lock(); }
    ~Locked() { mLock->Unlock(); }
    ifaces::cIGZCriticalSection *mLock;
};

} // namespace

// ---- cGZClipboardManager ---------------------------------------------------------------------------------------------

cGZClipboardManager::cGZClipboardManager()
    : rz::cRZSystemService(kServiceId, kPriority), mInitialised(false), mLockedRefCount(0)
{
}

// The members in reverse order (the lock, then the map), then the service part.
cGZClipboardManager::~cGZClipboardManager() = default;

bool cGZClipboardManager::QueryInterface(uint32_t riid, void **ppv)
{
    Locked lock(&mLock);
    if (riid == kInterfaceId) {
        *ppv = static_cast<cIGZClipboardManager *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, ppv);
}

uint32_t cGZClipboardManager::AddRef()
{
    Locked lock(&mLock);
    uint32_t count = mLockedRefCount + 1;
    mLockedRefCount = count;
    return count;
}

uint32_t cGZClipboardManager::Release()
{
    {
        Locked lock(&mLock);
        uint32_t count = mLockedRefCount;
        if (count > 1) {
            --count;
            mLockedRefCount = count;
            return count; // the lock is released on the way out
        }
    }
    // Last reference: shut down, then delete (the deleting destructor in the +8 face's slot 3).
    Shutdown();
    delete this;
    return 0;
}

bool cGZClipboardManager::Init()
{
    Locked lock(&mLock);
    if (!mInitialised) {
        mInitialised = true;
        Clip *const clip = new cGZClipboardManagerClipboard;
        clip->AddRef();
        clip->SetId(0);
        clip->Init();
        mClipboards.insert(cGZClipboardMap::value_type(0, clip));
    }
    return true;
}

bool cGZClipboardManager::Shutdown()
{
    Locked lock(&mLock);
    if (mInitialised) {
        mInitialised = false;
        RemoveClipboard(kAll);
    }
    return true;
}

// ---- slots 5..20 -----------------------------------------------------------------------------------------------------

uint32_t cGZClipboardManager::GetCount()
{
    Locked lock(&mLock);
    return static_cast<uint32_t>(mClipboards.size());
}

Clip *cGZClipboardManager::GetClipboard(uint32_t id)
{
    Locked lock(&mLock);
    auto it = mClipboards.find(id);
    return it == mClipboards.end() ? nullptr : it->second;
}

uint32_t cGZClipboardManager::GetClipboards(Clip **out, uint32_t *count)
{
    Locked lock(&mLock);
    uint32_t size = static_cast<uint32_t>(mClipboards.size());
    if (!out) {
        *count = size;
        return size;
    }
    if (*count < size) size = *count;
    *count = size;
    uint32_t copied = 0;
    if (size) {
        auto it = mClipboards.begin();
        do {
            Clip *clip = it->second;
            clip->AddRef();
            out[copied++] = clip;
            ++it;
        } while (copied < *count);
    }
    return *count;
}

bool cGZClipboardManager::AddClipboard(Clip *clip)
{
    Locked lock(&mLock);
    uint32_t id = clip->GetId();
    RemoveClipboard(id); // replace an existing one
    clip->AddRef();
    clip->Init();
    mClipboards.insert(cGZClipboardMap::value_type(id, clip));
    return true;
}

bool cGZClipboardManager::RemoveClipboard(uint32_t id)
{
    Locked lock(&mLock);
    cGZClipboardMap &map = mClipboards;
    if (id == kAll) {
        for (auto it = map.begin(); it != map.end(); ++it) {
            Clip *clip = it->second;
            clip->Shutdown();
            clip->Release();
        }
        map.clear();
        return true;
    }
    auto it = map.find(id);
    if (it == map.end()) return false;
    Clip *clip = it->second;
    clip->Shutdown();
    clip->Release();
    map.erase(it);
    return true;
}

bool cGZClipboardManager::DetachClipboard(Clip *clipboard)
{
    Locked lock(&mLock);
    cGZClipboardMap &map = mClipboards;
    for (auto it = map.begin(); it != map.end(); ++it) {
        if (it->second != clipboard) continue;
        clipboard->Shutdown();
        clipboard->Release();
        map.erase(it);
        return true;
    }
    return false;
}

// 11..20 -----------------------------------------------------------------------------------------

bool cGZClipboardManager::HasFormat(uint32_t format, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAny) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) {
            if (it->second->HasFormat(format)) return true;
        }
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->HasFormat(format);
}

uint32_t cGZClipboardManager::GetFormats(uint32_t *formats, uint32_t *count, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAll) {
        uint32_t total = 0;
        if (*count != 0) {
            auto it = mClipboards.begin();
            for (;;) {
                if (it == mClipboards.end()) break;
                uint32_t remaining = *count - total;
                total += it->second->GetFormats(formats + total, &remaining);
                ++it;
                if (total >= *count) break;
            }
        }
        *count = total;
        return *count;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return *count;
    return clip->GetFormats(formats, count);
}

uint32_t cGZClipboardManager::FindClipboardWithFormat(uint32_t format)
{
    Locked lock(&mLock);
    for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) {
        if (it->second->HasFormat(format)) return it->first;
    }
    return kNone;
}

bool cGZClipboardManager::QueryData(uint32_t format, uint32_t iid, void **out, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAny) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) {
            if (it->second->QueryData(format, iid, out)) return true;
        }
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->QueryData(format, iid, out);
}

bool cGZClipboardManager::SetData(cIGZClipboardData *data, bool clear, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAll) {
        // The results are ignored and the answer is false.
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) it->second->SetData(data, clear);
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->SetData(data, clear);
}

bool cGZClipboardManager::RemoveData(uint32_t format, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAll) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) it->second->RemoveData(format);
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    clip->RemoveData(format);
    return true;
}

bool cGZClipboardManager::UnidentifiedClipboardSlot16(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAny) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) {
            if (it->second->UnidentifiedSlot16(a1, a2, a3)) return true;
        }
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->UnidentifiedSlot16(a1, a2, a3);
}

bool cGZClipboardManager::GetText(cIGZString *out, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAny) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) {
            if (it->second->GetText(out)) return true;
        }
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->GetText(out);
}

bool cGZClipboardManager::UnidentifiedClipboardSlot18(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t /*unused*/, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAll) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) it->second->UnidentifiedSlot18(a1, a2, a3, 1u);
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->UnidentifiedSlot18(a1, a2, a3, 1u);
}

bool cGZClipboardManager::SetText(const cIGZString *text, bool clear, uint32_t id)
{
    Locked lock(&mLock);
    if (id == kAll) {
        for (auto it = mClipboards.begin(); it != mClipboards.end(); ++it) it->second->SetText(*text, clear);
        return false;
    }
    Clip *clip = GetClipboard(id);
    if (!clip) return false;
    return clip->SetText(*text, clear);
}

// ---- adapters --------------------------------------------------------------------------------------------------------

cGZClipboardManager *__fastcall cGZClipboardManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZClipboardManager;
}
