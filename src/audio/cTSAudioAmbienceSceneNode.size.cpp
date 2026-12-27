// cTSAudioAmbienceSceneNode (see the header).
#include "audio/cTSAudioAmbienceSceneNode.h"

bool cTSAudioAmbienceSceneNode::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSAudioAmbienceSceneNode::AddRef() { return ++mRefCount; }

// A node starts without a reference (the constructor 0x23e579); the last one deletes it (the destructor 0x23e590).
uint32_t cTSAudioAmbienceSceneNode::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

uint32_t cTSAudioAmbienceSceneNode::GetTypeId() { return mTypeId; }
uint32_t cTSAudioAmbienceSceneNode::GetFlags() { return mFlags; }
uint32_t cTSAudioAmbienceSceneNode::GetUnidentified10() { return mUnidentified10; }
const nGZCompGeom::Vec3 *cTSAudioAmbienceSceneNode::GetPosition() { return &mPosition; }
void cTSAudioAmbienceSceneNode::SetPosition(const nGZCompGeom::Vec3 *position) { mPosition = *position; }
