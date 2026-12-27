#pragma once
// cHitList (RTTI name): the sounds a HIT script picks from, by 64-bit id. 0x20 bytes, /O1 (cHitList.size.cpp). RVAs
// 1.18.0.187. Lane 261223t.
//
// Choose takes a random sound out of mSounds and puts it at the end of mHistory, the sounds chosen before; while the history
// is longer than its limit its oldest sound goes back. So a sound isn't repeated before mHistoryLimit others were chosen. The
// limit is half of the sounds until SetCriterion sets one.
//
// Face: cIHitList (vtable 0xe83670, 21 slots). Made by the class factory 0xb2a32d (class 0x7b1acfcd) and as the base part of
// cHitResource<cHitList> (audio/cHitResource.h), whose slots follow the list's: no slot can be added.
#include "game/owned.h"
#include "gz/cIHit.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cIGZOStream;

class cHitList : public cIHitList {
public:
    static constexpr uint32_t kVTable = 0xe83670; // the game's
    using SoundList = std::list<uint64_t>;

    static cIHitList *__cdecl Create(); // 0xb2a32d: the factory of class 0x7b1acfcd

    cHitList(); // 0xb3772a
    cHitList(const cHitList &) = delete;
    cHitList &operator=(const cHitList &) = default; // the copy of cHitResource<cHitList>::Clone, the count too (0xb2ee24)

    bool QueryInterface(uint32_t riid, void **out) override;                     // 0, 0xb378c0
    uint32_t AddRef() override { return ++mRefCount; }                           // 1 (folded 0x148fb0)
    uint32_t Release() override;                                                 // 2, 0xb37a2e
    bool UnidentifiedSlot3(uint32_t) override { return false; }                      // 3 (folded 0x18a7a0)
    bool Add(uint32_t idLow, uint32_t idHigh) override;                          // 4, 0xb377b8
    bool Remove(uint32_t idLow, uint32_t idHigh) override;                       // 5, 0xb37a45: every one with the id
    bool Clear() override;                                                       // 6, 0xb37a8b
    bool SetCriterion(uint32_t criterion) override;                              // 7, 0xb308d8: the history's limit
    uint64_t Choose() override;                                                  // 8, 0xb377f4
    int32_t GetCount() override;                                                 // 9, 0xb2f924: the history's too
    bool UnidentifiedSlot10(uint32_t, uint32_t) override { return false; }         // 10 (folded 0x1474b0)
    bool GetAt(int32_t index, uint32_t *idLow, uint32_t *idHigh) override;       // 11, 0xb378a4
    bool UnidentifiedSlot12(uint32_t, uint32_t) override { return false; }         // 12 (folded 0x1474b0)
    bool UnidentifiedSlot13(uint32_t, uint32_t) override { return false; }         // 13 (folded 0x1474b0)
    bool SetAt(int32_t index, uint32_t idLow, uint32_t idHigh) override;         // 14, 0xb37afa
    bool UnidentifiedSlot15(uint32_t, uint32_t) override { return false; }         // 15 (folded 0x1474b0)
    bool RemoveAt(int32_t index) override;                                       // 16, 0xb37aa2
    virtual ~cHitList();                                                         // 17: 0xb3775c; deleting 0xb37799
    virtual uint32_t GetRefCount() { return mRefCount; }                          // 18 (folded 0x147a30)
    // The list as a resource. Neither 0xb3790f nor 0xb37b5b uses its last two arguments.
    virtual bool Read(cIGZUnknown *record, uint32_t b, uint32_t c);              // 19, 0xb3790f
    virtual bool Write(cIGZOStream *stream, uint32_t b, uint32_t c);             // 20, 0xb37b5b

private:
    friend struct cHitListAdapters;

    void UpdateHistoryLimit();
    uint32_t RandomIndex(uint32_t count); // 0xb378f2
    // The sound at `index` of the sounds, then of the history: null when there is none.
    struct Place {
        SoundList *mList = nullptr;
        SoundList::iterator mAt;
    };
    Place Find(uint32_t index);

    int32_t mRefCount = 0;      // +4: compared as signed
    SoundList mSounds;          // +8: the ones Choose picks from
    SoundList mHistory;         // +0x10: the ones chosen lately, the oldest first
    int32_t mHistoryLimit = 10; // +0x18
    bool mLimitSet = false;     // +0x1c: by SetCriterion

    static void CheckLayout();
};
static_assert(sizeof(cHitList) == 0x20);

// The number of lists alive (0x10faec0): only counted, never read.
TS2_OWNED_STATIC(int32_t, 10faec0);

// The game's entry points: the slots its own table holds, and the helpers. The calls are qualified: they run this class's
// body, whatever table the object has.
struct cHitListAdapters {
    static cHitList *__fastcall Construct(void *memory, void *);                             // 0xb3772a
    static void __fastcall Destruct(cHitList *list, void *);                                 // 0xb3775c
    static cHitList *__fastcall DeletingDestructor(cHitList *list, void *, uint32_t flags);  // 0xb37799
    static uint32_t __fastcall RandomIndex(cHitList *list, void *, uint32_t count);          // 0xb378f2
    static bool __fastcall QueryInterface(cHitList *list, void *, uint32_t riid, void **out); // 0xb378c0
    static uint32_t __fastcall Release(cHitList *list, void *);                              // 0xb37a2e
    static bool __fastcall Add(cHitList *list, void *, uint32_t idLow, uint32_t idHigh);     // 0xb377b8
    static bool __fastcall Remove(cHitList *list, void *, uint32_t idLow, uint32_t idHigh);  // 0xb37a45
    static bool __fastcall Clear(cHitList *list, void *);                                    // 0xb37a8b
    static bool __fastcall SetCriterion(cHitList *list, void *, uint32_t criterion);         // 0xb308d8
    static uint64_t __fastcall Choose(cHitList *list, void *);                               // 0xb377f4
    static int32_t __fastcall GetCount(cHitList *list, void *);                              // 0xb2f924
    static bool __fastcall GetAt(cHitList *list, void *, int32_t index, uint32_t *idLow, uint32_t *idHigh); // 0xb378a4
    static bool __fastcall SetAt(cHitList *list, void *, int32_t index, uint32_t idLow, uint32_t idHigh);   // 0xb37afa
    static bool __fastcall RemoveAt(cHitList *list, void *, int32_t index);                  // 0xb37aa2
    static bool __fastcall Read(cHitList *list, void *, cIGZUnknown *record, uint32_t b, uint32_t c);   // 0xb3790f
    static bool __fastcall Write(cHitList *list, void *, cIGZOStream *stream, uint32_t b, uint32_t c);  // 0xb37b5b
};
