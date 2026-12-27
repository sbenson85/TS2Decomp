#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cIHit.h"
#include "rz/cRZString.h"
#include "simantics/cTSTreeTableEntry.h"
#include "sg/cDisplayListDynamicRenderStrategy.h"
#include "ts/cTSPersonObjectRecord.h"

// Lane IC: the last virtual slots of nearly complete classes, round 3 (RVAs 1.18.0.187). The game builds these objects:
// they are real classes whose members are hooked at their RVAs (virtual ones through qualified adapters,
// src/hook/tables/ClassesRound3.cpp), and only the fields the members touch are named.

// --- speed-built (src/misc/ClassesRound3.cpp) ---

// cTSTriple<short>'s deleting destructor 0x4311c0 (slot 0 of the base and of both advertisement vtables): the class's
// destructor (our vtable store) and the sized delete of its 12 bytes. Objects the game built still carry its vtables.
struct cTSTripleAdapters {
    using Self = cTSTriple<int16_t>;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};

namespace nTSWorld {
// A roof corner as the roof types' constructors and slot 22 take it: x, y and the integer level.
struct tRoofCorner {
    float x;
    float y;
    uint32_t level;
};
static_assert(sizeof(tRoofCorner) == 12);

// A roof on a lot: its footprint is the rectangle between two corners (either order), widened by the eaves on the sides
// that have them. Which sides have eaves depends on the roof type (1 and 0x12 behave alike, 2 the other way round) and
// three flags: +0x25 (the orientation) and +0x26 / +0x27 (the end without eaves along x / along y: tentative).
// It is the second base of the roof type classes (src/world/cBaseRoofType.h).
class tRoofObject {
public:
    virtual int32_t XVertexCount() const; // slot 0, 0x3f3e00: Round(2 * (max x - min x)) + 1 (half-tile steps)
    virtual int32_t YVertexCount() const; // slot 1, 0x3f3e40: the same along y

    tRoofCorner Corner0() const { return {mX0, mY0, mLevel}; }
    tRoofCorner Corner1() const { return {mX1, mY1, mLevel1}; }

    __declspec(noinline) float GetMaxX() const; // 0x3efff0
    __declspec(noinline) float GetMaxY() const; // 0x3f0060
    __declspec(noinline) float GetMinX() const; // 0x3f00d0
    __declspec(noinline) float GetMinY() const; // 0x3f0140

    // +0 vtable
    uint32_t mRoofId;     // +4 the constructor's first argument (0x7f46a0); the roof coverage tests take it
    float mX0;            // +8
    float mY0;            // +0xc
    // Each corner is three words, x, y (floats) and an integer level (floor), as the world DB's tiles number it: 0x7fc760
    // moves this word into the tile as it is (x and y it converts), 0x7f78d0 hands both corners back to slot 22 whole.
    uint32_t mLevel;      // +0x10 the first corner's level
    float mX1;            // +0x14
    float mY1;            // +0x18
    uint32_t mLevel1;     // +0x1c the second corner's level (copied with it; only 0x7f78d0 reads it back)
    int32_t mType;        // +0x20
    uint8_t mHasEaves;    // +0x24 (bytes tested against 0)
    // Set: the ridge runs along axis 0 and the roof slopes along axis 1; clear: the other way round. The axes are x and y,
    // on diagonal roofs the diamond's U and V.
    uint8_t mRidgeAlongX; // +0x25
    uint8_t mNoEavesX;    // +0x26
    uint8_t mNoEavesY;    // +0x27
    float mPitch;           // +0x28
    // +0x2c: the roof's number in the catalogue (cITSProductRoof::GetRoofId): 0x17 to 0x19 are the glass roofs, by their
    // frames (cGlassGableRoof), and IsKindInSupportRange has the diagonal ones. cWorldRoof writes it when it makes the roof
    // and saves it with it; the constructor (0x7f46a0) does not.
    uint32_t mUnidentified2c;
    float mEavesX;        // +0x30
    float mEavesY;        // +0x34
};
static_assert(sizeof(tRoofObject) == 0x38);
static_assert(offsetof(tRoofObject, mLevel) == 0x10 && offsetof(tRoofObject, mType) == 0x20 &&
                  offsetof(tRoofObject, mPitch) == 0x28 && offsetof(tRoofObject, mEavesY) == 0x34,
              "layout");
} // namespace nTSWorld

namespace nTSSG {
// (cQueryStrategyManager and cImageReadback, once here, are real classes now: src/sg/cQueryStrategyManager.h,
// src/sg/cImageReadback.h.)
} // namespace nTSSG

// --- size-built (src/misc/ClassesRound3.size.cpp) ---

class cIGZUnknown;

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
class cTSImgFileFilterInner;
} // namespace ifaces

// The sound system's completion callback object: a vtable and a reference count (8 bytes).
class cCompletionObj {
public:
    static constexpr uint32_t kIid = 0x1b3637c6;
    virtual bool QueryInterface(uint32_t iid, void **out); // slot 0, 0xb2523a (ret 8): kIid, then 1
    virtual uint32_t AddRef() { return ++mRefCount; }      // slot 1 (shared 0x148fb0)
    virtual uint32_t Release();                            // slot 2, 0xb25272: delete at zero
    virtual void OnSoundComplete(cIGZUnknown *) {}         // slot 3 (shared 0x300a0, ret 4): nothing
    uint32_t mRefCount; // +4
};
static_assert(sizeof(cCompletionObj) == 8, "layout: the size 0xb25272 frees");

// (cRZNullIStream, once here, is declared with cRZNullOStream in src/rz/cRZNullStreams.h.)

// (nGZEvent::cConnectionChangedEvent, once here, is declared with its members by its owner, gz/cConnectionManager.h;
// its lane IC members stay in ClassesRound3.size.cpp.)

// (The food dialogs' token filters, once here, are declared in ui/FoodTokenFilters.h.)

// The base of the HIT sound environment models ("SEM"; 0x2c bytes): a count, a name and an id. Its two classes are cHitMan's
// own (audio/cHitSemDefaults.h). Release is speed-built (ClassesRound3.cpp).
class cHitSem : public cIHitSem {
public:
    bool QueryInterface(uint32_t iid, void **out) override;                   // slot 0, 0xb2e266 (ret 8): kIid, then 1
    uint32_t AddRef() override { return ++mRefCount; }                        // slot 1 (shared 0x148fb0)
    uint32_t Release() override;                                              // slot 2, 0xb2e3d0: delete at count 1
    uint32_t GetId() override { return mId; }                                 // slot 3 (shared 0x15f390)
    bool GetName(cIGZString &out) override;                                   // slot 4, 0xb2d992 (ret 4)
    virtual ~cHitSem() = default; // slot 7, 0xb2d2ba; the destructor itself 0xb2d191

    uint32_t mRefCount = 0; // +4
    cRZString mName;        // +8
    uint32_t mId = 0;       // +0x28: what cHitMan knows it by; each class sets its own (hittrack::kSem2dDefault)

protected:
    cHitSem() {} // 0xb2cf5c
};
static_assert(sizeof(cHitSem) == 0x2c, "layout: the size 0xb2d2ba frees");

// The FTP client's low-level connection (0xb1c bytes; destructor 0x994ad5 and shutdown 0x998514 are rz/cRZFTPClientLowLevel.h's).
class cRZFTPClientLowLevel {
public:
    virtual bool QueryInterface(uint32_t iid, void **out) = 0; // slot 0 (shared 0x1b945c, not ours)
    virtual uint32_t AddRef() { return ++mRefCount; }          // slot 1
    virtual uint32_t Release();                                // slot 2, 0x997ea6: above 1 decrements, else slot 4
    virtual ~cRZFTPClientLowLevel();                           // slot 3, 0x994c3e
    virtual void Destroy();                                    // slot 4, 0x99766b: shutdown, then delete this

    uint32_t mRefCount; // +4
    // +8 on: rzftp::cRZFTPClientLowLevel (rz/cRZFTPClientLowLevel.h) has the members; the slots here use none of them.
    uint8_t mUnidentified8[0xb1c - 8];
};
static_assert(sizeof(cRZFTPClientLowLevel) == 0xb1c, "layout: the size 0x994c3e frees");

// --- speed-built (ClassesRound3.cpp) ---

// A person's motive increment record (serialised): the motive, then two floats.
class cTSPersonMotiveInc {
public:
    virtual bool Write(ifaces::cIGZOStream *stream) const; // slot 0, 0x5243a0 (ret 4): Sint32, Float32 twice; no error
    virtual bool Read(ifaces::cIGZIStream *stream);        // slot 1, 0x51e8e0 (ret 4): the same order
    // Slot 2 is the shared "return 0" (0x6c6b0). Nothing calls it (src/, tests/ and standalone/ searched by class and slot
    // name).
    virtual uint32_t UnidentifiedSlot2() { return 0; }

    int16_t mMotive; // +4
    float mRate;   // +8 (the names of simantics/PrimPerson.h's MotiveInc, the same element)
    float mTarget; // +0xc
};
static_assert(sizeof(cTSPersonMotiveInc) == 0x10, "layout");

// A person's object record (serialised): ts/cTSPersonObjectRecord.h; Write / Read are defined in ClassesRound3.cpp.

namespace nTSSG {
// A display list render strategy's per-frame state (sg/cDisplayListDynamicRenderStrategy.h).
using cDisplayListDynamicRenderStrategyState = DynamicStrategyState;
} // namespace nTSSG

// --- size-built (ClassesRound3.size.cpp) ---

// The image file filter (an anonymous-namespace class compiled into two files: both copies share these bodies, which
// nothing else references; AddRef / Release are the shared "return 1").
class cTSImgFileFilter {
public:
    static constexpr uint32_t kIid = 0x50edec76;
    virtual bool QueryInterface(uint32_t iid, void **out); // slot 0, 0x6f8f52 (ret 8): only kIid; null out refused
    virtual uint32_t AddRef() { return 1; }                // slot 1
    virtual uint32_t Release() { return 1; }               // slot 2
    virtual bool Accept(void *file);                       // slot 3, 0x6f877e (ret 4): asks the inner object, if any
    ifaces::cTSImgFileFilterInner *mInner; // +4: another file filter (or null: nothing accepted)
};

// The FTP client (0x5c bytes; the destructor 0x994a69, shutdown 0x9984f3 still the original; DoMessage 0x99580e not done: its progress clamp does not byte-match and its callee 0x9980f2 blocks a difftest).
class cRZFTPClient {
public:
    static constexpr uint32_t kIid = 0x452294aa;
    static constexpr uint32_t kProgressMessage = 0x5738692f;
    virtual bool QueryInterface(uint32_t iid, void **out); // slot 0, 0x997c9e (ret 8): kIid, then 1
    virtual uint32_t AddRef() { return ++mRefCount; }      // slot 1
    virtual uint32_t Release();                            // slot 2, 0x997e91: above 1 decrements, else slot 5
    virtual bool DoMessage(void *message) = 0;             // slot 3, 0x99580e (not ours)
    virtual ~cRZFTPClient();                               // slot 4, 0x994c1f
    virtual void Destroy();                                // slot 5, 0x997654: shutdown, then delete this

    uint32_t mRefCount; // +4
    // The class in rz/cRZHTTPFtpClient.h has the members at +8 to +0xf and from +0x14; the slots here use none of them.
    uint8_t mUnidentified8[8];
    void *mConnection; // +0x10: non-null while connected (tentative)
    uint8_t mUnidentified14[0x58 - 0x14];
    uint8_t *mTransfer; // +0x58: its +0xc is the transfer the progress goes to
};
static_assert(sizeof(cRZFTPClient) == 0x5c, "layout: the size 0x994c1f frees");

// The deleting destructors (hooked at the table slots; the flags' bit 0 frees the block).
struct ClassesRound3Adapters {
    static cHitSem *__fastcall HitSem(cHitSem *self, void *, uint32_t flags); // 0xb2d2ba
    static cRZFTPClientLowLevel *__fastcall LowLevel(cRZFTPClientLowLevel *self, void *, uint32_t flags); // 0x994c3e
    static cRZFTPClient *__fastcall Client(cRZFTPClient *self, void *, uint32_t flags);                   // 0x994c1f
    static nTSSG::cDisplayListDynamicRenderStrategyState *__fastcall State(
        nTSSG::cDisplayListDynamicRenderStrategyState *self, void *, uint32_t flags); // 0x36fbb0
};
