#pragma once
// cTSMainToolbarEventSink (0xc bytes; RVAs 1.18.0.187): the main toolbar's ear on the game window. The toolbar makes one
// (its message 0xd1), gives it itself and connects it to the canvas; the sink then tells the toolbar when the application
// or its window becomes active or not, and when the window changes size. It also holds canvas questions back while the
// player is in Create-a-Sim.
//
// The game's vtable is 0xde1c8c (17 slots; the template base's 0xde1c44): the behaviour template's slots are ours already
// (ts/TSBehaviorCopies.h, MainToolbarCopy), slots 7 and 10 fold with `ret 0xc`.
#include "gz/cAbstractBehaviorTypeST.h"
#include "ts/TSBehaviorCopies.h"

#include <cstddef>
#include <cstdint>

class cITSMainToolbar;

class cITSMainToolbarEventSink : public nGZEvent::cIAbstractBehavior {
public:
    virtual void SetToolbar(cITSMainToolbar *toolbar) = 0; // slot 15, folded 0x14a260: not counted
};

struct cTSMainToolbarEventSinkTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_10dc5a8; }
    static nGZEvent::cEventAttributeMap *Registry() { return nTS::behavior_copies::MainToolbarRegistry(); }
};

class cTSMainToolbarEventSink
    : public nGZEvent::cAbstractBehaviorTypeST<cITSMainToolbarEventSink, cTSMainToolbarEventSinkTraits> {
    using Behavior = nGZEvent::cAbstractBehaviorTypeST<cITSMainToolbarEventSink, cTSMainToolbarEventSinkTraits>;

public:
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kOriginalVTable = 0xde1c8c;
    static constexpr uint32_t kCanvasEvent = 0x1b637474;     // what the canvas sends the next as
    static constexpr uint32_t kActivationEvent = 0x2985e85d; // a nGZGraphic4::cCanvasEvent
    static constexpr uint32_t kSizeMoveEvent = 0x3b6decd1;   // a nGZGraphic4::cCanvasSizeMoveEvent

    cTSMainToolbarEventSink();           // 0x619413 (the base's 0x618e37)
    ~cTSMainToolbarEventSink() override; // 0x61a260 (the base's 0x61a05d); deleting, slot 16: 0x61aa89

    void OnEvent(uint32_t type, uint32_t arg1, void *event, cIGZUnknown *source) override; // slot 3, 0x61e3c4
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;                       // slot 4, 0x61e4a1
    void SetToolbar(cITSMainToolbar *toolbar) override { mToolbar = toolbar; }

private:
    friend struct cTSMainToolbarEventSinkLayout;

    // DEVIATION(init): 0x619413 leaves +8 unwritten; the toolbar calls SetToolbar at once.
    cITSMainToolbar *mToolbar = nullptr; // +8
};
static_assert(sizeof(cTSMainToolbarEventSink) == cTSMainToolbarEventSink::kSize, "cTSMainToolbarEventSink size");

struct cTSMainToolbarEventSinkLayout {
    static_assert(offsetof(cTSMainToolbarEventSink, mToolbar) == 8, "mToolbar");
};
