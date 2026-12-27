// nTSCASCore::cTSBinCatalog: the pending outfits. An outfit queued under an id is prepared for a category a step per tick
// (OnTick), so that its parts are loaded and on its model when someone takes it.
#include "cas/cTSBinCatalogParts.h"
#include "cas/cTSSimOutfitData.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cShape.h"

#include <algorithm>
#include <iterator>

namespace nTSCASCore {

using namespace bincat;

// ---- pending objects ----

// 0xb89350: the queue and the objects emptied.
void cTSBinCatalog::ClearPending()
{
    mPending.clear();
    mPendingObjects.clear();
}

// 0xb89380: hands out the object pending under `id` (counted; null and false when none) and forgets it. A queue entry
// still working is finished first when `wait` (without patience for what is not ready) and leaves the
// queue; without `wait` it leaves unfinished and the answer is false. A finished entry stays queued.
bool cTSBinCatalog::TakePending(uint32_t id, void **out, bool wait)
{
    *out = nullptr;
    auto object = mPendingObjects.find(id);
    if (object == mPendingObjects.end()) return false;
    *out = object->second.Get();
    object->second->AddRef();
    auto entry = std::find_if(mPending.begin(), mPending.end(), [id](const PendingEntry &e) { return e.id == id; });
    if (entry == mPending.end() || entry->state == kDone) {
        mPendingObjects.erase(object);
        return true;
    }
    bool done = false;
    if (wait) {
        ts2_rva_107c3e0 = 0;
        do {
            WorkPending(&*entry);
        } while (entry->state != kDone);
        ts2_rva_107c3e0 = kUsualPatience;
        done = true;
    }
    mPending.erase(entry);
    mPendingObjects.erase(object);
    return done;
}

// 0xb8bbe0: hands out the object pending under `id` (counted; false when none) once its queue entry is finished
// (worked to the end when `wait`; else false, the object still handed out); the entry leaves the queue, the object stays.
bool cTSBinCatalog::TakeFinished(uint32_t id, void **out, bool wait)
{
    *out = nullptr;
    auto object = mPendingObjects.find(id);
    if (object == mPendingObjects.end()) return false;
    *out = object->second.Get();
    object->second->AddRef();
    auto entry = std::find_if(mPending.begin(), mPending.end(), [id](const PendingEntry &e) { return e.id == id; });
    if (entry == mPending.end()) return true;
    if (entry->state != kDone) {
        if (!wait) return false;
        do {
            WorkPending(&*entry);
        } while (entry->state != kDone);
    }
    mPending.erase(entry);
    return true;
}

// 0xb8d530: whether `id`'s queue entry is finished; without one, whether an object is pending under it.
bool cTSBinCatalog::IsPendingDone(uint32_t id)
{
    for (auto &entry : mPending) {
        if (entry.id == id) return entry.state == kDone;
    }
    return mPendingObjects.find(id) != mPendingObjects.end();
}

// 0xb88860: queues `object` under `id` to be prepared for the outfit category `category`. The same object already pending
// changes nothing; another one is replaced, its first queue entry dropped.
void cTSBinCatalog::QueuePending(uint32_t id, void *object, uint32_t category)
{
    auto it = mPendingObjects.find(id);
    if (it != mPendingObjects.end()) {
        if (it->second.Get() == object) return;
        auto entry = std::find_if(mPending.begin(), mPending.end(), [id](const PendingEntry &e) { return e.id == id; });
        if (entry != mPending.end()) mPending.erase(entry);
    }
    mPendingObjects[id].Assign(static_cast<cIGZUnknown *>(object));
    mPending.push_back({id, category << 8});
}

// ---- the steps ----

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;

// A pending entry's state, taken apart (PendingEntry::state).
struct PendingState {
    uint32_t step;
    uint32_t category;
    uint32_t tries;

    explicit PendingState(uint32_t state) : step(state & 0xff), category(state >> 8 & 0xffff), tries(state >> 24) {}
    uint32_t NextStep() const { return category << 8 | (step + 1); }
    uint32_t NextTry() const { return (tries + 1) << 24 | category << 8 | step; }
    // Whether this step has waited long enough for what it needs.
    bool IsOutOfPatience() const { return ts2_rva_107c3e0 < static_cast<int32_t>(tries); }
};

// The steps. A group of parts has three (load, wait for the textures, put on the model), the pets' ears and tails too.
enum PendingStep : uint32_t {
    kLoadModel = 0,
    kFirstPartStep = 1,
    kLoadPetParts = 16,
    kWaitForPetParts = 17,
    kApplyPetParts = 18,
    kCollectShapes = 19,
    kPrepareShapes = 20, // one shape per try
    kFinish = 21,
};
constexpr uint32_t kStepsPerPart = 3;

struct PartGroup {
    uint32_t count;
    uint32_t parts[2];
};
constexpr PartGroup kPartGroups[] = {
    {1, {kPartHair}}, {1, {kPartFace}}, {1, {kPartTop}}, {2, {kPartBottom, kPartBody}}, {1, {kPartAccessory}},
};
static_assert(kFirstPartStep + std::size(kPartGroups) * kStepsPerPart == kLoadPetParts);

constexpr uint32_t kEarAndTailParts[] = {kPartTailLong,      kPartEarsUp,         kPartTailShort, kPartEarsDown,
                                         kPartBrushTailLong, kPartBrushTailShort, kPartSpitzTail, kPartBrushSpitzTail};

void ApplyPart(cITSSimOutfitData *outfit, uint32_t category, uint32_t part)
{
    outfit->ApplyParts(static_cast<cICompositionTreeNode *>(outfit->GetKeptSkinsModel()), category, part, true, false);
}

// Each subset of the shape's geometry gets its variants made.
void PrepareVariants(cIShape *shape)
{
    auto *const geometry = static_cast<nGZSceneGraph::cIGeometryNode *>(shape->FirstPartObject2());
    if (!geometry) return;
    nGZSceneGraph::cGeometrySubsetRange names;
    geometry->GetSubsetNames(&names);
    using NameIterator = nGZSceneGraph::cIGeometryNameIterator;
    auto *const cursor = static_cast<NameIterator *>(names.mCursor);
    while (!cursor->IsEqual(static_cast<NameIterator *>(names.mEnd))) {
        shape->PrepareSubsetVariants(cursor->Get());
        cursor->Next();
    }
    if (names.mEnd) names.mEnd->Release();
    if (names.mBegin) names.mBegin->Release();
    names.mCursor->Release();
}

} // namespace

void cTSBinCatalog::WorkPending(PendingEntry *entry)
{
    const PendingState state(entry->state);
    const auto pending = mPendingObjects.find(entry->id);
    if (pending == mPendingObjects.end() || state.step == kFinish) {
        entry->state = kDone;
        return;
    }
    if (state.step > kFinish) return;
    auto *const outfit = static_cast<cITSSimOutfitData *>(pending->second.Get());
    const auto areTexturesReady = [outfit, &state](const uint32_t *first, const uint32_t *last) {
        return std::all_of(first, last, [&](uint32_t part) { return outfit->PreloadPartTextures(state.category, part); });
    };

    bool done = true;
    switch (state.step) {
    case kLoadModel: {
        cRZAutoRefCount<cICompositionTreeNode> model;
        outfit->LoadSkeletonModel(model.AsOut());
        outfit->SetKeptSkinsModel(model.Get());
        break;
    }
    default: {
        const PartGroup &group = kPartGroups[(state.step - kFirstPartStep) / kStepsPerPart];
        const uint32_t *const last = group.parts + group.count;
        switch ((state.step - kFirstPartStep) % kStepsPerPart) {
        case 0:
            for (const uint32_t *part = group.parts; part != last; ++part) outfit->PreloadParts(state.category, *part);
            break;
        case 1: done = areTexturesReady(group.parts, last) || state.IsOutOfPatience(); break;
        case 2:
            // Waits its tries out though the textures are there by now.
            done = state.IsOutOfPatience();
            if (!done) break;
            for (const uint32_t *part = group.parts; part != last; ++part) ApplyPart(outfit, state.category, *part);
            break;
        }
        break;
    }
    case kLoadPetParts:
        if (outfit->GetSpecies() == kSpeciesHuman) break;
        for (const uint32_t part : kEarAndTailParts) outfit->PreloadParts(state.category, part);
        break;
    case kWaitForPetParts:
        done = outfit->GetSpecies() == kSpeciesHuman ||
               areTexturesReady(std::begin(kEarAndTailParts), std::end(kEarAndTailParts)) || state.IsOutOfPatience();
        break;
    case kApplyPetParts:
        done = state.IsOutOfPatience();
        if (!done || outfit->GetSpecies() == kSpeciesHuman) break;
        for (const uint32_t part : kEarAndTailParts) {
            if (outfit->GetAllowedParts() & part) ApplyPart(outfit, state.category, part);
        }
        break;
    case kCollectShapes: {
        std::vector<cIShape *> &shapes = mPendingShapes[entry->id];
        shapes.clear();
        CollectShapes(static_cast<cICompositionTreeNode *>(outfit->GetKeptSkinsModel()), shapes);
        break;
    }
    case kPrepareShapes: {
        std::vector<cIShape *> &shapes = mPendingShapes[entry->id];
        done = state.tries >= shapes.size();
        if (done) {
            shapes.clear();
        } else {
            PrepareVariants(shapes[state.tries]);
        }
        break;
    }
    }
    entry->state = done ? state.NextStep() : state.NextTry();
}

} // namespace nTSCASCore
