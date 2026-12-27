#pragma once
#include "gz/cBaseParser.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSStringSet.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSTutorialEpisodeInfo (interface id 0xccd9c619, game vtable 0xe032f0 at +8 on cTSTutorialEpisodeInfo).
// Slots 3..22 match the image's exact order and ret N widths.
class cITSTutorialEpisodeInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xccd9c619;

    // Slots 3 and 13 store and give the episode's state, +0x98 (+0x90 on this face): 2 complete, 4 locked, any other
    // can be played. cTSTutorialManager sets it and the episode catalog reads it; the parser itself doesn't use it.
    virtual void SetUnidentified90(uint32_t value) = 0;         // slot 3  (0x479930, ret 4)
    virtual void SetTitle(const cIGZString &title) = 0;         // slot 4  (0x7daca3, ret 4)
    virtual void SetDescription(const cIGZString &text) = 0;    // slot 5  (0x7dac80, ret 4)
    virtual void SetNeighborhoodPrefix(const cIGZString &s) = 0;// slot 6  (0x7dac90, ret 4)
    virtual void SetLotName(const cIGZString &name) = 0;        // slot 7  (0x7dac88, ret 4)
    virtual void SetThumbnail(cIGZBuffer *buffer) = 0; // slot 8 (0x7dac98, ret 4) eax-ignored: tail-calls 0x142080 RZUnknownSlot::Assign returning &mThumbnail; sole caller 0x7c980c discards eax
    virtual void SetRewardObjectGuid(uint32_t guid) = 0;        // slot 9  (0x230ed0, ret 4)
    virtual void SetAutoMoveInFamily(bool autoMoveIn) = 0;      // slot 10 (0x3bdbe0, ret 4)
    virtual void SetEpisodeGroup(uint32_t group) = 0;           // slot 11 (0x230b00, ret 4)
    virtual void SetId(uint32_t id) = 0;                        // slot 12 (0x1489e0, ret 4)
    virtual uint32_t GetUnidentified90() = 0;                   // slot 13 (0x24bda0, ret 0)
    virtual cIGZString *GetTitle() = 0;                         // slot 14 (0x142840, ret 0)
    virtual cIGZString *GetDescription() = 0;                   // slot 15 (0x23eec0, ret 0)
    virtual cIGZString *GetNeighborhoodPrefix() = 0;            // slot 16 (0x225280, ret 0)
    virtual cIGZString *GetLotName() = 0;                       // slot 17 (0x6e7c71, ret 0)
    virtual cIGZBuffer *GetThumbnail() = 0;                     // slot 18 (0x253dc0, ret 0)
    virtual uint32_t GetRewardObjectGuid() = 0;                 // slot 19 (0x231570, ret 0)
    virtual bool GetAutoMoveInFamily() = 0;                     // slot 20 (0x3bd900, ret 0)
    virtual uint32_t GetEpisodeGroup() = 0;                     // slot 21 (0x22fa70, ret 0)
    virtual uint32_t GetId() = 0;                               // slot 22 (0x147a30, ret 0)
};

// cTSTutorialEpisodeInfo (0xa4 bytes; game vtables 0xe032d4 at +0, 0xe032f0 at +8).
// Metadata record for one tutorial episode populated by cTSTutorialParser commands.
class cTSTutorialEpisodeInfo : public cRZUnknown, public cITSTutorialEpisodeInfo {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe032d4;
    static constexpr uint32_t kInfoVTable = 0xe032f0;
    static constexpr size_t kSize = 0xa4;

    cTSTutorialEpisodeInfo();                     // 0x7dab22
    ~cTSTutorialEpisodeInfo() noexcept override;  // 0x7daba0 (deleting dtor 0x7dac19)

    bool QueryInterface(uint32_t riid, void **out) override; // 0x7dac3b (thunk 0x7dac78)
    uint32_t AddRef() override;                              // folded 0x146a50 -> 0x148fb0
    uint32_t Release() override;                             // folded 0x1f9aa0 -> 0x1b94e9

    void SetUnidentified90(uint32_t value) override;          // 0x479930
    void SetTitle(const cIGZString &title) override;          // 0x7daca3
    void SetDescription(const cIGZString &text) override;     // 0x7dac80
    void SetNeighborhoodPrefix(const cIGZString &s) override; // 0x7dac90
    void SetLotName(const cIGZString &name) override;         // 0x7dac88
    void SetThumbnail(cIGZBuffer *buffer) override; // 0x7dac98 eax-ignored: tail-calls 0x142080 RZUnknownSlot::Assign returning &mThumbnail; sole caller 0x7c980c discards eax
    void SetRewardObjectGuid(uint32_t guid) override;         // 0x230ed0
    void SetAutoMoveInFamily(bool autoMoveIn) override;       // 0x3bdbe0
    void SetEpisodeGroup(uint32_t group) override;            // 0x230b00
    void SetId(uint32_t id) override;                         // 0x1489e0
    uint32_t GetUnidentified90() override;                    // 0x24bda0
    cIGZString *GetTitle() override;                          // 0x142840
    cIGZString *GetDescription() override;                    // 0x23eec0
    cIGZString *GetNeighborhoodPrefix() override;             // 0x225280
    cIGZString *GetLotName() override;                        // 0x6e7c71
    cIGZBuffer *GetThumbnail() override;                      // 0x253dc0
    uint32_t GetRewardObjectGuid() override;                  // 0x231570
    bool GetAutoMoveInFamily() override;                      // 0x3bd900
    uint32_t GetEpisodeGroup() override;                      // 0x22fa70
    uint32_t GetId() override;                                // 0x147a30

    uint32_t mId = 0;                       // +0x0c
    cRZString mTitle;                       // +0x10
    cRZString mDescription;                 // +0x30
    cRZString mNeighborhoodPrefix;          // +0x50
    cRZString mLotName;                     // +0x70
    uint32_t mRewardObjectGuid = 0;         // +0x90
    uint32_t mEpisodeGroup = 0;             // +0x94
    uint32_t mUnidentified98 = 0;           // +0x98: the episode's state (slots 3 and 13)
    bool mAutoMoveInFamily = false;         // +0x9c
    cRZAutoRefCount<cIGZBuffer> mThumbnail; // +0xa0
};

static_assert(offsetof(cTSTutorialEpisodeInfo, mId) == 0x0c, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mTitle) == 0x10, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mDescription) == 0x30, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mNeighborhoodPrefix) == 0x50, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mLotName) == 0x70, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mRewardObjectGuid) == 0x90, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mEpisodeGroup) == 0x94, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mUnidentified98) == 0x98, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mAutoMoveInFamily) == 0x9c, "cTSTutorialEpisodeInfo layout");
static_assert(offsetof(cTSTutorialEpisodeInfo, mThumbnail) == 0xa0, "cTSTutorialEpisodeInfo layout");
static_assert(sizeof(cTSTutorialEpisodeInfo) == cTSTutorialEpisodeInfo::kSize, "cTSTutorialEpisodeInfo size");

// cTSTutorialParser (0x1d0 bytes; game vtables 0xe01d54 at +0, 0xe01d84 at +448 (+0x1c0), 0xe01d94 at +456 (+0x1c8)).
// Command-script parser that loads tutorial episode metadata from script files.
class cTSTutorialParser : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe01d54;
    static constexpr uint32_t kUnknownVTable = 0xe01d84;
    static constexpr uint32_t kParserVTable = 0xe01d94;
    static constexpr size_t kSize = 0x1d0;

    cTSTutorialParser();                    // 0x7c93b0
    ~cTSTutorialParser() noexcept override; // 0x7c9475 (deleting dtor 0x7c9525)

    // Own primary vtable slots (5..10).
    virtual uint32_t GetEpisodeCount();                         // slot 5  (0x7c9b14)
    virtual cITSTutorialEpisodeInfo *GetEpisodeAt(uint32_t idx);// slot 6  (0x7c9af1)
    virtual cITSTutorialEpisodeInfo *GetCurrentEpisode();       // slot 7  (0x7c9b24)
    virtual bool CreateNewEpisode();                            // slot 8  (0x7c9547)
    virtual bool LoadStringSet(const char *path, uint32_t id);  // slot 9  (0x7c9fdf)
    virtual bool GetString(uint32_t index, cIGZString *out);    // slot 10 (0x7c9b44)

    // cIBaseParser overrides (+456 / +0x1c8 face).
    bool Initialise(uint8_t caseSensitive) override; // slot 0 (0x7c9b64 -> 0x7c9b6c)
    void Reset() override;                           // slot 9 (0x7c95f2 -> 0x7c95fa)

    std::vector<cRZAutoRefCount<cITSTutorialEpisodeInfo>> mEpisodes; // +0x1ac
    cRZAutoRefCount<cITSStringSet> mStringSet;                       // +0x1b8
};

static_assert(offsetof(cTSTutorialParser, mEpisodes) == 0x1ac, "cTSTutorialParser mEpisodes offset");
static_assert(offsetof(cTSTutorialParser, mStringSet) == 0x1b8, "cTSTutorialParser mStringSet offset");
static_assert(sizeof(cTSTutorialParser) == cTSTutorialParser::kSize, "cTSTutorialParser size");

// Hook entry points (src/hook/tables/cTSTutorialParser.cpp).
struct cTSTutorialParserAdapters {
    static cTSTutorialParser *__fastcall Construct(void *memory, void *, uint32_t mostDerived); // 0x7c93b0
};
