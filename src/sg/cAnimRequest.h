#pragma once
#include "rz/cRZString.h"
#include "sg/cIAnimRequest.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

// nTSSG::cAnimRequest (lane 261124q, row SDB-2): the COM director's class 0x9d0ce69 (registered by COMDirectorData's
// list, created by the factory 0x2b6380), one animation request: what to play (a name, a tag, an animation taken from
// a choreography request), how (flags, times, blend values, a transform) and an event callback, all set and read
// through cIAnimRequest and streamed whole (version 11). RVAs are 1.18.0.187.
//
// The layout (from the compiler, checked below; the image's 0x100 bytes, 4-aligned):
//   +0x00 primary vtable (the image's 0xdb3dac: 0 the deleting destructor 0x2b6260, sized delete 0x100)
//   +0x04 vbptr (the cIGZUnknown and the face); +0x08 the reference count; +0x0c .. +0xeb the members below
//   +0xec vtordisp, +0xf0 cIGZUnknown (the image's 0xdb3db4)
//   +0xf4 vtordisp, +0xf8 the cIAnimRequest face (the image's 0xdb3dc4, 59 slots), its vbptr +0xfc
// The image's face bodies take `this` = object + 0xf8 behind vtordisp thunks (`sub ecx,[ecx-4]; jmp body`); ours are
// the compiler's. Only the factory is hooked: the constructor is called only by it, the destructor only by the
// deleting destructor, the class-id getter 0x2b6400 only by the (hooked) cDllCOMDirector constructor, so every other
// entry is in effect through callers (db/status/cAnimRequest.jsonl). Face slots 6, 9, 13-15, 19, 21, 23, 27, 32-34, 37,
// 39, 42-44, 48, 50, 52 and 56 are bodies the image folds with other classes (shared, not ours): ours are overrides of
// their own.
class cAnimRequest : public virtual cIAnimRequest {
public:
    static constexpr uint32_t kSize = 0x100;
    static constexpr uint32_t kClassId = 0x9d0ce69;
    static constexpr uint32_t kVersion = 11;   // what Write writes; Read takes 1 .. 11

    // 0x2b5e40 (ret 4, the most-derived flag): everything zero, but the tag "???", +0x54 1, +0x64 true, the two
    // times -1, +0x74 and +0x75 true, +0x78 0x7fffff00, the rotation's w 1, +0x9c -1 and +0xa0 true.
    cAnimRequest();
    // 0x2b6050: the choreography request, the animation and the callback dropped (in that order), then the members.
    virtual ~cAnimRequest(); // primary slot 0: the deleting destructor 0x2b6260 (sized delete 0x100)
    cAnimRequest(const cAnimRequest &) = delete;
    cAnimRequest &operator=(const cAnimRequest &) = delete;

    // 0x2b6380 (__cdecl): a new request (counted 0); its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x2b6400 (__cdecl): the class id.
    static uint32_t __cdecl ClassId();

    // ---- cIGZUnknown (this = object + 0xf0) ----
    // 0x2b680f: false with no out or an unknown iid (out untouched); 1 the cIGZUnknown, kIid the face; AddRef'd; true.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (folded 0x2b62a0): the count, incremented
    uint32_t Release() override; // 2 (folded 0x2b68a0): decremented; at 0 the object deleted, 0 returned

    // ---- cIAnimRequest (this = object + 0xf8; RVAs are the thunks) ----
    bool Read(ifaces::cIGZIStream *stream) override;                      // 0, 0x2b64c7 (see the .cpp)
    bool Write(ifaces::cIGZOStream *stream) override;                     // 1, 0x2b68c2 (body 0x2b68d0)
    void SetFlags(uint32_t flags) override;                               // 2, 0x2b6c31
    void SetAnimName(const char *name) override;                          // 3, 0x2b6c8a
    void SetTag(const char *tag) override;                                // 4, 0x2b6d31
    void SetRequestKind(int32_t requestKind) override;                    // 5, 0x2b6e7d
    void SetAnimType(int32_t animType) override;                          // 6 (shared)
    void SetChoreoRequest(nGZSceneDBAnim::cIChoreoRequest *request) override; // 7, 0x2b6ab1
    void SetStackObjectId(int16_t stackObjectId) override;                // 8, 0x2b6daa
    void SetBehaviorGuid(int32_t behaviorGuid) override;                  // 9 (shared)
    void SetEventTree(int16_t eventTree) override;                        // 10, 0x2b6bef
    void SetEventCallback(cIAnimEventCB *callback) override;              // 11, 0x2b6bb1 (body 0x2b6bc0)
    void SetInterruptible(bool value) override;                                  // 12, 0x2b6c4d
    void SetSpeedFactor(float speedFactor) override;                      // 13 (shared)
    void SetUnidentified6C(float value) override;                                // 14 (shared)
    void SetSyncTime(float syncTime) override;                            // 15 (shared)
    void SetBlendIn(bool value) override;                                  // 16, 0x2b6e3e
    void SetBlendOut(bool value) override;                                  // 17, 0x2b6e5d
    void SetSyncTick(int32_t syncTick) override;                          // 18, 0x2b6a6d
    void SetTargetId(int32_t targetId) override;                          // 19 (shared)
    void SetTransform(const AnimRequestTransform *transform) override;    // 20, 0x2b6e0a
    void SetTargetSlot(int32_t targetSlot) override;                      // 21 (shared)
    void SetSameFamilyOnly(bool sameFamilyOnly) override;                 // 22, 0x2b6d78
    void SetStatus(int32_t status) override;                              // 23 (shared)
    void SetObjectId(int32_t objectId) override;                          // 24, 0x2b6c6d
    void SetAnimSpec(const char *spec) override;                          // 25, 0x2b6ccd
    void SetAnchor(int32_t objectId, uint32_t tagCrc) override;           // 26, 0x2b6d0a
    void SetContainerId(int32_t containerId) override;                    // 27 (shared)
    uint32_t GetFlags() override;                                         // 28, 0x2b6447
    const char *GetAnimName() override;                                   // 29, 0x2b6784
    const char *GetTag() override;                                        // 30, 0x2b67ef
    int32_t GetRequestKind() override;                                    // 31, 0x2b6ed4
    int32_t GetAnimType() override;                                       // 32 (shared)
    nGZSceneDBAnim::cIChoreoRequest *GetChoreoRequest() override;         // 33 (shared)
    nGZSceneDBAnim::cIAnimResource *GetAnimation() override;              // 34 (shared)
    uint32_t *GetAnimationKey(uint32_t *out) override;                    // 35, 0x2b62ae
    int16_t GetStackObjectId() override;                                  // 36, 0x2b6e9d
    int32_t GetBehaviorGuid() override;                                   // 37 (shared)
    int16_t GetEventTree() override;                                      // 38, 0x2b6364
    cIAnimEventCB *GetEventCallback() override;                           // 39 (shared)
    bool IsFlagKind() override;                                           // 40, 0x2b6457
    bool GetInterruptible() override;                                            // 41, 0x2b647f
    float GetSpeedFactor() override;                                      // 42 (shared)
    float GetUnidentified6C() override;                                          // 43 (shared)
    float GetSyncTime() override;                                         // 44 (shared)
    bool GetBlendIn() override;                                            // 45, 0x2b64a4
    bool GetBlendOut() override;                                            // 46, 0x2b64b7
    int32_t GetSyncTick() override;                                       // 47, 0x2b6283
    int32_t GetTargetId() override;                                       // 48 (shared)
    const AnimRequestTransform *GetTransform() override;                  // 49, 0x2b6ec4
    int32_t GetTargetSlot() override;                                     // 50 (shared)
    bool GetSameFamilyOnly() override;                                    // 51, 0x2b6497
    int32_t GetStatus() override;                                         // 52 (shared)
    int32_t GetObjectId() override;                                       // 53, 0x2b6769
    const char *GetAnimSpec() override;                                   // 54, 0x2b67b7
    int32_t GetAnchor(uint32_t *tagCrc) override;                         // 55, 0x2b67c9
    int32_t GetContainerId() override;                                    // 56 (shared)
    void SetTreeFrame(int32_t nodeIndex, int32_t treeId, int32_t onObjectId) override; // 57, 0x2b6d4f
    void GetTreeFrame(int32_t *nodeIndex, int32_t *treeId, int32_t *onObjectId) override; // 58, 0x2b6406

    static_assert(sizeof(cRZString) == 0x20, "the three strings are 0x20 bytes each");

    // The choreography request (+0x58): a face whose cIGZUnknown is a virtual base (its vbptr at +4, vbtable word 1),
    // counted there (sg/cIChoreoRequest.h).
    class ChoreoRef {
    public:
        ChoreoRef() = default;
        ~ChoreoRef() { Reset(); }
        ChoreoRef(const ChoreoRef &) = delete;
        ChoreoRef &operator=(const ChoreoRef &) = delete;
        void Assign(nGZSceneDBAnim::cIChoreoRequest *request); // counted, stored, the old released; nothing for the same
        void Reset();                                  // cleared, then released
        nGZSceneDBAnim::cIChoreoRequest *Get() const { return mRequest; }

    private:
        nGZSceneDBAnim::cIChoreoRequest *mRequest = nullptr;
    };

    uint32_t mRefCount = 0;                                       // +0x08
    uint32_t mFlags = 0;                                          // +0x0c
    cRZString mAnimName;                                          // +0x10
    cRZString mTag;                                               // +0x30
    int32_t mRequestKind = 0;                                     // +0x50
    int32_t mAnimType = 1;                                        // +0x54
    ChoreoRef mChoreoRequest;                                     // +0x58
    fx::CountedRef<nGZSceneDBAnim::cIAnimResource> mAnimation;    // +0x5c the choreography request's animation
    int16_t mStackObjectId = 0;                                   // +0x60
    int16_t mEventTree = 0;                                       // +0x62
    // The three bools (streamed) go into the queued event: mInterruptible lets AnimatablePlay stop the track when the sim
    // object asks (cTSPerson +0x2ec), mBlendIn / mBlendOut say whether the animation is blended into and out of.
    bool mInterruptible = true;                                          // +0x64
    float mSpeedFactor = 0.0f;                                    // +0x68
    // UNKNOWN: only streamed (Read 0x2b64c7, Write 0x2b68c2), -1 at first; no caller of its slots 14 / 43 is known.
    float mUnidentified6C = -1.0f;                                       // +0x6c
    float mSyncTime = -1.0f;                                      // +0x70
    bool mBlendIn = true;                                          // +0x74
    bool mBlendOut = true;                                          // +0x75
    int32_t mSyncTick = 0x7fffff00;                               // +0x78
    int32_t mTargetId = 0;                                        // +0x7c
    AnimRequestTransform mTransform = {{0, 0, 0}, {0, 0, 0, 1}};  // +0x80 (the identity rotation)
    int32_t mTargetSlot = -1;                                     // +0x9c
    bool mSameFamilyOnly = true;                                  // +0xa0
    int32_t mBehaviorGuid = 0;                                    // +0xa4
    int32_t mStatus = 0;                                          // +0xa8
    int32_t mObjectId = 0;                                        // +0xac
    cRZString mAnimSpec;                                          // +0xb0
    fx::CountedRef<cIAnimEventCB> mEventCallback;                 // +0xd0
    int32_t mAnchorId = 0;                                        // +0xd4
    uint32_t mAnchorTag = 0;                                      // +0xd8
    int32_t mContainerId = 0;                                     // +0xdc
    int32_t mTreeFrame[3] = {0, 0, 0};                            // +0xe0
};

} // namespace nTSSG
