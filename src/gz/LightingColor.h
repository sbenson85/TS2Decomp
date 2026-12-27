#pragma once
// Two colour constants of the image's data (RVAs are 1.18.0.187), read by the lighting script's states and by the light
// sets' nodes: 0x1079104 is (1, 1, 1); 0x10fb040, the script's default light colour and the light sets' starting
// offset, is (0, 0, 0): it lies in the zero-filled part of .data and nothing writes it.
#include "game/owned.h"

struct LightingColor {
    float rgb[3];
};
TS2_OWNED_STATIC(LightingColor, 1079104);
TS2_OWNED_STATIC(LightingColor, 10fb040);
