#pragma once
// nGZSceneGraph::cQueryAnyStrategy (lane 261226h; vtable 0xe782e4, 0xc bytes): the partition query that asks whether
// anything meets a shape or a line. It stops at the first node that does and remembers that there was one. Made only by
// the COM director's factory (hooked to Create); the other bodies are reached only through our objects.
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

namespace nGZSceneGraph {

// Its interface: the strategy's slots, then the answer. (The id is the one next to the class id; the strategy's own is
// cIIntersectionQueryStrategy's, 0xea5f7522.)
class cIQueryAnyStrategy : public cIIntersectionQueryStrategy {
public:
    static constexpr uint32_t kIid = 0x2a5fe3e2;

    virtual void Reset() = 0;     // 5
    virtual bool TakeFound() = 0; // 6: the answer, and Reset
    virtual bool IsFound() = 0;   // 7
};

class cQueryAnyStrategy : public cIQueryAnyStrategy {
public:
    static constexpr uint32_t kClassId = 0x2a5fe3e7;
    static constexpr uint32_t kIntersectionStrategyIid = 0xea5f7522; // cIIntersectionQueryStrategy's
    static cIGZUnknown *__cdecl Create(); // 0xac69f0

    cQueryAnyStrategy() = default; // 0xac6940
    cQueryAnyStrategy(const cQueryAnyStrategy &) = delete;
    cQueryAnyStrategy &operator=(const cQueryAnyStrategy &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0xac6a20
    uint32_t AddRef() override;                             // 1 (folded 0x148fb0)
    uint32_t Release() override;                            // 2 (folded 0x178b60)
    uint32_t VisitShape(cIBoundedNode *node, nGZCompGeom::cIBound *shape,
                        const AffineTransform3 *shapeFrame) override;               // 3: 0xac6990
    uint32_t VisitLinear(cIBoundedNode *node, nGZCompGeom::cILinear3 *linear) override; // 4: 0xac69c0
    void Reset() override;                                                          // 5: 0xac6a50
    bool TakeFound() override;                                                      // 6: 0xac6a60
    bool IsFound() override;                                                        // 7 (folded 0x1480a0)
    virtual ~cQueryAnyStrategy() = default;                                         // 8: 0xac6960; deleting 0xac6970

private:
    uint32_t mRefCount = 0; // +4
    bool mFound = false;    // +8
};
static_assert(sizeof(cQueryAnyStrategy) == 0xc, "the size the factory allocates");

} // namespace nGZSceneGraph
