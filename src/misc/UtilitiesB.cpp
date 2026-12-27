#include "misc/UtilitiesB.h"

InvalidIndex *InvalidIndex::SetInvalid()
{
    mIndex = -1;
    return this;
}
