#pragma once
#include "gz/cIGZUnknown.h"
#include "simantics/TreeFrame.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// A reference to a frame as the stack's vector holds it: the game's smart-pointer element (copying adds a reference,
// destroying gives one back), so the vector's reallocation copies every element and releases the old ones exactly like
// the original's, call for call. Deliberately has no move constructor.
class TreeFrameRef {
public:
    TreeFrameRef() = default;
    explicit TreeFrameRef(cTSTreeStackElem *frame) : mFrame(frame) { Add(); }
    TreeFrameRef(const TreeFrameRef &other) : mFrame(other.mFrame) { Add(); }
    TreeFrameRef &operator=(const TreeFrameRef &other)
    {
        if (mFrame != other.mFrame) {
            cTSTreeStackElem *old = mFrame;
            mFrame = other.mFrame;
            Add();
            if (old) Give(old);
        }
        return *this;
    }
    ~TreeFrameRef()
    {
        if (mFrame) Give(mFrame);
    }
    cTSTreeStackElem *get() const { return mFrame; }

private:
    void Add()
    {
        if (mFrame) mFrame->AddRef();
    }
    static void Give(cTSTreeStackElem *frame) { frame->Release(); }

    cTSTreeStackElem *mFrame = nullptr;
};

static_assert(sizeof(TreeFrameRef) == 4, "TreeFrameRef is a pointer");

// The interface of an object's call stack (iid 0x7abea0d5). The frames are borrowed: the stack holds one reference to
// each frame on it. Two pairs of slots are the const and non-const forms of one accessor.
class cITSTreeStack : public cIGZUnknown {
public:
    virtual void Reset(uint32_t reserve) = 0;               // 3: Clear, then room for `reserve` frames
    virtual uint8_t NewFrame(uint32_t iid, void **out) = 0; // 4: a new frame, as the interface `iid`
    // Push and Pop are told whether a debugger service is registered, and the sim's context; cTSTreeStack uses neither.
    virtual void Push(cTSTreeStackElem *frame, uint32_t debugging, void *context) = 0; // 5
    virtual void Pop(uint32_t debugging, void *context) = 0;                           // 6
    virtual void Clear() = 0;                                                        // 7
    virtual cTSTreeStackElem *GetAt(int32_t index) = 0;             // 9: null when the index is out of range
    virtual const cTSTreeStackElem *GetAt(int32_t index) const = 0; // 8
    virtual int32_t Count() = 0;                                    // 10
    virtual uint8_t Write(void *stream, void *argument) = 0;        // 11
    virtual uint8_t Read(void *stream, void *ownerReader, uint32_t defaultWord) = 0; // 12
    virtual cITSTreeStack *AsTreeStack() = 0;                                        // 14
    virtual const cITSTreeStack *AsTreeStack() const = 0;                            // 13
    virtual void ClearAll() = 0;                                                     // 15: Clear
};

// cTSTreeStack (1.18.0.187): the call stack of a cTSTreeSim, a vector of frames (cTSTreeStackElem) in an embedded
// object at TreeSim+0x18. Vtable 0xdd77cc, 17 slots. The object is 0x10 bytes, a vtable and the vector; it is not
// reference counted (AddRef and Release answer 1).
//
// The game throws the 32-bit enum below when it looks for the top frame of an empty stack (ThrowInfo 0xf803fc);
// the type name matters (handlers catch it by type), which is why the enum is unnamed inside this class.
class cTSTreeStack : public cITSTreeStack {
public:
    enum { kStackErrorBase = 0x3e8, kStackErrorNoFrame = 0x3ea };

    static constexpr uint32_t kVTable = 0xdd77cc;
    static constexpr uint32_t kSize = 0x10;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIidStack = 0x7abea0d5;
    // The error code Pop throws (as a 16-bit value) when there is no frame to remove.
    static constexpr int16_t kErrorEmpty = 0x3e9;

    cTSTreeStack();

    bool QueryInterface(uint32_t iid, void **out) override; // 0, 0x577b20
    uint32_t AddRef() override { return 1; }                // 1, shared body 0x15e510
    uint32_t Release() override { return 1; }               // 2, shared body 0x15e510

    void Reset(uint32_t reserve) override;                                        // 3, 0x577850
    uint8_t NewFrame(uint32_t iid, void **out) override;                          // 4, 0x576200
    void Push(cTSTreeStackElem *frame, uint32_t debugging, void *context) override; // 5, 0x577a70
    void Pop(uint32_t debugging, void *context) override;                           // 6, 0x577a00
    void Clear() override;                                                        // 7, 0x577e60
    cTSTreeStackElem *GetAt(int32_t index) override;                              // 9, 0x577390
    const cTSTreeStackElem *GetAt(int32_t index) const override;                  // 8, the same body
    int32_t Count() override { return static_cast<int32_t>(mFrames.size()); }     // 10, shared body 0x16db20
    uint8_t Write(void *stream, void *argument) override;                         // 11, 0x5784c0
    uint8_t Read(void *stream, void *ownerReader, uint32_t defaultWord) override; // 12, 0x577b80
    cITSTreeStack *AsTreeStack() override { return this; }                        // 14, shared body 0x1413e0
    const cITSTreeStack *AsTreeStack() const override { return this; }            // 13, the same body
    void ClearAll() override { Clear(); }                                         // 15, shared body

    virtual ~cTSTreeStack(); // 16, 0x575d40 (deleting destructor)

    uint32_t Size() const { return static_cast<uint32_t>(mFrames.size()); }

    std::vector<TreeFrameRef> mFrames; // +0x04 (each element holds a reference to its frame)
};

static_assert(sizeof(cTSTreeStack) == 0x10, "cTSTreeStack layout");
static_assert(offsetof(cTSTreeStack, mFrames) == 4, "cTSTreeStack layout");

// Entry points of the hook table for the slots above: __fastcall with the object first, calling our method directly.
struct cTSTreeStackAdapters {
    using Self = cTSTreeStack;
    static bool __fastcall QueryInterface(Self *self, void *edx, uint32_t iid, void **out);
    static void __fastcall Reset(Self *self, void *edx, uint32_t reserve);
    static uint8_t __fastcall NewFrame(Self *self, void *edx, uint32_t iid, void **out);
    static void __fastcall Push(Self *self, void *edx, cTSTreeStackElem *frame, uint32_t debugging, void *context);
    static void __fastcall Pop(Self *self, void *edx, uint32_t debugging, void *context);
    static void __fastcall Clear(Self *self, void *edx);
    static cTSTreeStackElem *__fastcall GetAt(Self *self, void *edx, int32_t index);
    static uint8_t __fastcall Write(Self *self, void *edx, void *stream, void *argument);
    static uint8_t __fastcall Read(Self *self, void *edx, void *stream, void *ownerReader, uint32_t defaultWord);
    static cTSTreeStack *__fastcall DeletingDestructor(Self *self, void *edx, uint32_t flags);
};
