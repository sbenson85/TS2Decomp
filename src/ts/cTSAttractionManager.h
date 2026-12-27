#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSAttractionManager (0x18 bytes, the game's vtables 0xdc8848 at +0 and 0xdc8878 at +4): the catalogue of attractions,
// the traits a Sim can be turned on or off by (Nightlife's chemistry). There are 34 of them. A Sim's choices are bit masks
// in its person data: three words of turn-ons and three of turn-offs, each attraction one bit of one word of either kind.
// The manager maps between the two, for the turn-ons picker, the Sim panel and the chemistry that uses them.
//
// Standalone shape (lane 261222zf): COM class 0x6fa08aab, made only by the factory Create (hooked; registered by the
// director in src/rz/COMDirectorData.cpp), so every manager carries our compiler's vtables. cTSStartupController::Startup
// (0xc3fd0a) calls Init and the teardown (0xc3a866) Shutdown. RVAs are 1.18.0.187.

// The person data words (cITSNeighbor::GetAttribute's index) that hold a Sim's turn-ons and turn-offs.
enum AttractionData : int16_t {
    kTurnOns1 = 0xb6,
    kTurnOns2 = 0xb7,
    kTurnOffs1 = 0xb8,
    kTurnOffs2 = 0xb9,
    kTurnOns3 = 0xc9,
    kTurnOffs3 = 0xca,
};

// One attraction (0x20 bytes).
struct cTSAttraction {
    uint32_t mIndex;          // +0x00 in the catalogue
    uint16_t mFlag;           // +0x04 its bit in the data words, from 1
    int16_t mTurnOnData;      // +0x06 the person data word it is a turn-on in
    int16_t mTurnOffData;     // +0x08 and a turn-off in
    uint16_t mNameTable;      // +0x0a the string table of its name
    uint16_t mNameString;     // +0x0c the string's number, from 1
    uint32_t mNameGroup;      // +0x10 the string table's group
    uint32_t mIcon;           // +0x14 the picker's image (instance id)
    uint32_t mOptionMask;     // +0x18 the installed products that have it (appinit::GetOptionMask)
    const char *mDebugName;   // +0x1c

    // The bit in the data words.
    uint32_t FlagBit() const { return 1u << (mFlag - 1); }
};
static_assert(sizeof(cTSAttraction) == 0x20 && offsetof(cTSAttraction, mNameGroup) == 0x10, "cTSAttraction layout");

// The callers' vectors grow on the allocator service.
using cTSAttractionPtrVector = std::vector<const cTSAttraction *, GZServiceAllocator<const cTSAttraction *>>;

class cITSAttractionManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8fa08ab0;

    virtual bool Init() = 0;                                                                            // 3
    virtual bool Shutdown() = 0;                                                                        // 4
    virtual bool GetTurnOns(int32_t neighborId, cTSAttractionPtrVector *out) = 0;                       // 5
    virtual bool GetTurnOffs(int32_t neighborId, cTSAttractionPtrVector *out) = 0;                      // 6
    virtual void GetFlaggedAttractions(int32_t data, uint32_t flags, cTSAttractionPtrVector *out) = 0;  // 7
    virtual void GetAvailableAttractions(cTSAttractionPtrVector *out) = 0;                              // 8
    virtual const cTSAttraction *GetAttraction(uint32_t index) = 0;                                     // 9
    virtual void SetFlag(const cTSAttraction *attraction, bool turnOn, uint16_t *flags1, uint16_t *flags2,
                         uint16_t *flags3) = 0;                                                         // 10
};

class cTSAttractionManager : public cITSAttractionManager, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdc8848; // the game's
    static constexpr uint32_t kRefCountVTable = 0xdc8878;
    static const void *OwnVTable(); // ours: the words our constructor stores
    static const void *OwnRefCountVTable();

    static cTSAttractionManager *__cdecl Create(); // 0x458dc0: the COM factory: a new one, not counted

    cTSAttractionManager() = default;
    ~cTSAttractionManager() override; // +4 slot 3, 0x458d40 (thunk 0x458d33): the scalar deleting destructor

    bool QueryInterface(uint32_t riid, void **out) override;      // 0: 0x45a000 (+4 thunk 0x45a027)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // 1: folded
    uint32_t Release() override { return cRZUnknown::Release(); } // 2: folded

    // 3: 0x4590d0: fills the catalogue anew. True.
    bool Init() override;
    // 4: 0x45a0d0: empties it. True.
    bool Shutdown() override;
    // 5: 0x458f30: the Sim's turn-ons added to `out` (none when there is no such neighbour). Always false; no caller looks.
    bool GetTurnOns(int32_t neighborId, cTSAttractionPtrVector *out) override;
    // 6: 0x458e80: the same for its turn-offs.
    bool GetTurnOffs(int32_t neighborId, cTSAttractionPtrVector *out) override;
    // 7: 0x459040: adds the attractions of the person data word `data` whose bits `flags` has (its low 16 bits), those of
    // products that are not installed left out.
    void GetFlaggedAttractions(int32_t data, uint32_t flags, cTSAttractionPtrVector *out) override;
    // 8: 0x458fe0: adds every attraction of the installed products.
    void GetAvailableAttractions(cTSAttractionPtrVector *out) override;
    // 9: 0x458e60: null past the end.
    const cTSAttraction *GetAttraction(uint32_t index) override;
    // 10: 0x45a030: sets the attraction's bit in the word it belongs to: of the turn-ons' three words (`turnOn`) or the
    // turn-offs'. A null attraction sets nothing.
    void SetFlag(const cTSAttraction *attraction, bool turnOn, uint16_t *flags1, uint16_t *flags2,
                 uint16_t *flags3) override;

    std::vector<cTSAttraction> mAttractions; // +0x0c
};
static_assert(sizeof(cTSAttractionManager) == 0x18, "cTSAttractionManager size");
static_assert(offsetof(cTSAttractionManager, mAttractions) == 0x0c, "cTSAttractionManager layout");

// The compiler's vtables of the class, as plain symbols.
extern "C" const uint8_t ts2_cTSAttractionManager_vftable;
extern "C" const uint8_t ts2_cTSAttractionManager_refcount_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSAttractionManager_vftable=??_7cTSAttractionManager@@6BcITSAttractionManager@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSAttractionManager_refcount_vftable=??_7cTSAttractionManager@@6BcRZUnknown@@@")
inline const void *cTSAttractionManager::OwnVTable() { return &ts2_cTSAttractionManager_vftable; }
inline const void *cTSAttractionManager::OwnRefCountVTable() { return &ts2_cTSAttractionManager_refcount_vftable; }
