#pragma once
// Fixture for the ambience's difftests (tests/ts_audio_ambience_layer.cpp, _scene.cpp and _primitives.cpp): log lines by
// their text, property sets and primitives as C++ fakes, and the audio events' pool. The events go to svcfx's log.
//
// Property reads are not logged: a read has no side effect, so their order and number are not compared; what the values
// become is. Reference counts are compared after each operation (Refs), not the order of the counting.
#include "code_patch.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cITSAudioAmbiencePrimitive.h"
#include "audio/cTSAudioEvent.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "rz/RZFixedAllocator.h"
#include "rz/cRZStd.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ambfx {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::P;

inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline void LogText(const std::string &s)
{
    Ev(uint32_t(s.size()));
    for (char c : s) Ev(uint8_t(c));
}
inline void LogPoint(const nGZCompGeom::Vec3 &p) { Ev(Bits(p.x)), Ev(Bits(p.y)), Ev(Bits(p.z)); }

// ---- the log lines ----

// An object whose address a line may give (each side has its own): "<object>" in the log.
inline const void *gHidden;

// cRZStd's slot 2: the file, the line, the channel word, the level and the formatted text.
inline void __cdecl LogLine(cRZStd *self, uint32_t channel, uint32_t level, const char *format, ...)
{
    Ev(0x10600);
    LogText(self->mFile);
    Ev(self->mLine);
    Ev(channel);
    Ev(level);
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    std::string line = text;
    char address[16];
    snprintf(address, sizeof(address), "%08x", P(gHidden));
    if (const size_t at = gHidden ? line.find(address) : std::string::npos; at != std::string::npos) line.replace(at, 8, "<object>");
    LogText(line);
}
class LogCapture {
public:
    LogCapture() : mSlot(GameAddress<void *>(cRZStd::kVTable + 2 * 4)), mSaved(Patch(mSlot)), mOurs(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2}) {}
    ~LogCapture() { *mSlot = mSaved; }
    LogCapture(const LogCapture &) = delete;
    LogCapture &operator=(const LogCapture &) = delete;

private:
    static void *Patch(void **slot)
    {
        DWORD old;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        void *const saved = *slot;
        *slot = reinterpret_cast<void *>(&LogLine);
        return saved;
    }
    void **mSlot;
    void *mSaved;
    vtpair::MirrorSlots mOurs;
};

// ---- the game's operator new and delete are ours ----
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct Heap {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
};

// ---- a property set, and the persist resource it is ----
class FakePersist : public cIGZPersistResource {
public:
    cGZPersistResourceKey mKey{};
    int32_t mRefs = 1000;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return uint32_t(++mRefs); }
    uint32_t Release() override { return uint32_t(--mRefs); }
    cGZPersistResourceKey GetKey() override { return mKey; }
    bool SetKey(const cGZPersistResourceKey &) override { return false; }
    uint32_t GetType() override { return mKey.type; }
    uint32_t GetGroup() override { return mKey.group; }
    uint32_t GetInstance() override { return mKey.instance; }
    bool SetType(uint32_t) override { return false; }
    bool SetGroup(uint32_t) override { return false; }
    bool SetInstance(uint32_t) override { return false; }
    uint32_t GetRefCount() override { return uint32_t(mRefs); }
};

class FakeProperties : public cIGZPropertySetString {
public:
    std::map<std::string, std::unique_ptr<cIGZAny>> mValues;
    FakePersist *mPersist = nullptr; // answered for the persist resource interface
    int32_t mRefs = 1000;

    void Text(const char *name, const std::string &text) { mValues[name] = std::make_unique<gz::AnyString>(text.c_str()); }
    void Float(const char *name, float value) { mValues[name] = std::make_unique<gz::AnyFloat32>(value); }
    void Uint(const char *name, uint32_t value) { mValues[name] = std::make_unique<gz::AnyUint32>(value); }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 0x456b8f1d || !mPersist) return false;
        *out = mPersist;
        mPersist->AddRef();
        return true;
    }
    uint32_t AddRef() override { return uint32_t(++mRefs); }
    uint32_t Release() override { return uint32_t(--mRefs); }
    bool SetProperty(const GZServiceString *, void *) override { return false; }
    bool RemoveProperty(const GZServiceString *) override { return false; }
    void Clear() override {}
    bool GetFirst(GZServiceString *, void **) override { return false; }
    bool GetNext(GZServiceString *, void **) override { return false; }
    void *GetProperty(const GZServiceString *) override { return nullptr; }
    // As the game's sets: false for a value of another type.
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        const auto found = mValues.find(key->c_str());
        return found != mValues.end() && static_cast<cIGZAny *>(out)->Assign(*found->second);
    }
    bool HasProperty(const GZServiceString *key) override { return mValues.count(key->c_str()) != 0; }
    uint32_t GetCount() override { return uint32_t(mValues.size()); }
    void CopyFrom(cIGZPropertySetT *) override {}
    const char *KeyToString(uint32_t, cIGZString *) override { return nullptr; }
};

// ---- primitives ----
class FakeGlobal : public cITSAudioAmbienceGlobalPrimitive {
public:
    uint32_t mId = 0;
    int32_t mRefs = 1000;
    float mValue = 1.0f;
    bool mWorks = true; // Init's and Shutdown's answer

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != kIID) return false;
        *out = this;
        ++mRefs;
        return true;
    }
    uint32_t AddRef() override { return uint32_t(++mRefs); }
    uint32_t Release() override { return uint32_t(--mRefs); }
    bool Init() override { return Ev(0x6100 | mId), mWorks; }
    bool Shutdown() override { return Ev(0x6200 | mId), mWorks; }
    uint32_t GetId() override { return 0x200 + mId; }
    void Update(uint32_t seconds) override { Ev(0x6300 | mId), Ev(seconds); }
    float GetValue() override { return Ev(0x6400 | mId), mValue; }
};

class FakePartitionPrimitive : public cITSAudioAmbiencePartitionPrimitive {
public:
    uint32_t mId = 0;
    int32_t mRefs = 1000;
    std::vector<nGZCompGeom::Vec3> mPoints; // what it finds; it has something when there are any (mWithout: always)
    bool mAlways = false;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != kIID) return false;
        *out = this;
        ++mRefs;
        return true;
    }
    uint32_t AddRef() override { return uint32_t(++mRefs); }
    uint32_t Release() override { return uint32_t(--mRefs); }
    bool Init() override { return Ev(0x7100 | mId), true; }
    bool Shutdown() override { return Ev(0x7200 | mId), true; }
    uint32_t GetId() override { return 0x300 + mId; }
    void Update(uint32_t) override {}
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override
    {
        Ev(0x7300 | mId), Ev(P(partition)), Ev(uint32_t(points->size()));
        points->insert(points->end(), mPoints.begin(), mPoints.end());
        return mAlways || !mPoints.empty();
    }
};

// ---- the audio events' pool: cTSAudioEvent's operator new and constructor are ours on both sides ----
constexpr uint32_t kPageSize = 4096, kPages = 64, kBlocks = 78, kPageTag = 0x7c000000;
inline uint8_t *gPages;
inline uint32_t gNextPage;
inline RZFixedPage *__fastcall NewPage(void *, void *)
{
    if (gNextPage >= kPages) std::abort();
    uint8_t *const at = gPages + kPageSize * gNextPage++;
    auto *const page = reinterpret_cast<RZFixedPage *>(at);
    uint8_t *first = nullptr;
    for (uint32_t k = kBlocks; k-- > 0;) {
        uint8_t *const block = at + 16 + k * 0x34;
        std::memcpy(block, &first, sizeof(first));
        first = block;
    }
    page->freeList = first;
    page->used = 0;
    page->next = page->prev = page;
    return page;
}
inline void __fastcall FreePage(void *, void *, RZFixedPage *) {}
inline int32_t __fastcall LockLock(void *, void *) { return 1; }
inline int32_t __fastcall LockUnlock(void *, void *) { return 0; }
inline void *gPoolVT[4] = {nullptr, nullptr, reinterpret_cast<void *>(&NewPage), reinterpret_cast<void *>(&FreePage)};
inline void *gLockVT[6] = {nullptr, reinterpret_cast<void *>(&LockLock), reinterpret_cast<void *>(&LockUnlock), nullptr, nullptr, nullptr};

struct Events {
    explicit Events(svcfx::Globals &globals)
    {
        for (uint32_t cell : {cTSAudioEvent::kPool, cTSAudioEvent::kPool + 4, cTSAudioEvent::kPool + 8, cTSAudioEvent::kPoolLock})
            globals.SetWord(cell, 0);
        if (!gPages)
            gPages = static_cast<uint8_t *>(VirtualAlloc(nullptr, kPageSize * kPages, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    }
    // An empty pool, for a side.
    void Reset()
    {
        gNextPage = 0;
        uint32_t *const pool = GameAddress<uint32_t>(cTSAudioEvent::kPool);
        pool[0] = P(gPoolVT);
        pool[1] = P(NewPage(nullptr, nullptr));
        pool[2] = 0;
        *GameAddress<uint32_t>(cTSAudioEvent::kPoolLock) = P(gLockVT);
    }
    shape::CodePatch eventNew{0x210087, reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cTSAudioEvent::operator new))};
    shape::CodePatch eventCtor{0x20ff24, shape::CodeOf(&cTSAudioEventAdapters::Construct)};
};

// An event by its content: its id and its values in order.
inline void LogEvent(cITSAudioEvent *event)
{
    Ev(0xe7e70000);
    Ev(event->GetEventId());
    uint32_t key = 0;
    void *value = nullptr;
    for (bool ok = event->GetFirst(&key, &value); ok; ok = event->GetNext(&key, &value)) {
        Ev(key);
        const auto *const any = static_cast<const cIGZAny *>(value);
        const auto *const words = static_cast<const uint32_t *>(value) + 1;
        Ev(any->GetType());
        for (uint32_t i = 0, n = any->GetType() == nGZNumerics::AnyVector3::kType ? 3 : 1; i < n; ++i) Ev(words[i]);
    }
}

} // namespace ambfx
