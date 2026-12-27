#pragma once
// cHitControlGroup (lane 261223o): a group of HIT sounds. It keeps a volume and a name behind a sound's interface and answers
// everything else with a constant. 0x40 bytes, /O1. RVAs 1.18.0.187.
//
// Faces (RTTI order): +0 cIHitControlGroup (vtable 0xe81a20, 30 slots), +4 cIGZSnd (0xe81a9c, 37 slots).
//
// Built only by cHitMan::GetControlGroup (0xb2d488, hooked; src/audio/cHitMan.h), so every group carries our vtables.
#include "audio/cIHitControlGroup.h"
#include "gz/cIGZSnd.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <set>

class cHitControlGroup : public cIHitControlGroup, public cIGZSnd {
public:
    static constexpr uint32_t kVTable = 0xe81a20;
    static constexpr uint32_t kSndVTable = 0xe81a9c; // +4
    static constexpr uint32_t kFullVolume = 0x400;

    explicit cHitControlGroup(int32_t groupId) : mGroupId(groupId) {} // 0xb2cd8f

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb2e181, thunk 0xb2e1b3; the sound's iid is not among its answers
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x15e520, thunk 0x1f4daf
    uint32_t Release() override;                             // 0xb2e3b1, thunk 0xb2e3c8

    // ---- cIHitControlGroup ----
    void AddNumber(int32_t number) override { mNumbers.insert(number); } // 0xb2d397
    cIGZSnd *AsSnd() override { return this; }                           // folded 0x1c04e0

    // slot 5, 0xb2d1d7 (0xb2cfb4)
    virtual ~cHitControlGroup() {}

    // Slots 6 to 29 are constant answers (folded bodies but for 16), of no interface the class has. Nothing uses them (src/,
    // tests/ and standalone/ searched by slot name; the groups are reached as cIHitControlGroup and cIGZSnd only). The
    // argument counts and answers of 17 to 28 are those of cIGZSnd3D's slots 4 and 6 to 16, which it does not derive from.
    virtual bool UnidentifiedGroupSlot6(uint32_t, uint32_t, uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot7(uint32_t, uint32_t) { return false; }
    virtual uint32_t UnidentifiedGroupSlot8(uint32_t) { return 0; }
    virtual bool UnidentifiedGroupSlot9(uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot10(uint32_t, uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot11(uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot12(uint32_t) { return true; }
    virtual bool UnidentifiedGroupSlot13(uint32_t, uint32_t, uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot14(uint32_t, uint32_t, uint32_t) { return true; }
    virtual void UnidentifiedGroupSlot15(uint32_t) {}
    virtual uint32_t UnidentifiedGroupSlot16(uint32_t) { return 1; } // 0xb2e3ab
    virtual void UnidentifiedGroupSlot17(uint32_t, uint32_t, uint32_t) {}
    virtual void UnidentifiedGroupSlot18(uint32_t, uint32_t, uint32_t) {}
    virtual bool UnidentifiedGroupSlot19(uint32_t, uint32_t, uint32_t) { return false; }
    virtual void UnidentifiedGroupSlot20(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {}
    virtual bool UnidentifiedGroupSlot21(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
    virtual void UnidentifiedGroupSlot22(uint32_t) {}
    virtual void UnidentifiedGroupSlot23(uint32_t) {}
    virtual bool UnidentifiedGroupSlot24(uint32_t) { return false; }
    virtual void UnidentifiedGroupSlot25(uint32_t) {}
    virtual bool UnidentifiedGroupSlot26(uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot27(uint32_t) { return false; }
    virtual bool UnidentifiedGroupSlot28() { return false; }
    virtual uint32_t UnidentifiedGroupSlot29() { return 0; }

    // ---- cIGZSnd ----
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) override { return true; }
    bool Play(uint32_t, uint32_t, uint32_t) override { return false; }
    bool IsPlaying() override { return true; }
    bool Stop() override { return true; }
    bool Finish() override { return true; }
    uint32_t GetId() override { return mSoundId; }                 // folded 0x147a30
    void SetId(uint32_t id) override { mSoundId = id; }            // folded 0x1489e0
    bool Load() override { return true; }
    bool Unload() override { return true; }
    bool IsLoaded() override { return true; }
    bool Pause(uint32_t) override { return true; }
    bool Resume() override { return true; }
    bool IsPaused() override { return true; }
    uint32_t GetVolume() override { return mVolume; }              // folded 0x149cf0
    bool SetVolume(uint32_t volume) override { mVolume = volume; return true; } // folded 0x1eec40
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool IsFading() override { return false; }
    uint32_t GetPan() override { return 0; }
    bool SetPan(uint32_t) override { return true; }
    bool SetPitch(uint32_t) override { return false; }
    // The slots gz/cIGZSnd.h has no name for (vtable 0xe81a9c; what they are, by cGZSndEa's bodies, is told there): constant
    // answers, but 33 and 34 set and give the name. The header types their arguments as a word and a number's address; what
    // comes is a string.
    bool UnidentifiedSlot10() override { return false; }
    uint32_t UnidentifiedSlot11() override { return 0; }
    uint32_t UnidentifiedSlot26() override { return 0; }
    uint32_t UnidentifiedSlot28() override { return 0; }
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return true; }
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return true; }
    uint32_t UnidentifiedSlot31() override { return 0; }
    void UnidentifiedSlot32(uint32_t) override {}
    bool UnidentifiedSlot33(uint32_t name) override; // 0xb2e587: SetName
    bool UnidentifiedSlot34(int32_t *name) override; // folded 0x96a874: GetName
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override { return false; }
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override { return false; }

    // DEVIATION(init): 0xb2cd8f leaves the sound id as the memory had it
    uint32_t mSoundId = 0;             // +0x08 the sound face's id
    int32_t mRefCount = 0;             // +0x0c
    int32_t mGroupId;                  // +0x10 the id cHitMan knows the group by
    uint32_t mVolume = kFullVolume;    // +0x14
    std::set<int32_t> mNumbers;        // +0x18: filled by slot 3 (0xb2d39f); no method reads it
    cRZString mName;                   // +0x20
};
static_assert(sizeof(cHitControlGroup) == 0x40, "new 0x40 in cHitMan::GetControlGroup");
static_assert(offsetof(cHitControlGroup, mSoundId) == 8 && offsetof(cHitControlGroup, mGroupId) == 0x10 &&
              offsetof(cHitControlGroup, mNumbers) == 0x18 && offsetof(cHitControlGroup, mName) == 0x20);
