#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZWinProc;

// The lot view's window procedure (cTSWinProcSceneGraph), as its class factory gives it.
class cITSWinProcSceneGraph : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xbb6729da;

    virtual cIGZWinProc *AsWinProc() = 0; // slot 3
};
