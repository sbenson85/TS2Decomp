#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZVariant.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cITSUCPState (iid 0xedaf68b1, 10 slots): the user-control-panel's bag of typed values, keyed by a 32-bit id. A value
// is created the first time it is set; reading a key nothing has set fails.
class cITSUCPState : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xedaf68b1;

    virtual bool SetBool(uint32_t key, uint8_t value) = 0;        // slot 3: the value's slot 12 (SetValBool)
    virtual bool SetUint32(uint32_t key, uint32_t value) = 0;  // slot 4: the value's slot 27 (SetValUint32)
    virtual bool SetSint32(uint32_t key, int32_t value) = 0;   // slot 5: the value's slot 30 (SetValSint32)
    virtual bool GetBool(uint32_t key, uint8_t *out) = 0;      // slot 6: the value's slot 11 (GetValBool)
    virtual bool GetUint32(uint32_t key, uint32_t *out) = 0;   // slot 7: the value's slot 26 (GetValUint32)
    virtual bool GetSint32(uint32_t key, int32_t *out) = 0;    // slot 8: the value's slot 29 (GetValSint32)
    virtual void Clear() = 0;                                  // slot 9: forgets every value
};

// cTSUCPState (0x14 bytes, /O1; main toolbar's lazily made state, cTSMainToolbar::GetControlPanelState).
// Faces (RTTI order): +0 cRZUnknown (game vtable 0xde7b7c, 6 slots), +8 cITSUCPState (0xde7b98, 10 slots).
//   +0xc  the values (a std::map's head node and size)
// Only our code makes one (the toolbar), so its slots are not hooked: they run through our vtables.
class cTSUCPState : public cRZUnknown, public cITSUCPState {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xde7b7c;
    static constexpr uint32_t kOriginalStateVTable = 0xde7b98;

    static const void *OwnVTable();
    static const void *OwnStateVTable();

    cTSUCPState();           // 0x671b29
    ~cTSUCPState() override; // 0x671d64 (deleting 0x671f42)

    cTSUCPState(const cTSUCPState &) = delete;
    cTSUCPState &operator=(const cTSUCPState &) = delete;

    // cIGZUnknown (both faces; +8 uses compiler adjustor thunks)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x6729fe (+8 thunk 0x672a3b)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUCPState
    bool SetBool(uint32_t key, uint8_t value) override;       // slot 3, 0x672b6b
    bool SetUint32(uint32_t key, uint32_t value) override; // slot 4, 0x672b45
    bool SetSint32(uint32_t key, int32_t value) override;  // slot 5, 0x672b1f
    bool GetBool(uint32_t key, uint8_t *out) override;     // slot 6, 0x6727fa
    bool GetUint32(uint32_t key, uint32_t *out) override;  // slot 7, 0x6727d6
    bool GetSint32(uint32_t key, int32_t *out) override;   // slot 8, 0x6727b2
    void Clear() override { mValues.clear(); }             // slot 9, 0x672076 (the tree's clear)

private:
    // 0x67281e: the value at `key`; made, counted and stored first when `create` and there is none. Null when there is
    // none and it is not made.
    cRZVariant *FindValue(uint32_t key, bool create);

    std::map<uint32_t, cRZAutoRefCount<cRZVariant>> mValues; // +0x0c (face +4): the head node, the count
};

static_assert(sizeof(cTSUCPState) == cTSUCPState::kSize, "cTSUCPState size");
static_assert(offsetof(cTSUCPState, mRefCount) == 4, "cTSUCPState::mRefCount offset");

extern "C" const OwnedVTable ts2_cTSUCPState_vftable;
extern "C" const OwnedVTable ts2_cTSUCPState_state_vftable;
inline const void *cTSUCPState::OwnVTable() { return &ts2_cTSUCPState_vftable; }
inline const void *cTSUCPState::OwnStateVTable() { return &ts2_cTSUCPState_state_vftable; }
