#include "sg/cCustomEventHandler.h"

#include "sg/EffectKeys.h"       // HandleEffectKey
#include "sg/SGNodeInterfaces.h" // cIExtension
#include "sg/cEventKey.h"        // cIEventKey
#include "sg/cEventKeyList.h"    // cIEventKeyList
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cICustomChoreoQueue.h"

#include <cstdint>
#include <new>

// The compiler's constructor is the hook target for 0x2b7930 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_TS_cCustomEventHandler_Constructor=??0cCustomEventHandler@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nGZSceneGraph::cIExtension;

namespace {
// The event key values the handler acts on or ignores (cIEventKey::GetValue, read unsigned).
enum KeyValue : uint32_t {
    kControllerKey = 2, // the game's controller keys (cCustomEventHandler2's)
    kEventKey3 = 3,
    kEventKey6 = 6,
    kEventKey7 = 7,
    kEffectKey = 8,
    kIgnoredFirst = 0x3e9, // 0x3e9-0x3ec: ignored
    kIgnoredLast = 0x3ec,
    kCustomEventKey = 0x3ed, // pushed onto the node's custom choreography queue
    kIgnored2First = 0x3ee,  // 0x3ee-0x3f4: ignored
    kIgnored2Last = 0x3f4,
    kSoundKey = 0x3f6,
    kNoKey = 0xffffffffu,
};
} // namespace

// 0x2b7a70.
cIGZUnknown *__cdecl cCustomEventHandler::Create()
{
    cCustomEventHandler *const handler = new cCustomEventHandler;
    return static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(handler));
}

// 0x2b7ae0.
uint32_t __cdecl cCustomEventHandler::ClassId() { return kClassId; }

// 0x2b7930.
cCustomEventHandler::cCustomEventHandler() = default;

// 0x2b79e0.
cCustomEventHandler::~cCustomEventHandler() = default;

// 0x2b7ce0. The new reference is counted through the cIGZUnknown face (dispatched), as the image's.
bool cCustomEventHandler::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cICustomEventHandler::kIid) return cEventHandler::QueryInterface(iid, out);
    *out = static_cast<cICustomEventHandler *>(this);
    static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(this))->AddRef();
    return true;
}

// 0x2b7af0.
void cCustomEventHandler::HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd,
                                       bool reverse, cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request)
{
    const int32_t count = static_cast<int32_t>(keys->Count());
    for (int32_t i = firstKey; i < count; ++i) {
        cIEventKey *const key = static_cast<cIEventKey *>(keys->GetAt(static_cast<uint32_t>(i)));
        const uint32_t value = static_cast<uint32_t>(key->GetValue());
        switch (value) {
        case kEffectKey: HandleEffectKey(key, request, now); break;
        case kCustomEventKey: {
            // The request's node is its choreography queue (not null-checked); a custom queue keeps the key.
            cIExtension *const node = static_cast<cIChoreoQueue *>(request->Node());
            cICustomChoreoQueue *custom = nullptr; // counted
            if (node->QueryInterface(cICustomChoreoQueue::kIid, reinterpret_cast<void **>(&custom)))
                custom->PushKey(key);
            if (custom) static_cast<cIExtension *>(custom)->Release();
            break;
        }
        case kControllerKey:
        case kEventKey3:
        case kEventKey6:
        case kEventKey7:
        case kSoundKey:
        case kNoKey: break;
        default:
            if ((value >= kIgnoredFirst && value <= kIgnoredLast) || (value >= kIgnored2First && value <= kIgnored2Last))
                break;
            cEventHandler::HandleEvents(now, elapsed, clipTime, delta, clipEnd, reverse, keys, firstKey, request);
            break;
        }
    }
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cCustomEventHandler *FromUnknown(void *unknown)
{
    return reinterpret_cast<cCustomEventHandler *>(Bytes(unknown) - cEventHandler::kUnknown);
}
cCustomEventHandler *FromFace(void *face)
{
    return reinterpret_cast<cCustomEventHandler *>(Bytes(face) - cEventHandler::kFace);
}
} // namespace

using A = cCustomEventHandlerAdapters;

// 0x2b79e0.
void __fastcall A::Destruct(cCustomEventHandler *self, void *)
{
    [[msvc::forceinline_calls]] self->cCustomEventHandler::~cCustomEventHandler();
}
// 0x2b7a30.
cCustomEventHandler *__fastcall A::DeletingDestructor(cCustomEventHandler *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cCustomEventHandler::~cCustomEventHandler();
    if (flags & 1) ::operator delete(self, cCustomEventHandler::kSize);
    return self;
}
// 0x2b7ce0.
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cCustomEventHandler::QueryInterface(iid, out);
}
// 0x2b7af0 (this = the cIEventHandler face).
void __fastcall A::HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                cIChoreoRequest *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomEventHandler::HandleEvents(now, elapsed, clipTime, delta,
                                                                                  clipEnd, reverse, keys, firstKey,
                                                                                  request);
}

} // namespace nTSSG
