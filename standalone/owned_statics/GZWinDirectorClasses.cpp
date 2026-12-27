// Owned statics of the realtime debug display's windows (standalone/owned_statics/README.md).
#include "gz/cGZWinDebugDisplay.h"

TS2_OWNED_STATIC(bool, 10f4d90){};              // colours and sizes read
TS2_OWNED_STATIC(bool, 10f4d91){};              // entries visible
TS2_OWNED_STATIC(bool, 10f4d92){};              // entries framed
TS2_OWNED_STATIC(uint32_t, 10f4d98){};          // black
TS2_OWNED_STATIC(uint32_t, 10f4da0)[debug_display::kGraphColorCount]{}; // the graphs' colours
TS2_OWNED_STATIC(uint32_t, 10621f0){0xffffffff}; // the texts' colour
TS2_OWNED_STATIC(int32_t, 10621f4){384};        // a text's greatest width
TS2_OWNED_STATIC(int32_t, 10621f8){15};         // a text's height
TS2_OWNED_STATIC(int32_t, 10621fc){384};        // a graph's width
TS2_OWNED_STATIC(int32_t, 1062200){4};          // a graph's height
