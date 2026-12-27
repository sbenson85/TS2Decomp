#pragma once
// The filters Create-a-Sim's panels of hair and clothes put on what they find for the edited Sim (cTSUICASComponent's held
// object): which items of the fragments of a query the panel lists. RVAs are 1.18.0.187.
#include "cas/cTSCASSystem.h" // CASItem
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>

namespace nTSUICAS {

class cITSFragmentFilter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x50b4ee7f;

    virtual bool Accept(const nTSCASCore::CASItem *item) = 0; // slot 3
    virtual bool IsEnabled() = 0;                             // slot 4: the panel lists everything when not
};

// cTSFragmentFilterBase (0xc bytes; vtables +0 0xdf7e98, +8 0xdf7eb4): the count, and an interface that is always enabled.
class cTSFragmentFilterBase : public cRZUnknown, public cITSFragmentFilter {
public:
    cTSFragmentFilterBase() {}                            // 0x75641e
    ~cTSFragmentFilterBase() noexcept override = default; // (deleting: slot 3, folded with cTSClothingFilter's)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x759042
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool IsEnabled() override { return true; } // slot 4 (folded 0x144910)
};
static_assert(sizeof(cTSFragmentFilterBase) == 0xc, "layout");

// cTSClothingFilter (0xc bytes; vtables +0 0xddc5cc, +8 0xddc5e8).
class cTSClothingFilter : public cTSFragmentFilterBase {
public:
    cTSClothingFilter() {}                            // 0x5ebd91
    ~cTSClothingFilter() noexcept override = default; // (deleting: slot 3, 0x5ebf52)

    // Slot 3, 0x5ecf1b: what is worn, save the bare bodies skin tones have.
    bool Accept(const nTSCASCore::CASItem *item) override;
};
static_assert(sizeof(cTSClothingFilter) == 0xc, "layout");

// cTSHairFilter (0x1c bytes; vtables +0 0xddf210, +8 0xddf22c): the hair styles of a player's own colour. The game's have a
// hair tone that stands for its colour (HairColorKey); a style with any other tone is custom.
class cTSHairFilter : public cTSFragmentFilterBase {
public:
    static constexpr uint32_t kIid = 0xd0b524cc;
    // The hair tone of styles dyed in colours no hair has.
    static constexpr cGZPersistResourceKey kDyedTone{6, 0, 0, 0}; // the text 0x10dc2f4 is made from

    explicit cTSHairFilter(nTSCASCore::cITSCASSystem *system) : mCASSystem(system) {} // 0x5fcfc4
    ~cTSHairFilter() noexcept override = default;                                     // (deleting: slot 3, 0x5fd132)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5fe25b
    bool Accept(const nTSCASCore::CASItem *item) override;   // slot 3, 0x5fe19d
    bool IsEnabled() override { return mOnlyCustom; }        // slot 4 (folded 0x150f10)

    // Whom the styles are for: the editor's codes (PartKindBit, PartSubKindCode).
    void SetAge(uint32_t code);    // 0x5fe2ea
    void SetGender(uint32_t code); // 0x5fe2fe

    void SetOnlyCustom(bool onlyCustom) { mOnlyCustom = onlyCustom; } // (folded 0x1b9690)
    void SetShowsDyed(bool shows) { mShowsDyed = shows; }             // (folded 0x4119e0)

    nTSCASCore::cITSCASSystem *mCASSystem; // +0x0c not counted; nothing asks it anything
    uint32_t mAges = 0x7f;                 // +0x10 bits
    uint32_t mGenders = 3;                 // +0x14 bits
    bool mOnlyCustom = true;               // +0x18 or every style
    bool mShowsDyed = false;               // +0x19 kDyedTone's too
};
static_assert(sizeof(cTSHairFilter) == 0x1c, "layout");
static_assert(offsetof(cTSHairFilter, mAges) == 0x10, "layout");
static_assert(offsetof(cTSHairFilter, mShowsDyed) == 0x19, "layout");

// The game's RVAs of the slots 0 (src/hook/tables/TSUICAS.cpp).
struct CASPartFilterAdapters {
    static bool __fastcall QueryBaseInterface(cTSFragmentFilterBase *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall QueryHairInterface(cTSHairFilter *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
