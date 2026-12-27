#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSUICASComponent.h"

#include <cstdint>
#include <vector>

// The panels of a sim editor's dialog (0x0c bytes, no vtable; the class's own name is not known): one is open at a time.
// Its constructor and destructor are the vector's. RVAs are 1.18.0.187.
class CASComponentList {
public:
    using Component = nTSUICAS::cITSUICASComponent;

    Component *Get(int32_t index) const; // 0x7c3bb4: null for an index it does not have
    void Select(int32_t index);          // 0x7c3c47: opens that panel, unless it is open, and closes the others
    // 0x7c3c99: the same for the panel whose window has the id; that window is shown, the others hidden.
    void SelectWindow(uint32_t id);
    // 0x7c3d1e: adds a panel; one with the same window id as one it has is not added. The panel's index, -1 for null.
    int32_t Add(Component *component);
    Component *GetActive() const;               // 0x7c3dee: the panel that is open, null without one
    int32_t GetActiveIndex() const;             // 0x7c3e23: the panel that is open, -1 without one
    Component *Find(uint32_t windowId) const;   // 0x7c3e56: the panel whose window has the id, null without one
    uint32_t GetWindowId(int32_t index) const;  // 0x7c3ea2: 0 for an index it does not have
    void Init(cITSUISimEditor *editor); // 0x7c3ed4: every panel's
    void Clear() { mComponents.clear(); }         // 0x7c3de9
    int32_t GetCount() const { return static_cast<int32_t>(mComponents.size()); } // 0x7c3e99

    std::vector<cRZAutoRefCount<Component>> mComponents;
};
static_assert(sizeof(CASComponentList) == 0x0c, "size");

// The game's RVAs (src/hook/tables/BusinessUI.cpp, cTSWinProcAppearanceSimEditorDialogs.cpp): each runs the member.
struct CASComponentListAdapters {
    using Self = CASComponentList;
    static Self::Component *__fastcall Get(Self *self, void *, int32_t index);
    static Self::Component *__fastcall GetActive(Self *self);
    static int32_t __fastcall Add(Self *self, void *, Self::Component *component);
    static void __fastcall Init(Self *self, void *, cITSUISimEditor *editor);
};
