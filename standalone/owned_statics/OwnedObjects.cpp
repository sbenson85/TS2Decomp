// Owned statics of the objects made for others (standalone/owned_statics/README.md).
#include "ts/OwnedObjects.h"

// The image's cell is empty until its static initialiser (0x13de21) copies the pointer at 0x1011cd8 into it.
TS2_OWNED_STATIC(const char *, 10ded58){"CT - Owner Object"};
