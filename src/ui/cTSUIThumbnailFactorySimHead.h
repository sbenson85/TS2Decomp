#pragma once
// The thumbnail factories of a sim's head and of the shadow drawn behind it. RVAs are 1.18.0.187.
//
//   cTSUIThumbnailFactorySimHead        the head and shoulders of a sim or a pet, posing (cTSUIThumbnailFactorySimHead.size.cpp)
//   cTSUIThumbnailFactorySimHeadShadow  that picture's outline, black and blurred (cTSUIThumbnailFactorySimHeadShadow.size.cpp)
//
// Both name a sim by its key among the neighbours (cITSNeighborManager::FindNeighborByKey). The COM director makes each
// through its Create (src/rz/COMDirectorData.cpp has the class ids).
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRandom.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <cstddef>
#include <cstdint>

class cITSNeighbor;
class cITSPerson;

namespace nTSCASCore {
class cITSSimOutfitData;
} // namespace nTSCASCore

class cTSUIThumbnailFactorySimHead : public cTSUIThumbnailFactorySceneBased, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdf3a60;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf3af0; // its cITSUIThumbnailFactory face's
    static constexpr uint32_t kMessageVTable = 0xdf3b1c; // and its cIGZMessageTarget2 face's
    static constexpr uint32_t kClassId = 0x6c27daeb;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static const void *OwnMessageVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x72cf3d: the director's factory

    // What the load flags of a picture ask for.
    enum LoadFlags : uint32_t { kStoredSim = 0, kLiveSim = 1 }; // as stored with the sim, or as the sim on the lot looks now

    cTSUIThumbnailFactorySimHead();                    // 0x72cba7
    ~cTSUIThumbnailFactorySimHead() noexcept override; // 0x72cc49; slot 7 the deleting destructor 0x72ccb1

    // ---- cIGZUnknown (the message face's three are thunks) ----
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // Slot 3 (0x72cce8): `reserved` is the picture's properties (a cIGZUnknown), kept with the flags until the picture is
    // drawn. Properties with an outfit whose model was kept are drawn, never read from a file: false.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t loadFlags,
                        uint32_t reserved) override;
    // Slot 12 (0x72cff5): `instance` is the sim's key among the neighbours.
    bool AddSubject(uint32_t instance, uint32_t resource) override;
    // Slot 13 (0x72cfd7): lets go of the properties.
    void RemoveSubject(uint32_t instance, uint32_t resource) override;

    // ---- cITSUIThumbnailFactory (+0x10) ----
    bool Init() override;     // slot 4 (0x72cf83): listens to the messages
    bool Shutdown() override; // slot 5 (0x72ddd1)
    // Slot 7 (0x72ddf2): the key's instance names a sim; the key becomes the group of the file the sim is stored in and the
    // sim's age, so that a sim that grows up gets a new picture. Left alone when the sim or its outfit has no file.
    void ResolveKey(cGZPersistResourceKey *key) override;
    // Slot 8 (0x72cd64): only keeps the flags and properties for the drawing that follows: false.
    bool RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                              uint32_t iid, void **out) override;

    // ---- cIGZMessageTarget2 (+0x70) ----
    bool DoMessage(void *message) override; // slot 3 (0x72cdc9): forgets the pictures that are out of date

private:
    struct cSubject;

    bool LoadModel(cSubject &subject);
    bool LoadLiveModel(cSubject &subject);
    bool LoadStoredModel(cSubject &subject);
    cRZString ChoosePose(const cSubject &subject);
    bool FrameHead(const cSubject &subject, nGZSceneGraph::cITransformNode *head);

    MessageIdSet mMessageIds;                                 // +0x74
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit;   // +0x7c: the properties', when it has kept its model
    cRZAutoRefCount<cIGZUnknown> mProperties;                 // +0x80
    uint32_t mLoadFlags = kStoredSim;                         // +0x84
    cRZRandom mRandom;                                        // +0x88: picks the poses
    // +0x94 to +0x9f are unused: neither the constructor (0x72cba7) nor a slot touches them; the other owners of a
    // cRZRandom have the same twelve bytes behind it.
    uint32_t mUnidentified94[3];
};
static_assert(sizeof(cTSUIThumbnailFactorySimHead) == 0xa0, "cTSUIThumbnailFactorySimHead: 0xa0 bytes");

class cTSUIThumbnailFactorySimHeadShadow : public cTSUIThumbnailFactory {
public:
    static constexpr uint32_t kVTable = 0xdf3b7c;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf3bb0; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0x4d4edf8e;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x72e446: the director's factory

    cTSUIThumbnailFactorySimHeadShadow();                    // 0x72dfa0
    ~cTSUIThumbnailFactorySimHeadShadow() noexcept override; // 0x72dfbf; slot 7 the deleting destructor 0x72dfd1

    // ---- cITSUIThumbnailFactory (+0x10) ----
    // Slot 7 (0x72e4f5): as the head's, the age one byte higher up. A sim without a stored outfit has its age from its data.
    void ResolveKey(cGZPersistResourceKey *key) override;
    // Slot 9 (0x72e105): the sim's picture, asked of the thumbnail service, turned into its shadow.
    bool Render(uint32_t instance, uint32_t resource, uint32_t iid, void **out) override;
};
static_assert(sizeof(cTSUIThumbnailFactorySimHeadShadow) == 0x18, "cTSUIThumbnailFactorySimHeadShadow: 0x18 bytes");

namespace simhead {

constexpr uint32_t kKeyType = 0x856ddbac; // the resource type of a stored picture

// The age (nTSCASCore::OutfitAge) a neighbour's data gives, by the age attribute and, for adults, the young adult one.
uint32_t AgeOf(cITSNeighbor *neighbor);

// The steps of the shadow's box blur (all __cdecl). A row of 32-bit pixels counts by its alpha only. A running sum over a
// window of pixels moves along the row, `sum` before and the result after; each step writes the window's scaled mean
// (`scale` is 0x10000 / the window's size). Every count is at least 1.

// 0x72e499: the alpha of `count` pixels added up.
uint32_t __cdecl SumAlpha(const uint32_t *pixels, int32_t count);
// 0x72e043: at the row's start the window's tail is still before it, where every pixel has the first one's alpha.
uint32_t __cdecl BlurRowStart(uint32_t *out, uint32_t edgeAlpha, const uint32_t *leading, int32_t count, uint32_t sum,
                              uint32_t scale);
// 0x72dff8: in its middle a pixel comes in at `leading` as another goes out at `trailing`.
uint32_t __cdecl BlurRowMiddle(uint32_t *out, const uint32_t *trailing, const uint32_t *leading, int32_t count,
                               uint32_t sum, uint32_t scale);
// 0x72e081: at its end the window's front is past it, where every pixel has the last one's alpha.
uint32_t __cdecl BlurRowEnd(uint32_t *out, const uint32_t *trailing, uint32_t edgeAlpha, int32_t count, uint32_t sum,
                            uint32_t scale);
// 0x72e4b4: `row` added to the sums of the columns; 0x72e4d2: `times` over.
void __cdecl AddRow(uint32_t *columns, const uint32_t *row, int32_t count);
void __cdecl AddRowTimes(uint32_t *columns, const uint32_t *row, int32_t count, uint32_t times);
// 0x72e0bf: one row down: the columns' windows move on by a row, and the row's pixels become black with the scaled alpha.
void __cdecl BlurColumns(uint32_t *pixels, uint32_t *columns, const uint32_t *trailing, const uint32_t *leading,
                         int32_t count, uint32_t scale);

} // namespace simhead
