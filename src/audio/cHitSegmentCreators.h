#pragma once
// The two creators the sound manager asks for a sound nobody has registered (lane 261225zr): cIGZSndMgr::AddCreator takes
// them, and cHitIniFile configures them from their section of the sound ini file. RVAs 1.18.0.187, /O1.
//   cHitSegmentTrackCreator (class 0xdc45dcb1): a HIT track player for the track with the sound's id;
//   cHitSegmentDataSourceChannelCreator (class 0x2b2eb869): a sound of the renderer's for the sound data with the id.
#include "audio/SoundCreatorInterfaces.h"
#include "gz/cGZSndMgr.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <list>

class cHitSegmentTrackCreator : public cIGZSoundCreator,
                                public cIGZSoundCreatorSoundDefRegistrar,
                                public cIGZSndDefParserRegistrar {
public:
    static constexpr uint32_t kVTable = 0xe81578; // the game's
    static constexpr uint32_t kRegistrarVTable = 0xe81590;
    static constexpr uint32_t kParserVTable = 0xe815a4;

    cHitSegmentTrackCreator(); // 0xb29eb2
    cHitSegmentTrackCreator(const cHitSegmentTrackCreator &) = delete;
    cHitSegmentTrackCreator &operator=(const cHitSegmentTrackCreator &) = delete;

    static cHitSegmentTrackCreator *__cdecl Create(); // 0xb2a388: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xb2a5a9
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x145a50
    uint32_t Release() override;                             // slot 2, folded 0x213a7f
    // A player of the first track that a registered group has.
    bool CreateSound(uint32_t instance, uint32_t instanceHigh, uint32_t a, uint32_t b, uint32_t riid, void **out) override; // slot 3, 0xb2a14b
    virtual ~cHitSegmentTrackCreator();                      // slot 4, 0xb2a02d (0xb29f9f)

    bool RegisterGroup(uint32_t group, const cIGZString *value, uint32_t c, uint32_t d) override; // +4 slot 3, 0xb2a680
    bool SetParser(cIGZUnknown *parser) override;            // +8 slot 3, folded 0xb2a694

private:
    uint32_t mRefCount = 0;                                 // +0x0c
    cRZAutoRefCount<cIGZPersistResourceManager> mResources; // +0x10
    std::list<uint32_t> mGroups;                            // +0x14
    cRZAutoRefCount<cIGZUnknown> mParser;                   // +0x1c: nothing uses it

    static void CheckLayout();
};
static_assert(sizeof(cHitSegmentTrackCreator) == 0x20);

class cHitSegmentDataSourceChannelCreator : public cIGZSoundCreator,
                                            public cIGZSoundCreatorSoundDefRegistrar,
                                            public cIGZSndDefParserRegistrar {
public:
    static constexpr uint32_t kVTable = 0xe815b8; // the game's
    static constexpr uint32_t kRegistrarVTable = 0xe815d0;
    static constexpr uint32_t kParserVTable = 0xe815e4;

    cHitSegmentDataSourceChannelCreator(); // 0xb29e3b
    cHitSegmentDataSourceChannelCreator(const cHitSegmentDataSourceChannelCreator &) = delete;
    cHitSegmentDataSourceChannelCreator &operator=(const cHitSegmentDataSourceChannelCreator &) = delete;

    static cHitSegmentDataSourceChannelCreator *__cdecl Create(); // 0xb2a372: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xb2a5a9
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x145a50
    uint32_t Release() override;                             // slot 2, folded 0x213a7f
    // A sound that plays the data source the sound manager makes for the id.
    bool CreateSound(uint32_t instance, uint32_t instanceHigh, uint32_t a, uint32_t b, uint32_t riid, void **out) override; // slot 3, 0xb2a06b
    virtual ~cHitSegmentDataSourceChannelCreator();           // slot 4, 0xb2a00e (0xb29f2f)

    bool RegisterGroup(uint32_t group, const cIGZString *value, uint32_t c, uint32_t d) override; // +4 slot 3, 0xb2a66c
    bool SetParser(cIGZUnknown *parser) override;             // +8 slot 3, folded 0xb2a694

private:
    uint32_t mRefCount = 0;                                 // +0x0c
    std::list<uint32_t> mGroups;                            // +0x10: nothing reads them
    cRZAutoRefCount<cIGZPersistResourceManager> mResources; // +0x18: nothing uses it
    cRZAutoRefCount<cIGZUnknown> mParser;                   // +0x1c: nothing uses it
    cRZAutoRefCount<cIGZSndMgr> mSoundManager;              // +0x20

    static void CheckLayout();
};
static_assert(sizeof(cHitSegmentDataSourceChannelCreator) == 0x24);
