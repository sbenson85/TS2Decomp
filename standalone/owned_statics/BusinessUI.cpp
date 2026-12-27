// Owned statics of the business windows (standalone/owned_statics/README.md).
#include "ui/BusinessUIHelpers.h"

TS2_OWNED_STATIC(bool, 10db010){};                             // whether the price levels were read
TS2_OWNED_STATIC(double, 10dafd8)[business_ui::kPriceLevels]{}; // the factor of each
