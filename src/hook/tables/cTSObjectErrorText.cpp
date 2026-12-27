#include "game/game.h"
#include "ts/cTSObjectErrorText.h"

namespace {

const char *ImageTreeErrorText(int32_t code)
{
    const uint32_t rva = TreeErrorTextRva(code);
    return rva ? GameAddress<const char>(rva) : nullptr;
}

// In-game and in difftest, return the exact original error text pointers from the mapped game image.
// Image-free standalone builds never link ts2hooktables and keep StandaloneTreeErrorText (ts/cTSObjectErrorText.cpp).
const bool kUseImageTreeErrorText = (SetTreeErrorTextProvider(&ImageTreeErrorText), true);

} // namespace
