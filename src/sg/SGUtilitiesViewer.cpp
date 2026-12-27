// nGZSceneGraph's viewer texture state helpers (lane 261111l): what a viewer shows, read and given back. See
// sg/SGUtilities.h.
#include "sg/SGUtilities.h"

#include "game/vtable.h"
#include "sg/SGResourceBlockers.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cTextureManager.h"
#include "sg/cViewerRefNodeBaseImpl.h" // cViewerTargetSize

#include <cstring>

namespace nGZSceneGraph {

namespace {

bool HandleIsNone(const uint32_t *handle)
{
    return reinterpret_cast<const SGResourceBlockers::cInvalidDwordTag *>(handle)->IsInvalid() != 0;
}

// A counted cell set to `value` (read the old one after the getter answered): new counted, stored, old released, when
// they differ.
void Hold(cIGZUnknown *&cell, cIGZUnknown *value)
{
    cIGZUnknown *old = cell;
    if (value == old) return;
    if (value) value->AddRef();
    cell = value;
    if (old) old->Release();
}

} // namespace

// 0xaf2450
void CaptureViewerTextures(ViewerTextureState *out, cIViewerRefNodeBase *viewer)
{
    out->mCount = 0;
    out->mScale = 1.0f;
    // IsDeviceViewMode's answer is stored as its byte and tested.
    out->mDeviceView = viewer->IsDeviceViewMode();
    if (out->mDeviceView) return;
    {
        const cTextureHandle made(viewer->GetTextureHandle());
        *cTextureHandle::At(&out->mHandle) = made;
    }
    if (!HandleIsNone(&out->mHandle)) return;
    out->mCount = viewer->GetTextureCount();
    cViewerTargetSize size;
    const cViewerTargetSize *answered = viewer->GetTargetSize(&size);
    std::memcpy(&out->mScale, &answered->mScale, sizeof(float));
    Hold(out->mTextureDepthSurface, viewer->GetTextureDepthSurface());
    // ORIGINAL-BUG: nothing bounds the count by the four cells: a viewer with more textures writes past mTextures into
    // mTextureDepthSurface, the handle and the flag (and beyond), as the original does.
    cIGZUnknown **cells = out->mTextures;
    for (uint32_t i = 0; i < out->mCount; ++i) Hold(cells[i], viewer->GetTexture(int32_t(i)));
}

// 0xaf23f0
void ApplyViewerTextures(cIViewerRefNodeBase *viewer, const ViewerTextureState *state)
{
    if (state->mDeviceView) {
        viewer->SetExplicitTexture(nullptr, nullptr, 1.0f);
    } else if (!HandleIsNone(&state->mHandle)) {
        viewer->SetTexture(state->mHandle);
    } else {
        viewer->SetTextures(state->mCount, state->mTextures, state->mTextureDepthSurface, 1.0f);
    }
}

} // namespace nGZSceneGraph
