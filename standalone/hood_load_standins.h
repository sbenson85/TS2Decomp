#pragma once

// What a loaded neighbourhood asks of classes that are not rebuilt yet, for standalone/hood_load.cpp and its acceptance
// test (tests/hood_load_acceptance.cpp):
//   Inventory        the saved inventories of a neighbourhood, its lots, families and people. It reads past exactly the
//                    words the game's class does, and keeps no token: the game drops a token whose object definition is
//                    unknown, and no object definitions are loaded here. Both sides of the test use it. The record that
//                    holds an inventory goes on after it, so a wrong length leaves the rest of that record unreadable.
//   SavedSimulator   a lot's saved simulator, which refuses its record: a lot is then worth its land.
//   PersonDataCache  the people's object definitions (the Characters packages), none of which is loaded.

#include "gz/cIGZIStream.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "lot_geometry_catalog.h"
#include "lot_geometry_standins.h"
#include "lot_geometry_surroundings.h"
#include "rz/cIGZVariant.h"

#include <cstdint>

namespace hoodload {

using lotcatalog::Unasked;

// The neighbourhood versions at which the saved form of an inventory changed.
inline constexpr uint32_t kVersionTokenWord = 0xb4;        // a token gained a 32-bit word
inline constexpr uint32_t kVersionOwnInventoryWord = 0xbe; // an inventory carries its own version
inline constexpr uint32_t kVersionTokenCategory = 0xc2;    // a token gained a 16-bit word before it
inline constexpr uint32_t kVersionTokenLastWord = 0xcb;    // and one after it

// Reads past one saved token: its guid, flags, the words later versions added, and its properties.
inline void SkipToken(::cIGZIStream &in, uint32_t version)
{
    int32_t word = 0;
    int16_t half = 0;
    in.GetSint32(&word); // guid
    in.GetSint16(&half); // flags
    if (version >= kVersionTokenCategory) in.GetSint16(&half);
    if (version >= kVersionTokenWord) in.GetSint32(&word);
    if (version >= kVersionTokenLastWord) in.GetSint16(&half);
    int32_t properties = 0;
    in.GetSint32(&properties);
    for (int32_t i = 0; i < properties && !in.GetError(); ++i) in.GetSint16(&half);
}

inline void SkipTokens(::cIGZIStream &in, uint32_t version)
{
    int32_t count = 0;
    in.GetSint32(&count);
    for (int32_t i = 0; i < count && !in.GetError(); ++i) SkipToken(in, version);
}

// The slots of cITSInventory (ifaces/cITSInventory.h) in its order; loading uses SetOwner, Read, SetOwnerGroup and the
// dirty flag. A neighbourhood keeps its inventories for its whole life, so the count only frees the last one.
class Inventory final : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x0aba73af;
    static constexpr uint32_t kIid = 0x0aba72b8;

    static void *__cdecl Create() { return static_cast<cIGZUnknown *>(new Inventory); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kIid) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        if (--mRefs) return mRefs;
        delete this;
        return 0;
    }

    // UNKNOWN: UnidentifiedInventorySlotN are slots of the game's inventory interface (ifaces::cITSInventory) that no fact
    // names yet. Loading a neighbourhood calls none of them, or they would end the program (Unasked).
    virtual uint8_t Write(void *) { Unasked("inventory", "Write"); }
    virtual uint8_t Read(::cIGZIStream *in)
    {
        const uint32_t saved = *in->GetOwner()->AsUint32Ref();
        uint32_t own = saved;
        if (saved >= kVersionOwnInventoryWord) in->GetUint32(&own);
        SkipTokens(*in, saved); // the entries
        SkipTokens(*in, saved); // the tokens
        return in->GetError() == 0;
    }
    virtual void UnidentifiedInventorySlot5() { Unasked("inventory", "slot 5"); }
    virtual void SetOwner(uint32_t, uint32_t) {}
    virtual void UnidentifiedInventorySlot7() { Unasked("inventory", "slot 7"); }
    virtual void UnidentifiedInventorySlot8() { Unasked("inventory", "slot 8"); }
    virtual void ClearTokens(uint8_t) {}
    virtual void ClearEntries() {}
    virtual void UnidentifiedInventorySlot11() { Unasked("inventory", "slot 11"); }
    virtual void SetDirty(uint8_t) {}
    virtual void UnidentifiedInventorySlot13() { Unasked("inventory", "slot 13"); }
    virtual void UnidentifiedInventorySlot14() { Unasked("inventory", "slot 14"); }
    virtual void AddToken() { Unasked("inventory", "AddToken"); }
    virtual void UnidentifiedInventorySlot16() { Unasked("inventory", "slot 16"); }
    virtual void UnidentifiedInventorySlot17() { Unasked("inventory", "slot 17"); }
    virtual void UnidentifiedInventorySlot18() { Unasked("inventory", "slot 18"); }
    virtual void PurgeMarkedTokens() { Unasked("inventory", "PurgeMarkedTokens"); }
    virtual void UnidentifiedInventorySlot20() { Unasked("inventory", "slot 20"); }
    virtual void UnidentifiedInventorySlot21() { Unasked("inventory", "slot 21"); }
    virtual void UnidentifiedInventorySlot22() { Unasked("inventory", "slot 22"); }
    virtual void UnidentifiedInventorySlot23() { Unasked("inventory", "slot 23"); }
    virtual void UnidentifiedInventorySlot24() { Unasked("inventory", "slot 24"); }
    virtual void FindToken() { Unasked("inventory", "FindToken"); }
    virtual void UnidentifiedInventorySlot26() { Unasked("inventory", "slot 26"); }
    virtual void UnidentifiedInventorySlot27() { Unasked("inventory", "slot 27"); }
    virtual void TokensBegin() { Unasked("inventory", "TokensBegin"); }
    virtual void TokensEnd() { Unasked("inventory", "TokensEnd"); }
    virtual void UnidentifiedInventorySlot30() { Unasked("inventory", "slot 30"); }
    virtual void UnidentifiedInventorySlot31() { Unasked("inventory", "slot 31"); }
    virtual void AddEntry() { Unasked("inventory", "AddEntry"); }
    virtual void UnidentifiedInventorySlot33() { Unasked("inventory", "slot 33"); }
    virtual void UnidentifiedInventorySlot34() { Unasked("inventory", "slot 34"); }
    virtual void UnidentifiedInventorySlot35() { Unasked("inventory", "slot 35"); }
    virtual void UnidentifiedInventorySlot36() { Unasked("inventory", "slot 36"); }
    virtual void UnidentifiedInventorySlot37() { Unasked("inventory", "slot 37"); }
    virtual void UnidentifiedInventorySlot38() { Unasked("inventory", "slot 38"); }
    virtual void UnidentifiedInventorySlot39() { Unasked("inventory", "slot 39"); }
    virtual void UnidentifiedInventorySlot40() { Unasked("inventory", "slot 40"); }
    virtual void UnidentifiedInventorySlot41() { Unasked("inventory", "slot 41"); }
    virtual void EntriesBegin() { Unasked("inventory", "EntriesBegin"); }
    virtual void EntriesEnd() { Unasked("inventory", "EntriesEnd"); }
    virtual void UnidentifiedInventorySlot44() { Unasked("inventory", "slot 44"); }
    virtual void SetOwnerGroup(uint32_t) {}
    virtual void UnidentifiedInventorySlot46() { Unasked("inventory", "slot 46"); }
    virtual void ValidateTokens() { Unasked("inventory", "ValidateTokens"); }

private:
    uint32_t mRefs = 0;
};

// cTSNeighborhood::GetLotValue reads a lot's saved simulator for its worth, and values the land when it cannot.
class SavedSimulator final : public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x53494d49;

    static void *__cdecl Create() { return static_cast<cIGZUnknown *>(new SavedSimulator); }

    bool QueryInterface(uint32_t, void **out) override
    {
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        if (--mRefs) return mRefs;
        delete this;
        return 0;
    }
    bool Write(ifaces::cIGZOStream *) override { Unasked("saved simulator", "Write"); }
    bool Read(ifaces::cIGZIStream *) override { return false; }
    uint32_t GetGZCLSID() override { return kClassId; }

private:
    uint32_t mRefs = 0;
};

// No lot is being played, so no family is the active one.
class NobodyPlays final : public lotstandins::GameStateController {
public:
    ifaces::cITSFamily *GetActiveFamily() override { return nullptr; }
};

// Nor is any neighbour a person in the simulation.
class NoPeople final : public lotstandins::ObjectTable {
public:
    void *FindObjectByHandle(uint32_t) override { return nullptr; }
};

// The slots of ifaces::NbrPersonDataCache in its order. The globals keep it and count it, but do not own it.
// UNKNOWN: UnidentifiedPersonDataSlotN are slots no fact names yet. Loading a neighbourhood calls none of them, or they
// would end the program (Unasked).
class PersonDataCache final : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **) override { Unasked("person data", "QueryInterface"); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    virtual void UnidentifiedPersonDataSlot3() { Unasked("person data", "slot 3"); }
    virtual void UnidentifiedPersonDataSlot4() { Unasked("person data", "slot 4"); }
    virtual void UnidentifiedPersonDataSlot5() { Unasked("person data", "slot 5"); }
    virtual void UnidentifiedPersonDataSlot6() { Unasked("person data", "slot 6"); }
    virtual void UnidentifiedPersonDataSlot7() { Unasked("person data", "slot 7"); }
    virtual void UnidentifiedPersonDataSlot8() { Unasked("person data", "slot 8"); }
    virtual void UnidentifiedPersonDataSlot9() { Unasked("person data", "slot 9"); }
    virtual void UnidentifiedPersonDataSlot10() { Unasked("person data", "slot 10"); }
    virtual void UnidentifiedPersonDataSlot11() { Unasked("person data", "slot 11"); }
    virtual void UnidentifiedPersonDataSlot12() { Unasked("person data", "slot 12"); }
    virtual void UnidentifiedPersonDataSlot13() { Unasked("person data", "slot 13"); }
    virtual void *GetPersonData(uint32_t) { return nullptr; }
};

} // namespace hoodload
