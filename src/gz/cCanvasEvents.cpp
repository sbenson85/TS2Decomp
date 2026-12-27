// The window service's events (lane OQ): src/gz/cCanvasEvents.h.
#include "gz/cCanvasEvents.h"

#include "gz/cIEventHeader.h"

#include <new>

// Our vtables under C names (each class's OwnVTable, the header).
#pragma comment(linker, "/alternatename:_ts2_cCanvasEvent_vftable=??_7cCanvasEvent@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cCanvasSizeMoveEvent_vftable=??_7cCanvasSizeMoveEvent@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cMouseEvent_vftable=??_7cMouseEvent@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cKeyEvent_vftable=??_7cKeyEvent@nGZGraphic4@@6B@")

namespace nGZGraphic4 {

using nGZEvent::cIEventHeader;

// ---- cCanvasEvent ----
// Each class's copy (slots 1 and 2) and clone (slot 6) take the fields one by one; the originals' result register holds
// the last word copied (they are void), ours gives the body.
cIEventHeader *cCanvasEvent::Assign(const cIEventHeader *other)
{
    mCode = static_cast<const cCanvasEvent *>(other)->mCode;
    return this;
}
cIEventHeader *cCanvasEvent::CopyFrom(const cIEventHeader *other) { return cCanvasEvent::Assign(other); }
uint32_t cCanvasEvent::GetEventType() const { return kType; }
uint32_t cCanvasEvent::GetSize() const { return sizeof(cCanvasEvent); }
uint32_t cCanvasEvent::GetBodySize() const { return sizeof(cCanvasEvent) - 4; }
cIEventHeader *cCanvasEvent::CloneInto(void *memory) const { return ::new (memory) cCanvasEvent(mCode); }

// ---- cCanvasSizeMoveEvent ----
cIEventHeader *cCanvasSizeMoveEvent::Assign(const cIEventHeader *other)
{
    const auto *const event = static_cast<const cCanvasSizeMoveEvent *>(other);
    mRect = event->mRect;
    mCode = event->mCode;
    return this;
}
cIEventHeader *cCanvasSizeMoveEvent::CopyFrom(const cIEventHeader *other) { return cCanvasSizeMoveEvent::Assign(other); }
uint32_t cCanvasSizeMoveEvent::GetEventType() const { return kType; }
uint32_t cCanvasSizeMoveEvent::GetSize() const { return sizeof(cCanvasSizeMoveEvent); }
uint32_t cCanvasSizeMoveEvent::GetBodySize() const { return sizeof(cCanvasSizeMoveEvent) - 4; }
cIEventHeader *cCanvasSizeMoveEvent::CloneInto(void *memory) const
{
    return ::new (memory) cCanvasSizeMoveEvent(mRect, mCode);
}

// ---- cMouseEvent ----
cIEventHeader *cMouseEvent::Assign(const cIEventHeader *other)
{
    const auto *const event = static_cast<const cMouseEvent *>(other);
    mKind = event->mKind;
    mX = event->mX;
    mY = event->mY;
    mModifiers = event->mModifiers;
    mDoubleClick = event->mDoubleClick;
    mWheelDelta = event->mWheelDelta;
    mWheelLines = event->mWheelLines;
    return this;
}
cIEventHeader *cMouseEvent::CopyFrom(const cIEventHeader *other) { return cMouseEvent::Assign(other); }
uint32_t cMouseEvent::GetEventType() const { return kType; }
uint32_t cMouseEvent::GetSize() const { return sizeof(cMouseEvent); }
uint32_t cMouseEvent::GetBodySize() const { return sizeof(cMouseEvent) - 4; }
cIEventHeader *cMouseEvent::CloneInto(void *memory) const
{
    return ::new (memory) cMouseEvent(mKind, mX, mY, mModifiers, mDoubleClick, mWheelDelta, mWheelLines);
}

// ---- cKeyEvent ----
cIEventHeader *cKeyEvent::Assign(const cIEventHeader *other)
{
    const auto *const event = static_cast<const cKeyEvent *>(other);
    mKind = event->mKind;
    mKey = event->mKey;
    mRepeat = event->mRepeat;
    mModifiers = event->mModifiers;
    return this;
}
cIEventHeader *cKeyEvent::CopyFrom(const cIEventHeader *other) { return cKeyEvent::Assign(other); }
uint32_t cKeyEvent::GetEventType() const { return kType; }
uint32_t cKeyEvent::GetSize() const { return sizeof(cKeyEvent); }
uint32_t cKeyEvent::GetBodySize() const { return sizeof(cKeyEvent) - 4; }
cIEventHeader *cKeyEvent::CloneInto(void *memory) const { return ::new (memory) cKeyEvent(mKind, mKey, mRepeat, mModifiers); }

// ---- the adapters (the game's vtables' own slots) ----
// A copy made through the game's slot 6 is one of ours (the original's copy carries the game's table: a vtable pair).

uint32_t __fastcall cCanvasEventsAdapters::CanvasEventType(const cCanvasEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cCanvasEvent::GetEventType();
}
cIEventHeader *__fastcall cCanvasEventsAdapters::CanvasCloneInto(const cCanvasEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cCanvasEvent::CloneInto(memory);
}
// 0x154d10 (reached only through the game's vtable): the base's destructor leaves the event header's table, then with
// flags & 1 the 0x18 bytes are freed.
cCanvasSizeMoveEvent *__fastcall cCanvasEventsAdapters::SizeMoveDeletingDestructor(cCanvasSizeMoveEvent *self, void *,
                                                                                   uint32_t flags)
{
    self->cCanvasSizeMoveEvent::~cCanvasSizeMoveEvent();
    if (flags & 1) ::operator delete(self, sizeof(cCanvasSizeMoveEvent));
    return self;
}
cIEventHeader *__fastcall cCanvasEventsAdapters::SizeMoveAssign(cCanvasSizeMoveEvent *self, void *, const cIEventHeader *other)
{
    [[msvc::forceinline_calls]] return self->cCanvasSizeMoveEvent::Assign(other);
}
uint32_t __fastcall cCanvasEventsAdapters::SizeMoveEventType(const cCanvasSizeMoveEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cCanvasSizeMoveEvent::GetEventType();
}
uint32_t __fastcall cCanvasEventsAdapters::SizeMoveSize(const cCanvasSizeMoveEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cCanvasSizeMoveEvent::GetSize();
}
cIEventHeader *__fastcall cCanvasEventsAdapters::SizeMoveCloneInto(const cCanvasSizeMoveEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cCanvasSizeMoveEvent::CloneInto(memory);
}
// 0x154ee0: as 0x154d10, 0x20 bytes.
cMouseEvent *__fastcall cCanvasEventsAdapters::MouseDeletingDestructor(cMouseEvent *self, void *, uint32_t flags)
{
    self->cMouseEvent::~cMouseEvent();
    if (flags & 1) ::operator delete(self, sizeof(cMouseEvent));
    return self;
}
cIEventHeader *__fastcall cCanvasEventsAdapters::MouseAssign(cMouseEvent *self, void *, const cIEventHeader *other)
{
    [[msvc::forceinline_calls]] return self->cMouseEvent::Assign(other);
}
uint32_t __fastcall cCanvasEventsAdapters::MouseEventType(const cMouseEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cMouseEvent::GetEventType();
}
cIEventHeader *__fastcall cCanvasEventsAdapters::MouseCloneInto(const cMouseEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cMouseEvent::CloneInto(memory);
}
uint32_t __fastcall cCanvasEventsAdapters::KeyEventType(const cKeyEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cKeyEvent::GetEventType();
}
cIEventHeader *__fastcall cCanvasEventsAdapters::KeyCloneInto(const cKeyEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cKeyEvent::CloneInto(memory);
}

} // namespace nGZGraphic4
