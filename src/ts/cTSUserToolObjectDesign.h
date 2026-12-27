#pragma once
// The design tool, which gives the lot's objects other colours and materials. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cTSObject;
}

TS2_OWNED_STATIC(int32_t, 10dd2f0); // .data: the style of the tool's tooltips

// cTSUserToolObjectDesign (vtable 0xdeb4e4, 55 slots; 0x60 bytes). The object under the mouse is highlighted when it has
// parts to design; a click on it runs the design dialog, and what is picked there goes to the undo manager with its price.
class cTSUserToolObjectDesign : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0xec606749;
    static constexpr uint32_t kVTable = 0xdeb4e4;

    cTSUserToolObjectDesign();                    // 0x6b0f2f
    ~cTSUserToolObjectDesign() noexcept override; // 0x6b0f75 (deleting 0x6b0f96)

    static cIGZUnknown *__cdecl Create(); // 0x6b1129: the COM director's factory: new, uncounted

    bool Init(uint32_t a1) override;               // 4: 0x6b1161: takes the price from the catalogue
    uint32_t UnidentifiedSlot15() override;        // 15: 0x6b115b: the class id
    void OnActivateTool() override;                // 38: 0x6b1097
    void OnEventDown(const int32_t *pos) override; // 43: 0x6b1356
    void OnEventUp(const int32_t *pos) override;   // 44: 0x6b1487: runs the dialog
    void OnEventMove(const int32_t *pos) override; // 45: 0x6b167c
    void OnDeactivateTool() override;              // 49: 0x6b10db
    void UnidentifiedSlot50() override;            // 50: 0x6b0fb5: cancelled: the tool that places objects takes over

    // 0x6b11d9 (ret 4; does not use its this): it has a part whose materials can be changed. False for null.
    static bool HasDesign(ifaces::cTSObject *object);
    // 0x6b12f1 (ret 4): in an apartment only what stands in its own rooms, and its door.
    bool MayDesign(ifaces::cTSObject *object);
    // 0x6b1756 (ret 4): how the highlighted object is drawn.
    void SetHighlightDrawMode(int32_t mode);

private:
    // A counted object of the scene. (A cIObject counts through its aggregate, a virtual base.)
    class ModelHold {
    public:
        ModelHold() = default;
        ModelHold(const ModelHold &) = delete;
        ModelHold &operator=(const ModelHold &) = delete;
        ~ModelHold() { Assign(nullptr); }
        void Assign(nTSSG::cIObject *model); // the new one is counted before the old one is let go
        nTSSG::cIObject *Get() const { return mModel; }
        nTSSG::cIObject *operator->() const { return mModel; }
        explicit operator bool() const { return mModel != nullptr; }

    private:
        nTSSG::cIObject *mModel = nullptr;
    };

    // The tool's texts, by their entry in its string table.
    enum Hint : uint16_t {
        kTooDear = 0xf,
        kNoDesign = 0x10,
    };

    void ShowHint(Hint hint);
    void Unhighlight(); // it stays mHighlighted
    void RunDialog(const int32_t *pos);

public:
    // UNKNOWN: a word at +0x50 that neither the constructor nor a method of the class touches.
    uint32_t mUnidentified50;
    int32_t mPrice;         // +0x54: of one new design
    ModelHold mPressed;     // +0x58: the object the button went down on
    ModelHold mHighlighted; // +0x5c: the one under the mouse; it need not have a design
};
static_assert(offsetof(cTSUserToolObjectDesign, mPrice) == 0x54, "mPrice offset");
static_assert(offsetof(cTSUserToolObjectDesign, mPressed) == 0x58, "mPressed offset");
static_assert(offsetof(cTSUserToolObjectDesign, mHighlighted) == 0x5c, "mHighlighted offset");
static_assert(sizeof(cTSUserToolObjectDesign) == 0x60, "cTSUserToolObjectDesign size");
