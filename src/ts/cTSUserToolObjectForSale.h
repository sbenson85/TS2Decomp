#pragma once
// The tool of a business lot that puts the lot's objects up for sale, and takes them off it, with a click. RVAs are
// 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "game/owned.h"
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>

class cITSSimulator;
class cRZString;
namespace ifaces {
class cTSObject;
}

TS2_OWNED_STATIC(int32_t, 10dd368); // .data: the style of the tool's tooltips

// cTSUserToolObjectForSale (vtable 0xdeb784, 55 slots; 0x58 bytes). The object under the mouse is its target, highlighted
// when it can be sold; a tooltip tells its price, or why it has none. The object's own trees decide: one of them tells
// whether customers may buy it, another flips its "for sale" flag. What is for sale is worth its wholesale price to the
// business: the rest of the full price comes back when the object is put up, and is paid again when it is taken off.
class cTSUserToolObjectForSale : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kVTable = 0xdeb784;
    static constexpr uint32_t kClassId = 0xf07476b1;

    cTSUserToolObjectForSale();                    // 0x6b338b
    ~cTSUserToolObjectForSale() noexcept override; // 0x6b33ce (deleting: 0x6b33e7)

    static cIGZUnknown *__cdecl Create(); // 0x6b34eb: the COM director's factory: new, uncounted

    uint32_t UnidentifiedSlot15() override;        // 15: 0x6b351d: the class id
    void OnActivateTool() override;                // 38: 0x6b3406
    void OnEventDown(const int32_t *pos) override; // 43: 0x6b38c9
    void OnEventUp(const int32_t *pos) override;   // 44: 0x6b38f7: puts the target up for sale, or takes it off
    void OnEventMove(const int32_t *pos) override; // 45: 0x6b3ba9
    void OnDeactivateTool() override;              // 49: 0x6b34a7
    void UnidentifiedSlot50() override;            // 50: 0x6ae134 (folded): cancelled: the tool that places objects takes over

    // ---- the target ----
    void UpdateTarget(int32_t x, int32_t y); // 0x6b3e8d
    void Highlight();                        // 0x6b3e23
    void Unhighlight();                      // 0x6b3414

    // ---- what an object says of its sale ----

    // 0x6b371e: customers may buy it. An object without a tree for the question may be sold.
    static bool __cdecl IsSellable(ifaces::cTSObject *object);
    // 0x6b3690: it is sorted under the surfaces, as something else than a table or a counter: a shop's shelves are.
    static bool __cdecl IsDisplay(ifaces::cTSObject *object);
    // 0x6b3808: it is a display with nothing on it.
    static bool __cdecl IsEmptyDisplay(ifaces::cTSObject *object);
    // 0x6b35cf: it sees to its wholesale price itself.
    static bool __cdecl HasOwnWholesalePrice(ifaces::cTSObject *object);
    // 0x6b3523: "how dear it is: what it costs" of an object that is for sale. False, and nothing written, for others.
    static bool __cdecl DescribePrice(ifaces::cTSObject *object, cRZString *text);
    // 0x54cda0: the name of the price level, 1 to 7, that makes the price of the wholesale price; 8, a price of the
    // player's own, when none does.
    static void __cdecl DescribePriceLevel(int32_t price, int32_t wholesale, cRZString *text);

    // ---- the wholesale price ----

    // 0x6b3dc7: the object, of the full price, is put up: it keeps what the lot's business pays for such a one, and with
    // `refund` the family gets the rest back.
    static void __cdecl ToWholesale(ifaces::cTSObject *object, int32_t price, cITSSimulator *simulator, bool refund);
    // 0x6b34c9: it is taken off: the family pays that rest again.
    static void __cdecl ToFullPrice(ifaces::cTSObject *object, int32_t price, cITSSimulator *simulator);

private:
    static constexpr uint32_t kSaleCursor = 0x3b;

    // The scene's object under the mouse, counted. (A cIObject counts through its aggregate, a virtual base.)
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
        kNotSellable = 0x1f,
        kOutOfStock = 0x20,
        kNoContents = 0x21, // of a display
    };

    bool IsTargetSellable() const;
    // The family can't pay to take the object off sale.
    bool IsTooDearToKeep(ifaces::cTSObject *object);
    void ShowHint(Hint hint);
    void ShowPrice(ifaces::cTSObject *object);

public:
    bool mHasTarget;   // +0x50
    ModelHold mTarget; // +0x54
};
static_assert(offsetof(cTSUserToolObjectForSale, mHasTarget) == 0x50, "mHasTarget offset");
static_assert(offsetof(cTSUserToolObjectForSale, mTarget) == 0x54, "mTarget offset");
static_assert(sizeof(cTSUserToolObjectForSale) == 0x58, "cTSUserToolObjectForSale size");
