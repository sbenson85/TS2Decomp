// nTSSG::cAnimatable's request list (lane 261127c): the counted list at +0x138 and the cIAnimatable slots that keep and
// search it (the slot comments: sg/cIAnimatable.h), and cIObject 88, which moves the object's times and its requests'.
// Every search reaches the list through the object's own cIAnimatable (slots 23 Count and 14 RequestAt), as the game's
// bodies do, so a class that overrides those slots is searched through its overrides.
#include "sg/cAnimatableFaces.h"

#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoRequest.h"

#include <cstring>

namespace nTSSG {

using nGZSceneDBAnim::cIChoreoRequest;

namespace {

// The tick no time is set to: the object's times and a request's GetSyncTick keep it when moved, and the searches skip a
// request that has it (the game's 0x7fffff00).
constexpr int32_t kNoTick = 0x7fffff00;
// TopRequest's starting rank, below any tick the requests carry (the game's 0x80000100).
constexpr int32_t kLowestRank = int32_t(0x80000100);
// FindByName: the flag bits kept with `ignoreTopBits` (bits 29-31 are the request's kind bits, cIAnimRequest 40).
constexpr uint32_t kFlagsBelowKind = 0x1fffffff;
// FindByName: how near its end a request's progress counts as ended.
constexpr float kEndTolerance = 1e-6f;

cIGZUnknown *Counted(cIAnimRequest *request) { return static_cast<cIGZUnknown *>(request); }

// One of TopRequest's passes: among the requests whose choreography request is not done and whose GetRequestKind is `kind`,
// the first with the highest tick above `rank` (none at kNoTick), the tick GetSyncTick (`byEstimate` false) or the
// choreography request's EndTickEstimate(false). `rank` carries over between the passes.
cIAnimRequest *TopOf(cIAnimatable *list, uint32_t count, int32_t kind, bool byEstimate, int32_t &rank)
{
    cIAnimRequest *top = nullptr;
    for (uint32_t i = 0; i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(int32_t(i));
        cIChoreoRequest *const choreo = request->GetChoreoRequest();
        if (choreo->IsDone()) continue;
        const int32_t tick = byEstimate ? choreo->EndTickEstimate(false) : request->GetSyncTick();
        if (tick == kNoTick || tick <= rank) continue;
        if (request->GetRequestKind() != kind) continue;
        rank = tick;
        top = request;
    }
    return top;
}

} // namespace

AnimRequestRef::AnimRequestRef(cIAnimRequest *request) : mRequest(request)
{
    if (mRequest) Counted(mRequest)->AddRef();
}

AnimRequestRef::AnimRequestRef(const AnimRequestRef &other) : mRequest(other.mRequest)
{
    if (mRequest) Counted(mRequest)->AddRef();
}

AnimRequestRef::~AnimRequestRef()
{
    if (mRequest) Counted(mRequest)->Release();
}

AnimRequestRef &AnimRequestRef::operator=(const AnimRequestRef &other)
{
    if (this == &other || mRequest == other.mRequest) return *this;
    cIAnimRequest *const old = mRequest;
    if (other.mRequest) Counted(other.mRequest)->AddRef();
    mRequest = other.mRequest;
    if (old) Counted(old)->Release();
    return *this;
}

namespace animatable_faces {

// 0x271c80: a request whose choreography request is still on a node is cancelled first; then the first entry holding
// it is erased (the entries after it shift down by counted assignment, the last one released). The request is held
// for the call.
void __fastcall cAnimatableAdapters::Remove(void *face, void *, cIAnimRequest *request)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    if (cIChoreoRequest *const choreo = request->GetChoreoRequest()) {
        if (choreo->Node()) choreo->Cancel();
    }
    const AnimRequestRef held(request);
    std::vector<AnimRequestRef> &requests = self->mRequests;
    for (auto it = requests.begin(); it != requests.end(); ++it) {
        if (it->mRequest == request) {
            requests.erase(it);
            break;
        }
    }
}

// 0x26bf00: the request held while it is appended (one reference for the call, one for the list).
void __fastcall cAnimatableAdapters::PushBack(void *face, void *, cIAnimRequest *request)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    const AnimRequestRef held(request);
    self->mRequests.push_back(held);
}

// 0x26d530: unchecked, as the game's.
cIAnimRequest *__fastcall cAnimatableAdapters::RequestAt(void *face, void *, int32_t index)
{
    return cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->mRequests.data()[index].mRequest;
}

// 0x26d5c0
cIAnimRequest *__fastcall cAnimatableAdapters::FindByFlags(void *face, void *, uint32_t flags)
{
    cIAnimatable *const list = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->Animatable();
    const uint32_t count = list->Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(int32_t(i));
        if (request->GetFlags() == flags) return request;
    }
    return nullptr;
}

// 0x26db00
cIAnimRequest *__fastcall cAnimatableAdapters::Find(void *face, void *, int32_t kind, int32_t flag, int32_t start)
{
    cIAnimatable *const list = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->Animatable();
    const uint32_t count = list->Count();
    for (uint32_t i = uint32_t(start); i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(int32_t(i));
        if (request->GetAnimType() == kind && uint8_t(request->GetFlags() & 1) == uint8_t(flag)) return request;
    }
    return nullptr;
}

// 0x26d9a0
cIAnimRequest *__fastcall cAnimatableAdapters::FindByName(void *face, void *, const char *name, uint32_t flags,
                                                          uint8_t ignoreTopBits, uint8_t activeOnly, uint32_t start)
{
    const uint32_t mask = ignoreTopBits ? kFlagsBelowKind : ~0u;
    flags &= mask;
    cIAnimatable *const list = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->Animatable();
    const uint32_t count = list->Count();
    for (uint32_t i = start; i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(int32_t(i));
        if ((request->GetFlags() & mask) != flags) continue;
        if (_stricmp(name, request->GetAnimName()) != 0) continue;
        if (!activeOnly) return request;
        cIChoreoRequest *const choreo = request->GetChoreoRequest();
        if (request->GetSyncTick() != kNoTick || !choreo || choreo->IsRunning() || choreo->IsDone()) continue;
        if (choreo->Repeats()) return request;
        const float progress = choreo->Progress();
        const float end = choreo->ProgressEnd() - kEndTolerance;
        if (!(progress >= end)) return request; // a NaN progress or end counts as not ended
    }
    return nullptr;
}

// 0x26d550
cIAnimRequest *__fastcall cAnimatableAdapters::AnimRequestFor(void *face, void *, void *request)
{
    cIAnimatable *const list = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->Animatable();
    const uint32_t count = list->Count();
    for (uint32_t i = 0; i < count; ++i) {
        cIAnimRequest *const candidate = list->RequestAt(int32_t(i));
        if (candidate->GetChoreoRequest() == request) return candidate;
    }
    return nullptr;
}

// 0x26d850
cIAnimRequest *__fastcall cAnimatableAdapters::TopRequest(void *face, void *, int32_t kind)
{
    cIAnimatable *const list = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->Animatable();
    const uint32_t count = list->Count();
    int32_t rank = kLowestRank;
    if (cIAnimRequest *const top = TopOf(list, count, kind, false, rank)) return top;
    return TopOf(list, count, kind, true, rank);
}

// 0x270c40: the list read directly once slot 23 has answered how far to look.
int32_t __fastcall cAnimatableAdapters::IndexOf(void *face, void *, cIAnimRequest *request)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    const uint32_t count = self->Animatable()->Count();
    const AnimRequestRef *const entries = self->mRequests.data();
    for (uint32_t i = 0; i < count; ++i)
        if (entries[i].mRequest == request) return int32_t(i);
    return -1;
}

// 0x2721e0
uint32_t __fastcall cAnimatableAdapters::Count(void *face, void *)
{
    return uint32_t(cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace)->mRequests.size());
}

// 0x26dbc0 (cIObject 88). cLocomotable's override (0x27f3f0) moves its own times first and ends here.
void __fastcall cAnimatableAdapters::ShiftTimes(void *face, void *, int32_t delta)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    if (self->mLastEndTick != kNoTick) self->mLastEndTick += delta;
    if (self->mLastSyncTick != kNoTick) self->mLastSyncTick += delta;
    cIAnimatable *const list = self->Animatable();
    const int32_t count = int32_t(list->Count());
    for (int32_t i = 0; i < count; ++i) {
        cIAnimRequest *const request = list->RequestAt(i);
        if (request->GetSyncTick() != kNoTick) request->SetSyncTick(request->GetSyncTick() + delta);
    }
    // Then cObject's slot 88 (shared_vf_300a0), which does nothing.
}

} // namespace animatable_faces
} // namespace nTSSG
