#pragma once
#include "sg/AnimKeyImage.h"
#include "sg/cSGResource.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
struct cPersistTypeInfo;
namespace ifaces {
class cIAnimTarget;
class cIGZPersistReader;
class cIGZPersistWriter;
class cISharedChannel;
} // namespace ifaces

// nGZSceneDBAnim::cAnimResourceConst (lanes 261120a/b/e, rows AN-5a/b/e/f; real C++ inheritance since lane 261122m): a
// loaded animation (the ANIM resource, type id 0xfb00791e), a cSGResource whose image is one block used in place. The
// RTTI's bases: cSGResource, then the non-virtual cIAnimResourceConst (on cIAnimResource, itself on virtual
// cISGResource). RVAs are 1.18.0.187.
//
// Layout (0x5c bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe66434, 14 slots: cGZPersistResource's 13, slot 0 QueryInterface 0xa165b0, slot
//         12 the deleting destructor 0xa10d30; then 13 IsDetailChannel 0xa15ec0); +0x04..+0x1b cGZPersistResource's
//         fields; +0x1c vbptr (the image's vbtable 0xe665e0: {-0x1c, 0x3c}); +0x20..+0x2b cSGResource's fields
//   +0x2c the cIAnimResourceConst face (the image's vtable 0xe66470, 66 slots, its bodies take `this` = the face: no
//         thunks); +0x30 the face's vbptr (the image's vbtable 0xe665e8)
//   +0x34..+0x53 the class's fields
//   +0x54 vtordisp of the virtual base; +0x58 the virtual base cISGResource (the image's vtable 0xe6657c, 25 slots: 3
//         Read, 4 GetTypeInfo, 5 Write, 18 / 19 the records; the rest cSGResource's behind `sub ecx,[ecx-4]; sub
//         ecx,0x28` thunks)
//
// The loaded image is one block (mBlock, operator new[]) that the object uses in place: mHeader is its start, mRecords
// the target records (image::ChannelRecord, cAnimTargetConstProxy), mEventKeys the event keys (0xe bytes each). Each
// target record's IK chains (0x46 bytes) hold a counted object at +0x16 (the director's answer for the id the image
// stored there), released by the destructor and Unload through its virtual base.
namespace nGZSceneDBAnim {

class cISharedChannel;

// cIAnimResource (iid 0x7b007917): the animation's face, 62 slots. Every setter (slots 0-15, 18-19, 26-29) is a no-op
// in the const class; cAnimResource (src/sg/cAnimResource.h) implements them. The header's fields the getters read are
// image::Header's (the record R): R+2 the target count, R+8 a bit field, R+0x14 / +0x18 the two names, R+0x1c..+0x3c
// floats.
class cIAnimResource : public virtual nGZSceneGraph::cISGResource {
public:
    virtual void SetResourceName(const char *name) = 0;                          // 0
    virtual void *SetEventText(const char *text) = 0;                            // 1
    virtual void SetEventProperty(const char *key, const char *value) = 0;       // 2
    virtual void SetWord0AsFloat(float value) = 0;                               // 3
    virtual void SetRecordFloat1C(float value) = 0;                              // 4
    virtual void SetKind(uint32_t kind) = 0;                                     // 5
    virtual void SetRate(float value) = 0;                                       // 6
    virtual void SetPhaseFraction(float value) = 0;                              // 7
    virtual void SetLength(float value) = 0;                                     // 8
    virtual void SetRecordFloat2C(float value) = 0;                              // 9
    virtual void SetTime(float value) = 0;                                       // 10
    virtual void SetTurnAngle(float value) = 0;                              // 11
    virtual void SetRecordFloat38(float value) = 0;                              // 12
    virtual void SetRecordFloat3C(float value) = 0;                              // 13
    virtual void SetRecordField8Bits8To11(uint32_t value) = 0;                   // 14
    virtual void SetEventObject(void *object) = 0;                               // 15
    virtual void *EventChannel() = 0;                                            // 16: the header's embedded channel
    virtual void *EventChannelConst() = 0;                                       // 17
    virtual void AddTarget(void *target) = 0;                                    // 18
    virtual void RemoveTarget(uint32_t index) = 0;                               // 19
    virtual ifaces::cIAnimTarget *GetTarget(uint32_t index) = 0;                 // 20
    virtual ifaces::cIAnimTarget *GetTargetConst(uint32_t index) = 0;            // 21
    virtual ifaces::cIAnimTarget *FindTargetByKind(uint32_t kind, int32_t start) = 0;      // 22
    virtual ifaces::cIAnimTarget *FindTargetByKindConst(uint32_t kind, int32_t start) = 0; // 23
    virtual ifaces::cIAnimTarget *FindValidTarget(int32_t start) = 0;            // 24
    virtual ifaces::cIAnimTarget *FindValidTargetConst(int32_t start) = 0;       // 25
    virtual void SetHeaderFlagBit0(uint8_t value) = 0;                           // 26
    virtual void SetHeaderFlagBit1(uint8_t value) = 0;                           // 27
    virtual void PruneChannels() = 0;                                            // 28: `ret 0` in the const class
    virtual void SetHeld(void *object) = 0;                                      // 29: counted
    virtual void SetPreviousLink(cIAnimResource *value) = 0;                                  // 30
    virtual void SetFlagBits(uint8_t on, uint8_t second) = 0;                    // 31
    virtual uint32_t *InstanceAndResource(uint32_t *out) = 0;                    // 32
    virtual const char *NameText() = 0;                                          // 33: R+0x14
    virtual const char *PropertyText() = 0;                                      // 34: R+0x18
    virtual void GetProperty(const char *key, cIGZString *out) = 0;              // 35
    virtual float Word0AsFloat() = 0;                                            // 36
    virtual float RecordFloat1C() = 0;                                           // 37
    virtual uint32_t Kind() = 0;                                                 // 38: R+8 bits 12-23
    virtual float Rate() = 0;                                                    // 39: R+0x20
    virtual float PhaseFraction() = 0;                                           // 40: R+0x24
    virtual float Length() = 0;                                                  // 41: R+0x28
    virtual float RecordFloat2C() = 0;                                           // 42
    virtual float Phase(uint8_t flag) = 0;                                       // 43
    virtual float Time() = 0;                                                    // 44: R+0x30
    virtual float TurnAngle() = 0;                                           // 45
    virtual float RecordFloat38() = 0;                                           // 46
    virtual float RecordFloat3C() = 0;                                           // 47
    virtual uint32_t RecordField8Bits8To11() = 0;                                // 48
    virtual int32_t TargetIndex(const void *target) = 0;                         // 49
    virtual int32_t CountTargetsOfKind(uint32_t kind) = 0;                       // 50
    virtual uint32_t TargetCount() = 0;                                          // 51: R+2
    virtual int32_t CountValidTargets() = 0;                                     // 52
    virtual uint8_t HeaderFlagBit0() = 0;                                        // 53: R+8 bit 0
    virtual uint8_t HeaderFlagBit1() = 0;                                        // 54: R+8 bit 1
    virtual bool AnyTargetChainMatches(uint32_t value) = 0;                      // 55
    virtual uint32_t SizeKB() = 0;                                               // 56
    virtual bool HasFlagBits0To1() = 0;                                          // 57
    virtual uint8_t FlagBit0() = 0;                                              // 58
    virtual uint8_t FlagBit1() = 0;                                              // 59
    virtual void *Held() = 0;                                                    // 60
    virtual cIAnimResource *PreviousLink() = 0;                                               // 61
};

// cIAnimResourceConst (iid 0x7b007916): cIAnimResource's slots, then the image's own four.
class cIAnimResourceConst : public cIAnimResource {
public:
    static constexpr uint32_t kIid = 0x7b007916;

    virtual bool BuildFromSource(cIAnimResource *source, uint8_t flag, cIGZString *sink) = 0;    // 62
    virtual void Unload() = 0;                                                   // 63
    virtual uint32_t ImageSize() = 0;                                            // 64
    // Two sizes in each half (reserved8/9, reserved18/19) are always written 0 (0xa11240); no caller in the image is
    // known (standalone/anim_eval_summary.h calls it).
    virtual void SectionSizes(uint32_t *header, uint32_t *records, uint32_t *recordNames, uint32_t *elements,
                              uint32_t *elementNames, uint32_t *components, uint32_t *keys, uint32_t *reserved8,
                              uint32_t *reserved9, uint32_t *chains, uint32_t *chainLinks, uint32_t *eventKeys,
                              uint32_t *eventTexts, uint32_t *detailElements, uint32_t *detailNames,
                              uint32_t *detailComponents, uint32_t *detailKeys, uint32_t *reserved18,
                              uint32_t *reserved19) = 0;                           // 65
};

// C4250: cSGResource's overrides of the virtual base's slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cAnimResourceConst : public nGZSceneGraph::cSGResource, public cIAnimResourceConst {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kTypeId = 0xfb00791e;           // the ANIM resource type
    static constexpr uint32_t kIid = 0x7b007916;              // cIAnimResourceConst: the face
    static constexpr uint32_t kResourceIid = 0x7b007917;      // cIAnimResource: the same face
    static constexpr uint32_t kSerializableIid = 0x5b0aaa74;  // cIGZPersistSerializable2: the virtual base
    // The face's and the virtual base's static places (the adapters' distances).
    static constexpr int32_t kFaceOffset = 0x2c, kSecondaryOffset = 0x58;
    static constexpr const char *kRecord18 = "_anim"; // 0xa164d0's text (the game's at 0xe662b0)
    static constexpr const char *kRecord19 = "6an";   // 0xa164c0's text (the game's at 0xe662b8)

    // 0xa111c0 (cdecl): a new object (its block freed if the constructor throws), handed out as the virtual base.
    static void *__cdecl Create();

    // 0xa10b10 (ret 4: the most-derived flag): cSGResource's part, the compiler's vtables, vbptrs and vtordisp, then
    // every field cleared.
    cAnimResourceConst();
    // 0xa10bf0: the held object released (cleared first); the chain objects released; the image freed; the held object
    // released again if its release put one back; then cSGResource's destructor. Primary slot 12 is the deleting
    // destructor 0xa10d30.
    ~cAnimResourceConst() override;
    cAnimResourceConst(const cAnimResourceConst &) = delete;
    cAnimResourceConst &operator=(const cAnimResourceConst &) = delete;

    // ---- the primary vtable (and the virtual base's slot 0) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa165b0 (ret 8, al only)
    // 0xa15ec0 (primary slot 13, ret 4, al): whether a channel's name is one of the detail (body / face) channels.
    virtual bool IsDetailChannel(ifaces::cISharedChannel *channel);

    // ---- the virtual base cISGResource (this = object + 0x58) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // slot 3, 0xa16630 (ret 4, EH): the image read in place
    cPersistTypeInfo GetTypeInfo() override;                 // slot 4, 0xa177a0 (ret 4, EH)
    void Write(ifaces::cIGZPersistWriter *writer) override; // slot 5, 0xa178a0 (ret 4, EH): WriteImage's work
    const void *GetRecord18() override;                      // slot 18, 0xa164d0: "_anim"
    const void *GetRecord19() override;                      // slot 19, 0xa164c0: "6an"
    // Write's body; returns the last write's answer (the image's eax, which the hook's adapter passes on).
    uint32_t WriteImage(ifaces::cIGZPersistWriter *writer);
    // 0xa17880 (thiscall on the writer, ret 0xc): the bytes through the writer's slot 22, the name unused. Write's
    // helper, not hooked.
    static uint32_t WriteNamedBytes(ifaces::cIGZPersistWriter *writer, const char *name, const void *data,
                                    uint32_t size);

    // ---- the cIAnimResourceConst face (this = object + 0x2c) ----
    // The setters: the image's shared no-ops (0x300a0 `ret 4`, 0x1b9a50 `ret 8`, 0x140fe0 `ret`), not hooked.
    void SetResourceName(const char *) override {}
    void *SetEventText(const char *) override { return nullptr; }
    void SetEventProperty(const char *, const char *) override {}
    void SetWord0AsFloat(float) override {}
    void SetRecordFloat1C(float) override {}
    void SetKind(uint32_t) override {}
    void SetRate(float) override {}
    void SetPhaseFraction(float) override {}
    void SetLength(float) override {}
    void SetRecordFloat2C(float) override {}
    void SetTime(float) override {}
    void SetTurnAngle(float) override {}
    void SetRecordFloat38(float) override {}
    void SetRecordFloat3C(float) override {}
    void SetRecordField8Bits8To11(uint32_t) override {}
    void SetEventObject(void *) override {}
    void AddTarget(void *) override {}
    void RemoveTarget(uint32_t) override {}
    void SetHeaderFlagBit0(uint8_t) override {}
    void SetHeaderFlagBit1(uint8_t) override {}
    void PruneChannels() override {}

    void *EventChannel() override;                                    // 16, 0xa111b0: R + 0xc
    void *EventChannelConst() override;                               // 17, 0xa111b0
    ifaces::cIAnimTarget *GetTarget(uint32_t index) override;         // 20, 0xa10da0 (ret 4): records + 0x1c * index
    ifaces::cIAnimTarget *GetTargetConst(uint32_t index) override;    // 21, 0xa10da0
    ifaces::cIAnimTarget *FindTargetByKind(uint32_t kind, int32_t start) override;      // 22, 0xa10e10 (ret 8)
    ifaces::cIAnimTarget *FindTargetByKindConst(uint32_t kind, int32_t start) override; // 23, 0xa10dc0 (ret 8)
    ifaces::cIAnimTarget *FindValidTarget(int32_t start) override;      // 24, 0xa17720 (ret 4)
    ifaces::cIAnimTarget *FindValidTargetConst(int32_t start) override; // 25, 0xa176d0 (ret 4)
    void SetHeld(void *object) override;                              // 29: 0x9dc390 (folded with SetStrategy)
    void SetPreviousLink(cIAnimResource *value) override;                          // 30, 0x1eeb80 (folded)
    void SetFlagBits(uint8_t on, uint8_t second) override;            // 31, 0xa175c0 (ret 8)
    uint32_t *InstanceAndResource(uint32_t *out) override;            // 32, 0xa10d70 (ret 4): the key's words 2, 3
    const char *NameText() override;                                  // 33, 0xa17770
    const char *PropertyText() override;                              // 34, 0xa17780
    void GetProperty(const char *key, cIGZString *out) override;      // 35, 0xa115e0 (ret 8)
    float Word0AsFloat() override;                                    // 36, 0xa11190 (x87 st0)
    float RecordFloat1C() override;                                   // 37, 0xa125f0
    uint32_t Kind() override;                                         // 38, 0xa16490
    float Rate() override;                                            // 39, 0xa163a0
    float PhaseFraction() override;                                   // 40, 0xa16390
    float Length() override;                                          // 41, 0xa16470
    float RecordFloat2C() override;                                   // 42, 0xa16480
    float Phase(uint8_t flag) override;                               // 43, 0xa163b0 (ret 4)
    float Time() override;                                            // 44, 0xa17870
    float TurnAngle() override;                                   // 45, 0xa17790
    float RecordFloat38() override;                                   // 46, 0xa16580
    float RecordFloat3C() override;                                   // 47, 0xa17100
    uint32_t RecordField8Bits8To11() override;                        // 48, 0xa16590
    int32_t TargetIndex(const void *target) override;                 // 49, 0xa12600 (ret 4): -1 if not a record
    int32_t CountTargetsOfKind(uint32_t kind) override;               // 50, 0xa164e0 (ret 4)
    uint32_t TargetCount() override;                                  // 51, 0xa16530: zero-extended
    int32_t CountValidTargets() override;                             // 52, 0xa16540
    uint8_t HeaderFlagBit0() override;                                // 53, 0xa15eb0 (al only)
    uint8_t HeaderFlagBit1() override;                                // 54, 0xa16380 (al only)
    bool AnyTargetChainMatches(uint32_t value) override;              // 55, 0xa11140 (ret 4, al only)
    uint32_t SizeKB() override;                                       // 56, 0x149d00 (folded)
    bool HasFlagBits0To1() override;                                  // 57, 0xa15e90 (al only)
    uint8_t FlagBit0() override;                                      // 58, 0x57e910 (al only)
    uint8_t FlagBit1() override;                                      // 59, 0xa16370 (al only)
    void *Held() override;                                            // 60, 0x145770 (folded)
    cIAnimResource *PreviousLink() override;                                       // 61, 0x149cf0 (folded)
    // 62, 0xa12640 (ret 0xc, EH): the image built from a cIAnimResource; src/sg/cAnimResourceConstBuild*.cpp.
    bool BuildFromSource(cIAnimResource *source, uint8_t flag, cIGZString *sink) override;
    void Unload() override;                                           // 63, 0xa17610: frees the image
    uint32_t ImageSize() override;                                    // 64, 0xa10e70: the bytes, 0 before version 7
    void SectionSizes(uint32_t *header, uint32_t *records, uint32_t *recordNames, uint32_t *elements,
                      uint32_t *elementNames, uint32_t *components, uint32_t *keys, uint32_t *reserved8,
                      uint32_t *reserved9, uint32_t *chains, uint32_t *chainLinks, uint32_t *eventKeys,
                      uint32_t *eventTexts, uint32_t *detailElements, uint32_t *detailNames,
                      uint32_t *detailComponents, uint32_t *detailKeys, uint32_t *reserved18,
                      uint32_t *reserved19) override;                   // 65, 0xa11240 (ret 0x4c)

    uint32_t mFlags = 0;                      // +0x34: bits 0-1 (face slots 31, 57-59)
    void *mHeld = nullptr;                    // +0x38: a counted object, released through its virtual base
    cIAnimResource *mPreviousLink = nullptr;                     // +0x3c: cleared by the destructor
    uint32_t mSizeKB = 0;                     // +0x40: the image size in KB, rounded, at least 1
    image::Header *mHeader = nullptr;         // +0x44: the image (= mBlock once loaded)
    image::ChannelRecord *mRecords = nullptr; // +0x48: the target records
    uint8_t *mEventKeys = nullptr;            // +0x4c: the event keys (cEventKeyConst, 0xe bytes each)
    uint8_t *mBlock = nullptr;                // +0x50: the operator new[] block

private:
    // BuildFromSource's phases (src/sg/cAnimResourceConstBuild*.cpp; docs/subsystems/animation.md).
    void BuildHeaderNames(cIAnimResource *source);                 // P1: 0xa12640-0xa127a0
    void BuildEvents(cIAnimResource *source);                      // P2: 0xa127a2-0xa1291f
    float BuildHeaderFields(cIAnimResource *source, uint8_t flag); // P3: 0xa1291f-0xa12ab9 (returns slot 36, the length)
    // P4 (0xa12c20-0xa1311b, cAnimResourceConstBuildTargets.cpp): target `index`'s record, its kept channels and each
    // channel's head; the channel's keys are P5-P8 (BuildChannelKeys), the IK chains P9 (BuildChains).
    void BuildTarget(cIAnimResource *source, uint8_t flag, cIGZString *sink, float length, int32_t index, bool &result);
    // returns the channel's slot 16 word (its type, the keys' range classes depend on)
    uint32_t BuildChannelHead(cIAnimResource *source, cIGZString *sink, cISharedChannel *channel, uint8_t *out, bool &result);
    // P5-P8 (0xa1311e-0xa158f2, cAnimResourceConstBuildChannelKeys.cpp): the channel's key arrays. `channel` the step's
    // held channel: P5 may replace it by the cubic keys made from its frames. `length` the source's slot 36 (ms),
    // `type` the head's slot 16 word.
    void BuildChannelKeys(void *&channel, uint8_t *out, float length, uint32_t type);
    // P9 (0xa158f8-0xa15bd9, cAnimResourceConstBuildIK.cpp): the target's IK chains and their IK targets.
    void BuildChains(void *target, int32_t index, int32_t chains, uint8_t *record);

    // WriteImage's reads of the loaded image and its passes (cAnimResourceConstWrite.cpp).
    const uint8_t *ImageHeaderBytes() const;
    int32_t ImageChannelCount() const;
    int32_t ImageEventKeyCount() const;
    const uint8_t *ImageChannelBytes(int32_t r) const;
    const image::ChannelRecord *ImageChannel(int32_t r) const;
    image::ElementV6 *ImageElement(int32_t r, int32_t e) const;
    void LabelRecord(ifaces::cIGZPersistWriter *writer, int32_t r) const;
    void LabelElement(ifaces::cIGZPersistWriter *writer, int32_t r, int32_t e) const;
    void WriteHeader(ifaces::cIGZPersistWriter *writer) const;
    void WriteRecords(ifaces::cIGZPersistWriter *writer, bool labelled) const;
    void WriteElements(ifaces::cIGZPersistWriter *writer, bool labelled) const;
    void WriteComponents(ifaces::cIGZPersistWriter *writer, bool labelled) const;
    void WriteKeys(ifaces::cIGZPersistWriter *writer, bool labelled) const;
    void WriteChains(ifaces::cIGZPersistWriter *writer, bool labelled) const;
    int32_t WriteEvents(ifaces::cIGZPersistWriter *writer) const;
    uint32_t TypeVersion();
};
#pragma warning(pop)
static_assert(offsetof(cAnimResourceConst, mFlags) == 0x34 && offsetof(cAnimResourceConst, mHeld) == 0x38 &&
                  offsetof(cAnimResourceConst, mHeader) == 0x44 && offsetof(cAnimResourceConst, mBlock) == 0x50 &&
                  sizeof(cAnimResourceConst) == cAnimResourceConst::kSize,
              "cAnimResourceConst layout");

// The RVA hooks' entry points (src/hook/tables/cAnimResourceConst.cpp): each the class's member, called qualified, `this`
// from the static distance of the face the image's body takes (the face at +0x2c, the virtual base at +0x58).
struct cAnimResourceConstAdapters {
    static void __fastcall Destruct(cAnimResourceConst *self, void *);                                  // 0xa10bf0
    static cAnimResourceConst *__fastcall DeletingDestructor(cAnimResourceConst *self, void *, uint32_t flags); // 0xa10d30
    static bool __fastcall QueryInterface(cAnimResourceConst *self, void *, uint32_t iid, void **out);  // 0xa165b0
    static bool __fastcall IsDetailChannel(cAnimResourceConst *self, void *, void *channel);            // 0xa15ec0

    // The virtual base's bodies (this = object + 0x58) and the image's thunks into them.
    static void __fastcall Read(void *secondary, void *, ifaces::cIGZPersistReader *reader);            // 0xa16630
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out);    // 0xa177a0
    static uint32_t __fastcall Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer);       // 0xa178a0
    // Thunks with `this - vtordisp - 0x58` (the whole object): 0xa1659d, 0xa10d50, 0xa170ba; 0xa164c6 and 0xa164aa
    // answer the records.
    static bool __fastcall QueryInterfaceThunk(void *secondary, void *, uint32_t iid, void **out);
    static uint32_t __fastcall AddRefThunk(void *secondary, void *);
    static uint32_t __fastcall ReleaseThunk(void *secondary, void *);
    static const void *__fastcall Record18(void *secondary, void *);
    static const void *__fastcall Record19(void *secondary, void *);
    // `sub ecx,[ecx-4]; sub ecx,0x28; jmp body` thunks into cSGResource's virtual-base bodies (this = its part + 0x30).
    static void *__fastcall VirtualBaseIfObject(void *secondary, void *);              // 0xa170e0 -> 0xa3c750
    static void *__fastcall GetOwner(void *secondary, void *);                         // 0xa10e60 -> 0xa3c3c0
    static void *__fastcall GetVirtualBase(void *secondary, void *, void *arg);        // 0xa170d5 -> 0xa3c720
    static int32_t __fastcall CompareIdentity(void *secondary, void *, void *other);   // 0xa15e76 -> 0xa3c3d0
    static bool __fastcall SetResource(void *secondary, void *, void *resource);       // 0xa175ff -> 0xa3cdd0
    static void __fastcall SetFlag(void *secondary, void *, uint32_t value);           // 0xa1759c -> 0xa3c870
    static void *__fastcall CopyKeyTo(void *secondary, void *, void *out);             // 0xa170eb -> 0xa3c770
    static uint8_t __fastcall GetFlag(void *secondary, void *);                        // 0xa15e98 -> 0xa3c4a0
    static uint32_t __fastcall ForwardKey(void *secondary, void *);                    // 0xa170af -> 0xa3c6d0

    // The face's bodies (this = object + 0x2c).
    static void *__fastcall EventChannel(void *face, void *);
    static ifaces::cIAnimTarget *__fastcall GetTarget(void *face, void *, uint32_t index);
    static ifaces::cIAnimTarget *__fastcall FindTargetByKind(void *face, void *, uint32_t kind, int32_t start);
    static ifaces::cIAnimTarget *__fastcall FindTargetByKindConst(void *face, void *, uint32_t kind, int32_t start);
    static ifaces::cIAnimTarget *__fastcall FindValidTarget(void *face, void *, int32_t start);
    static ifaces::cIAnimTarget *__fastcall FindValidTargetConst(void *face, void *, int32_t start);
    static void __fastcall SetFlagBits(void *face, void *, uint8_t on, uint8_t second);
    static uint32_t *__fastcall InstanceAndResource(void *face, void *, uint32_t *out);
    static const char *__fastcall NameText(void *face, void *);
    static const char *__fastcall PropertyText(void *face, void *);
    static void __fastcall GetProperty(void *face, void *, const char *key, cIGZString *out);
    static float __fastcall Word0AsFloat(void *face, void *);
    static float __fastcall RecordFloat1C(void *face, void *);
    static uint32_t __fastcall Kind(void *face, void *);
    static float __fastcall Rate(void *face, void *);
    static float __fastcall PhaseFraction(void *face, void *);
    static float __fastcall Length(void *face, void *);
    static float __fastcall RecordFloat2C(void *face, void *);
    static float __fastcall Phase(void *face, void *, uint8_t flag);
    static float __fastcall Time(void *face, void *);
    static float __fastcall TurnAngle(void *face, void *);
    static float __fastcall RecordFloat38(void *face, void *);
    static float __fastcall RecordFloat3C(void *face, void *);
    static uint32_t __fastcall RecordField8Bits8To11(void *face, void *);
    static int32_t __fastcall TargetIndex(void *face, void *, const void *target);
    static int32_t __fastcall CountTargetsOfKind(void *face, void *, uint32_t kind);
    static uint32_t __fastcall TargetCount(void *face, void *);
    static int32_t __fastcall CountValidTargets(void *face, void *);
    static uint8_t __fastcall HeaderFlagBit0(void *face, void *);
    static uint8_t __fastcall HeaderFlagBit1(void *face, void *);
    static bool __fastcall AnyTargetChainMatches(void *face, void *, uint32_t value);
    static bool __fastcall HasFlagBits0To1(void *face, void *);
    static uint8_t __fastcall FlagBit0(void *face, void *);
    static uint8_t __fastcall FlagBit1(void *face, void *);
    static bool __fastcall BuildFromSource(void *face, void *, cIAnimResource *source, uint8_t flag, cIGZString *sink);
    static void __fastcall Unload(void *face, void *);
    static uint32_t __fastcall ImageSize(void *face, void *);
    static void __fastcall SectionSizes(void *face, void *, uint32_t *header, uint32_t *records, uint32_t *recordNames,
                                        uint32_t *elements, uint32_t *elementNames, uint32_t *components,
                                        uint32_t *keys, uint32_t *reserved8, uint32_t *reserved9, uint32_t *chains,
                                        uint32_t *chainLinks, uint32_t *eventKeys, uint32_t *eventTexts,
                                        uint32_t *detailElements, uint32_t *detailNames, uint32_t *detailComponents,
                                        uint32_t *detailKeys, uint32_t *reserved18, uint32_t *reserved19);
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cAnimResourceConstLife.cpp).
extern "C" const uint8_t AN_cAnimResourceConst_Constructor;

} // namespace nGZSceneDBAnim
