#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "gz/cIGZDBPFIndex.h"
#include "gz/cIGZFontRenderer.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "misc/SmallVirtuals.h"

// Lane IG (converted to standalone polymorphic classes in lane 261213x): the last virtual slots of nearly complete
// classes, round 4 (RVAs 1.18.0.187). Real C++ classes with real bases and compiler-emitted vtables; adapters in
// ClassesRound4Adapters serve the RVA hooks.

// 0xb39370 (cdecl, 12 bytes, 11 callers): 1 << bit.
__declspec(noinline) uint32_t __cdecl BitMask(uint32_t bit);

// --- size-built (src/misc/ClassesRound4.size.cpp) ---

// cITSUIService (iid 0x0bd09a11): base interface of cTSUIService (7 slots, slot 6 deleting destructor).
class cITSUIService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0bd09a11;

    virtual bool Init() = 0;                     // slot 3 (shared_vf_144910)
    virtual bool Shutdown() = 0;                 // slot 4 (shared_vf_144910)
    virtual bool OnTick(uint32_t counter) = 0;   // slot 5 (shared_vf_148260: the manager's tick passes its counter)
    virtual ~cITSUIService() = default;          // slot 6
};

class cHTMLLink; // gz/HTMLElements.h

// The UI service (8 bytes, vtable 0xdf88e8): its destructor is only the vtable store.
class cTSUIService : public cITSUIService {
public:
    static constexpr uint32_t kVTable = 0xdf88e8;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x75f340
    uint32_t AddRef() override { return static_cast<uint32_t>(++mRefCount); }
    uint32_t Release() override;
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool OnTick(uint32_t) override { return true; }
    ~cTSUIService() override; // 0x75f31a (7 bytes, 12 callers); deleting slot 6, 0x75f321

    int32_t mRefCount = 0; // +4
};
static_assert(sizeof(cTSUIService) == 8, "layout: the size 0x75f321 frees");

// Filter interface for neighbourhood info (abstract base of cTSUninstalledNeighborhoodTemplatesFilter, vtable 0xe99a5c).
class cITSNeighborhoodInfoFilter {
public:
    virtual bool Accept(void *entry) = 0; // slot 0
};

// The neighbourhood template browser's "not installed" filter (anonymous namespace, slot 0 Accept). An entry passes when
// it is of kind 4 (its slot 18), answers its slot 14 for 4, its category (slot 22, as a bit) is in mCategories, and no
// installed template (each of mInstalled's slot 10 gives a set whose slot 11 is asked with the entry's slot 8 (0)) has
// it. Meanings tentative.
class cTSUninstalledNeighborhoodTemplatesFilter : public cITSNeighborhoodInfoFilter {
public:
    static constexpr uint32_t kVTable = 0xe99a5c;

    bool Accept(void *entry) override; // slot 0, 0xc2f165 (ret 4)

    uint32_t mCategories;   // +4
    void **mInstalledBegin; // +8
    void **mInstalledEnd;   // +0xc
};
static_assert(sizeof(cTSUninstalledNeighborhoodTemplatesFilter) == 0x10 &&
                  offsetof(cTSUninstalledNeighborhoodTemplatesFilter, mInstalledEnd) == 0xc,
              "layout");

// The font renderer that draws into a pixel buffer (8 bytes: vtable, count; vtable 0xe508f8). Slots 5 and 6 lock/unlock
// the target buffer with flags 0x8080; slot 7 draws a run of glyphs (0x24 bytes each) through the blitter 0x90bbba,
// skipping glyphs whose code is under 0x20.
class cGZBufferFontRenderer : public cIGZFontRenderer {
public:
    static constexpr uint32_t kVTable = 0xe508f8;
    static constexpr uint32_t kIid = cIGZFontRenderer::kIid; // 0xa8bc2a75
    using Glyph = cGZFontGlyph;

    cGZBufferFontRenderer(); // 0x90a7b5: builds the glyph blend table on first use (gz/cGZBufferFontBlit.size.cpp)
    static cGZBufferFontRenderer *__cdecl Create(); // 0x909fa3 (COM 0x08cda30b)

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x90e210
    uint32_t AddRef() override { return static_cast<uint32_t>(++mRefCount); }
    uint32_t Release() override;                             // slot 2, 0x90e41f: frees 8 at the last reference
    bool UnidentifiedSlot3(cIGZFont *) override { return true; }
    bool ReleaseFont(cIGZFont *) override { return true; }
    bool BeginDraw(cIGZFont *font, cIGZBuffer *target, uint32_t mode) override; // slot 5, 0x90bba9 (ret 0xc)
    bool EndDraw(cIGZFont *font, cIGZBuffer *target, uint32_t mode) override;   // slot 6, 0x90c118 (ret 0xc)
    bool DrawGlyphs(cIGZFont *font, cIGZBuffer *target, cGZFontGlyph *glyphs, uint32_t count, uint32_t mode,
                    const uint32_t *colours, const cGZRect *clip) override;     // slot 7, 0x90c0af (ret 0x1c)

    int32_t mRefCount; // +4
};
static_assert(sizeof(cGZBufferFontRenderer) == 8, "layout: the size Release frees");

// The UI's drag-and-drop message filter (0x28 bytes, vtable 0xdf6ac4, iid 0xc6ae7085): handlers by message id (an MSVC
// unordered_map, the same layout and library code as ours), and four drag messages answered by default when no handler
// takes them.
class cTSWinDragAndDropMessageFilter : public ifaces::cIGZWinMessageFilter {
public:
    static constexpr uint32_t kVTable = 0xdf6ac4;
    static constexpr uint32_t kIid = 0xc6ae7085;
    struct Message {
        uint32_t mId;     // +0
        void *mData;      // +4
        uint32_t mArg[2]; // +8
    };
    using HandlerFn = bool(__cdecl *)(void *window, Message *message, void *context);
    struct Handler {
        HandlerFn mFn;  // node +0xc
        void *mContext; // node +0x10
    };

    bool QueryInterface(uint32_t riid, void **out) override;            // slot 0, 0x7453bb: kIid only
    uint32_t AddRef() override { return static_cast<uint32_t>(++mRefCount); }
    uint32_t Release() override;                                        // slot 2, 0x745404: slot 4 (1) at the last
    bool FilterMessage(void *window, void *message) override;           // slot 3, 0x7452a6 (ret 8)
    virtual ~cTSWinDragAndDropMessageFilter();                          // slot 4: 0x74526d, deleting 0x745287
    virtual void SetHandler(uint32_t id, HandlerFn fn, void *context);  // slot 5, 0x7453d9 (ret 0xc)

    __declspec(noinline) bool Dispatch(void *window, Message *message); // 0x74537f (ret 8): the id's handler, or false

    int32_t mRefCount = 0;                           // +4
    std::unordered_map<uint32_t, Handler> mHandlers; // +8
};
static_assert(sizeof(cTSWinDragAndDropMessageFilter) == 0x28, "layout: the size 0x745287 frees");

// RVA hook adapters for the polymorphic classes above.
struct ClassesRound4Adapters {
    static cIGZDBPFIndex *__fastcall DBPFIndexDeletingDestructor(cIGZDBPFIndex *self, void *edx, uint32_t flags);
    static void __fastcall TSUIServiceDestruct(cTSUIService *self, void *edx);
    static cTSUIService *__fastcall TSUIServiceDeletingDestructor(cTSUIService *self, void *edx, uint32_t flags);
    static void __fastcall HTMLLinkDestruct(cHTMLLink *self, void *edx);
    static cHTMLLink *__fastcall HTMLLinkDeletingDestructor(cHTMLLink *self, void *edx, uint32_t flags);
    static bool __fastcall UninstalledTemplatesAccept(cTSUninstalledNeighborhoodTemplatesFilter *self, void *edx,
                                                      void *entry);
    static bool __fastcall BufferFontQueryInterface(cGZBufferFontRenderer *self, void *edx, uint32_t riid, void **out);
    static uint32_t __fastcall BufferFontRelease(cGZBufferFontRenderer *self, void *edx);
    static bool __fastcall BufferFontBeginDraw(cGZBufferFontRenderer *self, void *edx, cIGZFont *font,
                                               cIGZBuffer *target, uint32_t mode);
    static bool __fastcall BufferFontEndDraw(cGZBufferFontRenderer *self, void *edx, cIGZFont *font, cIGZBuffer *target,
                                             uint32_t mode);
    static bool __fastcall BufferFontDrawGlyphs(cGZBufferFontRenderer *self, void *edx, cIGZFont *font,
                                                cIGZBuffer *target, cGZFontGlyph *glyphs, uint32_t count, uint32_t mode,
                                                const uint32_t *colours, const cGZRect *clip);
    static bool __fastcall DragFilterFilterMessage(cTSWinDragAndDropMessageFilter *self, void *edx, void *window,
                                                   void *message);
    static void __fastcall DragFilterDestruct(cTSWinDragAndDropMessageFilter *self, void *edx);
    static cTSWinDragAndDropMessageFilter *__fastcall DragFilterDeletingDestructor(cTSWinDragAndDropMessageFilter *self,
                                                                                   void *edx, uint32_t flags);
    static void __fastcall DragFilterSetHandler(cTSWinDragAndDropMessageFilter *self, void *edx, uint32_t id,
                                                cTSWinDragAndDropMessageFilter::HandlerFn fn, void *context);
    static bool __fastcall DragFilterQueryInterface(cTSWinDragAndDropMessageFilter *self, void *edx, uint32_t riid,
                                                    void **out);
    static uint32_t __fastcall DragFilterRelease(cTSWinDragAndDropMessageFilter *self, void *edx);
};
