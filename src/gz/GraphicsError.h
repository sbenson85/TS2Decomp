#pragma once
#include "gz/cIGZExceptionBase.h"

#include <cstddef>
#include <cstdint>

namespace nGZGraphic4 {

// The graphics layer's exception (table 0xd9cd70, one slot): an error code. cGraphicSystemDX::Init throws it with
// code 1 (no Direct3D) or 2 (no adapters), cDeviceDX with 0 (a driver-internal error); RunFrameworkGuarded
// (app/WinMain.size.cpp) shows a message box per code. 8 bytes, as the throw information's size gives.
class cError : public cIGZExceptionBase {
public:
    static constexpr uint32_t kVTable = 0xd9cd70;
    static const void *OwnVTable(); // ours: the word our constructor stores (tests/vt_pairs.cpp)

    explicit cError(int32_t code) : mCode(code) {}

    // Slot 0, 0x15a900: codes 0, 1, 2 have their own text, others a generic one (our literals, the image's texts).
    const char *GetText() const override;

    int32_t mCode; // +4 which message to show
};
static_assert(sizeof(cError) == 8 && offsetof(cError, mCode) == 4, "nGZGraphic4::cError layout");

// The hook at 0x15a900 (src/hook/tables/SmallVirtuals.cpp): objects the game builds keep the game's table.
struct cErrorAdapters {
    static const char *__fastcall GetText(const cError *self, void *);
};

} // namespace nGZGraphic4
