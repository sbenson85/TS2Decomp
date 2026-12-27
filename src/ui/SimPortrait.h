#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZBuffer;

// The portrait of the Sim with this person data id, at most width by height, from the UI's thumbnail service; null when the
// service or the picture is missing.
cRZAutoRefCount<cIGZBuffer> LoadSimPortrait(uint32_t personDataId, uint32_t width, uint32_t height);
