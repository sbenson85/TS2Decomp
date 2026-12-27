// Lane IG (converted to standalone polymorphic classes in lane 261213x): the last virtual slots of nearly complete
// classes, round 4 (size-built functions). See ClassesRound4.h.
#include "misc/ClassesRound4.h"

#include "gz/HTMLElements.h" // cHTMLLink
#include "gz/cGZBufferFontBlit.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZString.h"

#include <cstddef>
#include <new>

#include "game/vtable.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ui/cIGZWinDragAndDropManager.h" // cGZWinDragData

cTSUIService::~cTSUIService() {}

bool cTSUninstalledNeighborhoodTemplatesFilter::Accept(void *entry)
{
    if (!entry) return false;
    if (static_cast<int32_t>(As<ifaces::cITSNeighborhoodInfo>(entry)->GetKind()) != 4) return false;
    if (!As<ifaces::cITSNeighborhoodInfo>(entry)->HasFlags(4u)) return false;
    if (!(mCategories & BitMask(static_cast<uint32_t>(As<ifaces::cITSNeighborhoodInfo>(entry)->GetCategory())))) return false;
    for (void **it = mInstalledBegin; it != mInstalledEnd; ++it) {
        auto *installed = static_cast<const cIGZString *>(As<ifaces::cITSNeighborhoodInfo>(*it)->GetTextD());
        auto *prefix = static_cast<const cIGZString *>(As<ifaces::cITSNeighborhoodInfo>(entry)->GetFilePrefix());
        if (installed->IsEqual(*prefix, false)) return false;
    }
    return true;
}

uint32_t cGZBufferFontRenderer::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    ::operator delete(this, sizeof(cGZBufferFontRenderer));
    return 0;
}

bool cGZBufferFontRenderer::BeginDraw(cIGZFont *, cIGZBuffer *target, uint32_t)
{
    return target->Lock(0x8080u);
}

bool cGZBufferFontRenderer::EndDraw(cIGZFont *, cIGZBuffer *target, uint32_t)
{
    return target->Unlock(0x8080u);
}

bool cGZBufferFontRenderer::DrawGlyphs(cIGZFont *font, cIGZBuffer *target, cGZFontGlyph *glyphs, uint32_t count,
                                       uint32_t mode, const uint32_t *colours, const cGZRect *clip)
{
    // Blits one glyph (cGZBufferFontRendererCode::Blit, 0x90bbba).
    if (count) {
        int32_t rect[4];
        rect[0] = 0;
        rect[1] = 0;
        cGZFontGlyph *glyph = glyphs;
        while (count--) {
            rect[2] = glyph->width;
            rect[3] = glyph->height;
            if (glyph->code >= 0x20)
                reinterpret_cast<cGZBufferFontRendererCode *>(this)->Blit(
                    font, target, reinterpret_cast<const int32_t *>(&glyph->rect), glyph->code, glyph->pixels, rect,
                    glyph->pitch, mode, colours, reinterpret_cast<const int32_t *>(clip));
            ++glyph;
        }
    }
    return true;
}

bool cTSWinDragAndDropMessageFilter::Dispatch(void *window, Message *message)
{
    bool handled = false;
    auto it = mHandlers.find(message->mId);
    if (it != mHandlers.end()) {
        HandlerFn fn = it->second.mFn;
        handled = fn(window, message, it->second.mContext);
    }
    return handled;
}

bool cTSWinDragAndDropMessageFilter::FilterMessage(void *window, void *rawMessage)
{
    auto *message = static_cast<Message *>(rawMessage);
    auto *data = static_cast<const cGZWinDragData *>(message->mData);
    switch (message->mId) {
    case 0x6c085f45: // the drag left the window: unless the drag's source is this window, send it message 0x14
        if (Dispatch(window, message)) return true;
        if (data->mSourceWin.Get() != window) {
            Message leave = {0x14, nullptr, {0, 0}};
            static_cast<cIGZMessageTarget *>(window)->DoMessage(reinterpret_cast<cGZMessage *>(&leave));
            Dispatch(window, &leave);
            return true;
        }
        break;
    case 0x8c085f48:
    case 0x8c0a1fcc:
    case 0xac085f47:
    case 0xac0fe76d:
        // ORIGINAL-BUG: a handler that declines is asked a second time (the default path below dispatches again).
        if (Dispatch(window, message)) return true;
        break;
    case 0xac085f43: // the drag came over the window: when the drag's target is this window, send it message 0x13
        if (Dispatch(window, message)) return true;
        if (data->mTargetWin.Get() == window) {
            Message drop = {0x13, nullptr, {0, 0}};
            static_cast<cIGZMessageTarget *>(window)->DoMessage(reinterpret_cast<cGZMessage *>(&drop));
            return true;
        }
        break;
    }
    return Dispatch(window, message);
}

cTSWinDragAndDropMessageFilter::~cTSWinDragAndDropMessageFilter() {}

void cTSWinDragAndDropMessageFilter::SetHandler(uint32_t id, HandlerFn fn, void *context)
{
    Handler &handler = mHandlers.try_emplace(id).first->second;
    handler.mFn = fn;
    handler.mContext = context;
}

bool cTSWinDragAndDropMessageFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSWinDragAndDropMessageFilter::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

// ---- adapters ----

void __fastcall ClassesRound4Adapters::TSUIServiceDestruct(cTSUIService *self, void *)
{
    self->cTSUIService::~cTSUIService();
}

cTSUIService *__fastcall ClassesRound4Adapters::TSUIServiceDeletingDestructor(cTSUIService *self, void *,
                                                                              uint32_t flags)
{
    self->cTSUIService::~cTSUIService();
    if (flags & 1) ::operator delete(self, sizeof(cTSUIService));
    return self;
}

void __fastcall ClassesRound4Adapters::HTMLLinkDestruct(cHTMLLink *self, void *)
{
    self->cHTMLLink::~cHTMLLink();
}

cHTMLLink *__fastcall ClassesRound4Adapters::HTMLLinkDeletingDestructor(cHTMLLink *self, void *, uint32_t flags)
{
    self->cHTMLLink::~cHTMLLink();
    if (flags & 1) ::operator delete(self, sizeof(cHTMLLink));
    return self;
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::UninstalledTemplatesAccept(
    cTSUninstalledNeighborhoodTemplatesFilter *self, void *, void *entry)
{
    return self->cTSUninstalledNeighborhoodTemplatesFilter::Accept(entry);
}

[[msvc::forceinline_calls]] uint32_t __fastcall ClassesRound4Adapters::BufferFontRelease(cGZBufferFontRenderer *self,
                                                                                         void *)
{
    return self->cGZBufferFontRenderer::Release();
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::BufferFontBeginDraw(cGZBufferFontRenderer *self,
                                                                                       void *, cIGZFont *font,
                                                                                       cIGZBuffer *target,
                                                                                       uint32_t mode)
{
    return self->cGZBufferFontRenderer::BeginDraw(font, target, mode);
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::BufferFontEndDraw(cGZBufferFontRenderer *self,
                                                                                     void *, cIGZFont *font,
                                                                                     cIGZBuffer *target, uint32_t mode)
{
    return self->cGZBufferFontRenderer::EndDraw(font, target, mode);
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::BufferFontDrawGlyphs(
    cGZBufferFontRenderer *self, void *, cIGZFont *font, cIGZBuffer *target, cGZFontGlyph *glyphs, uint32_t count,
    uint32_t mode, const uint32_t *colours, const cGZRect *clip)
{
    return self->cGZBufferFontRenderer::DrawGlyphs(font, target, glyphs, count, mode, colours, clip);
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::DragFilterFilterMessage(
    cTSWinDragAndDropMessageFilter *self, void *, void *window, void *message)
{
    return self->cTSWinDragAndDropMessageFilter::FilterMessage(window, message);
}

void __fastcall ClassesRound4Adapters::DragFilterDestruct(cTSWinDragAndDropMessageFilter *self, void *)
{
    self->cTSWinDragAndDropMessageFilter::~cTSWinDragAndDropMessageFilter();
}

cTSWinDragAndDropMessageFilter *__fastcall ClassesRound4Adapters::DragFilterDeletingDestructor(
    cTSWinDragAndDropMessageFilter *self, void *, uint32_t flags)
{
    self->cTSWinDragAndDropMessageFilter::~cTSWinDragAndDropMessageFilter();
    if (flags & 1) ::operator delete(self, sizeof(cTSWinDragAndDropMessageFilter));
    return self;
}

[[msvc::forceinline_calls]] void __fastcall ClassesRound4Adapters::DragFilterSetHandler(
    cTSWinDragAndDropMessageFilter *self, void *, uint32_t id, cTSWinDragAndDropMessageFilter::HandlerFn fn,
    void *context)
{
    self->cTSWinDragAndDropMessageFilter::SetHandler(id, fn, context);
}

[[msvc::forceinline_calls]] bool __fastcall ClassesRound4Adapters::DragFilterQueryInterface(
    cTSWinDragAndDropMessageFilter *self, void *, uint32_t riid, void **out)
{
    return self->cTSWinDragAndDropMessageFilter::QueryInterface(riid, out);
}

[[msvc::forceinline_calls]] uint32_t __fastcall ClassesRound4Adapters::DragFilterRelease(
    cTSWinDragAndDropMessageFilter *self, void *)
{
    return self->cTSWinDragAndDropMessageFilter::Release();
}
