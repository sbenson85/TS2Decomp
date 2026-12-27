#pragma once
#include <cstdint>

// The text of a tree sim error code (the value of cTSTreeSim slot 17), as cTSObject::vf261 (0x5290e0) gives it, or null for a
// code the function has no fixed text for. Codes 0x25, 0x80 and 0x81 have a text that the function extends or replaces with
// details of the routing slot; 0x9b and 0xa1 take their text from a service and have no entry.
//
// Image-free standalone builds return a diagnostic fallback ("BHAV error 0x<code>") for known codes and null for unknown
// codes, with no game-image reference in ts2core. Hooked builds (ts2host, difftest) register an image-backed provider via
// SetTreeErrorTextProvider() so every known code returns the exact original string pointer in the game image.
using TreeErrorTextProvider = const char *(*)(int32_t code);

const char *TreeErrorText(int32_t code);
uint32_t TreeErrorTextRva(int32_t code);
void SetTreeErrorTextProvider(TreeErrorTextProvider provider);
TreeErrorTextProvider CurrentTreeErrorTextProvider();
