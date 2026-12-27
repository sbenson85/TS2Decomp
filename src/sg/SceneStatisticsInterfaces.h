#pragma once
// The interfaces cSceneManager's statistics (UpdateStats, Tick) reach their receivers through.
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

class cIGZString;

namespace nTSSG {

class cIObject;
class cIPerson;

// nTSSG::cICustomStatisticsTraversal over cICustomCGReadOnlyTraversal (nTSSG::cCustomStatisticsTraversal, vtable
// 0xdb3c0c): a traversal that counts what a scene holds. Slots 19-32 read the counts of the last Count.
class cICustomStatisticsTraversal : public nGZSceneGraph::cICompositionTreeTraversal {
public:
    static constexpr uint32_t kIid = 0x7a2e6d6f;

    virtual void VisitObject(cIObject *node) = 0; // 16 (0x2b5b50)
    virtual void VisitPerson(cIPerson *node) = 0; // 17 (0x2b5c80)
    virtual void Count(nGZSceneGraph::cICompositionTreeNode *root) = 0; // 18 (0x2b59c0): counters cleared, traversed
    virtual int32_t Total() = 0;          // 19
    virtual int32_t Visible() = 0;        // 20
    virtual int32_t Drawn() = 0;          // 21
    virtual int32_t People() = 0;         // 22
    virtual int32_t PeopleVisible() = 0;  // 23
    virtual int32_t PeopleDrawn() = 0;    // 24
    virtual int32_t PeopleRendered() = 0; // 25
    virtual int32_t ShapeRefs() = 0;      // 26
    virtual int32_t Shapes() = 0;         // 27
    virtual int32_t Geoms() = 0;          // 28
    virtual int32_t Parts() = 0;          // 29
    virtual int32_t LightRefs() = 0;      // 30
    virtual int32_t Lights() = 0;         // 31
    virtual int32_t Vertices() = 0;       // 32
};

// The render statistics service (service 0x5c585701, iid 0x5c5856f8). No class in the image answers it.
class cIUnidentifiedRenderStats : public cIGZUnknown {
public:
    // UNKNOWN: names and signatures of slots 3-43: no implementation in the image to read them from, no caller of ours
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void UnidentifiedSlot25() = 0;
    virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0;
    virtual void UnidentifiedSlot29() = 0;
    virtual void UnidentifiedSlot30() = 0;
    virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0;
    virtual void UnidentifiedSlot33() = 0;
    virtual void UnidentifiedSlot34() = 0;
    virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0;
    virtual void UnidentifiedSlot37() = 0;
    virtual void UnidentifiedSlot38() = 0;
    virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0;
    virtual void UnidentifiedSlot41() = 0;
    virtual void UnidentifiedSlot42() = 0;
    virtual void UnidentifiedSlot43() = 0;
    virtual uint32_t GetCounter(const char *name) = 0; // 44: a counter by name ("RenderedParts", ...)
};

// The Esper statistics service (service 0x8d127822, iid 0x6d1922a7). No class in the image answers it.
class cIUnidentifiedEsperStats : public cIGZUnknown {
public:
    // UNKNOWN: names and signatures of slots 3-24 and 26-29: no implementation in the image to read them from, no caller of ours
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void SetAverageFps(float fps) = 0; // 25
    virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0;
    virtual void UnidentifiedSlot29() = 0;
    virtual void SetVertexCount(float vertices) = 0;       // 30
    virtual void SetWorkingSetMegabytes(float amount) = 0; // 31
};

// What cISceneManager slot 16 installs. UNKNOWN: the sink's class and iid (no caller of slot 16 found in the image).
class cIUnidentifiedFrameStatsSink : public cIGZUnknown {
public:
    virtual void SetFrameStats(float averageMs, float averageFps) = 0; // 3
};

} // namespace nTSSG

#include "ts/cTSConfigurationChangeManager.h" // cITSConfigurationChangeManager
