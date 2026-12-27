#pragma once
// The services a cTSTreeSim takes when it is constructed, as recording fakes behind the game globals it reads them from.
#include "game/vtable.h"
#include "simantics/TreeSimGlobals.h"
#include "simantics_treesim_world.h"

TS2_OWNED_STATIC(void *, 10cc288); // the TS globals: the interpreter's context
TS2_OWNED_STATIC(void *, 10cc290); // the service the interpreter keeps as mServiceC

namespace tsw {

struct LifeFx {
    void *vtContext[32];
    void *vtCell[8];
    void *vtFrame[8];
    ContextCell context;
    Cell gate, serviceC, debug, frame[4];
};

inline void BuildLife(LifeFx &fx, uint32_t seed)
{
    std::memset(&fx, 0, sizeof(fx));
    gSeed = seed;
    fx.vtContext[1] = reinterpret_cast<void *>(&AddRefFake);
    fx.vtContext[2] = reinterpret_cast<void *>(&ReleaseFake);
    fx.vtContext[3] = reinterpret_cast<void *>(&CxGate);
    fx.vtCell[1] = reinterpret_cast<void *>(&AddRefFake);
    fx.vtCell[2] = reinterpret_cast<void *>(&ReleaseFake);
    fx.context.vt = fx.vtContext;
    fx.context.refs = 1;
    fx.context.gate = &fx.gate;
    for (Cell *c : {&fx.gate, &fx.serviceC, &fx.debug, &fx.frame[0], &fx.frame[1], &fx.frame[2], &fx.frame[3]}) {
        c->vt = fx.vtCell;
        c->refs = 3;
    }
    gBase = &fx;
    gBaseSize = sizeof(fx);
}

// Points the game's globals at the fixture's fakes for as long as it lives.
class InstalledServices {
public:
    InstalledServices(LifeFx &fx, bool withDebug)
    {
        ts2_rva_10cc288 = &fx.context;
        ts2_rva_10cc290 = &fx.serviceC;
        ts2_rva_10cc294 = withDebug ? As<cIGZUnknown>(&fx.debug) : nullptr;
    }
    InstalledServices(const InstalledServices &) = delete;
    InstalledServices &operator=(const InstalledServices &) = delete;
    ~InstalledServices()
    {
        ts2_rva_10cc288 = mContext;
        ts2_rva_10cc290 = mServiceC;
        ts2_rva_10cc294 = mDebug;
    }

private:
    void *const mContext = ts2_rva_10cc288;
    void *const mServiceC = ts2_rva_10cc290;
    cIGZUnknown *const mDebug = ts2_rva_10cc294;
};

} // namespace tsw
